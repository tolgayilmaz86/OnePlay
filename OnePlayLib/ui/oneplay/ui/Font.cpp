/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <oneplay/Base.h>
#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Stream.h>
#include <oneplay/renderer/Material.h>
#include <oneplay/scenes/Bundle.h>
#include <oneplay/ui/Font.h>
#include <oneplay/ui/Text.h>
#include <oneplay/utils/AllocationStats.h>

namespace {
    LOG_DECLARE_MODULE(Font);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    // The fonts loaded, by path and id. Weak: a font lives while a style, a text or the game holds it,
    // and is freed after its last user, rather than when the program ends.
    static std::vector<std::weak_ptr<Font>> g_fontCache;

    // The bundle format's object type for fonts.
    static constexpr unsigned int kBundleTypeFont = 128;

    // The widest or tallest glyph texture a font may have.
    static constexpr unsigned int kMaxFontTextureSize = 16384;

    //----------------------------------------------------------------------------
    Core::Result<FontPtr> Font::createFromBundle(Bundle& bundle, const std::string& id) noexcept {
        using Core::ErrorCode;
        using Core::fail;

        // Seek to the specified font.
        Stream* stream = bundle.seekToObject(id, kBundleTypeFont);
        if (stream == nullptr) {
            Log::Error("Failed to load ref for font '{}'.", id);
            return fail(ErrorCode::NotFound);
        }

        // Read font family.
        std::string family = Bundle::readString(stream);
        if (family.empty()) {
            Log::Error("Failed to read font family for font '{}'.", id);
            return fail(ErrorCode::InvalidData);
        }

        // Read font style
        unsigned int style;
        if (stream->read(&style, 4, 1) != 1) {
            Log::Error("Failed to read style for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }

        // In bundle version 1.4 we introduced storing multiple font sizes per font
        unsigned int fontSizeCount = 1;
        if (bundle.getVersionMajor() >= 1 && bundle.getVersionMinor() >= 4 && stream->read(&fontSizeCount, 4, 1) != 1) {
            Log::Error("Failed to read font size count for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }

        FontPtr masterFont = nullptr;
        for (size_t i = 0; i < fontSizeCount; ++i) {
            Core::Result<FontPtr> font = readFontSize(bundle, *stream, family, id);
            if (!font)
                return fail(font.error());
            if (!*font)
                continue;  // Font::create logged why

            if (masterFont)
                masterFont->_sizes.push_back(*font);
            else
                masterFont = *font;
        }

        if (!masterFont)
            return fail(ErrorCode::GpuError);  // Font::create logged why
        return masterFont;
    }

    //----------------------------------------------------------------------------
    Core::Result<FontPtr> Font::readFontSize(Bundle& bundle, Stream& stream, const std::string& family,
                                             const std::string& id) noexcept {
        using Core::ErrorCode;
        using Core::fail;

        // Read font size
        unsigned int size;
        if (stream.read(&size, 4, 1) != 1) {
            Log::Error("Failed to read size for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }

        // The character set, which the engine does not use.
        std::ignore = Bundle::readString(&stream);

        // Read font glyphs.
        unsigned int glyphCount;
        if (stream.read(&glyphCount, 4, 1) != 1) {
            Log::Error("Failed to read glyph count for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }
        // Each glyph takes at least 24 bytes: a code, a width and four texture coordinates.
        if (glyphCount == 0 || !stream.hasBytesFor(glyphCount, 24)) {
            Log::Error("Invalid glyph count ({}) for font '{}'.", glyphCount, id);
            return fail(ErrorCode::InvalidData);
        }
        const bool withMetrics = bundle.getVersionMajor() >= 1 && bundle.getVersionMinor() >= 5;
        Core::Result<std::unique_ptr<Glyph[]>> glyphs = readGlyphs(stream, glyphCount, withMetrics, id);
        if (!glyphs)
            return fail(glyphs.error());

        // Read texture attributes.
        unsigned int width, height, textureByteCount;
        if (stream.read(&width, 4, 1) != 1) {
            Log::Error("Failed to read texture width for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }
        if (stream.read(&height, 4, 1) != 1) {
            Log::Error("Failed to read texture height for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }
        if (stream.read(&textureByteCount, 4, 1) != 1) {
            Log::Error("Failed to read texture byte count for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }
        // In 64 bits, so a corrupt width and height cannot overflow into a small, matching count.
        if (width > kMaxFontTextureSize || height > kMaxFontTextureSize ||
            textureByteCount != std::uint64_t{width} * height || !stream.hasBytesFor(textureByteCount)) {
            Log::Error("Invalid texture size ({} by {}, {} bytes) for font '{}'.", width, height, textureByteCount, id);
            return fail(ErrorCode::InvalidData);
        }

        // Read texture data.
        auto textureData = std::make_unique<unsigned char[]>(textureByteCount);
        if (stream.read(textureData.get(), 1, textureByteCount) != textureByteCount) {
            Log::Error("Failed to read texture data for font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }

        // In bundle version 1.3 we added a format field
        unsigned int format = toUnderlying(BITMAP);
        if (bundle.getVersionMajor() >= 1 && bundle.getVersionMinor() >= 3 && stream.read(&format, 4, 1) != 1) {
            Log::Error("Failed to read the format of font '{}'.", id);
            return fail(ErrorCode::ReadFailed);
        }
        if (format != toUnderlying(BITMAP) && format != toUnderlying(DISTANCE_FIELD)) {
            Log::Error("Font '{}' has an unknown format ({}).", id, format);
            return fail(ErrorCode::InvalidData);
        }

        // Create the texture for the font.
        TexturePtr texture = Texture::create(Texture::ALPHA, width, height, textureData.get(), true);
        if (texture == nullptr) {
            Log::Error("Failed to create texture for font '{}'.", id);
            return fail(ErrorCode::GpuError);
        }

        // Create the font for this size
        FontPtr font = create(family, PLAIN, size, glyphs->get(), glyphCount, texture, static_cast<Format>(format));
        if (font) {
            font->_path = bundle.getPath();
            font->_id = id;
        }
        return font;
    }

    //----------------------------------------------------------------------------
    Core::Result<std::unique_ptr<Font::Glyph[]>> Font::readGlyphs(Stream& stream, unsigned int glyphCount,
                                                                  bool withMetrics, const std::string& id) noexcept {
        using Core::ErrorCode;
        using Core::fail;

        auto glyphs = std::make_unique<Glyph[]>(glyphCount);
        for (unsigned j = 0; j < glyphCount; j++) {
            Glyph& glyph = glyphs[j];
            if (stream.read(&glyph.code, 4, 1) != 1) {
                Log::Error("Failed to read glyph #{} code for font '{}'.", j, id);
                return fail(ErrorCode::ReadFailed);
            }
            if (stream.read(&glyph.width, 4, 1) != 1) {
                Log::Error("Failed to read glyph #{} width for font '{}'.", j, id);
                return fail(ErrorCode::ReadFailed);
            }
            if (!withMetrics) {
                // Fallback values for older GBP format.
                glyph.bearingX = 0;
                glyph.advance = glyph.width;
            } else if (stream.read(&glyph.bearingX, 4, 1) != 1) {
                Log::Error("Failed to read glyph #{} bearingX for font '{}'.", j, id);
                return fail(ErrorCode::ReadFailed);
            } else if (stream.read(&glyph.advance, 4, 1) != 1) {
                Log::Error("Failed to read glyph #{} advance for font '{}'.", j, id);
                return fail(ErrorCode::ReadFailed);
            }
            if (stream.read(&glyph.uvs, 4, 4) != 4) {
                Log::Error("Failed to read glyph #{} uvs for font '{}'.", j, id);
                return fail(ErrorCode::ReadFailed);
            }
        }
        return glyphs;
    }

    //----------------------------------------------------------------------------
    Font::~Font() = default;

    //----------------------------------------------------------------------------
    void Font::purgeUnused() noexcept {
        std::erase_if(g_fontCache, [](const std::weak_ptr<Font>& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    void Font::finalize() noexcept {
        g_fontCache.clear();
    }

    //----------------------------------------------------------------------------
    Core::Result<FontPtr> Font::create(const std::string& path, const std::string& id) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        // Search the font cache for a font with the given path and ID, and forget the fonts that were freed.
        std::erase_if(g_fontCache, [](const std::weak_ptr<Font>& cached) {
            return cached.expired();
        });
        for (const std::weak_ptr<Font>& cached : g_fontCache) {
            if (FontPtr font = cached.lock(); font && font->_path == path && (id.empty() || font->_id == id))
                return font;
        }

        // Load the bundle.
        const Core::Result<BundlePtr> loaded = Bundle::create(path);
        if (!loaded) {
            Log::Warning("Failed to load font bundle '{}'.", path);
            return Core::fail(loaded.error());
        }
        const BundlePtr& bundle = *loaded;

        // Without an id, the font is the first object in the bundle.
        const std::string fontId = id.empty() ? bundle->getObjectId(0) : id;
        if (fontId.empty()) {
            Log::Warning("Failed to load a font from '{}': the bundle is empty.", path);
            return Core::fail(Core::ErrorCode::NotFound);
        }

        Core::Result<FontPtr> font = createFromBundle(*bundle, fontId);
        if (font)
            g_fontCache.emplace_back(*font);
        return font;
    }

    //----------------------------------------------------------------------------
    FontPtr Font::create(const std::string& family, Style style, unsigned int size, Glyph* glyphs, int glyphCount,
                         const TexturePtr& texture, Font::Format format) noexcept {
        assert(glyphs);
        assert(texture);

        std::string defines{};
        if (format == DISTANCE_FIELD)
            defines = "DISTANCE_FIELD";

        // Default font shaders
        constexpr auto kFontVsh = "res/shaders/font.vert";
        constexpr auto kFontFsh = "res/shaders/font.frag";

        // Create the effect for the font's sprite batch.
        const Core::Result<EffectPtr> fontEffect = Effect::createFromFile(kFontVsh, kFontFsh, defines);
        if (!fontEffect) {
            Log::Warning("Failed to create effect for font.");
            return nullptr;
        }

        // Create batch for the font.
        auto batch = SpriteBatch::create(texture, fontEffect->get(), 128);

        if (batch == nullptr) {
            Log::Warning("Failed to create batch for font.");
            return nullptr;
        }

        // Add linear filtering for better font quality.
        Texture::Sampler* sampler = batch->getSampler();
        sampler->setFilterMode(Texture::LINEAR_MIPMAP_LINEAR, Texture::LINEAR);
        sampler->setWrapMode(Texture::CLAMP, Texture::CLAMP);

        // The font shares ownership of the texture, which must already be owned by a shared_ptr, as
        // every Texture::create makes it. A shared_ptr that does not own it would dangle.
        TexturePtr texturePtr = texture->weak_from_this().lock();
        if (!texturePtr) {
            Log::Error("Font '{}' needs a texture owned by a shared_ptr; this one is not.", family);
            return nullptr;
        }

        auto font = std::make_shared<Font>(Core::FactoryKey<Font>{});
        font->_format = format;
        font->_family = family;
        font->_style = style;
        font->_size = size;
        font->_texture = texturePtr;
        font->_batch = std::move(batch);

        // Copy the glyphs array.
        font->_glyphs = std::make_unique<Glyph[]>(glyphCount);
        std::memcpy(font->_glyphs.get(), glyphs, sizeof(Glyph) * glyphCount);
        font->_glyphCount = glyphCount;

        return font;
    }

    //----------------------------------------------------------------------------
    unsigned int Font::getSize(unsigned int index) const noexcept {
        assert(index <= _sizes.size());

        // index zero == this font
        return index == 0 ? _size : _sizes[index - 1]->_size;
    }

    //----------------------------------------------------------------------------
    unsigned int Font::getSizeCount() const noexcept {
        return _sizes.size() + 1;  // +1 for "this" font
    }

    //----------------------------------------------------------------------------
    bool Font::isCharacterSupported(int character) const noexcept {
        // TODO: Update this once we support unicode fonts
        int glyphIndex = character - 32;  // HACK for ASCII
        return (glyphIndex >= 0 && glyphIndex < (int)_glyphCount);
    }

    //----------------------------------------------------------------------------
    void Font::start() noexcept {
        // no-op : fonts now are lazily started on the first draw call
    }

    //----------------------------------------------------------------------------
    void Font::lazyStart() noexcept {
        if (_batch->isStarted())
            return;  // already started

        // Update the projection matrix for our batch to match the current viewport
        const Rectangle& vp = Game::getInstance()->getViewport();
        if (!vp.isEmpty()) {
            Matrix projectionMatrix = Matrix::createOrthographicOffCenter(vp.x, vp.width, vp.height, vp.y, 0, 1);
            _batch->setProjectionMatrix(projectionMatrix);
        }

        _batch->start();
    }

    //----------------------------------------------------------------------------
    void Font::finish() noexcept {
        // Finish any font batches that have been started
        if (_batch->isStarted())
            _batch->finish();

        for (auto& font : _sizes)
            if (font->_batch->isStarted())
                font->_batch->finish();
    }

    //----------------------------------------------------------------------------
    Font* Font::findClosestSize(int size) noexcept {
        if (size == (int)_size)
            return this;

        int diff = abs(size - (int)_size);
        Font* closest = this;
        for (size_t i = 0, count = _sizes.size(); i < count; ++i) {
            Font* f = _sizes[i].get();
            int d = abs(size - (int)f->_size);
            if (d < diff || (d == diff && f->_size > closest->_size))  // prefer scaling down instead of up
            {
                diff = d;
                closest = f;
            }
        }

        return closest;
    }

    //----------------------------------------------------------------------------
    const std::string& Font::terminated(std::string_view text) noexcept {
        // assign() reuses the capacity: text drawn every frame stops allocating once it has grown.
        _terminatedText.assign(text);
        return _terminatedText;
    }

    //----------------------------------------------------------------------------
    void Font::drawText(std::string_view text, int x, int y, const Vector4& color, unsigned int size,
                        bool rightToLeft) noexcept {
        drawTerminated(terminated(text), x, y, color, size, rightToLeft);
    }

    //----------------------------------------------------------------------------
    void Font::drawText(std::string_view text, const Rectangle& area, const Vector4& color, unsigned int size,
                        const TextLayout& layout) noexcept {
        drawTerminated(terminated(text), area, color, size, layout);
    }

    //----------------------------------------------------------------------------
    void Font::measureText(std::string_view text, unsigned int size, unsigned int* width,
                           unsigned int* height) noexcept {
        measureTerminated(terminated(text), size, width, height);
    }

    //----------------------------------------------------------------------------
    void Font::measureText(std::string_view text, const Rectangle& clip, unsigned int size, Rectangle* out,
                           const TextLayout& layout) noexcept {
        measureTerminated(terminated(text), clip, size, out, layout);
    }

    //----------------------------------------------------------------------------
    /** Whether a character separates words: a space, a tab or a line break. */
    static bool isDelimiter(char c) noexcept {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    //----------------------------------------------------------------------------
    /** Splits an alignment into its vertical and its horizontal part, top and left when it names none. */
    static std::pair<Font::Justify, Font::Justify> splitJustify(Font::Justify justify) noexcept {
        auto vAlign = static_cast<Font::Justify>(toUnderlying(justify) & 0xF0);
        auto hAlign = static_cast<Font::Justify>(toUnderlying(justify) & 0x0F);
        return {vAlign == Font::Justify{} ? Font::ALIGN_TOP : vAlign,
                hAlign == Font::Justify{} ? Font::ALIGN_LEFT : hAlign};
    }

    //----------------------------------------------------------------------------
    /** Returns the x of a line of the given width, aligned in an area. */
    static int alignedLineX(const Rectangle& area, unsigned int lineWidth, Font::Justify hAlign) noexcept {
        int hWhitespace = area.width - lineWidth;
        int x = area.x;
        if (hAlign == Font::ALIGN_HCENTER)
            x += hWhitespace / 2;
        else if (hAlign == Font::ALIGN_RIGHT)
            x += hWhitespace;
        return x;
    }

    //----------------------------------------------------------------------------
    /**
     * Where laying out text is: the word, the pen, and the lines of the text. Right-to-left text is
     * laid out a line at a time, backwards from its end.
     */
    struct Font::LayoutCursor {
        const char* token;
        int x;
        int y;
        unsigned int currentLineLength{0};
        std::vector<int>::const_iterator xPositions{};  // Where the next lines start, when aligned.
        std::vector<int>::const_iterator xPositionsEnd{};
        const char* lineStart{nullptr};                 // Right-to-left text: the first word of the line,
        unsigned int lineLength{0};                     // the length of the line from there,
        std::vector<TextLine>::const_iterator lines{};  // and the next lines.
        std::vector<TextLine>::const_iterator linesEnd{};

        // Moves the pen to the start of the next line, for a word that does not fit.
        void wrap(int areaX, unsigned int size, unsigned int tokenLength) noexcept {
            y += (int)size;
            currentLineLength = tokenLength;
            if (xPositions != xPositionsEnd)
                x = *xPositions++;
            else
                x = areaX;
        }

        // Right-to-left text: moves from the first word of the next line to its end, where drawing it
        // starts; returns false if there is none, as in empty text. The lines that end before the word
        // hold only spaces.
        [[nodiscard]] bool moveToLineEnd() noexcept {
            lineStart = token;
            for (; lines != linesEnd; ++lines) {
                const char* const lineEnd = lines->start + lines->length;
                if (lineEnd > lineStart) {
                    lineLength = static_cast<unsigned int>(lineEnd - lineStart);
                    token = lineEnd - 1;
                    ++lines;
                    return true;
                }
            }
            return false;
        }
    };

    //----------------------------------------------------------------------------
    Font* Font::sizedFor(unsigned int& size) noexcept {
        if (size == 0) {
            size = _size;
            return this;
        }
        // Delegate to closest sized font
        return findClosestSize(size);
    }

    //----------------------------------------------------------------------------
    void Font::drawGlyph(const Glyph& g, int x, int y, float scale, unsigned int size, const Vector4& color,
                         const Rectangle& clip) noexcept {
        if (getFormat() == DISTANCE_FIELD) {
            if (_cutoffParam == nullptr)
                _cutoffParam = _batch->getMaterial()->getParameter("u_cutoff");
            // TODO: Fix me so that smaller font are much smoother
            _cutoffParam->setVector2(Vector2(1.0, 1.0));
        }
        if (clip != Rectangle(0, 0, 0, 0)) {
            _batch->draw(x + (int)(g.bearingX * scale), y, g.width * scale, size, g.uvs[0], g.uvs[1], g.uvs[2],
                         g.uvs[3], color, clip);
        } else {
            _batch->draw(x + (int)(g.bearingX * scale), y, g.width * scale, size, g.uvs[0], g.uvs[1], g.uvs[2],
                         g.uvs[3], color);
        }
    }

    //----------------------------------------------------------------------------
    bool Font::moveOverWhitespace(char c, int lineStartX, unsigned int size, int* x, int* y) const noexcept {
        switch (c) {
            case ' ': *x += _glyphs[0].advance; return true;
            case '\r':
            case '\n':
                *y += size;
                *x = lineStartX;
                return true;
            case '\t': *x += _glyphs[0].advance * 4; return true;
            default: return false;
        }
    }

    //----------------------------------------------------------------------------
    void Font::drawCharacters(const char* chars, size_t length, bool backwards, int lineStartX, int* x, int* y,
                              const Vector4& color, unsigned int size, float scale, int spacing) noexcept {
        for (size_t n = 0; n < length; ++n) {
            const char c = chars[backwards ? length - 1 - n : n];
            if (moveOverWhitespace(c, lineStartX, size, x, y))
                continue;
            const int index = c - 32;  // HACK for ASCII
            if (index < 0 || index >= (int)_glyphCount)
                continue;
            const Glyph& g = _glyphs.get()[index];
            drawGlyph(g, *x, *y, scale, size, color, Rectangle(0, 0, 0, 0));
            *x += floor(g.advance * scale + spacing);
        }
    }

    //----------------------------------------------------------------------------
    void Font::drawTerminated(const std::string& text, int x, int y, const Vector4& color, unsigned int size,
                              bool rightToLeft) noexcept {
        assert(_size);
        if (Font* sized = sizedFor(size); sized != this) {
            sized->drawText(text, x, y, color, size, rightToLeft);
            return;
        }

        lazyStart();
        assert(_glyphs);
        assert(_batch);

        float scale = (float)size / _size;
        int spacing = (int)(size * _spacing);
        int xPos = x, yPos = y;
        if (!rightToLeft) {
            drawCharacters(text.c_str(), text.length(), false, x, &xPos, &yPos, color, size, scale, spacing);
            return;
        }

        // Right to left: a line at a time, each backwards.
        const char* cursor = text.c_str();
        while (true) {
            for (; isDelimiter(*cursor); ++cursor)
                std::ignore = moveOverWhitespace(*cursor, x, size, &xPos, &yPos);
            if (*cursor == 0)
                return;

            const size_t length = strcspn(cursor, "\r\n");
            drawCharacters(cursor, length, true, x, &xPos, &yPos, color, size, scale, spacing);
            cursor += length;
        }
    }

    //----------------------------------------------------------------------------
    void Font::drawText(std::string_view text, int x, int y, float red, float green, float blue, float alpha,
                        unsigned int size, bool rightToLeft) noexcept {
        drawText(text, x, y, Vector4(red, green, blue, alpha), size, rightToLeft);
    }

    //----------------------------------------------------------------------------
    Font::LayoutCursor Font::startLayout(const std::string& text, const Rectangle& area, unsigned int size,
                                         Justify justify, bool wrap, bool rightToLeft, std::vector<int>& xPositions,
                                         std::vector<TextLine>& lines) noexcept {
        xPositions.clear();
        lines.clear();
        LayoutCursor cursor{.token = text.c_str(), .x = static_cast<int>(area.x), .y = static_cast<int>(area.y)};
        getMeasurementInfo(text, area, size, justify, wrap, rightToLeft, &xPositions, &cursor.y, &lines);

        cursor.xPositions = xPositions.begin();
        cursor.xPositionsEnd = xPositions.end();
        if (cursor.xPositions != cursor.xPositionsEnd)
            cursor.x = *cursor.xPositions++;

        cursor.lines = lines.begin();
        cursor.linesEnd = lines.end();
        if (rightToLeft) {
            // Lines are laid out backwards, to their first word: go to that of the first line.
            for (; isDelimiter(*cursor.token); ++cursor.token) {
                if (*cursor.token == '\r' || *cursor.token == '\n')
                    cursor.y += (int)size;
            }
            if (!cursor.moveToLineEnd())
                cursor.token = text.c_str() + text.length();  // nothing to lay out
        }
        return cursor;
    }

    //----------------------------------------------------------------------------
    Font::TextToken Font::readToken(LayoutCursor& cursor, bool rightToLeft, unsigned int size, float scale) noexcept {
        if (!rightToLeft) {
            const auto length = (unsigned int)strcspn(cursor.token, " \r\n\t");
            return {length, getTokenWidth(cursor.token, length, size, scale), 0, 1};
        }
        const unsigned int length = getReversedTokenLength(cursor.token, cursor.lineStart);
        cursor.currentLineLength += length;
        cursor.token -= (length - 1);
        return {length, getTokenWidth(cursor.token, length, size, scale), static_cast<int>(length) - 1, -1};
    }

    //----------------------------------------------------------------------------
    bool Font::drawToken(LayoutCursor& cursor, const TextToken& word, const Rectangle& area, const Vector4& color,
                         unsigned int size, float scale, bool draw, const Rectangle& clip) noexcept {
        assert(_glyphs);
        assert(_batch);
        const int spacing = (int)(size * _spacing);
        for (int i = word.start; i >= 0 && i < static_cast<int>(word.length); i += word.step) {
            const int glyphIndex = cursor.token[i] - 32;  // HACK for ASCII
            if (glyphIndex < 0 || glyphIndex >= (int)_glyphCount)
                continue;

            const Glyph& g = _glyphs[glyphIndex];
            // Truncate this line and go on to the next one.
            if (cursor.x + (int)(g.advance * scale) > area.x + area.width)
                return true;
            if (draw && cursor.x >= (int)area.x)
                drawGlyph(g, cursor.x, cursor.y, scale, size, color, clip);
            cursor.x += (int)(g.advance) * scale + spacing;
        }
        return false;
    }

    //----------------------------------------------------------------------------
    bool Font::startNextRtlLine(LayoutCursor& cursor, int areaX, unsigned int size) noexcept {
        // Handle the delimiters going forwards.
        const int y = cursor.y;
        if (!handleDelimiters(&cursor.token, size, 1, areaX, &cursor.x, &cursor.y, &cursor.currentLineLength,
                              &cursor.xPositions, cursor.xPositionsEnd))
            return false;

        // After a line break, the delimiters are the line's indentation, which its length leaves out.
        if (cursor.y != y)
            cursor.currentLineLength = 0;

        return cursor.moveToLineEnd();
    }

    //----------------------------------------------------------------------------
    void Font::drawTerminated(const std::string& text, const Rectangle& area, const Vector4& color, unsigned int size,
                              const TextLayout& layout) noexcept {
        assert(_size);
        const auto& [justify, wrap, rightToLeft, clip, ignoreClip] = layout;
        if (Font* sized = sizedFor(size); sized != this) {
            sized->drawText(text, area, color, size, layout);
            return;
        }

        lazyStart();

        float scale = (float)size / _size;
        const float areaHeight = area.height - size;
        LayoutCursor cursor = startLayout(text, area, size, justify, wrap, rightToLeft, _drawXPositions, _drawLines);

        while (cursor.token[0] != 0) {
            // Handle delimiters until next token.
            if (!handleDelimiters(&cursor.token, size, rightToLeft ? -1 : 1, area.x, &cursor.x, &cursor.y,
                                  &cursor.currentLineLength, &cursor.xPositions, cursor.xPositionsEnd))
                break;

            const TextToken word = readToken(cursor, rightToLeft, size, scale);

            // Wrap if necessary.
            if (wrap && (cursor.x + (int)word.width > area.x + area.width ||
                         (rightToLeft && cursor.currentLineLength > cursor.lineLength)))
                cursor.wrap(area.x, size, word.length);

            // Skip drawing until line break or wrap; truncate below area's vertical limit.
            const bool draw = cursor.y >= static_cast<int>(area.y - size);
            if (draw && cursor.y > area.y + areaHeight)
                break;

            const bool truncated = drawToken(cursor, word, area, color, size, scale, draw, clip);

            if (!rightToLeft) {
                // After a truncated word, skip the rest of its line, to the first token of the next one.
                cursor.token += truncated ? strcspn(cursor.token, "\n") : word.length;
            } else if (!truncated && cursor.token != cursor.lineStart) {
                cursor.token--;
            } else {
                // The line is done: on to the next.
                cursor.token = cursor.lineStart + cursor.lineLength;
                if (!startNextRtlLine(cursor, area.x, size))
                    break;
            }
        }
    }

    //----------------------------------------------------------------------------
    void Font::measureTerminated(const std::string& text, unsigned int size, unsigned int* width,
                                 unsigned int* height) noexcept {
        assert(_size);
        assert(width);
        assert(height);

        if (size == 0) {
            size = _size;
        } else {
            // Delegate to closest sized font
            Font* f = findClosestSize(size);
            if (f != this) {
                f->measureText(text, size, width, height);
                return;
            }
        }

        const size_t length = text.length();
        if (length == 0) {
            *width = 0;
            *height = 0;
            return;
        }

        float scale = (float)size / _size;
        const char* token = text.c_str();

        *width = 0;
        *height = size;

        // Measure a line at a time.
        while (token[0] != 0) {
            while (token[0] == '\n') {
                *height += size;
                ++token;
            }

            unsigned int tokenLength = (unsigned int)strcspn(token, "\n");
            unsigned int tokenWidth = getTokenWidth(token, tokenLength, size, scale);
            if (tokenWidth > *width) {
                *width = tokenWidth;
            }

            token += tokenLength;
        }
    }

    //----------------------------------------------------------------------------
    int Font::measureWrappedLines(const char* token, const Rectangle& clip, unsigned int size, float scale,
                                  Justify hAlign) noexcept {
        std::vector<bool>& emptyLines = _measureEmptyLines;
        std::vector<Vector2>& lines = _measureLines;
        int yPos = clip.y + size;
        unsigned int lineWidth = 0;
        unsigned int delimWidth = 0;
        while (token[0] != 0) {
            // Handle delimiters until next token.
            for (; isDelimiter(token[0]); ++token) {
                if (token[0] == ' ') {
                    delimWidth += _glyphs[0].advance;
                    continue;
                }
                if (token[0] == '\t') {
                    delimWidth += _glyphs[0].advance * 4;
                    continue;
                }

                // Add line-height to vertical cursor, and record the line: its size, or that it is empty.
                yPos += size;
                emptyLines.push_back(lineWidth == 0);
                lines.emplace_back(lineWidth > 0 ? Vector2(alignedLineX(clip, lineWidth, hAlign), lineWidth)
                                                 : Vector2(FLT_MAX, 0));
                lineWidth = 0;
                delimWidth = 0;
            }
            if (token[0] == 0)
                break;

            // Measure the next token, and wrap if necessary.
            auto tokenLength = (unsigned int)strcspn(token, " \r\n\t");
            unsigned int tokenWidth = getTokenWidth(token, tokenLength, size, scale);
            if (lineWidth + tokenWidth + delimWidth > clip.width) {
                // Add line-height to vertical cursor, and record this line's size.
                yPos += size;
                emptyLines.push_back(false);
                lines.emplace_back(Vector2(alignedLineX(clip, lineWidth, hAlign), lineWidth));
                lineWidth = 0;
            } else {
                lineWidth += delimWidth;
            }

            delimWidth = 0;
            lineWidth += tokenWidth;
            token += tokenLength;
        }

        // Record the size of the last line.
        lines.emplace_back(Vector2(alignedLineX(clip, lineWidth, hAlign), lineWidth));
        return yPos;
    }

    //----------------------------------------------------------------------------
    int Font::measureWholeLines(const char* token, const Rectangle& clip, unsigned int size, float scale,
                                Justify hAlign) noexcept {
        int yPos = clip.y + size;
        int emptyLinesCount = 0;
        while (token[0] != 0) {
            // Handle any number of consecutive newlines.
            bool nextLine = true;
            for (; token[0] == '\n'; ++token) {
                if (nextLine) {
                    // Add line-height to vertical cursor.
                    yPos += size * (emptyLinesCount + 1);
                    nextLine = false;
                    emptyLinesCount = 0;
                    _measureEmptyLines.push_back(false);
                } else {
                    // Record the existence of an empty line.
                    ++emptyLinesCount;
                    _measureEmptyLines.push_back(true);
                    _measureLines.emplace_back(Vector2(FLT_MAX, 0));
                }
            }

            // Measure the next line, and record its size.
            auto tokenLength = (unsigned int)strcspn(token, "\n");
            unsigned int lineWidth = getTokenWidth(token, tokenLength, size, scale);
            _measureLines.emplace_back(Vector2(alignedLineX(clip, lineWidth, hAlign), lineWidth));
            token += tokenLength;
        }

        yPos += size;
        return yPos;
    }

    //----------------------------------------------------------------------------
    int Font::clipLinesBelow(float overflow, unsigned int size, int* height) const noexcept {
        int clipped = overflow / size + 1;
        if (clipped <= 0)
            return 0;

        // Also need to crop empty lines above non-empty lines that have been clipped.
        for (size_t i = _measureEmptyLines.size() - clipped; i < _measureEmptyLines.size() && _measureEmptyLines[i];
             ++i)
            *height -= size;
        *height -= size * clipped;
        return clipped;
    }

    //----------------------------------------------------------------------------
    void Font::placeMeasuredLines(const Rectangle& clip, unsigned int size, int yPos, Justify vAlign, bool ignoreClip,
                                  Rectangle* out) const noexcept {
        const std::vector<Vector2>& lines = _measureLines;
        const float viewportHeight = clip.height;
        int y = clip.y;
        int height = yPos - clip.y;

        // Calculate top of text without clipping.
        int vWhitespace = viewportHeight - height;
        if (vAlign == ALIGN_VCENTER)
            y += vWhitespace / 2;
        else if (vAlign == ALIGN_BOTTOM)
            y += vWhitespace;

        // Trim rect to fit text that would actually be drawn within the given clip.
        int clippedTop = 0;
        int clippedBottom = 0;
        if (!ignoreClip && y >= clip.y) {
            // Text goes off the bottom of the clip.
            clippedBottom = clipLinesBelow(height - viewportHeight, size, &height);
        } else if (!ignoreClip) {
            // Text goes above the top of the clip.
            clippedTop = (clip.y - y) / size + 1;
            if (clippedTop < 0)
                clippedTop = 0;

            // Also need to crop empty lines below non-empty lines that have been clipped.
            for (size_t i = clippedTop; i < _measureEmptyLines.size() && _measureEmptyLines[i]; ++i) {
                y += size;
                height -= size;
            }

            // Centered, lines may be clipped off the bottom as well.
            if (vAlign == ALIGN_VCENTER)
                // NOLINTNEXTLINE(bugprone-integer-division): half the whitespace in whole pixels
                clippedBottom = clipLinesBelow(height - viewportHeight + vWhitespace / 2 + 0.01f, size, &height);

            y = y + size * clippedTop;
            height = height - size * clippedTop;
        }

        // Determine left-most x coordinate and largest width out of lines that have not been clipped.
        int x = INT_MAX;
        unsigned int width = 0;
        for (int i = clippedTop; i < static_cast<int>(lines.size()) - clippedBottom; ++i) {
            if (lines[i].x < x)
                x = lines[i].x;
            if (lines[i].y > width)
                width = lines[i].y;
        }

        if (ignoreClip) {
            out->x = x;
            out->y = y;
            out->width = width;
            out->height = height;
            return;
        }
        // Guarantee that the output rect will fit within the clip.
        out->x = (x >= clip.x) ? x : clip.x;
        out->y = (y >= clip.y) ? y : clip.y;
        out->width = (width <= clip.width) ? width : clip.width;
        out->height = (height <= viewportHeight) ? height : viewportHeight;
    }

    //----------------------------------------------------------------------------
    void Font::measureTerminated(const std::string& text, const Rectangle& clip, unsigned int size, Rectangle* out,
                                 const TextLayout& layout) noexcept {
        assert(_size);
        assert(out);
        if (Font* sized = sizedFor(size); sized != this) {
            sized->measureText(text, clip, size, out, layout);
            return;
        }

        if (text.empty()) {
            out->set(0, 0, 0, 0);
            return;
        }

        const auto [vAlign, hAlign] = splitJustify(layout.justify);
        float scale = (float)size / _size;
        _measureEmptyLines.clear();
        _measureLines.clear();
        const int yPos = layout.wrap ? measureWrappedLines(text.c_str(), clip, size, scale, hAlign)
                                     : measureWholeLines(text.c_str(), clip, size, scale, hAlign);
        placeMeasuredLines(clip, size, yPos, vAlign, layout.ignoreClip, out);
    }

    //----------------------------------------------------------------------------
    void Font::addWrappedLineInfo(const char* token, const Rectangle& area, unsigned int size, float scale,
                                  Justify hAlign, bool rightToLeft, std::vector<int>* xPositions, int* yPosition,
                                  std::vector<TextLine>* lines) noexcept {
        // Go a word at a time.
        int lineWidth = 0;
        int delimWidth = 0;
        TextLine line{.start = token, .length = 0};
        while (token[0] != 0) {
            // Handle delimiters until next token.
            for (; isDelimiter(token[0]); ++token) {
                if (token[0] == ' ' || token[0] == '\t') {
                    delimWidth += token[0] == ' ' ? _glyphs[0].advance : _glyphs[0].advance * 4;
                    line.length++;
                    continue;
                }
                *yPosition += size;
                if (lineWidth > 0)
                    addLineInfo(area, lineWidth, line, hAlign, xPositions, lines, rightToLeft);
                lineWidth = 0;
                line = {.start = token + 1, .length = 0};
                delimWidth = 0;
            }
            if (token[0] == 0)
                break;

            auto tokenLength = (unsigned int)strcspn(token, " \r\n\t");
            unsigned int tokenWidth = getTokenWidth(token, tokenLength, size, scale);

            // Wrap if necessary.
            if (lineWidth + tokenWidth + delimWidth > area.width) {
                *yPosition += size;

                // Push position of current line, without the space after it, and move the token to the
                // next line. The current line is empty when its first word does not fit.
                if (line.length > 0)
                    line.length--;
                addLineInfo(area, lineWidth, line, hAlign, xPositions, lines, rightToLeft);
                lineWidth = 0;
                line = {.start = token, .length = 0};
                delimWidth = 0;
            } else {
                lineWidth += delimWidth;
                delimWidth = 0;
            }

            lineWidth += tokenWidth;
            line.length += tokenLength;
            token += tokenLength;
        }

        // Calculation of final horizontal position.
        addLineInfo(area, lineWidth, line, hAlign, xPositions, lines, rightToLeft);
    }

    //----------------------------------------------------------------------------
    void Font::addWholeLineInfo(const char* token, const Rectangle& area, unsigned int size, float scale,
                                Justify hAlign, bool rightToLeft, std::vector<int>* xPositions, int* yPosition,
                                std::vector<TextLine>* lines) noexcept {
        // Go a line at a time.
        while (token[0] != 0) {
            for (; token[0] == '\n'; ++token)
                *yPosition += size;

            auto tokenLength = (unsigned int)strcspn(token, "\n");
            if (tokenLength == 0)
                tokenLength = (unsigned int)strlen(token);

            const int wholeLineWidth = getTokenWidth(token, tokenLength, size, scale);
            addLineInfo(area, wholeLineWidth, {.start = token, .length = tokenLength}, hAlign, xPositions, lines,
                        rightToLeft);

            token += tokenLength;
        }
    }

    //----------------------------------------------------------------------------
    void Font::getMeasurementInfo(const std::string& text, const Rectangle& area, unsigned int size, Justify justify,
                                  bool wrap, bool rightToLeft, std::vector<int>* xPositions, int* yPosition,
                                  std::vector<TextLine>* lines) noexcept {
        assert(_size);
        assert(yPosition);

        if (size == 0)
            size = _size;

        // For alignments other than top-left, need to calculate the y position to begin drawing from
        // and the starting x position of each line.  For right-to-left text, need to determine
        // where each line is in the text.
        const auto [vAlign, hAlign] = splitJustify(justify);
        if (vAlign == ALIGN_TOP && hAlign == ALIGN_LEFT && !rightToLeft)
            return;

        float scale = (float)size / _size;
        if (wrap)
            addWrappedLineInfo(text.c_str(), area, size, scale, hAlign, rightToLeft, xPositions, yPosition, lines);
        else
            addWholeLineInfo(text.c_str(), area, size, scale, hAlign, rightToLeft, xPositions, yPosition, lines);

        if (vAlign == ALIGN_TOP) {
            *yPosition = area.y;
            return;
        }

        // Final calculation of vertical position.
        const float areaHeight = area.height - size;
        int textHeight = *yPosition - area.y;
        int vWhiteSpace = areaHeight - textHeight;
        if (vAlign == ALIGN_VCENTER)
            *yPosition = area.y + vWhiteSpace / 2;  // NOLINT(bugprone-integer-division): whole pixels
        else if (vAlign == ALIGN_BOTTOM)
            *yPosition = area.y + vWhiteSpace;
    }

    //----------------------------------------------------------------------------
    int Font::getIndexAtLocation(std::string_view text, const Rectangle& clip, unsigned int size,
                                 const Vector2& inLocation, Vector2* outLocation, Justify justify, bool wrap,
                                 bool rightToLeft) noexcept {
        return getIndexOrLocation(terminated(text), clip, size, inLocation, outLocation, -1, justify, wrap,
                                  rightToLeft);
    }

    //----------------------------------------------------------------------------
    void Font::getLocationAtIndex(std::string_view text, const Rectangle& clip, unsigned int size, Vector2* outLocation,
                                  const unsigned int destIndex, Justify justify, bool wrap, bool rightToLeft) noexcept {
        std::ignore = getIndexOrLocation(terminated(text), clip, size, *outLocation, outLocation,
                                         static_cast<int>(destIndex), justify, wrap, rightToLeft);
    }

    //----------------------------------------------------------------------------
    /** Whether an index is reached, or a location is left of the given right edge on the line at x, y. */
    static bool reachedAt(const Vector2& inLocation, int destIndex, unsigned int charIndex, int x, int y, float right,
                          unsigned int size) noexcept {
        return destIndex == (int)charIndex || (destIndex == -1 && inLocation.x >= x && inLocation.x < right &&
                                               inLocation.y >= y && inLocation.y < y + size);
    }

    //----------------------------------------------------------------------------
    Font::TokenWalk Font::locateInToken(LayoutCursor& cursor, const TextToken& word, const Rectangle& area,
                                        unsigned int size, float scale, int spacing, const Vector2& inLocation,
                                        int destIndex, unsigned int& charIndex) noexcept {
        for (int i = word.start; i >= 0 && i < static_cast<int>(word.length); i += word.step) {
            const int glyphIndex = cursor.token[i] - 32;  // HACK for ASCII
            if (glyphIndex < 0 || glyphIndex >= (int)_glyphCount)
                continue;

            const Glyph& g = _glyphs[glyphIndex];
            // Truncate this line and go on to the next one.
            if (cursor.x + (int)(g.advance * scale) > area.x + area.width)
                return TokenWalk::Truncated;

            // Check against inLocation.
            //  Note: g.width is smaller than g.advance, so if I only check against g.width, I
            //  will miss locations towards the right of the character.
            if (reachedAt(inLocation, destIndex, charIndex, cursor.x, cursor.y,
                          std::floor(cursor.x + g.advance * scale + spacing), size))
                return TokenWalk::Found;

            cursor.x += floor(g.advance * scale + spacing);
            charIndex++;
        }
        return TokenWalk::Walked;
    }

    //----------------------------------------------------------------------------
    int Font::getIndexOrLocation(const std::string& text, const Rectangle& area, unsigned int size,
                                 const Vector2& inLocation, Vector2* outLocation, const int destIndex, Justify justify,
                                 bool wrap, bool rightToLeft) noexcept {
        assert(_size);
        assert(outLocation);
        if (Font* sized = sizedFor(size); sized != this)
            return sized->getIndexOrLocation(text, area, size, inLocation, outLocation, destIndex, justify, wrap,
                                             rightToLeft);

        // Essentially need to measure text until we reach inLocation.
        float scale = (float)size / _size;
        int spacing = (int)(size * _spacing);
        const float areaHeight = area.height - size;
        std::vector<int> xPositions;
        std::vector<TextLine> lines;
        LayoutCursor cursor = startLayout(text, area, size, justify, wrap, rightToLeft, xPositions, lines);

        unsigned int charIndex = 0;
        // Whether the index, or the location before the given right edge, is where the pen is.
        const auto reached = [&](float right) {
            return reachedAt(inLocation, destIndex, charIndex, cursor.x, cursor.y, right, size);
        };
        const auto found = [&]() {
            outLocation->x = cursor.x;
            outLocation->y = cursor.y;
            return static_cast<int>(charIndex);
        };

        while (cursor.token[0] != 0) {
            // Handle delimiters until next token.
            unsigned int delimLength = 0;
            const int result =
                destIndex == -1
                    ? handleDelimiters(&cursor.token, size, rightToLeft ? -1 : 1, area.x, &cursor.x, &cursor.y,
                                       &delimLength, &cursor.xPositions, cursor.xPositionsEnd, &charIndex, &inLocation)
                    : handleDelimiters(&cursor.token, size, rightToLeft ? -1 : 1, area.x, &cursor.x, &cursor.y,
                                       &delimLength, &cursor.xPositions, cursor.xPositionsEnd, &charIndex, nullptr,
                                       charIndex, destIndex);
            cursor.currentLineLength += delimLength;
            if (result == 0 || result == 2 || reached(static_cast<float>(cursor.x + spacing)))
                return found();

            const TextToken word = readToken(cursor, rightToLeft, size, scale);
            if (rightToLeft)
                charIndex += word.length;

            // Wrap if necessary.
            if (wrap && (cursor.x + (int)word.width > area.x + area.width ||
                         (rightToLeft && cursor.currentLineLength > cursor.lineLength)))
                cursor.wrap(area.x, size, word.length);

            if (cursor.y > area.y + areaHeight)
                break;

            const TokenWalk walk =
                locateInToken(cursor, word, area, size, scale, spacing, inLocation, destIndex, charIndex);
            if (walk == TokenWalk::Found)
                return found();
            const bool truncated = walk == TokenWalk::Truncated;

            if (!rightToLeft && !truncated) {
                cursor.token += word.length;
            } else if (!rightToLeft) {
                // Skip the rest of this line, to the first token of the next one.
                const auto restOfLine = static_cast<unsigned int>(strcspn(cursor.token, "\n"));
                cursor.token += restOfLine;
                charIndex += restOfLine;
            } else if (!truncated && cursor.token != cursor.lineStart) {
                cursor.token--;
            } else {
                // The line is done: on to the next.
                cursor.token = cursor.lineStart + cursor.lineLength;
                if (!startNextRtlLine(cursor, area.x, size))
                    break;
                if (!truncated)
                    charIndex += cursor.currentLineLength + word.length;
            }
        }

        if (reached(static_cast<float>(cursor.x + spacing)))
            return found();
        return -1;
    }

    //----------------------------------------------------------------------------
    unsigned int Font::getTokenWidth(const char* token, unsigned int length, unsigned int size, float scale) noexcept {
        assert(_glyphs);

        if (size == 0)
            size = _size;

        int spacing = (int)(size * _spacing);

        // Calculate width of word or line.
        unsigned int tokenWidth = 0;
        for (size_t i = 0; i < length; ++i) {
            char c = token[i];
            switch (c) {
                case ' ': tokenWidth += _glyphs[0].advance; break;
                case '\t': tokenWidth += _glyphs[0].advance * 4; break;
                default:
                    int glyphIndex = c - 32;
                    if (glyphIndex >= 0 && glyphIndex < (int)_glyphCount) {
                        Glyph& g = _glyphs[glyphIndex];
                        tokenWidth += floor(g.advance * scale + spacing);
                    }
                    break;
            }
        }

        return tokenWidth;
    }

    //----------------------------------------------------------------------------
    unsigned int Font::getReversedTokenLength(const char* token, const char* bufStart) noexcept {
        const char* cursor = token;
        char c = cursor[0];
        unsigned int length = 0;

        while (cursor != bufStart && c != ' ' && c != '\r' && c != '\n' && c != '\t') {
            length++;
            cursor--;
            c = cursor[0];
        }

        if (cursor == bufStart) {
            length++;
        }

        return length;
    }

    //----------------------------------------------------------------------------
    int Font::handleDelimiters(const char** token, const unsigned int size, const int iteration, const int areaX,
                               int* xPos, int* yPos, unsigned int* lineLength,
                               std::vector<int>::const_iterator* xPositionsIt,
                               std::vector<int>::const_iterator xPositionsEnd, unsigned int* charIndex,
                               const Vector2* stopAtPosition, const int currentIndex, const int destIndex) noexcept {
        assert(token);
        assert(*token);
        assert(xPos);
        assert(yPos);
        assert(lineLength);
        assert(xPositionsIt);

        char delimiter = *token[0];
        bool nextLine = true;
        while (delimiter == ' ' || delimiter == '\t' || delimiter == '\r' || delimiter == '\n' || delimiter == 0) {
            if ((stopAtPosition && stopAtPosition->x >= *xPos && stopAtPosition->x < *xPos + ((int)size >> 1) &&
                 stopAtPosition->y >= *yPos && stopAtPosition->y < *yPos + (int)size) ||
                (currentIndex >= 0 && destIndex >= 0 && currentIndex + (int)*lineLength == destIndex)) {
                // Success + stopAtPosition was reached.
                return 2;
            }

            switch (delimiter) {
                case ' ':
                    *xPos += _glyphs[0].advance;
                    (*lineLength)++;
                    if (charIndex) {
                        (*charIndex)++;
                    }
                    break;
                case '\r':
                case '\n':
                    *yPos += size;

                    // Only use next xPos for first newline character (in case of multiple consecutive newlines).
                    if (nextLine) {
                        if (*xPositionsIt != xPositionsEnd) {
                            *xPos = **xPositionsIt;
                            (*xPositionsIt)++;
                        } else {
                            *xPos = areaX;
                        }
                        nextLine = false;
                        *lineLength = 0;
                        if (charIndex) {
                            (*charIndex)++;
                        }
                    }
                    break;
                case '\t':
                    *xPos += _glyphs[0].advance * 4;
                    (*lineLength)++;
                    if (charIndex) {
                        (*charIndex)++;
                    }
                    break;
                case 0:
                    // EOF reached.
                    return 0;
            }

            *token += iteration;
            delimiter = *token[0];
        }

        // Success.
        return 1;
    }

    //----------------------------------------------------------------------------
    void Font::addLineInfo(const Rectangle& area, int lineWidth, TextLine line, Justify hAlign,
                           std::vector<int>* xPositions, std::vector<TextLine>* lines, bool rightToLeft) noexcept {
        int hWhitespace = area.width - lineWidth;
        if (hAlign == ALIGN_HCENTER) {
            assert(xPositions);
            (*xPositions).push_back(area.x + hWhitespace / 2);
        } else if (hAlign == ALIGN_RIGHT) {
            assert(xPositions);
            (*xPositions).push_back(area.x + hWhitespace);
        }

        if (rightToLeft) {
            assert(lines);
            (*lines).push_back(line);
        }
    }

    //----------------------------------------------------------------------------
    SpriteBatch* Font::getSpriteBatch(unsigned int size) const noexcept {
        if (size == 0)
            return _batch.get();

        // Find the closest sized child font
        return const_cast<Font*>(this)->findClosestSize(size)->_batch.get();
    }

    //----------------------------------------------------------------------------
    Font::Justify Font::getJustify(std::string_view justify) noexcept {
        if (justify.empty()) {
            return Font::ALIGN_TOP_LEFT;
        }

        // Static lookup table for case-insensitive string to enum mapping
        static const std::unordered_map<std::string, Font::Justify> justifyMap = {
            {"align_left", Font::ALIGN_LEFT},
            {"align_hcenter", Font::ALIGN_HCENTER},
            {"align_right", Font::ALIGN_RIGHT},
            {"align_top", Font::ALIGN_TOP},
            {"align_vcenter", Font::ALIGN_VCENTER},
            {"align_bottom", Font::ALIGN_BOTTOM},
            {"align_top_left", Font::ALIGN_TOP_LEFT},
            {"align_vcenter_left", Font::ALIGN_VCENTER_LEFT},
            {"align_bottom_left", Font::ALIGN_BOTTOM_LEFT},
            {"align_top_hcenter", Font::ALIGN_TOP_HCENTER},
            {"align_vcenter_hcenter", Font::ALIGN_VCENTER_HCENTER},
            {"align_bottom_hcenter", Font::ALIGN_BOTTOM_HCENTER},
            {"align_top_right", Font::ALIGN_TOP_RIGHT},
            {"align_vcenter_right", Font::ALIGN_VCENTER_RIGHT},
            {"align_bottom_right", Font::ALIGN_BOTTOM_RIGHT}};

        // Convert input to lowercase for case-insensitive comparison
        std::string lowerJustify(justify);
        std::transform(lowerJustify.begin(), lowerJustify.end(), lowerJustify.begin(), [](auto c) {
            return std::tolower(c);
        });

        // Look up the value in the map
        auto it = justifyMap.find(lowerJustify);
        if (it != justifyMap.end()) {
            return it->second;
        }

        // Default case - log warning and return default value
        Log::Warning("Invalid alignment string: '{}'. Defaulting to ALIGN_TOP_LEFT.", justify);
        return Font::ALIGN_TOP_LEFT;
    }

}  // namespace OnePlay::UI

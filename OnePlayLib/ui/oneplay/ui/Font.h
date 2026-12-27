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
#pragma once

#include <oneplay/Base.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Flags.h>
#include <oneplay/core/Result.h>
#include <oneplay/graphics/SpriteBatch.h>

#include <memory>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Scenes {
    class Bundle;
}  // namespace OnePlay::Scenes

namespace OnePlay::UI {

    class Font;

    /** Shared pointer type for Font. */
    using FontPtr = std::shared_ptr<Font>;

    /**
     * Defines a font for text rendering.
     *
     * @note Font uses std::shared_ptr for memory management.
     */
    class Font : public std::enable_shared_from_this<Font> {
        friend class UIController;
        friend class Text;
        friend class TextBox;
        friend struct FontTestAccess;  // tests/unit/UiTests.cpp: a font without a GPU

    public:
        /**
         * Defines the set of allowable font styles.
         */
        enum class Style : uint8_t { PLAIN = 0, BOLD = 1, ITALIC = 2, BOLD_ITALIC = 4 };
        using enum Style;

        /**
         * Defines the set of allowable alignments when drawing text.
         */
        enum class Justify : std::uint8_t {
            ALIGN_LEFT = 0x01,
            ALIGN_HCENTER = 0x02,
            ALIGN_RIGHT = 0x04,
            ALIGN_TOP = 0x10,
            ALIGN_VCENTER = 0x20,
            ALIGN_BOTTOM = 0x40,
            ALIGN_TOP_LEFT = ALIGN_TOP | ALIGN_LEFT,
            ALIGN_VCENTER_LEFT = ALIGN_VCENTER | ALIGN_LEFT,
            ALIGN_BOTTOM_LEFT = ALIGN_BOTTOM | ALIGN_LEFT,
            ALIGN_TOP_HCENTER = ALIGN_TOP | ALIGN_HCENTER,
            ALIGN_VCENTER_HCENTER = ALIGN_VCENTER | ALIGN_HCENTER,
            ALIGN_BOTTOM_HCENTER = ALIGN_BOTTOM | ALIGN_HCENTER,
            ALIGN_TOP_RIGHT = ALIGN_TOP | ALIGN_RIGHT,
            ALIGN_VCENTER_RIGHT = ALIGN_VCENTER | ALIGN_RIGHT,
            ALIGN_BOTTOM_RIGHT = ALIGN_BOTTOM | ALIGN_RIGHT
        };
        using enum Justify;

        /**
         * How drawText and measureText lay text out in an area:
         *
         *     font->drawText(text, area, color, 0, {.justify = Font::ALIGN_VCENTER_HCENTER, .wrap = false});
         */
        struct TextLayout {
            Justify justify{ALIGN_TOP_LEFT};  ///< Where the text goes in the area.
            bool wrap{true};                  ///< Wrap lines to the area's width.
            bool rightToLeft{false};          ///< Draw from right to left.
            Graphics::Rectangle clip{};       ///< drawText: also clip to this region; empty for none.
            bool ignoreClip{false};           ///< measureText: measure all the text, not only what fits.
        };

        /** A set of justification bits. */
        using Justification = Core::Flags<Justify>;

        [[nodiscard]] friend constexpr Justification operator|(Justify a, Justify b) noexcept {
            return Justification(a) | b;
        }

        /**
         * Defines the format of the font.
         */
        enum class Format : uint8_t { BITMAP = 0, DISTANCE_FIELD = 1 };
        using enum Format;

        /**
         * Forgets the cached fonts that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        ~Font();

        /**
         * Constructor.
         *
         * @param key Only Font's own factories can make it.
         */
        explicit Font(Core::FactoryKey<Font> /*key*/) noexcept {}

        /**
         * Creates a font from the given bundle.
         *
         * If the 'id' parameter is nullptr, it is assumed that the Bundle at 'path'
         * contains exactly one Font resource. If the Bundle does not meet this criteria,
         * nullptr is returned.
         *
         * If a font for the given path has already been loaded, the existing font will be
         * returned with its reference count increased.
         *
         * @param path The path to a bundle file containing a font resource.
         * @param id An optional ID of the font resource within the bundle (nullptr for the first/only resource).
         *
         * @return The font; or why it could not be loaded: an error of Bundle::create, NotFound
         *         (no font with that id), InvalidData or ReadFailed (a corrupt font), or GpuError.
         *         The details are logged.
         */
        [[nodiscard]] static Core::Result<FontPtr> create(const std::string& path,
                                                          const std::string& id = kEmptyString) noexcept;

        /**
         * Gets the font size (max height of glyphs) in pixels, at the specified index.
         *
         * The Font class can store multiple sizes of glyphs for a font. The number of font
         * sizes stored can be retrieved via getSizeCount.
         *
         * @param index Index of the size to returned (default is 0).
         * @see getSizeCount
         */
        [[nodiscard]] unsigned int getSize(unsigned int index = 0) const noexcept;

        /**
         * Returns the number of font sizes supported by this Font.
         */
        [[nodiscard]] unsigned int getSizeCount() const noexcept;

        /**
         * Gets the font format. BITMAP or DISTANCEMAP.
         */
        Font::Format getFormat() const noexcept {
            return _format;
        }

        /**
         * Determines if this font supports the specified character code.
         *
         * @param character The character code to check.
         * @return True if this Font supports (can draw) the specified character, false otherwise.
         */
        [[nodiscard]] bool isCharacterSupported(int character) const noexcept;

        /**
         * Starts text drawing for this font.
         */
        void start() noexcept;

        /**
         * Draws the specified text in a solid color, with a scaling factor.
         *
         * @param text The text to draw.
         * @param x The viewport x position to draw text at.
         * @param y The viewport y position to draw text at.
         * @param color The color of text.
         * @param size The size to draw text (0 for default size).
         * @param rightToLeft Whether to draw text from right to left.
         */
        void drawText(std::string_view text, int x, int y, const Math::Vector4& color, unsigned int size = 0,
                      bool rightToLeft = false) noexcept;

        /**
         * Draws the specified text in a solid color, with a scaling factor.
         *
         * @param text The text to draw.
         * @param x The viewport x position to draw text at.
         * @param y The viewport y position to draw text at.
         * @param red The red channel of the text color.
         * @param green The green channel of the text color.
         * @param blue The blue channel of the text color.
         * @param alpha The alpha channel of the text color.
         * @param size The size to draw text (0 for default size).
         * @param rightToLeft Whether to draw text from right to left.
         */
        void drawText(std::string_view text, int x, int y, float red, float green, float blue, float alpha,
                      unsigned int size = 0, bool rightToLeft = false) noexcept;

        /**
         * Draws the specified text within a rectangular area, with a specified alignment and scale.
         * Clips text outside the viewport. Optionally wraps text to fit within the width of the viewport.
         *
         * @param text The text to draw.
         * @param area The viewport area to draw within.  Text will be clipped outside this rectangle.
         * @param color The color of text.
         * @param size The size to draw text (0 for default size).
         * @param layout The justification, wrapping, direction and clip region.
         */
        void drawText(std::string_view text, const Graphics::Rectangle& area, const Math::Vector4& color,
                      unsigned int size, const TextLayout& layout) noexcept;

        /**
         * Draws text within a rectangular area, at its top left, wrapped to its width; see the other
         * drawText.
         */
        void drawText(std::string_view text, const Graphics::Rectangle& area, const Math::Vector4& color,
                      unsigned int size = 0) noexcept {
            drawText(text, area, color, size, TextLayout{});
        }

        /**
         * Finishes text batching for this font and renders all drawn text.
         */
        void finish() noexcept;

        /**
         * Measures a string's width and height without alignment, wrapping or clipping.
         *
         * @param text The text to measure.
         * @param size The font height to scale to.
         * @param widthOut Destination for the text's width.
         * @param heightOut Destination for the text's height.
         */
        void measureText(std::string_view text, unsigned int size, unsigned int* widthOut,
                         unsigned int* heightOut) noexcept;

        /**
         * Measures a string's bounding box after alignment, wrapping and clipping within a viewport.
         *
         * @param text The text to measure.
         * @param clip The clip rectangle.
         * @param size The font height to scale to.
         * @param out Destination rectangle to store the bounds in.
         * @param layout The justification and wrapping, and ignoreClip: false for the bounds of what
         * would be drawn within the viewport, true for bounds that fit all the text.
         */
        void measureText(std::string_view text, const Graphics::Rectangle& clip, unsigned int size,
                         Graphics::Rectangle* out, const TextLayout& layout) noexcept;

        /** Measures text laid out at the top left of the viewport, wrapped; see the other measureText. */
        void measureText(std::string_view text, const Graphics::Rectangle& clip, unsigned int size,
                         Graphics::Rectangle* out) noexcept {
            measureText(text, clip, size, out, TextLayout{});
        }

        /**
         * Returns current character spacing for this font in percentage of fonts size.
         *
         * @see setCharacterSpacing(float)
         */
        float getCharacterSpacing() const noexcept {
            return _spacing;
        }

        /**
         * Sets the additional character spacing for this font.
         *
         * Character spacing is the additional amount of space that is inserted between characters.
         * Character spacing is defined as a floating point value that is interpreted as a percentage of
         * size used to draw the font. For example, a value of 0.1 would cause a spacing of 10% of the
         * font size to be inserted between adjacent characters. For a font size of 20, this would
         * equate to 2 pixels of extra space between characters.
         *
         * The default additional character spacing for fonts is 0.0.
         *
         * @param spacing New fixed character spacing, expressed as a percentage of font size.
         */
        void setCharacterSpacing(float spacing) noexcept {
            _spacing = spacing;
        }

        /**
         * Get an character index into a string corresponding to the character nearest the given
         * location within the clip region.
         */
        [[nodiscard]] int getIndexAtLocation(std::string_view text, const Graphics::Rectangle& clip, unsigned int size,
                                             const Math::Vector2& inLocation, Math::Vector2* outLocation,
                                             Justify justify = ALIGN_TOP_LEFT, bool wrap = true,
                                             bool rightToLeft = false) noexcept;

        /**
         * Get the location of the character at the given index.
         */
        void getLocationAtIndex(std::string_view text, const Graphics::Rectangle& clip, unsigned int size,
                                Math::Vector2* outLocation, const unsigned int destIndex,
                                Justify justify = ALIGN_TOP_LEFT, bool wrap = true, bool rightToLeft = false) noexcept;

        /**
         * Gets the sprite batch used to draw this Font.
         *
         * @param size The font size to be drawn.
         *
         * @return The SpriteBatch that most closely matches the requested font size.
         */
        [[nodiscard]] Graphics::SpriteBatch* getSpriteBatch(unsigned int size) const noexcept;

        /**
         * Gets the Justify value from the given string.
         * Returns ALIGN_TOP_LEFT if the string is unrecognized.
         *
         * @param justify The string such as "ALIGN_HCENTER" or "ALIGN_VCENTER_RIGHT".
         *
         * @return The Justify value.
         */
        [[nodiscard]] static Justify getJustify(std::string_view justify) noexcept;

    private:
        /**
         * Defines a font glyph within the texture map for a font.
         */
        class Glyph {
        public:
            /**
             * Glyph character code (decimal value).
             */
            unsigned int code;

            /**
             * Glyph width (in pixels).
             */
            unsigned int width;

            /**
             * Glyph left side bearing (in pixels).
             */
            int bearingX;

            /**
             * Glyph horizontal advance (in pixels).
             */
            unsigned int advance;

            /**
             * Glyph texture coordinates.
             */
            float uvs[4];
        };

        // A line of text, as it is laid out: where it starts in the text, and its length.
        struct TextLine {
            const char* start;
            unsigned int length;
        };

        /**
         * Constructor.
         */
        Font(const Font& copy) = delete;

        /**
         * Releases the cached fonts when the game shuts down.
         */
        static void finalize() noexcept;

        /**
         * Reads a font, with all of its sizes, from a bundle.
         *
         * @param bundle The bundle.
         * @param id The ID of the font in the bundle.
         *
         * @return The font; nullptr if it could not be read.
         */
        [[nodiscard]] static Core::Result<FontPtr> createFromBundle(Scenes::Bundle& bundle,
                                                                    const std::string& id) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Font& operator=(const Font&) = delete;

        /**
         * Creates a font with the given characteristics from the specified glyph array and texture map.
         *
         * This method will create a new Font object regardless of whether another Font is already
         * created with the same attributes.
         *
         * @param family The font family name.
         * @param style The font style.
         * @param size The font size.
         * @param glyphs An array of font glyphs, defining each character in the font within the texture map.
         * @param glyphCount The number of items in the glyph array.
         * @param texture A texture map containing rendered glyphs.
         * @param format The format of the font (bitmap or distance fields)
         *
         * @return The new Font or nullptr if there was an error.
         */
        [[nodiscard]] static FontPtr create(const std::string& family, Style style, unsigned int size, Glyph* glyphs,
                                            int glyphCount, const Renderer::TexturePtr& texture,
                                            Font::Format format) noexcept;

        void getMeasurementInfo(const std::string& text, const Graphics::Rectangle& area, unsigned int size,
                                Justify justify, bool wrap, bool rightToLeft, std::vector<int>* xPositions,
                                int* yPosition, std::vector<TextLine>* lines) noexcept;

        [[nodiscard]] int getIndexOrLocation(const std::string& text, const Graphics::Rectangle& clip,
                                             unsigned int size, const Math::Vector2& inLocation,
                                             Math::Vector2* outLocation, const int destIndex = -1,
                                             Justify justify = ALIGN_TOP_LEFT, bool wrap = true,
                                             bool rightToLeft = false) noexcept;

        [[nodiscard]] unsigned int getTokenWidth(const char* token, unsigned length, unsigned int size,
                                                 float scale) noexcept;

        // The length of the token that ends at token, walking back no further than bufStart.
        [[nodiscard]] static unsigned int getReversedTokenLength(const char* token, const char* bufStart) noexcept;

        // Copies text into _terminatedText, which the layout code reads as a C string, and returns it.
        [[nodiscard]] const std::string& terminated(std::string_view text) noexcept;

        // The layout and drawing of the public functions, on text that ends with a NUL.
        void drawTerminated(const std::string& text, int x, int y, const Math::Vector4& color, unsigned int size,
                            bool rightToLeft) noexcept;
        void drawTerminated(const std::string& text, const Graphics::Rectangle& area, const Math::Vector4& color,
                            unsigned int size, const TextLayout& layout) noexcept;
        void measureTerminated(const std::string& text, unsigned int size, unsigned int* width,
                               unsigned int* height) noexcept;
        void measureTerminated(const std::string& text, const Graphics::Rectangle& clip, unsigned int size,
                               Graphics::Rectangle* out, const TextLayout& layout) noexcept;

        [[nodiscard]] int handleDelimiters(const char** token, const unsigned int size, const int iteration,
                                           const int areaX, int* xPos, int* yPos, unsigned int* lineLength,
                                           std::vector<int>::const_iterator* xPositionsIt,
                                           std::vector<int>::const_iterator xPositionsEnd,
                                           unsigned int* charIndex = nullptr,
                                           const Math::Vector2* stopAtPosition = nullptr, const int currentIndex = -1,
                                           const int destIndex = -1) noexcept;

        void addLineInfo(const Graphics::Rectangle& area, int lineWidth, TextLine line, Justify hAlign,
                         std::vector<int>* xPositions, std::vector<TextLine>* lines, bool rightToLeft) noexcept;

        [[nodiscard]] Font* findClosestSize(int size) noexcept;

        // Returns the font to draw or measure at a size: this one, or the closest size, which the
        // work is delegated to. A size of 0 becomes this font's size.
        [[nodiscard]] Font* sizedFor(unsigned int& size) noexcept;

        // Reads one size of a font from a bundle, and the glyphs of one size.
        [[nodiscard]] static Core::Result<FontPtr> readFontSize(Scenes::Bundle& bundle, Framework::Stream& stream,
                                                                const std::string& family,
                                                                const std::string& id) noexcept;
        [[nodiscard]] static Core::Result<std::unique_ptr<Glyph[]>> readGlyphs(Framework::Stream& stream,
                                                                               unsigned int glyphCount,
                                                                               bool withMetrics,
                                                                               const std::string& id) noexcept;

        // Draws a glyph with its left at x; an empty clip is no clip.
        void drawGlyph(const Glyph& g, int x, int y, float scale, unsigned int size, const Math::Vector4& color,
                       const Graphics::Rectangle& clip) noexcept;

        // Moves the pen over a space, a tab or a line break; returns false for another character.
        [[nodiscard]] bool moveOverWhitespace(char c, int lineStartX, unsigned int size, int* x, int* y) const noexcept;

        // Draws characters, forwards or backwards, from the pen.
        void drawCharacters(const char* chars, size_t length, bool backwards, int lineStartX, int* x, int* y,
                            const Math::Vector4& color, unsigned int size, float scale, int spacing) noexcept;

        // Where laying out text in an area is (Font.cpp).
        struct LayoutCursor;

        // A word of text: its length and width, and the order its characters are laid out in.
        struct TextToken {
            unsigned int length;
            unsigned int width;
            int start;
            int step;
        };

        // Starts laying out text in an area: measures its lines, and puts the pen at the first.
        [[nodiscard]] LayoutCursor startLayout(const std::string& text, const Graphics::Rectangle& area,
                                               unsigned int size, Justify justify, bool wrap, bool rightToLeft,
                                               std::vector<int>& xPositions, std::vector<TextLine>& lines) noexcept;

        // Reads the next word; a right-to-left one backwards, from its end.
        [[nodiscard]] TextToken readToken(LayoutCursor& cursor, bool rightToLeft, unsigned int size,
                                          float scale) noexcept;

        // Draws a word; returns whether it was cut off at the area's right edge.
        [[nodiscard]] bool drawToken(LayoutCursor& cursor, const TextToken& word, const Graphics::Rectangle& area,
                                     const Math::Vector4& color, unsigned int size, float scale, bool draw,
                                     const Graphics::Rectangle& clip) noexcept;

        // How walking the pen over a word ended: at its end, cut off at the area's edge, or at the index
        // or location looked for.
        enum class TokenWalk : std::uint8_t { Walked, Truncated, Found };

        // Walks the pen over a word, counting its characters, looking for an index or a location.
        [[nodiscard]] TokenWalk locateInToken(LayoutCursor& cursor, const TextToken& word,
                                              const Graphics::Rectangle& area, unsigned int size, float scale,
                                              int spacing, const Math::Vector2& inLocation, int destIndex,
                                              unsigned int& charIndex) noexcept;

        // Right-to-left text: moves over the delimiters after a line, to the end of the next one.
        [[nodiscard]] bool startNextRtlLine(LayoutCursor& cursor, int areaX, unsigned int size) noexcept;

        // Measures the lines of text, word-wrapped or whole, into _measureLines and _measureEmptyLines;
        // returns the y below them.
        [[nodiscard]] int measureWrappedLines(const char* token, const Graphics::Rectangle& clip, unsigned int size,
                                              float scale, Justify hAlign) noexcept;
        [[nodiscard]] int measureWholeLines(const char* token, const Graphics::Rectangle& clip, unsigned int size,
                                            float scale, Justify hAlign) noexcept;

        // Crops the lines that overflow the bottom of the clip, and the empty lines above them, from the
        // height; returns how many lines were clipped.
        [[nodiscard]] int clipLinesBelow(float overflow, unsigned int size, int* height) const noexcept;

        // Places the measured lines in the clip: the rectangle they take.
        void placeMeasuredLines(const Graphics::Rectangle& clip, unsigned int size, int yPos, Justify vAlign,
                                bool ignoreClip, Graphics::Rectangle* out) const noexcept;

        // The x of the lines of text, and the lines, word-wrapped or whole (see getMeasurementInfo).
        void addWrappedLineInfo(const char* token, const Graphics::Rectangle& area, unsigned int size, float scale,
                                Justify hAlign, bool rightToLeft, std::vector<int>* xPositions, int* yPosition,
                                std::vector<TextLine>* lines) noexcept;
        void addWholeLineInfo(const char* token, const Graphics::Rectangle& area, unsigned int size, float scale,
                              Justify hAlign, bool rightToLeft, std::vector<int>* xPositions, int* yPosition,
                              std::vector<TextLine>* lines) noexcept;

        void lazyStart() noexcept;

        Format _format{Format::BITMAP};
        std::string _path{};
        std::string _id{};
        std::string _family{};
        Style _style{Style::PLAIN};
        unsigned int _size{0};
        std::vector<FontPtr> _sizes{};  // stores additional font sizes of the same family
        float _spacing{0.0f};
        std::unique_ptr<Glyph[]> _glyphs;
        unsigned int _glyphCount{0};
        Renderer::TexturePtr _texture;
        std::unique_ptr<Graphics::SpriteBatch> _batch;
        Graphics::Rectangle _viewport{};
        Renderer::MaterialParameter* _cutoffParam{nullptr};

        // Layout buffers for drawText and measureText. Each call clears and refills them; they keep
        // their capacity, so text drawn every frame stops allocating once they have grown.
        std::vector<int> _drawXPositions;
        std::vector<TextLine> _drawLines;
        std::vector<bool> _measureEmptyLines;
        std::vector<Math::Vector2> _measureLines;
        std::string _terminatedText;  // See terminated(); keeps its capacity, like the buffers above.
    };

}  // namespace OnePlay::UI

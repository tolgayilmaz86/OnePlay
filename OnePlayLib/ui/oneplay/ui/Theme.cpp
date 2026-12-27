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
#include <oneplay/ui/Theme.h>
#include <oneplay/ui/ThemeStyle.h>
#include <oneplay/utils/AllocationStats.h>
#include <oneplay/utils/StringUtil.h>

#include <algorithm>
#include <cctype>

namespace {
    LOG_DECLARE_MODULE(Theme);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

namespace OnePlay::UI {

    // The themes loaded, by URL. Weak: a theme lives while controls use its styles (each holds its
    // theme), and is freed after its last form, rather than when the program ends.
    static std::vector<std::weak_ptr<Theme>> g_themeCache;
    static ThemePtr g_defaultTheme = nullptr;

    //----------------------------------------------------------------------------
    Theme::~Theme() = default;

    //----------------------------------------------------------------------------
    ThemePtr Theme::getDefault() noexcept {
        if (!g_defaultTheme) {
            // Check game.config.yaml for a default theme setting
            Properties* config = Game::getInstance()->getConfig()->getNamespace("ui", {.byName = true});
            if (config) {
                const std::string defaultTheme(config->getString("theme"));
                if (!defaultTheme.empty() && FileSystem::fileExists(defaultTheme))
                    g_defaultTheme = Theme::create(defaultTheme).value_or(nullptr);
            }

            if (!g_defaultTheme) {
                // Create an empty theme so that UI's with no theme don't just crash
                Log::Warning("Creating default (empty) UI Theme.");
                g_defaultTheme = std::make_shared<Theme>(Core::FactoryKey<Theme>{});
                unsigned int color = 0x00000000;
                g_defaultTheme->_texture = Texture::create(Texture::RGBA, 1, 1, (unsigned char*)&color, false);
                g_defaultTheme->_emptyImage = std::make_shared<Theme::ThemeImage>(
                    Core::FactoryKey<ThemeImage, Theme>{}, 1.0f, 1.0f, Rectangle::empty(), Vector4::zero());
                g_defaultTheme->_spriteBatch = SpriteBatch::create(g_defaultTheme->_texture);
                g_defaultTheme->_spriteBatch->getSampler()->setFilterMode(Texture::LINEAR_MIPMAP_LINEAR,
                                                                          Texture::LINEAR);
                g_defaultTheme->_spriteBatch->getSampler()->setWrapMode(Texture::CLAMP, Texture::CLAMP);
            }

            // TODO: Use a built-in (compiled-in) default theme resource as the final fallback so that
            // UI still works even when no theme files are present.
        }

        return g_defaultTheme;
    }

    //----------------------------------------------------------------------------
    void Theme::purgeUnused() noexcept {
        std::erase_if(g_themeCache, [](const std::weak_ptr<Theme>& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    void Theme::finalize() noexcept {
        g_defaultTheme.reset();

        g_themeCache.clear();
    }

    //----------------------------------------------------------------------------
    Core::Result<ThemePtr> Theme::create(const std::string& url) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        using Core::ErrorCode;
        using Core::fail;

        // Search the theme cache first.
        if (ThemePtr cached = findCached(url))
            return cached;

        // Load theme properties from file path.
        const Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
        if (!loaded)
            return fail(loaded.error());
        const std::unique_ptr<Properties>& properties = *loaded;

        // Check if the Properties is valid and has a valid namespace.
        Properties* themeProperties =
            properties->getNamespace().length() > 0 ? properties.get() : properties->getNextNamespace();
        if (!themeProperties || !compareNoCase(themeProperties->getNamespace(), "theme")) {
            Log::Error("Theme '{}' holds no 'theme' namespace.", url);
            return fail(ErrorCode::InvalidData);
        }

        const std::string textureFile = themeProperties->get<FilePath>("texture").value_or(std::string());
        if (textureFile.empty()) {
            Log::Error("Theme '{}' has no valid 'texture' path.", url);
            return fail(ErrorCode::FileNotFound);
        }

        // Create a new theme.
        // Add this theme to the cache.
        auto theme = std::make_shared<Theme>(Core::FactoryKey<Theme>{});
        g_themeCache.emplace_back(theme);

        theme->_url = url;

        // Parse the Properties object and set up the theme.
        Core::Result<TexturePtr> texture = Texture::create(textureFile, true);
        if (!texture) {
            Log::Error("Theme '{}' cannot load its texture '{}'.", url, textureFile);
            return fail(texture.error());
        }
        theme->_texture = *std::move(texture);
        theme->_spriteBatch = SpriteBatch::create(theme->_texture);
        assert(theme->_spriteBatch);
        theme->_spriteBatch->getSampler()->setFilterMode(Texture::LINEAR_MIPMAP_LINEAR, Texture::LINEAR);
        theme->_spriteBatch->getSampler()->setWrapMode(Texture::CLAMP, Texture::CLAMP);

        float tw = 1.0f / theme->_texture->getWidth();
        float th = 1.0f / theme->_texture->getHeight();

        theme->_emptyImage = std::make_shared<Theme::ThemeImage>(Core::FactoryKey<ThemeImage, Theme>{}, tw, th,
                                                                 Rectangle::empty(), Vector4::zero());

        // First load all cursors, checkboxes etc. that can be referred to by styles.
        theme->readSprites(*themeProperties, tw, th);
        themeProperties->rewind();
        theme->readStyles(*themeProperties, tw, th);

        return theme;
    }

    //----------------------------------------------------------------------------
    ThemePtr Theme::findCached(const std::string& url) noexcept {
        // Forget the themes that were freed.
        std::erase_if(g_themeCache, [](const std::weak_ptr<Theme>& cached) {
            return cached.expired();
        });
        for (const std::weak_ptr<Theme>& cached : g_themeCache) {
            if (ThemePtr theme = cached.lock(); theme && theme->_url == url)
                return theme;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    /** Reads the top, bottom, left and right of a border, a margin or a padding. */
    static Theme::SideRegions readSides(const Properties& properties) noexcept {
        Theme::SideRegions sides;
        sides.top = properties.getFloat("top");
        sides.bottom = properties.getFloat("bottom");
        sides.left = properties.getFloat("left");
        sides.right = properties.getFloat("right");
        return sides;
    }

    //----------------------------------------------------------------------------
    void Theme::readSprites(Properties& themeProperties, float tw, float th) noexcept {
        for (Properties* space = themeProperties.getNextNamespace(); space != nullptr;
             space = themeProperties.getNextNamespace()) {
            const auto& spacename = space->getNamespace();
            if (compareNoCase(spacename, "image"))
                _images.emplace_back(ThemeImage::create(tw, th, space, Vector4::one()));
            else if (compareNoCase(spacename, "imageList"))
                _imageLists.emplace_back(ImageList::create(tw, th, space));
            else if (compareNoCase(spacename, "skin"))
                _skins.push_back(readSkin(*space, tw, th));
        }
    }

    //----------------------------------------------------------------------------
    Theme::SkinPtr Theme::readSkin(Properties& space, float tw, float th) noexcept {
        Theme::Border border;
        if (const Properties* inner = space.getNextNamespace(); inner && compareNoCase(inner->getNamespace(), "border"))
            border = readSides(*inner);

        const Vector4 regionVector = space.get<Vector4>("region").value_or(Vector4());
        const Rectangle region(regionVector.x, regionVector.y, regionVector.z, regionVector.w);
        const Vector4 color = space.get<Color>("color").value_or(Vector4::one());

        auto skin = Skin::create(space.getId(), tw, th, region, border, color);
        assert(skin);
        return skin;
    }

    //----------------------------------------------------------------------------
    void Theme::readStyles(Properties& themeProperties, float tw, float th) noexcept {
        for (Properties* space = themeProperties.getNextNamespace(); space != nullptr;
             space = themeProperties.getNextNamespace()) {
            if (compareNoCase(space->getNamespace(), "style"))
                _styles.push_back(readStyle(*space, tw, th));
        }
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Theme::Style> Theme::readStyle(Properties& space, float tw, float th) noexcept {
        // Each style contains up to MAX_OVERLAYS overlays, as well as Border and Padding namespaces.
        // Need to load OVERLAY_NORMAL first so that the other overlays can inherit from it; at least
        // it is required.
        Style::OverlayPtr normal = nullptr;
        for (Properties* inner = space.getNextNamespace(); inner != nullptr && !normal;
             inner = space.getNextNamespace()) {
            if (compareNoCase(inner->getNamespace(), "stateNormal"))
                normal = Style::readOverlay(*this, *inner, nullptr);
        }
        if (!normal)
            normal = Style::Overlay::create();

        Theme::Margin margin;
        Theme::Padding padding;
        Style::OverlayPtr focus = nullptr;
        Style::OverlayPtr active = nullptr;
        Style::OverlayPtr disabled = nullptr;
        Style::OverlayPtr hover = nullptr;

        space.rewind();
        for (Properties* inner = space.getNextNamespace(); inner != nullptr; inner = space.getNextNamespace()) {
            const auto& name = inner->getNamespace();
            if (compareNoCase(name, "margin")) {
                margin = readSides(*inner);
                continue;
            }
            if (compareNoCase(name, "padding")) {
                padding = readSides(*inner);
                continue;
            }

            // Another state: what it leaves out, it inherits from OVERLAY_NORMAL.
            Style::OverlayPtr* overlay = compareNoCase(name, "stateFocus")      ? &focus
                                         : compareNoCase(name, "stateActive")   ? &active
                                         : compareNoCase(name, "stateDisabled") ? &disabled
                                         : compareNoCase(name, "stateHover")    ? &hover
                                                                                : nullptr;
            if (overlay)
                *overlay = Style::readOverlay(*this, *inner, normal.get());
        }

        // Note: The hover and active states have their overlay left nullptr if unspecified.
        // Events will still be triggered, but a control's overlay will not be changed.
        return std::make_unique<Style>(Core::FactoryKey<Style, Theme>{}, this, space.getId(), tw, th, margin, padding,
                                       normal, focus ? focus : normal, active, disabled ? disabled : normal, hover);
    }

    //----------------------------------------------------------------------------
    Theme::Style::OverlayPtr Theme::Style::readOverlay(Theme& theme, const Properties& properties,
                                                       const Overlay* inherited) noexcept {
        ControlStyle style = inherited ? inherited->getStyle() : ControlStyle{.textColor = Vector4(0, 0, 0, 1)};
        if (const std::optional<Vector4> textColor = properties.get<Color>("textColor"))
            style.textColor = *textColor;
        if (const std::optional<std::string> fontPath = properties.get<FilePath>("font")) {
            // Without it, the inherited or the default font.
            if (FontPtr font = Font::create(*fontPath).value_or(nullptr)) {
                theme._fonts.insert(font);
                style.font = std::move(font);
            }
        }
        if (properties.exists("fontSize"))
            style.fontSize = properties.getInt("fontSize");
        if (const std::string_view alignment = properties.getString("textAlignment"); !alignment.empty())
            style.textAlignment = Font::getJustify(alignment);
        if (properties.exists("rightToLeft"))
            style.textRightToLeft = properties.getBool("rightToLeft");
        if (properties.exists("opacity"))
            style.opacity = properties.getFloat("opacity");

        ImageList* imageList = nullptr;
        ThemeImage* cursor = nullptr;
        Skin* skin = nullptr;
        theme.lookUpSprites(&properties, &imageList, &cursor, &skin);
        if (inherited) {
            if (!imageList)
                imageList = inherited->getImageList();
            if (!cursor)
                cursor = inherited->getCursor();
            if (!skin)
                skin = inherited->getSkin();
        }

        OverlayPtr overlay = Overlay::create();
        assert(overlay);
        overlay->setSkin(skin);
        overlay->setCursor(cursor);
        overlay->setImageList(imageList);
        overlay->setStyle(style);
        return overlay;
    }

    //----------------------------------------------------------------------------
    Theme::Style* Theme::getStyle(std::string_view id) const noexcept {
        const auto found_style = std::ranges::find_if(_styles, [id](const std::unique_ptr<Style>& style) {
            return compareNoCase(id, style->getId());
        });

        return found_style != _styles.end() ? found_style->get() : nullptr;
    }

    //----------------------------------------------------------------------------
    Theme::Style* Theme::getEmptyStyle() noexcept {
        Theme::Style* emptyStyle = getStyle("EMPTY_STYLE");

        if (!emptyStyle) {
            auto overlay = Theme::Style::Overlay::create();
            emptyStyle = _styles
                             .emplace_back(std::make_unique<Style>(
                                 Core::FactoryKey<Style, Theme>{}, this, "EMPTY_STYLE", 1.0f / _texture->getWidth(),
                                 1.0f / _texture->getHeight(), Theme::Margin::empty(), Theme::Border::empty(), overlay,
                                 overlay, nullptr, overlay, nullptr))
                             .get();
        }

        return emptyStyle;
    }

    //----------------------------------------------------------------------------
    void Theme::setProjectionMatrix(const Matrix& matrix) noexcept {
        assert(_spriteBatch);
        _spriteBatch->setProjectionMatrix(matrix);
    }

    //----------------------------------------------------------------------------
    /**************
     * Theme::UVs *
     **************/
    Theme::UVs::UVs() noexcept : u1(0), v1(0), u2(0), v2(0) {}

    //----------------------------------------------------------------------------
    Theme::UVs::UVs(float u1, float v1, float u2, float v2) noexcept : u1(u1), v1(v1), u2(u2), v2(v2) {}

    //----------------------------------------------------------------------------
    const Theme::UVs& Theme::UVs::empty() noexcept {
        static UVs empty(0, 0, 0, 0);
        return empty;
    }

    //----------------------------------------------------------------------------
    const Theme::UVs& Theme::UVs::full() noexcept {
        static UVs full(0, 1, 1, 0);
        return full;
    }

    //----------------------------------------------------------------------------
    /**********************
     * Theme::SideRegions *
     **********************/
    const Theme::SideRegions& Theme::SideRegions::empty() noexcept {
        static SideRegions empty;
        return empty;
    }

    //----------------------------------------------------------------------------
    /*********************
     * Theme::ThemeImage *
     *********************/
    Theme::ThemeImage::ThemeImage(Core::FactoryKey<ThemeImage, Theme> /*key*/, float tw, float th,
                                  const Rectangle& region, const Vector4& color) noexcept
        : _region(region)
        , _color(color) {
        generateUVs(tw, th, region.x, region.y, region.width, region.height, &_uvs);
    }

    //----------------------------------------------------------------------------
    Theme::ThemeImagePtr Theme::ThemeImage::create(float tw, float th, Properties* properties,
                                                   const Vector4& defaultColor) noexcept {
        assert(properties);

        const Vector4 regionVector = properties->get<Vector4>("region").value_or(Vector4());
        const Rectangle region(regionVector.x, regionVector.y, regionVector.z, regionVector.w);

        const Vector4 color = properties->get<Color>("color").value_or(defaultColor);

        auto image = std::make_shared<ThemeImage>(Core::FactoryKey<ThemeImage, Theme>{}, tw, th, region, color);
        const auto& id = properties->getId();
        if (!id.empty()) {
            image->_id = id;
        }

        return image;
    }

    //----------------------------------------------------------------------------
    /********************
     * Theme::ImageList *
     ********************/
    Theme::ImageList::ImageList(Core::FactoryKey<ImageList> /*key*/, const Vector4& color) noexcept : _color(color) {}

    //----------------------------------------------------------------------------
    Theme::ImageList::~ImageList() = default;

    //----------------------------------------------------------------------------
    Theme::ImageListPtr Theme::ImageList::create(float tw, float th, Properties* properties) noexcept {
        assert(properties);

        const Vector4 color = properties->get<Color>("color").value_or(Vector4::one());

        auto imageList = std::make_shared<ImageList>(Core::FactoryKey<ImageList>{}, color);

        auto id = properties->getId();
        if (!id.empty()) {
            imageList->_id = id;
        }

        Properties* space = properties->getNextNamespace();
        while (space != nullptr) {
            auto image = ThemeImage::create(tw, th, space, color);
            assert(image);
            imageList->_images.emplace_back(image);

            space = properties->getNextNamespace();
        }

        return imageList;
    }

    //----------------------------------------------------------------------------
    Theme::ThemeImage* Theme::ImageList::getImage(std::string_view imageId) const noexcept {
        auto it = std::ranges::find_if(_images, [imageId](const ThemeImagePtr& image) {
            return image && compareNoCase(imageId, image->getId());
        });

        if (it != _images.end()) {
            return it->get();
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    /***************
     * Theme::Skin *
     ***************/
    Theme::SkinPtr Theme::Skin::create(const std::string& id, float tw, float th, const Rectangle& region,
                                       const Theme::Border& border, const Vector4& color) noexcept {
        auto skin = std::make_shared<Skin>(Core::FactoryKey<Skin>{}, tw, th, region, border, color);

        if (!id.empty()) {
            skin->_id = id;
        }

        return skin;
    }

    //----------------------------------------------------------------------------
    Theme::Skin::Skin(Core::FactoryKey<Skin> /*key*/, float tw, float th, const Rectangle& region,
                      const Theme::Border& border, const Vector4& color) noexcept
        : _border(border)
        , _color(color)
        , _region(region) {
        setRegion(region, tw, th);
    }

    //----------------------------------------------------------------------------
    void Theme::Skin::setRegion(const Rectangle& region, float tw, float th) noexcept {
        // Can calculate all measurements in advance.
        float leftEdge = region.x * tw;
        float rightEdge = (region.x + region.width) * tw;
        float leftBorder = (region.x + _border.left) * tw;
        float rightBorder = (region.x + region.width - _border.right) * tw;

        float topEdge = 1.0f - (region.y * th);
        float bottomEdge = 1.0f - ((region.y + region.height) * th);
        float topBorder = 1.0f - ((region.y + _border.top) * th);
        float bottomBorder = 1.0f - ((region.y + region.height - _border.bottom) * th);

        // There are 9 sets of UVs to set.
        _uvs[TOP_LEFT].u1 = leftEdge;
        _uvs[TOP_LEFT].v1 = topEdge;
        _uvs[TOP_LEFT].u2 = leftBorder;
        _uvs[TOP_LEFT].v2 = topBorder;

        _uvs[TOP].u1 = leftBorder;
        _uvs[TOP].v1 = topEdge;
        _uvs[TOP].u2 = rightBorder;
        _uvs[TOP].v2 = topBorder;

        _uvs[TOP_RIGHT].u1 = rightBorder;
        _uvs[TOP_RIGHT].v1 = topEdge;
        _uvs[TOP_RIGHT].u2 = rightEdge;
        _uvs[TOP_RIGHT].v2 = topBorder;

        _uvs[LEFT].u1 = leftEdge;
        _uvs[LEFT].v1 = topBorder;
        _uvs[LEFT].u2 = leftBorder;
        _uvs[LEFT].v2 = bottomBorder;

        _uvs[CENTER].u1 = leftBorder;
        _uvs[CENTER].v1 = topBorder;
        _uvs[CENTER].u2 = rightBorder;
        _uvs[CENTER].v2 = bottomBorder;

        _uvs[RIGHT].u1 = rightBorder;
        _uvs[RIGHT].v1 = topBorder;
        _uvs[RIGHT].u2 = rightEdge;
        _uvs[RIGHT].v2 = bottomBorder;

        _uvs[BOTTOM_LEFT].u1 = leftEdge;
        _uvs[BOTTOM_LEFT].v1 = bottomBorder;
        _uvs[BOTTOM_LEFT].u2 = leftBorder;
        _uvs[BOTTOM_LEFT].v2 = bottomEdge;

        _uvs[BOTTOM].u1 = leftBorder;
        _uvs[BOTTOM].v1 = bottomBorder;
        _uvs[BOTTOM].u2 = rightBorder;
        _uvs[BOTTOM].v2 = bottomEdge;

        _uvs[BOTTOM_RIGHT].u1 = rightBorder;
        _uvs[BOTTOM_RIGHT].v1 = bottomBorder;
        _uvs[BOTTOM_RIGHT].u2 = rightEdge;
        _uvs[BOTTOM_RIGHT].v2 = bottomEdge;
    }

    //----------------------------------------------------------------------------
    /**
     * Theme utility methods.
     */
    void Theme::generateUVs(float tw, float th, float x, float y, float width, float height, UVs* uvs) noexcept {
        assert(uvs);
        uvs->u1 = x * tw;
        uvs->u2 = (x + width) * tw;
        uvs->v1 = 1.0f - (y * th);
        uvs->v2 = 1.0f - ((y + height) * th);
    }

    //----------------------------------------------------------------------------
    void Theme::lookUpSprites(const Properties* overlaySpace, ImageList** imageList, ThemeImage** cursor,
                              Skin** skin) noexcept {
        assert(overlaySpace);

        const std::string imageListString(overlaySpace->getString("imageList"));
        if (!imageListString.empty()) {
            auto it = std::ranges::find_if(_imageLists, [imageListString](const ImageListPtr& imgList) {
                assert(imgList);
                return compareNoCase(imgList->getId(), imageListString);
            });

            if (it != _imageLists.end()) {
                *imageList = it->get();
            }
        }

        const std::string cursorString(overlaySpace->getString("cursor"));
        if (!cursorString.empty()) {
            auto it = std::ranges::find_if(_images, [&cursorString](const ThemeImagePtr& image) {
                assert(image);
                return compareNoCase(image->getId(), cursorString);
            });

            if (it != _images.end()) {
                *cursor = it->get();
            }
        }

        const std::string skinString(overlaySpace->getString("skin"));
        if (!skinString.empty()) {
            auto it = std::ranges::find_if(_skins, [&skinString](const SkinPtr& candidate) {
                assert(candidate);
                return compareNoCase(candidate->getId(), skinString);
            });

            if (it != _skins.end()) {
                assert(skin);
                *skin = it->get();
            }
        }
    }

}  // namespace OnePlay::UI

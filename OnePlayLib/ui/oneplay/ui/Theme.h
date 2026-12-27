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
#include <oneplay/core/Result.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/renderer/Texture.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/Font.h>

#include <memory>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::UI {

    class Theme;

    /** Shared pointer type for Theme. */
    using ThemePtr = std::shared_ptr<Theme>;

    /**
     * Defines a theme used to represent the look or appearance of controls.
     *
     * Once loaded, the appearance properties can be retrieved from their style IDs and set on other
     * UI controls.  A Theme has one property, 'texture', which points to a texture atlas containing
     * all the images used by the theme.  Cursor images, skins, and lists of images used by controls
     * are defined in their own namespaces.  The rest of the Theme consists of Style namespaces.
     * A Style describes the border, margin, and padding of a Control, what images, skins, and cursors
     * are associated with a Control, and Font properties to apply to a Control's text.
     */
    class Theme : public std::enable_shared_from_this<Theme> {
        friend class Control;
        friend class Form;
        friend class Skin;
        friend class UIController;

    public:
        /**
         * Class representing a set of themed attributes that can be
         * assigned to a control.
         *
         * Defined in "ThemeStyle.h"
         */
        class Style;
        friend class Style;

        /**
         * Struct representing the UV coordinates of a rectangular image.
         */
        struct UVs {
            /**
             * Constructor.
             */
            UVs() noexcept;

            /**
             * Constructor
             *
             * @param u1 u component of the first UV coordinate.
             * @param v1 v component of the first UV coordinate.
             * @param u2 u component of the second UV coordinate.
             * @param v2 v component of the second UV coordinate.
             */
            UVs(float u1, float v1, float u2, float v2) noexcept;

            /**
             * Gets an empty UVs struct (0, 0, 0, 0).
             */
            [[nodiscard]] static const UVs& empty() noexcept;

            /**
             * Gets UVs covering an entire texture (0, 0, 1, 1).
             */
            [[nodiscard]] static const UVs& full() noexcept;

            /**
             * u component of the first UV coordinate.
             */
            float u1;

            /**
             * v component of the first UV coordinate.
             */
            float v1;

            /**
             * u component of the second UV coordinate.
             */
            float u2;

            /**
             * v component of the second UV coordinate.
             */
            float v2;
        };

        /**
         * Struct representing margin, border, and padding areas by
         * the width or height of each side.
         */
        struct SideRegions {
            /**
             * Constructor.
             */
            SideRegions() noexcept : top(0), bottom(0), left(0), right(0) {}

            /**
             * Gets an empty SideRegion.
             */
            [[nodiscard]] static const SideRegions& empty() noexcept;

            /**
             * The top of the SideRegion.
             */
            float top;

            /**
             * The bottom of the SideRegion.
             */
            float bottom;

            /**
             * The left side of the SideRegion.
             */
            float left;

            /**
             * The right side of the SideRegion.
             */
            float right;
        };

        /**
         * Struct representing margin areas by the width or height of each side.
         */
        using Margin = SideRegions;

        /**
         * Struct representing border areas by the width or height of each side.
         */
        using Border = SideRegions;

        /**
         * Struct representing padding areas by the width or height of each side.
         */
        using Padding = SideRegions;

        /**
         * Class representing an image within the theme's texture atlas.
         * An image has a region and a blend color in addition to an ID.
         * UV coordinates are calculated from the region and can be retrieved.
         */
        class ThemeImage {
            friend class Theme;
            friend class Control;
            friend class Style;

        public:
            /**
             * Constructor.
             *
             * @param key Only Theme can make it.
             */
            ThemeImage(Core::FactoryKey<ThemeImage, Theme> key, float tw, float th, const Graphics::Rectangle& region,
                       const Math::Vector4& color) noexcept;

            /**
             * Virtual destructor.
             */
            virtual ~ThemeImage() = default;

            /**
             * Gets the ID of the ThemeImage.
             */
            [[nodiscard]] const std::string& getId() const noexcept {
                return _id;
            }

            /**
             * Gets the UV coordinates for the ThemeImage.
             */
            [[nodiscard]] const Theme::UVs& getUVs() const noexcept {
                return _uvs;
            }

            /**
             * Gets the Rectangle region of the ThemeImage.
             */
            [[nodiscard]] const Graphics::Rectangle& getRegion() const noexcept {
                return _region;
            }

            /**
             * Gets the color of the ThemeImage in a Vector4.
             */
            [[nodiscard]] const Math::Vector4& getColor() const noexcept {
                return _color;
            }

        private:
            [[nodiscard]] static std::shared_ptr<ThemeImage> create(float tw, float th, Scenes::Properties* properties,
                                                                    const Math::Vector4& defaultColor) noexcept;

            std::string _id;
            UVs _uvs;
            Graphics::Rectangle _region;
            Math::Vector4 _color;
        };

        /** Shared pointer type for ThemeImage. */
        using ThemeImagePtr = std::shared_ptr<ThemeImage>;

        /**
         * Constructor.
         *
         * @param key Only Theme's own factories can make it.
         */
        explicit Theme(Core::FactoryKey<Theme> /*key*/) noexcept {}

        /**
         * Forgets the cached themes that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Virtual destructor.
         */
        virtual ~Theme();

        /**
         * Creates a theme using the data from the Properties object defined at the specified URL,
         * where the URL is of the format "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>"
         * (and "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param url The URL pointing to the Properties object defining the theme.
         *
         * @return The theme, which may be one already loaded from the same URL; or why it could not
         *         be loaded: an error of Properties::create, InvalidData (no 'theme' namespace),
         *         FileNotFound (no texture file), or an error of Texture::create. The details are
         *         logged.
         */
        [[nodiscard]] static Core::Result<ThemePtr> create(const std::string& url) noexcept;

        /**
         * Returns the default theme.
         *
         * @return The default theme.
         */
        [[nodiscard]] static ThemePtr getDefault() noexcept;

        /**
         * Get a style by its ID.
         *
         * @param id The style ID.
         *
         * @return The style with the specified ID, or nullptr if it does not exist.
         */
        [[nodiscard]] Theme::Style* getStyle(std::string_view id) const noexcept;

        /**
         * Get the empty style.  Used when a control does not specify a style.
         * This is especially useful for containers that are being used only for
         * layout and positioning, and have no background or border themselves.
         * The empty style has no border, background, margin, padding, images, etc..
         * Any needed properties can be set on the control directly.
         *
         * @return The empty style.
         */
        [[nodiscard]] Theme::Style* getEmptyStyle() noexcept;

        /**
         * Returns the sprite batch for this theme.
         *
         * @return The theme's sprite batch.
         */
        Graphics::SpriteBatch* getSpriteBatch() const noexcept {
            return _spriteBatch.get();
        }

    private:
        /**
         * Class representing a collection of theme images.  An image list
         * can be assigned to each overlay of a style, and controls
         * using the style can then retrieve images by ID in order to draw themselves.
         */
        class ImageList {
            friend class Theme;
            friend class Control;
            friend class Style;

        public:
            /**
             * Constructor.
             *
             * @param key Only ImageList's own factories can make it.
             */
            ImageList(Core::FactoryKey<ImageList> key, const Math::Vector4& color) noexcept;

            virtual ~ImageList();

            [[nodiscard]] const std::string& getId() const noexcept {
                return _id;
            }

            [[nodiscard]] ThemeImage* getImage(std::string_view imageId) const noexcept;

        private:
            /**
             * Hidden copy assignment operator.
             */
            ImageList& operator=(const ImageList&) = delete;

            [[nodiscard]] static std::shared_ptr<ImageList> create(float tw, float th,
                                                                   Scenes::Properties* properties) noexcept;

            std::string _id;
            std::vector<ThemeImagePtr> _images;
            Math::Vector4 _color;
        };

        /** Shared pointer type for ImageList. */
        using ImageListPtr = std::shared_ptr<ImageList>;

        /**
         * A skin defines the border and background of a control.
         */
        class Skin {
            friend class Theme;
            friend class Style;

        public:
            // Unscoped on purpose: the areas index the skin's array of UVs.
            enum SkinArea { TOP_LEFT, TOP, TOP_RIGHT, LEFT, CENTER, RIGHT, BOTTOM_LEFT, BOTTOM, BOTTOM_RIGHT };

            /**
             * Constructor.
             *
             * @param key Only Skin's own factories can make it.
             */
            Skin(Core::FactoryKey<Skin> key, float tw, float th, const Graphics::Rectangle& region,
                 const Theme::Border& border, const Math::Vector4& color) noexcept;

            /**
             * Virtual destructor.
             */
            virtual ~Skin() = default;

            /**
             * Gets this skin's ID.
             *
             * @return This skin's ID.
             */
            [[nodiscard]] const std::string& getId() const noexcept {
                return _id;
            }

            /**
             * Gets this skin's border.
             *
             * @return This skin's border.
             */
            [[nodiscard]] const Theme::Border& getBorder() const noexcept {
                return _border;
            }

            /**
             * Gets the skin region within the theme texture.
             *
             * @return The skin region.
             */
            [[nodiscard]] const Graphics::Rectangle& getRegion() const noexcept {
                return _region;
            }

            /**
             * Gets this skin's UVs.
             *
             * @return This skin's UVs.
             */
            [[nodiscard]] const Theme::UVs& getUVs(SkinArea area) const noexcept {
                return _uvs[area];
            }

            /**
             * Gets this skin's color.
             *
             * @return This skin's color.
             */
            [[nodiscard]] const Math::Vector4& getColor() const noexcept {
                return _color;
            }

        private:
            /**
             * Hidden copy assignment operator.
             */
            Skin& operator=(const Skin&) = delete;

            [[nodiscard]] static std::shared_ptr<Skin> create(const std::string& id, float tw, float th,
                                                              const Graphics::Rectangle& region,
                                                              const Theme::Border& border,
                                                              const Math::Vector4& color) noexcept;

            void setRegion(const Graphics::Rectangle& region, float tw, float th) noexcept;

            std::string _id;
            Theme::Border _border;
            UVs _uvs[9];
            Math::Vector4 _color;
            Graphics::Rectangle _region;
            float _tw, _th;
        };

        /** Shared pointer type for Skin. */
        using SkinPtr = std::shared_ptr<Skin>;

        /**
         * Constructor.
         */
        Theme(const Theme& theme) = delete;

        /**
         * Cleans up any theme related resources when the game shuts down.
         */
        static void finalize() noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Theme& operator=(const Theme&) = delete;

        void setProjectionMatrix(const Math::Matrix& matrix) noexcept;

        static void generateUVs(float tw, float th, float x, float y, float width, float height, UVs* uvs) noexcept;

        void lookUpSprites(const Scenes::Properties* overlaySpace, ImageList** imageList, ThemeImage** mouseCursor,
                           Skin** skin) noexcept;

        // Returns the loaded theme of a url, or nullptr; forgets the themes that were freed.
        [[nodiscard]] static ThemePtr findCached(const std::string& url) noexcept;

        // Reads the images, image lists and skins, which the styles refer to.
        void readSprites(Scenes::Properties& themeProperties, float tw, float th) noexcept;

        // Reads a skin: its region, color and border.
        [[nodiscard]] static SkinPtr readSkin(Scenes::Properties& space, float tw, float th) noexcept;

        // Reads the styles.
        void readStyles(Scenes::Properties& themeProperties, float tw, float th) noexcept;

        // Reads a style: its margin, padding and the overlay of each state.
        [[nodiscard]] std::unique_ptr<Style> readStyle(Scenes::Properties& space, float tw, float th) noexcept;

        std::string _url;
        Renderer::TexturePtr _texture;
        std::unique_ptr<Graphics::SpriteBatch> _spriteBatch;
        ThemeImagePtr _emptyImage{nullptr};
        std::vector<std::unique_ptr<Style>> _styles{};
        std::vector<ThemeImagePtr> _images{};
        std::vector<ImageListPtr> _imageLists{};
        std::vector<SkinPtr> _skins{};
        std::set<FontPtr> _fonts{};
    };

}  // namespace OnePlay::UI

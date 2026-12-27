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
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/renderer/Texture.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/ControlStyle.h>
#include <oneplay/ui/Font.h>
#include <oneplay/ui/Theme.h>

#include <memory>

namespace OnePlay::UI {

    /**
     * Defines the style of a control.
     *
     * A style can have padding and margin values,
     * as well as overlays for each of the control's states.
     * Each overlay in turn can reference other theme classes to determine
     * the border, background, cursor, and image settings to use for
     * a particular state, as well as color and font settings, etcetera.
     */
    class Theme::Style {
        friend class Theme;
        friend class Control;
        friend class Container;
        friend class Form;

    public:
        /**
         * Get the theme this style belongs to.
         *
         * @return The theme this style belongs to.
         */
        [[nodiscard]] Theme* getTheme() const noexcept {
            return _theme;
        }

        /**
         * A style has one overlay for each possible control state. Unscoped on purpose: the types
         * index the style's array of overlays.
         */
        enum OverlayType {
            OVERLAY_NORMAL,
            OVERLAY_FOCUS,
            OVERLAY_ACTIVE,
            OVERLAY_DISABLED,
            OVERLAY_HOVER,
            OVERLAY_MAX
        };

        /**
         * This class represents a control's overlay for one of its states.
         */
        class Overlay
            : public std::enable_shared_from_this<Overlay>
            , public Core::AnimationTarget {
            friend class Theme;
            friend class Theme::Style;
            friend class Control;
            friend class Container;
            friend class Form;

        public:
            /**
             * Constructor.
             *
             * @param key Only Overlay and Style can make it.
             */
            explicit Overlay(Core::FactoryKey<Overlay, Style> /*key*/) noexcept {}

            /**
             * Copies an overlay.
             *
             * @param key Only Overlay and Style can make it.
             * @param copy The overlay to copy.
             */
            Overlay(Core::FactoryKey<Overlay, Style> /*key*/, const Overlay& copy) noexcept : Overlay(copy) {}

            /**
             * Virtual destructor.
             */
            ~Overlay() override;

        private:
            static constexpr int _kAnimateOpacity = 1;

            /**
             * Copy constructor.
             */
            Overlay(const Overlay& copy) noexcept;

            /**
             * Hidden copy assignment operator.
             */
            Overlay& operator=(const Overlay&) = delete;

            [[nodiscard]] static std::shared_ptr<Overlay> create() noexcept;

            OverlayType getType() const noexcept {
                return OVERLAY_NORMAL;
            }

            float getOpacity() const noexcept {
                return _opacity;
            }

            void setOpacity(float opacity) noexcept {
                _opacity = opacity;
            }

            void setBorder(float top, float bottom, float left, float right) noexcept;

            [[nodiscard]] const Theme::Border& getBorder() const noexcept;

            void setSkinColor(const Math::Vector4& color) noexcept;

            const Math::Vector4& getSkinColor() const noexcept;

            void setSkinRegion(const Graphics::Rectangle& region, float tw, float th) noexcept;

            [[nodiscard]] const Graphics::Rectangle& getSkinRegion() const noexcept;

            [[nodiscard]] const Theme::UVs& getSkinUVs(Theme::Skin::SkinArea area) const noexcept;

            Font* getFont() const noexcept {
                return _font.get();
            }

            void setFont(Font* font) noexcept;

            unsigned int getFontSize() const noexcept {
                return _fontSize;
            }

            void setFontSize(unsigned int fontSize) noexcept {
                _fontSize = fontSize;
            }

            Font::Justify getTextAlignment() const noexcept {
                return _alignment;
            }

            void setTextAlignment(Font::Justify alignment) noexcept {
                _alignment = alignment;
            }

            [[nodiscard]] bool getTextRightToLeft() const noexcept {
                return _textRightToLeft;
            }

            void setTextRightToLeft(bool rightToLeft) noexcept {
                _textRightToLeft = rightToLeft;
            }

            const Math::Vector4& getTextColor() const noexcept {
                return _textColor;
            }

            void setTextColor(const Math::Vector4& color) noexcept {
                _textColor = color;
            }

            /** Returns the overlay's font, text and opacity as one value. */
            [[nodiscard]] ControlStyle getStyle() const noexcept;

            /** Sets the overlay's font, text and opacity from one value. */
            void setStyle(const ControlStyle& style) noexcept;

            [[nodiscard]] const Graphics::Rectangle& getImageRegion(std::string_view id) const noexcept;

            void setImageRegion(const std::string& id, const Graphics::Rectangle& region, float tw, float th) noexcept;

            [[nodiscard]] const Math::Vector4& getImageColor(std::string_view id) const noexcept;

            void setImageColor(const std::string& id, const Math::Vector4& color) noexcept;

            [[nodiscard]] const Theme::UVs& getImageUVs(std::string_view id) const noexcept;

            [[nodiscard]] const Graphics::Rectangle& getCursorRegion() const noexcept;

            void setCursorRegion(const Graphics::Rectangle& region, float tw, float th) noexcept;

            [[nodiscard]] const Math::Vector4& getCursorColor() const noexcept;

            void setCursorColor(const Math::Vector4& color) noexcept;

            [[nodiscard]] const Theme::UVs& getCursorUVs() const noexcept;

            /**
             * @see AnimationTarget::getAnimationPropertyComponentCount
             */
            unsigned int getAnimationPropertyComponentCount(int propertyId) const noexcept override;

            /**
             * @see AnimationTarget::getAnimationProperty
             */
            void getAnimationPropertyValue(int propertyId, Core::AnimationValue& value) noexcept override;

            /**
             * @see AnimationTarget::setAnimationProperty
             */
            void setAnimationPropertyValue(int propertyId, Core::AnimationValue& value,
                                           float blendWeight = 1.0f) noexcept override;

            void setSkin(Theme::Skin* Skin) noexcept;

            Theme::Skin* getSkin() const noexcept {
                return _skin;
            }

            void setCursor(Theme::ThemeImage* cursor) noexcept;

            Theme::ThemeImage* getCursor() const noexcept {
                return _cursor;
            }

            void setImageList(Theme::ImageList* imageList) noexcept;

            Theme::ImageList* getImageList() const noexcept {
                return _imageList;
            }

            unsigned int _fontSize{0};
            bool _textRightToLeft{false};
            Font::Justify _alignment{Font::ALIGN_TOP_LEFT};
            float _opacity{1.0f};
            Math::Vector4 _textColor{Math::Vector4::one()};

            Skin* _skin{nullptr};
            Theme::ThemeImage* _cursor{nullptr};
            Theme::ImageList* _imageList{nullptr};
            FontPtr _font{nullptr};
        };

        /** Shared pointer type for Overlay. */
        using OverlayPtr = std::shared_ptr<Overlay>;

        /**
         * Constructor.
         *
         * @param key Only Theme and Style can make it.
         */
        Style(Core::FactoryKey<Style, Theme> key, Theme* theme, const std::string& id, float tw, float th,
              const Theme::Margin& margin, const Theme::Padding& padding, OverlayPtr normal, OverlayPtr focus,
              OverlayPtr active, OverlayPtr disabled, OverlayPtr hover) noexcept;

        /**
         * Copies a style.
         *
         * @param key Only Theme and Style can make it.
         * @param copy The style to copy.
         */
        Style(Core::FactoryKey<Style, Theme> /*key*/, const Style& copy) noexcept : Style(copy) {}

        /**
         * Destructor.
         */
        ~Style();

    private:
        /**
         * Copy constructor.
         */
        Style(const Style& copy) noexcept;

        // Reads the overlay of one state of a style of a theme: its text style, opacity and sprites.
        // What the properties leave out comes from inherited (the normal state's), when there is one.
        [[nodiscard]] static OverlayPtr readOverlay(Theme& theme, const Scenes::Properties& properties,
                                                    const Overlay* inherited) noexcept;

        /**
         * Returns a copy of this style that a control owns, so that changing it changes no other control.
         */
        [[nodiscard]] std::unique_ptr<Style> clone() const noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Style& operator=(const Style&) = delete;

        /**
         * Returns the Id of this Style.
         */
        [[nodiscard]] const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Gets an overlay from the overlay type.
         */
        [[nodiscard]] Theme::Style::Overlay* getOverlay(OverlayType overlayType) const noexcept {
            return _overlays[overlayType].get();
        }

        /**
         * Gets the Padding region of this style.
         */
        [[nodiscard]] const Theme::Padding& getPadding() const noexcept {
            return _padding;
        }

        /**
         * Gets the Margin region of this style.
         */
        [[nodiscard]] const Theme::Margin& getMargin() const noexcept {
            return _margin;
        }

        /**
         * Set this size of this Style's padding.
         *
         * Padding is the space between a Control's content (all icons and text) and its border.
         */
        void setPadding(float top, float bottom, float left, float right) noexcept {
            _padding.top = top;
            _padding.bottom = bottom;
            _padding.left = left;
            _padding.right = right;
        }

        /**
         * Set the size of this Style's margin.
         *
         * The margin is used by Layouts other than AbsoluteLayout to put space between Controls.
         */
        void setMargin(float top, float bottom, float left, float right) noexcept {
            _margin.top = top;
            _margin.bottom = bottom;
            _margin.left = left;
            _margin.right = right;
        }

        Theme* _theme{nullptr};
        std::string _id{};
        float _tw{0};
        float _th{0};
        Theme::Margin _margin{};
        Theme::Padding _padding{};
        OverlayPtr _overlays[OVERLAY_MAX]{nullptr};
    };

}  // namespace OnePlay::UI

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
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/Font.h>

#include <memory>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::UI {

    class Text;

    /** Shared pointer type for Text. */
    using TextPtr = std::shared_ptr<Text>;

    /**
     * Defines a text block of characters to be drawn.
     *
     * Text can be attached to a node.
     */
    class Text final
        : public Graphics::Drawable
        , public Core::AnimationTarget {
        friend class Scenes::Node;

    public:
        /** This drawable's type: getType() returns it, and drawableCast checks it. */
        static constexpr Type kType = Type::TEXT;

        /**
         * Returns the type of this drawable.
         */
        [[nodiscard]] Type getType() const noexcept override {
            return kType;
        }

        /**
         * Opacity property. Data=opacity
         */
        static constexpr int kAnimateOpacity = 1;

        /**
         * Color property. Data = red, green, blue, alpha
         */
        static constexpr int kAnimateColor = 2;

        /**
         * Creates a Text object from a given string.
         * Vertex coordinates, UVs and indices will be computed and stored in the Text object.
         * For static text labels that do not change frequently, this means these computations
         * need not be performed every frame.
         *
         * @param fontPath The font path.
         * @param str The text string to draw.
         * @param color The text color.
         * @param size The font size to draw text (0 for default font size).
         *
         * @return A Text object.
         */
        [[nodiscard]] static TextPtr create(const std::string& fontPath, const std::string& str,
                                            const Math::Vector4& color = Math::Vector4::one(),
                                            unsigned int size = 0) noexcept;

        /**
         * Creates text from a properties object.
         *
         * @param properties The properties object to load from.
         * @return The tile set created.
         */
        [[nodiscard]] static TextPtr create(Scenes::Properties* properties) noexcept;

        /**
         * Constructor
         *
         * @param key Only Text's own factories can make it.
         */
        explicit Text(Core::FactoryKey<Text> /*key*/) noexcept {}

        /**
         * Destructor
         */
        ~Text() override;

        /**
         * Sets the text to be drawn.
         *
         * @param str The text string to be drawn.
         */
        void setText(const std::string& str) noexcept {
            _text = str;
        }

        /**
         * Get the string that will be drawn from this Text object.
         *
         * @return The text string to be drawn.
         */
        [[nodiscard]] const std::string& getText() const noexcept {
            return _text;
        };

        /**
         * Gets the size of the text to be drawn.
         *
         * @return The size of the text to be drawn.
         */
        [[nodiscard]] unsigned int getSize() const noexcept {
            return _size;
        }

        /**
         * Set the width to draw the text within.
         *
         * @param width The width to draw the text.
         */
        void setWidth(float width) noexcept {
            _width = width;
        }

        /**
         * Gets the width of the text.
         *
         * @return The width of the text.
         */
        [[nodiscard]] float getWidth() const noexcept {
            return _width;
        }

        /**
         * Set the height of text to be drawn within.
         *
         * @param height The height to draw the text.
         */
        void setHeight(float height) noexcept {
            _height = height;
        }

        /**
         * Gets the width of the text.
         *
         * @return The overall width of the text.
         */
        [[nodiscard]] float getHeight() const noexcept {
            return _height;
        }

        /**
         * Sets if the the text is wrapped by the text width.
         *
         * @param wrap true if the the text is wrapped by the text width.
         */
        void setWrap(bool wrap) noexcept {
            _wrap = wrap;
        }

        /**
         * Gets if the the text is wrapped by the text width.
         *
         * Default is true.
         *
         * @return true if the the text is wrapped by the text width.
         */
        [[nodiscard]] bool getWrap() const noexcept {
            return _wrap;
        }

        /**
         * Sets if the text is rendered right-to-left.
         *
         * @param rightToLeft true if the text is rendered right-to-left, false if left-to-right.
         */
        void setRightToLeft(bool rightToLeft) noexcept {
            _rightToLeft = rightToLeft;
        }

        /**
         * Sets if the text is rendered right-to-left.
         *
         * Default is false (left-to-right)
         *
         * @return rightToLeft true if the text is rendered right-to-left, false if left-to-right.
         */
        [[nodiscard]] bool getRightToLeft() const noexcept {
            return _rightToLeft;
        }

        /**
         * Sets the justification to align the text within the text bounds.
         *
         * @param align The text justification alignment.
         */
        void setJustify(Font::Justify align) noexcept {
            _align = align;
        }

        /**
         * Gets the justification to align the text within the text bounds.
         *
         * @return The text justification alignment.
         */
        [[nodiscard]] Font::Justify getJustify() const noexcept {
            return _align;
        }

        /**
         * Sets the local clipping region for this text.
         *
         * This is used for clipping unwanted regions of text.
         *
         * @param clip The clipping region for this text.
         */
        void setClip(const Graphics::Rectangle& clip) noexcept {
            _clip = clip;
        }

        /**
         * Gets the local clipping region for this text.
         *
         * This is used for clipping unwanted regions of text.
         *
         * Default is Rectangle(0, 0, 0, 0) which means no clipping region is applied.
         *
         * @return clip The clipping region for this text.
         */
        [[nodiscard]] const Graphics::Rectangle& getClip() const noexcept {
            return _clip;
        }

        /**
         * Sets the opacity for the sprite.
         *
         * The range is from full transparent to opaque [0.0,1.0].
         *
         * @param opacity The opacity for the sprite.
         */
        void setOpacity(float opacity) noexcept {
            _opacity = opacity;
        }

        /**
         * Gets the opacity for the sprite.
         *
         * The range is from full transparent to opaque [0.0,1.0].
         *
         * @return The opacity for the sprite.
         */
        [[nodiscard]] float getOpacity() const noexcept {
            return _opacity;
        }

        /**
         * Sets the color (RGBA) for the sprite.
         *
         * @param color The color(RGBA) for the sprite.
         */
        void setColor(const Math::Vector4& color) noexcept {
            _color = color;
        }

        /**
         * Gets the color (RGBA) for the sprite.
         *
         * @return The color(RGBA) for the sprite.
         */
        [[nodiscard]] const Math::Vector4& getColor() const noexcept {
            return _color;
        }

        /**
         * @see Drawable::draw
         */
        unsigned int draw(bool wireframe = false) noexcept override;

    protected:
        /**
         * operator=
         */
        Text& operator=(const Text& text) noexcept {
            return *this;
        }

        /**
         * @see Drawable::clone
         */
        [[nodiscard]] Graphics::DrawablePtr cloneDrawable(Scenes::NodeCloneContext& context) const noexcept override;

        /**
         * @see AnimationTarget::getPropertyId
         */
        [[nodiscard]] std::optional<int> getPropertyId(TargetType type,
                                                       std::string_view propertyIdStr) noexcept override;

        /**
         * @see AnimationTarget::getAnimationPropertyComponentCount
         */
        [[nodiscard]] unsigned int getAnimationPropertyComponentCount(int propertyId) const noexcept override;

        /**
         * @see AnimationTarget::getAnimationProperty
         */
        void getAnimationPropertyValue(int propertyId, Core::AnimationValue& value) noexcept override;

        /**
         * @see AnimationTarget::setAnimationProperty
         */
        void setAnimationPropertyValue(int propertyId, Core::AnimationValue& value,
                                       float blendWeight = 1.0f) noexcept override;

    private:
        FontPtr _font{nullptr};
        Font* _drawFont{nullptr};
        std::string _text{""};
        unsigned int _size{0};
        float _width{0};
        float _height{0};
        bool _wrap{true};
        bool _rightToLeft{false};
        Font::Justify _align{Font::ALIGN_TOP_LEFT};
        Graphics::Rectangle _clip{Graphics::Rectangle{0, 0, 0, 0}};
        float _opacity{1.0f};
        Math::Vector4 _color{Math::Vector4::one()};
    };

}  // namespace OnePlay::UI

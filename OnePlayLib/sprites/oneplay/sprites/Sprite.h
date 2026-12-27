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
#include <oneplay/core/Flags.h>
#include <oneplay/graphics/BlendMode.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/graphics/SpriteBatch.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/scenes/Properties.h>

#include <memory>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Sprites {

    class Sprite;

    /** Shared pointer type for Sprite. */
    using SpritePtr = std::shared_ptr<Sprite>;

    /**
     * Defines a sprite for rendering a 2D region.
     *
     * A sprite has alignment for controlling the local offset bounds.
     * A sprite has an anchor for controlling the origin for rotation and physics.
     *
     * You can add transformation and hierarchial by attaching sprites to Nodes within a Scene.
     *
     * The active camera in a scene effects the rendering location in the viewport for each sprite.
     *
     * Sprites can be animated using the animation system.
     * Sprites can have physics applied to them via their node binding.
     */
    class Sprite final
        : public Graphics::Drawable
        , public Core::AnimationTarget {
        friend class Scenes::Node;

    public:
        /** This drawable's type: getType() returns it, and drawableCast checks it. */
        static constexpr Type kType = Type::SPRITE;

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
         * Image keyframe index property. Data=index
         */
        static constexpr int kAnimateKeyframe = 3;

        /**
         * Defines the offset for position.
         */
        enum class Offset : std::uint8_t {
            OFFSET_LEFT = 0x01,
            OFFSET_HCENTER = 0x02,
            OFFSET_RIGHT = 0x04,
            OFFSET_TOP = 0x10,
            OFFSET_VCENTER = 0x20,
            OFFSET_BOTTOM = 0x40,
            OFFSET_ANCHOR = 0x80,
            OFFSET_TOP_LEFT = OFFSET_TOP | OFFSET_LEFT,
            OFFSET_VCENTER_LEFT = OFFSET_VCENTER | OFFSET_LEFT,
            OFFSET_BOTTOM_LEFT = OFFSET_BOTTOM | OFFSET_LEFT,
            OFFSET_TOP_HCENTER = OFFSET_TOP | OFFSET_HCENTER,
            OFFSET_VCENTER_HCENTER = OFFSET_VCENTER | OFFSET_HCENTER,
            OFFSET_BOTTOM_HCENTER = OFFSET_BOTTOM | OFFSET_HCENTER,
            OFFSET_TOP_RIGHT = OFFSET_TOP | OFFSET_RIGHT,
            OFFSET_VCENTER_RIGHT = OFFSET_VCENTER | OFFSET_RIGHT,
            OFFSET_BOTTOM_RIGHT = OFFSET_BOTTOM | OFFSET_RIGHT
        };
        using enum Offset;

        /** A set of offset bits. */
        using Offsets = Core::Flags<Offset>;

        [[nodiscard]] friend constexpr Offsets operator|(Offset a, Offset b) noexcept {
            return Offsets(a) | b;
        }

        /**
         * Defines the flip flags used for rendering the sprite.
         */
        enum class FlipFlags : std::uint8_t { FLIP_NONE, FLIP_VERTICAL, FLIP_HORIZONTAL };
        using enum FlipFlags;

        /** A set of flips. */
        using Flips = Core::Flags<FlipFlags>;

        [[nodiscard]] friend constexpr Flips operator|(FlipFlags a, FlipFlags b) noexcept {
            return Flips(a) | b;
        }

        /**
         * Create a sprite image using
         *
         * @param imagePath The path to the image to create the sprite from.
         * @param width The width of a frame.
         * @param height The width of a frame.
         * @param effect The custom effect to render with.
         * @return The new sprite.
         */
        [[nodiscard]] static SpritePtr create(const std::string& imagePath, float width = -1, float height = -1,
                                              Graphics::Effect* = nullptr) noexcept;

        /**
         * Creates a sprite from a user specified source region within the image.
         *
         * Passing -1 for width/height or source.width/.height,
         * will default to using the images width/height.
         *
         * @param imagePath The path to the image to create the sprite from.
         * @param width The width of a frame.
         * @param height The width of a frame.
         * @param source The starting frame source region used from the image.
         * @param frameCount The number from frames to source clips from.
         * @param effect The custom effect to render with.
         * @return The new sprite.
         */
        [[nodiscard]] static SpritePtr create(const std::string& imagePath, float width, float height,
                                              const Graphics::Rectangle& source, unsigned int frameCount = 1,
                                              Graphics::Effect* = nullptr) noexcept;

        /**
         * Creates a sprite from properties.
         *
         * @param properties The properties object to create from.
         * @return The new Sprite.
         */
        [[nodiscard]] static SpritePtr create(Scenes::Properties* properties) noexcept;

        /**
         * Constructor.
         *
         * @param key Only Sprite's own factories can make it.
         */
        explicit Sprite(Core::FactoryKey<Sprite> /*key*/) noexcept {}

        /**
         * Destructor.
         */
        ~Sprite() override = default;

        /**
         * Gets the width of the sprite.
         *
         * @return The width of the sprite.
         */
        [[nodiscard]] float getWidth() const noexcept {
            return _width;
        }

        /**
         * Gets the height of the sprite.
         *
         * @return The height of the sprite.
         */
        [[nodiscard]] float getHeight() const noexcept {
            return _height;
        }

        /**
         * Sets the offset used for how much to locally adjust the bounds of the sprite.
         *
         * Note: The default offset is Offset::OFFSET_BOTTOM_LEFT
         *
         * @param offset The offset used for how much to locally adjust the bounds of the sprite.
         */
        void setOffset(Offset offset) noexcept {
            _offset = offset;
        }

        /**
         * Gets the offset used for how much to locally adjust the bounds of the sprite.
         *
         * Note: The default offset is Offset::OFFSET_BOTTOM_LEFT
         *
         * @return The offset used for how much to locally adjust the bounds of the sprite.
         */
        [[nodiscard]] Offset getOffset() const noexcept {
            return _offset;
        }

        /**
         * Sets the anchor which is a origin ratio of the sprite width and height from [0.0,1.0].
         *
         * @param anchor The anchor which is a origin ratio of the sprite width and height from [0.0,1.0].
         */
        void setAnchor(const Math::Vector2& anchor) noexcept {
            _anchor = anchor;
        }

        /**
         * Gets the anchor which is a origin ratio of the sprite width and height from [0.0,1.0].
         *
         * @return The anchor which is a origin ratio of the sprite width and height from [0.0,1.0].
         */
        [[nodiscard]] const Math::Vector2& getAnchor() const noexcept {
            return _anchor;
        }

        /**
         * Sets the flip flags used for rendering the sprite.
         *
         * @param flipFlags The flip flags used for rendering the sprite.
         * @see Sprite::FlipFlags
         */
        void setFlip(Flips flipFlags) noexcept {
            _flipFlags = flipFlags;
        }

        /**
         * Gets the flip flags used for rendering the sprite.
         *
         * @return The flip flags used for rendering the sprite.
         * @see Sprite::FlipFlags
         */
        [[nodiscard]] Flips getFlip() const noexcept {
            return _flipFlags;
        }

        /**
         * Sets the source region from the source image.
         *
         * @param frameIndex The frame index to specify the source region for.
         * @param source The source clip region from the source image.
         */
        void setFrameSource(unsigned int frameIndex, const Graphics::Rectangle& source) noexcept;

        /**
         * Gets the source region from the source image.
         *
         * @param frameIndex The frame index to get the source region from.
         * @return The source clip region from the source image.
         */
        [[nodiscard]] const Graphics::Rectangle& getFrameSource(unsigned int frameIndex) const noexcept;

        /**
         * Computes the source frames for sprites with frameCount > 1.
         *
         * This walks the image starting from the first source region and traverses
         * the image moving across the image by the frame stride and then wrapping at the
         * edges of the image.
         *
         * @param frameStride The number of frames to move across before moving down or wrapping to the top.
         * @param framePadding The number of pixels used as padding between frame.
         */
        void computeFrames(unsigned int frameStride = 0, unsigned int framePadding = 1) noexcept;

        /**
         * Gets the number of frames this sprite can render.
         *
         * @return The total number of frames this sprite can render.
         */
        [[nodiscard]] unsigned int getFrameCount() const noexcept {
            return _frameCount;
        }

        /**
         * Gets the number of frames to travel across before
         * wrapping to the next row or column.
         *
         * @return The total number of frames this sprite can render.
         */
        [[nodiscard]] unsigned int getFrameStride() const noexcept {
            return _frameStride;
        }

        /**
         * Gets the source padding in pixels around the source region.
         *
         * @return The source flip flags from the source image.
         * @see Sprite::FlipFlags
         */
        [[nodiscard]] unsigned int getFramePadding() const noexcept {
            return _framePadding;
        }

        /**
         * Sets the current frame index to be rendered.
         *
         * @param index The current frame index to be rendered.
         */
        void setFrameIndex(unsigned int index) noexcept {
            _frameIndex = index;
        }

        /**
         * Gets the current frame index to be rendered.
         *
         * @return The current frame index to be rendered.
         */
        [[nodiscard]] unsigned int getFrameIndex() const noexcept {
            return _frameIndex;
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
         * Sets the blend mode for the sprite.
         *
         * @param mode The blend mode for the sprite.
         */
        void setBlendMode(Graphics::BlendMode mode) noexcept;

        /**
         * Gets the blend mode for the sprite.
         *
         * @return The blend mode for the sprite.
         */
        [[nodiscard]] Graphics::BlendMode getBlendMode() const noexcept {
            return _blendMode;
        }

        /**
         * Gets the texture sampler used when sampling the texture.
         * This can be modified for controlling sampler setting such as
         * filtering modes.
         *
         * @return The texture sampler used when sampling the texture.
         */
        [[nodiscard]] Renderer::Texture::Sampler* getSampler() const noexcept {
            return _batch->getSampler();
        }

        /**
         * Gets the StateBlock for the SpriteBatch.
         *
         * The returned state block controls the renderer state used when drawing items
         * with this sprite batch. Modification can be made to the returned state block
         * to change how primitives are rendered.
         *
         * @return The StateBlock for this SpriteBatch.
         */
        [[nodiscard]] Renderer::RenderState::StateBlock* getStateBlock() const noexcept {
            return _batch->getStateBlock();
        }

        /**
         * Gets the material used by sprite batch.
         *
         * @return The material used by the sprite batch.
         */
        [[nodiscard]] Renderer::Material* getMaterial() const noexcept {
            return _batch->getMaterial();
        }

        /**
         * @see Drawable::draw
         */
        unsigned int draw(bool wireframe = false) noexcept override;

    protected:
        /**
         * operator=
         */
        Sprite& operator=(const Sprite& sprite) noexcept {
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
        float _width{0.0f};
        float _height{0.0f};
        Offset _offset{OFFSET_BOTTOM_LEFT};
        Math::Vector2 _anchor{0.5f, 0.5f};
        Flips _flipFlags{};
        unsigned int _frameCount{1};
        unsigned int _frameStride{0};
        unsigned int _framePadding{1};
        unsigned int _frameIndex{0};
        float _opacity{1.0f};
        Math::Vector4 _color{Math::Vector4::one()};
        Graphics::BlendMode _blendMode{Graphics::BlendMode::ALPHA};
        std::unique_ptr<Graphics::Rectangle[]> _frames;
        std::shared_ptr<Graphics::SpriteBatch> _batch;
    };

}  // namespace OnePlay::Sprites

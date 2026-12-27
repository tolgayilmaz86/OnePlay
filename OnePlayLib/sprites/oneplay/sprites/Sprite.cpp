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
#include <oneplay/core/AnimationValue.h>
#include <oneplay/graphics/BlendMode.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/sprites/Sprite.h>

namespace {
    LOG_DECLARE_MODULE(Sprite);
}

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;
using namespace OnePlay::Sprites;

namespace {

    //----------------------------------------------------------------------------
    /**
     * Parses a string to get the corresponding sprite offset enum value.
     *
     * @param str The string to parse.
     * @param offset The sprite offset enum value that is set based on the parsed string.
     * @return true if the string was successfully parsed; false if the string is empty or
     *         could not be parsed.
     */
    static bool parseOffset(std::string_view str, Sprite::Offset* offset) noexcept {
        assert(offset);

        if (str.empty()) {
            *offset = Sprite::OFFSET_LEFT;
            return false;
        }

        if (str == "OFFSET_LEFT") {
            *offset = Sprite::OFFSET_LEFT;
        } else if (str == "OFFSET_HCENTER") {
            *offset = Sprite::OFFSET_HCENTER;
        } else if (str == "OFFSET_RIGHT") {
            *offset = Sprite::OFFSET_RIGHT;
        } else if (str == "OFFSET_TOP") {
            *offset = Sprite::OFFSET_TOP;
        } else if (str == "OFFSET_VCENTER") {
            *offset = Sprite::OFFSET_VCENTER;
        } else if (str == "OFFSET_BOTTOM") {
            *offset = Sprite::OFFSET_BOTTOM;
        } else if (str == "OFFSET_ANCHOR") {
            *offset = Sprite::OFFSET_ANCHOR;
        } else if (str == "OFFSET_TOP_LEFT") {
            *offset = Sprite::OFFSET_TOP_LEFT;
        } else if (str == "OFFSET_VCENTER_LEFT") {
            *offset = Sprite::OFFSET_VCENTER_LEFT;
        } else if (str == "OFFSET_BOTTOM_LEFT") {
            *offset = Sprite::OFFSET_BOTTOM_LEFT;
        } else if (str == "OFFSET_TOP_HCENTER") {
            *offset = Sprite::OFFSET_TOP_HCENTER;
        } else if (str == "OFFSET_VCENTER_HCENTER") {
            *offset = Sprite::OFFSET_VCENTER_HCENTER;
        } else if (str == "OFFSET_BOTTOM_HCENTER") {
            *offset = Sprite::OFFSET_BOTTOM_HCENTER;
        } else if (str == "OFFSET_TOP_RIGHT") {
            *offset = Sprite::OFFSET_TOP_RIGHT;
        } else if (str == "OFFSET_VCENTER_RIGHT") {
            *offset = Sprite::OFFSET_VCENTER_RIGHT;
        } else if (str == "OFFSET_BOTTOM_RIGHT") {
            *offset = Sprite::OFFSET_BOTTOM_RIGHT;
        } else {
            Log::Error("Failed to get corresponding sprite offset for unsupported value '{}'.", str);
            *offset = Sprite::OFFSET_LEFT;
            return false;
        }

        return true;
    }

    //----------------------------------------------------------------------------
    /**
     * Parses a string to get the corresponding sprite flip flags enum value.
     *
     * @param str The string to parse.
     * @param flip The sprite flip flags enum value that is set based on the parsed string.
     * @return true if the string was successfully parsed; false if the string is empty or
     *         could not be parsed.
     */
    static bool parseFlipFlags(std::string_view str, Sprite::Flips* flip) noexcept {
        assert(flip);

        if (str.empty()) {
            *flip = Sprite::FLIP_NONE;
            return false;
        }

        if (str == "FLIP_VERTICAL") {
            *flip = Sprite::FLIP_VERTICAL;
        } else if (str == "FLIP_HORIZONTAL") {
            *flip = Sprite::FLIP_HORIZONTAL;
        } else if (str == "FLIP_VERTICAL_HORIZONTAL") {
            *flip = Sprite::FLIP_VERTICAL | Sprite::FLIP_HORIZONTAL;
        } else if (str != "FLIP_NONE") {
            Log::Error("Failed to get corresponding sprite flip flag for unsupported value '{}'.", str);
            *flip = Sprite::FLIP_NONE;
            return false;
        } else {
            *flip = Sprite::FLIP_NONE;
        }

        return true;
    }

    // Remove parseBlendMode - now using BlendModeUtils::fromString

}  // namespace

namespace OnePlay::Sprites {

    //----------------------------------------------------------------------------
    SpritePtr Sprite::create(const std::string& imagePath, float width, float height, Effect* effect) noexcept {
        return Sprite::create(imagePath, width, height, Rectangle(0, 0, -1, -1), 1, effect);
    }

    //----------------------------------------------------------------------------
    SpritePtr Sprite::create(const std::string& imagePath, float width, float height, const Rectangle& source,
                             unsigned int frameCount, Effect* effect) noexcept {
        assert(width >= -1 && height >= -1);
        assert(source.width >= -1 && source.height >= -1);
        assert(frameCount > 0);

        std::shared_ptr<SpriteBatch> batch = SpriteBatch::create(imagePath, effect);
        if (!batch)
            return nullptr;
        batch->getSampler()->setWrapMode(Texture::CLAMP, Texture::CLAMP);
        batch->getSampler()->setFilterMode(Texture::Filter::LINEAR, Texture::Filter::LINEAR);
        batch->getStateBlock()->setDepthWrite(false);
        batch->getStateBlock()->setDepthTest(true);

        unsigned int imageWidth = batch->getSampler()->getTexture()->getWidth();
        unsigned int imageHeight = batch->getSampler()->getTexture()->getHeight();
        if (width == -1)
            width = imageWidth;
        if (height == -1)
            height = imageHeight;

        SpritePtr sprite = std::make_shared<Sprite>(Core::FactoryKey<Sprite>{});
        sprite->_width = width;
        sprite->_height = height;
        sprite->_batch = std::move(batch);

        sprite->_frameCount = frameCount;
        sprite->_frames = std::make_unique<Rectangle[]>(frameCount);
        sprite->_frames[0] = source;
        if (sprite->_frames[0].width == -1.0f)
            sprite->_frames[0].width = imageWidth;
        if (sprite->_frames[0].height == -1.0f)
            sprite->_frames[0].height = imageHeight;

        return sprite;
    }

    //----------------------------------------------------------------------------
    SpritePtr Sprite::create(Properties* properties) noexcept {
        // Check if the Properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "sprite") {
            Log::Error("Properties object must be non-null and have namespace equal to 'sprite'.");
            return nullptr;
        }

        // Get image path.
        const std::string imagePath(properties->getString("path"));
        if (imagePath.empty()) {
            Log::Error("Sprite is missing required image file path.");
            return nullptr;
        }

        // Don't support loading custom effects
        Effect* effect = nullptr;

        // Get width and height
        float width = -1.0f;
        float height = -1.0f;
        float widthPercentage = 0.0f;
        float heightPercentage = 0.0f;
        if (properties->exists("width")) {
            if (properties->getType("width") == Properties::NUMBER) {
                // Number only (200)
                width = properties->getFloat("width");
            } else {
                // Number and something else (200%)
                widthPercentage = properties->getFloat("width") / 100.0f;
            }
        }
        if (properties->exists("height")) {
            if (properties->getType("height") == Properties::NUMBER) {
                height = properties->getFloat("height");
            } else {
                heightPercentage = properties->getFloat("height") / 100.0f;
            }
        }

        SpritePtr sprite;
        if (properties->exists("source")) {
            // Get source frame
            // x, y, width and height.
            Rectangle source;
            if (const std::optional<Vector4> frame = properties->get<Vector4>("source"))
                source.set(frame->x, frame->y, frame->z, frame->w);

            // Get frame count
            int frameCount = properties->getInt("frameCount");
            if (frameCount < 0) {
                Log::Warning("Sprites require at least one frame. Defaulting to frame count 1.");
            }
            if (frameCount < 1) {
                frameCount = 1;
            }

            // Load sprite
            sprite = Sprite::create(imagePath, width, height, source, frameCount, effect);
        } else {
            // Load sprite
            sprite = Sprite::create(imagePath, width, height, effect);
        }

        // Edit scaling of sprites if needed
        if (widthPercentage != 0.0f || heightPercentage != 0.0f) {
            if (widthPercentage != 0.0f) {
                sprite->_width *= widthPercentage;
                sprite->_frames[0].width *= widthPercentage;
            }
            if (heightPercentage != 0.0f) {
                sprite->_height *= heightPercentage;
                sprite->_frames[0].height *= heightPercentage;
            }
        }

        // Get anchor
        if (const std::optional<Vector2> anchor = properties->get<Vector2>("anchor"))
            sprite->setAnchor(*anchor);

        // Get color
        if (const std::optional<Vector4> color = properties->get<Color>("color"))
            sprite->setColor(*color);

        // Get opacity
        if (properties->exists("opacity")) {
            sprite->setOpacity(properties->getFloat("opacity"));
        }

        // Use centralized BlendMode parsing
        const std::string blendModeStr(properties->getString("blendMode"));
        if (!blendModeStr.empty()) {
            sprite->setBlendMode(BlendModeUtils::fromString(blendModeStr));
        }

        // Get flip flags
        Flips flags;
        if (parseFlipFlags(properties->getString("flip"), &flags)) {
            sprite->setFlip(flags);
        }

        // Get sprite offset
        Offset offset;
        if (parseOffset(properties->getString("offset"), &offset)) {
            sprite->setOffset(offset);
        }

        return sprite;
    }

    //----------------------------------------------------------------------------
    void Sprite::setFrameSource(unsigned int frameIndex, const Rectangle& source) noexcept {
        assert(frameIndex < _frameCount);

        _frames[frameIndex] = source;
    }

    //----------------------------------------------------------------------------
    const Rectangle& Sprite::getFrameSource(unsigned int frameIndex) const noexcept {
        assert(frameIndex < _frameCount);

        return _frames[frameIndex];
    }

    //----------------------------------------------------------------------------
    void Sprite::computeFrames(unsigned int frameStride, unsigned int framePadding) noexcept {
        _frameStride = frameStride;
        _framePadding = framePadding;

        if (_frameCount < 2)
            return;
        unsigned int imageWidth = _batch->getSampler()->getTexture()->getWidth();
        unsigned int imageHeight = _batch->getSampler()->getTexture()->getHeight();

        // If we have a stride then compute the wrap width
        float strideWidth;
        if (_frameStride > 0)
            strideWidth = _frameStride * _frames[0].width;
        else
            strideWidth = imageWidth;

        // Mark the start as reference
        float x = _frames[0].x;
        float y = _frames[0].y;

        // Compute frames 1+
        for (size_t frameIndex = 1; frameIndex < _frameCount; frameIndex++) {
            _frames[frameIndex].x = x;
            _frames[frameIndex].y = y;
            _frames[frameIndex].width = _width;
            _frames[frameIndex].height = _height;

            x += _frames[frameIndex].width + (float)_framePadding;
            if (x >= strideWidth) {
                y += _frames[frameIndex].height + (float)_framePadding;
                if (y >= imageHeight) {
                    y = 0.0f;
                }
                x = 0.0f;
            }
        }
    }

    //----------------------------------------------------------------------------
    void Sprite::setBlendMode(BlendMode mode) noexcept {
        // Use centralized BlendMode utility
        BlendModeUtils::applyToStateBlock(_batch->getStateBlock(), mode);
        _blendMode = mode;
    }

    //----------------------------------------------------------------------------
    unsigned int Sprite::draw(bool wireframe) noexcept {
        // Apply scene camera projection and translation offsets
        Vector3 position = Vector3::zero();
        if (_node && _node->getScene()) {
            Camera* activeCamera = _node->getScene()->getActiveCamera();
            if (activeCamera) {
                Node* cameraNode = _node->getScene()->getActiveCamera()->getNode();
                if (cameraNode) {
                    // Scene projection
                    Matrix projectionMatrix;
                    projectionMatrix = _node->getProjectionMatrix();
                    _batch->setProjectionMatrix(projectionMatrix);

                    // Camera translation offsets
                    position.x -= cameraNode->getTranslationWorld().x;
                    position.y -= cameraNode->getTranslationWorld().y;
                }
            }

            // Apply node translation offsets
            Vector3 translation = _node->getTranslationWorld();
            position.x += translation.x;
            position.y += translation.y;
            position.z += translation.z;
        }

        // Apply local offset translation offsets
        if (Core::hasFlag(_offset, OFFSET_HCENTER))
            position.x -= _width * 0.5f;
        if (Core::hasFlag(_offset, OFFSET_RIGHT))
            position.x -= _width;
        if (Core::hasFlag(_offset, OFFSET_VCENTER))
            position.y -= _height * 0.5f;
        if (Core::hasFlag(_offset, OFFSET_TOP))
            position.y -= _height;
        if (Core::hasFlag(_offset, OFFSET_ANCHOR)) {
            position.x -= _width * _anchor.x;
            position.y -= _height * _anchor.y;
        }

        // Apply node scale and rotation
        Radians rotationAngle;
        Vector2 scale = Vector2(_width, _height);
        if (_node) {
            // Apply node rotation
            const Quaternion& rot = _node->getRotation();
            if (rot.x != 0.0f || rot.y != 0.0f || rot.z != 0.0f)
                rotationAngle = rot.toAxisAngle(nullptr);

            // Apply node scale
            if (_node->getScaleX() != 1.0f)
                scale.x *= _node->getScaleX();
            if (_node->getScaleY() != 1.0f)
                scale.y *= _node->getScaleY();
        }

        // Apply flip flags
        if (_flipFlags.has(FLIP_HORIZONTAL)) {
            position.x += scale.x;
            scale.x = -scale.x;
        }
        if (_flipFlags.has(FLIP_VERTICAL)) {
            position.y += scale.y;
            scale.y = -scale.y;
        }

        // TODO: Proper batching from cache based on batching rules (image, layers, etc)
        _batch->start();
        _batch->draw(position, _frames[_frameIndex], scale, Vector4(_color.x, _color.y, _color.z, _color.w * _opacity),
                     _anchor, rotationAngle);
        _batch->finish();

        return 1;
    }

    //----------------------------------------------------------------------------
    DrawablePtr Sprite::cloneDrawable(NodeCloneContext& context) const noexcept {
        auto spriteClone = std::make_shared<Sprite>(Core::FactoryKey<Sprite>{});

        // Clone animations
        AnimationTarget::cloneInto(spriteClone.get(), context);

        // Get copied node if it exists
        if (Node* node = getNode()) {
            NodePtr clonedNode = context.findClonedNode(node);
            if (clonedNode) {
                spriteClone->setNode(clonedNode.get());
            }
        }

        // Clone properties
        spriteClone->_width = _width;
        spriteClone->_height = _height;
        spriteClone->_offset = _offset;
        spriteClone->_anchor = _anchor;
        spriteClone->_flipFlags = _flipFlags;
        spriteClone->_opacity = _opacity;
        spriteClone->_color = _color;
        spriteClone->_blendMode = _blendMode;
        spriteClone->_frameCount = _frameCount;
        spriteClone->_frameStride = _frameStride;
        spriteClone->_framePadding = _framePadding;
        spriteClone->_frameIndex = _frameIndex;
        spriteClone->_batch = _batch;

        spriteClone->_frames = std::make_unique<Rectangle[]>(_frameCount);
        std::copy(_frames.get(), _frames.get() + _frameCount, spriteClone->_frames.get());

        return spriteClone;
    }

    //----------------------------------------------------------------------------
    std::optional<int> Sprite::getPropertyId(TargetType type, std::string_view propertyIdStr) noexcept {
        if (type == AnimationTarget::TRANSFORM) {
            if (propertyIdStr == "ANIMATE_OPACITY") {
                return Sprite::kAnimateOpacity;
            } else if (propertyIdStr == "ANIMATE_COLOR") {
                return Sprite::kAnimateColor;
            } else if (propertyIdStr == "ANIMATE_KEYFRAME") {
                return Sprite::kAnimateKeyframe;
            }
        }

        return AnimationTarget::getPropertyId(type, propertyIdStr);
    }

    //----------------------------------------------------------------------------
    unsigned int Sprite::getAnimationPropertyComponentCount(int propertyId) const noexcept {
        switch (propertyId) {
            case kAnimateOpacity: return 1;
            case kAnimateColor: return 4;
            case kAnimateKeyframe: return 1;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    void Sprite::getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept {
        switch (propertyId) {
            case kAnimateOpacity: value.setFloat(0, _opacity); break;
            case kAnimateColor:
                value.setFloat(0, _color.x);
                value.setFloat(1, _color.y);
                value.setFloat(2, _color.z);
                value.setFloat(3, _color.w);
                break;
            case kAnimateKeyframe: value.setFloat(0, (float)_frameIndex); break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void Sprite::setAnimationPropertyValue(int propertyId, AnimationValue& value, float blendWeight) noexcept {
        switch (propertyId) {
            case kAnimateOpacity: setOpacity(Curve::lerp(blendWeight, _opacity, value.getFloat(0))); break;
            case kAnimateColor:
                setColor(Vector4(Curve::lerp(blendWeight, _color.x, value.getFloat(0)),
                                 Curve::lerp(blendWeight, _color.x, value.getFloat(1)),
                                 Curve::lerp(blendWeight, _color.x, value.getFloat(2)),
                                 Curve::lerp(blendWeight, _color.x, value.getFloat(3))));
                break;
            case kAnimateKeyframe: _frameIndex = (unsigned int)value.getFloat(0); break;
            default: break;
        }
    }

}  // namespace OnePlay::Sprites

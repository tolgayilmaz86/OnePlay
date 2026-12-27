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
#include <oneplay/framework/Game.h>
#include <oneplay/math/Matrix.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/ui/Text.h>

namespace {
    LOG_DECLARE_MODULE(Text);
}

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    Text::~Text() {
        // _drawFont is a child of _font, so it should never be released
        _drawFont = nullptr;
    }

    //----------------------------------------------------------------------------
    TextPtr Text::create(const std::string& fontPath, const std::string& str, const Vector4& color,
                         unsigned int size) noexcept {
        Core::Result<FontPtr> loaded = Font::create(fontPath);
        if (!loaded)
            return nullptr;
        FontPtr font = *std::move(loaded);
        Font* drawFont;

        if (size == 0) {
            size = font->_size;
            drawFont = font.get();
        } else {
            // Delegate to closest sized font
            drawFont = font->findClosestSize(size);
            size = drawFont->_size;
        }

        unsigned int widthOut, heightOut;
        font->measureText(str, size, &widthOut, &heightOut);
        TextPtr text = std::make_shared<Text>(Core::FactoryKey<Text>{});
        text->_font = font;
        text->_drawFont = drawFont;
        text->_text = str;
        text->_size = size;
        text->_width = (float)widthOut + 1;
        text->_height = (float)heightOut + 1;
        text->_color = color;

        return text;
    }

    //----------------------------------------------------------------------------
    TextPtr Text::create(Properties* properties) noexcept {
        // Check if the Properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "text") {
            Log::Error("Properties object must be non-null and have namespace equal to 'text'.");
            return nullptr;
        }

        // Get font path.
        const std::string fontPath(properties->getString("font"));
        if (fontPath.empty()) {
            Log::Error("Text is missing required font file path.");
            return nullptr;
        }

        // Get text
        const std::string text(properties->getString("text"));
        if (text.empty()) {
            Log::Error("Text is missing required 'text' value.");
            return nullptr;
        }

        // Get size
        int size = properties->getInt("size");  // Default return is 0 if a value doesn't exist
        if (size < 0) {
            Log::Warning(
                "Text size must be a positive value, with zero being default font size. Using "
                "default font size.");
            size = 0;
        }

        // Get text color
        const Vector4 color = properties->get<Color>("color").value_or(Vector4::one());

        // Create
        return Text::create(fontPath, text, color, size);
    }

    //----------------------------------------------------------------------------
    DrawablePtr Text::cloneDrawable(NodeCloneContext& context) const noexcept {
        auto textClone = std::make_shared<Text>(Core::FactoryKey<Text>{});
        textClone->_font = _font;
        textClone->_drawFont = _drawFont;
        textClone->_text = _text;
        textClone->_size = _size;
        textClone->_width = _width;
        textClone->_height = _height;
        textClone->_wrap = _wrap;
        textClone->_rightToLeft = _rightToLeft;
        textClone->_align = _align;
        textClone->_clip = _clip;
        textClone->_opacity = _opacity;
        textClone->_color = _color;
        return textClone;
    }

    //----------------------------------------------------------------------------
    unsigned int Text::draw(bool wireframe) noexcept {
        // Apply scene camera projection and translation offsets
        Rectangle viewport = Game::getInstance()->getViewport();
        Vector3 position = Vector3::zero();

        // Font is always using a offset projection matrix to top-left. So we need to adjust it back to cartesian
        position.x += viewport.width / 2;
        position.y += viewport.height / 2;
        Rectangle clipViewport = _clip;
        if (_node && _node->getScene()) {
            Camera* activeCamera = _node->getScene()->getActiveCamera();
            if (activeCamera) {
                Node* cameraNode = _node->getScene()->getActiveCamera()->getNode();
                if (cameraNode) {
                    // Camera translation offsets
                    position.x -= cameraNode->getTranslationWorld().x;
                    position.y += cameraNode->getTranslationWorld().y - getHeight();
                }
            }

            // Apply node translation offsets
            Vector3 translation = _node->getTranslationWorld();
            position.x += translation.x;
            position.y -= translation.y;

            if (!clipViewport.isEmpty()) {
                clipViewport.x += position.x;
                clipViewport.y += position.y;
            }
        }
        _drawFont->start();
        _drawFont->drawText(_text, Rectangle(position.x, position.y, _width, _height),
                            Vector4(_color.x, _color.y, _color.z, _color.w * _opacity), _size,
                            {.justify = _align, .wrap = _wrap, .rightToLeft = _rightToLeft, .clip = clipViewport});
        _drawFont->finish();
        return 1;
    }

    //----------------------------------------------------------------------------
    std::optional<int> Text::getPropertyId(TargetType type, std::string_view propertyIdStr) noexcept {
        if (type == AnimationTarget::TRANSFORM) {
            if (propertyIdStr == "ANIMATE_OPACITY") {
                return Text::kAnimateOpacity;
            } else if (propertyIdStr == "ANIMATE_COLOR") {
                return Text::kAnimateColor;
            }
        }

        return AnimationTarget::getPropertyId(type, propertyIdStr);
    }

    //----------------------------------------------------------------------------
    unsigned int Text::getAnimationPropertyComponentCount(int propertyId) const noexcept {
        switch (propertyId) {
            case kAnimateOpacity: return 1;
            case kAnimateColor: return 4;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    void Text::getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept {
        switch (propertyId) {
            case kAnimateOpacity: value.setFloat(0, _opacity); break;
            case kAnimateColor:
                value.setFloat(0, _color.x);
                value.setFloat(1, _color.y);
                value.setFloat(2, _color.z);
                value.setFloat(3, _color.w);
                break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void Text::setAnimationPropertyValue(int propertyId, AnimationValue& value, float blendWeight) noexcept {
        switch (propertyId) {
            case kAnimateOpacity: setOpacity(Curve::lerp(blendWeight, _opacity, value.getFloat(0))); break;
            case kAnimateColor:
                setColor(Vector4(Curve::lerp(blendWeight, _color.x, value.getFloat(0)),
                                 Curve::lerp(blendWeight, _color.x, value.getFloat(1)),
                                 Curve::lerp(blendWeight, _color.x, value.getFloat(2)),
                                 Curve::lerp(blendWeight, _color.x, value.getFloat(3))));
                break;
            default: break;
        }
    }

}  // namespace OnePlay::UI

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
#include <oneplay/framework/Game.h>
#include <oneplay/ui/Slider.h>
#include <oneplay/utils/StringUtil.h>

#include <array>

namespace {
    LOG_DECLARE_MODULE(Slider);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    // Fraction of slider to scroll when mouse scrollwheel is used.
    static constexpr float kScrollWheelFraction = 0.1f;
    // Fraction of slider to scroll for a delta of 1.0f when a gamepad or keyboard is used.
    static constexpr float kMoveFraction = 0.005f;

    //----------------------------------------------------------------------------
    SliderPtr Slider::create(const std::string& id, Theme::Style* style) noexcept {
        auto slider = std::make_shared<Slider>();
        slider->_id = id;
        slider->initialize("Slider", style, nullptr);
        return slider;
    }

    //----------------------------------------------------------------------------
    ControlPtr Slider::create(Theme::Style* style, Properties* properties) noexcept {
        auto slider = std::make_shared<Slider>();
        slider->initialize("Slider", style, properties);
        return slider;
    }

    //----------------------------------------------------------------------------
    void Slider::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Label::initialize(typeName, style, properties);

        if (properties) {
            _min = properties->getFloat("min");
            _max = properties->getFloat("max");
            _value = properties->getFloat("value");
            _step = properties->getFloat("step");
            _valueTextVisible = properties->getBool("valueTextVisible");
            _valueTextPrecision = properties->getInt("valueTextPrecision");

            if (properties->exists("valueTextAlignment")) {
                _valueTextAlignment = Font::getJustify(properties->getString("valueTextAlignment"));
            }
        }

        // Force value text to be updated
        setValue(_value);
    }

    //----------------------------------------------------------------------------
    void Slider::setValue(float value) noexcept {
        value = std::clamp(value, _min, _max);
        const bool changed = value != _value;
        _value = value;

        // Update the value text first, so that listeners told of the change read the new text. A
        // fixed buffer: the text is cut off, rather than overflowing, for a large value or precision.
        if (_valueTextVisible) {
            std::array<char, 64> buffer;
            _valueText = Utils::formatTo(buffer, "{:.{}f}", _value, _valueTextPrecision);
        }

        if (changed)
            valueChanged();
    }

    //----------------------------------------------------------------------------
    void Slider::setValueTextVisible(bool valueTextVisible) noexcept {
        if (valueTextVisible != _valueTextVisible) {
            _valueTextVisible = valueTextVisible;
            if (Core::hasFlag(_autoSize, AUTO_SIZE_HEIGHT))
                setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Slider::updateValue(int x, int y) noexcept {
        // Horizontal case.
        const Rectangle& markerRegion = _markerImage->getRegion();

        float markerPosition = (x - markerRegion.width * 0.5f) / (_viewportBounds.width - markerRegion.width);

        if (markerPosition > 1.0f) {
            markerPosition = 1.0f;
        } else if (markerPosition < 0.0f) {
            markerPosition = 0.0f;
        }

        float value = (markerPosition * (_max - _min)) + _min;
        if (_step > 0.0f) {
            int numSteps = round(value / _step);
            value = _step * numSteps;
        }

        setValue(value);
    }

    //----------------------------------------------------------------------------
    bool Slider::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        State state = getState();

        switch (evt) {
            case Touch::TOUCH_PRESS: updateValue(x, y); return true;

            case Touch::TOUCH_MOVE:
                if (state == ACTIVE) {
                    updateValue(x, y);
                    return true;
                }
                break;
            default: break;
        }

        return Control::touchEvent(evt, x, y, contactIndex);
    }

    //----------------------------------------------------------------------------
    static bool isScrollable(Container* container) noexcept {
        if (container->getScroll() != Container::SCROLL_NONE)
            return true;

        Container* parent = static_cast<Container*>(container->getParent());
        return parent ? isScrollable(parent) : false;
    }

    //----------------------------------------------------------------------------
    bool Slider::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        switch (evt) {
            case Mouse::MOUSE_WHEEL: {
                if (hasFocus() && !isScrollable(_parent)) {
                    float total = _max - _min;
                    float value = _value + (total * kScrollWheelFraction) * wheelDelta;

                    if (_step > 0.0f) {
                        int numSteps = round(value / _step);
                        value = _step * numSteps;
                    }

                    setValue(value);
                    return true;
                }
                break;
            }

            default: break;
        }

        // Return false to fall through to touch handling
        return false;
    }

    //----------------------------------------------------------------------------
    bool Slider::gamepadJoystickEvent(Gamepad* gamepad, unsigned int index) noexcept {
        // The right analog stick can be used to change a slider's value.
        if (index == 1) {
            Vector2 joy;
            gamepad->getJoystickValues(index, &joy);
            _gamepadValue = _value;
            _delta = joy.x;
            return true;
        }
        return Label::gamepadJoystickEvent(gamepad, index);
    }

    //----------------------------------------------------------------------------
    bool Slider::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        switch (evt) {
            case Keyboard::KEY_PRESS:
                switch (key) {
                    case Keyboard::KEY_LEFT_ARROW:
                        if (_step > 0.0f) {
                            setValue(std::max(_value - _step, _min));
                        } else {
                            setValue(std::max(_value - (_max - _min) * kMoveFraction, _min));
                        }
                        return true;

                    case Keyboard::KEY_RIGHT_ARROW:
                        if (_step > 0.0f) {
                            setValue(std::min(_value + _step, _max));
                        } else {
                            setValue(std::min(_value + (_max - _min) * kMoveFraction, _max));
                        }
                        return true;
                    default: break;
                }
                break;
            default: break;
        }

        return Control::keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    void Slider::update(float elapsedTime) noexcept {
        Label::update(elapsedTime);

        if (_delta != 0.0f) {
            float total = _max - _min;

            if (_step > 0.0f) {
                _gamepadValue += (total * kMoveFraction) * _delta;
                int numSteps = round(_gamepadValue / _step);
                setValue(_step * numSteps);
            } else {
                setValue(_value + (total * kMoveFraction) * _delta);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Slider::updateState(State state) noexcept {
        Label::updateState(state);

        _minImage = getImage("minCap", state);
        _maxImage = getImage("maxCap", state);
        _markerImage = getImage("marker", state);
        _trackImage = getImage("track", state);
    }

    //----------------------------------------------------------------------------
    void Slider::updateBounds() noexcept {
        Label::updateBounds();

        // Compute height of track (max of track, min/max and marker
        _trackHeight = _minImage->getRegion().height;
        _trackHeight = std::max(_trackHeight, _maxImage->getRegion().height);
        _trackHeight = std::max(_trackHeight, _markerImage->getRegion().height);
        _trackHeight = std::max(_trackHeight, _trackImage->getRegion().height);

        if (Core::hasFlag(_autoSize, AUTO_SIZE_HEIGHT)) {
            float height = _bounds.height + _trackHeight;
            if (_valueTextVisible)
                height += getFontSize(NORMAL);
            setHeightInternal(height);
        }
    }

    //----------------------------------------------------------------------------
    unsigned int Slider::drawImages(Form* form, const Rectangle& clip) noexcept {
        if (!(_minImage && _maxImage && _markerImage && _trackImage))
            return 0;

        // TODO: Vertical slider.

        // The slider is drawn in the center of the control (perpendicular to orientation).
        // The track is stretched according to orientation.
        // Caps and marker are not stretched.
        const Rectangle& minCapRegion = _minImage->getRegion();
        const Rectangle& maxCapRegion = _maxImage->getRegion();
        const Rectangle& markerRegion = _markerImage->getRegion();
        const Rectangle& trackRegion = _trackImage->getRegion();

        const Theme::UVs& minCap = _minImage->getUVs();
        const Theme::UVs& maxCap = _maxImage->getUVs();
        const Theme::UVs& marker = _markerImage->getUVs();
        const Theme::UVs& track = _trackImage->getUVs();

        Vector4 minCapColor = _minImage->getColor();
        Vector4 maxCapColor = _maxImage->getColor();
        Vector4 markerColor = _markerImage->getColor();
        Vector4 trackColor = _trackImage->getColor();

        Control::State state = getState();

        minCapColor.w *= _opacity;
        maxCapColor.w *= _opacity;
        markerColor.w *= _opacity;
        trackColor.w *= _opacity;

        SpriteBatch* batch = _style->getTheme()->getSpriteBatch();
        startBatch(form, batch);

        // Compute area to draw the slider track
        unsigned int fontSize = getFontSize(state);
        float startY, endY;
        if (_text.length() > 0) {
            if (_valueTextVisible) {
                // Both label and value text are visible.
                // Draw slider in the middle.
                startY = fontSize;
                endY = _viewportBounds.height - fontSize;
            } else {
                // Only label is visible
                if (Core::hasFlag(getTextAlignment(state), Font::ALIGN_BOTTOM)) {
                    // Draw slider above label
                    startY = 0;
                    endY = _viewportBounds.height - fontSize;
                } else {
                    // Draw slider below label
                    startY = fontSize;
                    endY = _viewportBounds.height;
                }
            }
        } else if (_valueTextVisible) {
            // Only value text is visible.
            if (Core::hasFlag(_valueTextAlignment, Font::ALIGN_BOTTOM)) {
                // Draw slider above value text
                startY = 0;
                endY = _viewportBounds.height - fontSize;
            } else {
                // Draw slider below value text
                startY = fontSize;
                endY = _viewportBounds.height;
            }
        } else {
            // Only the slider track is visible
            startY = 0;
            endY = _viewportBounds.height;
        }

        // Compute midpoint of track location
        float midY = _viewportBounds.y + startY + (endY - startY) * 0.5f;

        // Draw track below the slider text
        Vector2 pos(_viewportBounds.x + minCapRegion.width, midY - trackRegion.height * 0.5f);
        batch->draw(pos.x, pos.y, _viewportBounds.width - minCapRegion.width - maxCapRegion.width, trackRegion.height,
                    track.u1, track.v1, track.u2, track.v2, trackColor, _viewportClipBounds);

        // Draw min cap to the left of the track
        pos.y = midY - minCapRegion.height * 0.5f;
        pos.x = _viewportBounds.x;
        batch->draw(pos.x, pos.y, minCapRegion.width, minCapRegion.height, minCap.u1, minCap.v1, minCap.u2, minCap.v2,
                    minCapColor, _viewportClipBounds);

        // Draw max cap to the right of the track
        pos.x = _viewportBounds.right() - maxCapRegion.width;
        batch->draw(pos.x, pos.y, maxCapRegion.width, maxCapRegion.height, maxCap.u1, maxCap.v1, maxCap.u2, maxCap.v2,
                    maxCapColor, _viewportClipBounds);

        // Draw the marker at the correct position
        float markerPosition = (_value - _min) / (_max - _min);
        markerPosition *= _viewportBounds.width - markerRegion.width;
        pos.x = _viewportBounds.x + markerPosition;
        pos.y = midY - markerRegion.height * 0.5f;
        batch->draw(pos.x, pos.y, markerRegion.width, markerRegion.height, marker.u1, marker.v1, marker.u2, marker.v2,
                    markerColor, _viewportClipBounds);

        finishBatch(form, batch);

        return 4;
    }

    //----------------------------------------------------------------------------
    unsigned int Slider::drawText(Form* form, const Rectangle& clip) noexcept {
        unsigned int drawCalls = Label::drawText(form, clip);

        if (_valueTextVisible && _font) {
            Control::State state = getState();
            unsigned int fontSize = getFontSize(state);

            SpriteBatch* batch = _font->getSpriteBatch(fontSize);
            startBatch(form, batch);
            _font->drawText(_valueText, _textBounds, _textColor, fontSize,
                            {.justify = _valueTextAlignment,
                             .rightToLeft = getTextRightToLeft(state),
                             .clip = _viewportClipBounds});
            finishBatch(form, batch);

            ++drawCalls;
        }

        return drawCalls;
    }

    //----------------------------------------------------------------------------
    void Slider::valueChanged() noexcept {
        // Game code may release this control, say by closing its form: keep it until this returns.
        auto self = shared_from_this();
        notify(Control::Event::ValueChanged);
        onValueChanged.emit(this);
    }

}  // namespace OnePlay::UI

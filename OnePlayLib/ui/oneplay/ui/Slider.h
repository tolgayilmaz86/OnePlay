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
#include <oneplay/input/Touch.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/Button.h>
#include <oneplay/ui/Theme.h>

namespace OnePlay::UI {

    class Slider;

    /** Shared pointer type for Slider. */
    using SliderPtr = std::shared_ptr<Slider>;

    /**
     * Defines a slider control.
     *
     * A slider consists of a marker (grabber) that can slide along a track between two end-caps.
     */
    class Slider : public Label {
        friend class Container;
        friend class ControlFactory;

    public:
        /**
         * Creates a new Slider.
         *
         * @param id The slider ID.
         * @param style The slider style (optional).
         *
         * @return The new slider.
         */
        [[nodiscard]] static SliderPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "Slider"
         */
        std::string_view getTypeName() const noexcept override {
            return "Slider";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<Slider>() || Label::isKindOf(type);
        }

        /** The type of the slider's signals: each passes the control that sent the event. */
        using SliderSignal = Core::Signal<Slider, Slider*>;

        /** Sent when the slider's value changes. Keep the connection for as long as you listen. */
        SliderSignal onValueChanged;

        /**
         * Set the minimum value that can be set on this slider.
         *
         * @param min The new minimum.
         */
        void setMin(float min) noexcept {
            _min = min;
        }

        /**
         * Get the minimum value that can be set on this slider.
         *
         * @return The minimum value that can be set on this slider.
         */
        float getMin() const noexcept {
            return _min;
        }

        /**
         * Set the maximum value that can be set on this slider.
         *
         * @param max The new maximum.
         */
        void setMax(float max) noexcept {
            _max = max;
        }

        /**
         * Get the maximum value that can be set on this slider.
         *
         * @return The maximum value that can be set on this slider.
         */
        float getMax() const noexcept {
            return _max;
        }

        /**
         * Set this slider's step size.  If this is greater than zero, the marker
         * will snap to discrete multiples of the step size.
         *
         * @param step The new step size.
         */
        void setStep(float step) noexcept {
            _step = step;
        }

        /**
         * Get this slider's step size.
         *
         * @return This slider's step size.
         */
        float getStep() const noexcept {
            return _step;
        }

        /**
         * Set this slider's value.  The new value will be clamped to fit within
         * the slider's minimum and maximum values.
         *
         * @param value The new value.
         */
        void setValue(float value) noexcept;

        /**
         * Get this slider's current value.
         *
         * @return This slider's current value.
         */
        float getValue() const noexcept {
            return _value;
        }

        /**
         * Sets if the slider value text is rendered below the control.
         *
         * @param visible If the slider value text is rendered below the control.
         */
        void setValueTextVisible(bool visible) noexcept;

        /**
         * Gets if the slider value text is rendered below the control.
         *
         * @return true if the slider value text is rendered below the control, false if otherwise.
         */
        [[nodiscard]] bool isValueTextVisible() const noexcept {
            return _valueTextVisible;
        }

        /**
         * Sets the slider value text alignment.
         *
         * @param alignment the slider value text alignment.
         */
        void setValueTextAlignment(Font::Justify alignment) noexcept {
            _valueTextAlignment = alignment;
        }

        /**
         * Gets the slider value text alignment.
         *
         * @return The slider value text alignment.
         */
        Font::Justify getValueTextAlignment() const noexcept {
            return _valueTextAlignment;
        }

        /**
         * Sets the precision, which is the number floating point digits after the decimal.
         *
         * @param precision The number floating point precision/digits after the decimal.
         */
        void setValueTextPrecision(unsigned int precision) noexcept {
            _valueTextPrecision = precision;
        }

        /**
         * Gets the precision, which is the number floating point digits after the decimal.
         *
         * @return The number floating point precision/digits after the decimal.
         */
        unsigned int getValueTextPrecision() const noexcept {
            return _valueTextPrecision;
        }

        /**
         * Constructor.
         */
        Slider() = default;

        /**
         * Destructor.
         */
        ~Slider() override = default;

    protected:
        /**
         * Create a slider with a given style and properties.
         *
         * @param style The style to apply to this slider.
         * @param properties A properties object containing a definition of the slider (optional).
         *
         * @return The new slider as a shared_ptr.
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties = nullptr) noexcept;

        /**
         * @see Control::initialize
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * @see Control::KeyEvent
         */
        [[nodiscard]] bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept override;

        /**
         * @see Control::TouchEvent
         */
        [[nodiscard]] bool touchEvent(Input::Touch::TouchEvent evt, int x, int y,
                                      unsigned int contactIndex) noexcept override;

        /**
         * @see Control::MouseEvent
         */
        [[nodiscard]] bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept override;

        /**
         * @see Control::gamepadJoystickEvent
         */
        [[nodiscard]] bool gamepadJoystickEvent(Input::Gamepad* gamepad, unsigned int index) noexcept override;

        /**
         * @see Control::drawImages
         */
        [[nodiscard]] unsigned int drawImages(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * @see Control::drawText
         */
        [[nodiscard]] unsigned int drawText(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * @see Control::update
         */
        void update(float elapsedTime) noexcept override;

        /**
         * @see Control::updateState
         */
        void updateState(State state) noexcept override;

        /**
         * @see Control::updateBounds
         */
        void updateBounds() noexcept override;

        /**
         * The minimum value for the Slider.
         */
        float _min{0.f};

        /**
         * The maximum value for the Slider
         */
        float _max{0.f};

        /**
         * The Slider's step size.
         */
        float _step{0.f};

        /**
         * The Slider's current value.
         */
        float _value{0.f};

        /**
         * When a gamepad is in use, this stores how much to move the slider's value.
         */
        float _delta{0.f};

        /**
         * The image for the minimum slider value.
         */
        Theme::ThemeImage* _minImage{nullptr};

        /**
         * The image for the maximum slider value.
         */
        Theme::ThemeImage* _maxImage{nullptr};

        /**
         * The image for the slider track.
         */
        Theme::ThemeImage* _trackImage{nullptr};

        /**
         * The image for the slider marker.
         */
        Theme::ThemeImage* _markerImage{nullptr};

        /**
         * Whether to display this slider's value.
         */
        bool _valueTextVisible{false};

        /**
         * Alignment of value text.
         */
        Font::Justify _valueTextAlignment{Font::ALIGN_BOTTOM_HCENTER};

        /**
         * Number of digits after the decimal to draw for value text.
         */
        unsigned int _valueTextPrecision{1};

    private:
        /** Sends ValueChanged: the hook, then onValueChanged. */
        void valueChanged() noexcept;

        /**
         * Constructor.
         */
        Slider(const Slider& copy) noexcept;

        void updateValue(int x, int y) noexcept;

        /**
         * The text displayed by this slider if set to display its value.
         */
        std::string _valueText{};

        float _trackHeight{0.f};

        float _gamepadValue{0.f};
    };

}  // namespace OnePlay::UI

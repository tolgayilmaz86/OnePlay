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
#include <oneplay/input/Gamepad.h>
#include <oneplay/input/Keyboard.h>
#include <oneplay/input/Mouse.h>
#include <oneplay/input/Touch.h>
#include <oneplay/ui/Form.h>
#include <oneplay/utils/ReentrantList.h>

#include <array>
#include <memory>
#include <string_view>

namespace OnePlay::UI {

    class Container;
    class Control;

    /**
     * The forms of a game, the control with the focus, and the control each touch point presses
     * or hovers over: it sends input to the forms and moves the focus. The UI module owns it
     * (UIController::getFormManager); a form joins it when it is made.
     */
    class FormManager {
        friend class Form;

    public:
        /** Makes a manager without forms. */
        FormManager() noexcept = default;

        /** The forms that are left forget the manager. */
        ~FormManager();

        FormManager(const FormManager&) = delete;
        FormManager& operator=(const FormManager&) = delete;

        /**
         * Returns the form manager of the running UI module.
         *
         * @return The manager, or nullptr without a game or its UI module.
         */
        [[nodiscard]] static FormManager* find() noexcept;

        /**
         * Returns a form by its id.
         *
         * @param id The form's id.
         * @return The first form made with the id, or nullptr.
         */
        [[nodiscard]] Form* getForm(std::string_view id) noexcept;

        /**
         * Returns the control with the focus.
         *
         * @return The control, or nullptr when none has it.
         */
        [[nodiscard]] Control* getFocusControl() const noexcept;

        /**
         * Returns the control a touch point presses or hovers over.
         *
         * @param touchPoint The touch point; 0 for the mouse.
         * @return The control, or nullptr.
         */
        [[nodiscard]] Control* getActiveControl(unsigned int touchPoint = 0) const noexcept;

        /**
         * Gives a control the focus, or takes it from every control.
         *
         * @param control The control, or nullptr.
         */
        void setFocusControl(Control* control) noexcept;

        /** Updates the visible, enabled forms, and moves the focus with the first gamepad. */
        void update(float elapsedTime) noexcept;

        /**
         * Sends a touch to the forms.
         *
         * @return Whether a form took it.
         */
        [[nodiscard]] bool touchEvent(Input::Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept;

        /**
         * Sends a key to the control with the focus, and its parents.
         *
         * @return Whether a control took it.
         */
        [[nodiscard]] bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept;

        /**
         * Sends a mouse event to the forms.
         *
         * @return Whether a form took it.
         */
        [[nodiscard]] bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

        /**
         * Sends a gamepad's buttons to the control with the focus.
         *
         * @return Whether a control took them.
         */
        [[nodiscard]] bool gamepadButtonEvent(Input::Gamepad* gamepad) noexcept;

        /**
         * Sends a gamepad's trigger to the control with the focus.
         *
         * @return Whether a control took it.
         */
        [[nodiscard]] bool gamepadTriggerEvent(Input::Gamepad* gamepad, unsigned int index) noexcept;

        /**
         * Sends a gamepad's joystick to the control with the focus.
         *
         * @return Whether a control took it.
         */
        [[nodiscard]] bool gamepadJoystickEvent(Input::Gamepad* gamepad, unsigned int index) noexcept;

        /**
         * Lays the forms out again for a new window size.
         *
         * @param width The new window width.
         * @param height The new window height.
         */
        void resizeEvent(unsigned int width, unsigned int height) noexcept;

        /**
         * Forgets a control that leaves its container: it has the focus no more, and is active no more.
         *
         * @param control The control.
         */
        void controlRemoved(Control* control) noexcept;

        /**
         * Takes the focus from a control that was disabled, or from its children, and makes it
         * active no more.
         *
         * @param control The control.
         */
        void controlDisabled(Control* control) noexcept;

    private:
        void add(Form& form) noexcept;
        void remove(Form& form) noexcept;

        // Keeps a control alive while an event is sent to it: a handler may release it, or its whole form.
        [[nodiscard]] static ControlPtr hold(Control* control) noexcept;

        [[nodiscard]] Control* activeControl(std::size_t touchPoint) const noexcept;

        [[nodiscard]] bool pointerEvent(Form::PointerEvent evt, int x, int y, int param) noexcept;

        [[nodiscard]] Control* findInputControl(int* x, int* y, bool focus, unsigned int contactIndex) noexcept;

        [[nodiscard]] static Control* findInputControl(Control* control, int x, int y, bool focus,
                                                       unsigned int contactIndex) noexcept;

        [[nodiscard]] ControlPtr handlePointerPressRelease(int* x, int* y, bool pressed,
                                                           unsigned int contactIndex) noexcept;

        [[nodiscard]] ControlPtr handlePointerMove(int* x, int* y, unsigned int contactIndex) noexcept;

        // Makes control the active (pressed) or hover control of a touch point, and the one it had normal.
        void setActiveControl(unsigned int contactIndex, Control& control, Control::State state) noexcept;

        // Makes the active or hover control of a touch point normal, and forgets it.
        void clearActiveControl(unsigned int contactIndex) noexcept;

        [[nodiscard]] static bool screenToForm(Control* ctrl, int* x, int* y) noexcept;

        void pollGamepads() noexcept;

        [[nodiscard]] bool pollGamepad(Input::Gamepad* gamepad) noexcept;

        // Moves the focus in a container with the gamepad's pad or first stick; returns whether one is pushed.
        [[nodiscard]] bool moveFocusWithGamepad(const Input::Gamepad& gamepad, Container& parent, double now) noexcept;

        // Scrolls a container with the gamepad's (second) stick; returns whether it scrolls.
        [[nodiscard]] bool scrollWithGamepad(const Input::Gamepad& gamepad, Container& container) noexcept;

        // Gives the focus to a pressed control, or the nearest parent that takes it, or to none.
        void focusOnPress(Control* ctrl) noexcept;

        // Sends a pointer event to a control: a mouse event goes to its mouse handler, and on to its
        // touch handler for the left button and moves the mouse handler leaves.
        [[nodiscard]] static bool sendToControl(Control& ctrl, const Form::PointerEvent& evt, int x, int y, int param,
                                                unsigned int contactIndex) noexcept;

        // Sends a pointer event to the nearest scrolling container at or above a control.
        [[nodiscard]] static bool scrollNearestContainer(Control* ctrl, const Form::PointerEvent& evt, int formX,
                                                         int formY, int param) noexcept;

        // Every form, in the order they were created. A form may be created or destroyed while the
        // list is walked, from a control's callback for example (see Utils::ReentrantList).
        Utils::ReentrantList<Form*> _forms;

        // The control with the focus, and the active control of each touch point. Weak, so that a
        // control that goes is neither focused nor active any more, even if no one told the forms.
        std::weak_ptr<Control> _focusControl;
        std::array<std::weak_ptr<Control>, Input::Touch::kMaxTouchPoints> _activeControl;
        bool _shiftKeyDown{false};

        bool _gamepadScrolling{false};     // A gamepad scrolls a container.
        double _lastFocusChangeTime{0.0};  // When a gamepad last moved the focus, in absolute time.
    };

}  // namespace OnePlay::UI

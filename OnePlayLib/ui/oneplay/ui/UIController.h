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
#include <oneplay/framework/Module.h>
#include <oneplay/ui/FormManager.h>

namespace OnePlay::UI {

    /**
     * Runs the forms: it updates them after the game's update, gives them input before the game
     * gets it, and lays them out again when the window resizes.
     *
     * When the game starts, it adds a virtual gamepad for each "gamepads" namespace in game.config.yaml
     * that names a form. When the game shuts down, it releases the cached fonts, themes and control
     * factory.
     */
    class UIController final : public Framework::Module {
    public:
        /**
         * Constructs the controller. UIModule's registerModule adds it to the game.
         */
        UIController() noexcept : Module(Core::typeId<UIController>()) {}

        /**
         * Destroys the controller.
         */
        ~UIController() override = default;

        /**
         * Adds the virtual gamepads that game.config.yaml lists.
         */
        void initialize() noexcept override;

        /**
         * Forgets the cached fonts and themes that no one holds any more.
         */
        void purgeUnused() noexcept override;

        /** @copydoc Framework::Module::getAllocationTag */
        [[nodiscard]] Utils::AllocationTag getAllocationTag() const noexcept override {
            return Utils::AllocationTag::UI;
        }

        /**
         * Releases the cached fonts, themes and control factory.
         */
        void finalize() noexcept override;

        /**
         * Updates the forms, after the game's update.
         *
         * @param elapsedTime The time since the last frame, in milliseconds.
         */
        void lateUpdate(float elapsedTime) noexcept override;

        /** Forms stay usable while the game is paused (a pause menu, say). */
        [[nodiscard]] bool runsWhilePaused() const noexcept override {
            return true;
        }

        /**
         * Gives a touch event to the forms.
         *
         * @return true if a form consumed the event.
         */
        [[nodiscard]] bool touchEvent(Input::Touch::TouchEvent evt, int x, int y,
                                      unsigned int contactIndex) noexcept override;

        /**
         * Gives a key event to the form that has focus.
         *
         * @return true if a form consumed the event.
         */
        [[nodiscard]] bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept override;

        /**
         * Gives a mouse event to the forms.
         *
         * @return true if a form consumed the event.
         */
        [[nodiscard]] bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept override;

        /**
         * Lays the forms out again for the new window size.
         */
        void resizeEvent(unsigned int width, unsigned int height) noexcept override;

        /**
         * Gives a gamepad's changed buttons to the forms, for gamepad navigation.
         *
         * @return true if a form consumed the event.
         */
        [[nodiscard]] bool gamepadButtonEvent(Input::Gamepad& gamepad) noexcept override;

        /**
         * Gives a gamepad's changed trigger to the forms.
         *
         * @return true if a form consumed the event.
         */
        [[nodiscard]] bool gamepadTriggerEvent(Input::Gamepad& gamepad, unsigned int index) noexcept override;

        /**
         * Gives a gamepad's moved joystick to the forms, for gamepad navigation and scrolling.
         *
         * @return true if a form consumed the event.
         */
        [[nodiscard]] bool gamepadJoystickEvent(Input::Gamepad& gamepad, unsigned int index) noexcept override;

        /**
         * Returns the manager of the forms: their input and the focus.
         */
        [[nodiscard]] FormManager& getFormManager() noexcept {
            return _formManager;
        }

    private:
        /** Adds the virtual gamepads that game.config.yaml lists. */
        void loadVirtualGamepads() noexcept;

        FormManager _formManager;
    };

}  // namespace OnePlay::UI

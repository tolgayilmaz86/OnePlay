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
#include <oneplay/input/Gamepad.h>

#include <memory>
#include <string>

namespace OnePlay::UI {

    class Button;
    class Container;
    class Form;
    class JoystickControl;

    /**
     * The on-screen controls of a virtual gamepad: a form whose buttons and joysticks act as the
     * gamepad's. A button's "mapping" property names the gamepad button it is (A, B, MENU1, ...), and
     * a joystick's "index" property its joystick number.
     *
     * The UI module adds one virtual gamepad for each "gamepads" namespace in game.config.yaml that names
     * a form.
     */
    class VirtualGamepad final : public Input::Gamepad::VirtualControls {
    public:
        /**
         * Creates the controls from a .form file.
         *
         * @param formPath The path to the .form file.
         * @return The controls; nullptr if the form could not be loaded.
         */
        [[nodiscard]] static std::unique_ptr<VirtualGamepad> create(const std::string& formPath) noexcept;

        /**
         * Gets the form of a virtual gamepad.
         *
         * @param gamepad The gamepad.
         * @return The form; nullptr if the gamepad is physical.
         */
        [[nodiscard]] static Form* getForm(const Input::Gamepad* gamepad) noexcept;

        /**
         * Gets the form that draws these controls.
         */
        [[nodiscard]] Form* getForm() const noexcept {
            return _form.get();
        }

        /**
         * Constructor.
         *
         * @param key Only VirtualGamepad's own factories can make it.
         */
        VirtualGamepad(Core::FactoryKey<VirtualGamepad> key, std::shared_ptr<Form> form) noexcept;

        /**
         * Destroys the controls and their form.
         */
        ~VirtualGamepad() override;

        /** @copydoc Input::Gamepad::VirtualControls::getTypeId */
        [[nodiscard]] Core::TypeId getTypeId() const noexcept override {
            return Core::typeId<VirtualGamepad>();
        }

        /** @copydoc Input::Gamepad::VirtualControls::getButtonCount */
        [[nodiscard]] unsigned int getButtonCount() const noexcept override {
            return _buttonCount;
        }

        /** @copydoc Input::Gamepad::VirtualControls::getJoystickCount */
        [[nodiscard]] unsigned int getJoystickCount() const noexcept override {
            return _joystickCount;
        }

        /** @copydoc Input::Gamepad::VirtualControls::isButtonDown */
        [[nodiscard]] bool isButtonDown(Input::Gamepad::ButtonMapping button) const noexcept override;

        /** @copydoc Input::Gamepad::VirtualControls::getJoystickValue */
        [[nodiscard]] Math::Vector2 getJoystickValue(unsigned int joystickId) const noexcept override;

        /** @copydoc Input::Gamepad::VirtualControls::draw */
        void draw() noexcept override;

    private:
        /** Finds the gamepad's buttons and joysticks among the container's controls. */
        void bindGamepadControls(Container* container) noexcept;

        std::shared_ptr<Form> _form;
        JoystickControl* _joysticks[2]{nullptr, nullptr};
        Button* _buttons[20]{nullptr};
        unsigned int _buttonCount{0};
        unsigned int _joystickCount{0};
    };

}  // namespace OnePlay::UI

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
#include <oneplay/ui/Button.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/JoystickControl.h>
#include <oneplay/ui/VirtualGamepad.h>

namespace {
    LOG_DECLARE_MODULE(VirtualGamepad);
}

using namespace OnePlay::Input;
using namespace OnePlay::Math;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    VirtualGamepad::VirtualGamepad(Core::FactoryKey<VirtualGamepad> /*key*/, std::shared_ptr<Form> form) noexcept
        : _form(std::move(form)) {
        _form->setConsumeInputEvents(false);
        bindGamepadControls(_form.get());
    }

    //----------------------------------------------------------------------------
    VirtualGamepad::~VirtualGamepad() = default;

    //----------------------------------------------------------------------------
    std::unique_ptr<VirtualGamepad> VirtualGamepad::create(const std::string& formPath) noexcept {
        Core::Result<FormPtr> form = Form::create(formPath);
        if (!form) {
            Log::Warning("Failed to load the virtual gamepad form '{}'.", formPath);
            return nullptr;
        }
        return std::make_unique<VirtualGamepad>(Core::FactoryKey<VirtualGamepad>{}, *std::move(form));
    }

    //----------------------------------------------------------------------------
    Form* VirtualGamepad::getForm(const Gamepad* gamepad) noexcept {
        const Gamepad::VirtualControls* controls = gamepad ? gamepad->getVirtualControls() : nullptr;
        if (!controls || controls->getTypeId() != Core::typeId<VirtualGamepad>())
            return nullptr;
        return static_cast<const VirtualGamepad*>(controls)->getForm();
    }

    //----------------------------------------------------------------------------
    void VirtualGamepad::bindGamepadControls(Container* container) noexcept {
        for (const auto& controlPtr : container->getControls()) {
            Control* control = controlPtr.get();
            const auto& controlName = control->getTypeName();
            if (control->isContainer()) {
                bindGamepadControls(static_cast<Container*>(control));
            } else if (controlName == "JoystickControl") {
                auto* joystick = static_cast<JoystickControl*>(control);
                joystick->setConsumeInputEvents(true);
                if (joystick->getIndex() >= std::size(_joysticks)) {
                    Log::Warning("Joystick index {} is out of range; a virtual gamepad has {} joysticks.",
                                 joystick->getIndex(), std::size(_joysticks));
                    continue;
                }
                _joysticks[joystick->getIndex()] = joystick;
                _joystickCount++;
            } else if (controlName == "Button") {
                auto* button = static_cast<Button*>(control);
                button->setConsumeInputEvents(true);
                button->setCanFocus(false);
                if (button->getDataBinding() >= std::size(_buttons)) {
                    Log::Warning("Button binding {} is not a gamepad button.", button->getDataBinding());
                    continue;
                }
                _buttons[button->getDataBinding()] = button;
                _buttonCount++;
            }
        }
    }

    //----------------------------------------------------------------------------
    bool VirtualGamepad::isButtonDown(Gamepad::ButtonMapping mapping) const noexcept {
        const Button* button = _buttons[toUnderlying(mapping)];
        return button && button->getState() == Control::ACTIVE;
    }

    //----------------------------------------------------------------------------
    Vector2 VirtualGamepad::getJoystickValue(unsigned int joystickId) const noexcept {
        const JoystickControl* joystick = joystickId < 2 ? _joysticks[joystickId] : nullptr;
        return joystick ? joystick->getValue() : Vector2::zero();
    }

    //----------------------------------------------------------------------------
    void VirtualGamepad::draw() noexcept {
        if (_form->isEnabled())
            std::ignore = _form->draw();
    }

}  // namespace OnePlay::UI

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
#include <oneplay/input/Gamepad.h>

using namespace OnePlay::Framework;
using namespace OnePlay::Math;

namespace OnePlay::Input {

    static std::vector<std::unique_ptr<Gamepad>> g_gamepads;

    //----------------------------------------------------------------------------
    Gamepad::Gamepad(Core::FactoryKey<Gamepad> /*key*/, std::unique_ptr<VirtualControls> controls) noexcept
        : _handle((GamepadHandle)INT_MAX)
        , _buttonCount(controls->getButtonCount())
        , _joystickCount(controls->getJoystickCount())
        , _name("Virtual")
        , _virtualControls(std::move(controls)) {}

    //----------------------------------------------------------------------------
    Gamepad::Gamepad(Core::FactoryKey<Gamepad> /*key*/, GamepadHandle handle, unsigned int buttonCount,
                     unsigned int joystickCount, unsigned int triggerCount, const std::string& name) noexcept
        : _handle(handle)
        , _buttonCount(buttonCount)
        , _joystickCount(joystickCount)
        , _triggerCount(triggerCount)
        , _name(name) {}

    //----------------------------------------------------------------------------
    Gamepad* Gamepad::add(GamepadHandle handle, unsigned int buttonCount, unsigned int joystickCount,
                          unsigned int triggerCount, const std::string& name) noexcept {
        Gamepad* gamepad = g_gamepads
                               .emplace_back(std::make_unique<Gamepad>(Core::FactoryKey<Gamepad>{}, handle, buttonCount,
                                                                       joystickCount, triggerCount, name))
                               .get();
        Game::getInstance()->getInputDispatcher().gamepadEvent(CONNECTED_EVENT, gamepad);
        return gamepad;
    }

    //----------------------------------------------------------------------------
    Gamepad* Gamepad::add(std::unique_ptr<VirtualControls> controls) noexcept {
        assert(controls);
        // Virtual gamepads come before physical ones (see getGamepad).
        const auto firstPhysical = std::ranges::find_if(g_gamepads, [](const std::unique_ptr<Gamepad>& g) {
            return !g->isVirtual();
        });
        Gamepad* gamepad =
            g_gamepads
                .insert(firstPhysical, std::make_unique<Gamepad>(Core::FactoryKey<Gamepad>{}, std::move(controls)))
                ->get();
        Game::getInstance()->getInputDispatcher().gamepadEvent(CONNECTED_EVENT, gamepad);
        return gamepad;
    }

    //----------------------------------------------------------------------------
    void Gamepad::remove(GamepadHandle handle) noexcept {
        if (Gamepad* gamepad = getGamepad(handle))
            remove(gamepad);
    }

    //----------------------------------------------------------------------------
    void Gamepad::remove(Gamepad* gamepad) noexcept {
        const auto itr = std::ranges::find_if(g_gamepads, [gamepad](const std::unique_ptr<Gamepad>& g) {
            return g.get() == gamepad;
        });
        if (itr == g_gamepads.end())
            return;

        // Listeners still see the gamepad; it is deleted when this function returns.
        const std::unique_ptr<Gamepad> removed = std::move(*itr);
        g_gamepads.erase(itr);
        Game::getInstance()->getInputDispatcher().gamepadEvent(DISCONNECTED_EVENT, removed.get());
    }

    //----------------------------------------------------------------------------
    void Gamepad::removeAllInternal() noexcept {
        g_gamepads.clear();
    }

    //----------------------------------------------------------------------------
    unsigned int Gamepad::getGamepadCount() noexcept {
        return static_cast<unsigned int>(g_gamepads.size());
    }

    //----------------------------------------------------------------------------
    Gamepad* Gamepad::getGamepad(unsigned int index, bool preferPhysical) noexcept {
        unsigned int count = g_gamepads.size();
        if (index >= count)
            return nullptr;

        if (!preferPhysical)
            return g_gamepads[index].get();

        // Virtual gamepads are guaranteed to come before physical gamepads in the vector.
        Gamepad* backupVirtual = nullptr;
        if (index < count && g_gamepads[index]->isVirtual()) {
            backupVirtual = g_gamepads[index].get();
        }

        for (size_t i = 0; i < count; ++i)
            if (!g_gamepads[i]->isVirtual()) {
                // g_gamepads[i] is the first physical gamepad
                // and should be returned from getGamepad(0, true).
                if (index + i < count)
                    return g_gamepads[index + i].get();
            }

        return backupVirtual;
    }

    //----------------------------------------------------------------------------
    Gamepad* Gamepad::getGamepad(GamepadHandle handle) noexcept {
        size_t count = g_gamepads.size();
        for (size_t i = 0; i < count; ++i)
            if (g_gamepads[i]->_handle == handle)
                return g_gamepads[i].get();

        return nullptr;
    }

    //----------------------------------------------------------------------------
    std::optional<Gamepad::ButtonMapping> Gamepad::getButtonMappingFromString(std::string_view string) noexcept {
        if (string == "A" || string == "BUTTON_A")
            return BUTTON_A;
        else if (string == "B" || string == "BUTTON_B")
            return BUTTON_B;
        else if (string == "X" || string == "BUTTON_X")
            return BUTTON_X;
        else if (string == "Y" || string == "BUTTON_Y")
            return BUTTON_Y;
        else if (string == "L1" || string == "BUTTON_L1")
            return BUTTON_L1;
        else if (string == "L2" || string == "BUTTON_L2")
            return BUTTON_L2;
        else if (string == "L3" || string == "BUTTON_L3")
            return BUTTON_L3;
        else if (string == "R1" || string == "BUTTON_R1")
            return BUTTON_R1;
        else if (string == "R2" || string == "BUTTON_R2")
            return BUTTON_R2;
        else if (string == "R3" || string == "BUTTON_R3")
            return BUTTON_R3;
        else if (string == "UP" || string == "BUTTON_UP")
            return BUTTON_UP;
        else if (string == "DOWN" || string == "BUTTON_DOWN")
            return BUTTON_DOWN;
        else if (string == "LEFT" || string == "BUTTON_LEFT")
            return BUTTON_LEFT;
        else if (string == "RIGHT" || string == "BUTTON_RIGHT")
            return BUTTON_RIGHT;
        else if (string == "MENU1" || string == "BUTTON_MENU1")
            return BUTTON_MENU1;
        else if (string == "MENU2" || string == "BUTTON_MENU2")
            return BUTTON_MENU2;
        else if (string == "MENU3" || string == "BUTTON_MENU3")
            return BUTTON_MENU3;

        return std::nullopt;
    }

    //----------------------------------------------------------------------------
    void Gamepad::draw() noexcept {
        if (_virtualControls)
            _virtualControls->draw();
    }

    //----------------------------------------------------------------------------
    bool Gamepad::isButtonDown(ButtonMapping mapping) const noexcept {
        if (_virtualControls)
            return _virtualControls->isButtonDown(mapping);

        return (_buttons & (1u << toUnderlying(mapping))) != 0;
    }

    //----------------------------------------------------------------------------
    void Gamepad::getJoystickValues(unsigned int joystickId, Vector2* outValue) const noexcept {
        if (joystickId >= _joystickCount)
            return;

        if (_virtualControls)
            outValue->set(_virtualControls->getJoystickValue(joystickId));
        else
            outValue->set(_joysticks[joystickId]);
    }

    //----------------------------------------------------------------------------
    float Gamepad::getTriggerValue(unsigned int triggerId) const noexcept {
        if (triggerId >= _triggerCount)
            return 0.0f;

        // Triggers are not part of the virtual gamepad defintion
        if (_virtualControls)
            return 0.0f;

        return _triggers[triggerId];
    }

    //----------------------------------------------------------------------------
    void Gamepad::setButtons(unsigned int buttons) noexcept {
        if (buttons != _buttons) {
            _buttons = buttons;
            Game::getInstance()->getInputDispatcher().gamepadButtonEvent(*this);
        }
    }

    //----------------------------------------------------------------------------
    void Gamepad::setJoystickValue(unsigned int index, float x, float y) noexcept {
        if (_joysticks[index].x != x || _joysticks[index].y != y) {
            _joysticks[index].set(x, y);
            Game::getInstance()->getInputDispatcher().gamepadJoystickEvent(*this, index);
        }
    }

    //----------------------------------------------------------------------------
    void Gamepad::setTriggerValue(unsigned int index, float value) noexcept {
        if (_triggers[index] != value) {
            _triggers[index] = value;
            Game::getInstance()->getInputDispatcher().gamepadTriggerEvent(*this, index);
        }
    }

}  // namespace OnePlay::Input

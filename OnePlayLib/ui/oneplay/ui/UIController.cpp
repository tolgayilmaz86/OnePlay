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
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/ControlFactory.h>
#include <oneplay/ui/Font.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/Theme.h>
#include <oneplay/ui/UIController.h>
#include <oneplay/ui/VirtualGamepad.h>

using namespace OnePlay::Framework;
using namespace OnePlay::Input;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    void UIController::initialize() noexcept {
        loadVirtualGamepads();
    }

    //----------------------------------------------------------------------------
    void UIController::purgeUnused() noexcept {
        Font::purgeUnused();
        Theme::purgeUnused();
    }

    //----------------------------------------------------------------------------
    void UIController::finalize() noexcept {
        ControlFactory::finalize();
        Theme::finalize();
        Font::finalize();
    }

    //----------------------------------------------------------------------------
    void UIController::lateUpdate(float elapsedTime) noexcept {
        _formManager.update(elapsedTime);
    }

    //----------------------------------------------------------------------------
    bool UIController::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        return _formManager.touchEvent(evt, x, y, contactIndex);
    }

    //----------------------------------------------------------------------------
    bool UIController::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        return _formManager.keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    bool UIController::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        return _formManager.mouseEvent(evt, x, y, wheelDelta);
    }

    //----------------------------------------------------------------------------
    void UIController::resizeEvent(unsigned int width, unsigned int height) noexcept {
        _formManager.resizeEvent(width, height);
    }

    //----------------------------------------------------------------------------
    bool UIController::gamepadButtonEvent(Gamepad& gamepad) noexcept {
        return _formManager.gamepadButtonEvent(&gamepad);
    }

    //----------------------------------------------------------------------------
    bool UIController::gamepadTriggerEvent(Gamepad& gamepad, unsigned int index) noexcept {
        return _formManager.gamepadTriggerEvent(&gamepad, index);
    }

    //----------------------------------------------------------------------------
    bool UIController::gamepadJoystickEvent(Gamepad& gamepad, unsigned int index) noexcept {
        return _formManager.gamepadJoystickEvent(&gamepad, index);
    }

    //----------------------------------------------------------------------------
    void UIController::loadVirtualGamepads() noexcept {
        Properties* config = Game::getInstance()->getConfig();
        if (!config)
            return;

        config->rewind();
        for (Properties* inner = config->getNextNamespace(); inner != nullptr; inner = config->getNextNamespace()) {
            // This namespace was accidentally named "gamepads" originally; "gamepad" works too.
            const std::string& spaceName = inner->getNamespace();
            if ((spaceName == "gamepads" || spaceName == "gamepad") && inner->exists("form")) {
                if (auto controls = VirtualGamepad::create(std::string(inner->getString("form"))))
                    std::ignore = Gamepad::add(std::move(controls));
            }
        }
    }

}  // namespace OnePlay::UI

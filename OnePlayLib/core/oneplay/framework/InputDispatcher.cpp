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
#include <oneplay/framework/InputDispatcher.h>

using namespace OnePlay::Input;

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    void InputDispatcher::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex,
                                     bool actuallyMouse) noexcept {
        if (!actuallyMouse) {
            for (const auto& module : _game._modules)
                if (module->touchEvent(evt, x, y, contactIndex))
                    return;
        }
        _game.touchEvent(evt, x, y, contactIndex);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        for (const auto& module : _game._modules)
            if (module->keyEvent(evt, key))
                return;
        _game.keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    bool InputDispatcher::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        for (const auto& module : _game._modules)
            if (module->mouseEvent(evt, x, y, wheelDelta))
                return true;
        return _game.mouseEvent(evt, x, y, wheelDelta);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::resizeEvent(unsigned int width, unsigned int height) noexcept {
        // An empty viewport would give cameras an aspect ratio of infinity.
        if (width == 0 || height == 0)
            return;

        if (_game._display.resize(width, height))
            _game.resizeEvent(width, height);
        for (const auto& module : _game._modules)
            module->resizeEvent(width, height);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gestureSwipeEvent(int x, int y, int direction) noexcept {
        _game.gestureSwipeEvent(x, y, direction);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gesturePinchEvent(int x, int y, float scale) noexcept {
        _game.gesturePinchEvent(x, y, scale);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gestureTapEvent(int x, int y) noexcept {
        _game.gestureTapEvent(x, y);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gestureLongTapEvent(int x, int y, float duration) noexcept {
        _game.gestureLongTapEvent(x, y, duration);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gestureDragEvent(int x, int y) noexcept {
        _game.gestureDragEvent(x, y);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gestureDropEvent(int x, int y) noexcept {
        _game.gestureDropEvent(x, y);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) noexcept {
        _game.gamepadEvent(evt, gamepad);
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gamepadButtonEvent(Gamepad& gamepad) noexcept {
        for (const auto& module : _game._modules)
            if (module->gamepadButtonEvent(gamepad))
                return;
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gamepadTriggerEvent(Gamepad& gamepad, unsigned int index) noexcept {
        for (const auto& module : _game._modules)
            if (module->gamepadTriggerEvent(gamepad, index))
                return;
    }

    //----------------------------------------------------------------------------
    void InputDispatcher::gamepadJoystickEvent(Gamepad& gamepad, unsigned int index) noexcept {
        for (const auto& module : _game._modules)
            if (module->gamepadJoystickEvent(gamepad, index))
                return;
    }

}  // namespace OnePlay::Framework

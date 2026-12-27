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
#include <oneplay/framework/Platform.h>

using namespace OnePlay::Input;

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    void Platform::touchEventInternal(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex,
                                      bool actuallyMouse) noexcept {
        Game::getInstance()->getInputDispatcher().touchEvent(evt, x, y, contactIndex, actuallyMouse);
    }

    //----------------------------------------------------------------------------
    void Platform::keyEventInternal(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        Game::getInstance()->getInputDispatcher().keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    bool Platform::mouseEventInternal(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        return Game::getInstance()->getInputDispatcher().mouseEvent(evt, x, y, wheelDelta);
    }

    //----------------------------------------------------------------------------
    void Platform::gestureSwipeEventInternal(int x, int y, int direction) noexcept {
        Game::getInstance()->getInputDispatcher().gestureSwipeEvent(x, y, direction);
    }

    //----------------------------------------------------------------------------
    void Platform::gesturePinchEventInternal(int x, int y, float scale) noexcept {
        Game::getInstance()->getInputDispatcher().gesturePinchEvent(x, y, scale);
    }

    //----------------------------------------------------------------------------
    void Platform::gestureTapEventInternal(int x, int y) noexcept {
        Game::getInstance()->getInputDispatcher().gestureTapEvent(x, y);
    }

    //----------------------------------------------------------------------------
    void Platform::gestureLongTapEventInternal(int x, int y, float duration) noexcept {
        Game::getInstance()->getInputDispatcher().gestureLongTapEvent(x, y, duration);
    }

    //----------------------------------------------------------------------------
    void Platform::gestureDragEventInternal(int x, int y) noexcept {
        Game::getInstance()->getInputDispatcher().gestureDragEvent(x, y);
    }

    //----------------------------------------------------------------------------
    void Platform::gestureDropEventInternal(int x, int y) noexcept {
        Game::getInstance()->getInputDispatcher().gestureDropEvent(x, y);
    }

    //----------------------------------------------------------------------------
    void Platform::resizeEventInternal(unsigned int width, unsigned int height) noexcept {
        Game::getInstance()->getInputDispatcher().resizeEvent(width, height);
    }

}  // namespace OnePlay::Framework

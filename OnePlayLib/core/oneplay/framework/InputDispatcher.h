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

namespace OnePlay::Framework {

    class Game;

    /**
     * Delivers input to a game: to its modules first, in the order they run, and to the game's
     * own event functions (Game::keyEvent, Game::touchEvent, ...) when no module takes it. The
     * platform sends its input here; a test can send input here too.
     */
    class InputDispatcher {
    public:
        /**
         * Makes the dispatcher of a game.
         *
         * @param game The game to deliver to. It owns the dispatcher.
         */
        explicit InputDispatcher(Game& game) noexcept : _game(game) {}

        /** Destroys the dispatcher. */
        ~InputDispatcher() = default;

        InputDispatcher(const InputDispatcher&) = delete;
        InputDispatcher& operator=(const InputDispatcher&) = delete;

        /**
         * Delivers a touch.
         *
         * @param evt What the touch did.
         * @param x The x position of the touch, in pixels.
         * @param y The y position of the touch, in pixels.
         * @param contactIndex The order of this touch among the touches, for multi-touch.
         * @param actuallyMouse Whether the touch is the mouse, which reached the modules as a mouse
         *      event already: the game alone gets it then.
         */
        void touchEvent(Input::Touch::TouchEvent evt, int x, int y, unsigned int contactIndex,
                        bool actuallyMouse = false) noexcept;

        /**
         * Delivers a key event.
         *
         * @param evt What the key did.
         * @param key The key, or the character for a KEY_CHAR event.
         */
        void keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept;

        /**
         * Delivers a mouse event.
         *
         * @param evt What the mouse did.
         * @param x The x position of the mouse, in pixels.
         * @param y The y position of the mouse, in pixels.
         * @param wheelDelta The number of mouse wheel ticks; positive is up (forward).
         * @return Whether a module or the game took the event; the platform makes a touch of it
         *      when none did.
         */
        [[nodiscard]] bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

        /**
         * Delivers a new window size. A window of no area (minimised, or a hidden canvas) is not
         * delivered: the game keeps its last size.
         *
         * @param width The new width, in pixels.
         * @param height The new height, in pixels.
         */
        void resizeEvent(unsigned int width, unsigned int height) noexcept;

        /**
         * Delivers a swipe.
         *
         * @param x The x position of the start of the swipe.
         * @param y The y position of the start of the swipe.
         * @param direction The direction of the swipe (see Gesture).
         */
        void gestureSwipeEvent(int x, int y, int direction) noexcept;

        /**
         * Delivers a pinch.
         *
         * @param x The x position of the center of the pinch.
         * @param y The y position of the center of the pinch.
         * @param scale The scale of the pinch.
         */
        void gesturePinchEvent(int x, int y, float scale) noexcept;

        /**
         * Delivers a tap.
         *
         * @param x The x position of the tap.
         * @param y The y position of the tap.
         */
        void gestureTapEvent(int x, int y) noexcept;

        /**
         * Delivers a long tap.
         *
         * @param x The x position of the tap.
         * @param y The y position of the tap.
         * @param duration How long the tap lasted, in milliseconds.
         */
        void gestureLongTapEvent(int x, int y, float duration) noexcept;

        /**
         * Delivers a drag.
         *
         * @param x The x position of the drag.
         * @param y The y position of the drag.
         */
        void gestureDragEvent(int x, int y) noexcept;

        /**
         * Delivers the end of a drag.
         *
         * @param x The x position of the drop.
         * @param y The y position of the drop.
         */
        void gestureDropEvent(int x, int y) noexcept;

        /**
         * Delivers a gamepad that was connected or disconnected; the game alone gets it.
         *
         * @param evt Whether the gamepad was connected or disconnected.
         * @param gamepad The gamepad.
         */
        void gamepadEvent(Input::Gamepad::GamepadEvent evt, Input::Gamepad* gamepad) noexcept;

        /**
         * Delivers a change of a gamepad's buttons to the modules.
         *
         * @param gamepad The gamepad.
         */
        void gamepadButtonEvent(Input::Gamepad& gamepad) noexcept;

        /**
         * Delivers a change of a gamepad's trigger to the modules.
         *
         * @param gamepad The gamepad.
         * @param index The trigger.
         */
        void gamepadTriggerEvent(Input::Gamepad& gamepad, unsigned int index) noexcept;

        /**
         * Delivers a change of a gamepad's joystick to the modules.
         *
         * @param gamepad The gamepad.
         * @param index The joystick.
         */
        void gamepadJoystickEvent(Input::Gamepad& gamepad, unsigned int index) noexcept;

    private:
        Game& _game;
    };

}  // namespace OnePlay::Framework

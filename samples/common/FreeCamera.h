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

#include "OnePlayAll.h"

/**
 * Flies a scene's camera node around.
 *
 * Keyboard: W, A, S and D move, and Shift moves faster. Touch or mouse: dragging turns the camera,
 * a second finger moves forward, and a third moves faster.
 *
 * The samples used to do this with a Lua script (camera.lua and racer.lua).
 */
class FreeCamera {
public:
    /**
     * Starts flying the given camera node, or stops when it is nullptr. The camera keeps the
     * direction it looks in.
     */
    void setNode(Node* node) noexcept;

    /** Whether a camera node is set. */
    [[nodiscard]] bool isActive() const noexcept {
        return _node != nullptr;
    }

    /** Sets the normal and the fast speed, in metres per second. */
    void setSpeed(float normal, float fast) noexcept;

    /** Moves the camera. Call once per frame; elapsedTime is in milliseconds. */
    void update(float elapsedTime) noexcept;

    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept;

    void touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept;

private:
    Node* _node{nullptr};
    float _normalSpeed{1.0f};
    float _fastSpeed{5.0f};
    bool _moveForward{false};
    bool _moveBackward{false};
    bool _moveLeft{false};
    bool _moveRight{false};
    bool _moveFast{false};
    int _touchX{0};
    int _touchY{0};
    Radians _yaw;
    Radians _pitch;
};

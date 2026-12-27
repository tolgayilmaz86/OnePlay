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
#include "FreeCamera.h"

#include <cmath>

//----------------------------------------------------------------------------
void
FreeCamera::setNode(Node* node) noexcept {
    _node = node;
    _moveForward = _moveBackward = _moveLeft = _moveRight = _moveFast = false;
    if (!_node)
        return;

    // Start from the camera's current yaw (about Y) and pitch (about X).
    const Quaternion& q = _node->getRotation();
    const float xy = q.x * q.y + q.z * q.w;
    if (xy == 0.5f || xy == -0.5f) {
        // Looking straight up or down: the yaw alone describes the rotation.
        _pitch = Radians();
        _yaw = Radians((xy > 0 ? 2.0f : -2.0f) * std::atan2(q.x, q.w));
    } else {
        _pitch = Radians(std::atan2(2 * q.x * q.w - 2 * q.y * q.z, 1 - 2 * q.x * q.x - 2 * q.z * q.z));
        _yaw = Radians(std::atan2(2 * q.y * q.w - 2 * q.x * q.z, 1 - 2 * q.y * q.y - 2 * q.z * q.z));
    }
}

//----------------------------------------------------------------------------
void
FreeCamera::setSpeed(float normal, float fast) noexcept {
    _normalSpeed = normal;
    _fastSpeed = fast;
}

//----------------------------------------------------------------------------
void
FreeCamera::update(float elapsedTime) noexcept {
    if (!_node)
        return;

    Vector2 move;
    if (_moveForward)
        move.y = 1;
    else if (_moveBackward)
        move.y = -1;
    if (_moveLeft)
        move.x = -1;
    else if (_moveRight)
        move.x = 1;
    if (move.isZero())
        return;

    const float speed = _moveFast ? _fastSpeed : _normalSpeed;
    move.normalize();
    move.scale(elapsedTime / 1000.0f * speed);

    Vector3 forward = _node->getForwardVector();
    forward.normalize();
    Vector3 right = _node->getRightVector();
    right.normalize();
    _node->translate(forward * move.y + right * move.x);
}

//----------------------------------------------------------------------------
void
FreeCamera::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    if (!_node || (evt != Keyboard::KEY_PRESS && evt != Keyboard::KEY_RELEASE))
        return;

    const bool down = evt == Keyboard::KEY_PRESS;
    switch (key) {
        case Keyboard::KEY_W:
        case Keyboard::KEY_CAPITAL_W: _moveForward = down; break;
        case Keyboard::KEY_S:
        case Keyboard::KEY_CAPITAL_S: _moveBackward = down; break;
        case Keyboard::KEY_A:
        case Keyboard::KEY_CAPITAL_A: _moveLeft = down; break;
        case Keyboard::KEY_D:
        case Keyboard::KEY_CAPITAL_D: _moveRight = down; break;
        case Keyboard::KEY_SHIFT: _moveFast = down; break;
        default: break;
    }
}

//----------------------------------------------------------------------------
void
FreeCamera::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
    if (!_node)
        return;

    switch (evt) {
        case Touch::TOUCH_PRESS:
            if (contactIndex == 0) {
                _touchX = x;
                _touchY = y;
            } else if (contactIndex == 1)
                _moveForward = true;
            else if (contactIndex == 2)
                _moveFast = true;
            break;
        case Touch::TOUCH_RELEASE:
            if (contactIndex == 1)
                _moveForward = false;
            else if (contactIndex == 2)
                _moveFast = false;
            break;
        case Touch::TOUCH_MOVE:
            if (contactIndex == 0) {
                _pitch -= Degrees((y - _touchY) * 0.5f);
                _yaw -= Degrees((x - _touchX) * 0.5f);
                _touchX = x;
                _touchY = y;
                _node->setRotation(Quaternion::identity());
                _node->rotateY(_yaw);
                _node->rotateX(_pitch);
            }
            break;
        default: break;
    }
}

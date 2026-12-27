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
#include "Audio3DSample.h"

#include <oneplay/utils/StringUtil.h>

#include <array>

#include "Grid.h"
#include "SamplesGame.h"

using OnePlay::Utils::formatTo;

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Media", "Audio 3D", Audio3DSample, 1);
#endif

static constexpr unsigned int kMoveForward = 1;
static constexpr unsigned int kMoveBackward = 2;
static constexpr unsigned int kMoveLeft = 4;
static constexpr unsigned int kMoveRight = 8;
static constexpr unsigned int kMoveUp = 16;
static constexpr unsigned int kMoveDown = 32;
static constexpr float kMoveSpeed = 15.0f;
static constexpr float kUpDownSpeed = 10.0f;

//----------------------------------------------------------------------------
Audio3DSample::Audio3DSample()
    : _font(nullptr)
    , _scene(nullptr)
    , _cubeNode(nullptr)
    , _gamepad(nullptr)
    , _moveFlags(0)
    , _prevX(0)
    , _prevY(0)
    , _buttonPressed(false) {}

//----------------------------------------------------------------------------
void
Audio3DSample::initialize() {
    setMultiTouch(true);
    _font = required(Font::create("res/ui/arial.gpb"), "its font");
    // Load game scene from file
    _scene = required(Scene::load("res/common/box.gpb"), "its scene");

    // Get light node
    Node* lightNode = _scene->findNode("directionalLight1");
    Light* light = lightNode->getLight();
    lightNode->setRotation(Vector3(1, 0, 0), -Degrees(45));

    // Initialize box model
    Node* boxNode = _scene->findNode("box");
    Model* boxModel = boxNode->getDrawableAs<Model>();
    Material* boxMaterial = boxModel->setMaterial("res/common/box.material.yaml#lambert1");

    boxMaterial->getParameter("u_directionalLightColor[0]")->setValue(light->getColor());
    boxMaterial->getParameter("u_directionalLightDirection[0]")->setValue(lightNode->getForwardVectorView());

    // Remove the cube from the scene but keep a reference to it.
    _cubeNode = boxNode->shared_from_this();
    _scene->removeNode(_cubeNode.get());

    loadGrid(_scene.get());

    // Initialize cameraa
    Vector3 cameraPosition(5, 5, 1);
    if (Camera* camera = _scene->getActiveCamera()) {
        cameraPosition = camera->getNode()->getTranslation();
    }

    _fpCamera.initialize();
    _fpCamera.setPosition(cameraPosition);
    _scene->addNode(_fpCamera.getRootNode()->shared_from_this());
    _scene->setActiveCamera(_fpCamera.getCamera());

    _gamepad = getGamepad(0);
    // This is needed because the virtual gamepad is shared between all samples.
    // SamplesGame always ensures the virtual gamepad is disabled when a sample is exited.
    if (_gamepad && _gamepad->isVirtual())
        VirtualGamepad::getForm(_gamepad)->setEnabled(true);
}

//----------------------------------------------------------------------------
void
Audio3DSample::finalize() {
    _scene.reset();
    _cubeNode.reset();
    _audioNodes.clear();
}

//----------------------------------------------------------------------------
void
Audio3DSample::update(float elapsedTime) {
    float time = (float)elapsedTime / 1000.0f;

    Vector2 move;

    if (_moveFlags != 0) {
        // Forward motion
        if (_moveFlags & kMoveForward) {
            move.y = 1;
        } else if (_moveFlags & kMoveBackward) {
            move.y = -1;
        }
        // Strafing
        if (_moveFlags & kMoveLeft) {
            move.x = 1;
        } else if (_moveFlags & kMoveRight) {
            move.x = -1;
        }
        move.normalize();

        // Up and down
        if (_moveFlags & kMoveUp) {
            _fpCamera.moveUp(time * kUpDownSpeed);
        } else if (_moveFlags & kMoveDown) {
            _fpCamera.moveDown(time * kUpDownSpeed);
        }
    } else if (_gamepad->getJoystickCount() > 0) {
        _gamepad->getJoystickValues(0, &move);
        move.x = -move.x;
    }
    if (_gamepad->getJoystickCount() > 1) {
        Vector2 joy2;
        _gamepad->getJoystickValues(1, &joy2);
        _fpCamera.rotate(Degrees(joy2.x * 2.0f), Degrees(joy2.y * 2.0f));
    }

    if (!move.isZero()) {
        move.scale(time * kMoveSpeed);
        _fpCamera.moveForward(move.y);
        _fpCamera.moveLeft(move.x);
    }

    if (!_buttonPressed && _gamepad->isButtonDown(Gamepad::BUTTON_A)) {
        addSound("footsteps.wav");
    }
    _buttonPressed = _gamepad->isButtonDown(Gamepad::BUTTON_A);
}

//----------------------------------------------------------------------------
void
Audio3DSample::render(float elapsedTime) {
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);

    // Visit all the nodes in the scene for drawing
    _scene->visit(this, &Audio3DSample::drawScene);

    drawDebugText(5, 20, 18);

    _gamepad->draw();
    drawFrameRate(_font, Vector4(0, 0.5f, 1, 1), 5, 1, getFrameRate());
}

//----------------------------------------------------------------------------
bool
Audio3DSample::drawScene(Node* node) {
    Drawable* drawable = node->getDrawable();
    if (drawable)
        drawable->draw();
    return true;
}

//----------------------------------------------------------------------------
void
Audio3DSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    switch (evt) {
        case Touch::TOUCH_PRESS: {
            if (x < 75 && y < 50) {
                // Toggle Vsync if the user touches the top left corner
                setVsync(!isVsync());
            }
            _prevX = x;
            _prevY = y;
            break;
        }
        case Touch::TOUCH_RELEASE: {
            _prevX = 0;
            _prevY = 0;
            break;
        }
        case Touch::TOUCH_MOVE: {
            int deltaX = x - _prevX;
            int deltaY = y - _prevY;
            _prevX = x;
            _prevY = y;
            const Radians pitch = -Degrees(deltaY * 0.5f);
            const Radians yaw = Degrees(deltaX * 0.5f);
            _fpCamera.rotate(yaw, pitch);
            break;
        }
    };
}

//----------------------------------------------------------------------------
void
Audio3DSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_W: _moveFlags |= kMoveForward; break;
            case Keyboard::KEY_S: _moveFlags |= kMoveBackward; break;
            case Keyboard::KEY_A: _moveFlags |= kMoveLeft; break;
            case Keyboard::KEY_D: _moveFlags |= kMoveRight; break;

            case Keyboard::KEY_Q: _moveFlags |= kMoveDown; break;
            case Keyboard::KEY_E: _moveFlags |= kMoveUp; break;
            case Keyboard::KEY_PG_UP: _fpCamera.rotate(Radians(), 45_deg); break;
            case Keyboard::KEY_PG_DOWN: _fpCamera.rotate(Radians(), -45_deg); break;

            case Keyboard::KEY_ONE:
            case Keyboard::KEY_SPACE: addSound("footsteps.wav"); break;
            default: break;
        }
    } else if (evt == Keyboard::KEY_RELEASE) {
        switch (key) {
            case Keyboard::KEY_W: _moveFlags &= ~kMoveForward; break;
            case Keyboard::KEY_S: _moveFlags &= ~kMoveBackward; break;
            case Keyboard::KEY_A: _moveFlags &= ~kMoveLeft; break;
            case Keyboard::KEY_D: _moveFlags &= ~kMoveRight; break;
            case Keyboard::KEY_Q: _moveFlags &= ~kMoveDown; break;
            case Keyboard::KEY_E: _moveFlags &= ~kMoveUp; break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
bool
Audio3DSample::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) {
    switch (evt) {
        case Mouse::MOUSE_WHEEL: _fpCamera.moveForward(wheelDelta * kMoveSpeed / 2.0f); return true;
        default: break;
    }
    return false;
}

//----------------------------------------------------------------------------
void
Audio3DSample::addSound(const std::string& file) {
    std::string path("res/common/");
    path.append(file);

    NodePtr node = nullptr;
    auto it = _audioNodes.find(path);
    if (it != _audioNodes.end()) {
        node = it->second->clone();
    } else {
        // A sound that does not load (the error is logged) adds no box.
        const Result<AudioSourcePtr> audioSource = AudioSource::create(path);
        if (!audioSource)
            return;
        (*audioSource)->setLooped(true);

        node = _cubeNode->clone();
        node->setId(file);
        node->addComponent(*audioSource);

        _audioNodes[path] = node;
    }
    assert(node);
    Node* cameraNode = _scene->getActiveCamera()->getNode();
    // Position the sound infront of the user
    node->setTranslation(cameraNode->getTranslationWorld());
    Vector3 dir = cameraNode->getForwardVectorWorld().normalize();
    dir.scale(2);
    node->translate(dir);
    _scene->addNode(node);
    node->getComponent<AudioSource>()->play();
}

//----------------------------------------------------------------------------
void
Audio3DSample::drawDebugText(int x, int y, unsigned int fontSize) {
    _font->start();
    AudioListener* audioListener = AudioListener::getInstance();
    drawVector3("Position", audioListener->getPosition(), x, y);
    drawVector3("Forward", audioListener->getOrientationForward(), x, y += fontSize);
    drawVector3("Orientation", audioListener->getOrientationUp(), x, y += fontSize);
    drawVector3("Velocity", audioListener->getVelocity(), x, y += fontSize);
    _font->finish();
}

//----------------------------------------------------------------------------
void
Audio3DSample::drawVector3(const char* str, const Vector3& vector, int x, int y) {
    std::array<char, 255> buffer;
    _text = formatTo(buffer, "{}: ({:.3f}, {:.3f}, {:.3f})", str, vector.x, vector.y, vector.z);
    _font->drawText(_text, x, y, Vector4::one(), 22);
}

//----------------------------------------------------------------------------
void
Audio3DSample::loadGrid(Scene* scene) {
    assert(scene);
    ModelPtr gridModel = createGridModel();
    assert(gridModel);
    gridModel->setMaterial("res/common/grid.material.yaml");
    NodePtr node = scene->addNode("grid");
    node->setDrawable(gridModel);
}

//----------------------------------------------------------------------------
void
Audio3DSample::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) {
    switch (evt) {
        case Gamepad::CONNECTED_EVENT:
        case Gamepad::DISCONNECTED_EVENT:
            _gamepad = getGamepad(0);
            // This is needed because the virtual gamepad is shared between all samples.
            // SamplesGame always ensures the virtual gamepad is disabled when a sample is exited.
            if (_gamepad && _gamepad->isVirtual())
                VirtualGamepad::getForm(_gamepad)->setEnabled(true);
            break;
    }
}

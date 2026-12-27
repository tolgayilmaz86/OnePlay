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
#include "RacerGame.h"

// Render queue indexes (in order of drawing).
enum class RenderQueue { QUEUE_OPAQUE = 0, QUEUE_TRANSPARENT, QUEUE_COUNT };

bool g_viewFrustumCulling = true;
bool g_flythruCamera = false;
bool g_drawDebug = false;
bool g_useAccelerometer = false;
bool g_showMenu = false;
bool g_menuFlag = false;

// Declare our game instance
RacerGame game;

// Input bit-flags (powers of 2)
static constexpr auto kAccelerator = (1 << 0);
static constexpr auto kBrake = (1 << 1);
static constexpr auto kReverse = (1 << 2);
static constexpr auto kUpright = (1 << 3);
static constexpr auto kSteerLeft = (1 << 4);
static constexpr auto kSteerRight = (1 << 5);
static constexpr auto kAcceleratorMouse = (1 << 6);
static constexpr auto kBrakeMouse = (1 << 7);

static constexpr auto kSteeringResponse = (7.0f);

//----------------------------------------------------------------------------
void
RacerGame::initialize() noexcept {
    setMultiTouch(true);

    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    // Display the gameplay splash screen during loading, for at least 1 second.
    ScreenDisplayer screenDisplayer;
    screenDisplayer.run(
        [this]() noexcept {
            drawSplash();
        },
        std::chrono::milliseconds(1000));

    // Create the menu and start listening to its controls.
    _menu = required(Form::create("res/common/menu.form.yaml"), "its form");
    _menu->setEnabled(false);
    _connections.push_back(listen<Control::Event::Click>(*_menu->getControl<Button>("newGameButton"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_menu->getControl<Button>("quitGameButton"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_menu->getControl<RadioButton>("useGamepad"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_menu->getControl<RadioButton>("useTilt"), *this));
    if (!canExit()) {
        // Prevent a programmatic exit on platforms that don't allow it.
        _menu->removeControl("quitGameButton");
    }

    // Create a pause button to display the menu
    _overlay = required(Form::create("res/common/overlay.form.yaml"), "its form");
    _connections.push_back(listen<Control::Event::Click>(*_overlay->getControl<Button>("menuButton"), *this));

    // Load the scene
    _scene = required(Scene::load("res/common/racer.scene.yaml"), "its scene");

    // Set the aspect ratio for the scene's camera to match the current resolution
    _scene->getActiveCamera()->setAspectRatio(getAspectRatio());

    // Initialize scene
    _scene->visit(this, &RacerGame::initializeScene);

    // Key F switches between driving and flying the camera.
    _freeCamera.setSpeed(50, 200);

    Node* carNode = _scene->findNode("carbody");
    if (carNode && getCollisionObject(*carNode)->getType() == PhysicsCollisionObject::VEHICLE) {
        _carVehicle = getCollisionObject<PhysicsVehicle>(*carNode);
        resetToStart();
    }

    // Create audio tracks
    // The game plays without any sound that does not load.
    _backgroundMusic = AudioSource::create("res/common/background_track.ogg", true).value_or(nullptr);
    if (_backgroundMusic) {
        _backgroundMusic->setLooped(true);
        _backgroundMusic->play();
        _backgroundMusic->setGain(0.3f);
    }

    _engineSound = AudioSource::create("res/common/engine_loop.ogg").value_or(nullptr);
    if (_engineSound) {
        _engineSound->setLooped(true);
        _engineSound->play();
        _engineSound->setGain(0.7f);
    }

    _brakingSound = AudioSource::create("res/common/braking.wav", true).value_or(nullptr);
    _brakingSound->setLooped(false);
    _brakingSound->setGain(0.5f);

    _gamepad = getGamepad(0);
}

//----------------------------------------------------------------------------
bool
RacerGame::initializeScene(Node* node) {
    static Node* lightNode = _scene->findNode("directionalLight1");

    Model* model = node->getDrawableAs<Model>();
    if (model) {
        Material* material = model->getMaterial();

        if (material &&
            material->getTechnique()->getPassByIndex(0)->getEffect()->getUniform("u_directionalLightDirection")) {
            material->getParameter("u_ambientColor")->setValue(_scene->getAmbientColor());
            material->getParameter("u_directionalLightColor[0]")->setValue(lightNode->getLight()->getColor());
            material->getParameter("u_directionalLightDirection[0]")->setValue(lightNode->getForwardVectorView());
        }
    }

    return true;
}

//----------------------------------------------------------------------------
void
RacerGame::finalize() noexcept {
    // Release the sounds before the engine shuts its audio system down.
    _backgroundMusic.reset();
    _engineSound.reset();
    _brakingSound.reset();
    _scene.reset();
    _font.reset();
    _menu.reset();
    _overlay.reset();
}

//----------------------------------------------------------------------------
void
RacerGame::update(float elapsedTime) noexcept {
    _freeCamera.update(elapsedTime);

    // The "Start" button is mapped to MENU2.
    if (!g_showMenu && !g_menuFlag && _gamepad->isButtonDown(Gamepad::BUTTON_MENU2)) {
        g_menuFlag = true;
        menuEvent();
    }

    if (g_menuFlag && !_gamepad->isButtonDown(Gamepad::BUTTON_MENU2)) {
        g_menuFlag = false;
    }

    if (g_showMenu && !g_menuFlag && _gamepad->isButtonDown(Gamepad::BUTTON_MENU2)) {
        g_menuFlag = true;
        menuEvent();
    }

    Node* cameraNode;
    if (_scene->getActiveCamera() && (cameraNode = _scene->getActiveCamera()->getNode())) {
        float dt = elapsedTime / 1000.0f;
        float braking = 0;
        float driving = 0;

        if (_carVehicle) {
            float v = _carVehicle->getSpeedKph();
            bool isVirt = _gamepad->isVirtual();

            if (!g_flythruCamera) {
                // Vehicle Control (Normal Mode)
                Vector2 direction;
                if (_gamepad->getJoystickCount()) {
                    _gamepad->getJoystickValues(0, &direction);
                }

                if (_gamepad->isButtonDown(Gamepad::BUTTON_LEFT)) {
                    direction.set(-1.0f, 0.0f);
                } else if (_gamepad->isButtonDown(Gamepad::BUTTON_RIGHT)) {
                    direction.set(1.0f, 0.0f);
                }

                // Allow keys to control steering
                if (_keyFlags & kSteerLeft) {
                    _steering += kSteeringResponse * dt;
                } else if (_keyFlags & kSteerRight) {
                    _steering -= kSteeringResponse * dt;
                } else if (g_useAccelerometer) {
                    float pitch, roll;
                    Game::getAccelerometerValues(&pitch, &roll);

                    _steering = -0.16f * roll;
                } else {
                    _steering = -direction.x;
                }
                _steering = max(-1.0f, min(_steering, 1.0f));

                if (_gamepad->getTriggerCount() > 1) {
                    driving = _gamepad->getTriggerValue(1);
                    _engineSound->setGain(0.8f + (driving * 0.2f));
                }

                if (!driving && ((_keyFlags & kAccelerator) || (_keyFlags & kAcceleratorMouse) ||
                                 _gamepad->isButtonDown(Gamepad::BUTTON_A))) {
                    driving = 1;
                    _engineSound->setGain(1.0f);
                } else {
                    _engineSound->setGain(0.8f);
                }
                float s = _carVehicle->getSpeedSmoothKph() / 100.0f;
                _engineSound->setPitch(max(0.2f, min(s, 2.0f)));

                // Reverse only below a reasonable speed
                bool isReverseCommanded = (_keyFlags & kReverse) ||
                                          (!isVirt && _gamepad->isButtonDown(Gamepad::BUTTON_X)) ||
                                          (direction.y < -0.1f && _gamepad->isButtonDown(Gamepad::BUTTON_A));
                if (isReverseCommanded && v < 30.0f) {
                    driving = -0.6f;
                }
                if ((_keyFlags & kBrake) || (_keyFlags & kBrakeMouse) || _gamepad->isButtonDown(Gamepad::BUTTON_B) ||
                    (_gamepad->getTriggerCount() > 0 && _gamepad->getTriggerValue(0) > 0.5f)) {
                    braking = 1;
                    if (_brakingSound && (_brakingSound->getState() != AudioSource::PLAYING) && (v > 30.0f))
                        _brakingSound->play();
                } else {
                    _brakingSound->stop();
                }

                // Make the camera follow the car
                Node* carNode = _carVehicle->getNode();
                Vector3 carPosition(carNode->getTranslation());
                Vector3 commandedPosition(carPosition + Vector3::unitY() * 4.0f - carNode->getBackVector() * 10.0f);
                cameraNode->translateSmooth(commandedPosition, dt, 0.2f);
                Matrix m = Matrix::createLookAt(cameraNode->getTranslation(), carPosition, Vector3::unitY());
                m.transpose();
                Quaternion q;
                std::ignore = m.getRotation(&q);
                cameraNode->setRotation(q);
            }

            // Slightly different steering gain based on gamepad type.
            _carVehicle->setSteerdown((isVirt ? 94.0f : 87.0f), (isVirt ? 0.15f : 0.22f));
            _carVehicle->update(elapsedTime, _steering, braking, driving);

            // Auto-detect an upset car
            if (std::fabs(v) < 10.0f && isUpset()) {
                _upsetTimer += dt;
            } else {
                _upsetTimer = 0;
            }

            if (_upsetTimer > 3.0f) {
                _upsetTimer = 0;
                resetInPlace();
            } else if ((_keyFlags & kUpright) || (!isVirt && _gamepad->isButtonDown(Gamepad::BUTTON_Y)) ||
                       (_carVehicle->getNode()->getTranslationY() < -300.0f)) {
                resetToStart();
            }
        }
    }
}

//----------------------------------------------------------------------------
bool
RacerGame::isUpset() const {
    assert(_carVehicle);

    return _carVehicle->getNode()->getUpVector().y < 0.4f;
}

//----------------------------------------------------------------------------
void
RacerGame::render(float elapsedTime) noexcept {
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);

    // Visit all the nodes in the scene to build our render queues
    std::ranges::for_each(_renderQueues, [](auto& queue) {
        queue.clear();
    });

    _scene->visit(this, &RacerGame::buildRenderQueues);

    // Draw the scene from our render queues
    drawScene();

    if (g_drawDebug) {
        Game::getInstance()->getModule<PhysicsController>()->drawDebug(
            _scene->getActiveCamera()->getViewProjectionMatrix());
    }

    // Draw the gamepad
    if (_gamepad && _gamepad->isVirtual())
        _gamepad->draw();

    // Draw the menu
    if (g_showMenu) {
        _menu->draw();
    }

    _overlay->draw();

    // Draw FPS and speed
    int carSpeed = _carVehicle ? (int)_carVehicle->getSpeedKph() : 0;
    _font->start();
    char fps[32];
    sprintf(fps, "%d", getFrameRate());
    _font->drawText(fps, 5, 5, Vector4(0, 0.5f, 1, 1), 20);
    char kph[32];
    sprintf(kph, "%d [km/h]", carSpeed);
    _font->drawText(kph, getWidth() / 2 - 50, getHeight() - 60, Vector4(1, 1, 1, 1), 40);
    _font->finish();
}

//----------------------------------------------------------------------------
bool
RacerGame::buildRenderQueues(Node* node) {
    Model* model = node->getDrawableAs<Model>();
    if (model) {
        // Perform view-frustum culling for this node
        if (g_viewFrustumCulling && !node->getBoundingSphere().intersects(_scene->getActiveCamera()->getFrustum()))
            return true;

        // Determine which render queue to insert the node into
        std::vector<Node*>* queue;
        if (node->hasTag("transparent"))
            queue = &_renderQueues[static_cast<size_t>(RenderQueue::QUEUE_TRANSPARENT)];
        else
            queue = &_renderQueues[static_cast<size_t>(RenderQueue::QUEUE_OPAQUE)];

        queue->push_back(node);
    }
    return true;
}

//----------------------------------------------------------------------------
void
RacerGame::drawScene() {
    // Iterate through each render queue and draw the nodes in them
    for (size_t i = 0; i < static_cast<size_t>(RenderQueue::QUEUE_COUNT); ++i) {
        std::vector<Node*>& queue = _renderQueues[i];

        for (size_t j = 0, ncount = queue.size(); j < ncount; ++j) {
            queue[j]->getDrawable()->draw();
        }
    }
}

//----------------------------------------------------------------------------
void
RacerGame::drawSplash() {
    clear(CLEAR_COLOR_DEPTH, Vector4(0, 0, 0, 1), 1.0f, 0);

    const auto batch = SpriteBatch::create("res/logo_powered_white.png");
    batch->start();
    batch->draw(this->getWidth() * 0.5f, this->getHeight() * 0.5f, 0.0f, 512.0f, 512.0f, 0.0f, 1.0f, 1.0f, 0.0f,
                Vector4::one(), true);
    batch->finish();
}

//----------------------------------------------------------------------------
void
RacerGame::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    _freeCamera.keyEvent(evt, key);

    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_ESCAPE: menuEvent(); break;
            case Keyboard::KEY_A:
            case Keyboard::KEY_CAPITAL_A:
            case Keyboard::KEY_LEFT_ARROW: _keyFlags |= kSteerLeft; break;
            case Keyboard::KEY_D:
            case Keyboard::KEY_CAPITAL_D:
            case Keyboard::KEY_RIGHT_ARROW: _keyFlags |= kSteerRight; break;
            case Keyboard::KEY_W:
            case Keyboard::KEY_CAPITAL_W:
            case Keyboard::KEY_UP_ARROW: _keyFlags |= kAccelerator; break;
            case Keyboard::KEY_S:
            case Keyboard::KEY_CAPITAL_S:
            case Keyboard::KEY_DOWN_ARROW: _keyFlags |= kReverse; break;
            case Keyboard::KEY_SPACE: _keyFlags |= kBrake; break;
            case Keyboard::KEY_Y:
            case Keyboard::KEY_CAPITAL_Y: _keyFlags |= kUpright; break;
            case Keyboard::KEY_V: g_viewFrustumCulling = !g_viewFrustumCulling; break;
            case Keyboard::KEY_F:
                g_flythruCamera = !g_flythruCamera;
                _freeCamera.setNode(g_flythruCamera ? _scene->getActiveCamera()->getNode() : nullptr);
                break;
            case Keyboard::KEY_B: g_drawDebug = !g_drawDebug; break;
            case Keyboard::KEY_J: g_useAccelerometer = !g_useAccelerometer; break;
            default: break;
        }
    } else if (evt == Keyboard::KEY_RELEASE) {
        switch (key) {
            case Keyboard::KEY_A:
            case Keyboard::KEY_CAPITAL_A:
            case Keyboard::KEY_LEFT_ARROW: _keyFlags &= ~kSteerLeft; break;
            case Keyboard::KEY_D:
            case Keyboard::KEY_CAPITAL_D:
            case Keyboard::KEY_RIGHT_ARROW: _keyFlags &= ~kSteerRight; break;
            case Keyboard::KEY_W:
            case Keyboard::KEY_CAPITAL_W:
            case Keyboard::KEY_UP_ARROW: _keyFlags &= ~kAccelerator; break;
            case Keyboard::KEY_S:
            case Keyboard::KEY_CAPITAL_S:
            case Keyboard::KEY_DOWN_ARROW: _keyFlags &= ~kReverse; break;
            case Keyboard::KEY_SPACE: _keyFlags &= ~kBrake; break;
            case Keyboard::KEY_Y:
            case Keyboard::KEY_CAPITAL_Y: _keyFlags &= ~kUpright; break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
void
RacerGame::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
    _freeCamera.touchEvent(evt, x, y, contactIndex);
}

//----------------------------------------------------------------------------
bool
RacerGame::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
    bool consumed = false;

    switch (evt) {
        case Mouse::MOUSE_PRESS_LEFT_BUTTON: _keyFlags |= kAcceleratorMouse; break;
        case Mouse::MOUSE_PRESS_RIGHT_BUTTON: _keyFlags |= kBrakeMouse; break;
        case Mouse::MOUSE_RELEASE_LEFT_BUTTON: _keyFlags &= ~kAcceleratorMouse; break;
        case Mouse::MOUSE_RELEASE_RIGHT_BUTTON: _keyFlags &= ~kBrakeMouse; break;
        default: break;
    }

    return consumed;
}

//----------------------------------------------------------------------------
void
RacerGame::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) noexcept {
    // Prioritise physical gamepads over the virtual one.
    switch (evt) {
        case Gamepad::CONNECTED_EVENT:
            if (gamepad->isVirtual()) {
                float from = 0.0f;
                float to = getHeight();
                AnimationPtr virtualGamepadAnimation = VirtualGamepad::getForm(gamepad)->createAnimationFromTo(
                    "gamepad_transition", Form::kAnimatePositionY, std::span(&from, 1), std::span(&to, 1),
                    Curve::LINEAR, 2000L);
                _virtualGamepadClip = virtualGamepadAnimation->getClip();

                _virtualGamepad = gamepad;
            } else {
                if (!_physicalGamepad)
                    _physicalGamepad = gamepad;
            }

            if (_physicalGamepad) {
                if (_virtualGamepadClip && _gamepad == _virtualGamepad) {
                    _virtualGamepadClip->setSpeed(1.0f);
                    _virtualGamepadClip->play();
                }
                _gamepad = _physicalGamepad;
                if (_virtualGamepad) {
                    VirtualGamepad::getForm(_virtualGamepad)->setEnabled(false);
                }
            } else if (_virtualGamepad) {
                if (_gamepad == _physicalGamepad) {
                    _virtualGamepadClip->setSpeed(-1.0f);
                    _virtualGamepadClip->play();
                }
                _gamepad = _virtualGamepad;
                VirtualGamepad::getForm(_virtualGamepad)->setEnabled(true);
            }

            break;
        case Gamepad::DISCONNECTED_EVENT:
            if (gamepad == _physicalGamepad) {
                _gamepad = _virtualGamepad;
                _physicalGamepad = nullptr;

                _virtualGamepadClip->setSpeed(-1.0f);
                _virtualGamepadClip->play();
                VirtualGamepad::getForm(_virtualGamepad)->setEnabled(true);
            }
            break;
    }
}

//----------------------------------------------------------------------------
void
RacerGame::menuEvent() {
    g_showMenu = !g_showMenu;

    if (g_showMenu) {
        _overlay->getControl<Button>("menuButton")->setText("Resume");
        _menuPause = pause();
        _menu->setEnabled(true);
        //_menu->setState(Control::FOCUS);
    } else {
        _overlay->getControl<Button>("menuButton")->setText("Menu");
        _menuPause = {};
        _menu->setEnabled(false);
    }
}

//----------------------------------------------------------------------------
void
RacerGame::resetToStart() {
    Vector3 pos(-258, 1, 278);
    Quaternion rot(Vector3::unitY(), Degrees(143.201f));

    reset(pos, rot);
}

//----------------------------------------------------------------------------
void
RacerGame::resetInPlace() {
    Node* carNode = _carVehicle->getNode();

    Vector3 pos;
    pos = carNode->getTranslation();
    pos.y += 3.0f;

    float angle = 0;
    Vector3 v;
    carNode->getForwardVector(&v);
    if (v.x * v.x + v.z * v.z > 0) {
        angle += std::atan2(-v.x, -v.z);
    }
    Quaternion rot(Vector3::unitY(), Radians(angle));

    reset(pos, rot);
}

//----------------------------------------------------------------------------
void
RacerGame::reset(const Vector3& pos, const Quaternion& rot) {
    Node* carNode = _carVehicle->getNode();

    _carVehicle->setEnabled(false);
    carNode->setTranslation(pos);
    carNode->setRotation(rot);
    _carVehicle->reset();
    _carVehicle->setEnabled(true);
}

//----------------------------------------------------------------------------
void
RacerGame::controlEvent(Control* control, Control::Event evt) noexcept {
    if (control->getId() == "newGameButton") {
        resetToStart();
        // Close the menu and resume the game.
        menuEvent();
    } else if (std::string(control->getId()) == "quitGameButton") {
        exit();
    } else if (std::string(control->getId()) == "useGamepad") {
        g_useAccelerometer = false;
    } else if (std::string(control->getId()) == "useTilt") {
        g_useAccelerometer = true;
    } else if (std::string(control->getId()) == "menuButton") {
        menuEvent();
    }
}

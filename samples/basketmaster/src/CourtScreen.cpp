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
#include "CourtScreen.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "BasketMasterGame.h"

// Resources
static constexpr const char* kScene = "res/design/basketmaster.scene.yaml";
static constexpr const char* kBallPhysics = "res/design/basketmaster.physics.yaml#Basketball";
static constexpr const char* kFont = "res/common/airstrip28.gpb";
static constexpr const char* kMusic = "res/common/game_background_track.ogg";
static constexpr float kMusicGain = 0.5f;
static constexpr const char* kPauseMenu = "res/common/promptmenu.form.yaml";
static constexpr const char* kFireParticles = "res/common/fire.particle.yaml";
static constexpr const char* kPowerBarImage = "res/png/firetile.png";
static constexpr const char* kAimBarImage = "res/png/bar.png";
static constexpr const char* kAimMarkerImage = "res/png/indicator.png";
static constexpr const char* kBackImage = "res/png/btn_back_normal.png";
static constexpr const char* kBackPressedImage = "res/png/btn_back_pressed.png";
static constexpr const char* kNewGameButton = "newGameButton";
static constexpr const char* kQuitGameButton = "quitGameButton";
static constexpr float kBackButtonSize = 100.0f;

// Camera. The court spans x and z from -40 to 40, and the camera may rise up to 40.
static constexpr float kCameraStartHeight = 4.0f;
static constexpr float kCameraFarPlane = 120.0f;
static constexpr float kCourtHalfSize = 40.0f;
static constexpr float kCourtCeiling = 40.0f;
static constexpr float kCameraMoveStep = 0.2f;
static constexpr Radians kCameraTurnStep{0.2f};
static constexpr float kDragMovePerPixel = 0.05f;
static constexpr float kJoystickSideRange = 40.0f;
static constexpr float kJoystickClimbStep = 0.6f;

// The ball waits this far in front of the camera and this far below it.
static constexpr float kBallDistanceFromCamera = 2.0f;
static constexpr float kBallDropBelowCamera = 0.7f;

// Shot power, in per cent. It grows while the shoot button is held and wraps around at 100.
static constexpr float kStartPower = 10.0f;
static constexpr float kMaxPower = 100.0f;
static constexpr float kPowerPerSecond = 18.0f;

// Aim, from kMinAim to kMinAim + kAimRange. It grows while the aim button is held and wraps around.
// The shot goes through the screen point (kShotScreenX, aim * kAimToScreenY) of a 1024 x 640
// window, scaled to the real window size.
static constexpr float kMinAim = -250.0f;
static constexpr float kAimRange = 350.0f;
static constexpr float kAimPerSecond = 240.0f;
static constexpr float kShotScreenX = 515.0f;
static constexpr float kAimToScreenY = -2.5f;
static constexpr float kReferenceWidth = 1024.0f;
static constexpr float kReferenceHeight = 640.0f;

// Distance to the hoop, in metres, from the distance in scene units.
static constexpr float kMetresPerUnit = 0.25f;
static constexpr float kDistanceOffset = 0.3f;
static constexpr float kMinShotDistance = 2.0f;
static constexpr float kMinCareerShotDistance = 1.0f;

// How long the fire burns after a basket.
static constexpr float kFireMillisecondsPerMetre = 250.0f;
static constexpr float kMinFireMilliseconds = 1000.0f;

// Head-up display layout, in pixels.
static constexpr int kScoreRightMargin = 180;
static constexpr int kScoreLineHeight = 40;
static constexpr int kScoreTop = 10;
static constexpr float kPowerBarWidth = 480.0f;
static constexpr float kPowerBarHeight = 150.0f;
static constexpr float kPowerBarImageWidth = 1023.0f;
static constexpr float kPowerTextReach = 500.0f;
static constexpr int kPowerTextBottom = 60;
static constexpr float kAimBarLeft = 25.0f;
static constexpr float kAimBarTop = 120.0f;
static constexpr float kAimBarWidth = 16.0f;
static constexpr float kAimBarHeight = 250.0f;
static constexpr float kAimBarImageHeight = 445.0f;
static constexpr float kAimMarkerLeft = 18.0f;
static constexpr float kAimMarkerCentre = 190.0f;
static constexpr float kAimMarkerPixelsPerAim = 0.7f;
static constexpr float kAimMarkerWidth = 32.0f;
static constexpr float kAimMarkerHeight = 10.0f;
static constexpr int kPositionsLeft = 250;
static constexpr int kPositionsTop = 2;
static constexpr int kPositionsLineHeight = 15;
static constexpr unsigned int kPositionsSize = 20;

//----------------------------------------------------------------------------
CourtScreen::CourtScreen(BasketMasterGame& game) noexcept : _game(game) {
    _power = kStartPower;
    _font = required(Font::create(kFont), "its font");

    // The game plays without its music when the music does not load.
    _music = AudioSource::create(kMusic, true).value_or(nullptr);
    if (_music) {
        _music->setLooped(true);
        _music->setGain(kMusicGain);
        if (_game.isSoundOn())
            _music->play();
    }

    _scene = required(Scene::load(kScene), "its scene");
    _camera = _scene->getActiveCamera();
    _camera->setAspectRatio(_game.getAspectRatio());
    _camera->setFarPlane(kCameraFarPlane);
    Node* cameraNode = _camera->getNode();
    cameraNode->setIdentity();
    cameraNode->setTranslation(0.0f, kCameraStartHeight, 0.0f);
    cameraNode->setRotation(Vector3::unitY(), Degrees(90.0f));

    _ball = _scene->findNode("Basketball");
    _pot = _scene->findNode("Pot");
    _scorePlane = _scene->findNode("Score");
    _scorePlaneTouched = getCollisionObject(*_scorePlane)->onCollision().connect<&CourtScreen::collisionEvent>(*this);
    // The ball stays out of the physics until it is shot. The original game also left the pot
    // out, so only the hoop and the score plane meet the ball there.
    getCollisionObject(*_ball)->setEnabled(false);
    getCollisionObject(*_pot)->setEnabled(false);

    ParticleEmitterPtr fire = ParticleEmitter::create(kFireParticles);
    _fire = fire.get();
    _fireNode = _scene->addNode("Fire").get();
    _fireNode->setTranslation(_pot->getTranslation());
    _fireNode->setDrawable(fire);

    Theme::Style* emptyStyle = Theme::getDefault()->getEmptyStyle();
    _hud = Form::create("GameMenu", emptyStyle, Layout::LAYOUT_ABSOLUTE);
    _hud->setPosition(0, 0);
    _hud->setScroll(Container::SCROLL_NONE);
    ImageControlPtr backButton = ImageControl::create("BACK", emptyStyle);
    backButton->setImage(kBackImage);
    backButton->setSize(kBackButtonSize, kBackButtonSize);
    _connections.push_back(listen<Control::Event::Press>(*backButton, *this));
    _connections.push_back(listen<Control::Event::Release>(*backButton, *this));
    _hud->addControl(backButton);
    _hud->setSize(kBackButtonSize + 5, kBackButtonSize + 5);
    _backButton = backButton.get();

    _pauseMenu = required(Form::create(kPauseMenu), "its form");
    _pauseMenu->setFont(_font.get());
    _pauseMenu->setEnabled(false);
    _connections.push_back(listen<Control::Event::Click>(*_pauseMenu->getControl(kNewGameButton), *this));
    _connections.push_back(listen<Control::Event::Click>(*_pauseMenu->getControl(kQuitGameButton), *this));
    // Some platforms do not let a program exit by itself.
    if (!_game.canExit())
        _pauseMenu->removeControl(kQuitGameButton);

    _powerBar = SpriteBatch::create(kPowerBarImage);
    _aimBar = SpriteBatch::create(kAimBarImage);
    _aimMarker = SpriteBatch::create(kAimMarkerImage);

    resetBall();
}

//----------------------------------------------------------------------------
CourtScreen::~CourtScreen() {
    if (_music)
        _music->stop();
}

//----------------------------------------------------------------------------
void
CourtScreen::update(float elapsedTime) noexcept {
    // The engine keeps calling update while the game is paused.
    if (_paused)
        return;

    const float seconds = elapsedTime / 1000.0f;
    if (_game.isGamepadButtonDown(Gamepad::BUTTON_A) || _spaceDown) {
        if (!_chargingShot)
            stopFire();
        _chargingShot = true;
        resetBall();
        _power = std::fmod(_power + kPowerPerSecond * seconds, kMaxPower);
    } else if (_chargingShot) {
        // The player let go of the shoot button: shoot, unless the hoop is too close.
        _chargingShot = false;
        if (_distance > kMinShotDistance) {
            shoot();
            _power = kStartPower;
        }
    }

    if (_game.isGamepadButtonDown(Gamepad::BUTTON_B) || _bKeyDown)
        _aim = std::fmod(_aim - kMinAim + kAimPerSecond * seconds, kAimRange) + kMinAim;

    const float units = _camera->getNode()->getTranslation().distance(_pot->getTranslation());
    _distance = std::max(0.0f, units * kMetresPerUnit - kDistanceOffset);

    if (_fireBurning) {
        _fireTimeLeft -= elapsedTime;
        if (_fireTimeLeft > 0.0f) {
            _fire->update(elapsedTime);
        } else {
            stopFire();
            resetBall();
        }
    }

    const Vector2 joystick = _game.getJoystickPosition();
    if (!joystick.isZero()) {
        Node* cameraNode = _camera->getNode();
        cameraNode->setTranslationZ(-joystick.x * kJoystickSideRange);
        cameraNode->translateY(joystick.y * kJoystickClimbStep);
        lookAt(*_pot);
        resetBall();
    }
    keepCameraOnCourt();
}

//----------------------------------------------------------------------------
void
CourtScreen::render() noexcept {
    _game.clear(Game::CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);
    _scene->visit(this, &CourtScreen::drawNode);

    drawScore();
    if (_game.isVirtualGamepadOn()) {
        if (Gamepad* gamepad = _game.getVirtualGamepad())
            gamepad->draw();
    }
    _hud->draw();
    if (_showPositions)
        drawPositions();
    drawPowerBar();
    drawAimBar();
    if (_paused)
        _pauseMenu->draw();
}

//----------------------------------------------------------------------------
void
CourtScreen::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    const bool pressed = evt == Keyboard::KEY_PRESS;
    if (!pressed && evt != Keyboard::KEY_RELEASE)
        return;

    // Space and B stand in for gamepad buttons A and B, so they count while held.
    if (key == Keyboard::KEY_SPACE) {
        _spaceDown = pressed;
        return;
    }
    if (key == Keyboard::KEY_B) {
        _bKeyDown = pressed;
        return;
    }
    if (!pressed)
        return;

    if (key == Keyboard::KEY_ESCAPE) {
        togglePause();
        return;
    }
    if (_paused)
        return;

    if (key == Keyboard::KEY_F1)
        _showPositions = !_showPositions;
    else
        std::ignore = moveCameraForKey(key);
}

//----------------------------------------------------------------------------
void
CourtScreen::touchEvent(Touch::TouchEvent evt, int x, int y) noexcept {
    switch (evt) {
        case Touch::TOUCH_PRESS:
            _dragStart.set(static_cast<float>(x), static_cast<float>(y));
            _dragging = true;
            break;
        case Touch::TOUCH_RELEASE: _dragging = false; break;
        case Touch::TOUCH_MOVE: dragCamera(y); break;
    }
}

//----------------------------------------------------------------------------
bool
CourtScreen::mouseEvent(Mouse::MouseEvent evt, int x, int y) noexcept {
    switch (evt) {
        case Mouse::MOUSE_PRESS_LEFT_BUTTON:
            _dragStart.set(static_cast<float>(x), static_cast<float>(y));
            _dragging = true;
            break;
        case Mouse::MOUSE_RELEASE_LEFT_BUTTON: _dragging = false; break;
        case Mouse::MOUSE_MOVE: dragCamera(y); break;
        default: break;
    }
    return true;
}

//----------------------------------------------------------------------------
void
CourtScreen::controlEvent(Control* control, Control::Event evt) noexcept {
    const std::string& id = control->getId();
    if (id == _backButton->getId()) {
        _backButton->setImage(evt == Control::Event::Press ? kBackPressedImage : kBackImage);
        if (evt == Control::Event::Release)
            _game.showScreen(BasketMasterGame::Screen::MENU);
    } else if (id == kNewGameButton) {
        startNewGame();
    } else if (id == kQuitGameButton) {
        _game.exit();
    }
}

//----------------------------------------------------------------------------
void
CourtScreen::collisionEvent(PhysicsCollisionObject::CollisionEvent event,
                            const PhysicsCollisionObject::CollisionPair& collisionPair, const Vector3& contactPointA,
                            const Vector3& contactPointB) noexcept {
    // The score plane sits inside the hoop, so a shot scores when the ball touches it.
    if (event != PhysicsCollisionObject::CollisionEvent::Colliding || !_shotInFlight)
        return;

    PhysicsRigidBody* ball = getCollisionObject<PhysicsRigidBody>(*_ball);
    if (!ball || (collisionPair.objectA != ball && collisionPair.objectB != ball))
        return;

    // Only a ball on its way down scores, not one thrown up through the bottom of the hoop.
    if (ball->getLinearVelocity().y >= 0.0f)
        return;

    ++_score;
    if (_distance > kMinCareerShotDistance)
        _careerPoints += static_cast<int>(std::ceil(_distance));
    _shotInFlight = false;
    startFire();
}

//----------------------------------------------------------------------------
void
CourtScreen::shoot() noexcept {
    const float x = _game.getWidth() * (kShotScreenX / kReferenceWidth);
    const float y = _aim * kAimToScreenY * (_game.getHeight() / kReferenceHeight);
    Ray ray;
    _camera->pickRay(_game.getViewport(), x, y, &ray);

    // Place the ball before it gets its rigid body: from then on only forces move it.
    _ball->setTranslation(ray.getOrigin());
    auto* body = setCollisionObject<PhysicsRigidBody>(*_ball, kBallPhysics);
    if (!body)
        return;

    body->setEnabled(true);
    Vector3 impulse(ray.getDirection());
    impulse.normalize();
    impulse.scale(_power * body->getMass());
    body->applyImpulse(impulse);
    _shotInFlight = true;
}

//----------------------------------------------------------------------------
void
CourtScreen::resetBall() noexcept {
    // Take the ball out of the physics, or its rigid body would keep moving it.
    if (PhysicsCollisionObject* body = getCollisionObject(*_ball))
        body->setEnabled(false);

    const Node* cameraNode = _camera->getNode();
    Vector3 forward = cameraNode->getForwardVectorWorld();
    forward.normalize();
    const Vector3 position = cameraNode->getTranslationWorld() + forward * kBallDistanceFromCamera;
    _ball->setTranslation(position.x, position.y - kBallDropBelowCamera, position.z);

    if (_shotInFlight) {
        _careerPoints = std::max(0, _careerPoints - 1);
        _shotInFlight = false;
    }
}

//----------------------------------------------------------------------------
void
CourtScreen::startFire() noexcept {
    _fireTimeLeft = std::max(kMinFireMilliseconds, _distance * kFireMillisecondsPerMetre);
    _fireBurning = true;
    _fire->start();
}

//----------------------------------------------------------------------------
void
CourtScreen::stopFire() noexcept {
    _fireBurning = false;
    _fire->stop();
}

//----------------------------------------------------------------------------
void
CourtScreen::togglePause() noexcept {
    _paused = !_paused;
    _pauseMenu->setEnabled(_paused);
    if (_paused) {
        _pause = _game.pause();
        _pauseMenu->setFocus();
    } else {
        _pause = {};
    }
}

//----------------------------------------------------------------------------
void
CourtScreen::startNewGame() noexcept {
    _score = 0;
    _careerPoints = 0;
    _power = kStartPower;
    _shotInFlight = false;
    stopFire();
    resetBall();
    if (_paused)
        togglePause();
}

//----------------------------------------------------------------------------
bool
CourtScreen::moveCameraForKey(Keyboard::Key key) noexcept {
    Node* cameraNode = _camera->getNode();
    switch (key) {
        // The arrow keys turn the camera.
        case Keyboard::KEY_LEFT_ARROW: cameraNode->rotateY(kCameraTurnStep); return true;
        case Keyboard::KEY_RIGHT_ARROW: cameraNode->rotateY(-kCameraTurnStep); return true;
        case Keyboard::KEY_UP_ARROW: cameraNode->rotateZ(kCameraTurnStep); return true;
        case Keyboard::KEY_DOWN_ARROW: cameraNode->rotateZ(-kCameraTurnStep); return true;

        // The letter keys move the camera, which keeps looking at the hoop.
        case Keyboard::KEY_D: cameraNode->translateX(kCameraMoveStep); break;
        case Keyboard::KEY_A: cameraNode->translateX(-kCameraMoveStep); break;
        case Keyboard::KEY_W: cameraNode->translateY(kCameraMoveStep); break;
        case Keyboard::KEY_S: cameraNode->translateY(-kCameraMoveStep); break;
        case Keyboard::KEY_Z: cameraNode->translateZ(kCameraMoveStep); break;
        case Keyboard::KEY_X: cameraNode->translateZ(-kCameraMoveStep); break;
        default: return false;
    }
    lookAt(*_pot);
    return true;
}

//----------------------------------------------------------------------------
void
CourtScreen::dragCamera(int y) noexcept {
    if (!_dragging)
        return;

    _camera->getNode()->translateX((_dragStart.y - y) * kDragMovePerPixel);
    lookAt(*_pot);
    resetBall();
}

//----------------------------------------------------------------------------
void
CourtScreen::lookAt(const Node& target) noexcept {
    Node* cameraNode = _camera->getNode();
    Matrix view = Matrix::createLookAt(cameraNode->getTranslation(), target.getTranslation(), Vector3::unitY());
    view.transpose();
    Quaternion rotation;
    std::ignore = view.getRotation(&rotation);
    cameraNode->setRotation(rotation);
}

//----------------------------------------------------------------------------
void
CourtScreen::keepCameraOnCourt() noexcept {
    Node* cameraNode = _camera->getNode();
    const Vector3 position = cameraNode->getTranslationWorld();
    cameraNode->setTranslation(std::clamp(position.x, -kCourtHalfSize, kCourtHalfSize),
                               std::clamp(position.y, 0.0f, kCourtCeiling),
                               std::clamp(position.z, -kCourtHalfSize, kCourtHalfSize));
}

//----------------------------------------------------------------------------
bool
CourtScreen::drawNode(Node* node) noexcept {
    Drawable* drawable = node->getDrawable();
    if (!drawable)
        return true;
    if (node == _fireNode && !_fireBurning)
        return true;

    drawable->draw();
    return true;
}

//----------------------------------------------------------------------------
void
CourtScreen::drawScore() noexcept {
    const int left = static_cast<int>(_game.getWidth()) - kScoreRightMargin;
    const unsigned int size = _font->getSize();
    _font->start();
    _font->drawText(std::format("Score: {}", _score), left, kScoreTop, Vector4(1.0f, 1.0f, 0.0f, 1.0f), size);
    _font->drawText(std::format("{:.3g} mt.", _distance), left, kScoreTop + kScoreLineHeight,
                    Vector4(1.0f, 0.7f, 0.0f, 1.0f), size);
    _font->drawText(std::format("CP: {}", _careerPoints), left, kScoreTop + 2 * kScoreLineHeight,
                    Vector4(0.0f, 0.2f, 0.8f, 1.0f), size);
    _font->finish();
}

//----------------------------------------------------------------------------
void
CourtScreen::drawPowerBar() noexcept {
    const float ratio = _power / kMaxPower;
    const float left = _game.getWidth() / 4.0f;
    _powerBar->start();
    _powerBar->draw(Rectangle(left, _game.getHeight() / 1.4f, kPowerBarWidth * ratio, kPowerBarHeight),
                    Rectangle(0.0f, 0.0f, kPowerBarImageWidth * ratio, kPowerBarHeight));
    _powerBar->finish();

    // The percentage follows the end of the bar, turning from green to red as it grows.
    const std::string text = std::format("{:.0f}%", _power);
    const unsigned int size = _font->getSize();
    unsigned int textWidth = 0;
    unsigned int textHeight = 0;
    _font->measureText(text, size, &textWidth, &textHeight);
    _font->start();
    _font->drawText(text, static_cast<int>(left + kPowerTextReach * ratio) - static_cast<int>(textWidth),
                    static_cast<int>(_game.getHeight()) - kPowerTextBottom, Vector4(ratio, 1.0f - ratio, 0.0f, 1.0f),
                    size);
    _font->finish();
}

//----------------------------------------------------------------------------
void
CourtScreen::drawAimBar() noexcept {
    _aimBar->start();
    _aimBar->draw(Rectangle(kAimBarLeft, kAimBarTop, kAimBarWidth, kAimBarHeight),
                  Rectangle(0.0f, 0.0f, kAimBarWidth, kAimBarImageHeight));
    _aimBar->finish();

    const Rectangle marker(kAimMarkerLeft, kAimMarkerCentre - kAimMarkerPixelsPerAim * _aim, kAimMarkerWidth,
                           kAimMarkerHeight);
    _aimMarker->start();
    _aimMarker->draw(marker, Rectangle(0.0f, 0.0f, kAimMarkerWidth, kAimMarkerHeight));
    _aimMarker->finish();
}

//----------------------------------------------------------------------------
void
CourtScreen::drawPositions() noexcept {
    const Vector3& ball = _ball->getTranslation();
    const Vector3& camera = _camera->getNode()->getTranslation();
    const Vector4 yellow(1.0f, 1.0f, 0.0f, 1.0f);
    _font->start();
    _font->drawText(std::format("Ball position: ({:.2f}, {:.2f}, {:.2f})", ball.x, ball.y, ball.z), kPositionsLeft,
                    kPositionsTop, yellow, kPositionsSize);
    _font->drawText(std::format("Camera position: ({:.2f}, {:.2f}, {:.2f})", camera.x, camera.y, camera.z),
                    kPositionsLeft, kPositionsTop + kPositionsLineHeight, yellow, kPositionsSize);
    _font->drawText(std::format("Aim: {:.2f}", _aim), kPositionsLeft, kPositionsTop + 2 * kPositionsLineHeight, yellow,
                    kPositionsSize);
    _font->finish();
}

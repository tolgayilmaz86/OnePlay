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
#include "BillboardSample.h"

#include "Grid.h"
#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Billboards", BillboardSample, 11);
#endif

static constexpr unsigned int kMoveForward = 1;
static constexpr unsigned int kMoveBackward = 2;
static constexpr unsigned int kMoveLeft = 4;
static constexpr unsigned int kMoveRight = 8;
static constexpr unsigned int kMoveUp = 16;
static constexpr unsigned int kMoveDown = 32;

static constexpr float kMoveSpeed = 1.0f;
static constexpr float kUpDownSpeed = 1.0f;

static constexpr float kGroundWidth = 4.0f;
static constexpr float kGroundHeight = 4.0f;
static constexpr float kGroundRepeatTexture = 30.0f;

static constexpr float kBillboardWidth = 0.5f;
static constexpr float kBillboardHeight = 0.5f;
static constexpr unsigned int kBillboardCount = 300;

//----------------------------------------------------------------------------
BillboardSample::BillboardSample()
    : _font(nullptr)
    , _scene(nullptr)
    , _ground(nullptr)
    , _gamepad(nullptr)
    , _moveFlags(0)
    , _prevX(0)
    , _prevY(0)
    , _buttonPressed(false) {}

//----------------------------------------------------------------------------
void
BillboardSample::initialize() {
    setMultiTouch(true);

    // Create the font and scene
    _font = required(Font::create("res/ui/arial.gpb"), "its font");
    _scene = Scene::create();

    // Initialize the camera
    _camera.initialize(0.1f, 100, 45_deg);
    _camera.setPosition(Vector3(0, kBillboardHeight * 1.5f, kGroundWidth / 2.0f));
    _camera.rotate(Radians(), -10_deg);
    _scene->addNode(_camera.getRootNodePtr());
    _scene->setActiveCamera(_camera.getCamera());

    // Load the ground
    loadGround();

    // Load billboards
    loadBillboards();

    _gamepad = getGamepad(0);
    // This is needed because the virtual gamepad is shared between all samples.
    // SamplesGame always ensures the virtual gamepad is disabled when a sample is exited.
    if (_gamepad && _gamepad->isVirtual())
        VirtualGamepad::getForm(_gamepad)->setEnabled(true);
}

//----------------------------------------------------------------------------
void
BillboardSample::finalize() {
    // Clear drawable references first to avoid dangling pointers
    for (auto& node : _billboards) {
        node->setDrawable(nullptr);
    }
    _billboards.clear();

    if (_ground && _ground->getNode()) {
        _ground->getNode()->setDrawable(nullptr);
    }
    _ground.reset();

    _scene.reset();
    _font.reset();
}

//----------------------------------------------------------------------------
void
BillboardSample::update(float elapsedTime) {
    float time = (float)elapsedTime / 1000.0f;

    if (_gamepad->isButtonDown(Gamepad::BUTTON_A))
        _moveFlags |= kMoveDown;
    else
        _moveFlags &= ~kMoveDown;

    if (_gamepad->isButtonDown(Gamepad::BUTTON_B))
        _moveFlags |= kMoveUp;
    else
        _moveFlags &= ~kMoveUp;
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
            _camera.moveUp(time * kUpDownSpeed);
        } else if (_moveFlags & kMoveDown) {
            _camera.moveDown(time * kUpDownSpeed);
        }
    } else if (_gamepad->getJoystickCount() > 0) {
        _gamepad->getJoystickValues(0, &move);
        move.x = -move.x;
    }
    if (_gamepad->getJoystickCount() > 1) {
        Vector2 joy2;
        _gamepad->getJoystickValues(1, &joy2);
        _camera.rotate(Degrees(joy2.x * 2.0f), Degrees(joy2.y * 2.0f));
    }

    if (!move.isZero()) {
        move.scale(time * kMoveSpeed);
        _camera.moveForward(move.y);
        _camera.moveLeft(move.x);
    }
}

//----------------------------------------------------------------------------
void
BillboardSample::render(float elapsedTime) {
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, Vector4::fromColor(0x355D90FF), 1.0f, 0);

    // Draw the ground
    _ground->draw();

    // Get the scene camera
    Camera* camera = _scene->getActiveCamera();

    for (size_t i = 0; i < kBillboardCount; i++) {
        Node* node = _billboards[i].get();

        // Rotate the node x/z to face the camera
        Matrix m = Matrix::createBillboard(node->getTranslationWorld(), camera->getNode()->getTranslationWorld(),
                                           camera->getNode()->getUpVectorWorld());
        Quaternion q;
        std::ignore = m.getRotation(&q);
        node->setRotation(q);

        if (node->getBoundingSphere().intersects(camera->getFrustum()))
            node->getDrawable()->draw();
    }

    // draw the gamepad
    _gamepad->draw();

    // draw the frame rate
    drawFrameRate(_font, Vector4::one(), 5, 1, getFrameRate());
}

//----------------------------------------------------------------------------
void
BillboardSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    switch (evt) {
        case Touch::TOUCH_PRESS:
            if (x < 75 && y < 50) {
                // Toggle Vsync if the user touches the top left corner
                setVsync(!isVsync());
            }
            _prevX = x;
            _prevY = y;
            break;
        case Touch::TOUCH_RELEASE:
            _prevX = 0;
            _prevY = 0;
            break;
        case Touch::TOUCH_MOVE: {
            int deltaX = x - _prevX;
            int deltaY = y - _prevY;
            _prevX = x;
            _prevY = y;
            const Radians pitch = -Degrees(deltaY * 0.5f);
            const Radians yaw = Degrees(deltaX * 0.5f);
            _camera.rotate(yaw, pitch);
            break;
        }
    };
}

//----------------------------------------------------------------------------
void
BillboardSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_W: _moveFlags |= kMoveForward; break;
            case Keyboard::KEY_S: _moveFlags |= kMoveBackward; break;
            case Keyboard::KEY_A: _moveFlags |= kMoveLeft; break;
            case Keyboard::KEY_D: _moveFlags |= kMoveRight; break;

            case Keyboard::KEY_Q: _moveFlags |= kMoveDown; break;
            case Keyboard::KEY_E: _moveFlags |= kMoveUp; break;
            case Keyboard::KEY_PG_UP: _camera.rotate(Radians(), 45_deg); break;
            case Keyboard::KEY_PG_DOWN: _camera.rotate(Radians(), -45_deg); break;

            case Keyboard::KEY_ONE:
            case Keyboard::KEY_SPACE: break;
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
BillboardSample::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) {
    switch (evt) {
        case Mouse::MOUSE_WHEEL: _camera.moveForward(wheelDelta * kMoveSpeed / 4.0f); return true;
        default: break;
    }
    return false;
}

//----------------------------------------------------------------------------
void
BillboardSample::loadGround() {
    // Just a basic plane for this sample
    auto mesh = Mesh::createQuad(-(kGroundWidth / 2.0f), -(kGroundHeight / 2.0f), kGroundWidth, kGroundHeight);
    NodePtr node = Node::create();
    _ground = Model::create(mesh);

    node->setDrawable(_ground);
    _scene->addNode(node);
    node->rotateX(Degrees(90));
    const Result<EffectPtr> effect =
        Effect::createFromFile("res/shaders/textured.vert", "res/shaders/textured.frag", "TEXTURE_REPEAT");
    if (!effect)
        return;  // Logged; the ground stays without a material.
    auto material = Material::create(effect->get());
    material->getStateBlock()->setDepthTest(true);
    material->getStateBlock()->setBlend(false);
    Texture::Sampler* sampler = material->getParameter("u_diffuseTexture")->setValue("res/png/dirt.png", true);
    sampler->setFilterMode(Texture::LINEAR_MIPMAP_LINEAR, Texture::LINEAR);
    material->getParameter("u_textureRepeat")->setValue(Vector2(kGroundRepeatTexture, kGroundRepeatTexture));
    material->setParameterAutoBinding("u_worldViewProjectionMatrix", RenderState::WORLD_VIEW_PROJECTION_MATRIX);
    _ground->setMaterial(material);
}

//----------------------------------------------------------------------------
void
BillboardSample::loadBillboards() {
    auto mesh =
        Mesh::createQuad(-(kBillboardWidth / 2.0f), -(kBillboardHeight / 2.0f), kBillboardWidth, kBillboardHeight);
    mesh->setBoundingSphere(BoundingSphere(Vector3::zero(), kBillboardHeight));

    const Result<EffectPtr> effect =
        Effect::createFromFile("res/shaders/textured.vert", "res/shaders/textured.frag", "TEXTURE_DISCARD_ALPHA");
    if (!effect)
        return;  // Logged; there are no billboards.

    // Create the model and node and bind the material
    for (size_t i = 0; i < kBillboardCount; i++) {
        NodePtr node = Node::create();
        _billboards.push_back(node);

        ModelPtr model = Model::create(mesh);

        node->setDrawable(model);
        _scene->addNode(node);

        auto material = Material::create(effect->get());
        material->getStateBlock()->setDepthTest(true);
        material->getStateBlock()->setBlend(false);
        material->getParameter("u_diffuseTexture")->setValue("res/png/grass.png", true);
        material->setParameterAutoBinding("u_worldViewProjectionMatrix", RenderState::WORLD_VIEW_PROJECTION_MATRIX);
        model->setMaterial(material);

        // Randomly position within the domain
        float tx = random0To1() * kGroundWidth - (kGroundWidth / 2.0f);
        float tz = random0To1() * kGroundHeight - (kGroundHeight / 2.0f);
        node->translate(tx, (kBillboardHeight / 2.0f), tz);
    }
}

//----------------------------------------------------------------------------
void
BillboardSample::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) {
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

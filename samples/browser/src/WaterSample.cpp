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
#include "WaterSample.h"

#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Water", WaterSample, 13);
#endif

// Camera movement consts
static constexpr float kMouseSpeed = 0.125f;
static constexpr float kMass = 1.8f;
static constexpr float kFriction = 0.9f;
static constexpr float kSpeed = 5.5f;
static constexpr unsigned int kBufferSize = 512;
static constexpr float kWaterOffset = 0.55f;

//----------------------------------------------------------------------------
WaterSample::WaterSample()
    : _font(nullptr)
    , _scene(nullptr)
    , _cameraNode(nullptr)
    , _reflectCameraNode(nullptr)
    , _waterHeight(0.f)
    , _inputMask(0u)
    , _prevX(0)
    , _prevY(0)
    , _refractBuffer(nullptr)
    , _reflectBuffer(nullptr)
    , _showBuffers(false)
    , _gamepad(nullptr) {}

//----------------------------------------------------------------------------
void
WaterSample::initialize() {
    // Create the font for drawing the framerate.
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    // Load the scene file
    _scene = required(Scene::load("res/common/water/watersample.scene.yaml"), "its scene");
    _scene->setAmbientColor(0.3f, 0.3f, 0.3f);
    _waterHeight = _scene->findNode("Water")->getTranslationY();

    // Set up a first person style camera
    const Vector3 camStartPosition(0.f, 10.f, -30.f);
    _cameraNode = Node::create("cameraNode");
    _cameraNode->setTranslation(camStartPosition);

    NodePtr camPitchNode = Node::create();
    Matrix m = Matrix::createLookAt(_cameraNode->getTranslation(), Vector3::zero(), Vector3::unitY());
    camPitchNode->rotate(m);
    _cameraNode->addChild(camPitchNode);
    _scene->addNode(_cameraNode);
    auto camera = Camera::createPerspective(45_deg, Game::getInstance()->getAspectRatio(), 0.1f, 150.f);
    camPitchNode->setCamera(camera);
    _scene->setActiveCamera(camera);

    // Add a second camera do draw the reflections
    _reflectCameraNode = Node::create("reflectCamNode");
    _reflectCameraNode->setTranslation(camStartPosition.x, -camStartPosition.y, camStartPosition.z);
    camPitchNode = Node::create();
    m = Matrix::createLookAt(_reflectCameraNode->getTranslation(), Vector3::zero(), Vector3::unitY());
    camPitchNode->rotate(m);
    _reflectCameraNode->addChild(camPitchNode);
    auto reflectCamera = Camera::createPerspective(45_deg, Game::getInstance()->getAspectRatio(), 0.1f, 150.f);
    camPitchNode->setCamera(reflectCamera);

    // Render buffer and preview for refraction
    _refractBuffer = FrameBuffer::create("refractBuffer", kBufferSize, kBufferSize);
    auto refractDepthTarget =
        DepthStencilTarget::create("refractDepth", DepthStencilTarget::DEPTH, kBufferSize, kBufferSize);
    _refractBuffer->setDepthStencilTarget(refractDepthTarget);
    _refractBatch = SpriteBatch::create(_refractBuffer->getRenderTarget()->getTexturePtr());

    // Render buffer and preview for reflection
    _reflectBuffer = FrameBuffer::create("reflectBuffer", kBufferSize, kBufferSize);
    auto reflectDepthTarget =
        DepthStencilTarget::create("reflectDepth", DepthStencilTarget::DEPTH, kBufferSize, kBufferSize);
    _reflectBuffer->setDepthStencilTarget(reflectDepthTarget);
    _reflectBatch = SpriteBatch::create(_reflectBuffer->getRenderTarget()->getTexturePtr());

    // Add a node to provide light direction
    NodePtr lightNode = Node::create("lightNode");
    lightNode->rotateX(-Degrees(90));
    _scene->addNode(lightNode);

    // Bind material properties
    Material* groundMaterial = _scene->findNode("Ground")->getDrawableAs<Model>()->getMaterial();
    groundMaterial->getParameter("u_clipPlane")->bindValue(this, &WaterSample::getClipPlane);
    groundMaterial->getParameter("u_directionalLightDirection[0]")
        ->bindValue(lightNode.get(), &Node::getForwardVectorView);
    auto waterMaterial = _scene->findNode("Water")->getDrawableAs<Model>()->getMaterial();
    auto refractSampler = Texture::Sampler::create(_refractBuffer->getRenderTarget()->getTexturePtr());
    waterMaterial->getParameter("u_refractionTexture")->setSampler(refractSampler);
    auto reflectSampler = Texture::Sampler::create(_reflectBuffer->getRenderTarget()->getTexturePtr());
    waterMaterial->getParameter("u_reflectionTexture")->setSampler(reflectSampler);
    waterMaterial->getParameter("u_worldViewProjectionReflectionMatrix")
        ->bindValue(this, &WaterSample::getReflectionMatrix);
    waterMaterial->getParameter("u_time")->bindValue(this, &WaterSample::getTime);

    setMouseCaptured(true);

    setMultiTouch(true);
    _gamepad = getGamepad(0);
    if (_gamepad && _gamepad->isVirtual())
        VirtualGamepad::getForm(_gamepad)->setEnabled(true);
}

//----------------------------------------------------------------------------
void
WaterSample::finalize() {
    setMouseCaptured(false);
    _reflectBatch.reset();
    _refractBatch.reset();
    _reflectBuffer.reset();
    _refractBuffer.reset();
    _reflectCameraNode.reset();
    _cameraNode.reset();
    _scene.reset();
    _font.reset();
}

//----------------------------------------------------------------------------
void
WaterSample::update(float elapsedTime) {
    Vector2 axis;
    const float minVal = 0.1f;
    if (_gamepad && _gamepad->getJoystickCount())
        _gamepad->getJoystickValues(0, &axis);

    // Move the camera by applying a force
    Vector3 force;
    if ((_inputMask & MOVE_FORWARD) || axis.y > minVal)
        force += _cameraNode->getFirstChild()->getForwardVectorWorld();
    if (_inputMask & MOVE_BACKWARD || axis.y < -minVal)
        force -= _cameraNode->getFirstChild()->getForwardVectorWorld();
    if (_inputMask & MOVE_LEFT || axis.x < -minVal)
        force += _cameraNode->getRightVectorWorld();
    if (_inputMask & MOVE_RIGHT || axis.x > minVal)
        force -= _cameraNode->getRightVectorWorld();
    if (force.lengthSquared() > 1.f)
        force.normalize();

    _cameraAcceleration += force / kMass;
    _cameraAcceleration *= kFriction;
    if (_cameraAcceleration.lengthSquared() < 0.01f)
        _cameraAcceleration = Vector3::zero();
    _cameraNode->translate(_cameraAcceleration * kSpeed * (elapsedTime / 1000.f));

    // Make sure the reflection camera follows
    Vector3 position = _cameraNode->getTranslation();
    position.y = -position.y + _waterHeight * 2.f;
    _reflectCameraNode->setTranslation(position);
}

//----------------------------------------------------------------------------
void
WaterSample::render(float elapsedTime) {
    const Vector4 clearColour(0.84f, 0.89f, 1.f, 1.f);

    // Update the refract buffer
    FrameBufferPtr defaultBuffer = _refractBuffer->bind();
    Rectangle defaultViewport = getViewport();
    setViewport(Rectangle(kBufferSize, kBufferSize));
    _clipPlane.y = -1.f;
    _clipPlane.w = _waterHeight + kWaterOffset;
    clear(CLEAR_COLOR_DEPTH, clearColour, 1.0f, 0);
    _scene->visit(this, &WaterSample::drawScene, false);

    // Switch plane direction and camera, and update reflection buffer
    _reflectBuffer->bind();
    _clipPlane.y = 1.f;
    _clipPlane.w = -_waterHeight + kWaterOffset;
    const CameraPtr defaultCamera = _scene->getActiveCameraPtr();
    _scene->setActiveCamera(_reflectCameraNode->getFirstChild()->getCameraPtr());

    // Store the mvp matrix here as it is only valid when reflect camera is active
    m_worldViewProjectionReflection = _scene->findNode("Water")->getWorldViewProjectionMatrix();
    clear(CLEAR_COLOR_DEPTH, clearColour, 1.0f, 0);
    _scene->visit(this, &WaterSample::drawScene, false);

    // Draw the final scene
    defaultBuffer->bind();
    setViewport(defaultViewport);
    _clipPlane = Vector4::zero();
    _scene->setActiveCamera(defaultCamera);
    clear(CLEAR_COLOR_DEPTH, clearColour, 1.0f, 0);
    _scene->visit(this, &WaterSample::drawScene, true);

    // Draw preview if enabled
    if (_showBuffers) {
        _refractBatch->start();
        _refractBatch->draw(Vector3(0.f, 4.f, 0.f), Rectangle(kBufferSize, kBufferSize), Vector2(426.f, 240.f));
        _refractBatch->finish();
        _reflectBatch->start();
        _reflectBatch->draw(Vector3(430.f, 4.f, 0.f), Rectangle(kBufferSize, kBufferSize), Vector2(426.f, 240.f));
        _reflectBatch->finish();
    }

    // Draw the gamepad
    _gamepad->draw();

    drawFrameRate(_font, Vector4(0, 0.5f, 1, 1), 5, 1, getFrameRate());
}

//----------------------------------------------------------------------------
void
WaterSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    switch (evt) {
        case Touch::TOUCH_PRESS:
            if (x < 75 && y < 50) {
                // Toggle buffer preview if the user touches the top left corner
                _showBuffers = !_showBuffers;
            }
            _prevX = x;
            _prevY = y;
            break;
        case Touch::TOUCH_RELEASE:
            _prevX = x;
            _prevY = y;
            break;
        case Touch::TOUCH_MOVE: {
            int deltaX = x - _prevX;
            int deltaY = y - _prevY;
            _prevX = x;
            _prevY = y;

            const Radians xMovement = Degrees(deltaX * 0.25f);
            const Radians yMovement = Degrees(-deltaY * 0.25f);
            _cameraNode->rotateY(-xMovement);
            _cameraNode->getFirstChild()->rotateX(yMovement);
            _reflectCameraNode->rotateY(-xMovement);
            _reflectCameraNode->getFirstChild()->rotateX(-yMovement);
        } break;
    };
}

//----------------------------------------------------------------------------
void
WaterSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_SPACE: _showBuffers = !_showBuffers; break;
            case Keyboard::KEY_W:
            case Keyboard::KEY_UP_ARROW: _inputMask |= MOVE_FORWARD; break;
            case Keyboard::KEY_S:
            case Keyboard::KEY_DOWN_ARROW: _inputMask |= MOVE_BACKWARD; break;
            case Keyboard::KEY_A:
            case Keyboard::KEY_LEFT_ARROW: _inputMask |= MOVE_LEFT; break;
            case Keyboard::KEY_D:
            case Keyboard::KEY_RIGHT_ARROW: _inputMask |= MOVE_RIGHT; break;
            default: break;
        }
    } else if (evt == Keyboard::KEY_RELEASE) {
        switch (key) {
            case Keyboard::KEY_W:
            case Keyboard::KEY_UP_ARROW: _inputMask &= ~MOVE_FORWARD; break;
            case Keyboard::KEY_S:
            case Keyboard::KEY_DOWN_ARROW: _inputMask &= ~MOVE_BACKWARD; break;
            case Keyboard::KEY_A:
            case Keyboard::KEY_LEFT_ARROW: _inputMask &= ~MOVE_LEFT; break;
            case Keyboard::KEY_D:
            case Keyboard::KEY_RIGHT_ARROW: _inputMask &= ~MOVE_RIGHT; break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
bool
WaterSample::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) {
    switch (evt) {
        case Mouse::MOUSE_MOVE: {
            const Radians xMovement = Degrees(-x * kMouseSpeed);
            const Radians yMovement = Degrees(-y * kMouseSpeed);
            _cameraNode->rotateY(xMovement);
            _cameraNode->getFirstChild()->rotateX(yMovement);
            _reflectCameraNode->rotateY(xMovement);
            _reflectCameraNode->getFirstChild()->rotateX(-yMovement);
        }
            return true;
        case Mouse::MOUSE_PRESS_LEFT_BUTTON: _inputMask |= MOVE_FORWARD; return true;
        case Mouse::MOUSE_RELEASE_LEFT_BUTTON: _inputMask &= ~MOVE_FORWARD; return true;
        case Mouse::MOUSE_PRESS_RIGHT_BUTTON: _inputMask |= MOVE_BACKWARD; return true;
        case Mouse::MOUSE_RELEASE_RIGHT_BUTTON: _inputMask &= ~MOVE_BACKWARD; return true;
        default: return false;
    }
}

//----------------------------------------------------------------------------
void
WaterSample::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) {
    switch (evt) {
        case Gamepad::CONNECTED_EVENT:
        case Gamepad::DISCONNECTED_EVENT:
            _gamepad = getGamepad(0);
            if (_gamepad && _gamepad->isVirtual())
                VirtualGamepad::getForm(_gamepad)->setEnabled(true);
            break;
    }
}

//----------------------------------------------------------------------------
bool
WaterSample::drawScene(Node* node, bool drawWater) {
    const std::string& id = node->getId();
    if (!drawWater && id == "Water")
        return true;

    Drawable* drawable = node->getDrawable();
    if (drawable)
        drawable->draw();
    return true;
}

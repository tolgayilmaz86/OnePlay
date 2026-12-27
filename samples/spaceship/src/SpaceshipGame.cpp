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
#include "SpaceshipGame.h"

#include <oneplay/utils/Profiler.h>

// Declare our game instance
SpaceshipGame game;

// Collision constants
static constexpr float kRoofHeight = 11.6f;
static constexpr float kFloorHeight = 0.6f;
static constexpr float kMapLength = 1000.0f;
static constexpr int kCameraRangeFront = -1;
static constexpr int kCameraRangeBack = 8;

// Mass of the space ship
static constexpr float kMass = 50.0f;

// Gravity constant (earth's gravity is ~9.8m/s/s)//;x'
static constexpr float kGravity = 9.8f;

// Force applied due to gravity (F = mg)
static constexpr float kGravitationalForce = kMass * kGravity;

// Normal force used in friction computations (Fn = -mg)
static constexpr float kForceNormal = -kGravitationalForce;

// Friction between floor and spaceship (Ff = u * Fn)
static constexpr float kFloorFriction = 0.4f * kForceNormal;

// Friction between roof and spaceship (Ff = u * Fn)
static constexpr float kRoofFriction = 0.035f * kForceNormal;

// Distance from space ship (screen-space) after which force is no longer applied to the ship
static constexpr float kTouchDistanceMax = 400.0f;

// Amount to scale screen-space push/force vector by
static constexpr float kForceScale = 4.0f;

// Constant for the maximum force that can be applied to the ship
static constexpr float kForceMax = kTouchDistanceMax * kForceScale;

// Maximum velocity (+/-)
static constexpr float kVelocityMax = 75.0f;

// Maximum ship tilt (degrees)
static constexpr float kShipTiltMax = 45.0f;

// Maximum ship rotation (degrees) at full throttle
static constexpr float kShipRotateSpeedMax = 500.0f;

// Multiplier for engine glow effect (based on throttle)
static constexpr float kEnginePower = 2.5f;

// Multiplier for sound pitch (based on throttle)
static constexpr float kSoundPitchScale = 2.0f;

// Lighting constants
static const Vector3 AMBIENT_LIGHT_COLOR(0.2f, 0.2f, 0.2f);
static constexpr float kSpecular = 20.0f;

//----------------------------------------------------------------------------
SpaceshipGame::SpaceshipGame()
    : _scene(nullptr)
    , _cameraNode(nullptr)
    , _shipGroupNode(nullptr)
    , _shipNode(nullptr)
    , _propulsionNode(nullptr)
    , _glowNode(nullptr)
    , _stateBlock(nullptr)
    , _throttle(0)
    , _shipTilt(0)
    , _finished(true)
    , _finishedTime(0)
    , _pushing(false)
    , _time(0)
    , _glowDiffuseParameter(nullptr)
    , _shipSpecularParameter(nullptr)
    , _spaceshipSound(NULL) {}

//----------------------------------------------------------------------------
SpaceshipGame::~SpaceshipGame() {}

//----------------------------------------------------------------------------
void
SpaceshipGame::initialize() noexcept {
    // TODO: Not working on iOS
    // Display the gameplay splash screen for at least 1 second.

    ScreenDisplayer screenDisplayer;
    screenDisplayer.run(
        [this]() noexcept {
            drawSplash();
        },
        std::chrono::milliseconds(1000));

    // Create our render state block that will be reused across all materials
    _stateBlock = RenderState::StateBlock::create();
    _stateBlock->setDepthTest(true);
    _stateBlock->setCullFace(true);
    _stateBlock->setBlend(true);
    _stateBlock->setBlendSrc(RenderState::BLEND_SRC_ALPHA);
    _stateBlock->setBlendDst(RenderState::BLEND_ONE_MINUS_SRC_ALPHA);

    {
        // Profiler("scene_load");
        //  Load our scene from file
        _scene = required(Scene::load("res/spaceship.gpb"), "its scene");
    }

    // Update the aspect ratio for our scene's camera to match the current device resolution
    _scene->getActiveCamera()->setAspectRatio(getAspectRatio());

    // Initialize scene data
    initializeSpaceship();
    initializeEnvironment();

    // Create a background music audio track.
    // The game plays without any sound that does not load.
    _backgroundMusic = AudioSource::create("res/background.ogg", true).value_or(nullptr);
    if (_backgroundMusic)
        _backgroundMusic->setLooped(true);

    // Create font
    _font = required(Font::create("res/airstrip.gpb"), "its font");

    // Store camera node
    _cameraNode = _scene->findNode("camera1");

    // Store initial ship and camera positions
    _initialShipPos = _shipGroupNode->getTranslation();
    _initialShipRot = _shipGroupNode->getRotation();
    _initialCameraPos = _cameraNode->getTranslation();
}

//----------------------------------------------------------------------------
void
SpaceshipGame::initializeSpaceship() {
    Material* material;

    _shipGroupNode = _scene->findNode("gSpaceShip");

    // Setup spaceship model
    // Part 0
    _shipNode = _scene->findNode("pSpaceShip");
    material = _shipNode->getDrawableAs<Model>()->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                                              "SPECULAR;DIRECTIONAL_LIGHT_COUNT 1", 0);
    material->getParameter("u_diffuseColor")->setValue(Vector4(0.53544f, 0.53544f, 0.53544f, 1.0f));
    initializeMaterial(material, true, true);
    // Part 1
    material = _shipNode->getDrawableAs<Model>()->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                                              "SPECULAR;DIRECTIONAL_LIGHT_COUNT 1", 1);
    material->getParameter("u_diffuseColor")->setValue(Vector4(0.8f, 0.8f, 0.8f, 1.0f));
    _shipSpecularParameter = material->getParameter("u_specularExponent");
    initializeMaterial(material, true, true);
    // Part 2
    material = _shipNode->getDrawableAs<Model>()->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                                              "SPECULAR;DIRECTIONAL_LIGHT_COUNT 1", 2);
    material->getParameter("u_diffuseColor")->setValue(Vector4(0.280584f, 0.5584863f, 0.6928f, 1.0f));
    initializeMaterial(material, true, true);

    // Setup spaceship propulsion model
    _propulsionNode = _scene->findNode("pPropulsion");
    material = _propulsionNode->getDrawableAs<Model>()->setMaterial(
        "res/shaders/colored.vert", "res/shaders/colored.frag", "SPECULAR;DIRECTIONAL_LIGHT_COUNT 1");
    material->getParameter("u_diffuseColor")->setValue(Vector4(0.8f, 0.8f, 0.8f, 1.0f));
    initializeMaterial(material, true, true);

    // Glow effect node
    _glowNode = _scene->findNode("pGlow");
    material = _glowNode->getDrawableAs<Model>()->setMaterial("res/shaders/textured.vert", "res/shaders/textured.frag",
                                                              "MODULATE_COLOR");
    material->getParameter("u_diffuseTexture")->setValue("res/propulsion_glow.png", true);
    _glowDiffuseParameter = material->getParameter("u_modulateColor");
    initializeMaterial(material, false, false);

    // Setup the sound
    _spaceshipSound = AudioSource::create("res/spaceship.wav").value_or(nullptr);
    if (_spaceshipSound) {
        _spaceshipSound->setLooped(true);
    }
}

//----------------------------------------------------------------------------
void
SpaceshipGame::initializeEnvironment() {
    Material* material;
    std::vector<Node*> nodes;

    // Setup ground model
    _scene->findNodes("pGround", nodes, {.exactMatch = false});
    for (size_t i = 0, count = nodes.size(); i < count; ++i) {
        Node* pGround = nodes[i];
        material = pGround->getDrawableAs<Model>()->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                                                "SPECULAR;DIRECTIONAL_LIGHT_COUNT 1");
        material->getParameter("u_diffuseColor")->setValue(Vector4(0.280584f, 0.5584863f, 0.6928f, 1.0f));
        initializeMaterial(material, true, true);
    }

    // Setup roof model
    nodes.clear();
    _scene->findNodes("pRoof", nodes, {.exactMatch = false});
    for (size_t i = 0, count = nodes.size(); i < count; ++i) {
        Node* pRoof = nodes[i];
        material = pRoof->getDrawableAs<Model>()->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                                              "SPECULAR;DIRECTIONAL_LIGHT_COUNT 1");
        material->getParameter("u_diffuseColor")->setValue(Vector4(0.280584f, 0.5584863f, 0.6928f, 1.0f));
        initializeMaterial(material, true, true);
    }

    // Setup background model
    nodes.clear();
    Node* pBackground = _scene->findNode("pBackground");
    material = pBackground->getDrawableAs<Model>()->setMaterial(
        "res/shaders/textured.vert", "res/shaders/textured.frag", "DIRECTIONAL_LIGHT_COUNT 1");
    material->getParameter("u_diffuseTexture")->setValue("res/background.png", true);
    initializeMaterial(material, true, false);
}

//----------------------------------------------------------------------------
void
SpaceshipGame::initializeMaterial(Material* material, bool lighting, bool specular) {
    // Set the common render state block for the material
    material->setStateBlock(_stateBlock);

    // Bind the WorldViewProjection matrix
    material->setParameterAutoBinding("u_worldViewProjectionMatrix", RenderState::WORLD_VIEW_PROJECTION_MATRIX);

    if (lighting) {
        // Apply lighting material parameters
        material->setParameterAutoBinding("u_inverseTransposeWorldViewMatrix",
                                          RenderState::INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX);
        material->getParameter("u_ambientColor")->setValue(AMBIENT_LIGHT_COLOR);

        Node* lightNode = _scene->findNode("directionalLight1");
        Vector3 lightDirection = lightNode->getForwardVector();
        lightDirection.normalize();
        if (lightNode) {
            material->getParameter("u_directionalLightColor[0]")->setValue(lightNode->getLight()->getColor());
            material->getParameter("u_directionalLightDirection[0]")->setValue(lightDirection);
        }

        if (specular) {
            // Apply specular lighting parameters
            material->getParameter("u_specularExponent")->setValue(kSpecular);
            material->setParameterAutoBinding("u_worldViewMatrix", RenderState::WORLD_VIEW_MATRIX);
            material->setParameterAutoBinding("u_cameraPosition", RenderState::CAMERA_WORLD_POSITION);
        }
    }
}

//----------------------------------------------------------------------------
void
SpaceshipGame::finalize() noexcept {
    // Release the sounds before the engine shuts its audio system down.
    _backgroundMusic.reset();
    _spaceshipSound.reset();
    _font.reset();
    _stateBlock.reset();
    _scene.reset();
}

//----------------------------------------------------------------------------
void
SpaceshipGame::update(float elapsedTime) noexcept {
    // Calculate elapsed time in seconds
    float t = elapsedTime / 1000.0f;

    if (!_finished) {
        _time += t;

        // Play the background music track
        if (_backgroundMusic->getState() != AudioSource::PLAYING)
            _backgroundMusic->play();
    } else {
        // Stop the background music track
        if (_backgroundMusic->getState() == AudioSource::PLAYING ||
            _backgroundMusic->getState() == AudioSource::PAUSED) {
            _backgroundMusic->stop();
            _throttle = 0.0f;
        }
    }

    // Set initial force due to gravity
    _force.set(0, -kGravitationalForce);

    // While we are pushing/touching the screen, apply a push force vector based on the distance
    // from the touch point to the center of the space ship.
    if (_pushing) {
        // Get the center point of the space ship in screen coordinates
        Vector3 shipCenterScreen;
        _scene->getActiveCamera()->project(getViewport(), _shipGroupNode->getBoundingSphere().center,
                                           &shipCenterScreen.x, &shipCenterScreen.y);

        // Compute a screen-space vector between the center point of the ship and the touch point.
        // We will use this vector to apply a "pushing" force to the space ship, similar to what
        // happens when you hold a magnet close to an object with opposite polarity.
        Vector2 pushForce((shipCenterScreen.x - _pushPoint.x), -(shipCenterScreen.y - _pushPoint.y));

        // Transform the vector so that a smaller magnitude emits a larger force and applying the
        // maximum touch distance.
        float distance = (std::max)(kTouchDistanceMax - pushForce.length(), 0.0f);
        pushForce.normalize();
        pushForce.scale(distance * kForceScale);
        _force.add(pushForce);

        // Compute a throttle value based on our force vector, minus gravity
        Vector2 throttleVector(_force.x, _force.y + kGravitationalForce);
        _throttle += throttleVector.length() / kForceMax * t;
    } else {
        // Gradually decrease the throttle
        if (_throttle > 0.0f) {
            _throttle *= 1.0f - t;
        }
    }

    // Clamp the throttle
    _throttle = std::clamp(_throttle, 0.0f, 1.0f);

    // Update acceleration (a = F/m)
    _acceleration.set(_force.x / kMass, _force.y / kMass);

    // Update velocity (v1 = v0 + at)
    _velocity.x += _acceleration.x * t;
    _velocity.y += _acceleration.y * t;

    // Clamp velocity to its maximum range
    _velocity.x = std::clamp(_velocity.x, -kVelocityMax, kVelocityMax);
    _velocity.y = std::clamp(_velocity.y, -kVelocityMax, kVelocityMax);

    // Move the spaceship based on its current velocity (x1 = x0 + vt)
    _shipGroupNode->translate(_velocity.x * t, _velocity.y * t, 0);

    // Check for collisions
    handleCollisions(t);

    // Update camera
    updateCamera();

    // Reset ship rotation
    _shipGroupNode->setRotation(_initialShipRot);

    // Apply ship tilt
    if (_force.x != 0 && fabs(_velocity.x) > 0.1f) {
        // Compute an angle based on the dot product between the force vector and the Y axis
        Vector2 fn;
        _force.normalize(&fn);
        float angle = radToDeg(acos(Vector2::dot(Vector2(0, 1), fn)));
        if (_force.x > 0)
            angle = -angle;
        angle *= _throttle * t;
        _shipTilt += angle;
        _shipTilt = _shipTilt < -kShipTiltMax ? -kShipTiltMax : (_shipTilt > kShipTiltMax ? kShipTiltMax : _shipTilt);
    } else {
        // Interpolate tilt back towards zero when no force is applied
        _shipTilt = (_shipTilt + ((0 - _shipTilt) * t * 2.0f));
    }
    _shipGroupNode->rotateZ(Degrees(_shipTilt));

    if (_throttle > kEpsilon) {
        // Apply ship spin
        _shipNode->rotateY(Degrees(kShipRotateSpeedMax * t * _throttle));

        // Play sound effect
        if (_spaceshipSound->getState() != AudioSource::PLAYING)
            _spaceshipSound->play();

        // Set the pitch based on the throttle
        _spaceshipSound->setPitch(_throttle * kSoundPitchScale);
    } else {
        // Stop sound effect
        _spaceshipSound->stop();
    }

    // Modify ship glow effect based on the throttle
    _glowDiffuseParameter->setValue(Vector4(1, 1, 1, _throttle * kEnginePower));
    _shipSpecularParameter->setValue(kSpecular - ((kSpecular - 2.0f) * _throttle));
}

//----------------------------------------------------------------------------
void
SpaceshipGame::handleCollisions(float t) {
    float friction = 0.0f;

    // Use the ship's bounding sphere for roof collisions
    const BoundingSphere& shipBounds = _shipNode->getBoundingSphere();

    // Compute a bounding box for floor collisions
    BoundingBox propulsionBounds = _propulsionNode->getDrawableAs<Model>()->getMesh()->getBoundingBox();
    propulsionBounds.transform(_propulsionNode->getWorldMatrix());

    if (propulsionBounds.min.y <= kFloorHeight) {
        // Floor collision
        friction = kFloorFriction;
        _shipGroupNode->translateY(kFloorHeight - propulsionBounds.min.y);
        if (_velocity.y < 0.0f) {
            // Cancel vertical velocity
            _velocity.y = 0.0f;
        }
    } else if ((shipBounds.center.y + shipBounds.radius) >= kRoofHeight) {
        // Roof collision
        friction = kRoofFriction;
        _shipGroupNode->translateY(kRoofHeight - (shipBounds.center.y + shipBounds.radius));
        if (_velocity.y >= 0.0f) {
            // Cancel vertical velocity
            _velocity.y = 0.0f;
        }
    }

    // Apply friction to velocity
    if (friction != 0.0f) {
        if (_velocity.x > 0) {
            _velocity.x = (std::max)(_velocity.x + friction * t, 0.0f);
        } else if (_velocity.x < 0) {
            _velocity.x = (std::min)(_velocity.x - friction * t, 0.0f);
        }
        _hitSomething = true;
    }

    // Keep the ship within the playable area of the map
    const Vector3& shipPos = _shipGroupNode->getTranslation();
    if (shipPos.x < _initialShipPos.x) {
        _shipGroupNode->translateX(_initialShipPos.x - shipPos.x);
        _velocity.x = 0.0f;
    } else if (shipPos.x > (_initialShipPos.x + kMapLength)) {
        if (!_finished) {
            // Passed the finish line
            _finished = true;
            _finishedTime = getAbsoluteTime();
            _pushing = false;
        }
    }
}

//----------------------------------------------------------------------------
void
SpaceshipGame::updateCamera() {
    if (_finished)
        return;

    // Keep the camera focused on the ship
    const Vector3& cameraPos = _cameraNode->getTranslation();
    const Vector3& shipPos = _shipGroupNode->getTranslation();
    float diff = cameraPos.x - shipPos.x;
    if (diff > kCameraRangeBack) {
        _cameraNode->translateX(-(diff - kCameraRangeBack));
    } else if (diff < -kCameraRangeFront) {
        _cameraNode->translateX(-(diff + kCameraRangeFront));
    }
}

//----------------------------------------------------------------------------
void
SpaceshipGame::resetGame() {
    _time = 0;
    _finished = false;
    _velocity.set(0, 0);
    _shipGroupNode->setTranslation(_initialShipPos);
    _cameraNode->setTranslation(_initialCameraPos);
    _hitSomething = false;
}

//----------------------------------------------------------------------------
void
SpaceshipGame::render(float elapsedTime) noexcept {
    clear(CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);

    // Visit scene nodes for opaque drawing
    _scene->visit(this, &SpaceshipGame::drawScene, (void*)0);

    // Visit scene nodes for transparent drawing
    _scene->visit(this, &SpaceshipGame::drawScene, (void*)1);

    // Draw game text (yellow)
    drawText();
}

//----------------------------------------------------------------------------
void
SpaceshipGame::drawSplash() {
    clear(CLEAR_COLOR_DEPTH, Vector4(0, 0, 0, 1), 1.0f, 0);
    const auto batch = SpriteBatch::create("res/logo_powered_white.png");
    batch->start();
    batch->draw(this->getWidth() * 0.5f, this->getHeight() * 0.5f, 0.0f, 512.0f, 512.0f, 0.0f, 1.0f, 1.0f, 0.0f,
                Vector4::one(), true);
    batch->finish();
}

//----------------------------------------------------------------------------
bool
SpaceshipGame::drawScene(Node* node, void* cookie) {
    Drawable* drawable = node->getDrawable();
    if (drawable) {
        // Transparent nodes must be drawn last (stage 1)
        bool isTransparent = (node == _glowNode);

        // Skip transparent objects for stage 0
        if ((!isTransparent && (int*)cookie == 0) || (isTransparent && (int*)cookie == (int*)1))
            drawable->draw();
    }

    return true;
}

//----------------------------------------------------------------------------
void
SpaceshipGame::drawText() {
    _font->start();
    char text[1024];
    sprintf(text, "%dsec.", (int)_time);
    _font->drawText(text, getWidth() - 120, 10, Vector4(1, 1, 0, 1), _font->getSize());
    if (_finished) {
        _font->drawText("Click to Play Again", getWidth() / 2 - 175, getHeight() / 2 - 40, Vector4::one(),
                        _font->getSize());
    }
    _font->finish();
}

//----------------------------------------------------------------------------
void
SpaceshipGame::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_ESCAPE: exit(); break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
void
SpaceshipGame::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
    switch (evt) {
        case Touch::TOUCH_PRESS:
            if (_finished && (getAbsoluteTime() - _finishedTime) > 1000L) {
                resetGame();
            }
            // A press also steers, like a move.
            [[fallthrough]];
        case Touch::TOUCH_MOVE:
            if (!_finished) {
                _pushing = true;
                _pushPoint.set(x, y);
            }
            break;

        case Touch::TOUCH_RELEASE: _pushing = false; break;
    }
}

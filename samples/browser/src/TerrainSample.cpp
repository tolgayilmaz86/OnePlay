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
#include "TerrainSample.h"

#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Terrain", TerrainSample, 12);
#endif

struct TerrainHitFilter : public PhysicsController::HitFilter {
    explicit TerrainHitFilter(Terrain* terrain) {
        terrainObject = getCollisionObject(*terrain->getNode());
    }

    bool filter(PhysicsCollisionObject* object) noexcept {
        // Filter out all objects but the terrain
        return (object != terrainObject);
    }

    PhysicsCollisionObject* terrainObject;
};

//----------------------------------------------------------------------------
/** Loads a node from a bundle and gives its model the shapes material, or returns nullptr. */
static NodePtr
loadShape(const std::string& bundlePath, const std::string& id) {
    const Result<BundlePtr> bundle = Bundle::create(bundlePath);
    if (!bundle)
        return nullptr;
    const Result<NodePtr> node = (*bundle)->loadNode(id);
    if (!node)
        return nullptr;
    (*node)->getDrawableAs<Model>()->setMaterial("res/common/terrain/shapes.material.yaml#" + id, 0);
    return *node;
}

//----------------------------------------------------------------------------
TerrainSample::TerrainSample()
    : _font(nullptr)
    , _scene(nullptr)
    , _terrain(nullptr)
    , _sky(nullptr)
    , _form(nullptr)
    , _formVisible(true)
    , _wireframe(false)
    , _debugPhysics(false)
    , _snapToGround(true)
    , _vsync(true)
    , _mode(MODE_LOOK)
    , _sphere(nullptr)
    , _box(nullptr)
    , _directionalLight(nullptr) {}

//----------------------------------------------------------------------------
TerrainSample::~TerrainSample() {
    _box.reset();
    _sphere.reset();
    _form.reset();
    _font.reset();
    _scene.reset();
}

//----------------------------------------------------------------------------
void
TerrainSample::initialize() {
    // Load scene
    _scene = required(Scene::load("res/common/terrain/sample.scene.yaml"), "its scene");
    _terrain = _scene->findNode("terrain")->getDrawableAs<Terrain>();
    _sky = _scene->findNode("sky");
    _sky->setTag("lighting", "none");

    // Load the shapes that clicks drop onto the terrain. Without them (the error is logged), clicks do nothing.
    _sphere = loadShape("res/common/sphere.gpb", "sphere");
    _box = loadShape("res/common/box.gpb", "box");

    // Load font
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    // Setup form
    _form = required(Form::create("res/common/terrain/terrain.form.yaml"), "its form");
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("plusButton"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("minusButton"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<CheckBox>("wireframe"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<CheckBox>("patches"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<CheckBox>("physics"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<CheckBox>("lod"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<CheckBox>("culling"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<CheckBox>("snapToGround"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("dropSphere"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("dropBox"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("clearAll"), *this));
    Control* main = _form->getControl("main");
    _formSize.set(main->getWidth(), main->getHeight());

    // Fly the scene's camera with the keyboard and touch.
    enableFreeCamera(_scene->getActiveCamera()->getNode());
    setFreeCameraSpeed(20, 80);

    _directionalLight = _scene->findNode("directionalLight")->getLight();
}

//----------------------------------------------------------------------------
void
TerrainSample::finalize() {
    _font.reset();
    _scene.reset();
    _form.reset();
    _sphere.reset();
    _box.reset();
}

//----------------------------------------------------------------------------
void
TerrainSample::update(float elapsedTime) {
    Node* camera = _scene->getActiveCamera()->getNode();

    if (_snapToGround) {
        // Get current camera location in world coords
        Vector3 pos = camera->getTranslationWorld();

        // Query the height of our terrain at this location
        float height = _terrain->getHeight(pos.x, pos.z);

        // Snap our camera to the ground
        camera->setTranslationY(height + 10);
    }

    // Keep the sky centered around the viewer
    _sky->setTranslationX(camera->getTranslationX());
    _sky->setTranslationZ(camera->getTranslationZ());

    // Prune dropped physics shapes that fall off the terrain
    for (auto itr = _shapes.begin(); itr != _shapes.end();) {
        NodePtr shape = *itr;
        if (shape->getTranslation().y < 0) {
            _scene->removeNode(shape.get());
            std::list<NodePtr>::iterator oldItr = itr;
            ++itr;
            _shapes.erase(oldItr);
        } else {
            ++itr;
        }
    }
}

//----------------------------------------------------------------------------
void
TerrainSample::render(float elapsedTime) {
    clear(Game::CLEAR_COLOR_DEPTH, 0, 0, 0, 1, 1, 0);

    // Draw scene
    _scene->visit(this, &TerrainSample::drawScene);

    // Debug draw
    if (_debugPhysics)
        Game::getInstance()->getModule<PhysicsController>()->drawDebug(
            _scene->getActiveCamera()->getViewProjectionMatrix());

    // Draw form
    _form->draw();

    // Draw text
    char buffer[1024];
    sprintf(buffer, "FPS: %d", getFrameRate());
    _font->start();
    _font->drawText(buffer, 65, 18, Vector4::one(), 30);

    _font->finish();
}

//----------------------------------------------------------------------------
bool
TerrainSample::drawScene(Node* node) {
    Camera* camera = _scene->getActiveCamera();
    Drawable* drawable = node->getDrawable();
    if (drawableCast<Model>(drawable)) {
        if (!node->getBoundingSphere().intersects(camera->getFrustum()))
            return true;
    }
    if (drawable) {
        bool wireframe = (node == _sky) ? false : _wireframe;
        drawable->draw(wireframe);
    }

    return true;
}

//----------------------------------------------------------------------------
void
TerrainSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    // Process keyboard shortcuts for options
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_ONE: {
                CheckBox* cb = _form->getControl<CheckBox>("wireframe");
                cb->setChecked(!cb->isChecked());
            } break;
            case Keyboard::KEY_TWO: {
                CheckBox* cb = _form->getControl<CheckBox>("patches");
                cb->setChecked(!cb->isChecked());
            } break;
            case Keyboard::KEY_THREE: {
                CheckBox* cb = _form->getControl<CheckBox>("physics");
                cb->setChecked(!cb->isChecked());
            } break;
            case Keyboard::KEY_FOUR: {
                CheckBox* cb = _form->getControl<CheckBox>("lod");
                cb->setChecked(!cb->isChecked());
            } break;
            case Keyboard::KEY_FIVE: {
                CheckBox* cb = _form->getControl<CheckBox>("culling");
                cb->setChecked(!cb->isChecked());
            } break;
            case Keyboard::KEY_SIX: {
                CheckBox* cb = _form->getControl<CheckBox>("snapToGround");
                cb->setChecked(!cb->isChecked());
            } break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
void
TerrainSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    if (evt == Touch::TOUCH_PRESS) {
        // If the FPS region is touched, toggle vsync (if platform supports it)
        if (x >= 65 && x < 300 && y >= 18 && y <= 48) {
            _vsync = !_vsync;
            setVsync(_vsync);
        } else if (_mode != MODE_LOOK) {
            // Ray sample
            Ray pickRay;
            _scene->getActiveCamera()->pickRay(Rectangle(0, 0, getWidth(), getHeight()), x, y, &pickRay);

            TerrainHitFilter hitFilter(_terrain);
            const auto hitResult =
                Game::getInstance()->getModule<PhysicsController>()->rayTest(pickRay, 1000000, &hitFilter);
            if (hitResult && hitResult->object == getCollisionObject(*_terrain->getNode())) {
                NodePtr clone = nullptr;
                PhysicsCollisionShape::Definition rbShape;

                switch (_mode) {
                    case MODE_DROP_SPHERE: {
                        clone = _sphere ? _sphere->clone() : nullptr;
                        rbShape = PhysicsCollisionShape::sphere();
                    } break;

                    case MODE_DROP_BOX: {
                        clone = _box ? _box->clone() : nullptr;
                        rbShape = PhysicsCollisionShape::box();
                    } break;
                    default: break;
                }

                if (clone) {
                    clone->setScale(10, 10, 10);
                    clone->setTranslation(hitResult->point.x, hitResult->point.y + 50, hitResult->point.z);
                    PhysicsRigidBody::Parameters rbParams(1);
                    setCollisionObject(*clone, PhysicsCollisionObject::RIGID_BODY, rbShape, &rbParams);
                    _scene->addNode(clone);

                    _shapes.push_back(clone);

                    _mode = MODE_LOOK;
                    setMessage(kEmptyString);
                }
            }
        }
    }
}

//----------------------------------------------------------------------------
bool
TerrainSample::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) {
    return false;
}

//----------------------------------------------------------------------------
void
TerrainSample::controlEvent(Control* control, Control::Event evt) noexcept {
    if (control->getId() == "plusButton") {
        control->setVisible(false);
        _form->getControl("minusButton")->setVisible(true);
        _form->getControl("settings")->setVisible(true);
        _form->getControl("physicsSettings")->setVisible(true);
        _form->getControl("main")->setSize(_formSize.x, _formSize.y);
        _formVisible = true;
    } else if (control->getId() == "minusButton") {
        control->setVisible(false);
        _form->getControl("plusButton")->setVisible(true);
        _form->getControl("settings")->setVisible(false);
        _form->getControl("physicsSettings")->setVisible(false);
        _form->getControl("main")->setSize(50, 50);
        _formVisible = false;
    } else if (control->getId() == "wireframe") {
        _wireframe = checkedCast<CheckBox>(control)->isChecked();
    } else if (control->getId() == "patches") {
        _terrain->setFlag(Terrain::DEBUG_PATCHES, checkedCast<CheckBox>(control)->isChecked());
    } else if (control->getId() == "physics") {
        _debugPhysics = checkedCast<CheckBox>(control)->isChecked();
    } else if (control->getId() == "lod") {
        _terrain->setFlag(Terrain::LEVEL_OF_DETAIL, checkedCast<CheckBox>(control)->isChecked());
    } else if (control->getId() == "snapToGround") {
        _snapToGround = checkedCast<CheckBox>(control)->isChecked();
        if (_snapToGround)
            setFreeCameraSpeed(20, 80);
        else
            setFreeCameraSpeed(200, 800);
    } else if (control->getId() == "dropSphere") {
        if (_mode == MODE_DROP_SPHERE) {
            _mode = MODE_LOOK;
            setMessage(kEmptyString);
        } else {
            _mode = MODE_DROP_SPHERE;
            setMessage("Click on the terrain to drop a sphere.");
        }
    } else if (control->getId() == "dropBox") {
        if (_mode == MODE_DROP_BOX) {
            _mode = MODE_LOOK;
            setMessage(kEmptyString);
        } else {
            _mode = MODE_DROP_BOX;
            setMessage("Click on the terrain to drop a box.");
        }
    } else if (control->getId() == "clearAll") {
        for (auto itr = _shapes.begin(); itr != _shapes.end(); ++itr)
            _scene->removeNode(itr->get());
        _shapes.clear();
    }
}

//----------------------------------------------------------------------------
void
TerrainSample::setMessage(const std::string& message) {
    Label* label = _form->getControl<Label>("message");
    label->setText(message);
    _form->getControl("messageBox")->setVisible(!message.empty() ? true : false);
}

//----------------------------------------------------------------------------
Vector3
TerrainSample::getLightDirection0() const {
    return _directionalLight->getNode()->getForwardVectorView();
}

//----------------------------------------------------------------------------
Vector3
TerrainSample::getLightColor0() const noexcept {
    return _directionalLight->getColor();
}

//----------------------------------------------------------------------------
bool
TerrainSample::resolveAutoBinding(const std::string& autoBinding, Node* node, MaterialParameter* parameter) noexcept {
    if (autoBinding == "LIGHT_DIRECTION_0") {
        parameter->bindValue(this, &TerrainSample::getLightDirection0);
        return true;
    } else if (autoBinding == "LIGHT_COLOR_0") {
        parameter->bindValue(this, &TerrainSample::getLightColor0);
        return true;
    }

    return false;
}

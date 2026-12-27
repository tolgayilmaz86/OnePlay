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
#include "PhysicsCollisionObjectSample.h"

#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Physics", "Collision 3D", PhysicsCollisionObjectSample, 1);
#endif

//----------------------------------------------------------------------------
PhysicsCollisionObjectSample::PhysicsCollisionObjectSample()
    : _font(nullptr)
    , _scene(nullptr)
    , _lightNode(nullptr)
    , _form(nullptr)
    , _objectType(SPHERE)
    , _throw(true)
    , _drawDebug(0)
    , _wireFrame(false) {
    const std::string paths[] = {"res/common/physics.physics.yaml#ball", "res/common/physics.physics.yaml#box",
                                 "res/common/physics.physics.yaml#capsule", "res/common/physics.physics.yaml#duck"};
    _collisionObjectPaths.assign(paths, paths + 4);
    const std::string nodeIds[] = {"sphere", "box", "capsule", "duck"};
    _nodeIds.assign(nodeIds, nodeIds + 4);
    const std::string nodeNames[] = {"Sphere", "Box", "Capsule", "Duck"};
    _nodeNames.assign(nodeNames, nodeNames + 4);
    Vector4 colors[] = {Vector4(1, 0, 0, 1), Vector4(0.1f, 0.6f, 0.1f, 1), Vector4(0, 0, 1, 1), Vector4(1, 1, 0, 1)};
    _colors.assign(colors, colors + 4);
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::initialize() {
    // Create the font for drawing the framerate.
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    _scene = required(Scene::load("res/common/physics.scene.yaml"), "its scene");
    // Use the aspect ratio of the display instead of the aspect ratio defined in the scene file.
    _scene->getActiveCamera()->setAspectRatio(getAspectRatio());
    _lightNode = _scene->findNode("directionalLight");
    _scene->visit(this, &PhysicsCollisionObjectSample::bindLights);

    _form = required(Form::create("res/common/physics.form.yaml"), "its form");
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl<Button>("wireframeButton"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl<Button>("drawDebugButton"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl<Button>("throwButton"), *this));
    Button* shapeButton = _form->getControl<Button>("shapeButton");
    _connections.push_back(listen<Control::Event::Click>(*shapeButton, *this));
    shapeButton->setTextColor(_colors[_objectType]);
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::finalize() {
    _font.reset();
    _scene.reset();
    _form.reset();
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::update(float elapsedTime) {}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::render(float elapsedTime) {
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0);

    // Visit all the nodes in the scene, drawing the models/mesh.
    _scene->visit(this, &PhysicsCollisionObjectSample::drawScene);

    if (_drawDebug == 1) {
        // Draw the physics debug information.
        Game::getInstance()->getModule<PhysicsController>()->drawDebug(
            _scene->getActiveCamera()->getViewProjectionMatrix());
    }

    drawFrameRate(_font, Vector4(0, 0.5f, 1, 1), 5, 1, getFrameRate());

    _form->draw();
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    switch (evt) {
        case Touch::TOUCH_PRESS:
            if (x < 75 && y < 50) {
                // Toggle Vsync if the user touches the top left corner.
                setVsync(!isVsync());
            } else {
                // Fire a physics object into the scene.
                Ray ray;
                Camera* camera = _scene->getActiveCamera();
                camera->pickRay(getViewport(), x, y, &ray);
                fireProjectile(ray);
            }
            break;
        case Touch::TOUCH_RELEASE: break;
        case Touch::TOUCH_MOVE: break;
    };
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_B:
            case Keyboard::KEY_CAPITAL_B: incrementDebugDraw(); break;
            case Keyboard::KEY_M:
            case Keyboard::KEY_CAPITAL_M: toggleWireframe(); break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
bool
PhysicsCollisionObjectSample::drawScene(Node* node) {
    Drawable* drawable = node->getDrawable();
    if (drawable)
        drawable->draw(_wireFrame);
    return true;
}

//----------------------------------------------------------------------------
bool
PhysicsCollisionObjectSample::bindLights(Node* node) {
    Model* model = node->getDrawableAs<Model>();
    if (model) {
        Material* material = model->getMaterial();
        if (material) {
            MaterialParameter* ambientColorParam = material->getParameter("u_ambientColor");
            if (ambientColorParam) {
                ambientColorParam->setValue(_scene->getAmbientColor());
            }

            if (_lightNode && _lightNode->getLight()) {
                MaterialParameter* lightDirectionParam = material->getParameter("u_directionalLightDirection[0]");
                MaterialParameter* lightColorParam = material->getParameter("u_directionalLightColor[0]");
                if (lightDirectionParam) {
                    lightDirectionParam->bindValue(_lightNode, &Node::getForwardVectorView);
                }
                if (lightColorParam) {
                    lightColorParam->setValue(_lightNode->getLight()->getColor());
                }
            }
        }
    }
    return true;
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::fireProjectile(const Ray& ray) {
    NodePtr clone = _scene->findNode(_nodeIds[_objectType])->clone();
    clone->setRotation(Quaternion::identity());
    if (_throw) {
        clone->setTranslation(ray.getOrigin());
    } else {
        // Find the position where the pick ray intersects with the floor.
        if (const std::optional<float> distance = ray.intersects(Plane(0, 1, 0, -0.5f))) {
            Vector3 position((ray.getDirection() * *distance) + ray.getOrigin());
            position.y += 8.0f;
            clone->setTranslation(position);
        }
    }
    // It is important to set the transform before attaching the collision object because this rigid
    // body is not kinematic. Once the non-kinematic rigid body is attached, you should only move
    // the object using forces.
    PhysicsCollisionObject* collisionObject = setCollisionObject(*clone, _collisionObjectPaths[_objectType]);
    _scene->addNode(clone);
    if (auto* rigidBody = checkedCast<PhysicsRigidBody>(collisionObject); _throw && rigidBody) {
        Vector3 impulse(ray.getDirection());
        impulse.normalize();
        impulse.scale(50.0f * rigidBody->getMass());
        rigidBody->applyImpulse(impulse);
    }
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::incrementDebugDraw() {
    _drawDebug = (_drawDebug + 1) % 2;
    _form->getControl<Button>("drawDebugButton")->setText(_drawDebug == 0 ? "Normal" : "Debug");
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::toggleWireframe() {
    _wireFrame = !_wireFrame;
    _form->getControl<Button>("wireframeButton")->setText(_wireFrame ? "Wireframe" : "Solid");
}

//----------------------------------------------------------------------------
void
PhysicsCollisionObjectSample::controlEvent(Control* control, Control::Event evt) noexcept {
    Button* button = checkedCast<Button>(control);

    if (button->getId() == "wireframeButton") {
        toggleWireframe();
    } else if (button->getId() == "drawDebugButton") {
        incrementDebugDraw();
    } else if (button->getId() == "throwButton") {
        _throw = !_throw;
        button->setText(_throw ? "Throw" : "Drop");
    } else if (button->getId() == "shapeButton") {
        if (_objectType == SPHERE)
            _objectType = BOX;
        else if (_objectType == BOX)
            _objectType = CAPSULE;
        else if (_objectType == CAPSULE)
            _objectType = DUCK;
        else
            _objectType = SPHERE;

        button->setText(_nodeNames[_objectType]);
        button->setTextColor(_colors[_objectType]);
    }
}

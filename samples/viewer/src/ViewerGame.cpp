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
#include "ViewerGame.h"

#include <oneplay/graphics/Light.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/graphics/Ray.h>
#include <oneplay/math/MathUtil.h>
#include <oneplay/renderer/Camera.h>
#include <oneplay/renderer/Material.h>
#include <oneplay/renderer/MaterialParameter.h>
#include <oneplay/renderer/VertexFormat.h>

using namespace OnePlay;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;
using namespace OnePlay::Literals;

// The game instance the platform runs.
ViewerGame game;

namespace {

    // How far a mouse or finger movement of one pixel turns a block or the camera, in radians.
    constexpr float kTurnPerPixel = 0.01f;

    // How far one wheel step turns a block, in radians, or zooms the camera.
    constexpr float kTurnPerWheelStep = kPiOver4 / 3.0f;
    constexpr float kZoomPerWheelStep = 1.0f;

    constexpr float kMinDistance = 4.0f;
    constexpr float kMaxDistance = 40.0f;
    constexpr float kMaxPitch = 1.5f;

    // The picked block's color is mixed this far towards white.
    constexpr float kHighlight = 0.45f;

    //----------------------------------------------------------------------------
    /** Creates a mesh of a cube one unit wide, centered on the origin, with normals. */
    std::shared_ptr<Mesh> createCubeMesh() noexcept {
        constexpr float a = 0.5f;
        // Position and normal of each face's four corners.
        const float vertices[] = {
            -a, -a, a,  0,  0,  1,  a,  -a, a,  0,  0,  1,  -a, a,  a,  0,  0,  1,  a,  a,  a,  0,  0,  1,
            -a, a,  a,  0,  1,  0,  a,  a,  a,  0,  1,  0,  -a, a,  -a, 0,  1,  0,  a,  a,  -a, 0,  1,  0,
            -a, a,  -a, 0,  0,  -1, a,  a,  -a, 0,  0,  -1, -a, -a, -a, 0,  0,  -1, a,  -a, -a, 0,  0,  -1,
            -a, -a, -a, 0,  -1, 0,  a,  -a, -a, 0,  -1, 0,  -a, -a, a,  0,  -1, 0,  a,  -a, a,  0,  -1, 0,
            a,  -a, a,  1,  0,  0,  a,  -a, -a, 1,  0,  0,  a,  a,  a,  1,  0,  0,  a,  a,  -a, 1,  0,  0,
            -a, -a, -a, -1, 0,  0,  -a, -a, a,  -1, 0,  0,  -a, a,  -a, -1, 0,  0,  -a, a,  a,  -1, 0,  0,
        };
        const std::uint16_t indices[] = {0,  1,  2,  2,  1,  3,  4,  5,  6,  6,  5,  7,  8,  9,  10, 10, 9,  11,
                                         12, 13, 14, 14, 13, 15, 16, 17, 18, 18, 17, 19, 20, 21, 22, 22, 21, 23};
        constexpr unsigned int kVertexCount = 24;

        const VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::POSITION, 3),
                                                  VertexFormat::Element(VertexFormat::NORMAL, 3)};
        auto mesh = Mesh::createMesh(VertexFormat(elements), kVertexCount, false);
        if (!mesh)
            return nullptr;

        mesh->setVertexData(vertices);
        mesh->addPart(Mesh::TRIANGLES, indices);
        mesh->setBoundingBox(BoundingBox(Vector3(-a, -a, -a), Vector3(a, a, a)));
        return mesh;
    }

    //----------------------------------------------------------------------------
    /** Where a ray meets a plane, if it does in front of the ray's origin. */
    std::optional<Vector3> intersectPlane(const Ray& ray, const Vector3& planePoint,
                                          const Vector3& planeNormal) noexcept {
        const float facing = planeNormal.dot(ray.getDirection());
        if (std::fabs(facing) < 1e-6f)
            return std::nullopt;

        const float distance = planeNormal.dot(planePoint - ray.getOrigin()) / facing;
        if (distance < 0.0f)
            return std::nullopt;
        return ray.getOrigin() + ray.getDirection() * distance;
    }

}  // namespace

//----------------------------------------------------------------------------
void
ViewerGame::initialize() noexcept {
    _scene = Scene::create();
    _cubeMesh = createCubeMesh();

    auto camera = Camera::createPerspective(45_deg, getAspectRatio(), 0.5f, 100.0f);
    _cameraNode = _scene->addNode("camera");
    _cameraNode->setCamera(camera);
    _scene->setActiveCamera(camera);
    updateCamera();

    _lightNode = _scene->addNode("light");
    _lightNode->setLight(Light::createDirectional(0.85f, 0.85f, 0.8f));
    _lightNode->rotateY(22.5_deg);
    _lightNode->rotateX(Radians(-kPiOver4 * 1.3f));

    // The floor is a flat block the user cannot pick.
    auto floor = _scene->addNode("floor");
    floor->setDrawable(createBlockModel(Vector4(0.35f, 0.38f, 0.42f, 1.0f)));
    floor->setScale(14.0f, 0.2f, 14.0f);
    floor->setTranslation(0.0f, -0.1f, 0.0f);

    addBlock("red", Vector3(1.5f, 1.5f, 1.5f), Vector4(0.85f, 0.25f, 0.2f, 1.0f), Vector3(-3.5f, 0.75f, 0.0f));
    addBlock("green", Vector3(1.0f, 2.5f, 1.0f), Vector4(0.3f, 0.7f, 0.3f, 1.0f), Vector3(-1.0f, 1.25f, -2.0f));
    addBlock("blue", Vector3(2.5f, 0.8f, 1.2f), Vector4(0.25f, 0.45f, 0.85f, 1.0f), Vector3(1.8f, 0.4f, 0.5f));
    addBlock("yellow", Vector3(1.0f, 1.0f, 1.0f), Vector4(0.9f, 0.8f, 0.2f, 1.0f), Vector3(4.0f, 0.5f, -2.5f));
    addBlock("purple", Vector3(0.8f, 0.8f, 3.0f), Vector4(0.6f, 0.35f, 0.75f, 1.0f), Vector3(0.0f, 0.4f, 3.0f));
}

//----------------------------------------------------------------------------
void
ViewerGame::finalize() noexcept {
    _selected = nullptr;
    _blocks.clear();
    _lightNode.reset();
    _cameraNode.reset();
    _scene.reset();
    _cubeMesh.reset();
}

//----------------------------------------------------------------------------
void
ViewerGame::update(float elapsedTime) noexcept {}

//----------------------------------------------------------------------------
void
ViewerGame::render(float elapsedTime) noexcept {
    clear(CLEAR_COLOR_DEPTH, Vector4(0.12f, 0.13f, 0.16f, 1.0f), 1.0f, 0);
    _scene->visit(this, &ViewerGame::drawNode);
}

//----------------------------------------------------------------------------
bool
ViewerGame::drawNode(Node* node) noexcept {
    if (Drawable* drawable = node->getDrawable())
        std::ignore = drawable->draw();
    return true;
}

//----------------------------------------------------------------------------
void
ViewerGame::resizeEvent(unsigned int width, unsigned int height) noexcept {
    if (_scene && _scene->getActiveCamera())
        _scene->getActiveCamera()->setAspectRatio(getAspectRatio());
}

//----------------------------------------------------------------------------
void
ViewerGame::addBlock(const std::string& id, const Vector3& size, const Vector4& color,
                     const Vector3& position) noexcept {
    NodePtr node = _scene->addNode(id);
    node->setDrawable(createBlockModel(color));
    node->setScale(size);
    node->setTranslation(position);
    _blocks.push_back({node, color, position});
}

//----------------------------------------------------------------------------
ModelPtr
ViewerGame::createBlockModel(const Vector4& color) noexcept {
    ModelPtr model = Model::create(_cubeMesh);
    Material* material = model->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                            "LIGHTING;DIRECTIONAL_LIGHT_COUNT 1");
    material->setParameterAutoBinding("u_worldViewProjectionMatrix", "WORLD_VIEW_PROJECTION_MATRIX");
    material->setParameterAutoBinding("u_inverseTransposeWorldViewMatrix", "INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX");
    material->getParameter("u_ambientColor")->setValue(Vector3(0.25f, 0.25f, 0.28f));
    material->getParameter("u_diffuseColor")->setValue(color);
    material->getParameter("u_directionalLightColor[0]")->setValue(_lightNode->getLight()->getColor());
    material->getParameter("u_directionalLightDirection[0]")->bindValue(_lightNode.get(), &Node::getForwardVectorView);
    material->getStateBlock()->setCullFace(true);
    material->getStateBlock()->setDepthTest(true);
    material->getStateBlock()->setDepthWrite(true);
    return model;
}

//----------------------------------------------------------------------------
void
ViewerGame::updateCamera() noexcept {
    Quaternion yaw;
    Quaternion pitch;
    Quaternion::createFromAxisAngle(Vector3::unitY(), Radians(_yaw), &yaw);
    Quaternion::createFromAxisAngle(Vector3::unitX(), Radians(_pitch), &pitch);
    const Quaternion rotation = yaw * pitch;
    _cameraNode->setRotation(rotation);

    // The camera looks along its -Z axis, so it sits on its +Z axis from the origin.
    Vector3 position(0.0f, 0.0f, _distance);
    Matrix::createRotation(rotation).transformPoint(&position);
    _cameraNode->setTranslation(position);
}

//----------------------------------------------------------------------------
Ray
ViewerGame::pickRay(int x, int y) const noexcept {
    Ray ray;
    _scene->getActiveCamera()->pickRay(getViewport(), static_cast<float>(x), static_cast<float>(y), &ray);
    return ray;
}

//----------------------------------------------------------------------------
void
ViewerGame::pick(int x, int y) noexcept {
    const Ray ray = pickRay(x, y);
    Vector3 hitPoint;
    Node* node = _scene->pick(ray, &hitPoint);

    auto block = std::ranges::find_if(_blocks, [node](const Block& b) {
        return b.node.get() == node;
    });
    Block* picked = block != _blocks.end() ? &*block : nullptr;

    if (picked != _selected) {
        highlight(_selected, false);
        highlight(picked, true);
        _selected = picked;
    }
    if (!_selected)
        return;

    // Drag on the plane through the picked point that faces the camera.
    _dragging = true;
    _dragPlanePoint = hitPoint;
    _dragPlaneNormal = -ray.getDirection();
    _dragOffset = _selected->node->getTranslation() - hitPoint;
}

//----------------------------------------------------------------------------
void
ViewerGame::drag(int x, int y) noexcept {
    if (!_dragging || !_selected)
        return;

    if (const auto point = intersectPlane(pickRay(x, y), _dragPlanePoint, _dragPlaneNormal))
        _selected->node->setTranslation(*point + _dragOffset);
}

//----------------------------------------------------------------------------
void
ViewerGame::highlight(Block* block, bool on) noexcept {
    if (!block)
        return;

    const Vector4& color = block->color;
    const Vector4 shown = on ? color + (Vector4::one() - color) * kHighlight : color;
    Model* model = block->node->getDrawableAs<Model>();
    model->getMaterial()->getParameter("u_diffuseColor")->setValue(Vector4(shown.x, shown.y, shown.z, 1.0f));
}

//----------------------------------------------------------------------------
void
ViewerGame::turnSelected(const Vector3& axis, Radians angle) noexcept {
    Quaternion turn;
    Quaternion::createFromAxisAngle(axis, angle, &turn);
    // Turning about a world axis: apply the turn after the block's own rotation.
    _selected->node->setRotation(turn * _selected->node->getRotation());
}

//----------------------------------------------------------------------------
void
ViewerGame::reset() noexcept {
    highlight(_selected, false);
    _selected = nullptr;
    _dragging = false;
    for (Block& block : _blocks) {
        block.node->setTranslation(block.startPosition);
        block.node->setRotation(Quaternion::identity());
    }
    _yaw = 0.0f;
    _pitch = -0.45f;
    _distance = 14.0f;
    updateCamera();
}

//----------------------------------------------------------------------------
void
ViewerGame::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    if (evt != Keyboard::KEY_PRESS)
        return;

    if (key == Keyboard::KEY_ESCAPE)
        exit();
    else if (key == Keyboard::KEY_R || key == Keyboard::KEY_CAPITAL_R)
        reset();
}

//----------------------------------------------------------------------------
void
ViewerGame::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
    // The left mouse button arrives here as touch events too.
    if (contactIndex != 0)
        return;

    switch (evt) {
        case Touch::TOUCH_PRESS: pick(x, y); break;
        case Touch::TOUCH_MOVE: drag(x, y); break;
        case Touch::TOUCH_RELEASE: _dragging = false; break;
        default: break;
    }
}

//----------------------------------------------------------------------------
bool
ViewerGame::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
    switch (evt) {
        case Mouse::MOUSE_PRESS_RIGHT_BUTTON:
            _turning = true;
            _lastX = x;
            _lastY = y;
            return true;

        case Mouse::MOUSE_RELEASE_RIGHT_BUTTON: _turning = false; return true;

        case Mouse::MOUSE_MOVE: {
            if (!_turning)
                return false;  // A left-button drag goes on as a touch move.

            const float dx = static_cast<float>(x - _lastX) * kTurnPerPixel;
            const float dy = static_cast<float>(y - _lastY) * kTurnPerPixel;
            _lastX = x;
            _lastY = y;
            if (_selected) {
                turnSelected(Vector3::unitY(), Radians(dx));
                turnSelected(_cameraNode->getRightVectorWorld(), Radians(dy));
            } else {
                _yaw -= dx;
                _pitch = std::clamp(_pitch - dy, -kMaxPitch, kMaxPitch);
                updateCamera();
            }
            return true;
        }

        case Mouse::MOUSE_WHEEL:
            if (_selected) {
                turnSelected(Vector3::unitY(), Radians(static_cast<float>(wheelDelta) * kTurnPerWheelStep));
            } else {
                _distance = std::clamp(_distance - static_cast<float>(wheelDelta) * kZoomPerWheelStep, kMinDistance,
                                       kMaxDistance);
                updateCamera();
            }
            return true;

        default: return false;
    }
}

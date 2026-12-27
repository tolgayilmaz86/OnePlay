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
#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>
#include <oneplay/renderer/Camera.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(Camera);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

// Camera dirty bits
static constexpr auto kCameraDirtyView = 1;
static constexpr auto kCameraDirtyProj = 2;
static constexpr auto kCameraDirtyViewProj = 4;
static constexpr auto kCameraDirtyInvView = 8;
static constexpr auto kCameraDirtyInvViewProj = 16;
static constexpr auto kCameraDirtyBounds = 32;
static constexpr auto kCameraDirtyAll = (kCameraDirtyView | kCameraDirtyProj | kCameraDirtyViewProj |
                                         kCameraDirtyInvView | kCameraDirtyInvViewProj | kCameraDirtyBounds);

// Other misc camera bits
static constexpr auto kCameraCustomProjection = 64;

namespace OnePlay::Renderer {

    //----------------------------------------------------------------------------
    Camera::Camera(Core::FactoryKey<Camera> /*key*/, Radians fieldOfView, float aspectRatio, float nearPlane,
                   float farPlane) noexcept
        : _projectionData(Perspective{fieldOfView})
        , _aspectRatio(aspectRatio)
        , _nearPlane(nearPlane)
        , _farPlane(farPlane)
        , _bits(kCameraDirtyAll) {}

    //----------------------------------------------------------------------------
    Camera::Camera(Core::FactoryKey<Camera> /*key*/, float zoomX, float zoomY, float aspectRatio, float nearPlane,
                   float farPlane) noexcept
        : _projectionData(Orthographic{zoomX, zoomY})
        , _aspectRatio(aspectRatio)
        , _nearPlane(nearPlane)
        , _farPlane(farPlane)
        , _bits(kCameraDirtyAll) {}

    //----------------------------------------------------------------------------
    Camera::~Camera() = default;

    //----------------------------------------------------------------------------
    CameraPtr Camera::createPerspective(Radians fieldOfView, float aspectRatio, float nearPlane,
                                        float farPlane) noexcept {
        return std::make_shared<Camera>(Core::FactoryKey<Camera>{}, fieldOfView, aspectRatio, nearPlane, farPlane);
    }

    //----------------------------------------------------------------------------
    CameraPtr Camera::createOrthographic(float zoomX, float zoomY, float aspectRatio, float nearPlane,
                                         float farPlane) noexcept {
        return std::make_shared<Camera>(Core::FactoryKey<Camera>{}, zoomX, zoomY, aspectRatio, nearPlane, farPlane);
    }

    //----------------------------------------------------------------------------
    CameraPtr Camera::create(Properties* properties) noexcept {
        if (!properties) {
            Log::Error("A camera needs its properties.");
            return nullptr;
        }

        // Read camera type
        std::string typeStr;
        if (properties->exists("type"))
            typeStr = properties->getString("type");
        Camera::Type type;
        if (typeStr == "PERSPECTIVE") {
            type = Camera::PERSPECTIVE;
        } else if (typeStr == "ORTHOGRAPHIC") {
            type = Camera::ORTHOGRAPHIC;
        } else {
            Log::Error("Invalid 'type' parameter for camera definition.");
            return nullptr;
        }

        // Read common parameters
        const float aspectRatio = properties->get<float>("aspectRatio").value_or(Game::getInstance()->getAspectRatio());
        const float nearPlane = properties->get<float>("nearPlane").value_or(0.2f);
        const float farPlane = properties->get<float>("farPlane").value_or(100.0f);

        CameraPtr camera = nullptr;

        switch (type) {
            case Camera::PERSPECTIVE:
                // The field of view is in degrees in scene files; 60 degrees if it is not given.
                camera = createPerspective(Degrees(properties->get<float>("fieldOfView").value_or(60.0f)), aspectRatio,
                                           nearPlane, farPlane);
                break;

            case Camera::ORTHOGRAPHIC:
                // If zoomX and zoomY are not specified, use screen width/height
                camera = createOrthographic(
                    properties->get<float>("zoomX").value_or(static_cast<float>(Game::getInstance()->getWidth())),
                    properties->get<float>("zoomY").value_or(static_cast<float>(Game::getInstance()->getHeight())),
                    aspectRatio, nearPlane, farPlane);
                break;
        }

        return camera;
    }

    //----------------------------------------------------------------------------
    Radians Camera::getFieldOfView() const noexcept {
        assert(getCameraType() == Camera::PERSPECTIVE);

        return std::get<Perspective>(_projectionData).fieldOfView;
    }

    //----------------------------------------------------------------------------
    void Camera::setFieldOfView(Radians fieldOfView) noexcept {
        assert(getCameraType() == Camera::PERSPECTIVE);

        std::get<Perspective>(_projectionData).fieldOfView = fieldOfView;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;
        cameraChanged();
    }

    //----------------------------------------------------------------------------
    float Camera::getZoomX() const noexcept {
        assert(getCameraType() == Camera::ORTHOGRAPHIC);

        return std::get<Orthographic>(_projectionData).zoomX;
    }

    //----------------------------------------------------------------------------
    void Camera::setZoomX(float zoomX) noexcept {
        assert(getCameraType() == Camera::ORTHOGRAPHIC);

        std::get<Orthographic>(_projectionData).zoomX = zoomX;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;
        cameraChanged();
    }

    //----------------------------------------------------------------------------
    float Camera::getZoomY() const noexcept {
        assert(getCameraType() == Camera::ORTHOGRAPHIC);

        return std::get<Orthographic>(_projectionData).zoomY;
    }

    //----------------------------------------------------------------------------
    void Camera::setZoomY(float zoomY) noexcept {
        assert(getCameraType() == Camera::ORTHOGRAPHIC);

        std::get<Orthographic>(_projectionData).zoomY = zoomY;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;
        cameraChanged();
    }

    //----------------------------------------------------------------------------
    void Camera::setAspectRatio(float aspectRatio) noexcept {
        _aspectRatio = aspectRatio;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;
        cameraChanged();
    }

    //----------------------------------------------------------------------------
    void Camera::setNearPlane(float nearPlane) noexcept {
        _nearPlane = nearPlane;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;
        cameraChanged();
    }

    //----------------------------------------------------------------------------
    void Camera::setFarPlane(float farPlane) noexcept {
        _farPlane = farPlane;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;
        cameraChanged();
    }

    //----------------------------------------------------------------------------
    void Camera::setNode(Node* node) noexcept {
        if (_node != node) {
            // Connect the new node.
            _node = node;
            if (_node)
                _nodeChanged = _node->onChanged.connect<&Camera::transformChanged>(*this);
            else
                _nodeChanged.disconnect();

            _bits |= kCameraDirtyView | kCameraDirtyViewProj | kCameraDirtyInvView | kCameraDirtyInvViewProj |
                     kCameraDirtyBounds;
            cameraChanged();
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Camera::getViewMatrix() const noexcept {
        if (_bits & kCameraDirtyView) {
            if (_node) {
                // The view matrix is the inverse of our transform matrix.
                std::ignore = _node->getWorldMatrix().invert(&_view);
            } else {
                _view.setIdentity();
            }

            _bits &= ~kCameraDirtyView;
        }

        return _view;
    }

    //----------------------------------------------------------------------------
    const Matrix& Camera::getInverseViewMatrix() const noexcept {
        if (_bits & kCameraDirtyInvView) {
            std::ignore = getViewMatrix().invert(&_inverseView);

            _bits &= ~kCameraDirtyInvView;
        }

        return _inverseView;
    }

    //----------------------------------------------------------------------------
    const Matrix& Camera::getProjectionMatrix() const noexcept {
        if (!(_bits & kCameraCustomProjection) && (_bits & kCameraDirtyProj)) {
            if (const auto* perspective = std::get_if<Perspective>(&_projectionData)) {
                _projection = Matrix::createPerspective(perspective->fieldOfView, _aspectRatio, _nearPlane, _farPlane);
            } else {
                // Create an ortho projection with the origin at the bottom left of the viewport, +X to the right and +Y
                // up.
                const auto& orthographic = std::get<Orthographic>(_projectionData);
                _projection = Matrix::createOrthographic(orthographic.zoomX, orthographic.zoomY, _nearPlane, _farPlane);
            }

            _bits &= ~kCameraDirtyProj;
        }

        return _projection;
    }

    //----------------------------------------------------------------------------
    void Camera::setProjectionMatrix(const Matrix& matrix) noexcept {
        _projection = matrix;
        _bits |= kCameraCustomProjection;
        _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;

        cameraChanged();
    }

    //----------------------------------------------------------------------------
    void Camera::resetProjectionMatrix() noexcept {
        if (_bits & kCameraCustomProjection) {
            _bits &= ~kCameraCustomProjection;
            _bits |= kCameraDirtyProj | kCameraDirtyViewProj | kCameraDirtyInvViewProj | kCameraDirtyBounds;

            cameraChanged();
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Camera::getViewProjectionMatrix() const noexcept {
        if (_bits & kCameraDirtyViewProj) {
            Matrix::multiply(getProjectionMatrix(), getViewMatrix(), &_viewProjection);

            _bits &= ~kCameraDirtyViewProj;
        }

        return _viewProjection;
    }

    //----------------------------------------------------------------------------
    const Matrix& Camera::getInverseViewProjectionMatrix() const noexcept {
        if (_bits & kCameraDirtyInvViewProj) {
            std::ignore = getViewProjectionMatrix().invert(&_inverseViewProjection);

            _bits &= ~kCameraDirtyInvViewProj;
        }

        return _inverseViewProjection;
    }

    //----------------------------------------------------------------------------
    const Frustum& Camera::getFrustum() const noexcept {
        if (_bits & kCameraDirtyBounds) {
            // Update our bounding frustum from our view projection matrix.
            _bounds.set(getViewProjectionMatrix());

            _bits &= ~kCameraDirtyBounds;
        }

        return _bounds;
    }

    //----------------------------------------------------------------------------
    void Camera::project(const Rectangle& viewport, const Vector3& position, float* x, float* y,
                         float* depth) const noexcept {
        assert(x);
        assert(y);

        // Transform the point to clip-space.
        Vector4 clipPos;
        getViewProjectionMatrix().transformVector(Vector4(position.x, position.y, position.z, 1.0f), &clipPos);

        // Compute normalized device coordinates.
        assert(clipPos.w != 0.0f);
        float ndcX = clipPos.x / clipPos.w;
        float ndcY = clipPos.y / clipPos.w;

        // Compute screen coordinates by applying our viewport transformation.
        *x = viewport.x + (ndcX + 1.0f) * 0.5f * viewport.width;
        *y = viewport.y + (1.0f - (ndcY + 1.0f) * 0.5f) * viewport.height;
        if (depth) {
            float ndcZ = clipPos.z / clipPos.w;
            *depth = (ndcZ + 1.0f) / 2.0f;
        }
    }

    //----------------------------------------------------------------------------
    void Camera::project(const Rectangle& viewport, const Vector3& position, Vector2* out) const noexcept {
        assert(out);
        float x, y;
        project(viewport, position, &x, &y);
        out->set(x, y);
    }

    //----------------------------------------------------------------------------
    void Camera::project(const Rectangle& viewport, const Vector3& position, Vector3* out) const noexcept {
        assert(out);
        float x, y, depth;
        project(viewport, position, &x, &y, &depth);
        out->set(x, y, depth);
    }

    //----------------------------------------------------------------------------
    void Camera::unproject(const Rectangle& viewport, float x, float y, float depth, Vector3* dst) const noexcept {
        assert(dst);

        // Create our screen space position in NDC.
        assert(viewport.width != 0.0f && viewport.height != 0.0f);
        Vector4 screen((x - viewport.x) / viewport.width, ((viewport.height - y) - viewport.y) / viewport.height, depth,
                       1.0f);

        // Map to range -1 to 1.
        screen.x = screen.x * 2.0f - 1.0f;
        screen.y = screen.y * 2.0f - 1.0f;
        screen.z = screen.z * 2.0f - 1.0f;

        // Transform the screen-space NDC by our inverse view projection matrix.
        getInverseViewProjectionMatrix().transformVector(screen, &screen);

        // Divide by our W coordinate.
        if (screen.w != 0.0f) {
            screen.x /= screen.w;
            screen.y /= screen.w;
            screen.z /= screen.w;
        }

        dst->set(screen.x, screen.y, screen.z);
    }

    //----------------------------------------------------------------------------
    void Camera::pickRay(const Rectangle& viewport, float x, float y, Ray* dst) const noexcept {
        assert(dst);

        // Get the world-space position at the near clip plane.
        Vector3 nearPoint;
        unproject(viewport, x, y, 0.0f, &nearPoint);

        // Get the world-space position at the far clip plane.
        Vector3 farPoint;
        unproject(viewport, x, y, 1.0f, &farPoint);

        // Set the direction of the ray.
        Vector3 direction;
        Vector3::subtract(farPoint, nearPoint, &direction);
        direction.normalize();

        dst->set(nearPoint, direction);
    }

    //----------------------------------------------------------------------------
    CameraPtr Camera::clone(NodeCloneContext& context) const noexcept {
        CameraPtr cameraClone = nullptr;
        if (getCameraType() == PERSPECTIVE) {
            cameraClone = createPerspective(getFieldOfView(), _aspectRatio, _nearPlane, _farPlane);
        } else if (getCameraType() == ORTHOGRAPHIC) {
            cameraClone = createOrthographic(getZoomX(), getZoomY(), getAspectRatio(), _nearPlane, _farPlane);
        }
        assert(cameraClone);

        if (NodePtr node = context.findClonedNode(getNode())) {
            cameraClone->setNode(node.get());
        }
        return cameraClone;
    }

    //----------------------------------------------------------------------------
    void Camera::transformChanged(Transform* transform) noexcept {
        _bits |= kCameraDirtyView | kCameraDirtyInvView | kCameraDirtyInvViewProj | kCameraDirtyViewProj |
                 kCameraDirtyBounds;

        cameraChanged();
    }

    //----------------------------------------------------------------------------
    void Camera::cameraChanged() noexcept {
        onChanged.emit(this);
    }

}  // namespace OnePlay::Renderer

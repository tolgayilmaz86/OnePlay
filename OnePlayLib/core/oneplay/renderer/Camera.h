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
#pragma once

#include <oneplay/Base.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Signal.h>
#include <oneplay/graphics/Frustum.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/math/Transform.h>
#include <oneplay/scenes/Properties.h>

#include <memory>
#include <variant>
#include <vector>

namespace OnePlay::Scenes {
    class Node;
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Renderer {

    class Camera;

    /** Shared pointer type for Camera. */
    using CameraPtr = std::shared_ptr<Camera>;

    /** Weak pointer type for Camera. */
    using CameraWeakPtr = std::weak_ptr<Camera>;

    /**
     * Defines a camera which acts as a view of a scene to be rendered.
     */
    class Camera {
        friend class Scenes::Node;

    public:
        /**
         * The type of camera.
         */
        enum class Type : std::uint8_t { PERSPECTIVE = 1, ORTHOGRAPHIC = 2 };
        using enum Type;

        /**
         * Sent when the camera changes: its projection, or its node's transform. Connect to it, and
         * keep the connection for as long as you listen.
         */
        Core::Signal<Camera, Camera*> onChanged;

        /**
         * Creates a perspective camera.
         *
         * @param fieldOfView The vertical field of view of the perspective camera, normally 40_deg
         * to 60_deg.
         * @param aspectRatio The aspect ratio of the camera (normally the width of the viewport divided
         * by the height of the viewport).
         * @param nearPlane The near plane distance.
         * @param farPlane The far plane distance.
         *
         * @return The new Camera.
         */
        [[nodiscard]] static CameraPtr createPerspective(Math::Radians fieldOfView, float aspectRatio, float nearPlane,
                                                         float farPlane) noexcept;

        /**
         * Creates an orthographic camera.
         *
         * @param zoomX The zoom factor along the X-axis of the orthographic projection (the width of
         * the ortho projection).
         * @param zoomY The zoom factor along the Y-axis of the orthographic projection (the height of
         * the ortho projection).
         * @param aspectRatio The aspect ratio of the orthographic projection.
         * @param nearPlane The near plane distance.
         * @param farPlane The far plane distance.
         *
         * @return The new Camera.
         */
        [[nodiscard]] static CameraPtr createOrthographic(float zoomX, float zoomY, float aspectRatio, float nearPlane,
                                                          float farPlane) noexcept;

        /**
         * Creates a camera from a properties definition.
         *
         * The properties object must contain a "type" parameter, specifying either PERSPECTIVE or
         * ORTHOGRAPHIC, as well as values for all required parameters in the Camera::createPerspective
         * and Camera::createOrthographic methods.
         *
         * @param properties The properties definition of the Camera.
         *
         * @return The new Camera.
         */
        [[nodiscard]] static CameraPtr create(Scenes::Properties* properties) noexcept;

        /**
         * Gets the type of camera.
         *
         * @return The camera type.
         */
        Camera::Type getCameraType() const noexcept {
            return std::holds_alternative<Perspective>(_projectionData) ? PERSPECTIVE : ORTHOGRAPHIC;
        }

        /**
         * Gets the field of view for a perspective camera.
         *
         * @return The field of view.
         */
        [[nodiscard]] Math::Radians getFieldOfView() const noexcept;

        /**
         * Sets the field of view.
         *
         * @param fieldOfView The field of view.
         */
        void setFieldOfView(Math::Radians fieldOfView) noexcept;

        /**
         * Gets the x-zoom (magnification) for an orthographic camera.
         * Default is 1.0f.
         *
         * @return The magnification (zoom) for x.
         */
        [[nodiscard]] float getZoomX() const noexcept;

        /**
         * Sets the x-zoom (magnification) for a orthographic camera.
         * Default is 1.0f.
         *
         * @param zoomX The magnification (zoom) for x.
         */
        void setZoomX(float zoomX) noexcept;

        /**
         * Gets the y-zoom (magnification) for a orthographic camera.
         * Default is 1.0f.
         *
         * @return The magnification (zoom) for y.
         */
        [[nodiscard]] float getZoomY() const noexcept;

        /**
         * Sets the y-zoom (magnification) for a orthographic camera.
         *
         * @param zoomY The magnification (zoom) for y.
         */
        void setZoomY(float zoomY) noexcept;

        /**
         * Gets the aspect ratio.
         *
         * @return The aspect ratio.
         */
        float getAspectRatio() const noexcept {
            return _aspectRatio;
        }

        /**
         * Sets the aspect ratio.
         *
         * @param aspectRatio The aspect ratio.
         */
        void setAspectRatio(float aspectRatio) noexcept;

        /**
         * Gets the near z clipping plane distance.
         *
         * @return The near z clipping plane distance.
         */
        float getNearPlane() const noexcept {
            return _nearPlane;
        }

        /**
         * Sets the near z clipping plane distance.
         *
         * @param nearPlane The near z clipping plane distance.
         */
        void setNearPlane(float nearPlane) noexcept;

        /**
         * Gets the far z clipping plane distance.
         *
         * @return The far z clipping plane distance.
         */
        float getFarPlane() const noexcept {
            return _farPlane;
        }

        /**
         * Sets the far z clipping plane distance.
         *
         * @param farPlane The far z clipping plane distance.
         */
        void setFarPlane(float farPlane) noexcept;

        /**
         * Gets the node that this camera is attached to.
         *
         * @return The node that this camera is attached to.
         */
        Scenes::Node* getNode() const noexcept {
            return _node;
        }

        /**
         * Gets the camera's view matrix.
         *
         * @return The camera view matrix.
         */
        [[nodiscard]] const Math::Matrix& getViewMatrix() const noexcept;

        /**
         * Gets the camera's inverse view matrix.
         *
         * @return The camera inverse view matrix.
         */
        [[nodiscard]] const Math::Matrix& getInverseViewMatrix() const noexcept;

        /**
         * Gets the camera's projection matrix.
         *
         * @return The camera projection matrix.
         */
        [[nodiscard]] const Math::Matrix& getProjectionMatrix() const noexcept;

        /**
         * Sets a custom projection matrix to be used by the camera.
         *
         * @param matrix Custom projection matrix.
         */
        void setProjectionMatrix(const Math::Matrix& matrix) noexcept;

        /**
         * Resets the camera to use the internally computed projection matrix
         * instead of any previously specified user-defined matrix.
         */
        void resetProjectionMatrix() noexcept;

        /**
         * Gets the camera's view * projection matrix.
         *
         * @return The camera view * projection matrix.
         */
        [[nodiscard]] const Math::Matrix& getViewProjectionMatrix() const noexcept;

        /**
         * Gets the camera's inverse view * projection matrix.
         *
         * @return The camera inverse view * projection matrix.
         */
        [[nodiscard]] const Math::Matrix& getInverseViewProjectionMatrix() const noexcept;

        /**
         * Gets the view bounding frustum.
         *
         * @return The viewing bounding frustum.
         */
        [[nodiscard]] const Graphics::Frustum& getFrustum() const noexcept;

        /**
         * Projects the specified world position into the viewport coordinates.
         *
         */
        void project(const Graphics::Rectangle& viewport, const Math::Vector3& position, float* x, float* y,
                     float* depth = nullptr) const noexcept;

        /**
         * Projects the specified world position into the viewport coordinates.
         */
        void project(const Graphics::Rectangle& viewport, const Math::Vector3& position,
                     Math::Vector2* out) const noexcept;

        /**
         * Projects the specified world position into the viewport coordinates.
         */
        void project(const Graphics::Rectangle& viewport, const Math::Vector3& position,
                     Math::Vector3* out) const noexcept;

        /**
         * Converts a viewport-space coordinate to a world-space position for the given depth value.
         */
        void unproject(const Graphics::Rectangle& viewport, float x, float y, float depth,
                       Math::Vector3* dst) const noexcept;

        /**
         * Picks a ray that can be used for picking given the specified viewport-space coordinates.
         */
        void pickRay(const Graphics::Rectangle& viewport, float x, float y, Graphics::Ray* dst) const noexcept;

        /**
         * Constructor.
         *
         * @param key Only Camera's own factories can make it.
         */
        Camera(Core::FactoryKey<Camera> key, Math::Radians fieldOfView, float aspectRatio, float nearPlane,
               float farPlane) noexcept;

        /**
         * Constructor.
         *
         * @param key Only Camera's own factories can make it.
         */
        Camera(Core::FactoryKey<Camera> key, float zoomX, float zoomY, float aspectRatio, float nearPlane,
               float farPlane) noexcept;

        /**
         * Destructor.
         */
        virtual ~Camera();

    private:
        /**
         * Hidden copy assignment operator.
         */
        Camera& operator=(const Camera&) = delete;

        /**
         * Clones the camera and returns a new camera.
         *
         * @param context The clone context.
         * @return The newly created camera.
         */
        [[nodiscard]] CameraPtr clone(Scenes::NodeCloneContext& context) const noexcept;

        /**
         * Sets the node associated with this camera.
         */
        void setNode(Scenes::Node* node) noexcept;

        /** Called when the camera's node moves. */
        void transformChanged(Math::Transform* transform) noexcept;

        void cameraChanged() noexcept;

        /** Projection settings of a perspective camera. */
        struct Perspective {
            Math::Radians fieldOfView;
        };

        /** Projection settings of an orthographic camera. */
        struct Orthographic {
            float zoomX{0.0f};
            float zoomY{0.0f};
        };

        // Exactly one projection's settings exist at a time; the camera type follows from it.
        std::variant<Perspective, Orthographic> _projectionData;
        float _aspectRatio{0.0f};
        float _nearPlane{0.0f};
        float _farPlane{0.0f};
        mutable Math::Matrix _view;
        mutable Math::Matrix _projection;
        mutable Math::Matrix _viewProjection;
        mutable Math::Matrix _inverseView;
        mutable Math::Matrix _inverseViewProjection;
        mutable Graphics::Frustum _bounds;
        mutable int _bits;
        Scenes::Node* _node{nullptr};
        Core::ScopedConnection _nodeChanged;  // To the node's onChanged.
    };

}  // namespace OnePlay::Renderer

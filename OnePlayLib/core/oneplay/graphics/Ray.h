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
#include <oneplay/math/Matrix.h>
#include <oneplay/math/Vector3.h>

#include <optional>

namespace OnePlay::Graphics {

    class Frustum;
    class Plane;
    class BoundingSphere;
    class BoundingBox;

    /**
     * Defines a 3-dimensional ray.
     *
     * Rays direction vector are always normalized.
     */
    class Ray {
    public:
        /**
         * Constructs a new ray initialized to origin(0,0,0) and direction(0,0,1).
         */
        Ray() = default;

        /**
         * Constructs a new ray initialized to the specified values.
         *
         * @param origin The ray's origin.
         * @param direction The ray's direction.
         */
        Ray(const Math::Vector3& origin, const Math::Vector3& direction) noexcept;

        /**
         * Constructs a new ray initialized to the specified values.
         *
         * @param originX The x coordinate of the origin.
         * @param originY The y coordinate of the origin.
         * @param originZ The z coordinate of the origin.
         * @param dirX The x coordinate of the direction.
         * @param dirY The y coordinate of the direction.
         * @param dirZ The z coordinate of the direction.
         */
        Ray(float originX, float originY, float originZ, float dirX, float dirY, float dirZ) noexcept;

        /**
         * Constructs a new ray from the given ray.
         *
         * @param copy The ray to copy.
         */
        Ray(const Ray& copy) noexcept;

        /**
         * Destructor.
         */
        ~Ray() = default;

        /**
         * Gets the ray's origin.
         *
         * @return The ray's origin.
         */
        [[nodiscard]] const Math::Vector3& getOrigin() const noexcept {
            return _origin;
        }

        /**
         * Sets the ray's origin to the given point.
         *
         * @param origin The new origin.
         */
        void setOrigin(const Math::Vector3& origin) noexcept {
            _origin = origin;
        }

        /**
         * Sets the ray's origin.
         *
         * @param x The x coordinate of the origin.
         * @param y The y coordinate of the origin.
         * @param z The z coordinate of the origin.
         */
        void setOrigin(float x, float y, float z) noexcept {
            _origin.set(x, y, z);
        }

        /**
         * Gets the ray's direction.
         *
         * @return The ray's direction.
         */
        [[nodiscard]] const Math::Vector3& getDirection() const noexcept {
            return _direction;
        }

        /**
         * Sets the ray's direction to the given vector.
         *
         * @param direction The new direction vector.
         */
        void setDirection(const Math::Vector3& direction) noexcept;

        /**
         * Sets the ray's direction.
         *
         * @param x The x coordinate of the direction.
         * @param y The y coordinate of the direction.
         * @param z The z coordinate of the direction.
         */
        void setDirection(float x, float y, float z) noexcept;

        /**
         * Tests whether this ray intersects the specified bounding sphere.
         *
         * @param sphere The bounding sphere to test intersection with.
         *
         * @return The distance from the origin of this ray to the bounding object, or
         *     no value if this ray does not intersect the bounding object.
         */
        [[nodiscard]] std::optional<float> intersects(const BoundingSphere& sphere) const noexcept;

        /**
         * Tests whether this ray intersects the specified bounding box.
         *
         * @param box The bounding box to test intersection with.
         *
         * @return The distance from the origin of this ray to the bounding object, or
         *     no value if this ray does not intersect the bounding object.
         */
        [[nodiscard]] std::optional<float> intersects(const BoundingBox& box) const noexcept;

        /**
         * Tests whether this ray intersects the specified frustum.
         *
         * @param frustum The frustum to test intersection with.
         *
         * @return The distance from the origin of this ray to the frustum, or
         *     no value if this ray does not intersect the frustum.
         */
        [[nodiscard]] std::optional<float> intersects(const Frustum& frustum) const noexcept;

        /**
         * Tests whether this ray intersects the specified plane and returns the distance
         * from the origin of the ray to the plane.
         *
         * @param plane The plane to test intersection with.
         *
         * @return The distance from the origin of this ray to the plane, or
         *     no value if this ray does not intersect the plane.
         */
        [[nodiscard]] std::optional<float> intersects(const Plane& plane) const noexcept;

        /**
         * Sets this ray to the specified values.
         *
         * @param origin The ray's origin.
         * @param direction The ray's direction.
         */
        void set(const Math::Vector3& origin, const Math::Vector3& direction) noexcept;

        /**
         * Sets this ray to the given ray.
         *
         * @param ray The ray to copy.
         */
        void set(const Ray& ray) noexcept;

        /**
         * Transforms this ray by the given transformation matrix.
         *
         * @param matrix The transformation matrix to transform by.
         */
        void transform(const Math::Matrix& matrix) noexcept;

        /**
         * Transforms this ray by the given matrix.
         *
         * @param matrix The matrix to transform by.
         * @return This ray, after the transformation occurs.
         */
        Ray& operator*=(const Math::Matrix& matrix) noexcept {
            transform(matrix);
            return *this;
        }

    private:
        /**
         * Normalizes the ray.
         */
        void normalize() noexcept;

        Math::Vector3 _origin{Math::Vector3::zero()};  // The ray origin position.
        Math::Vector3 _direction{0.0f, 0.0f, 1.0f};    // The ray direction vector.
    };

    /**
     * Transforms the given ray by the given matrix.
     *
     * @param matrix The matrix to transform by.
     * @param ray The ray to transform.
     * @return The resulting transformed ray.
     */
    [[nodiscard]] inline const Ray operator*(const Math::Matrix& matrix, const Ray& ray) noexcept {
        Ray r(ray);
        r.transform(matrix);
        return r;
    }
}  // namespace OnePlay::Graphics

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
#include <oneplay/graphics/Frustum.h>

namespace OnePlay::Graphics {

    /**
     * Defines a 3-dimensional axis-aligned bounding box.
     */
    class BoundingBox {
    public:
        /**
         * The minimum point.
         */
        Math::Vector3 min;

        /**
         * The maximum point.
         */
        Math::Vector3 max;

        /**
         * Constructs an empty bounding box at the origin.
         */
        BoundingBox() = default;

        /**
         * Constructs a new bounding box from the specified values.
         *
         * @param min The minimum point of the bounding box.
         * @param max The maximum point of the bounding box.
         */
        BoundingBox(const Math::Vector3& min, const Math::Vector3& max) noexcept;

        /**
         * Constructs a new bounding box from the specified values.
         *
         * @param minX The x coordinate of the minimum point of the bounding box.
         * @param minY The y coordinate of the minimum point of the bounding box.
         * @param minZ The z coordinate of the minimum point of the bounding box.
         * @param maxX The x coordinate of the maximum point of the bounding box.
         * @param maxY The y coordinate of the maximum point of the bounding box.
         * @param maxZ The z coordinate of the maximum point of the bounding box.
         */
        BoundingBox(float minX, float minY, float minZ, float maxX, float maxY, float maxZ) noexcept;

        /**
         * Constructs a new bounding box from the given bounding box.
         *
         * @param copy The bounding box to copy.
         */
        BoundingBox(const BoundingBox& copy) = default;

        /**
         * Destructor.
         */
        ~BoundingBox() = default;

        /**
         * Returns an empty bounding box.
         */
        [[nodiscard]] static const BoundingBox& empty() noexcept;

        /**
         * Gets the center point of the bounding box.
         *
         * This method computes the center point of the box from its min and max.
         *
         * @return The center point of the bounding box.
         */
        [[nodiscard]] Math::Vector3 getCenter() const noexcept;

        /**
         * Gets the center point of the bounding box.
         *
         * This method computes the center point of the box from its min and max
         * points and stores the result in dst.
         *
         * @param dst The vector to store the result in.
         */
        void getCenter(Math::Vector3* dst) const noexcept;

        /**
         * Gets the corners of the bounding box in the specified array.
         *
         * The corners are returned as follows: 0 to 3 specify the near face starting at the upper left
         * point when looking towards the origin from the positive z-axis in a counter-clockwise
         * fashion; 4 to 7 specify the far face starting at the upper left point when looking towards
         * the origin from the negative z-axis in a counter-clockwise fashion.
         *
         * @param dst The array to store the 8 corners in.
         */
        void getCorners(std::span<Math::Vector3, 8> dst) const noexcept;

        /**
         * Tests whether this bounding box intersects the specified bounding object.
         *
         * @param box The bounding box to test intersection with.
         *
         * @return true if the specified bounding box intersects this bounding box; false otherwise.
         */
        [[nodiscard]] bool intersects(const BoundingBox& box) const noexcept;

        /**
         * Tests whether this bounding box intersects the specified bounding sphere.
         *
         * @param sphere The bounding sphere to test intersection with.
         *
         * @return true if the specified bounding sphere intersects this bounding box; false otherwise.
         */
        [[nodiscard]] bool intersects(const BoundingSphere& sphere) const noexcept;

        /**
         * Tests whether this bounding box intersects the specified frustum.
         *
         * @param frustum The frustum to test intersection with.
         *
         * @return true if this bounding sphere intersects the specified frustum; false otherwise.
         */
        [[nodiscard]] bool intersects(const Frustum& frustum) const noexcept;

        /**
         * Tests whether this bounding box intersects the specified plane.
         *
         * @param plane The plane to test intersection with.
         *
         * @return Plane::kIntersectsBack kIntersectsBack if this bounding box is in the negative
         * half-space of the plane, Plane::kIntersectsFront kIntersectsFront if it is in the positive
         * half-space of the plane; and Plane::kIntersectsIntersecting kIntersectsIntersecting if it
         * intersects the plane.
         */
        [[nodiscard]] float intersects(const Plane& plane) const noexcept;

        /**
         * Tests whether this bounding box intersects the specified ray.
         *
         * @param ray The ray to test intersection with.
         *
         * @return The distance from the origin of the ray to this bounding box, or
         *  no value if the ray does not intersect this bounding box.
         */
        [[nodiscard]] std::optional<float> intersects(const Ray& ray) const noexcept;

        /**
         * Determines if this bounding box is empty.
         *
         * @return true if this bounding box is empty; false otherwise.
         */
        [[nodiscard]] bool isEmpty() const noexcept {
            return min.x == max.x && min.y == max.y && min.z == max.z;
        }

        /**
         * Sets this bounding box to the smallest bounding box
         * that contains both this bounding box and the specified bounding sphere.
         *
         * @param sphere The bounding sphere to merge with.
         */
        void merge(const BoundingSphere& sphere) noexcept;

        /**
         * Sets this bounding box to the smallest bounding box
         * that contains both this bounding object and the specified bounding box.
         *
         * @param box The bounding box to merge with.
         */
        void merge(const BoundingBox& box) noexcept;

        /**
         * Sets this bounding box to the specified values.
         *
         * @param min The minimum point of the bounding box.
         * @param max The maximum point of the bounding box.
         */
        void set(const Math::Vector3& min, const Math::Vector3& max) noexcept;

        /**
         * Sets this bounding box to the specified values.
         *
         * @param minX The x coordinate of the minimum point of the bounding box.
         * @param minY The y coordinate of the minimum point of the bounding box.
         * @param minZ The z coordinate of the minimum point of the bounding box.
         * @param maxX The x coordinate of the maximum point of the bounding box.
         * @param maxY The y coordinate of the maximum point of the bounding box.
         * @param maxZ The z coordinate of the maximum point of the bounding box.
         */
        void set(float minX, float minY, float minZ, float maxX, float maxY, float maxZ) noexcept;

        /**
         * Sets this bounding box to the specified bounding box.
         *
         * @param box The bounding box to set to.
         */
        void set(const BoundingBox& box) noexcept;

        /**
         * Sets this box to tightly contain the specified bounding sphere.
         *
         * @param sphere The sphere to contain.
         */
        void set(const BoundingSphere& sphere) noexcept;

        /**
         * Transforms the bounding box by the given transformation matrix.
         *
         * @param matrix The transformation matrix to transform by.
         */
        void transform(const Math::Matrix& matrix) noexcept;

        /**
         * Transforms this bounding box by the given matrix.
         *
         * @param matrix The matrix to transform by.
         * @return This bounding box, after the transformation occurs.
         */
        BoundingBox& operator*=(const Math::Matrix& matrix) noexcept {
            transform(matrix);
            return *this;
        }
    };

    /**
     * Transforms the given bounding box by the given matrix.
     *
     * @param matrix The matrix to transform by.
     * @param box The bounding box to transform.
     * @return The resulting transformed bounding box.
     */
    [[nodiscard]] inline const BoundingBox operator*(const Math::Matrix& matrix, const BoundingBox& box) noexcept {
        BoundingBox b(box);
        b.transform(matrix);
        return b;
    }

}  // namespace OnePlay::Graphics

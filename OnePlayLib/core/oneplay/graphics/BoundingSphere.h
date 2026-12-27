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
     * Defines a 3-dimensional bounding sphere.
     */
    class BoundingSphere {
    public:
        /**
         * The center point.
         */
        Math::Vector3 center;

        /**
         * The sphere radius.
         */
        float radius{0.0f};

        /**
         *  Constructs a new bounding sphere initialized to all zeros.
         */
        BoundingSphere() = default;

        /**
         * Constructs a new bounding sphere initialized to the specified values.
         *
         * @param center The center of the sphere.
         * @param radius The radius of the sphere.
         */
        BoundingSphere(const Math::Vector3& center, float radius) noexcept;

        /**
         * Constructs a bounding sphere from the given bounding sphere.
         *
         * @param copy The bounding sphere to copy.
         */
        BoundingSphere(const BoundingSphere& copy) = default;

        /**
         * Destructor.
         */
        ~BoundingSphere() = default;

        /**
         * Returns an empty bounding sphere.
         */
        [[nodiscard]] static const BoundingSphere& empty() noexcept;

        /**
         * Tests whether this bounding sphere intersects the specified bounding sphere.
         *
         * @param sphere The bounding sphere to test intersection with.
         *
         * @return true if the specified bounding sphere intersects this bounding sphere; false otherwise.
         */
        [[nodiscard]] bool intersects(const BoundingSphere& sphere) const noexcept;

        /**
         * Tests whether this bounding sphere intersects the specified bounding box.
         *
         * @param box The bounding box to test intersection with.
         *
         * @return true if the specified bounding box intersects this bounding sphere; false otherwise.
         */
        [[nodiscard]] bool intersects(const BoundingBox& box) const noexcept;

        /**
         * Tests whether this bounding sphere intersects the specified frustum.
         *
         * @param frustum The frustum to test intersection with.
         *
         * @return true if this bounding sphere intersects the specified frustum; false otherwise.
         */
        [[nodiscard]] bool intersects(const Frustum& frustum) const noexcept;

        /**
         * Tests whether this bounding sphere intersects the specified plane.
         *
         * @param plane The plane to test intersection with.
         *
         * @return Plane::kIntersectsBack kIntersectsBack if this bounding sphere is in the negative
         * half-space of the plane, Plane::kIntersectsFront kIntersectsFront if it is in the positive
         * half-space of the plane, and Plane::kIntersectsIntersecting kIntersectsIntersecting if it
         * intersects the plane.
         */
        [[nodiscard]] float intersects(const Plane& plane) const noexcept;

        /**
         * Tests whether this bounding sphere intersects the specified ray.
         *
         * @param ray The ray to test intersection with.
         *
         * @return The distance from the origin of the ray to this bounding sphere, or
         *  no value if the ray does not intersect this bounding sphere.
         */
        [[nodiscard]] std::optional<float> intersects(const Ray& ray) const noexcept;

        /**
         * Determines if this bounding sphere is empty.
         *
         * @return true if this bounding sphere is empty; false otherwise.
         */
        [[nodiscard]] bool isEmpty() const noexcept {
            return radius == 0.0f;
        }

        /**
         * Sets this bounding sphere to the smallest bounding sphere
         * that contains both this bounding sphere and the specified bounding sphere.
         *
         * @param sphere The bounding sphere to merge with.
         */
        void merge(const BoundingSphere& sphere) noexcept;

        /**
         * Sets this bounding sphere to the smallest bounding sphere
         * that contains both this bounding sphere and the specified bounding box.
         *
         * @param box The bounding box to merge with.
         */
        void merge(const BoundingBox& box) noexcept;

        /**
         * Sets this bounding sphere to the specified values.
         *
         * @param center The center of the sphere.
         * @param radius The radius of the sphere.
         */
        void set(const Math::Vector3& center, float radius) noexcept;

        /**
         * Sets this bounding sphere to the specified bounding sphere.
         *
         * @param sphere The bounding sphere to set to.
         */
        void set(const BoundingSphere& sphere) noexcept;

        /**
         * Sets this bounding sphere to tightly contain the specified bounding box.
         *
         * @param box The box to contain.
         */
        void set(const BoundingBox& box) noexcept;

        /**
         * Transforms the bounding sphere by the given transformation matrix.
         *
         * @param matrix The transformation matrix to transform by.
         */
        void transform(const Math::Matrix& matrix) noexcept;

        /**
         * Transforms this bounding sphere by the given matrix.
         *
         * @param matrix The matrix to transform by.
         * @return This bounding sphere, after the transformation occurs.
         */
        BoundingSphere& operator*=(const Math::Matrix& matrix) noexcept {
            transform(matrix);
            return *this;
        }

    private:
        [[nodiscard]] float distance(const BoundingSphere& sphere, const Math::Vector3&) noexcept;

        [[nodiscard]] bool contains(const BoundingSphere& sphere, Math::Vector3* points, unsigned int count) noexcept;
    };

    /**
     * Transforms the given bounding sphere by the given matrix.
     *
     * @param matrix The matrix to transform by.
     * @param sphere The bounding sphere to transform.
     * @return The resulting transformed bounding sphere.
     */
    [[nodiscard]] inline const BoundingSphere operator*(const Math::Matrix& matrix,
                                                        const BoundingSphere& sphere) noexcept {
        BoundingSphere s(sphere);
        s.transform(matrix);
        return s;
    }

}  // namespace OnePlay::Graphics

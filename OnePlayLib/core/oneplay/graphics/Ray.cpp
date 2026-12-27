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
#include <oneplay/graphics/BoundingBox.h>
#include <oneplay/graphics/BoundingSphere.h>
#include <oneplay/graphics/Frustum.h>
#include <oneplay/graphics/Plane.h>
#include <oneplay/graphics/Ray.h>

namespace {
    LOG_DECLARE_MODULE(Ray);
}

using namespace OnePlay::Math;

namespace OnePlay::Graphics {

    //----------------------------------------------------------------------------
    Ray::Ray(const Vector3& origin, const Vector3& direction) noexcept {
        set(origin, direction);
    }

    //----------------------------------------------------------------------------
    Ray::Ray(float originX, float originY, float originZ, float dirX, float dirY, float dirZ) noexcept {
        set(Vector3(originX, originY, originZ), Vector3(dirX, dirY, dirZ));
    }

    //----------------------------------------------------------------------------
    Ray::Ray(const Ray& copy) noexcept {
        set(copy);
    }

    //----------------------------------------------------------------------------
    void Ray::setDirection(const Vector3& direction) noexcept {
        _direction = direction;
        normalize();
    }

    //----------------------------------------------------------------------------
    void Ray::setDirection(float x, float y, float z) noexcept {
        _direction.set(x, y, z);
        normalize();
    }

    //----------------------------------------------------------------------------
    std::optional<float> Ray::intersects(const BoundingSphere& sphere) const noexcept {
        return sphere.intersects(*this);
    }

    //----------------------------------------------------------------------------
    std::optional<float> Ray::intersects(const BoundingBox& box) const noexcept {
        return box.intersects(*this);
    }

    //----------------------------------------------------------------------------
    std::optional<float> Ray::intersects(const Frustum& frustum) const noexcept {
        const Plane planes[] = {frustum.getNear(),  frustum.getFar(),    frustum.getLeft(),
                                frustum.getRight(), frustum.getBottom(), frustum.getTop()};

        // The intersection distance is the minimum positive distance to any of the planes.
        float d = 0.0f;
        for (const Plane& plane : planes) {
            const std::optional<float> planeDistance = intersects(plane);

            // If the ray's origin is in the negative half-space of one of the frustum's planes
            // and it does not intersect that same plane, then it does not intersect the frustum.
            if (plane.distance(_origin) < 0.0f && !planeDistance)
                return std::nullopt;

            if (planeDistance && *planeDistance > 0.0f)
                d = (d == 0.0f) ? *planeDistance : min(*planeDistance, d);
        }
        return d;
    }

    //----------------------------------------------------------------------------
    std::optional<float> Ray::intersects(const Plane& plane) const noexcept {
        const Vector3& normal = plane.getNormal();
        // If the origin of the ray is on the plane then the distance is zero.
        float alpha = (normal.dot(_origin) + plane.getDistance());
        if (fabs(alpha) < kEpsilon) {
            return 0.0f;
        }

        float dot = normal.dot(_direction);

        // If the dot product of the plane's normal and this ray's direction is zero,
        // then the ray is parallel to the plane and does not intersect it.
        if (dot == 0.0f) {
            return std::nullopt;
        }

        // Calculate the distance along the ray's direction vector to the point where
        // the ray intersects the plane (if it is negative the plane is behind the ray).
        float d = -alpha / dot;
        if (d < 0.0f) {
            return std::nullopt;
        }
        return d;
    }

    //----------------------------------------------------------------------------
    void Ray::set(const Vector3& origin, const Vector3& direction) noexcept {
        _origin = origin;
        _direction = direction;
        normalize();
    }

    //----------------------------------------------------------------------------
    void Ray::set(const Ray& ray) noexcept {
        _origin = ray._origin;
        _direction = ray._direction;
        normalize();
    }

    //----------------------------------------------------------------------------
    void Ray::transform(const Matrix& matrix) noexcept {
        matrix.transformPoint(&_origin);
        matrix.transformVector(&_direction);
        _direction.normalize();
    }

    //----------------------------------------------------------------------------
    void Ray::normalize() noexcept {
        if (_direction.isZero()) {
            Log::Error("Invalid ray object; a ray's direction must be non-zero.");
            return;
        }

        // Normalize the ray's direction vector.
        float normalizeFactor =
            1.0f / sqrt(_direction.x * _direction.x + _direction.y * _direction.y + _direction.z * _direction.z);
        if (normalizeFactor != 1.0f) {
            _direction.x *= normalizeFactor;
            _direction.y *= normalizeFactor;
            _direction.z *= normalizeFactor;
        }
    }

}  // namespace OnePlay::Graphics

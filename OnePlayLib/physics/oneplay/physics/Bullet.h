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
#include <oneplay/core/Concepts.h>

#include <btBulletCollisionCommon.h>
#include <btBulletDynamicsCommon.h>
// Not part of the common headers; declares btGhostPairCallback and btPairCachingGhostObject.
#include <BulletCollision/CollisionDispatch/btGhostObject.h>

namespace OnePlay::Physics {

    /** Converts a vector with x, y and z members to a Bullet vector. */
    [[nodiscard]] inline btVector3 toBtVector3(const Core::Vector3Like auto& v) noexcept {
        return btVector3(v.x, v.y, v.z);
    }

    /** Converts a quaternion with x, y, z and w members to a Bullet quaternion. */
    [[nodiscard]] inline btQuaternion toBtQuaternion(const Core::QuaternionLike auto& q) noexcept {
        return btQuaternion(q.x, q.y, q.z, q.w);
    }

}  // namespace OnePlay::Physics

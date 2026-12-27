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
#include <oneplay/math/Vector3.h>
#include <oneplay/physics/PhysicsConstraint.h>
#include <oneplay/physics/PhysicsRigidBody.h>

namespace OnePlay::Physics {

    /**
     * Defines a ball-socket or point-to-point constraint
     * between two rigid bodies (or one rigid body and the world)
     * where rotation is unrestricted about the constraint joint (pivot point).
     */
    class PhysicsSocketConstraint : public PhysicsConstraint {
        friend class PhysicsController;

    public:
        /**
         * Creates the constraint with the arguments of one of the constructors below.
         *
         * @param key Only PhysicsController can make it.
         * @param args The arguments of that constructor.
         */
        template <typename... Args>
        explicit PhysicsSocketConstraint(Core::FactoryKey<PhysicsSocketConstraint, PhysicsController> /*key*/,
                                         Args&&... args) noexcept
            : PhysicsSocketConstraint(std::forward<Args>(args)...) {}

        /**
         * Destructor.
         */
        ~PhysicsSocketConstraint() override = default;

    private:
        /**
         * Creates a socket constraint so that the rigid body (or bodies) is
         * (are) constrained using its (their) current world position(s) for
         * the translation offset(s) to the constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         */
        PhysicsSocketConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

        /**
         * Creates a socket constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param translationOffsetA The translation offset for the first rigid body
         *      (in its local space) with respect to the constraint joint.
         * @param b The second rigid body to constrain (optional).
         * @param translationOffsetB The translation offset for the second rigid body
         *      (in its local space) with respect to the constraint joint (optional).
         */
        PhysicsSocketConstraint(PhysicsRigidBody* a, const Math::Vector3& translationOffsetA, PhysicsRigidBody* b,
                                const Math::Vector3& translationOffsetB) noexcept;
    };

}  // namespace OnePlay::Physics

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
#include <oneplay/math/Quaternion.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/physics/PhysicsConstraint.h>
#include <oneplay/physics/PhysicsRigidBody.h>

namespace OnePlay::Physics {

    /**
     * Defines a hinge constraint between two rigid bodies
     * (or one rigid body and the world) where movement is
     * restricted to rotation about one axis.
     */
    class PhysicsHingeConstraint : public PhysicsConstraint {
        friend class PhysicsController;

    public:
        /**
         * Creates the constraint with the arguments of one of the constructors below.
         *
         * @param key Only PhysicsController can make it.
         * @param args The arguments of that constructor.
         */
        template <typename... Args>
        explicit PhysicsHingeConstraint(Core::FactoryKey<PhysicsHingeConstraint, PhysicsController> /*key*/,
                                        Args&&... args) noexcept
            : PhysicsHingeConstraint(std::forward<Args>(args)...) {}

        /**
         * Destructor.
         */
        ~PhysicsHingeConstraint() override = default;

        /**
         * Sets the limits (and optionally, some properties) for the hinge.
         *
         * @param minAngle The minimum angle for the hinge.
         * @param maxAngle The maximum angle for the hinge.
         * @param bounciness The bounciness of the hinge (this is applied as
         *      a factor to the incoming velocity when a hinge limit is met in
         *      order to calculate the outgoing velocity-for example, 0.0 corresponds
         *      to no bounce and 1.0 corresponds to an outgoing velocity that is equal
         *      in magnitude to the incoming velocity).
         */
        void setLimits(Math::Radians minAngle, Math::Radians maxAngle, float bounciness = 1.0f) noexcept;

    private:
        /**
         * Creates a hinge constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param rotationOffsetA The rotation offset for the first rigid body
         *      (in its local space) with respect to the constraint joint.
         * @param translationOffsetA The translation offset for the first rigid body
         *      (in its local space) with respect to the constraint joint.
         * @param b The second rigid body to constrain (optional).
         * @param rotationOffsetB The rotation offset for the second rigid body
         *      (in its local space) with respect to the constraint joint (optional).
         * @param translationOffsetB The translation offset for the second rigid body
         *      (in its local space) with respect to the constraint joint (optional).
         */
        PhysicsHingeConstraint(PhysicsRigidBody* a, const Math::Quaternion& rotationOffsetA,
                               const Math::Vector3& translationOffsetA, PhysicsRigidBody* b,
                               const Math::Quaternion& rotationOffsetB,
                               const Math::Vector3& translationOffsetB) noexcept;
    };

}  // namespace OnePlay::Physics

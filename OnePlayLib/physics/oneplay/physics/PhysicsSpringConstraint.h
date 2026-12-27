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
#include <oneplay/physics/PhysicsGenericConstraint.h>

namespace OnePlay::Physics {

    /**
     * Defines a generic spring constraint between two
     * rigid bodies (or one rigid body and the world)
     * where the spring strength and damping can be set
     * for all six degrees of freedom.
     */
    class PhysicsSpringConstraint : public PhysicsGenericConstraint {
        friend class PhysicsController;

    public:
        /**
         * Creates the constraint with the arguments of one of the constructors below.
         *
         * @param key Only PhysicsController can make it.
         * @param args The arguments of that constructor.
         */
        template <typename... Args>
        explicit PhysicsSpringConstraint(Core::FactoryKey<PhysicsSpringConstraint, PhysicsController> /*key*/,
                                         Args&&... args) noexcept
            : PhysicsSpringConstraint(std::forward<Args>(args)...) {}

        /**
         * Destructor.
         */
        ~PhysicsSpringConstraint() override = default;

        /**
         * Sets the angular damping along the constraint's local X axis.
         *
         * @param damping The angular damping value.
         */
        void setAngularDampingX(float damping) noexcept {
            setDamping(ANGULAR_X, damping);
        }

        /**
         * Sets the angular damping along the constraint's local Y axis.
         *
         * @param damping The angular damping value.
         */
        void setAngularDampingY(float damping) noexcept {
            setDamping(ANGULAR_Y, damping);
        }

        /**
         * Sets the angular damping along the constraint's local Z axis.
         *
         * @param damping The angular damping value.
         */
        void setAngularDampingZ(float damping) noexcept {
            setDamping(ANGULAR_Z, damping);
        }

        /**
         * Sets the angular strength along the constraint's local X axis.
         *
         * Note: setting the strength to a non-zero value enables the
         * spring for angular movement about the X axis (setting to zero disables it).
         *
         * @param strength The angular strength value.
         */
        void setAngularStrengthX(float strength) noexcept {
            setStrength(ANGULAR_X, strength);
        }

        /**
         * Sets the angular strength along the constraint's local Y axis.
         *
         * Note: setting the strength to a non-zero value enables the
         * spring for angular movement about the Y axis (setting to zero disables it).
         *
         * @param strength The angular strength value.
         */
        void setAngularStrengthY(float strength) noexcept {
            setStrength(ANGULAR_Y, strength);
        }

        /**
         * Sets the angular strength along the constraint's local Z axis.
         *
         * Note: setting the strength to a non-zero value enables the
         * spring for angular movement about the Z axis (setting to zero disables it).
         *
         * @param strength The angular strength value.
         */
        void setAngularStrengthZ(float strength) noexcept {
            setStrength(ANGULAR_Z, strength);
        }

        /**
         * Sets the linear damping along the constraint's local X axis.
         *
         * @param damping The linear damping value.
         */
        void setLinearDampingX(float damping) noexcept {
            setDamping(LINEAR_X, damping);
        }

        /**
         * Sets the linear damping along the constraint's local Y axis.
         *
         * @param damping The linear damping value.
         */
        void setLinearDampingY(float damping) noexcept {
            setDamping(LINEAR_Y, damping);
        }

        /**
         * Sets the linear damping along the constraint's local Z axis.
         *
         * @param damping The linear damping value.
         */
        void setLinearDampingZ(float damping) noexcept {
            setDamping(LINEAR_Z, damping);
        }

        /**
         * Sets the linear strength along the constraint's local X axis.
         *
         * Note: setting the strength to a non-zero value enables the
         * spring for linear movement along the X axis (setting to zero disables it).
         *
         * @param strength The linear strength value.
         */
        void setLinearStrengthX(float strength) noexcept {
            setStrength(LINEAR_X, strength);
        }

        /**
         * Sets the linear strength along the constraint's local Y axis.
         *
         * Note: setting the strength to a non-zero value enables the
         * spring for linear movement along the Y axis (setting to zero disables it).
         *
         * @param strength The linear strength value.
         */
        void setLinearStrengthY(float strength) noexcept {
            setStrength(LINEAR_Y, strength);
        }

        /**
         * Sets the linear strength along the constraint's local Z axis.
         *
         * Note: setting the strength to a non-zero value enables the
         * spring for linear movement along the Z axis (setting to zero disables it).
         *
         * @param strength The linear strength value.
         */
        void setLinearStrengthZ(float strength) noexcept {
            setStrength(LINEAR_Z, strength);
        }

    private:
        // Represents the different properties that
        // can be set on the spring constraint.
        //
        // (Note: the values map to the index parameter
        // used in the member functions of the Bullet
        // class btGeneric6DofSpringConstraint.)
        enum class SpringProperty : std::uint8_t { LINEAR_X = 0, LINEAR_Y, LINEAR_Z, ANGULAR_X, ANGULAR_Y, ANGULAR_Z };
        using enum SpringProperty;

        /**
         * Creates a spring constraint so that the rigid body (or bodies) is
         * (are) constrained using its (their) current world position(s) for
         * the translation offset(s) to the constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         */
        PhysicsSpringConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

        /**
         * Creates a spring constraint.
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
        PhysicsSpringConstraint(PhysicsRigidBody* a, const Math::Quaternion& rotationOffsetA,
                                const Math::Vector3& translationOffsetA, PhysicsRigidBody* b,
                                const Math::Quaternion& rotationOffsetB,
                                const Math::Vector3& translationOffsetB) noexcept;

        // Sets the strength for the given angular/linear
        // X/Y/Z axis combination determined by the given index.
        //
        // See the Bullet class btGeneric6DofSpringConstraint
        // for more information.
        void setStrength(SpringProperty property, float strength) noexcept;

        // Sets the damping for the given angular/linear
        // X/Y/Z axis combination determined by the given index.
        //
        // See the Bullet class btGeneric6DofSpringConstraint
        // for more information.
        void setDamping(SpringProperty property, float damping) noexcept;
    };

}  // namespace OnePlay::Physics

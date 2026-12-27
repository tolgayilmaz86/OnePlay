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

namespace OnePlay::Physics {
    class PhysicsRigidBody;

    /**
     * Defines a completely generic constraint between two
     * rigid bodies (or one rigid body and the world) where the
     * limits for all six degrees of freedom can be set individually.
     */
    class PhysicsGenericConstraint : public PhysicsConstraint {
        friend class PhysicsController;

    public:
        /**
         * Creates the constraint with the arguments of one of the constructors below.
         *
         * @param key Only PhysicsController can make it.
         * @param args The arguments of that constructor.
         */
        template <typename... Args>
        explicit PhysicsGenericConstraint(Core::FactoryKey<PhysicsGenericConstraint, PhysicsController> /*key*/,
                                          Args&&... args) noexcept
            : PhysicsGenericConstraint(std::forward<Args>(args)...) {}

        /**
         * Destructor.
         */
        ~PhysicsGenericConstraint() override;

        /**
         * Gets the rotation offset for the first rigid body in the constraint.
         *
         * @return The rotation offset.
         */
        [[nodiscard]] const Math::Quaternion& getRotationOffsetA() const noexcept;

        /**
         * Gets the rotation offset for the second rigid body in the constraint.
         *
         * @return The rotation offset.
         */

        [[nodiscard]] const Math::Quaternion& getRotationOffsetB() const noexcept;

        /**
         * Gets the translation offset for the first rigid body in the constraint.
         *
         * @return The translation offset.
         */
        [[nodiscard]] const Math::Vector3& getTranslationOffsetA() const noexcept;

        /**
         * Gets the translation offset for the second rigid body in the constraint.
         *
         * @return The translation offset.
         */
        [[nodiscard]] const Math::Vector3& getTranslationOffsetB() const noexcept;

        /**
         * Sets the lower angular limits (as Euler angle limits) along the constraint's local
         * X, Y, and Z axes using the values in the given vector.
         *
         * @param limits The lower angular limits (as Euler angle limits) along the local X, Y, and Z axes.
         */
        void setAngularLowerLimit(const Math::Vector3& limits) noexcept;

        /**
         * Sets the upper angular limits (as Euler angle limits) along the constraint's local
         * X, Y, and Z axes using the values in the given vector.
         *
         * @param limits The upper angular limits (as Euler angle limits) along the local X, Y, and Z axes.
         */
        void setAngularUpperLimit(const Math::Vector3& limits) noexcept;

        /**
         * Sets the lower linear limits along the constraint's local
         * X, Y, and Z axes using the values in the given vector.
         *
         * @param limits The lower linear limits along the local X, Y, and Z axes.
         */
        void setLinearLowerLimit(const Math::Vector3& limits) noexcept;

        /**
         * Sets the upper linear limits along the constraint's local
         * X, Y, and Z axes using the values in the given vector.
         *
         * @param limits The upper linear limits along the local X, Y, and Z axes.
         */
        void setLinearUpperLimit(const Math::Vector3& limits) noexcept;

        /**
         * Sets the rotation offset for the first rigid body in the constraint.
         *
         * @param rotationOffset The rotation offset.
         */
        void setRotationOffsetA(const Math::Quaternion& rotationOffset) noexcept;

        /**
         * Sets the rotation offset for the second rigid body in the constraint.
         *
         * @param rotationOffset The rotation offset.
         */
        void setRotationOffsetB(const Math::Quaternion& rotationOffset) noexcept;

        /**
         * Sets the translation offset for the first rigid body in the constraint.
         *
         * @param translationOffset The translation offset.
         */
        void setTranslationOffsetA(const Math::Vector3& translationOffset) noexcept;

        /**
         * Sets the translation offset for the second rigid body in the constraint.
         *
         * @param translationOffset The translation offset.
         */
        void setTranslationOffsetB(const Math::Vector3& translationOffset) noexcept;

    protected:
        /**
         * Constructor.
         */
        PhysicsGenericConstraint() noexcept : PhysicsConstraint(nullptr, nullptr) {};

        /**
         * Creates a generic constraint so that the rigid body (or bodies) is
         * (are) constrained to its (their) current world position(s).
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         */
        PhysicsGenericConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

        /**
         * Creates a generic constraint.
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
        PhysicsGenericConstraint(PhysicsRigidBody* a, const Math::Quaternion& rotationOffsetA,
                                 const Math::Vector3& translationOffsetA, PhysicsRigidBody* b,
                                 const Math::Quaternion& rotationOffsetB,
                                 const Math::Vector3& translationOffsetB) noexcept;

    private:
        mutable std::unique_ptr<Math::Quaternion> _rotationOffsetA;
        mutable std::unique_ptr<Math::Quaternion> _rotationOffsetB;
        mutable std::unique_ptr<Math::Vector3> _translationOffsetA;
        mutable std::unique_ptr<Math::Vector3> _translationOffsetB;
    };

}  // namespace OnePlay::Physics

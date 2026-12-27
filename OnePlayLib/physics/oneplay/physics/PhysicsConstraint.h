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
#include <oneplay/core/Handle.h>
#include <oneplay/math/Quaternion.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/physics/BulletFwd.h>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {
    class PhysicsController;
    class PhysicsRigidBody;

    /**
     * A constraint of type T that the physics controller owns. It goes stale when the constraint
     * goes: when either of its rigid bodies goes, or on PhysicsController::destroyConstraint.
     * PhysicsController::getConstraint then returns nullptr for it.
     */
    template <typename T>
    using PhysicsConstraintHandle = Core::Handle<T>;

    /**
     * Defines the base class for physics constraints.
     *
     * The physics controller owns the constraints: it creates them and hands out handles to them.
     */
    class PhysicsConstraint {
        friend class PhysicsController;
        friend class PhysicsRigidBody;

    public:
        /**
         * Gets the impulse needed to break the constraint.
         *
         * @return The impulse needed to break the constraint.
         */
        [[nodiscard]] float getBreakingImpulse() const noexcept;

        /**
         * Sets the impulse needed to break the constraint
         * (if an impulse greater than or equal to the given
         * value is applied to the constraint, the constraint
         * will be broken).
         *
         * @param impulse The impulse needed to break the constraint.
         */
        void setBreakingImpulse(float impulse) noexcept;

        /**
         * Gets whether the constraint is enabled or not.
         *
         * @return Whether the constraint is enabled or not.
         */
        [[nodiscard]] bool isEnabled() const noexcept;

        /**
         * Sets whether the constraint is enabled or not.
         *
         * @param enabled Whether the constraint is enabled or not.
         */
        void setEnabled(bool enabled) noexcept;

        /**
         * Calculates the midpoint between the given nodes' centers of mass.
         *
         * @param a The first node.
         * @param b The second node.
         */
        [[nodiscard]] static Math::Vector3 centerOfMassMidpoint(const Scenes::Node& a, const Scenes::Node& b) noexcept;

        /**
         * Calculates the rotation offset to the given point in the given node's local space.
         *
         * @param node The node to calculate a rotation offset for.
         * @param point The point to calculate the rotation offset to.
         */
        [[nodiscard]] static Math::Quaternion getRotationOffset(const Scenes::Node& node,
                                                                const Math::Vector3& point) noexcept;

        /**
         * Calculates the translation offset to the given point in the given node's local space.
         *
         * @param node The node to calculate a translation offset for.
         * @param point The point to calculate the translation offset to.
         */
        [[nodiscard]] static Math::Vector3 getTranslationOffset(const Scenes::Node& node,
                                                                const Math::Vector3& point) noexcept;

        /**
         * Destructor. Takes the constraint out of its rigid bodies and the physics world.
         */
        virtual ~PhysicsConstraint();

    protected:
        /**
         * Constructor.
         */
        PhysicsConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

        /**
         * Calculates the transform to be used as the offset (i.e. "frame in"
         * parameter in Bullet terms) to the given constraint origin.
         */
        [[nodiscard]] static btTransform getTransformOffset(const Scenes::Node& node,
                                                            const Math::Vector3& origin) noexcept;

        /**
         * Calculates the center of mass in world space of the given node.
         */
        [[nodiscard]] static Math::Vector3 getWorldCenterOfMass(const Scenes::Node& node) noexcept;

        /**
         * Offsets the given vector by the given node's center of mass.
         */
        [[nodiscard]] static Math::Vector3 offsetByCenterOfMass(const Scenes::Node& node,
                                                                const Math::Vector3& v) noexcept;

        /**
         * Pointer to the one rigid body bound by this constraint.
         */
        PhysicsRigidBody* _a{nullptr};

        /**
         * Pointer to the other rigid body bound by this constraint.
         */
        PhysicsRigidBody* _b{nullptr};

        /**
         * Pointer to the Bullet constraint.
         */
        std::unique_ptr<btTypedConstraint> _constraint;

    private:
        std::uint32_t _slot{0};                   // Where the controller keeps the constraint.
        PhysicsController* _controller{nullptr};  // The controller that keeps it, once it does.
    };

}  // namespace OnePlay::Physics

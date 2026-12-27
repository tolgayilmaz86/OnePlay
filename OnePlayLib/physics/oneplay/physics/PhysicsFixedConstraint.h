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
     * Defines a constraint where two rigid bodies
     * (or one rigid body and the world) are bound together.
     *
     * This is similar in concept to parenting one node to another,
     * but can be used in specific situations for a more appropriate effect
     * Ex. for implementing sticky projectiles, etc.
     */
    class PhysicsFixedConstraint : public PhysicsGenericConstraint {
        friend class PhysicsController;

    public:
        /**
         * Creates the constraint with the arguments of one of the constructors below.
         *
         * @param key Only PhysicsController can make it.
         * @param args The arguments of that constructor.
         */
        template <typename... Args>
        explicit PhysicsFixedConstraint(Core::FactoryKey<PhysicsFixedConstraint, PhysicsController> /*key*/,
                                        Args&&... args) noexcept
            : PhysicsFixedConstraint(std::forward<Args>(args)...) {}

        /**
         * Destructor.
         */
        ~PhysicsFixedConstraint() override = default;

    protected:
        /**
         * @see PhysicsGenericConstraint
         */
        PhysicsFixedConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

        // Note: We make these functions protected to prevent usage
        // (these are public in the base class, PhysicsGenericConstraint).

        /**
         * Protected to prevent usage.
         */
        inline void setAngularLowerLimit(const Math::Vector3& limit) noexcept {
            PhysicsGenericConstraint::setAngularLowerLimit(limit);
        }

        /**
         * Protected to prevent usage.
         */
        inline void setAngularUpperLimit(const Math::Vector3& limit) noexcept {
            PhysicsGenericConstraint::setAngularUpperLimit(limit);
        }

        /**
         * Protected to prevent usage.
         */
        inline void setLinearLowerLimit(const Math::Vector3& limit) noexcept {
            PhysicsGenericConstraint::setLinearLowerLimit(limit);
        }

        /**
         * Protected to prevent usage.
         */
        inline void setLinearUpperLimit(const Math::Vector3& limit) noexcept {
            PhysicsGenericConstraint::setLinearUpperLimit(limit);
        }
    };

}  // namespace OnePlay::Physics

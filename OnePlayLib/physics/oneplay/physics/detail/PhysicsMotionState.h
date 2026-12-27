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

// Internal to the physics module: it includes Bullet's headers.

#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsCollisionObject.h>

namespace OnePlay::Physics {

    /**
     * Interface between GamePlay and Bullet to keep object transforms synchronized properly.
     *
     * @see btMotionState
     */
    class PhysicsCollisionObject::PhysicsMotionState : public btMotionState {
        friend class PhysicsConstraint;

    public:
        /**
         * Creates a physics motion state for a rigid body.
         *
         * @param node The node that contains the transformation to be associated with the motion state.
         * @param collisionObject The collision object that owns the motion state.
         * @param centerOfMassOffset The translation offset to the center of mass of the rigid body.
         */
        PhysicsMotionState(Scenes::Node* node, PhysicsCollisionObject* collisionObject,
                           const Math::Vector3* centerOfMassOffset = nullptr) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsMotionState() override = default;

        /**
         * @see btMotionState::getWorldTransform
         */
        void getWorldTransform(btTransform& transform) const noexcept override;

        /**
         * @see btMotionState::setWorldTransform
         */
        void setWorldTransform(const btTransform& transform) noexcept override;

        /**
         * Updates the motion state's world transform from the GamePlay Node object's world transform.
         */
        void updateTransformFromNode() const noexcept;

        /**
         * Sets the center of mass offset for the associated collision shape.
         */
        void setCenterOfMassOffset(const Math::Vector3& centerOfMassOffset) noexcept;

    private:
        Scenes::Node* _node;
        PhysicsCollisionObject* _collisionObject;
        btTransform _centerOfMassOffset;
        mutable btTransform _worldTransform;
    };

}  // namespace OnePlay::Physics

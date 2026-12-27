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
#include <oneplay/core/Signal.h>
#include <oneplay/math/Transform.h>
#include <oneplay/physics/BulletFwd.h>
#include <oneplay/physics/PhysicsCollisionObject.h>
#include <oneplay/physics/PhysicsRigidBody.h>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {
    /**
     * Defines a physics ghost object.
     *
     * It is a collision volume that does not participate in the physics
     * simulation but can be used the test against other phyics collision objects.
     */
    class PhysicsGhostObject : public PhysicsCollisionObject {
        friend struct CollisionObjectFactory;
        friend class PhysicsController;

    public:
        /**
         * @see PhysicsCollisionObject::getType
         */
        /** The collision object type of this class: getType() returns it, and setCollisionObject<T> creates it. */
        static constexpr PhysicsCollisionObject::Type kType = PhysicsCollisionObject::GHOST_OBJECT;

        /** @copydoc PhysicsCollisionObject::getType */
        [[nodiscard]] PhysicsCollisionObject::Type getType() const noexcept override {
            return kType;
        }

        /** @copydoc PhysicsCollisionObject::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<PhysicsGhostObject>() || PhysicsCollisionObject::isKindOf(type);
        }

        /**
         * Used to synchronize the transform between GamePlay and Bullet.
         */
        void transformChanged(Math::Transform* transform) noexcept;

        /**
         * Constructor.
         *
         * @param key Only the ghost object's own factories and setCollisionObject can make it.
         * @param node The node to attach the ghost object to.
         * @param shape The collision shape definition for the ghost object.
         * @param group Group identifier
         * @param mask Bitmask field for filtering collisions with this object.
         */
        PhysicsGhostObject(Core::FactoryKey<PhysicsGhostObject, CollisionObjectFactory> /*key*/,
                           PhysicsController& controller, Scenes::Node* node,
                           const PhysicsCollisionShape::Definition& shape, int group = kPhysicsCollisionGroupDefault,
                           int mask = kPhysicsCollisionMaskDefault) noexcept
            : PhysicsGhostObject(controller, node, shape, group, mask) {}

        /**
         * Destructor.
         */
        ~PhysicsGhostObject() override;

    protected:
        /**
         * @see PhysicsCollisionObject::getCollisionObject
         */
        [[nodiscard]] btCollisionObject* getCollisionObject() const noexcept override;

    protected:
        /**
         * Constructor for derived classes, such as PhysicsCharacter.
         *
         * @param node The node to attach the ghost object to.
         * @param shape The collision shape definition for the ghost object.
         * @param group Group identifier
         * @param mask Bitmask field for filtering collisions with this object.
         */
        PhysicsGhostObject(PhysicsController& controller, Scenes::Node* node,
                           const PhysicsCollisionShape::Definition& shape, int group = kPhysicsCollisionGroupDefault,
                           int mask = kPhysicsCollisionMaskDefault) noexcept;

        /**
         * Creates a ghost object from the specified properties object.
         *
         * @param node The node to create a ghost object for; note that the node must have
         *      a model attached to it prior to creating a ghost object for it.
         * @param properties The properties object defining the ghost object (must have namespace equal to 'ghost').
         * @return The newly created ghost object, or <code>nullptr</code> if the ghost object failed to load.
         */
        [[nodiscard]] static std::shared_ptr<PhysicsGhostObject> create(PhysicsController& controller,
                                                                        Scenes::Node* node,
                                                                        Scenes::Properties* properties) noexcept;

        /**
         * Pointer to the Bullet ghost collision object.
         */
        std::unique_ptr<btPairCachingGhostObject> _ghostObject;

        Core::ScopedConnection _nodeChanged;  // To the node's onChanged.
    };
}  // namespace OnePlay::Physics

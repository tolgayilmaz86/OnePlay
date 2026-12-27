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
#include <oneplay/core/TypeId.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/physics/BulletFwd.h>
#include <oneplay/physics/PhysicsCollisionShape.h>
#include <oneplay/scenes/NodeComponent.h>

#include <cstdint>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {

    /** Creates collision objects for setCollisionObject (NodePhysics.cpp), which may use their private constructors. */
    struct CollisionObjectFactory;
    class PhysicsConstraint;
    class PhysicsController;
    class PhysicsRigidBody;
    class PhysicsCharacter;
    class PhysicsGhostObject;
    class PhysicsVehicle;
    class PhysicsVehicleWheel;

    /** The collision group of an object that names none: Bullet's btBroadphaseProxy::DefaultFilter. */
    inline constexpr int kPhysicsCollisionGroupDefault = 1;
    /** The collision mask of an object that names none, which collides with every group: btBroadphaseProxy::AllFilter.
     */
    inline constexpr int kPhysicsCollisionMaskDefault = -1;

    /**
     * Defines the base class for all physics objects that support collision events.
     */
    class PhysicsCollisionObject : public Scenes::NodeComponent {
        friend class PhysicsController;
        friend class PhysicsConstraint;
        friend class PhysicsRigidBody;
        friend class PhysicsGhostObject;

    public:
        /**
         * Represents the different types of collision objects.
         */
        enum class Type : std::uint8_t {
            /**
             * PhysicsRigidBody type.
             */
            RIGID_BODY,

            /**
             * PhysicsCharacter type.
             */
            CHARACTER,

            /**
             * PhysicsGhostObject type.
             */
            GHOST_OBJECT,

            /**
             * PhysicsVehicle type.
             */
            VEHICLE,

            /**
             * PhysicsVehicleWheel type.
             */
            VEHICLE_WHEEL,

            /**
             * No collision object.
             */
            NONE
        };
        using enum Type;

        /**
         * Defines a pair of rigid bodies that collided (or may collide).
         */
        class CollisionPair {
        public:
            /**
             * Constructor.
             */
            CollisionPair(PhysicsCollisionObject* objectA, PhysicsCollisionObject* objectB) noexcept;

            /**
             * Less than operator (needed for use as a key in map).
             *
             * @param collisionPair The collision pair to compare.
             * @return True if this pair is "less than" the given pair; false otherwise.
             */
            [[nodiscard]] bool operator<(const CollisionPair& collisionPair) const noexcept;

            /**
             * The first object in the collision.
             */
            PhysicsCollisionObject* objectA;

            /**
             * The second object in the collision.
             */
            PhysicsCollisionObject* objectB;
        };

        /** Whether two objects began or stopped touching. */
        enum class CollisionEvent : std::uint8_t {
            Colliding,     ///< The two objects began to touch.
            NotColliding,  ///< The two objects no longer touch.
        };

        /**
         * The type of the collision signals: the event, the two objects (the pair's objects may
         * include one that was just removed from the world: compare it, do not use it), and the
         * contact points on each, in world space (zero for NotColliding).
         *
         * You may not disable physics objects from a collision callback: that removes them from the
         * physics world, which is not permitted while it updates.
         */
        using CollisionSignal = Core::Signal<PhysicsController, CollisionEvent, const CollisionPair&,
                                             const Math::Vector3&, const Math::Vector3&>;

        /**
         * Virtual destructor.
         */
        ~PhysicsCollisionObject() override;

        /** Enables or disables the object with its node. */
        void nodeEnabledChanged(bool enabled) noexcept override {
            setEnabled(enabled);
        }

        /** A rigid body that physics moves sets the node's world transform. */
        [[nodiscard]] bool drivesWorldTransform() const noexcept override {
            return !isKinematic();
        }

        /** A static rigid body keeps the node still. */
        [[nodiscard]] bool makesNodeStatic() const noexcept override {
            return isStatic();
        }

        /**
         * Returns the type of the collision object.
         */
        [[nodiscard]] virtual PhysicsCollisionObject::Type getType() const noexcept = 0;

        /**
         * Returns true if this object is of the given class, or derives from it; a character is also
         * a ghost object. Core::checkedCast and getCollisionObject<T> use it.
         *
         * @param type The class, as Core::typeId<T>().
         */
        [[nodiscard]] virtual bool isKindOf(Core::TypeId type) const noexcept {
            return type == Core::typeId<PhysicsCollisionObject>();
        }

        /**
         * Returns the type of the shape for this collision object.
         */
        [[nodiscard]] PhysicsCollisionShape::Type getShapeType() const noexcept;

        /**
         * Returns the node associated with this collision object.
         */
        [[nodiscard]] Scenes::Node* getNode() const noexcept {
            return _node;
        }

        /**
         * Returns the collision shape.
         *
         * @return The collision shape.
         */
        [[nodiscard]] PhysicsCollisionShape* getCollisionShape() const noexcept {
            return _collisionShape.get();
        }

        /**
         * Returns whether this collision object is kinematic.
         *
         * A kinematic collision object is an object that is not simulated by
         * the physics system and instead has its transform driven manually.
         *
         * @return true if the collision object is kinematic.
         */
        [[nodiscard]] bool isKinematic() const noexcept;

        /**
         * Returns whether this collision object is static.
         *
         * A static collision object is not simulated by the physics system and cannot be
         * transformed once created.
         *
         * @return true if the collision object is static.
         */
        [[nodiscard]] bool isStatic() const noexcept;

        /**
         * Returns whether this collision object is dynamic.
         *
         * A dynamic collision object is simulated entirely by the physics system,
         * such as with dynamic rigid bodies.
         *
         * @return true if the collision object is dynamic.
         */
        [[nodiscard]] bool isDynamic() const noexcept;

        /**
         * Check if the collision object is enabled.
         *
         * @return true if the collision object is enabled.
         */
        [[nodiscard]] bool isEnabled() const noexcept {
            return _enabled;
        }

        /**
         * Sets the collision object to be enabled or disabled.
         *
         * @param enable true enables the collision object, false disables it.
         */
        void setEnabled(bool enable) noexcept;

        /**
         * Returns the signal for this object's collisions: with any object, or only with other.
         * Connect to it right away, and keep the connection for as long as you listen; the physics
         * controller tests only the collisions someone listens to.
         *
         *     _scored = getCollisionObject(*hoop)->onCollision().connect<&Court::hoopTouched>(*this);
         *
         * @param other The other object, or nullptr for collisions with any object.
         */
        [[nodiscard]] CollisionSignal& onCollision(PhysicsCollisionObject* other = nullptr) noexcept;

        /**
         * Checks if this collision object collides with the given object.
         *
         * @param object The collision object to test for collision with.
         *
         * @return true if this object collides with the specified one; false otherwise.
         */
        [[nodiscard]] bool collidesWith(PhysicsCollisionObject* object) const noexcept;

    protected:
        /**
         * Constructor.
         */
        PhysicsCollisionObject(PhysicsController& controller, Scenes::Node* node,
                               int group = kPhysicsCollisionGroupDefault,
                               int mask = kPhysicsCollisionMaskDefault) noexcept;

        /**
         * Returns the Bullet Physics collision object.
         *
         * @return The Bullet collision object.
         */
        [[nodiscard]] virtual btCollisionObject* getCollisionObject() const noexcept = 0;

        /**
         * Pointer to Node contained by this collision object.
         */
        Scenes::Node* _node{nullptr};

        /**
         * The physics controller whose world holds the object. It outlives the object.
         */
        PhysicsController& _controller;

        /**
         * Returns the controller's Bullet world, or nullptr outside its initialize and finalize.
         */
        [[nodiscard]] btDynamicsWorld* getWorld() const noexcept;

        /**
         * Adds the object to the controller's world.
         */
        void addToWorld() noexcept;

        /**
         * Takes the object out of the controller's world.
         *
         * @param removeCollisions Whether to forget the collisions it had.
         */
        void removeFromWorld(bool removeCollisions) noexcept;

        /**
         * Makes a collision shape for a node, from its definition.
         *
         * @param node The node.
         * @param shape The shape's definition.
         * @param centerOfMassOffset Set to the offset of the center of mass.
         * @param dynamic Whether the object moves.
         * @return The shape.
         */
        [[nodiscard]] PhysicsCollisionShapePtr createShape(Scenes::Node* node,
                                                           const PhysicsCollisionShape::Definition& shape,
                                                           Math::Vector3* centerOfMassOffset, bool dynamic) noexcept;

        /**
         * Returns the collision object of a Bullet object in the controller's world.
         *
         * @param object The Bullet object.
         * @return The collision object, or nullptr.
         */
        [[nodiscard]] PhysicsCollisionObject* findCollisionObject(const btCollisionObject* object) const noexcept;

        /**
         * Destroys a constraint in the controller.
         *
         * @param constraint The constraint.
         */
        void destroyConstraint(PhysicsConstraint& constraint) noexcept;

        /**
         * The PhysicsCollisionObject's collision shape.
         */
        PhysicsCollisionShapePtr _collisionShape;

        /**
         * If the collision object is enabled or not.
         */
        bool _enabled{true};

    private:
        /**
         * Keeps the transforms of the node and the Bullet object in step (detail/PhysicsMotionState.h).
         */
        class PhysicsMotionState;

        /**
         * The PhysicsCollisionObject's motion state.
         */
        std::unique_ptr<PhysicsMotionState> _motionState;

        /**
         * Group identifier and the bitmask for collision filtering.
         */
        int _group{kPhysicsCollisionGroupDefault};
        int _mask{kPhysicsCollisionMaskDefault};
    };

}  // namespace OnePlay::Physics

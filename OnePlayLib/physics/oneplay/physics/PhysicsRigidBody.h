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
#include <oneplay/graphics/Mesh.h>
#include <oneplay/math/Transform.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/physics/BulletFwd.h>
#include <oneplay/physics/PhysicsCollisionObject.h>
#include <oneplay/physics/PhysicsConstraint.h>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {

    class PhysicsConstraint;

    /**
     * Defines a class for physics rigid bodies.
     *
     * A rigid body can receive forces and torque to make your objects react to other collision
     * objects around it.
     */
    class PhysicsRigidBody final : public PhysicsCollisionObject {
        friend struct CollisionObjectFactory;
        friend class PhysicsCharacter;
        friend class PhysicsVehicle;
        friend class PhysicsVehicleWheel;
        friend class PhysicsConstraint;
        friend class PhysicsController;
        friend class PhysicsFixedConstraint;
        friend class PhysicsGenericConstraint;
        friend class PhysicsHingeConstraint;
        friend class PhysicsSocketConstraint;
        friend class PhysicsSpringConstraint;

    public:
        /**
         * Rigid body construction parameters.
         */
        struct Parameters {
            /**
             * The mass of the rigid body, in kilograms.
             */
            float mass;

            /**
             * The friction of the rigid body (non-zero values give best simulation results).
             */
            float friction;

            /**
             * The restitution of the rigid body (this controls the bounciness of
             * the rigid body; use zero for best simulation results).
             */
            float restitution;

            /**
             * The percentage of linear velocity lost per second (between 0.0 and 1.0).
             */
            float linearDamping;

            /**
             * The percentage of angular velocity lost per second (between 0.0 and 1.0).
             */
            float angularDamping;

            /**
             * Whether the rigid body is kinematic.
             */
            bool kinematic;

            /**
             * The anisotropic friction term for the rigid body.
             */
            Math::Vector3 anisotropicFriction;

            /**
             * Linear factor for the rigid body. x, y, z coordinates correspond to world
             * space motion along these axes. Use 1.0 to allow or 0.0 to disallow motion
             * along certain axis.
             */
            Math::Vector3 linearFactor;

            /**
             * Angular factor for the rigid body. x, y, z coordinates correspond to world
             * space rotation along these axes. Use 1.0 to allow or 0.0 to disallow rotation
             * along certain axis.
             */
            Math::Vector3 angularFactor;

            /**
             * Constructor.
             */
            Parameters() noexcept
                : mass(0.0f)
                , friction(0.5f)
                , restitution(0.0f)
                , linearDamping(0.0f)
                , angularDamping(0.0f)
                , kinematic(false)
                , anisotropicFriction(Math::Vector3::one())
                , linearFactor(Math::Vector3::one())
                , angularFactor(Math::Vector3::one()) {}

            /**
             * Constructor.
             */
            explicit Parameters(float mass, float friction = 0.5f, float restitution = 0.0f, float linearDamping = 0.0f,
                                float angularDamping = 0.0f, bool kinematic = false,
                                const Math::Vector3& anisotropicFriction = Math::Vector3::one(),
                                const Math::Vector3& linearFactor = Math::Vector3::one(),
                                const Math::Vector3& angularFactor = Math::Vector3::one()) noexcept
                : mass(mass)
                , friction(friction)
                , restitution(restitution)
                , linearDamping(linearDamping)
                , angularDamping(angularDamping)
                , kinematic(kinematic)
                , anisotropicFriction(anisotropicFriction)
                , linearFactor(linearFactor)
                , angularFactor(angularFactor) {}
        };

        /**
         * @see PhysicsCollisionObject::getType
         */
        /** The collision object type of this class: getType() returns it, and setCollisionObject<T> creates it. */
        static constexpr PhysicsCollisionObject::Type kType = PhysicsCollisionObject::RIGID_BODY;

        /** @copydoc PhysicsCollisionObject::getType */
        [[nodiscard]] PhysicsCollisionObject::Type getType() const noexcept override {
            return kType;
        }

        /** @copydoc PhysicsCollisionObject::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<PhysicsRigidBody>() || PhysicsCollisionObject::isKindOf(type);
        }

        /**
         * Gets the rigid body's mass.
         *
         * @return The mass.
         */
        [[nodiscard]] inline float getMass() const noexcept {
            return _mass;
        }

        /**
         * Gets the rigid body's friction.
         *
         * @return The friction.
         */
        [[nodiscard]] float getFriction() const noexcept;

        /**
         * Sets the rigid body's friction.
         *
         * @param friction The friction.
         */
        void setFriction(float friction) noexcept;

        /**
         * Gets the rigid body's restitution.
         *
         * @return The restitution.
         */
        [[nodiscard]] float getRestitution() const noexcept;

        /**
         * Sets the rigid body's restitution (or bounciness).
         *
         * @param restitution The restitution.
         */
        void setRestitution(float restitution) noexcept;

        /**
         * Gets the rigid body's linear damping.
         *
         * @return The linear damping.
         */
        [[nodiscard]] float getLinearDamping() const noexcept;

        /**
         * Gets the rigid body's angular damping.
         *
         * @return The angular damping.
         */
        [[nodiscard]] float getAngularDamping() const noexcept;

        /**
         * Sets the rigid body's linear and angular damping.
         *
         * @param linearDamping The linear damping; between 0.0 (minimum) and 1.0 (maximum).
         * @param angularDamping The angular damping; between 0.0 (minimum) and 1.0 (maximum).
         */
        void setDamping(float linearDamping, float angularDamping) noexcept;

        /**
         * Gets the rigid body's linear velocity.
         *
         * @return The linear velocity.
         */
        [[nodiscard]] Math::Vector3 getLinearVelocity() const noexcept;

        /**
         * Sets the rigid body's linear velocity.
         *
         * @param velocity The linear velocity.
         */
        void setLinearVelocity(const Math::Vector3& velocity) noexcept;

        /**
         * Sets the rigid body's linear velocity.
         *
         * @param x The x coordinate of the linear velocity vector.
         * @param y The y coordinate of the linear velocity vector.
         * @param z The z coordinate of the linear velocity vector.
         */
        void setLinearVelocity(float x, float y, float z) noexcept;

        /**
         * Gets the rigid body's angular velocity.
         *
         * @return The angular velocity.
         */
        [[nodiscard]] Math::Vector3 getAngularVelocity() const noexcept;

        /**
         * Sets the rigid body's angular velocity.
         *
         * @param velocity The angular velocity.
         */
        void setAngularVelocity(const Math::Vector3& velocity) noexcept;

        /**
         * Sets the rigid body's angular velocity.
         *
         * @param x The x coordinate of the angular velocity vector.
         * @param y The y coordinate of the angular velocity vector.
         * @param z The z coordinate of the angular velocity vector.
         */
        void setAngularVelocity(float x, float y, float z) noexcept;

        /**
         * Gets the rigid body's anisotropic friction.
         *
         * @return The anisotropic friction.
         */
        [[nodiscard]] Math::Vector3 getAnisotropicFriction() const noexcept;

        /**
         * Sets the rigid body's anisotropic friction.
         *
         * @param friction The anisotropic friction.
         */
        void setAnisotropicFriction(const Math::Vector3& friction) noexcept;

        /**
         * Sets the rigid body's anisotropic friction.
         *
         * @param x The x coordinate of the anisotropic friction.
         * @param y The y coordinate of the anisotropic friction.
         * @param z The z coordinate of the anisotropic friction.
         */
        void setAnisotropicFriction(float x, float y, float z) noexcept;

        /**
         * Gets the gravity that affects the rigid body (this can
         * be different from the global gravity; @see setGravity(Vector3)).
         *
         * @return The gravity.
         */
        [[nodiscard]] Math::Vector3 getGravity() const noexcept;

        /**
         * Sets the rigid body's gravity (this overrides the global gravity for this rigid body).
         *
         * @param gravity The gravity.
         */
        void setGravity(const Math::Vector3& gravity) noexcept;

        /**
         * Sets the rigid body's gravity (this overrides the global gravity for this rigid body).
         *
         * @param x The x coordinate of the gravity vector.
         * @param y The y coordinate of the gravity vector.
         * @param z The z coordinate of the gravity vector.
         */
        void setGravity(float x, float y, float z) noexcept;

        /**
         * Gets the rigid body's angular factor.
         *
         * @return The angular factor.
         */
        [[nodiscard]] Math::Vector3 getAngularFactor() const noexcept;

        /**
         * Sets the rigid body's angular factor.  x, y, z coordinates correspond to world
         * space rotation along these axes. Use 1.0 to allow or 0.0 to disallow rotation
         * along certain axis.
         *
         * @param angularFactor angular factor vector
         */
        void setAngularFactor(const Math::Vector3& angularFactor) noexcept;

        /**
         * Sets the rigid body's angular factor.  x, y, z coordinates correspond to world
         * space rotation along these axes. Use 1.0 to allow or 0.0 to disallow rotation
         * along certain axis.
         *
         * @param x The x coordinate of the angular factor vector.
         * @param y The y coordinate of the angular factor vector.
         * @param z The z coordinate of the angular factor vector.
         */
        void setAngularFactor(float x, float y, float z) noexcept;

        /**
         * Gets the rigid body's linear factor.
         *
         * @return The linear factor.
         */
        [[nodiscard]] Math::Vector3 getLinearFactor() const noexcept;

        /**
         * Sets the rigid body's linear factor.  x, y, z coordinates correspond to world
         * space motion along these axes. Use 1.0 to allow or 0.0 to disallow motion
         * along certain axis.
         *
         * @param linearFactor linear factor vector
         */
        void setLinearFactor(const Math::Vector3& angularFactor) noexcept;

        /**
         * Sets the rigid body's linear factor.  x, y, z coordinates correspond to world
         * space motion along these axes. Use 1.0 to allow or 0.0 to disallow motion
         * along certain axis.
         *
         * @param x The x coordinate of the linear factor vector.
         * @param y The y coordinate of the linear factor vector.
         * @param z The z coordinate of the linear factor vector.
         */
        void setLinearFactor(float x, float y, float z) noexcept;

        /**
         * Sets whether the rigid body is a kinematic rigid body or not.
         *
         * @param kinematic Whether the rigid body is kinematic or not.
         */
        void setKinematic(bool kinematic) noexcept;

        /**
         * Sets whether the rigid body is enabled or disabled in the physics world.
         *
         * @param enable true enables the collision object, false disables it.
         */
        void setEnabled(bool enable) noexcept;

        /**
         * Gets the height at the given point (only for rigid bodies of type HEIGHTFIELD).
         *
         * @param x The x position, in world space.
         * @param z The z position, in world space.
         * @return The height at the given point, or zero if this is not a heightfield rigid body.
         */
        [[nodiscard]] float getHeight(float x, float z) const noexcept;

        /**
         * Gets whether the rigid body is a static rigid body or not.
         *
         * @return Whether the rigid body is static.
         */
        [[nodiscard]] bool isStatic() const noexcept;

        /**
         * Applies the given force to the rigid body (optionally, from the given relative position).
         * Note that the total force applied depends on the duration of the next frame.
         * If you want to apply an "impulse" irrespective of the frame duration, consider using applyImpulse.
         *
         * @param force The force to be applied.
         * @param relativePosition The relative position from which to apply the force.
         */
        void applyForce(const Math::Vector3& force, const Math::Vector3* relativePosition = nullptr) noexcept;

        /**
         * Applies the given force impulse to the rigid body (optionally, from the given relative position).
         *
         * @param impulse The force impulse to be applied.
         * @param relativePosition The relative position from which to apply the force.
         */
        void applyImpulse(const Math::Vector3& impulse, const Math::Vector3* relativePosition = nullptr) noexcept;

        /**
         * Applies the given torque to the rigid body.
         *
         * @param torque The torque to be applied.
         */
        void applyTorque(const Math::Vector3& torque) noexcept;

        /**
         * Applies the given torque impulse to the rigid body.
         *
         * @param torque The torque impulse to be applied.
         */
        void applyTorqueImpulse(const Math::Vector3& torque) noexcept;

        /**
         * Creates a rigid body.
         *
         * @param key Only the rigid body's own factories and setCollisionObject can make it.
         * @param node The node to create a rigid body for; note that the node must have
         *      a model attached to it prior to creating a rigid body for it.
         * @param shape The rigid body shape construction information.
         * @param parameters The rigid body construction parameters.
         * @param group Group identifier
         * @param mask Bitmask field for filtering collisions with this object.
         */
        PhysicsRigidBody(Core::FactoryKey<PhysicsRigidBody, CollisionObjectFactory> key, PhysicsController& controller,
                         Scenes::Node* node, const PhysicsCollisionShape::Definition& shape,
                         const Parameters& parameters, int group = kPhysicsCollisionGroupDefault,
                         int mask = kPhysicsCollisionMaskDefault) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsRigidBody() override;

    protected:
        /**
         * @see PhysicsCollisionObject::getCollisionObject
         */
        [[nodiscard]] btCollisionObject* getCollisionObject() const noexcept override;

    private:
        /**
         * Private copy constructor to disallow copying.
         */
        PhysicsRigidBody(const PhysicsRigidBody& body) noexcept;

        /**
         * Creates a rigid body from the specified properties object.
         *
         * @param node The node to create a rigid body for; note that the node must have a model attached
         * to it prior to creating a rigid body for it.
         * @param properties The properties object defining the rigid body.
         * @param nspace The namespace expected (default is "RIGID_BODY").
         * @return The newly created rigid body, or <code>nullptr</code> if the rigid body failed to load.
         */
        [[nodiscard]] static std::shared_ptr<PhysicsRigidBody> create(
            PhysicsController& controller, Scenes::Node* node, Scenes::Properties* properties,
            const std::string& nspace = "RIGID_BODY") noexcept;

        // Adds a constraint to this rigid body.
        void addConstraint(PhysicsConstraint* constraint) noexcept;

        // Removes a constraint from this rigid body (used by the constraint destructor).
        void removeConstraint(PhysicsConstraint* constraint) noexcept;

        // Whether or not the rigid body supports constraints fully.
        [[nodiscard]] bool supportsConstraints() noexcept;

        // Used for implementing getHeight() when the heightfield has a transform that can change.
        void transformChanged(Math::Transform* transform) noexcept;

        std::unique_ptr<btRigidBody> _body;
        float _mass{0.0f};
        std::vector<PhysicsConstraint*> _constraints;  // Owned by the physics controller.
        bool _inDestructor{false};

        Core::ScopedConnection _nodeChanged;  // To the node's onChanged, for a heightfield.
    };

}  // namespace OnePlay::Physics

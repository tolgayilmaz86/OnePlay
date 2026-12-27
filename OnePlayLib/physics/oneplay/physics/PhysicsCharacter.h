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
#include <oneplay/core/InPlacePimpl.h>
#include <oneplay/physics/BulletFwd.h>
#include <oneplay/physics/PhysicsGhostObject.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Properties.h>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {
    /**
     * Defines a physics controller class for a game character.
     *
     * This can be used to control the movements and collisions of a character
     * in a game. It interacts with the Physics system to apply gravity and handle
     * collisions, however dynamics are not applied to the character directly by the
     * physics system. Instead, the character's movement is controlled directly by the
     * PhysicsCharacter class. This results in a more responsive and typical game
     * character than would be possible if trying to move a character by applying
     * physical simulation with forces.
     */
    class PhysicsCharacter final : public PhysicsGhostObject {
        friend struct CollisionObjectFactory;

    public:
        /**
         * @see PhysicsCollisionObject::getType
         */
        /** The collision object type of this class: getType() returns it, and setCollisionObject<T> creates it. */
        static constexpr PhysicsCollisionObject::Type kType = PhysicsCollisionObject::CHARACTER;

        /** @copydoc PhysicsCollisionObject::getType */
        [[nodiscard]] PhysicsCollisionObject::Type getType() const noexcept override {
            return kType;
        }

        /** @copydoc PhysicsCollisionObject::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<PhysicsCharacter>() || PhysicsGhostObject::isKindOf(type);
        }

        /**
         * Returns whether physics simulation is enabled for the physics character.
         *
         * @return true if physics simulation is enabled, false otherwise.
         *
         * @see setPhysicsEnabled(bool)
         */
        [[nodiscard]] bool isPhysicsEnabled() const noexcept {
            return _physicsEnabled;
        }

        /**
         * Enables or disables physics simulation for the character.
         *
         * When physics simulation is enabled (default), the physics character automatically
         * responds to collisions in the physics world. For example, the character will
         * automatically slide along walls, step up stairs, react to gravity, etc.
         *
         * When disabled, the character will not have any physics applied on it and will
         * therefore be allowed to walk through walls, ceiling, floors, other objects, etc.
         *
         * @param enabled true to enable physics simulation, false otherwise.
         */
        void setPhysicsEnabled(bool enabled) noexcept {
            _physicsEnabled = enabled;
        }

        /**
         * Returns the maximum step height for the character.
         *
         * @return The maximum step height.
         */
        [[nodiscard]] float getMaxStepHeight() const noexcept {
            return _stepHeight;
        }

        /**
         * Sets the maximum step height for the character.
         *
         * @param height The maximum step height.
         */
        void setMaxStepHeight(float height) noexcept {
            _stepHeight = height;
        }

        /**
         * Returns the maximum slope angle for the character.
         *
         * The maximum slope angle determines the maximum angle of terrain
         * that the character can walk on. Slopes with an angle larger
         * than the specified angle will not allow the character to move on.
         *
         * @return The maximum slope angle.
         */
        [[nodiscard]] Math::Radians getMaxSlopeAngle() const noexcept {
            return _slopeAngle;
        }

        /**
         * Sets the maximum slope angle.
         *
         * @param angle The maximum slope angle, e.g. 45_deg.
         */
        void setMaxSlopeAngle(Math::Radians angle) noexcept;

        /**
         * Sets the velocity of the character.
         *
         * Calling this function sets the velocity (speed and direction) for the character.
         * The velocity is maintained until this method is called again. The final velocity
         * of the character is determined by product of the current velocity, right and
         * forward vectors.
         *
         * @param velocity Movement velocity.
         */
        void setVelocity(const Math::Vector3& velocity) noexcept;

        /**
         * Sets the velocity of the character.
         *
         * Calling this function sets the velocity (speed and direction) for the character.
         * The velocity is maintained until this method is called again. The final velocity
         * of the character is determined by product of the current velocity, right and
         * forward vectors.
         *
         * @param x The x coordinate of the velocity vector.
         * @param y The y coordinate of the velocity vector.
         * @param z The z coordinate of the velocity vector.
         */
        void setVelocity(float x, float y, float z) noexcept;

        /**
         * Resets the internal velocity state which brings the character to an immediate stop
         *
         */
        void resetVelocityState() noexcept;

        /**
         * Rotates the character.
         *
         * @param axis Axis of rotation.
         * @param angle The angle to rotate by.
         */
        void rotate(const Math::Vector3& axis, Math::Radians angle) noexcept;

        /**
         * Rotates the character.
         *
         * @param rotation Quaternion representing the rotation to apply.
         */
        void rotate(const Math::Quaternion& rotation) noexcept;

        /**
         * Sets the rotation of the character.
         *
         * @param axis Axis of rotation.
         * @param angle The angle of rotation.
         */
        void setRotation(const Math::Vector3& axis, Math::Radians angle) noexcept;

        /**
         * Sets the rotation of the character.
         *
         * @param rotation Quaternion representing the new rotation.
         */
        void setRotation(const Math::Quaternion& rotation) noexcept;

        /**
         * Moves the character forward with the given velocity vector.
         *
         * The forward velocity is defined by the character's current orientation
         * (it is the forward vector from the character's current world transform).
         *
         * Note that a negative velocity (i.e. -1.0f) will move the character backwards.
         *
         * @param velocity Optional velocity modifier.
         */
        void setForwardVelocity(float velocity = 1.0f) noexcept {
            _forwardVelocity = velocity;
        }

        /**
         * Moves the character right with the given velocity vector.
         *
         * The right velocity is defined by the character's current orientation
         * (it is the right vector from the character's current world transform).
         *
         * Note that a negative velocity (i.e. -1.0f) will move the character left.
         *
         * @param velocity Optional velocity modifier.
         */
        void setRightVelocity(float velocity = 1.0f) noexcept {
            _rightVelocity = velocity;
        }

        /**
         * Returns the current velocity of the character.
         *
         * @return The current velocity.
         */
        [[nodiscard]] Math::Vector3 getCurrentVelocity() const noexcept;

        /**
         * Causes the character to jump to the specified height.
         *
         * @param height The amount to jump.
         * @param force Set true to force the character to jump even if vertical velocity is non-zero
         */
        void jump(float height, bool force = false) noexcept;

        /**
         * Creates a new PhysicsCharacter.
         *
         * @param key Only the character's own factories and setCollisionObject can make it.
         * @param node Scene node that represents the character.
         * @param shape Physics collision shape definition.
         * @param mass The mass of the character.
         * @param group Group identifier
         * @param mask Bitmask field for filtering collisions with this object.
         */
        PhysicsCharacter(Core::FactoryKey<PhysicsCharacter, CollisionObjectFactory> key, PhysicsController& controller,
                         Scenes::Node* node, const PhysicsCollisionShape::Definition& shape, float mass,
                         int group = kPhysicsCollisionGroupDefault, int mask = kPhysicsCollisionMaskDefault) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsCharacter() override;

    protected:
        /**
         * @see PhysicsCollisionObject::getCollisionObject
         */
        [[nodiscard]] btCollisionObject* getCollisionObject() const noexcept override;

    private:
        /**
         * Creates a physics character from the specified properties object.
         *
         * @param node The node to create a physics character for; note that the node must have
         *      a model attached to it prior to creating a physics character for it.
         * @param properties The properties object defining the physics character (must have namespace
         * equal to 'character').
         * @return The newly created physics character, or <code>nullptr</code> if the physics character
         * failed to load.
         */
        [[nodiscard]] static std::shared_ptr<PhysicsCharacter> create(PhysicsController& controller, Scenes::Node* node,
                                                                      Scenes::Properties* properties) noexcept;

        void updateCurrentVelocity() noexcept;

        // Bullet's btScalar is float in the engine's builds (PhysicsCharacter.cpp checks).
        void stepUp(btCollisionWorld* collisionWorld, float time) noexcept;

        void stepDown(btCollisionWorld* collisionWorld, float time) noexcept;

        void stepForwardAndStrafe(btCollisionWorld* collisionWorld, float time) noexcept;

        void updateTargetPositionFromCollision(btVector3& targetPosition, const btVector3& collisionNormal) noexcept;

        [[nodiscard]] bool fixCollision(btCollisionWorld* world) noexcept;

        /**
         * Hides the callback interfaces within the PhysicsCharacter.
         */
        class ActionInterface;

        /**
         * The character's Bullet state: its velocities, contacts and the action the world calls it back with.
         */
        struct Impl;

        void updateAction(btCollisionWorld* collisionWorld, float deltaTimeStep) noexcept;

        // Room for Impl on every platform (InPlacePimpl checks it where Impl is defined).
        static constexpr std::size_t _kImplSize = 160;  // 144 bytes on 64-bit MSVC
        static constexpr std::size_t _kImplAlign = 16;

        float _forwardVelocity{0.0f};
        float _rightVelocity{0.0f};
        bool _colliding{false};
        float _stepHeight{0.1f};
        Math::Radians _slopeAngle;
        float _cosSlopeAngle{1.0f};
        bool _physicsEnabled{true};
        float _mass{1.0f};
        Core::InPlacePimpl<Impl, _kImplSize, _kImplAlign> _impl;
    };

}  // namespace OnePlay::Physics

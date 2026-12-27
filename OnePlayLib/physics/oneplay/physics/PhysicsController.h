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
#include <oneplay/core/Signal.h>
#include <oneplay/framework/Module.h>
#include <oneplay/graphics/HeightField.h>
#include <oneplay/graphics/MeshBatch.h>
#include <oneplay/physics/BulletFwd.h>
#include <oneplay/physics/PhysicsCollisionObject.h>
#include <oneplay/physics/PhysicsConstraint.h>
#include <oneplay/physics/PhysicsFixedConstraint.h>
#include <oneplay/physics/PhysicsGenericConstraint.h>
#include <oneplay/physics/PhysicsHingeConstraint.h>
#include <oneplay/physics/PhysicsSocketConstraint.h>
#include <oneplay/physics/PhysicsSpringConstraint.h>

#include <optional>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Physics {

    ///@brief Class for controlling game physics.
    class PhysicsController final : public Framework::Module {
        friend class PhysicsConstraint;
        friend class PhysicsCollisionObject;  // for itself and the kinds of object (its protected functions)

    public:
        /** Whether anything in the physics world moves. */
        enum class Status : std::uint8_t {
            Activated,    ///< At least one object moves, after none did.
            Deactivated,  ///< No object moves any more.
        };

        /**
         * Sent when the world's status changes: when something starts to move, and when everything
         * has come to rest. Connect to it, and keep the connection for as long as you listen.
         */
        Core::Signal<PhysicsController, Status> onStatusChanged;

        /**
         * Structure that stores hit test results for ray and sweep tests.
         */
        struct HitResult {
            /**
             * The collision object that was hit.
             */
            PhysicsCollisionObject* object{nullptr};

            /**
             * The point where the collision occurred, in world space.
             */
            Math::Vector3 point;

            /**
             * The fraction (0-1) of the test distance to the collision point.
             */
            float fraction{0.0f};

            /**
             * The normal vector of the collision surface, in world space.
             */
            Math::Vector3 normal;
        };

        /**
         * Class that can be overridden to provide custom hit test filters for ray
         * and sweep tests.
         *
         * The default implementation of this class returns only the closest object
         * that intersects a ray of volume.
         */
        class HitFilter {
        public:
            /**
             * Constructor.
             */
            HitFilter() = default;

            /**
             * Virtual destructor.
             */
            virtual ~HitFilter() = default;

            /**
             * Called before performing a hit test with an object to determine
             * whether or not the object should be tested.
             *
             * @param object Object to be queried.
             *
             * @return True if the object should be filtered out, or false to include the object in the
             * test (default).
             */
            [[nodiscard]] virtual bool filter(PhysicsCollisionObject* object) noexcept {
                return false;
            };

            /**
             * Called when a ray or sweep test collides with a collision object.
             *
             * Each collision object that is hit during the ray or sweep test is passed
             * to this method, along with details of the hit result. Returning true to
             * this method will continue with normal hit test processing, where only
             * closer objects are returned. Returning false results in this method being
             * called for all objects that intersect the ray or volume.
             *
             * @param result HitResult object containing information about the hit.
             *
             * @return True (default) to continue with default behavior where closer
             *      objects are processed, false to process all intersecting objects.
             */
            [[nodiscard]] virtual bool hit(const HitResult& result) noexcept {
                return true;
            };
        };

        /**
         * Creates a fixed constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         * @return A handle to the new PhysicsFixedConstraint, or an invalid one if a rigid body cannot be constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsFixedConstraint> createFixedConstraint(
            PhysicsRigidBody* a, PhysicsRigidBody* b = nullptr) noexcept;

        /**
         * Creates a generic constraint so that the rigid body (or bodies) is
         * (are) constrained to its (their) current world position(s).
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         * @return A handle to the new PhysicsGenericConstraint, or an invalid one if a rigid body cannot be
         * constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsGenericConstraint> createGenericConstraint(
            PhysicsRigidBody* a, PhysicsRigidBody* b = nullptr) noexcept;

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
         * @return A handle to the new PhysicsGenericConstraint, or an invalid one if a rigid body cannot be
         * constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsGenericConstraint> createGenericConstraint(
            PhysicsRigidBody* a, const Math::Quaternion& rotationOffsetA, const Math::Vector3& translationOffsetA,
            PhysicsRigidBody* b = nullptr, const Math::Quaternion& rotationOffsetB = Math::Quaternion(),
            const Math::Vector3& translationOffsetB = Math::Vector3()) noexcept;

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
         * @return A handle to the new PhysicsHingeConstraint, or an invalid one if a rigid body cannot be constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsHingeConstraint> createHingeConstraint(
            PhysicsRigidBody* a, const Math::Quaternion& rotationOffsetA, const Math::Vector3& translationOffsetA,
            PhysicsRigidBody* b = nullptr, const Math::Quaternion& rotationOffsetB = Math::Quaternion(),
            const Math::Vector3& translationOffsetB = Math::Vector3()) noexcept;

        /**
         * Creates a socket constraint so that the rigid body (or bodies) is
         * (are) constrained using its (their) current world position(s) for
         * the translation offset(s) to the constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         * @return A handle to the new PhysicsSocketConstraint, or an invalid one if a rigid body cannot be constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsSocketConstraint> createSocketConstraint(
            PhysicsRigidBody* a, PhysicsRigidBody* b = nullptr) noexcept;

        /**
         * Creates a socket constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param translationOffsetA The translation offset for the first rigid body
         *      (in its local space) with respect to the constraint joint.
         * @param b The second rigid body to constrain (optional).
         * @param translationOffsetB The translation offset for the second rigid body
         *      (in its local space) with respect to the constraint joint (optional).
         * @return A handle to the new PhysicsSocketConstraint, or an invalid one if a rigid body cannot be constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsSocketConstraint> createSocketConstraint(
            PhysicsRigidBody* a, const Math::Vector3& translationOffsetA, PhysicsRigidBody* b = nullptr,
            const Math::Vector3& translationOffsetB = Math::Vector3()) noexcept;

        /**
         * Creates a spring constraint so that the rigid body (or bodies) is
         * (are) constrained using its (their) current world position(s) for
         * the translation offset(s) to the constraint.
         *
         * @param a The first (possibly only) rigid body to constrain. If this is the only rigid
         *      body specified the constraint applies between it and the global physics world object.
         * @param b The second rigid body to constrain (optional).
         * @return A handle to the new PhysicsSpringConstraint, or an invalid one if a rigid body cannot be constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsSpringConstraint> createSpringConstraint(
            PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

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
         * @return A handle to the new PhysicsSpringConstraint, or an invalid one if a rigid body cannot be constrained.
         */
        [[nodiscard]] PhysicsConstraintHandle<PhysicsSpringConstraint> createSpringConstraint(
            PhysicsRigidBody* a, const Math::Quaternion& rotationOffsetA, const Math::Vector3& translationOffsetA,
            PhysicsRigidBody* b, const Math::Quaternion& rotationOffsetB,
            const Math::Vector3& translationOffsetB) noexcept;

        /**
         * Returns the constraint a handle refers to.
         *
         * @param handle The handle create*Constraint returned.
         *
         * @return The constraint, or nullptr if the handle is stale or invalid.
         */
        template <std::derived_from<PhysicsConstraint> T>
        [[nodiscard]] T* getConstraint(PhysicsConstraintHandle<T> handle) const noexcept {
            return static_cast<T*>(findConstraint(handle.index, handle.version));
        }

        /**
         * Destroys the constraint a handle refers to, and takes it out of its rigid bodies and the
         * world. A stale or invalid handle is ignored.
         *
         * @param handle The handle create*Constraint returned.
         */
        template <std::derived_from<PhysicsConstraint> T>
        void destroyConstraint(PhysicsConstraintHandle<T> handle) noexcept {
            destroyConstraint(handle.index, handle.version);
        }

        /**
         * Gets the gravity vector for the simulated physics world.
         *
         * @return The gravity vector.
         */
        [[nodiscard]] const Math::Vector3& getGravity() const noexcept {
            return _gravity;
        };

        /**
         * Sets the gravity vector for the simulated physics world.
         *
         * @param gravity The gravity vector.
         */
        void setGravity(const Math::Vector3& gravity) noexcept;

        /**
         * Draws debugging information (rigid body outlines, etc.) using the given view projection matrix.
         *
         * @param viewProjection The view projection matrix to use when drawing.
         */
        void drawDebug(const Math::Matrix& viewProjection) noexcept;

        /**
         * Performs a ray test on the physics world.
         *
         * @param ray The ray to test intersection with.
         * @param distance How far along the given ray to test for intersections.
         * @param filter Optional filter pointer used to control which objects are tested.
         *
         * @return The hit, or no value if the ray did not collide with a physics object.
         * When using a default (or no) filter, this is always the closest object hit. Otherwise,
         * if using a custom filter, it is the last object passed to the HitFilter::hit method
         * (which is not necessarily the closest or furthest).
         */
        [[nodiscard]] std::optional<HitResult> rayTest(const Graphics::Ray& ray, float distance,
                                                       PhysicsController::HitFilter* filter = nullptr) noexcept;

        /**
         * Performs a sweep test of the given collision object on the physics world.
         *
         * The start position of the sweep test is defined by the current world position
         * of the specified collision object.
         *
         * @param object The collision object to test.
         * @param endPosition The end position of the sweep test, in world space.
         * @param filter Optional filter pointer used to control which objects are tested.
         *
         * @return The hit, or no value if the object does not intersect any other physics object.
         * When using a default (or no) filter, this is always the closest object hit. Otherwise,
         * if using a custom filter, it is the last object passed to the HitFilter::hit method
         * (which is not necessarily the closest or furthest).
         */
        [[nodiscard]] std::optional<HitResult> sweepTest(PhysicsCollisionObject* object,
                                                         const Math::Vector3& endPosition,
                                                         PhysicsController::HitFilter* filter = nullptr) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsController() override;

        /**
         * Constructor.
         */
        PhysicsController() noexcept;

    private:
        /**
         * Internal class used to integrate with Bullet collision callbacks.
         */
        class CollisionCallback;

        // Internal constants for the collision status cache.
        static constexpr int _kDirty = 0x01;
        static constexpr int _kCollision = 0x02;
        static constexpr int _kRemove = 0x08;

        // The status of a pair of objects that touched (used by the collision status cache).
        struct CollisionInfo {
            int _status{0};
        };

        /**
         * Controller initialize.
         */
        void initialize() noexcept override;

        /** @copydoc Framework::Module::getAllocationTag */
        [[nodiscard]] Utils::AllocationTag getAllocationTag() const noexcept override {
            return Utils::AllocationTag::Physics;
        }

        /**
         * Controller finalize.
         */
        void finalize() noexcept override;

        /**
         * Controller pause.
         */
        void pause() noexcept override;

        /**
         * Controller resume.
         */
        void resume() noexcept override;

        /**
         * Controller update.
         */
        void update(float elapsedTime) noexcept override;

        // Tells the status listeners when something starts to move, or everything comes to rest.
        void updateStatus(btDynamicsWorld& world) noexcept;

        // Tests the collisions someone listens to, and sends what began and ended.
        void updateCollisions(btDynamicsWorld& world) noexcept;

        // Returns the signal for the collisions of objectA with objectB, or with anything when objectB is
        // null; creates it the first time.
        [[nodiscard]] PhysicsCollisionObject::CollisionSignal& collisionSignal(
            PhysicsCollisionObject* objectA, PhysicsCollisionObject* objectB) noexcept;

        // Sends a collision event of a pair to the signals of the pair and of each of its objects.
        void emitCollision(PhysicsCollisionObject::CollisionEvent event,
                           const PhysicsCollisionObject::CollisionPair& pair, const Math::Vector3& contactA,
                           const Math::Vector3& contactB) noexcept;

        // Adds the given collision object to the world.
        void addCollisionObject(PhysicsCollisionObject& object) noexcept;

        // Removes the given collision object from the simulated physics world.
        void removeCollisionObject(PhysicsCollisionObject& object, bool removeCollisions) noexcept;

        // Gets the corresponding OnePlay object for the given Bullet object.
        [[nodiscard]] PhysicsCollisionObject* getCollisionObject(
            const btCollisionObject* collisionObject) const noexcept;

        // Creates a collision shape for the given node and OnePlay shape definition.
        // Populates 'centerOfMassOffset' with the correct calculated center of mass offset.
        [[nodiscard]] PhysicsCollisionShapePtr createShape(Scenes::Node* node,
                                                           const PhysicsCollisionShape::Definition& shape,
                                                           Math::Vector3* centerOfMassOffset, bool dynamic) noexcept;

        // Creates a box collision shape.
        [[nodiscard]] PhysicsCollisionShapePtr createBox(const Math::Vector3& extents,
                                                         const Math::Vector3& scale) noexcept;

        // Creates a sphere collision shape.
        [[nodiscard]] PhysicsCollisionShapePtr createSphere(float radius, const Math::Vector3& scale) noexcept;

        // Creates a capsule collision shape.
        [[nodiscard]] PhysicsCollisionShapePtr createCapsule(float radius, float height,
                                                             const Math::Vector3& scale) noexcept;

        // Creates a heightfield collision shape.
        [[nodiscard]] PhysicsCollisionShapePtr createHeightfield(Scenes::Node* node,
                                                                 const Graphics::HeightFieldPtr& heightfield,
                                                                 Math::Vector3* centerOfMassOffset) noexcept;

        // Creates a triangle mesh collision shape.
        [[nodiscard]] PhysicsCollisionShapePtr createMesh(Graphics::Mesh* mesh, const Math::Vector3& scale,
                                                          bool dynamic) noexcept;

        // Destroys a collision shape created through PhysicsController
        void destroyShape(PhysicsCollisionShape* shape) noexcept;

        // Legacy method for grayscale heightmaps: r + g + b, normalized.
        [[nodiscard]] static float normalizedHeightGrayscale(float r, float g, float b) noexcept;

        // Higher precision method for heightmaps: 65536*r + 256*g + b, normalized.
        [[nodiscard]] static float normalizedHeightPacked(float r, float g, float b) noexcept;

        // Creates a constraint of type T for the given rigid bodies, from the arguments of one of T's
        // constructors, and returns a handle to it.
        template <std::derived_from<PhysicsConstraint> T, typename... Args>
        [[nodiscard]] PhysicsConstraintHandle<T> addConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b,
                                                               Args&&... args) noexcept {
            if (!checkConstraintRigidBodies(a, b))
                return {};
            const std::uint32_t slot = storeConstraint(
                a, b, std::make_unique<T>(Core::FactoryKey<T, PhysicsController>{}, std::forward<Args>(args)...));
            if (slot == _kNoSlot)
                return {};
            return PhysicsConstraintHandle<T>::make(slot + 1, _constraints[slot].version);
        }

        // Keeps the constraint in a slot, adds it to its rigid bodies and the world, and returns the slot,
        // or _kNoSlot when there are too many constraints for a handle.
        [[nodiscard]] std::uint32_t storeConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b,
                                                    std::unique_ptr<PhysicsConstraint> constraint) noexcept;

        // Returns the constraint in the slot a handle's index and version name, or nullptr.
        [[nodiscard]] PhysicsConstraint* findConstraint(std::uint32_t index, std::uint32_t version) const noexcept;

        // Destroys the constraint in the slot a handle's index and version name, if it is still there.
        void destroyConstraint(std::uint32_t index, std::uint32_t version) noexcept;

        // Destroys a constraint. A rigid body that goes destroys its constraints with this.
        void destroyConstraint(PhysicsConstraint& constraint) noexcept;

        // Checks whether constraints are supported for the given rigid bodies and emits a warning if they are not.
        [[nodiscard]] bool checkConstraintRigidBodies(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept;

        // Removes the given constraint from the simulated physics world.
        void removeConstraint(PhysicsConstraint* constraint) noexcept;

        /**
         * Draws Bullet debug information.
         */
        class DebugDrawer;

        /**
         * The Bullet world and the parts it is made of, from initialize to finalize.
         */
        struct World;

        /**
         * The Bullet state: the world, and the callbacks the world calls.
         */
        struct Impl;

        // The Bullet world, or nullptr outside initialize and finalize.
        [[nodiscard]] btDynamicsWorld* getWorld() noexcept;

        bool _isUpdating{false};
        std::vector<PhysicsCollisionShapePtr> _shapes;
        Status _status{Status::Deactivated};
        Math::Vector3 _gravity{0.0f, -9.81f, 0.0f};
        std::map<PhysicsCollisionObject::CollisionPair, CollisionInfo> _collisionStatus;
        // The collision signals, by the pair they listen to: (object, other) or (object, nullptr).
        // The controller tests the collisions of these pairs only, and drops the signals no one
        // listens to any more.
        std::map<PhysicsCollisionObject::CollisionPair, PhysicsCollisionObject::CollisionSignal> _collisionSignals;

        // The constraints, in slots that handles name by index and version. A slot's version changes
        // when its constraint goes, so the handles to it go stale.
        struct ConstraintSlot {
            std::unique_ptr<PhysicsConstraint> constraint;
            std::uint32_t version{1};
        };

        static constexpr std::uint32_t _kNoSlot = ~0u;
        std::vector<ConstraintSlot> _constraints;
        std::vector<std::uint32_t> _freeConstraintSlots;

        // Room for Impl on every platform (InPlacePimpl checks it where Impl is defined): the
        // world and its parts are kept here rather than on the heap.
        static constexpr std::size_t _kImplSize = std::size_t{23} * 1024;  // 22256 bytes on 64-bit MSVC
        static constexpr std::size_t _kImplAlign = 16;
        Core::InPlacePimpl<Impl, _kImplSize, _kImplAlign> _impl;
    };

}  // namespace OnePlay::Physics

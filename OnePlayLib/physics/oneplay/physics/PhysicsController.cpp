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
#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>
#include <oneplay/graphics/HeightFieldDrawable.h>
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsCharacter.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/scenes/Bundle.h>

#include <ranges>

#include <bullet/BulletCollision/CollisionDispatch/btGhostObject.h>
#include <bullet/BulletCollision/CollisionShapes/btHeightfieldTerrainShape.h>
#include <bullet/BulletCollision/CollisionShapes/btShapeHull.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsController);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    class PhysicsController::CollisionCallback : public btCollisionWorld::ContactResultCallback {
    public:
        /**
         * Constructor.
         *
         * @param pc The physics controller that owns the callback.
         */
        explicit CollisionCallback(PhysicsController* pc) noexcept : _pc(pc) {}

    protected:
        /**
         * Internal function used for Bullet integration (do not use or override).
         */
        [[nodiscard]] btScalar addSingleResult(btManifoldPoint& cp, const btCollisionObjectWrapper* a, int partIdA,
                                               int indexA, const btCollisionObjectWrapper* b, int partIdB,
                                               int indexB) noexcept override;

    private:
        PhysicsController* _pc;
    };

    //----------------------------------------------------------------------------
    class PhysicsController::DebugDrawer : public btIDebugDraw {
    public:
        /**
         * Constructor.
         */
        DebugDrawer() noexcept;

        /**
         * Destructor.
         */
        ~DebugDrawer() override;

        void begin(const Math::Matrix& viewProjection) noexcept;
        void end() noexcept;

        // Overridden Bullet functions from btIDebugDraw.
        void drawLine(const btVector3& from, const btVector3& to, const btVector3& fromColor,
                      const btVector3& toColor) noexcept override;
        void drawLine(const btVector3& from, const btVector3& to, const btVector3& color) noexcept override;
        void drawContactPoint(const btVector3& pointOnB, const btVector3& normalOnB, btScalar distance, int lifeTime,
                              const btVector3& color) noexcept override;
        void reportErrorWarning(const char* warningString) noexcept override;
        void draw3dText(const btVector3& location, const char* textString) noexcept override;

        void setDebugMode(int mode) noexcept override {
            _mode = mode;
        };

        [[nodiscard]] int getDebugMode() const noexcept override {
            return _mode;
        };

    private:
        struct DebugVertex {
            /**
             * The x coordinate of the vertex.
             */
            float x;

            /**
             * The y coordinate of the vertex.
             */
            float y;

            /**
             * The z coordinate of the vertex.
             */
            float z;

            /**
             * The red color component of the vertex.
             */
            float r;

            /**
             * The green color component of the vertex.
             */
            float g;

            /**
             * The blue color component of the vertex.
             */
            float b;

            /**
             * The alpha component of the vertex.
             */
            float a;
        };

        int _mode;
        std::unique_ptr<Graphics::MeshBatch> _meshBatch;
        int _lineCount;
    };

    //----------------------------------------------------------------------------
    struct PhysicsController::World {
        explicit World(const Vector3& gravity) noexcept {
            world.setGravity(toBtVector3(gravity));

            // Register ghost pair callback so bullet detects collisions with ghost objects (used for character
            // collisions).
            assert(world.getPairCache());
            world.getPairCache()->setInternalGhostPairCallback(&ghostPairCallback);
            world.getDispatchInfo().m_allowedCcdPenetration = 0.0001f;
        }

        // Declared so that the world goes first, and the parts it uses after it.
        btDefaultCollisionConfiguration collisionConfiguration;
        btCollisionDispatcher dispatcher{&collisionConfiguration};
        btDbvtBroadphase overlappingPairCache;
        btSequentialImpulseConstraintSolver solver;
        btGhostPairCallback ghostPairCallback;
        btDiscreteDynamicsWorld world{&dispatcher, &overlappingPairCache, &solver, &collisionConfiguration};
    };

    //----------------------------------------------------------------------------
    struct PhysicsController::Impl {
        explicit Impl(PhysicsController* controller) noexcept : collisionCallback(controller) {}

        std::optional<World> world;
        CollisionCallback collisionCallback;
        // Made on first use: its shaders need a GL context, and most games never draw it.
        std::unique_ptr<DebugDrawer> debugDrawer;
    };

    //----------------------------------------------------------------------------
    PhysicsController::PhysicsController() noexcept
        : Module(Core::typeId<PhysicsController>())
        , _impl(std::in_place, this) {}

    //----------------------------------------------------------------------------
    PhysicsController::~PhysicsController() = default;

    //----------------------------------------------------------------------------
    btDynamicsWorld* PhysicsController::getWorld() noexcept {
        std::optional<World>& world = _impl->world;
        return world.has_value() ? &world->world : nullptr;
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsFixedConstraint> PhysicsController::createFixedConstraint(
        PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept {
        return addConstraint<PhysicsFixedConstraint>(a, b, a, b);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsGenericConstraint> PhysicsController::createGenericConstraint(
        PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept {
        return addConstraint<PhysicsGenericConstraint>(a, b, a, b);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsGenericConstraint> PhysicsController::createGenericConstraint(
        PhysicsRigidBody* a, const Quaternion& rotationOffsetA, const Vector3& translationOffsetA, PhysicsRigidBody* b,
        const Quaternion& rotationOffsetB, const Vector3& translationOffsetB) noexcept {
        return addConstraint<PhysicsGenericConstraint>(a, b, a, rotationOffsetA, translationOffsetA, b, rotationOffsetB,
                                                       translationOffsetB);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsHingeConstraint> PhysicsController::createHingeConstraint(
        PhysicsRigidBody* a, const Quaternion& rotationOffsetA, const Vector3& translationOffsetA, PhysicsRigidBody* b,
        const Quaternion& rotationOffsetB, const Vector3& translationOffsetB) noexcept {
        return addConstraint<PhysicsHingeConstraint>(a, b, a, rotationOffsetA, translationOffsetA, b, rotationOffsetB,
                                                     translationOffsetB);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsSocketConstraint> PhysicsController::createSocketConstraint(
        PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept {
        return addConstraint<PhysicsSocketConstraint>(a, b, a, b);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsSocketConstraint> PhysicsController::createSocketConstraint(
        PhysicsRigidBody* a, const Vector3& translationOffsetA, PhysicsRigidBody* b,
        const Vector3& translationOffsetB) noexcept {
        return addConstraint<PhysicsSocketConstraint>(a, b, a, translationOffsetA, b, translationOffsetB);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsSpringConstraint> PhysicsController::createSpringConstraint(
        PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept {
        return addConstraint<PhysicsSpringConstraint>(a, b, a, b);
    }

    //----------------------------------------------------------------------------
    PhysicsConstraintHandle<PhysicsSpringConstraint> PhysicsController::createSpringConstraint(
        PhysicsRigidBody* a, const Quaternion& rotationOffsetA, const Vector3& translationOffsetA, PhysicsRigidBody* b,
        const Quaternion& rotationOffsetB, const Vector3& translationOffsetB) noexcept {
        return addConstraint<PhysicsSpringConstraint>(a, b, a, rotationOffsetA, translationOffsetA, b, rotationOffsetB,
                                                      translationOffsetB);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::setGravity(const Vector3& gravity) noexcept {
        _gravity = gravity;

        if (btDynamicsWorld* world = getWorld())
            world->setGravity(toBtVector3(_gravity));
    }

    //----------------------------------------------------------------------------
    void PhysicsController::drawDebug(const Matrix& viewProjection) noexcept {
        btDynamicsWorld* world = getWorld();
        assert(world);

        // Made on first use: its shaders need a GL context, and most games never draw it.
        if (!_impl->debugDrawer)
            _impl->debugDrawer = std::make_unique<DebugDrawer>();
        // Again each time: a world made by another initialize has no drawer yet.
        world->setDebugDrawer(_impl->debugDrawer.get());

        _impl->debugDrawer->begin(viewProjection);
        world->debugDrawWorld();
        _impl->debugDrawer->end();
    }

    //----------------------------------------------------------------------------
    std::optional<PhysicsController::HitResult> PhysicsController::rayTest(
        const Ray& ray, float distance, PhysicsController::HitFilter* filter) noexcept {
        class RayTestCallback : public btCollisionWorld::ClosestRayResultCallback {
        private:
            HitFilter* filter;
            HitResult hitResult;

        public:
            RayTestCallback(const btVector3& rayFromWorld, const btVector3& rayToWorld,
                            PhysicsController::HitFilter* filter)
                : btCollisionWorld::ClosestRayResultCallback(rayFromWorld, rayToWorld)
                , filter(filter) {}

            virtual bool needsCollision(btBroadphaseProxy* proxy0) const {
                if (!btCollisionWorld::ClosestRayResultCallback::needsCollision(proxy0))
                    return false;

                btCollisionObject* co = reinterpret_cast<btCollisionObject*>(proxy0->m_clientObject);
                PhysicsCollisionObject* object = reinterpret_cast<PhysicsCollisionObject*>(co->getUserPointer());
                if (object == nullptr)
                    return false;

                return filter ? !filter->filter(object) : true;
            }

            btScalar addSingleResult(btCollisionWorld::LocalRayResult& rayResult, bool normalInWorldSpace) {
                assert(rayResult.m_collisionObject);
                PhysicsCollisionObject* object =
                    reinterpret_cast<PhysicsCollisionObject*>(rayResult.m_collisionObject->getUserPointer());

                if (object == nullptr)
                    return 1.0f;  // ignore

                float result =
                    btCollisionWorld::ClosestRayResultCallback::addSingleResult(rayResult, normalInWorldSpace);

                hitResult.object = object;
                hitResult.point.set(m_hitPointWorld.x(), m_hitPointWorld.y(), m_hitPointWorld.z());
                hitResult.fraction = m_closestHitFraction;
                hitResult.normal.set(m_hitNormalWorld.x(), m_hitNormalWorld.y(), m_hitNormalWorld.z());

                if (filter && !filter->hit(hitResult))
                    return 1.0f;  // process next collision

                return result;  // continue normally
            }
        };

        btDynamicsWorld* world = getWorld();
        assert(world);

        btVector3 rayFromWorld(toBtVector3(ray.getOrigin()));
        btVector3 rayToWorld(rayFromWorld + toBtVector3(ray.getDirection() * distance));

        RayTestCallback callback(rayFromWorld, rayToWorld, filter);
        world->rayTest(rayFromWorld, rayToWorld, callback);
        if (!callback.hasHit())
            return std::nullopt;

        HitResult result;
        result.object = getCollisionObject(callback.m_collisionObject);
        result.point.set(callback.m_hitPointWorld.x(), callback.m_hitPointWorld.y(), callback.m_hitPointWorld.z());
        result.fraction = callback.m_closestHitFraction;
        result.normal.set(callback.m_hitNormalWorld.x(), callback.m_hitNormalWorld.y(), callback.m_hitNormalWorld.z());
        return result;
    }

    //----------------------------------------------------------------------------
    std::optional<PhysicsController::HitResult> PhysicsController::sweepTest(
        PhysicsCollisionObject* object, const Vector3& endPosition, PhysicsController::HitFilter* filter) noexcept {
        class SweepTestCallback : public btCollisionWorld::ClosestConvexResultCallback {
        private:
            PhysicsCollisionObject* me;
            PhysicsController::HitFilter* filter;
            PhysicsController::HitResult hitResult;

        public:
            SweepTestCallback(PhysicsCollisionObject* me, PhysicsController::HitFilter* filter)
                : btCollisionWorld::ClosestConvexResultCallback(btVector3(0.0, 0.0, 0.0), btVector3(0.0, 0.0, 0.0))
                , me(me)
                , filter(filter) {}

            virtual bool needsCollision(btBroadphaseProxy* proxy0) const {
                if (!btCollisionWorld::ClosestConvexResultCallback::needsCollision(proxy0))
                    return false;

                btCollisionObject* co = reinterpret_cast<btCollisionObject*>(proxy0->m_clientObject);
                PhysicsCollisionObject* object = reinterpret_cast<PhysicsCollisionObject*>(co->getUserPointer());
                if (object == nullptr || object == me)
                    return false;

                return filter ? !filter->filter(object) : true;
            }

            btScalar addSingleResult(btCollisionWorld::LocalConvexResult& convexResult, bool normalInWorldSpace) {
                assert(convexResult.m_hitCollisionObject);
                PhysicsCollisionObject* object =
                    reinterpret_cast<PhysicsCollisionObject*>(convexResult.m_hitCollisionObject->getUserPointer());

                if (object == nullptr)
                    return 1.0f;

                float result = ClosestConvexResultCallback::addSingleResult(convexResult, normalInWorldSpace);

                hitResult.object = object;
                hitResult.point.set(m_hitPointWorld.x(), m_hitPointWorld.y(), m_hitPointWorld.z());
                hitResult.fraction = m_closestHitFraction;
                hitResult.normal.set(m_hitNormalWorld.x(), m_hitNormalWorld.y(), m_hitNormalWorld.z());

                if (filter && !filter->hit(hitResult))
                    return 1.0f;

                return result;
            }
        };

        assert(object && object->getCollisionShape());
        PhysicsCollisionShape* shape = object->getCollisionShape();
        PhysicsCollisionShape::Type type = shape->getType();
        if (type != PhysicsCollisionShape::SHAPE_BOX && type != PhysicsCollisionShape::SHAPE_SPHERE &&
            type != PhysicsCollisionShape::SHAPE_CAPSULE)
            return std::nullopt;  // unsupported type

        // Define the start transform.
        btTransform start;
        start.setIdentity();
        if (object->getNode()) {
            Vector3 translation;
            Quaternion rotation;
            const Matrix& m = object->getNode()->getWorldMatrix();
            m.getTranslation(&translation);
            std::ignore = m.getRotation(&rotation);

            start.setIdentity();
            start.setOrigin(toBtVector3(translation));
            start.setRotation(toBtQuaternion(rotation));
        }

        // Define the end transform.
        btTransform end(start);
        end.setOrigin(toBtVector3(endPosition));

        // Perform bullet convex sweep test.
        SweepTestCallback callback(object, filter);

        // The world's sweep test: the ghost object's own is faster, but not reliable here.

        btDynamicsWorld* world = getWorld();
        assert(world);
        world->convexSweepTest(static_cast<btConvexShape*>(shape->getShape()), start, end, callback,
                               world->getDispatchInfo().m_allowedCcdPenetration);

        // Check for hits and store results.
        if (!callback.hasHit())
            return std::nullopt;

        HitResult result;
        result.object = getCollisionObject(callback.m_hitCollisionObject);
        result.point.set(callback.m_hitPointWorld.x(), callback.m_hitPointWorld.y(), callback.m_hitPointWorld.z());
        result.fraction = callback.m_closestHitFraction;
        result.normal.set(callback.m_hitNormalWorld.x(), callback.m_hitNormalWorld.y(), callback.m_hitNormalWorld.z());
        return result;
    }

    //----------------------------------------------------------------------------
    btScalar PhysicsController::CollisionCallback::addSingleResult(btManifoldPoint& cp,
                                                                   const btCollisionObjectWrapper* a, int partIdA,
                                                                   int indexA, const btCollisionObjectWrapper* b,
                                                                   int partIdB, int indexB) noexcept {
        assert(_pc);

        // Get pointers to the PhysicsCollisionObject objects.
        PhysicsCollisionObject* objectA = _pc->getCollisionObject(a->m_collisionObject);
        PhysicsCollisionObject* objectB = _pc->getCollisionObject(b->m_collisionObject);

        // If the given collision object pair has collided in the past, then
        // we notify the listeners only if the pair was not colliding
        // during the previous frame. Otherwise, it's a new pair, so add a
        // new entry to the cache with the appropriate listeners and notify them.
        PhysicsCollisionObject::CollisionPair pair(objectA, objectB);

        CollisionInfo* collisionInfo = &_pc->_collisionStatus[pair];

        // Send the event if the pair did not touch in the last update.
        if ((collisionInfo->_status & (_kCollision | _kRemove)) == 0) {
            const Vector3 contactA(cp.getPositionWorldOnA().x(), cp.getPositionWorldOnA().y(),
                                   cp.getPositionWorldOnA().z());
            const Vector3 contactB(cp.getPositionWorldOnB().x(), cp.getPositionWorldOnB().y(),
                                   cp.getPositionWorldOnB().z());
            _pc->emitCollision(PhysicsCollisionObject::CollisionEvent::Colliding, pair, contactA, contactB);
        }

        // Update the collision status cache (we remove the dirty bit
        // set in the controller's update so that this particular collision pair's
        // status is not reset to 'no collision' when the controller's update completes).
        collisionInfo->_status &= ~_kDirty;
        collisionInfo->_status |= _kCollision;
        return 0.0f;
    }

    //----------------------------------------------------------------------------
    void PhysicsController::initialize() noexcept {
        _impl->world.emplace(_gravity);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::finalize() noexcept {
        // The constraints go before the world they are in.
        _constraints.clear();
        _freeConstraintSlots.clear();

        // Then the world, and the parts it is made of after it.
        _impl->world.reset();
    }

    //----------------------------------------------------------------------------
    void PhysicsController::pause() noexcept {
        // Unused
    }

    //----------------------------------------------------------------------------
    void PhysicsController::resume() noexcept {
        // Unused
    }

    //----------------------------------------------------------------------------
    void PhysicsController::update(float elapsedTime) noexcept {
        btDynamicsWorld* world = getWorld();
        assert(world);
        _isUpdating = true;

        // Update the physics simulation, with a maximum
        // of 10 simulation steps being performed in a given frame.
        //
        // Note that stepSimulation takes elapsed time in seconds
        // so we divide by 1000 to convert from milliseconds.
        world->stepSimulation(elapsedTime * 0.001f, 10);

        updateStatus(*world);
        updateCollisions(*world);

        _isUpdating = false;
    }

    //----------------------------------------------------------------------------
    void PhysicsController::updateStatus(btDynamicsWorld& world) noexcept {
        // Only someone who listens needs to know.
        if (onStatusChanged.empty())
            return;

        bool anyActive = false;
        for (int i = 0; i < world.getNumCollisionObjects() && !anyActive; i++) {
            assert(world.getCollisionObjectArray()[i]);
            anyActive = world.getCollisionObjectArray()[i]->isActive();
        }

        const Status status = anyActive ? Status::Activated : Status::Deactivated;
        if (status == _status)
            return;
        _status = status;
        onStatusChanged.emit(_status);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::updateCollisions(btDynamicsWorld& world) noexcept {
        // All statuses are set with the _kDirty bit before collision processing occurs.
        // During collision processing, if a collision occurs, the status is
        // set to _kCollision and the _kDirty bit is cleared. Then, after collision processing
        // is finished, if a given status is still dirty, the _kCollision bit is cleared.
        //
        // If an entry was marked for removal in the last frame, fire NOT_COLLIDING if appropriate and remove it now.

        // Drop the collision signals no one listens to any more.
        std::erase_if(_collisionSignals, [](const auto& entry) {
            return entry.second.empty();
        });

        // Dirty the collision status cache entries, and drop those of removed objects: they no longer touch.
        std::erase_if(_collisionStatus, [this](auto& entry) {
            auto& [pair, info] = entry;
            if ((info._status & _kRemove) == 0) {
                info._status |= _kDirty;
                return false;
            }
            if ((info._status & _kCollision) != 0 && pair.objectB)
                emitCollision(PhysicsCollisionObject::CollisionEvent::NotColliding, pair, Vector3::zero(),
                              Vector3::zero());
            return true;
        });

        // Test the collisions someone listens to: of a pair, or of one object with anything.
        for (const auto& [pair, signal] : _collisionSignals) {
            if (signal.empty())
                continue;
            if (pair.objectB)
                world.contactPairTest(pair.objectA->getCollisionObject(), pair.objectB->getCollisionObject(),
                                      _impl->collisionCallback);
            else
                world.contactTest(pair.objectA->getCollisionObject(), _impl->collisionCallback);
        }

        // The pairs still dirty touched no more.
        for (auto& [pair, info] : _collisionStatus) {
            if ((info._status & _kDirty) == 0)
                continue;
            if ((info._status & _kCollision) != 0 && pair.objectB)
                emitCollision(PhysicsCollisionObject::CollisionEvent::NotColliding, pair, Vector3::zero(),
                              Vector3::zero());
            info._status &= ~_kCollision;
        }
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject::CollisionSignal& PhysicsController::collisionSignal(
        PhysicsCollisionObject* objectA, PhysicsCollisionObject* objectB) noexcept {
        assert(objectA);
        return _collisionSignals[PhysicsCollisionObject::CollisionPair(objectA, objectB)];
    }

    //----------------------------------------------------------------------------
    void PhysicsController::emitCollision(PhysicsCollisionObject::CollisionEvent event,
                                          const PhysicsCollisionObject::CollisionPair& pair, const Vector3& contactA,
                                          const Vector3& contactB) noexcept {
        // The pair's own signal, then those of each object for collisions with anything. A callback
        // may connect, which adds to the map without moving the signals in it.
        const PhysicsCollisionObject::CollisionPair keys[] = {pair, {pair.objectA, nullptr}, {pair.objectB, nullptr}};
        for (const PhysicsCollisionObject::CollisionPair& key : keys) {
            if (!key.objectA)
                continue;
            const auto found = _collisionSignals.find(key);
            if (found != _collisionSignals.end())
                found->second.emit(event, pair, contactA, contactB);
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsController::addCollisionObject(PhysicsCollisionObject& object) noexcept {
        assert(object.getCollisionObject());
        btDynamicsWorld* world = getWorld();
        assert(world);

        // Assign user pointer for the bullet collision object to allow efficient
        // lookups of bullet objects -> gameplay objects.
        object.getCollisionObject()->setUserPointer(&object);
        short group = (short)object._group;
        short mask = (short)object._mask;

        // Add the object to the physics world.
        switch (object.getType()) {
            case PhysicsCollisionObject::RIGID_BODY:
                world->addRigidBody(static_cast<btRigidBody*>(object.getCollisionObject()), group, mask);
                break;

            case PhysicsCollisionObject::CHARACTER:
                world->addCollisionObject(object.getCollisionObject(), group, mask);
                break;

            case PhysicsCollisionObject::GHOST_OBJECT:
                world->addCollisionObject(object.getCollisionObject(), group, mask);
                break;

            default: Log::Error("Unsupported collision object type ({}).", static_cast<int>(object.getType())); break;
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsController::removeCollisionObject(PhysicsCollisionObject& object, bool removeCollisions) noexcept {
        btDynamicsWorld* world = getWorld();
        assert(world);
        assert(!_isUpdating);

        // Remove the collision object from the world.
        if (object.getCollisionObject()) {
            switch (object.getType()) {
                case PhysicsCollisionObject::RIGID_BODY:
                    world->removeRigidBody(static_cast<btRigidBody*>(object.getCollisionObject()));
                    break;

                case PhysicsCollisionObject::CHARACTER:
                case PhysicsCollisionObject::GHOST_OBJECT:
                    world->removeCollisionObject(object.getCollisionObject());
                    break;

                default:
                    Log::Error("Unsupported collision object type ({}).", static_cast<int>(object.getType()));
                    break;
            }
        }

        // Find all references to the object in the collision status cache and mark them for removal,
        // and end the connections to its collision signals.
        if (removeCollisions) {
            std::map<PhysicsCollisionObject::CollisionPair, CollisionInfo>::iterator iter = _collisionStatus.begin();
            for (; iter != _collisionStatus.end(); iter++) {
                if (iter->first.objectA == &object || iter->first.objectB == &object)
                    iter->second._status |= _kRemove;
            }
            std::erase_if(_collisionSignals, [&object](const auto& entry) {
                return entry.first.objectA == &object || entry.first.objectB == &object;
            });
        }
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject* PhysicsController::getCollisionObject(
        const btCollisionObject* collisionObject) const noexcept {
        // Gameplay collision objects are stored in the userPointer data of Bullet collision objects.
        assert(collisionObject);
        return reinterpret_cast<PhysicsCollisionObject*>(collisionObject->getUserPointer());
    }

    //----------------------------------------------------------------------------
    static void getBoundingBox(Node* node, BoundingBox* out, bool merge = false) noexcept {
        assert(node);
        assert(out);

        Model* model = node->getDrawableAs<Model>();
        if (model != nullptr) {
            assert(model->getMesh());

            if (merge)
                out->merge(model->getMesh()->getBoundingBox());
            else {
                out->set(model->getMesh()->getBoundingBox());
                merge = true;
            }
        }

        Node* child = node->getFirstChild();
        while (child) {
            getBoundingBox(child, out, merge);
            child = child->getNextSibling();
        }
    }

    //----------------------------------------------------------------------------
    static void getBoundingSphere(Node* node, BoundingSphere* out, bool merge = false) noexcept {
        assert(node);
        assert(out);

        Model* model = node->getDrawableAs<Model>();
        if (model != nullptr) {
            assert(model->getMesh());

            if (merge)
                out->merge(model->getMesh()->getBoundingSphere());
            else {
                out->set(model->getMesh()->getBoundingSphere());
                merge = true;
            }
        }

        Node* child = node->getFirstChild();
        while (child) {
            getBoundingSphere(child, out, merge);
            child = child->getNextSibling();
        }
    }

    //----------------------------------------------------------------------------
    static void computeCenterOfMass(const Vector3& center, const Vector3& scale, Vector3* centerOfMassOffset) noexcept {
        assert(centerOfMassOffset);

        // Update center of mass offset.
        *centerOfMassOffset = center;
        centerOfMassOffset->x *= scale.x;
        centerOfMassOffset->y *= scale.y;
        centerOfMassOffset->z *= scale.z;
        centerOfMassOffset->negate();
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsController::createShape(Node* node, const PhysicsCollisionShape::Definition& shape,
                                                            Vector3* centerOfMassOffset, bool dynamic) noexcept {
        assert(node);

        PhysicsCollisionShapePtr collisionShape = nullptr;

        // Get the node's world scale (we need to apply this during creation since rigid bodies don't scale
        // dynamically).
        Vector3 scale;
        node->getWorldMatrix().getScale(&scale);

        using Definition = PhysicsCollisionShape::Definition;
        switch (shape.getType()) {
            case PhysicsCollisionShape::SHAPE_BOX: {
                const auto& boxShape = std::get<Definition::BoxShape>(shape.data);
                if (shape.isExplicit) {
                    // Use the passed in box information.
                    collisionShape = createBox(boxShape.extents, Vector3::one());

                    if (shape.centerAbsolute) {
                        computeCenterOfMass(boxShape.center, Vector3::one(), centerOfMassOffset);
                    } else {
                        BoundingBox box;
                        getBoundingBox(node, &box);
                        computeCenterOfMass(box.getCenter() + boxShape.center, scale, centerOfMassOffset);
                    }
                } else {
                    // Automatically compute bounding box from mesh's bounding box.
                    BoundingBox box;
                    getBoundingBox(node, &box);
                    collisionShape =
                        createBox(Vector3(std::fabs(box.max.x - box.min.x), std::fabs(box.max.y - box.min.y),
                                          std::fabs(box.max.z - box.min.z)),
                                  scale);

                    computeCenterOfMass(box.getCenter(), scale, centerOfMassOffset);
                }
            } break;

            case PhysicsCollisionShape::SHAPE_SPHERE: {
                const auto& sphereShape = std::get<Definition::SphereShape>(shape.data);
                if (shape.isExplicit) {
                    // Use the passed in sphere information.
                    collisionShape = createSphere(sphereShape.radius, Vector3::one());

                    if (shape.centerAbsolute) {
                        computeCenterOfMass(sphereShape.center, Vector3::one(), centerOfMassOffset);
                    } else {
                        BoundingSphere sphere;
                        getBoundingSphere(node, &sphere);
                        computeCenterOfMass(sphere.center + sphereShape.center, scale, centerOfMassOffset);
                    }
                } else {
                    // Automatically compute bounding sphere from mesh's bounding sphere.
                    BoundingSphere sphere;
                    getBoundingSphere(node, &sphere);
                    collisionShape = createSphere(sphere.radius, scale);

                    computeCenterOfMass(sphere.center, scale, centerOfMassOffset);
                }
            } break;

            case PhysicsCollisionShape::SHAPE_CAPSULE: {
                const auto& capsuleShape = std::get<Definition::CapsuleShape>(shape.data);
                if (shape.isExplicit) {
                    // Use the passed in capsule information.
                    collisionShape = createCapsule(capsuleShape.radius, capsuleShape.height, Vector3::one());

                    if (shape.centerAbsolute) {
                        computeCenterOfMass(capsuleShape.center, Vector3::one(), centerOfMassOffset);
                    } else {
                        BoundingBox box;
                        getBoundingBox(node, &box);
                        computeCenterOfMass(box.getCenter() + capsuleShape.center, scale, centerOfMassOffset);
                    }
                } else {
                    // Compute a capsule shape that roughly matches the bounding box of the mesh.
                    BoundingBox box;
                    getBoundingBox(node, &box);
                    float radius = std::max((box.max.x - box.min.x) * 0.5f, (box.max.z - box.min.z) * 0.5f);
                    float height = box.max.y - box.min.y;
                    collisionShape = createCapsule(radius, height, scale);

                    computeCenterOfMass(box.getCenter(), scale, centerOfMassOffset);
                }
            } break;

            case PhysicsCollisionShape::SHAPE_HEIGHTFIELD: {
                if (shape.isExplicit) {
                    // Build heightfield rigid body from the passed in shape.
                    collisionShape = createHeightfield(
                        node, std::get<Definition::HeightfieldShape>(shape.data).heightfield, centerOfMassOffset);
                } else {
                    // Build the heightfield from an attached terrain's height array
                    HeightFieldDrawable* terrain =
                        node->getDrawable() ? node->getDrawable()->asHeightFieldDrawable() : nullptr;
                    if (terrain == nullptr)
                        Log::Error(
                            "Empty heightfield collision shapes can only be used on nodes that "
                            "have an attached Terrain.");
                    else
                        collisionShape = createHeightfield(node, terrain->getHeightField(), centerOfMassOffset);
                }
            } break;

            case PhysicsCollisionShape::SHAPE_MESH: {
                // Build mesh from passed in shape.
                collisionShape = createMesh(std::get<Definition::MeshShape>(shape.data).mesh, scale, dynamic);
            } break;

            default: Log::Error("Unsupported collision shape type ({}).", static_cast<int>(shape.getType())); break;
        }

        // A shape that cannot be made (logged above) becomes the node's bounding box, so the
        // collision object is still valid and the game runs on.
        if (!collisionShape) {
            Log::Error("Node '{}' gets its bounding box as its collision shape.", node->getId());
            BoundingBox box;
            getBoundingBox(node, &box);
            collisionShape = createBox(Vector3(std::fabs(box.max.x - box.min.x), std::fabs(box.max.y - box.min.y),
                                               std::fabs(box.max.z - box.min.z)),
                                       scale);
            computeCenterOfMass(box.getCenter(), scale, centerOfMassOffset);
        }
        return collisionShape;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsController::createBox(const Vector3& extents, const Vector3& scale) noexcept {
        btVector3 halfExtents(scale.x * 0.5f * extents.x, scale.y * 0.5f * extents.y, scale.z * 0.5f * extents.z);

        // Return the box shape from the cache if it already exists.
        for (auto& shape : _shapes) {
            assert(shape);
            if (shape->getType() == PhysicsCollisionShape::SHAPE_BOX) {
                btBoxShape* box = static_cast<btBoxShape*>(shape->getShape());
                if (box && box->getHalfExtentsWithMargin() == halfExtents) {
                    return shape;
                }
            }
        }

        // Create the box shape and add it to the cache.
        auto shape = std::make_shared<PhysicsCollisionShape>(
            Core::FactoryKey<PhysicsCollisionShape, PhysicsController>{}, PhysicsCollisionShape::SHAPE_BOX,
            std::make_unique<btBoxShape>(halfExtents));
        _shapes.push_back(shape);

        return shape;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsController::createSphere(float radius, const Vector3& scale) noexcept {
        // Since sphere shapes depend only on the radius, the best we can do is take
        // the largest dimension and apply that as the uniform scale to the rigid body.
        float uniformScale = scale.x;
        if (uniformScale < scale.y)
            uniformScale = scale.y;
        if (uniformScale < scale.z)
            uniformScale = scale.z;

        float scaledRadius = radius * uniformScale;

        // Return the sphere shape from the cache if it already exists.
        for (auto& shape : _shapes) {
            assert(shape);
            if (shape->getType() == PhysicsCollisionShape::SHAPE_SPHERE) {
                btSphereShape* sphere = static_cast<btSphereShape*>(shape->getShape());
                if (sphere && sphere->getRadius() == scaledRadius) {
                    return shape;
                }
            }
        }

        // Create the sphere shape and add it to the cache.
        auto shape = std::make_shared<PhysicsCollisionShape>(
            Core::FactoryKey<PhysicsCollisionShape, PhysicsController>{}, PhysicsCollisionShape::SHAPE_SPHERE,
            std::make_unique<btSphereShape>(scaledRadius));
        _shapes.push_back(shape);
        return shape;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsController::createCapsule(float radius, float height,
                                                              const Vector3& scale) noexcept {
        float girthScale = scale.x;
        if (girthScale < scale.z)
            girthScale = scale.z;
        float scaledRadius = radius * girthScale;
        float scaledHeight = height * scale.y - radius * 2;

        // Return the capsule shape from the cache if it already exists.
        for (auto& shape : _shapes) {
            assert(shape);
            if (shape->getType() == PhysicsCollisionShape::SHAPE_CAPSULE) {
                btCapsuleShape* capsule = static_cast<btCapsuleShape*>(shape->getShape());
                if (capsule && capsule->getRadius() == scaledRadius &&
                    capsule->getHalfHeight() == 0.5f * scaledHeight) {
                    return shape;
                }
            }
        }

        // Create the capsule shape and add it to the cache.
        auto shape = std::make_shared<PhysicsCollisionShape>(
            Core::FactoryKey<PhysicsCollisionShape, PhysicsController>{}, PhysicsCollisionShape::SHAPE_CAPSULE,
            std::make_unique<btCapsuleShape>(scaledRadius, scaledHeight));
        _shapes.push_back(shape);
        return shape;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsController::createHeightfield(Node* node, const HeightFieldPtr& heightfield,
                                                                  Vector3* centerOfMassOffset) noexcept {
        assert(node);
        assert(heightfield);
        assert(centerOfMassOffset);

        // Inspect the height array for the min and max values
        float* heights = heightfield->getArray();
        float minHeight = FLT_MAX, maxHeight = -FLT_MAX;
        for (size_t i = 0, count = heightfield->getColumnCount() * heightfield->getRowCount(); i < count; ++i) {
            float h = heights[i];
            if (h < minHeight)
                minHeight = h;
            if (h > maxHeight)
                maxHeight = h;
        }

        // Compute initial heightfield scale by pulling the current world scale out of the node
        Vector3 scale;
        node->getWorldMatrix().getScale(&scale);

        // If the node has a terrain, apply the terrain's local scale to the world scale
        HeightFieldDrawable* terrain = node->getDrawable() ? node->getDrawable()->asHeightFieldDrawable() : nullptr;
        if (terrain != nullptr) {
            const Vector3& tScale = terrain->getHeightFieldScale();
            scale.set(scale.x * tScale.x, scale.y * tScale.y, scale.z * tScale.z);
        }

        // Compute initial center of mass offset necessary to move the height from its position in
        // bullet physics (always centered around origin) to its intended location.
        centerOfMassOffset->set(0, -(minHeight + (maxHeight - minHeight) * 0.5f) * scale.y, 0);

        // Create our heightfield data to be stored in the collision shape
        auto heightfieldData = std::make_unique<PhysicsCollisionShape::HeightfieldData>();
        heightfieldData->heightfield = heightfield;  // shared_ptr copy
        heightfieldData->inverseIsDirty = true;
        heightfieldData->minHeight = minHeight;
        heightfieldData->maxHeight = maxHeight;

        // Create the bullet terrain shape
        auto terrainShape = std::make_unique<btHeightfieldTerrainShape>(
            heightfield->getColumnCount(), heightfield->getRowCount(), heightfield->getArray(), 1.0f, minHeight,
            maxHeight, 1, PHY_FLOAT, false);

        // Set initial bullet local scaling for the heightfield
        terrainShape->setLocalScaling(toBtVector3(scale));

        // Create our collision shape object and store heightfieldData in it.
        auto shape =
            std::make_shared<PhysicsCollisionShape>(Core::FactoryKey<PhysicsCollisionShape, PhysicsController>{},
                                                    PhysicsCollisionShape::SHAPE_HEIGHTFIELD, std::move(terrainShape));
        shape->_shapeData = std::move(heightfieldData);
        _shapes.push_back(shape);

        return shape;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsController::createMesh(Mesh* mesh, const Vector3& scale, bool dynamic) noexcept {
        assert(mesh);

        // The mesh must have a valid URL (i.e. it must have been loaded from a Bundle)
        // in order to fetch mesh data for computing mesh rigid body.
        if (mesh->getUrl().empty()) {
            Log::Error("Cannot create mesh rigid body for mesh without valid URL.");
            return nullptr;
        }

        if (!dynamic) {
            // Static meshes use btBvhTriangleMeshShape and therefore only support triangle mesh shapes.
            // Dynamic meshes are approximated with a btConvexHullShape (convex wrapper on cloud of
            // vertices) and therefore can support any primitive type.
            bool triMesh = true;
            if (mesh->getPartCount() > 0) {
                for (size_t i = 0; i < mesh->getPartCount(); ++i) {
                    if (mesh->getPart(i)->getPrimitiveType() != Mesh::TRIANGLES) {
                        triMesh = false;
                        break;
                    }
                }
            } else {
                triMesh = mesh->getPrimitiveType() == Mesh::TRIANGLES;
            }

            if (!triMesh) {
                Log::Error(
                    "Mesh rigid bodies are currently only supported on meshes with TRIANGLES "
                    "primitive type.");
                return nullptr;
            }
        }

        // Read mesh data from URL
        auto data = Bundle::readMeshData(mesh->getUrl());
        if (data == nullptr) {
            Log::Error("Failed to load mesh data from url '{}'.", mesh->getUrl());
            return nullptr;
        }
        // The shape takes the first three floats of each vertex as its position.
        const unsigned int vertexStride = data->vertexFormat.getVertexSize();
        if (vertexStride < sizeof(float) * 3) {
            Log::Error("Mesh '{}' has vertices of {} bytes, too few for a position.", mesh->getUrl(), vertexStride);
            return nullptr;
        }

        // Create mesh data to be populated and store in returned collision shape.
        auto shapeMeshData = std::make_unique<PhysicsCollisionShape::MeshData>();

        // Copy the scaled vertex position data to the rigid body's local buffer.
        Matrix m;
        Matrix::createScale(scale, &m);
        unsigned int vertexCount = data->vertexCount;
        shapeMeshData->vertexData = std::make_unique<float[]>(vertexCount * 3);
        Vector3 v;
        for (size_t i = 0; i < data->vertexCount; i++) {
            const float* position = &data->vertexData[i * (vertexStride / sizeof(float))];
            v.set(position[0], position[1], position[2]);
            v *= m;
            memcpy(&(shapeMeshData->vertexData[i * 3]), &v, sizeof(float) * 3);
        }

        std::unique_ptr<btCollisionShape> collisionShape;
        std::unique_ptr<btTriangleIndexVertexArray> meshInterface;

        if (dynamic) {
            // For dynamic meshes, use a btConvexHullShape approximation
            const auto originalConvexShape = std::make_unique<btConvexHullShape>(shapeMeshData->vertexData.get(),
                                                                                 data->vertexCount, sizeof(float) * 3);

            // Create a hull approximation for better performance
            const auto hull = std::make_unique<btShapeHull>(originalConvexShape.get());
            hull->buildHull(originalConvexShape->getMargin());
            collisionShape = std::make_unique<btConvexHullShape>(
                reinterpret_cast<const btScalar*>(hull->getVertexPointer()), hull->numVertices());
        } else {
            // For static meshes, use btBvhTriangleMeshShape
            meshInterface = std::make_unique<btTriangleIndexVertexArray>();

            size_t partCount = data->parts.size();
            if (partCount > 0) {
                PHY_ScalarType indexType = PHY_UCHAR;
                int indexStride = 0;
                for (size_t i = 0; i < partCount; i++) {
                    Bundle::MeshPartData& meshPart = data->parts[i];

                    switch (meshPart.indexFormat) {
                        case Mesh::INDEX8:
                            indexType = PHY_UCHAR;
                            indexStride = 1;
                            break;
                        case Mesh::INDEX16:
                            indexType = PHY_SHORT;
                            indexStride = 2;
                            break;
                        case Mesh::INDEX32:
                            indexType = PHY_INTEGER;
                            indexStride = 4;
                            break;
                        default:
                            Log::Error("Unsupported index format ({}).", static_cast<int>(meshPart.indexFormat));
                            return nullptr;
                    }

                    // Move the index data into the rigid body's local buffer.
                    shapeMeshData->indexData.push_back(std::move(meshPart.indexData));

                    // Create a btIndexedMesh object for the current mesh part.
                    btIndexedMesh indexedMesh;
                    indexedMesh.m_indexType = indexType;
                    indexedMesh.m_numTriangles = meshPart.indexCount / 3;  // assume TRIANGLES primitive type
                    indexedMesh.m_numVertices = meshPart.indexCount;
                    indexedMesh.m_triangleIndexBase = shapeMeshData->indexData[i].get();
                    indexedMesh.m_triangleIndexStride = indexStride * 3;
                    indexedMesh.m_vertexBase = reinterpret_cast<const unsigned char*>(shapeMeshData->vertexData.get());
                    indexedMesh.m_vertexStride = sizeof(float) * 3;
                    indexedMesh.m_vertexType = PHY_FLOAT;

                    // Add the indexed mesh data to the mesh interface.
                    meshInterface->addIndexedMesh(indexedMesh, indexType);
                }
            } else {
                // Generate index data for the mesh locally in the rigid body.
                // Stored as bytes like the other index buffers, so one delete[] type frees them all.
                auto indexData = std::make_unique<unsigned char[]>(data->vertexCount * sizeof(unsigned int));
                for (unsigned int i = 0; i < data->vertexCount; i++)
                    memcpy(indexData.get() + i * sizeof(unsigned int), &i, sizeof(unsigned int));

                shapeMeshData->indexData.push_back(std::move(indexData));

                // Create a single btIndexedMesh object for the mesh interface.
                btIndexedMesh indexedMesh;
                indexedMesh.m_indexType = PHY_INTEGER;
                indexedMesh.m_numTriangles = data->vertexCount / 3;  // assume TRIANGLES primitive type
                indexedMesh.m_numVertices = data->vertexCount;
                indexedMesh.m_triangleIndexBase = shapeMeshData->indexData[0].get();
                indexedMesh.m_triangleIndexStride = sizeof(unsigned int);
                indexedMesh.m_vertexBase = reinterpret_cast<const unsigned char*>(shapeMeshData->vertexData.get());
                indexedMesh.m_vertexStride = sizeof(float) * 3;
                indexedMesh.m_vertexType = PHY_FLOAT;

                // Set the data in the mesh interface.
                meshInterface->addIndexedMesh(indexedMesh, indexedMesh.m_indexType);
            }

            // Create our collision shape object and store shapeMeshData in it.
            collisionShape = std::make_unique<btBvhTriangleMeshShape>(meshInterface.get(), true);
        }

        // Create our collision shape object and store shapeMeshData in it.
        auto shape = std::make_shared<PhysicsCollisionShape>(
            Core::FactoryKey<PhysicsCollisionShape, PhysicsController>{}, PhysicsCollisionShape::SHAPE_MESH,
            std::move(collisionShape), std::move(meshInterface));
        shape->_shapeData = std::move(shapeMeshData);

        _shapes.push_back(shape);

        // Free the temporary mesh data now that it's stored in physics system.
        // unique_ptr automatically handles cleanup when data goes out of scope

        return shape;
    }

    //----------------------------------------------------------------------------
    void PhysicsController::destroyShape(PhysicsCollisionShape* shape) noexcept {
        if (shape) {
            // Remove shape from shape cache.
            auto shapeItr = std::find_if(_shapes.begin(), _shapes.end(), [shape](const PhysicsCollisionShapePtr& ptr) {
                return ptr.get() == shape;
            });
            if (shapeItr != _shapes.end()) {
                _shapes.erase(shapeItr);
            }
            // shared_ptr will automatically destroy the shape when no more references exist
        }
    }

    //----------------------------------------------------------------------------
    std::uint32_t PhysicsController::storeConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b,
                                                     std::unique_ptr<PhysicsConstraint> constraint) noexcept {
        assert(a);
        assert(constraint);
        btDynamicsWorld* world = getWorld();
        assert(world);

        std::uint32_t slot;
        if (!_freeConstraintSlots.empty()) {
            slot = _freeConstraintSlots.back();
            _freeConstraintSlots.pop_back();
        } else if (_constraints.size() < PhysicsConstraintHandle<PhysicsConstraint>::kMaxIndex) {
            slot = static_cast<std::uint32_t>(_constraints.size());
            _constraints.emplace_back();
        } else {
            Log::Error("Too many physics constraints; the constraint was not created.");
            return _kNoSlot;
        }

        constraint->_slot = slot;
        constraint->_controller = this;
        a->addConstraint(constraint.get());
        if (b)
            b->addConstraint(constraint.get());
        world->addConstraint(constraint->_constraint.get());
        _constraints[slot].constraint = std::move(constraint);
        return slot;
    }

    //----------------------------------------------------------------------------
    PhysicsConstraint* PhysicsController::findConstraint(std::uint32_t index, std::uint32_t version) const noexcept {
        if (index == 0 || index > _constraints.size())
            return nullptr;
        const ConstraintSlot& slot = _constraints[index - 1];
        return slot.version == version ? slot.constraint.get() : nullptr;
    }

    //----------------------------------------------------------------------------
    void PhysicsController::destroyConstraint(std::uint32_t index, std::uint32_t version) noexcept {
        if (PhysicsConstraint* constraint = findConstraint(index, version))
            destroyConstraint(*constraint);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::destroyConstraint(PhysicsConstraint& constraint) noexcept {
        const std::uint32_t slotIndex = constraint._slot;
        ConstraintSlot& slot = _constraints[slotIndex];
        assert(slot.constraint.get() == &constraint);

        // Free the slot first: the constraint's destructor calls back into the rigid bodies.
        const std::unique_ptr<PhysicsConstraint> owned = std::move(slot.constraint);
        slot.version = (slot.version + 1) & PhysicsConstraintHandle<PhysicsConstraint>::kVersionMask;
        if (slot.version == 0)
            slot.version = 1;
        _freeConstraintSlots.push_back(slotIndex);
    }

    //----------------------------------------------------------------------------
    bool PhysicsController::checkConstraintRigidBodies(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept {
        assert(a);

        if (!a->supportsConstraints()) {
            assert(a->_node);
            Log::Error("Rigid body '{}' does not support constraints; unexpected behavior may occur.",
                       a->_node->getId());
            return false;
        }

        if (b && !b->supportsConstraints()) {
            assert(b->_node);
            Log::Error("Rigid body '{}' does not support constraints; unexpected behavior may occur.",
                       b->_node->getId());
            return false;
        }

        return true;
    }

    //----------------------------------------------------------------------------
    void PhysicsController::removeConstraint(PhysicsConstraint* constraint) noexcept {
        assert(constraint);
        btDynamicsWorld* world = getWorld();
        assert(world);

        // Find the constraint and remove it from the physics world.
        for (int i = world->getNumConstraints() - 1; i >= 0; i--) {
            btTypedConstraint* currentConstraint = world->getConstraint(i);
            if (constraint->_constraint.get() == currentConstraint) {
                world->removeConstraint(currentConstraint);
                break;
            }
        }
    }

    //----------------------------------------------------------------------------
    PhysicsController::DebugDrawer::DebugDrawer() noexcept
        : _mode(btIDebugDraw::DBG_DrawAabb | btIDebugDraw::DBG_DrawConstraintLimits |
                btIDebugDraw::DBG_DrawConstraints | btIDebugDraw::DBG_DrawContactPoints |
                btIDebugDraw::DBG_DrawWireframe)
        , _lineCount(0) {
        // Vertex shader for drawing colored lines.
        const std::string vs_str{
            "uniform mat4 u_viewProjectionMatrix;\n"
            "attribute vec4 a_position;\n"
            "attribute vec4 a_color;\n"
            "varying vec4 v_color;\n"
            "void main(void) {\n"
            "    v_color = a_color;\n"
            "    gl_Position = u_viewProjectionMatrix * a_position;\n"
            "}"};

        // Fragment shader for drawing colored lines.
        const std::string fs_str = {
#ifdef OPENGL_ES
            "precision highp float;\n"
#endif
            "varying vec4 v_color;\n"
            "void main(void) {\n"
            "   gl_FragColor = v_color;\n"
            "}"};

        const Core::Result<EffectPtr> effect = Effect::createFromSource(vs_str, fs_str);
        if (!effect) {
            Log::Error("Physics debug drawing is off: its shaders did not compile.");
            return;
        }
        auto material = Material::create(effect->get());
        assert(material && material->getStateBlock());
        material->getStateBlock()->setDepthTest(true);
        material->getStateBlock()->setDepthFunction(RenderState::DEPTH_LEQUAL);

        VertexFormat::Element elements[] = {
            VertexFormat::Element(VertexFormat::POSITION, 3),
            VertexFormat::Element(VertexFormat::COLOR, 4),
        };
        _meshBatch = MeshBatch::create(VertexFormat(elements), Mesh::LINES, material, false, 4096, 4096);
    }

    //----------------------------------------------------------------------------
    PhysicsController::DebugDrawer::~DebugDrawer() = default;

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::begin(const Matrix& viewProjection) noexcept {
        if (!_meshBatch)
            return;
        _meshBatch->start();
        _meshBatch->getMaterial()->getParameter("u_viewProjectionMatrix")->setValue(viewProjection);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::end() noexcept {
        if (!_meshBatch)
            return;
        _meshBatch->finish();
        _meshBatch->draw();
        _lineCount = 0;
    }

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::drawLine(const btVector3& from, const btVector3& to,
                                                  const btVector3& fromColor, const btVector3& toColor) noexcept {
        if (!_meshBatch)
            return;

        static DebugDrawer::DebugVertex vertices[2];

        vertices[0].x = from.getX();
        vertices[0].y = from.getY();
        vertices[0].z = from.getZ();
        vertices[0].r = fromColor.getX();
        vertices[0].g = fromColor.getY();
        vertices[0].b = fromColor.getZ();
        vertices[0].a = 1.0f;

        vertices[1].x = to.getX();
        vertices[1].y = to.getY();
        vertices[1].z = to.getZ();
        vertices[1].r = toColor.getX();
        vertices[1].g = toColor.getY();
        vertices[1].b = toColor.getZ();
        vertices[1].a = 1.0f;

        _meshBatch->add(vertices);

        ++_lineCount;
        if (_lineCount >= 4096) {
            // Flush the batch when it gets full (don't want to to grow infinitely)
            end();
            _meshBatch->start();
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::drawLine(const btVector3& from, const btVector3& to,
                                                  const btVector3& color) noexcept {
        drawLine(from, to, color, color);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::drawContactPoint(const btVector3& pointOnB, const btVector3& normalOnB,
                                                          btScalar distance, int lifeTime,
                                                          const btVector3& color) noexcept {
        drawLine(pointOnB, pointOnB + normalOnB, color);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::reportErrorWarning(const char* warningString) noexcept {
        Log::Warning("{}", warningString);
    }

    //----------------------------------------------------------------------------
    void PhysicsController::DebugDrawer::draw3dText(const btVector3& location, const char* textString) noexcept {
        Log::Warning("Physics debug drawing: 3D text is not supported.");
    }

}  // namespace OnePlay::Physics

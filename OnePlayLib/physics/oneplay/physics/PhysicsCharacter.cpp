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

/**
 * Much of the collision detection code for this implementation is based off the
 * btbtKinematicCharacterController class from Bullet Physics 2.7.6.
 */
#include <oneplay/Base.h>
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsCharacter.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/scenes/Scene.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsCharacter);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    static_assert(std::is_same_v<btScalar, float>, "PhysicsCharacter.h declares Bullet's btScalar as float");

    //----------------------------------------------------------------------------
    class PhysicsCharacter::ActionInterface : public btActionInterface {
    public:
        explicit ActionInterface(PhysicsCharacter* character) noexcept;

        void updateAction(btCollisionWorld* collisionWorld, btScalar deltaTimeStep) noexcept override;

        void debugDraw(btIDebugDraw* debugDrawer) noexcept override;

        PhysicsCharacter* character;
    };

    //----------------------------------------------------------------------------
    struct PhysicsCharacter::Impl {
        explicit Impl(PhysicsCharacter* character) noexcept : actionInterface(character) {}

        btVector3 moveVelocity{0, 0, 0};
        btVector3 verticalVelocity{0, 0, 0};
        btVector3 currentVelocity{0, 0, 0};
        btVector3 normalizedVelocity{0, 0, 0};
        btVector3 collisionNormal{0, 0, 0};
        btVector3 currentPosition{0, 0, 0};
        btManifoldArray manifoldArray;
        ActionInterface actionInterface;
    };

    class ClosestNotMeConvexResultCallback : public btCollisionWorld::ClosestConvexResultCallback {
    public:
        /**
         * @see btCollisionWorld::ClosestConvexResultCallback::ClosestConvexResultCallback
         */
        ClosestNotMeConvexResultCallback(PhysicsCollisionObject* me, const btVector3& up, btScalar minSlopeDot) noexcept
            : btCollisionWorld::ClosestConvexResultCallback(btVector3(0.0, 0.0, 0.0), btVector3(0.0, 0.0, 0.0))
            , _me(me)
            , _up(up)
            , _minSlopeDot(minSlopeDot) {}

        /**
         * @see btCollisionWorld::ClosestConvexResultCallback::addSingleResult
         */
        btScalar addSingleResult(btCollisionWorld::LocalConvexResult& convexResult, bool normalInWorldSpace) noexcept {
            PhysicsCollisionObject* object =
                reinterpret_cast<PhysicsCollisionObject*>(convexResult.m_hitCollisionObject->getUserPointer());

            assert(object);
            if (object == _me || object->getType() == PhysicsCollisionObject::GHOST_OBJECT)
                return 1.0f;

            return ClosestConvexResultCallback::addSingleResult(convexResult, normalInWorldSpace);
        }

    protected:
        PhysicsCollisionObject* _me{nullptr};
        const btVector3 _up{0, 0, 0};
        btScalar _minSlopeDot{0};
    };

    //----------------------------------------------------------------------------
    PhysicsCharacter::PhysicsCharacter(Core::FactoryKey<PhysicsCharacter, CollisionObjectFactory> /*key*/,
                                       PhysicsController& controller, Node* node,
                                       const PhysicsCollisionShape::Definition& shape, float mass, int group,
                                       int mask) noexcept
        : PhysicsGhostObject(controller, node, shape, group, mask)
        , _mass(mass)
        , _impl(std::in_place, this) {
        setMaxSlopeAngle(Degrees(45.0f));

        // Set the collision flags on the ghost object to indicate it's a character.
        assert(_ghostObject);
        _ghostObject->setCollisionFlags(_ghostObject->getCollisionFlags() | btCollisionObject::CF_CHARACTER_OBJECT |
                                        btCollisionObject::CF_NO_CONTACT_RESPONSE);

        // Register ourselves as an action on the physics world so we are called back during physics ticks.
        assert(getWorld());
        getWorld()->addAction(&_impl->actionInterface);
    }

    //----------------------------------------------------------------------------
    PhysicsCharacter::~PhysicsCharacter() {
        // Unregister ourselves as action from world.
        assert(getWorld());
        getWorld()->removeAction(&_impl->actionInterface);
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<PhysicsCharacter> PhysicsCharacter::create(PhysicsController& controller, Node* node,
                                                               Properties* properties) noexcept {
        // Check if the properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "collisionObject") {
            Log::Error(
                "Failed to load physics character from properties object: must be non-null object "
                "and have namespace equal to 'collisionObject'.");
            return nullptr;
        }

        // Check that the type is specified and correct.
        const auto& type = properties->getString("type");
        if (type.empty()) {
            Log::Error(
                "Failed to load physics character from properties object; required attribute "
                "'type' is missing.");
            return nullptr;
        }
        if (type != "CHARACTER") {
            Log::Error(
                "Failed to load physics character from properties object; attribute 'type' must "
                "be equal to 'CHARACTER'.");
            return nullptr;
        }

        // Load the physics collision shape definition.
        PhysicsCollisionShape::Definition shape = PhysicsCollisionShape::Definition::create(node, properties);
        if (shape.isEmpty()) {
            Log::Error("Failed to create collision shape during physics character creation.");
            return nullptr;
        }

        // Load the character's parameters.
        properties->rewind();
        float mass = 1.0f;
        float maxStepHeight = 0.1f;
        float maxSlopeAngle = 0.0f;

        while (auto property = properties->getNextProperty()) {
            const auto& name = property->name;
            if (name == "mass") {
                mass = properties->getFloat();
            } else if (name == "maxStepHeight") {
                maxStepHeight = properties->getFloat();
            } else if (name == "maxSlopeAngle") {
                maxSlopeAngle = properties->getFloat();
            } else {
                // Ignore this case (the attributes for the character's collision shape would end up here).
            }
        }

        // Create the physics character.
        auto character = std::make_shared<PhysicsCharacter>(
            Core::FactoryKey<PhysicsCharacter, CollisionObjectFactory>{}, controller, node, shape, mass);
        character->setMaxStepHeight(maxStepHeight);
        character->setMaxSlopeAngle(Degrees(maxSlopeAngle));  // in degrees in scene files

        return character;
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::setMaxSlopeAngle(Radians angle) noexcept {
        _slopeAngle = angle;
        _cosSlopeAngle = std::cos(angle.value());
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::setVelocity(const Vector3& velocity) noexcept {
        _impl->moveVelocity.setValue(velocity.x, velocity.y, velocity.z);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::resetVelocityState() noexcept {
        _forwardVelocity = 0.0f;
        _rightVelocity = 0.0f;
        _impl->verticalVelocity.setZero();
        _impl->currentVelocity.setZero();
        _impl->normalizedVelocity.setZero();
        _impl->moveVelocity.setZero();
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::rotate(const Vector3& axis, Radians angle) noexcept {
        assert(_node);
        _node->rotate(axis, angle);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::rotate(const Quaternion& rotation) noexcept {
        assert(_node);
        _node->rotate(rotation);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::setRotation(const Vector3& axis, Radians angle) noexcept {
        assert(_node);
        _node->setRotation(axis, angle);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::setRotation(const Quaternion& rotation) noexcept {
        assert(_node);
        _node->setRotation(rotation);
    }

    //----------------------------------------------------------------------------
    Vector3 PhysicsCharacter::getCurrentVelocity() const noexcept {
        Vector3 v(_impl->currentVelocity.x(), _impl->currentVelocity.y(), _impl->currentVelocity.z());
        v.x += _impl->verticalVelocity.x();
        v.y += _impl->verticalVelocity.y();
        v.z += _impl->verticalVelocity.z();
        return v;
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::jump(float height, bool force) noexcept {
        // TODO: Add support for different jump modes (i.e. double jump, changing direction in air,
        // holding down jump button for extra height, etc)
        if (!force && !_impl->verticalVelocity.isZero())
            return;

        // v = sqrt(v0^2 + 2 a s)
        //  v0 == initial velocity (zero for jumping)
        //  a == acceleration (inverse gravity)
        //  s == linear displacement (height)
        Vector3 jumpVelocity = _controller.getGravity() * height * 2.0f;
        jumpVelocity.set(
            jumpVelocity.x == 0 ? 0 : std::sqrt(std::fabs(jumpVelocity.x)) * (jumpVelocity.x > 0 ? 1.0f : -1.0f),
            jumpVelocity.y == 0 ? 0 : std::sqrt(std::fabs(jumpVelocity.y)) * (jumpVelocity.y < 0 ? 1.0f : -1.0f),
            jumpVelocity.z == 0 ? 0 : std::sqrt(std::fabs(jumpVelocity.z)) * (jumpVelocity.z > 0 ? 1.0f : -1.0f));
        _impl->verticalVelocity += toBtVector3(jumpVelocity);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::updateCurrentVelocity() noexcept {
        assert(_node);

        Vector3 temp;
        btScalar velocity2 = 0;

        // Reset velocity vector.
        _impl->normalizedVelocity.setValue(0, 0, 0);

        // Add movement velocity contribution.
        if (!_impl->moveVelocity.isZero()) {
            _impl->normalizedVelocity = _impl->moveVelocity;
            velocity2 = _impl->moveVelocity.length2();
        }

        // Add forward velocity contribution.
        if (_forwardVelocity != 0) {
            temp = _node->getWorldMatrix().getForwardVector();
            temp.normalize();
            temp *= -_forwardVelocity;
            _impl->normalizedVelocity += btVector3(temp.x, temp.y, temp.z);
            velocity2 = std::max(std::fabs(velocity2), std::fabs(_forwardVelocity * _forwardVelocity));
        }

        // Add right velocity contribution.
        if (_rightVelocity != 0) {
            temp = _node->getWorldMatrix().getRightVector();
            temp.normalize();
            temp *= _rightVelocity;
            _impl->normalizedVelocity += btVector3(temp.x, temp.y, temp.z);
            velocity2 = std::max(std::fabs(velocity2), std::fabs(_rightVelocity * _rightVelocity));
        }

        // Compute final combined movement vectors
        if (_impl->normalizedVelocity.isZero()) {
            _impl->currentVelocity.setZero();
        } else {
            _impl->normalizedVelocity.normalize();
            _impl->currentVelocity = _impl->normalizedVelocity * std::sqrt(velocity2);
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::stepUp(btCollisionWorld* collisionWorld, btScalar time) noexcept {
        btVector3 targetPosition(_impl->currentPosition);

        if (_impl->verticalVelocity.isZero()) {
            // Simply increase our position by step height to enable us
            // to smoothly move over steps.
            targetPosition += btVector3(0, _stepHeight, 0);
        }

        // TODO: Convex sweep test to ensure we didn't hit anything during the step up.

        _impl->currentPosition = targetPosition;
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::stepForwardAndStrafe(btCollisionWorld* collisionWorld, float time) noexcept {
        updateCurrentVelocity();

        // Calculate final velocity
        btVector3 velocity(_impl->currentVelocity);
        velocity *= time;  // since velocity is in meters per second

        if (velocity.isZero()) {
            // No velocity, so we aren't moving
            return;
        }

        // Translate the target position by the velocity vector (already scaled by t)
        btVector3 targetPosition = _impl->currentPosition + velocity;

        // If physics is disabled, simply update current position without checking collisions
        if (!_physicsEnabled) {
            _impl->currentPosition = targetPosition;
            return;
        }

        // Check for collisions by performing a bullet convex sweep test
        btTransform start;
        btTransform end;
        start.setIdentity();
        end.setIdentity();

        btScalar fraction = 1.0;
        btScalar distance2;

        if (_colliding && (_impl->normalizedVelocity.dot(_impl->collisionNormal) > btScalar(0.0))) {
            updateTargetPositionFromCollision(targetPosition, _impl->collisionNormal);
        }

        int maxIter = 10;

        assert(_ghostObject && _ghostObject->getBroadphaseHandle());
        assert(_collisionShape);
        assert(collisionWorld);
        while (fraction > btScalar(0.01) && maxIter-- > 0) {
            start.setOrigin(_impl->currentPosition);
            end.setOrigin(targetPosition);

            btVector3 sweepDirNegative(_impl->currentPosition - targetPosition);

            ClosestNotMeConvexResultCallback callback(this, sweepDirNegative, btScalar(0.0));
            callback.m_collisionFilterGroup = _ghostObject->getBroadphaseHandle()->m_collisionFilterGroup;
            callback.m_collisionFilterMask = _ghostObject->getBroadphaseHandle()->m_collisionFilterMask;

            _ghostObject->convexSweepTest(static_cast<btConvexShape*>(_collisionShape->getShape()), start, end,
                                          callback, collisionWorld->getDispatchInfo().m_allowedCcdPenetration);

            fraction -= callback.m_closestHitFraction;

            if (callback.hasHit()) {
                Vector3 normal(callback.m_hitNormalWorld.x(), callback.m_hitNormalWorld.y(),
                               callback.m_hitNormalWorld.z());
                PhysicsCollisionObject* o = findCollisionObject(callback.m_hitCollisionObject);
                assert(o);
                if (o->getType() == PhysicsCollisionObject::RIGID_BODY && o->isDynamic()) {
                    PhysicsRigidBody* rb = static_cast<PhysicsRigidBody*>(o);
                    assert(rb);
                    normal.normalize();
                    rb->applyImpulse(_mass * -normal * velocity.length());
                }

                updateTargetPositionFromCollision(targetPosition, callback.m_hitNormalWorld);

                btVector3 currentDir = targetPosition - _impl->currentPosition;
                distance2 = currentDir.length2();
                if (distance2 > FLT_EPSILON) {
                    currentDir.normalize();

                    // If velocity is against original velocity, stop to avoid tiny oscilations in sloping corners.
                    if (currentDir.dot(_impl->normalizedVelocity) <= btScalar(0.0)) {
                        break;
                    }
                }
            } else {
                // Nothing in our way
                break;
            }
        }

        _impl->currentPosition = targetPosition;
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::stepDown(btCollisionWorld* collisionWorld, btScalar time) noexcept {
        assert(getWorld());
        assert(_ghostObject && _ghostObject->getBroadphaseHandle());
        assert(_collisionShape);
        assert(collisionWorld);

        // Contribute gravity to vertical velocity.
        btVector3 gravity = getWorld()->getGravity();
        _impl->verticalVelocity += (gravity * time);

        // Compute new position from vertical velocity.
        btVector3 targetPosition = _impl->currentPosition + (_impl->verticalVelocity * time);
        targetPosition -= btVector3(0, _stepHeight, 0);

        // Perform a convex sweep test between current and target position.
        btTransform start;
        btTransform end;
        start.setIdentity();
        end.setIdentity();

        btScalar fraction = 1.0;
        int maxIter = 10;
        while (fraction > btScalar(0.01) && maxIter-- > 0) {
            start.setOrigin(_impl->currentPosition);
            end.setOrigin(targetPosition);

            btVector3 sweepDirNegative(_impl->currentPosition - targetPosition);

            ClosestNotMeConvexResultCallback callback(this, sweepDirNegative, 0.0);
            callback.m_collisionFilterGroup = _ghostObject->getBroadphaseHandle()->m_collisionFilterGroup;
            callback.m_collisionFilterMask = _ghostObject->getBroadphaseHandle()->m_collisionFilterMask;

            _ghostObject->convexSweepTest(static_cast<btConvexShape*>(_collisionShape->getShape()), start, end,
                                          callback, collisionWorld->getDispatchInfo().m_allowedCcdPenetration);

            fraction -= callback.m_closestHitFraction;

            if (callback.hasHit()) {
                // Collision detected, fix it.
                Vector3 normal(callback.m_hitNormalWorld.x(), callback.m_hitNormalWorld.y(),
                               callback.m_hitNormalWorld.z());
                normal.normalize();

                float dot = normal.dot(Vector3::unitY());
                if (dot > _cosSlopeAngle - kEpsilon) {
                    targetPosition.setInterpolate3(_impl->currentPosition, targetPosition,
                                                   callback.m_closestHitFraction);

                    // Zero out fall velocity when we hit an object going straight down.
                    _impl->verticalVelocity.setZero();
                    break;
                } else {
                    PhysicsCollisionObject* o = findCollisionObject(callback.m_hitCollisionObject);
                    assert(o);
                    if (o->getType() == PhysicsCollisionObject::RIGID_BODY && o->isDynamic()) {
                        PhysicsRigidBody* rb = static_cast<PhysicsRigidBody*>(o);
                        assert(rb);
                        normal.normalize();
                        rb->applyImpulse(_mass * -normal * sqrt(toBtVector3(normal).dot(_impl->verticalVelocity)));
                    }

                    updateTargetPositionFromCollision(targetPosition, toBtVector3(normal));
                }
            } else {
                // Nothing is in the way.
                break;
            }
        }

        // Calculate what the vertical velocity actually is.
        // In cases where the character might not actually be able to move down,
        // but isn't intersecting with an object straight down either, we don't
        // want to keep increasing the vertical velocity until the character
        // randomly drops through the floor when it can finally move due to its
        // vertical velocity having such a great magnitude.
        if (!_impl->verticalVelocity.isZero() && time > 0.0f)
            _impl->verticalVelocity =
                ((targetPosition + btVector3(0.0, _stepHeight, 0.0)) - _impl->currentPosition) / time;

        _impl->currentPosition = targetPosition;
    }

    //----------------------------------------------------------------------------
    /*
     * Returns the reflection direction of a ray going 'direction' hitting a surface with normal 'normal'.
     */
    static btVector3 computeReflectionDirection(const btVector3& direction, const btVector3& normal) noexcept {
        return direction - (btScalar(2.0) * direction.dot(normal)) * normal;
    }

    //----------------------------------------------------------------------------
    /*
     * Returns the portion of 'direction' that is parallel to 'normal'.
     */
    static btVector3 parallelComponent(const btVector3& direction, const btVector3& normal) noexcept {
        btScalar magnitude = direction.dot(normal);
        return normal * magnitude;
    }

    /*
    //----------------------------------------------------------------------------
     * Returns the portion of 'direction' that is perpendicular to 'normal'.
     */
    static btVector3 perpindicularComponent(const btVector3& direction, const btVector3& normal) noexcept {
        return direction - parallelComponent(direction, normal);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::updateTargetPositionFromCollision(btVector3& targetPosition,
                                                             const btVector3& collisionNormal) noexcept {
        btVector3 movementDirection = targetPosition - _impl->currentPosition;
        btScalar movementLength = movementDirection.length();

        if (movementLength > FLT_EPSILON) {
            movementDirection.normalize();

            btVector3 reflectDir = computeReflectionDirection(movementDirection, collisionNormal);
            reflectDir.normalize();

            btVector3 perpindicularDir = perpindicularComponent(reflectDir, collisionNormal);
            targetPosition = _impl->currentPosition;

            // Disallow the character from moving up during collision recovery (using an arbitrary
            // reasonable epsilon). Note that this will need to be generalized to allow for an arbitrary
            // up axis.
            //
            // TO DO: FIX THIS! Fine tuning of this condition is needed. For now we force it true.
            bool forceTrue = true;
            if (forceTrue || perpindicularDir.y() < _stepHeight + 0.001f ||
                collisionNormal.y() > _cosSlopeAngle - kEpsilon) {
                btVector3 perpComponent = perpindicularDir * movementLength;
                targetPosition += perpComponent;
            }
        }
    }

    //----------------------------------------------------------------------------
    bool PhysicsCharacter::fixCollision(btCollisionWorld* world) noexcept {
        assert(_node);
        assert(_ghostObject);
        assert(world && world->getDispatcher());

        bool collision = false;
        btOverlappingPairCache* pairCache = _ghostObject->getOverlappingPairCache();
        assert(pairCache);

        // Tell the world to dispatch collision events for our ghost object.
        world->getDispatcher()->dispatchAllCollisionPairs(pairCache, world->getDispatchInfo(), world->getDispatcher());

        // Store our current world position.
        Vector3 startPosition;
        _node->getWorldMatrix().getTranslation(&startPosition);
        btVector3 currentPosition = toBtVector3(startPosition);

        // Handle all collisions/overlapping pairs.
        btScalar maxPenetration = btScalar(0.0);
        for (size_t i = 0, count = pairCache->getNumOverlappingPairs(); i < count; ++i) {
            _impl->manifoldArray.resize(0);

            // Query contacts between this overlapping pair (store in _impl->manifoldArray).
            btBroadphasePair* collisionPair = &pairCache->getOverlappingPairArray()[i];
            if (collisionPair->m_algorithm) {
                collisionPair->m_algorithm->getAllContactManifolds(_impl->manifoldArray);
            }

            for (size_t j = 0, manifoldCount = _impl->manifoldArray.size(); j < manifoldCount; ++j) {
                btPersistentManifold* manifold = _impl->manifoldArray[j];
                assert(manifold);

                // Get the direction of the contact points (used to scale normal vector in the correct direction).
                btScalar directionSign = manifold->getBody0() == _ghostObject.get() ? -1.0f : 1.0f;

                // Skip ghost objects.
                PhysicsCollisionObject* object = findCollisionObject(
                    (btCollisionObject*)(manifold->getBody0() == _ghostObject.get() ? manifold->getBody1()
                                                                                    : manifold->getBody0()));
                if (!object || object->getType() == PhysicsCollisionObject::GHOST_OBJECT)
                    continue;

                for (size_t p = 0, contactCount = manifold->getNumContacts(); p < contactCount; ++p) {
                    const btManifoldPoint& pt = manifold->getContactPoint(p);

                    // Get penetration distance for this contact point.
                    btScalar dist = pt.getDistance();

                    if (dist < 0.0f) {
                        // A negative distance means the objects are overlapping.
                        if (dist < maxPenetration) {
                            // Store collision normal for this point.
                            maxPenetration = dist;
                            _impl->collisionNormal = pt.m_normalWorldOnB * directionSign;
                        }

                        // Calculate new position for object, which is translated back along the collision normal.
                        currentPosition += pt.m_normalWorldOnB * directionSign * dist * 0.2f;
                        collision = true;
                    }
                }
            }
        }

        // Set the new world transformation to apply to fix the collision.
        Vector3 newPosition = Vector3(currentPosition.x(), currentPosition.y(), currentPosition.z()) - startPosition;
        if (newPosition != Vector3::zero())
            _node->translate(newPosition);

        return collision;
    }

    //----------------------------------------------------------------------------
    PhysicsCharacter::ActionInterface::ActionInterface(PhysicsCharacter* character) noexcept : character(character) {}

    //----------------------------------------------------------------------------
    void PhysicsCharacter::ActionInterface::updateAction(btCollisionWorld* collisionWorld,
                                                         btScalar deltaTimeStep) noexcept {
        character->updateAction(collisionWorld, deltaTimeStep);
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::ActionInterface::debugDraw(btIDebugDraw* debugDrawer) noexcept {
        // Not used yet.
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::updateAction(btCollisionWorld* collisionWorld, btScalar deltaTimeStep) noexcept {
        if (!isEnabled())
            return;

        assert(_ghostObject);
        assert(_node);

        // First check for existing collisions and attempt to respond/fix them.
        // Basically we are trying to move the character so that it does not penetrate
        // any other collision objects in the scene. We need to do this to ensure that
        // the following steps (movement) start from a clean slate, where the character
        // is not colliding with anything. Also, this step handles collision between
        // dynamic objects (i.e. objects that moved and now intersect the character).
        if (_physicsEnabled) {
            _colliding = false;
            int stepCount = 0;
            while (fixCollision(collisionWorld)) {
                _colliding = true;

                if (++stepCount > 4) {
                    // Most likely we are wedged between a number of different collision objects.
                    break;
                }
            }
        }

        // Update current and target world positions.
        btVector3 startPosition = _ghostObject->getWorldTransform().getOrigin();
        _impl->currentPosition = startPosition;

        // Process movement in the up direction.
        if (_physicsEnabled)
            stepUp(collisionWorld, deltaTimeStep);

        // Process horizontal movement.
        stepForwardAndStrafe(collisionWorld, deltaTimeStep);

        // Process movement in the down direction.
        if (_physicsEnabled)
            stepDown(collisionWorld, deltaTimeStep);

        // Set new position.
        btVector3 newPosition = _impl->currentPosition - startPosition;
        Vector3 translation = Vector3(newPosition.x(), newPosition.y(), newPosition.z());
        if (translation != Vector3::zero())
            _node->translate(translation);
    }

    //----------------------------------------------------------------------------
    btCollisionObject* PhysicsCharacter::getCollisionObject() const noexcept {
        return _ghostObject.get();
    }

    //----------------------------------------------------------------------------
    void PhysicsCharacter::setVelocity(float x, float y, float z) noexcept {
        _impl->moveVelocity.setValue(x, y, z);
    }

}  // namespace OnePlay::Physics

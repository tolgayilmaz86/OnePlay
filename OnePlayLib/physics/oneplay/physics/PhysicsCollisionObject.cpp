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
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsCharacter.h>
#include <oneplay/physics/PhysicsCollisionObject.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsGhostObject.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/physics/PhysicsVehicle.h>
#include <oneplay/physics/PhysicsVehicleWheel.h>
#include <oneplay/physics/detail/PhysicsMotionState.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    static_assert(kPhysicsCollisionGroupDefault == btBroadphaseProxy::DefaultFilter);
    static_assert(kPhysicsCollisionMaskDefault == btBroadphaseProxy::AllFilter);

    /**
     * Internal class used to implement the collidesWith(PhysicsCollisionObject*) function.
     */
    struct CollidesWithCallback : public btCollisionWorld::ContactResultCallback {
        /**
         * Called with each contact. Needed to implement collidesWith(PhysicsCollisionObject*).
         */
        btScalar addSingleResult(btManifoldPoint& cp, const btCollisionObjectWrapper* a, int partIdA, int indexA,
                                 const btCollisionObjectWrapper* b, int partIdB, int indexB) noexcept {
            result = true;
            return 0.0f;
        }

        /**
         * The result of the callback.
         */
        bool result;
    };

    //----------------------------------------------------------------------------
    PhysicsCollisionObject::PhysicsCollisionObject(PhysicsController& controller, Node* node, int group,
                                                   int mask) noexcept
        : NodeComponent(Core::typeId<PhysicsCollisionObject>())
        , _node(node)
        , _controller(controller)
        , _group(group)
        , _mask(mask) {
        //----------------------------------------------------------------------------
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject::~PhysicsCollisionObject() {
        _controller.destroyShape(_collisionShape.get());
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Type PhysicsCollisionObject::getShapeType() const noexcept {
        assert(getCollisionShape());
        return getCollisionShape()->getType();
    }

    //----------------------------------------------------------------------------
    bool PhysicsCollisionObject::isKinematic() const noexcept {
        switch (getType()) {
            case GHOST_OBJECT:
            case CHARACTER: return true;
            default: assert(getCollisionObject()); return getCollisionObject()->isKinematicObject();
        }
    }

    //----------------------------------------------------------------------------
    bool PhysicsCollisionObject::isStatic() const noexcept {
        switch (getType()) {
            case GHOST_OBJECT:
            case CHARACTER: return false;
            default: assert(getCollisionObject()); return getCollisionObject()->isStaticObject();
        }
    }

    //----------------------------------------------------------------------------
    bool PhysicsCollisionObject::isDynamic() const noexcept {
        assert(getCollisionObject());
        return !getCollisionObject()->isStaticOrKinematicObject();
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::setEnabled(bool enable) noexcept {
        if (enable) {
            if (!_enabled) {
                _controller.addCollisionObject(*this);
                _motionState->updateTransformFromNode();
                _enabled = true;
            }
        } else {
            if (_enabled) {
                _controller.removeCollisionObject(*this, false);
                _enabled = false;
            }
        }
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject::CollisionSignal& PhysicsCollisionObject::onCollision(
        PhysicsCollisionObject* other) noexcept {
        return _controller.collisionSignal(this, other);
    }

    //----------------------------------------------------------------------------
    bool PhysicsCollisionObject::collidesWith(PhysicsCollisionObject* object) const noexcept {
        assert(_controller.getWorld());
        assert(object && object->getCollisionObject());
        assert(getCollisionObject());

        static CollidesWithCallback callback;

        callback.result = false;
        _controller.getWorld()->contactPairTest(getCollisionObject(), object->getCollisionObject(), callback);
        return callback.result;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject::CollisionPair::CollisionPair(PhysicsCollisionObject* objectA,
                                                         PhysicsCollisionObject* objectB) noexcept
        : objectA(objectA)
        , objectB(objectB) {
        // unused
    }

    //----------------------------------------------------------------------------
    bool PhysicsCollisionObject::CollisionPair::operator<(const CollisionPair& collisionPair) const noexcept {
        // A pair is the same whichever of its objects comes first: compare the lower ones, then the higher.
        const std::less<> before;
        const auto [low, high] = std::minmax(objectA, objectB, before);
        const auto [otherLow, otherHigh] = std::minmax(collisionPair.objectA, collisionPair.objectB, before);
        return low != otherLow ? before(low, otherLow) : before(high, otherHigh);
    }

    //----------------------------------------------------------------------------
    btDynamicsWorld* PhysicsCollisionObject::getWorld() const noexcept {
        return _controller.getWorld();
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::addToWorld() noexcept {
        _controller.addCollisionObject(*this);
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::removeFromWorld(bool removeCollisions) noexcept {
        _controller.removeCollisionObject(*this, removeCollisions);
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShapePtr PhysicsCollisionObject::createShape(Node* node,
                                                                 const PhysicsCollisionShape::Definition& shape,
                                                                 Vector3* centerOfMassOffset, bool dynamic) noexcept {
        return _controller.createShape(node, shape, centerOfMassOffset, dynamic);
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject* PhysicsCollisionObject::findCollisionObject(
        const btCollisionObject* object) const noexcept {
        return _controller.getCollisionObject(object);
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::destroyConstraint(PhysicsConstraint& constraint) noexcept {
        _controller.destroyConstraint(constraint);
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject::PhysicsMotionState::PhysicsMotionState(Node* node, PhysicsCollisionObject* collisionObject,
                                                                   const Vector3* centerOfMassOffset) noexcept
        : _node(node)
        , _collisionObject(collisionObject)
        , _centerOfMassOffset(btTransform::getIdentity()) {
        if (centerOfMassOffset) {
            // Store the center of mass offset.
            _centerOfMassOffset.setOrigin(toBtVector3(*centerOfMassOffset));
        }

        updateTransformFromNode();
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::PhysicsMotionState::getWorldTransform(btTransform& transform) const noexcept {
        assert(_node);
        assert(_collisionObject);

        if (_collisionObject->isKinematic())
            updateTransformFromNode();

        transform = _centerOfMassOffset.inverse() * _worldTransform;
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::PhysicsMotionState::setWorldTransform(const btTransform& transform) noexcept {
        assert(_node);

        _worldTransform = transform * _centerOfMassOffset;

        const btQuaternion& rot = _worldTransform.getRotation();
        const btVector3& pos = _worldTransform.getOrigin();

        _node->setRotation(rot.x(), rot.y(), rot.z(), rot.w());
        _node->setTranslation(pos.x(), pos.y(), pos.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::PhysicsMotionState::updateTransformFromNode() const noexcept {
        assert(_node);

        // Store the initial world transform (minus the scale) for use by Bullet later on.
        Quaternion rotation;
        const Matrix& m = _node->getWorldMatrix();
        std::ignore = m.getRotation(&rotation);

        if (!_centerOfMassOffset.getOrigin().isZero()) {
            // When there is a center of mass offset, we modify the initial world transformation
            // so that when physics is initially applied, the object is in the correct location.
            btTransform offset =
                btTransform(toBtQuaternion(rotation), btVector3(0.0f, 0.0f, 0.0f)) * _centerOfMassOffset.inverse();

            btVector3 origin(m.m[12] + _centerOfMassOffset.getOrigin().getX() + offset.getOrigin().getX(),
                             m.m[13] + _centerOfMassOffset.getOrigin().getY() + offset.getOrigin().getY(),
                             m.m[14] + _centerOfMassOffset.getOrigin().getZ() + offset.getOrigin().getZ());
            _worldTransform = btTransform(toBtQuaternion(rotation), origin);
        } else {
            _worldTransform = btTransform(toBtQuaternion(rotation), btVector3(m.m[12], m.m[13], m.m[14]));
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsCollisionObject::PhysicsMotionState::setCenterOfMassOffset(const Vector3& centerOfMassOffset) noexcept {
        _centerOfMassOffset.setOrigin(toBtVector3(centerOfMassOffset));
    }

}  // namespace OnePlay::Physics

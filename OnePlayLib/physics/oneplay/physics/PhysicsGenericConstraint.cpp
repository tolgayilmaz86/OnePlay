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
#include <oneplay/physics/PhysicsGenericConstraint.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Math;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsGenericConstraint::PhysicsGenericConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept
        : PhysicsConstraint(a, b) {
        assert(a && a->_body && a->getNode());

        if (b) {
            assert(b->_body && b->getNode());
            Vector3 origin = centerOfMassMidpoint(*a->getNode(), *b->getNode());
            _constraint = std::make_unique<btGeneric6DofConstraint>(*a->_body, *b->_body,
                                                                    getTransformOffset(*a->getNode(), origin),
                                                                    getTransformOffset(*b->getNode(), origin), true);
        } else {
            _constraint = std::make_unique<btGeneric6DofConstraint>(*a->_body, btTransform::getIdentity(), true);
        }
    }

    //----------------------------------------------------------------------------
    PhysicsGenericConstraint::PhysicsGenericConstraint(PhysicsRigidBody* a, const Quaternion& rotationOffsetA,
                                                       const Vector3& translationOffsetA, PhysicsRigidBody* b,
                                                       const Quaternion& rotationOffsetB,
                                                       const Vector3& translationOffsetB) noexcept
        : PhysicsConstraint(a, b) {
        assert(a && a->_body && a->getNode());

        // Take scale into account for the first node's translation offset.
        Vector3 sA;
        a->getNode()->getWorldMatrix().getScale(&sA);
        Vector3 tA(translationOffsetA.x * sA.x, translationOffsetA.y * sA.y, translationOffsetA.z * sA.z);

        if (b) {
            assert(b->_body && b->getNode());

            // Take scale into account for the second node's translation offset.
            Vector3 sB;
            b->getNode()->getWorldMatrix().getScale(&sB);
            Vector3 tB(translationOffsetB.x * sB.x, translationOffsetB.y * sB.y, translationOffsetB.z * sB.z);

            btTransform frameInA(toBtQuaternion(rotationOffsetA), toBtVector3(tA));
            btTransform frameInB(toBtQuaternion(rotationOffsetB), toBtVector3(tB));
            _constraint = std::make_unique<btGeneric6DofConstraint>(*a->_body, *b->_body, frameInA, frameInB, true);
        } else {
            btTransform frameInA(toBtQuaternion(rotationOffsetA), toBtVector3(tA));
            _constraint = std::make_unique<btGeneric6DofConstraint>(*a->_body, frameInA, true);
        }
    }

    //----------------------------------------------------------------------------
    PhysicsGenericConstraint::~PhysicsGenericConstraint() {
        // unique_ptr members automatically cleaned up
    }

    //----------------------------------------------------------------------------
    const Math::Quaternion& PhysicsGenericConstraint::getRotationOffsetA() const noexcept {
        if (!_rotationOffsetA)
            _rotationOffsetA = std::make_unique<Math::Quaternion>();

        assert(_constraint);
        btQuaternion ro = static_cast<btGeneric6DofConstraint*>(_constraint.get())->getFrameOffsetA().getRotation();
        _rotationOffsetA->set(ro.x(), ro.y(), ro.z(), ro.w());
        return *_rotationOffsetA;
    }

    //----------------------------------------------------------------------------
    const Math::Quaternion& PhysicsGenericConstraint::getRotationOffsetB() const noexcept {
        if (!_rotationOffsetB)
            _rotationOffsetB = std::make_unique<Math::Quaternion>();

        assert(_constraint);
        btQuaternion ro = static_cast<btGeneric6DofConstraint*>(_constraint.get())->getFrameOffsetB().getRotation();
        _rotationOffsetB->set(ro.x(), ro.y(), ro.z(), ro.w());
        return *_rotationOffsetB;
    }

    //----------------------------------------------------------------------------
    const Math::Vector3& PhysicsGenericConstraint::getTranslationOffsetA() const noexcept {
        if (!_translationOffsetA)
            _translationOffsetA = std::make_unique<Math::Vector3>();

        assert(_constraint);
        btVector3 to = static_cast<btGeneric6DofConstraint*>(_constraint.get())->getFrameOffsetA().getOrigin();
        _translationOffsetA->set(to.x(), to.y(), to.z());
        return *_translationOffsetA;
    }

    //----------------------------------------------------------------------------
    const Math::Vector3& PhysicsGenericConstraint::getTranslationOffsetB() const noexcept {
        if (!_translationOffsetB)
            _translationOffsetB = std::make_unique<Math::Vector3>();

        assert(_constraint);
        btVector3 to = static_cast<btGeneric6DofConstraint*>(_constraint.get())->getFrameOffsetB().getOrigin();
        _translationOffsetB->set(to.x(), to.y(), to.z());
        return *_translationOffsetB;
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setAngularLowerLimit(const Math::Vector3& limits) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())->setAngularLowerLimit(toBtVector3(limits));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setAngularUpperLimit(const Math::Vector3& limits) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())->setAngularUpperLimit(toBtVector3(limits));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setLinearLowerLimit(const Math::Vector3& limits) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())->setLinearLowerLimit(toBtVector3(limits));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setLinearUpperLimit(const Math::Vector3& limits) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())->setLinearUpperLimit(toBtVector3(limits));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setRotationOffsetA(const Math::Quaternion& rotationOffset) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())
            ->getFrameOffsetA()
            .setRotation(toBtQuaternion(rotationOffset));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setRotationOffsetB(const Math::Quaternion& rotationOffset) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())
            ->getFrameOffsetB()
            .setRotation(toBtQuaternion(rotationOffset));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setTranslationOffsetA(const Math::Vector3& translationOffset) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())
            ->getFrameOffsetA()
            .setOrigin(toBtVector3(translationOffset));
    }

    //----------------------------------------------------------------------------
    void PhysicsGenericConstraint::setTranslationOffsetB(const Math::Vector3& translationOffset) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofConstraint*>(_constraint.get())
            ->getFrameOffsetB()
            .setOrigin(toBtVector3(translationOffset));
    }

}  // namespace OnePlay::Physics

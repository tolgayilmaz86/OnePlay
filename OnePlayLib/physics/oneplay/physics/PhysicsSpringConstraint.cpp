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
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/physics/PhysicsSpringConstraint.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Math;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsSpringConstraint::PhysicsSpringConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept {
        assert(a && a->_body);
        assert(b && b->_body);

        // Initialize the physics rigid body references since we don't call the PhysicsConstraint
        // constructor that does it properly automatically.
        _a = a;
        _b = b;

        Vector3 origin = centerOfMassMidpoint(*a->getNode(), *b->getNode());
        _constraint = std::make_unique<btGeneric6DofSpringConstraint>(*a->_body, *b->_body,
                                                                      getTransformOffset(*a->getNode(), origin),
                                                                      getTransformOffset(*b->getNode(), origin), true);
    }

    //----------------------------------------------------------------------------
    PhysicsSpringConstraint::PhysicsSpringConstraint(PhysicsRigidBody* a, const Quaternion& rotationOffsetA,
                                                     const Vector3& translationOffsetA, PhysicsRigidBody* b,
                                                     const Quaternion& rotationOffsetB,
                                                     const Vector3& translationOffsetB) noexcept {
        assert(a && a->_body && a->getNode());
        assert(b && b->_body && b->getNode());

        // Initialize the physics rigid body references since we don't call the PhysicsConstraint
        // constructor that does it properly automatically.
        _a = a;
        _b = b;

        // Take scale into account for the translation offsets.
        Vector3 sA;
        a->getNode()->getWorldMatrix().getScale(&sA);
        Vector3 tA(translationOffsetA.x * sA.x, translationOffsetA.y * sA.y, translationOffsetA.z * sA.z);

        Vector3 sB;
        b->getNode()->getWorldMatrix().getScale(&sB);
        Vector3 tB(translationOffsetB.x * sB.x, translationOffsetB.y * sB.y, translationOffsetB.z * sB.z);

        btTransform frameInA(toBtQuaternion(rotationOffsetA), toBtVector3(tA));
        btTransform frameInB(toBtQuaternion(rotationOffsetB), toBtVector3(tB));
        _constraint = std::make_unique<btGeneric6DofSpringConstraint>(*a->_body, *b->_body, frameInA, frameInB, true);
    }

    //----------------------------------------------------------------------------
    void PhysicsSpringConstraint::setStrength(SpringProperty property, float strength) noexcept {
        assert(_constraint);
        if (strength < kEpsilon)
            static_cast<btGeneric6DofSpringConstraint*>(_constraint.get())->enableSpring(toUnderlying(property), false);
        else {
            static_cast<btGeneric6DofSpringConstraint*>(_constraint.get())->enableSpring(toUnderlying(property), true);
            static_cast<btGeneric6DofSpringConstraint*>(_constraint.get())
                ->setStiffness(toUnderlying(property), strength);
            static_cast<btGeneric6DofSpringConstraint*>(_constraint.get())->setEquilibriumPoint(toUnderlying(property));
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsSpringConstraint::setDamping(SpringProperty property, float damping) noexcept {
        assert(_constraint);
        static_cast<btGeneric6DofSpringConstraint*>(_constraint.get())->setDamping(toUnderlying(property), damping);
        static_cast<btGeneric6DofSpringConstraint*>(_constraint.get())->setEquilibriumPoint(toUnderlying(property));
    }

}  // namespace OnePlay::Physics

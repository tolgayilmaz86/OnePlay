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
#include <oneplay/physics/NodePhysics.h>
#include <oneplay/physics/PhysicsConstraint.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/physics/detail/PhysicsMotionState.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsConstraint);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsConstraint::PhysicsConstraint(PhysicsRigidBody* a, PhysicsRigidBody* b) noexcept : _a(a), _b(b) {}

    //----------------------------------------------------------------------------
    PhysicsConstraint::~PhysicsConstraint() {
        // Remove the physics rigid bodies' references to this constraint.
        if (_a)
            _a->removeConstraint(this);
        if (_b)
            _b->removeConstraint(this);

        // Remove the constraint from the physics world, if the controller put it there.
        if (_controller)
            _controller->removeConstraint(this);
    }

    //----------------------------------------------------------------------------
    Vector3 PhysicsConstraint::centerOfMassMidpoint(const Node& a, const Node& b) noexcept {
        Vector3 tA, tB;
        a.getWorldMatrix().getTranslation(&tA);
        b.getWorldMatrix().getTranslation(&tB);

        tA = getWorldCenterOfMass(a);
        tB = getWorldCenterOfMass(b);

        Vector3 d(tA, tB);
        d.scale(0.5f);
        Vector3 c(tA);
        c.add(d);

        return c;
    }

    //----------------------------------------------------------------------------
    Quaternion PhysicsConstraint::getRotationOffset(const Node& node, const Vector3& point) noexcept {
        // Create a translation matrix that translates to the given origin.
        Matrix m = Matrix::createTranslation(point);

        // Calculate the rotation offset to the rigid body by transforming
        // the translation matrix above into the rigid body's local space
        // (multiply by the inverse world matrix) and extracting the rotation.
        Matrix mi;
        std::ignore = node.getWorldMatrix().invert(&mi);
        mi.multiply(m);

        Quaternion r;
        std::ignore = mi.getRotation(&r);

        return r;
    }

    //----------------------------------------------------------------------------
    Vector3 PhysicsConstraint::getTranslationOffset(const Node& node, const Vector3& point) noexcept {
        // Create a translation matrix that translates to the given origin.
        Matrix m = Matrix::createTranslation(point);

        // Calculate the translation offset to the rigid body by transforming
        // the translation matrix above into the rigid body's local space
        // (multiply by the inverse world matrix) and extracting the translation.
        Matrix mi;
        std::ignore = node.getWorldMatrix().invert(&mi);
        mi.multiply(m);

        Vector3 t;
        mi.getTranslation(&t);

        Vector3 s;
        node.getWorldMatrix().getScale(&s);

        t.x *= s.x;
        t.y *= s.y;
        t.z *= s.z;

        t = offsetByCenterOfMass(node, t);

        return t;
    }

    //----------------------------------------------------------------------------
    btTransform PhysicsConstraint::getTransformOffset(const Node& node, const Vector3& origin) noexcept {
        // Create a translation matrix that translates to the given origin.
        Matrix m = Matrix::createTranslation(origin);

        // Calculate the translation and rotation offset to the rigid body
        // by transforming the translation matrix above into the rigid body's
        // local space (multiply by the inverse world matrix and extract components).
        Matrix mi;
        std::ignore = node.getWorldMatrix().invert(&mi);
        mi.multiply(m);

        Quaternion r;
        std::ignore = mi.getRotation(&r);

        Vector3 t;
        mi.getTranslation(&t);

        Vector3 s;
        node.getWorldMatrix().getScale(&s);

        t.x *= s.x;
        t.y *= s.y;
        t.z *= s.z;

        t = offsetByCenterOfMass(node, t);

        return btTransform(toBtQuaternion(r), toBtVector3(t));
    }

    //----------------------------------------------------------------------------
    Vector3 PhysicsConstraint::getWorldCenterOfMass(const Node& node) noexcept {
        const BoundingSphere& sphere = node.getBoundingSphere();
        if (!(sphere.center.isZero() && sphere.radius == 0)) {
            // The world-space center of mass is the sphere's center.
            return sphere.center;
        }

        // Warn the user that the node has no bounding volume.
        Log::Warning(
            "Node {}' has no bounding volume - center of mass is defaulting to local "
            "coordinate "
            "origin.",
            node.getId());

        Vector3 center;
        node.getWorldMatrix().transformPoint(&center);
        return center;
    }

    //----------------------------------------------------------------------------
    Vector3 PhysicsConstraint::offsetByCenterOfMass(const Node& node, const Vector3& v) noexcept {
        assert(Physics::getCollisionObject(node) && Physics::getCollisionObject(node)->_motionState);
        btVector3 centerOfMassOffset = Physics::getCollisionObject(node)->_motionState->_centerOfMassOffset.getOrigin();
        return Vector3(v.x + centerOfMassOffset.x(), v.y + centerOfMassOffset.y(), v.z + centerOfMassOffset.z());
    }

    //----------------------------------------------------------------------------
    float PhysicsConstraint::getBreakingImpulse() const noexcept {
        return _constraint->getBreakingImpulseThreshold();
    }

    //----------------------------------------------------------------------------
    void PhysicsConstraint::setBreakingImpulse(float impulse) noexcept {
        _constraint->setBreakingImpulseThreshold(impulse);
    }

    //----------------------------------------------------------------------------
    bool PhysicsConstraint::isEnabled() const noexcept {
        return _constraint->isEnabled();
    }

    //----------------------------------------------------------------------------
    void PhysicsConstraint::setEnabled(bool enabled) noexcept {
        _constraint->setEnabled(enabled);
    }

}  // namespace OnePlay::Physics

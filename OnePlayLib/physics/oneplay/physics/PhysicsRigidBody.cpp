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
#include <oneplay/graphics/HeightFieldDrawable.h>
#include <oneplay/graphics/Image.h>
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/physics/detail/PhysicsMotionState.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsRigidBody);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsRigidBody::PhysicsRigidBody(Core::FactoryKey<PhysicsRigidBody, CollisionObjectFactory> /*key*/,
                                       PhysicsController& controller, Node* node,
                                       const PhysicsCollisionShape::Definition& shape, const Parameters& parameters,
                                       int group, int mask) noexcept
        : PhysicsCollisionObject(controller, node, group, mask)
        , _mass(parameters.mass) {
        assert(_node);

        // Create our collision shape.
        Vector3 centerOfMassOffset;
        _collisionShape = createShape(node, shape, &centerOfMassOffset, parameters.mass != 0.0f);
        assert(_collisionShape && _collisionShape->getShape());

        // Create motion state object.
        _motionState = std::make_unique<PhysicsMotionState>(
            node, this, (centerOfMassOffset.lengthSquared() > kEpsilon) ? &centerOfMassOffset : nullptr);

        // If the mass is non-zero, then the object is dynamic so we calculate the local
        // inertia. However, if the collision shape is a triangle mesh, we don't calculate
        // inertia since Bullet doesn't currently support this.
        btVector3 localInertia(0.0f, 0.0f, 0.0f);
        if (parameters.mass != 0.0f)
            _collisionShape->getShape()->calculateLocalInertia(parameters.mass, localInertia);

        // Create the Bullet physics rigid body object.
        btRigidBody::btRigidBodyConstructionInfo rbInfo(parameters.mass, nullptr, _collisionShape->getShape(),
                                                        localInertia);
        rbInfo.m_friction = parameters.friction;
        rbInfo.m_restitution = parameters.restitution;
        rbInfo.m_linearDamping = parameters.linearDamping;
        rbInfo.m_angularDamping = parameters.angularDamping;

        // Create + assign the new bullet rigid body object.
        _body = std::make_unique<btRigidBody>(rbInfo);

        // Set motion state after rigid body assignment, since bullet will callback on the motion state
        // interface to query the initial transform and it will need to access to rigid body (_body).
        _body->setMotionState(_motionState.get());

        // Set other initially defined properties.
        setKinematic(parameters.kinematic);
        setAnisotropicFriction(parameters.anisotropicFriction);
        setAngularFactor(parameters.angularFactor);
        setLinearFactor(parameters.linearFactor);

        // Add ourself to the physics world.
        addToWorld();

        if (_collisionShape->getType() == PhysicsCollisionShape::SHAPE_HEIGHTFIELD) {
            // Add a listener on the node's transform so we can track dirty changes to calculate
            // an inverse matrix for transforming heightfield points between world and local space.
            _nodeChanged = _node->onChanged.connect<&PhysicsRigidBody::transformChanged>(*this);
        }
    }

    //----------------------------------------------------------------------------
    PhysicsRigidBody::~PhysicsRigidBody() {
        assert(_collisionShape);
        assert(_node);

        // Destroy the constraints linked to this rigid body. While it does, their destructors do not
        // take them out of _constraints.
        _inDestructor = true;
        for (PhysicsConstraint* constraint : _constraints)
            destroyConstraint(*constraint);
        _constraints.clear();

        // Remove collision object from physics controller.
        removeFromWorld(true);

        // _body goes with the rigid body.
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::applyForce(const Vector3& force, const Vector3* relativePosition) noexcept {
        // If the force is significant enough, activate the rigid body
        // to make sure that it isn't sleeping and apply the force.
        if (force.lengthSquared() > kEpsilon) {
            assert(_body);
            _body->activate();
            if (relativePosition)
                _body->applyForce(toBtVector3(force), toBtVector3(*relativePosition));
            else
                _body->applyCentralForce(toBtVector3(force));
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::applyImpulse(const Vector3& impulse, const Vector3* relativePosition) noexcept {
        // If the impulse is significant enough, activate the rigid body
        // to make sure that it isn't sleeping and apply the impulse.
        if (impulse.lengthSquared() > kEpsilon) {
            assert(_body);
            _body->activate();
            if (relativePosition) {
                _body->applyImpulse(toBtVector3(impulse), toBtVector3(*relativePosition));
            } else
                _body->applyCentralImpulse(toBtVector3(impulse));
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::applyTorque(const Vector3& torque) noexcept {
        // If the torque is significant enough, activate the rigid body
        // to make sure that it isn't sleeping and apply the torque.
        if (torque.lengthSquared() > kEpsilon) {
            assert(_body);
            _body->activate();
            _body->applyTorque(toBtVector3(torque));
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::applyTorqueImpulse(const Vector3& torque) noexcept {
        // If the torque impulse is significant enough, activate the rigid body
        // to make sure that it isn't sleeping and apply the torque impulse.
        if (torque.lengthSquared() > kEpsilon) {
            assert(_body);
            _body->activate();
            _body->applyTorqueImpulse(toBtVector3(torque));
        }
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<PhysicsRigidBody> PhysicsRigidBody::create(PhysicsController& controller, Node* node,
                                                               Properties* properties,
                                                               const std::string& nspace) noexcept {
        // Check if the properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "collisionObject") {
            Log::Error(
                "Failed to load rigid body from properties object: must be non-null object and "
                "have namespace equal to 'collisionObject'.");
            return nullptr;
        }

        // Check that the type is specified and correct.
        const auto& type = properties->getString("type");
        if (type.empty()) {
            Log::Error(
                "Failed to load physics rigid body from properties object; required attribute "
                "'type' is missing.");
            return nullptr;
        }
        if (type != nspace) {
            Log::Error(
                "Failed to load physics rigid body from properties object; attribute 'type' must "
                "be equal to '{}'.",
                nspace);
            return nullptr;
        }

        // Load the physics collision shape definition.
        PhysicsCollisionShape::Definition shape = PhysicsCollisionShape::Definition::create(node, properties);
        if (shape.isEmpty()) {
            Log::Error("Failed to create collision shape during rigid body creation.");
            return nullptr;
        }

        // Set the rigid body parameters to their defaults.
        Parameters parameters;
        std::optional<Vector3> gravity;

        // Load the defined rigid body parameters.
        properties->rewind();

        while (auto property = properties->getNextProperty()) {
            const auto& name = property->name;

            if (name == "mass") {
                parameters.mass = properties->getFloat();
            } else if (name == "friction") {
                parameters.friction = properties->getFloat();
            } else if (name == "restitution") {
                parameters.restitution = properties->getFloat();
            } else if (name == "linearDamping") {
                parameters.linearDamping = properties->getFloat();
            } else if (name == "angularDamping") {
                parameters.angularDamping = properties->getFloat();
            } else if (name == "kinematic") {
                parameters.kinematic = properties->getBool();
            } else if (name == "anisotropicFriction") {
                parameters.anisotropicFriction =
                    properties->get<Vector3>(kEmptyString).value_or(parameters.anisotropicFriction);
            } else if (name == "gravity") {
                gravity = properties->get<Vector3>(kEmptyString);
            } else if (name == "angularFactor") {
                parameters.angularFactor = properties->get<Vector3>(kEmptyString).value_or(parameters.angularFactor);
            } else if (name == "linearFactor") {
                parameters.linearFactor = properties->get<Vector3>(kEmptyString).value_or(parameters.linearFactor);
            } else {
                // Ignore this case (the attributes for the rigid body's collision shape would end up here).
            }
        }

        // Create the rigid body.
        auto body = std::make_shared<PhysicsRigidBody>(Core::FactoryKey<PhysicsRigidBody, CollisionObjectFactory>{},
                                                       controller, node, shape, parameters);

        if (gravity) {
            body->setGravity(*gravity);
        }

        return body;
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setKinematic(bool kinematic) noexcept {
        assert(_body);

        if (kinematic) {
            _body->setCollisionFlags(_body->getCollisionFlags() | btCollisionObject::CF_KINEMATIC_OBJECT);
            _body->setActivationState(DISABLE_DEACTIVATION);
        } else {
            _body->setCollisionFlags(_body->getCollisionFlags() & ~btCollisionObject::CF_KINEMATIC_OBJECT);
            _body->setActivationState(ACTIVE_TAG);
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setEnabled(bool enable) noexcept {
        PhysicsCollisionObject::setEnabled(enable);
        if (enable)
            _body->setMotionState(_motionState.get());
    }

    //----------------------------------------------------------------------------
    float PhysicsRigidBody::getHeight(float x, float z) const noexcept {
        assert(_collisionShape);
        assert(_node);

        // If our node has a terrain, call getHeight() on it since we need to factor in local
        // scaling on the terrain into the height calculation.
        if (Graphics::Drawable* drawable = _node->getDrawable()) {
            if (Graphics::HeightFieldDrawable* terrain = drawable->asHeightFieldDrawable())
                return terrain->getHeight(x, z);
        }

        // This function is only supported for heightfield rigid bodies.
        if (_collisionShape->getType() != PhysicsCollisionShape::SHAPE_HEIGHTFIELD) {
            Log::Warning("Attempting to get the height of a non-heightfield rigid body.");
            return 0.0f;
        }

        assert(_collisionShape->getHeightfieldData());

        // Ensure inverse matrix is updated so we can transform from world back into local heightfield coordinates for
        // indexing
        if (_collisionShape->getHeightfieldData()->inverseIsDirty) {
            _collisionShape->getHeightfieldData()->inverseIsDirty = false;

            std::ignore = _node->getWorldMatrix().invert(&_collisionShape->getHeightfieldData()->inverse);
        }

        // Calculate the correct x, z position relative to the heightfield data.
        float cols = _collisionShape->getHeightfieldData()->heightfield->getColumnCount();
        float rows = _collisionShape->getHeightfieldData()->heightfield->getRowCount();

        assert(cols > 0);
        assert(rows > 0);

        Vector3 v = _collisionShape->getHeightfieldData()->inverse * Vector3(x, 0.0f, z);
        x = v.x + (cols - 1) * 0.5f;
        z = v.z + (rows - 1) * 0.5f;

        // Get the unscaled height value from the HeightField
        float height = _collisionShape->getHeightfieldData()->heightfield->getHeight(x, z);

        // Apply scale back to height
        Vector3 worldScale;
        _node->getWorldMatrix().getScale(&worldScale);
        height *= worldScale.y;

        return height;
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::addConstraint(PhysicsConstraint* constraint) noexcept {
        assert(constraint);
        _constraints.push_back(constraint);
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::removeConstraint(PhysicsConstraint* constraint) noexcept {
        // Ensure that the rigid body has constraints and that we are
        // not currently in the rigid body's destructor (in this case,
        // the constraints will be destroyed from there).
        if (_inDestructor)
            return;
        const auto itr = std::ranges::find(_constraints, constraint);
        if (itr != _constraints.end())
            _constraints.erase(itr);
    }

    //----------------------------------------------------------------------------
    bool PhysicsRigidBody::supportsConstraints() noexcept {
        return (getShapeType() != PhysicsCollisionShape::SHAPE_HEIGHTFIELD &&
                getShapeType() != PhysicsCollisionShape::SHAPE_MESH);
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::transformChanged(Transform* transform) noexcept {
        if (getShapeType() == PhysicsCollisionShape::SHAPE_HEIGHTFIELD) {
            assert(_collisionShape && _collisionShape->getHeightfieldData());

            // Dirty the heightfield's inverse matrix (used to compute height values from world-space coordinates)
            _collisionShape->getHeightfieldData()->inverseIsDirty = true;

            // Update local scaling for the heightfield.
            Vector3 scale;
            _node->getWorldMatrix().getScale(&scale);

            // If the node has a terrain attached, factor in the terrain local scaling as well for the collision shape
            Graphics::HeightFieldDrawable* terrain =
                _node->getDrawable() ? _node->getDrawable()->asHeightFieldDrawable() : nullptr;
            if (terrain) {
                const Vector3& tScale = terrain->getHeightFieldScale();
                scale.set(scale.x * tScale.x, scale.y * tScale.y, scale.z * tScale.z);
            }

            _collisionShape->_shape->setLocalScaling(toBtVector3(scale));

            // Update center of mass offset
            float minHeight = _collisionShape->getHeightfieldData()->minHeight;
            float maxHeight = _collisionShape->getHeightfieldData()->maxHeight;
            _motionState->setCenterOfMassOffset(Vector3(0, -(minHeight + (maxHeight - minHeight) * 0.5f) * scale.y, 0));
        }
    }

    //----------------------------------------------------------------------------
    float PhysicsRigidBody::getFriction() const noexcept {
        assert(_body);
        return _body->getFriction();
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setFriction(float friction) noexcept {
        assert(_body);
        _body->setFriction(friction);
    }

    //----------------------------------------------------------------------------
    float PhysicsRigidBody::getRestitution() const noexcept {
        assert(_body);
        return _body->getRestitution();
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setRestitution(float restitution) noexcept {
        assert(_body);
        _body->setRestitution(restitution);
    }

    //----------------------------------------------------------------------------
    float PhysicsRigidBody::getLinearDamping() const noexcept {
        assert(_body);
        return _body->getLinearDamping();
    }

    //----------------------------------------------------------------------------
    float PhysicsRigidBody::getAngularDamping() const noexcept {
        assert(_body);
        return _body->getAngularDamping();
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setDamping(float linearDamping, float angularDamping) noexcept {
        assert(_body);
        _body->setDamping(linearDamping, angularDamping);
    }

    //----------------------------------------------------------------------------
    Math::Vector3 PhysicsRigidBody::getLinearVelocity() const noexcept {
        assert(_body);
        const btVector3& v = _body->getLinearVelocity();
        return Math::Vector3(v.x(), v.y(), v.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setLinearVelocity(const Math::Vector3& velocity) noexcept {
        assert(_body);
        _body->setLinearVelocity(toBtVector3(velocity));
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setLinearVelocity(float x, float y, float z) noexcept {
        assert(_body);
        _body->setLinearVelocity(btVector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    Math::Vector3 PhysicsRigidBody::getAngularVelocity() const noexcept {
        assert(_body);
        const btVector3& v = _body->getAngularVelocity();
        return Math::Vector3(v.x(), v.y(), v.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setAngularVelocity(const Math::Vector3& velocity) noexcept {
        assert(_body);
        _body->setAngularVelocity(toBtVector3(velocity));
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setAngularVelocity(float x, float y, float z) noexcept {
        assert(_body);
        _body->setAngularVelocity(btVector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    Math::Vector3 PhysicsRigidBody::getAnisotropicFriction() const noexcept {
        assert(_body);
        const btVector3& af = _body->getAnisotropicFriction();
        return Math::Vector3(af.x(), af.y(), af.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setAnisotropicFriction(const Math::Vector3& friction) noexcept {
        assert(_body);
        _body->setAnisotropicFriction(toBtVector3(friction));
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setAnisotropicFriction(float x, float y, float z) noexcept {
        assert(_body);
        _body->setAnisotropicFriction(btVector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    Math::Vector3 PhysicsRigidBody::getGravity() const noexcept {
        assert(_body);
        const btVector3& g = _body->getGravity();
        return Math::Vector3(g.x(), g.y(), g.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setGravity(const Math::Vector3& gravity) noexcept {
        assert(_body);
        _body->setGravity(toBtVector3(gravity));
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setGravity(float x, float y, float z) noexcept {
        assert(_body);
        _body->setGravity(btVector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    Math::Vector3 PhysicsRigidBody::getAngularFactor() const noexcept {
        assert(_body);
        const btVector3& f = _body->getAngularFactor();
        return Math::Vector3(f.x(), f.y(), f.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setAngularFactor(const Math::Vector3& angularFactor) noexcept {
        assert(_body);
        _body->setAngularFactor(toBtVector3(angularFactor));
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setAngularFactor(float x, float y, float z) noexcept {
        assert(_body);
        _body->setAngularFactor(btVector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    Math::Vector3 PhysicsRigidBody::getLinearFactor() const noexcept {
        assert(_body);
        const btVector3& f = _body->getLinearFactor();
        return Math::Vector3(f.x(), f.y(), f.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setLinearFactor(const Math::Vector3& angularFactor) noexcept {
        assert(_body);
        _body->setLinearFactor(toBtVector3(angularFactor));
    }

    //----------------------------------------------------------------------------
    void PhysicsRigidBody::setLinearFactor(float x, float y, float z) noexcept {
        assert(_body);
        _body->setLinearFactor(btVector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    bool PhysicsRigidBody::isStatic() const noexcept {
        assert(_body);
        return _body->isStaticObject();
    }

    //----------------------------------------------------------------------------
    btCollisionObject* PhysicsRigidBody::getCollisionObject() const noexcept {
        return _body.get();
    }

}  // namespace OnePlay::Physics

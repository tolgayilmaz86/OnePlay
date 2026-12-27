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
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsGhostObject.h>
#include <oneplay/physics/detail/PhysicsMotionState.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsGhostObject);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsGhostObject::PhysicsGhostObject(PhysicsController& controller, Node* node,
                                           const PhysicsCollisionShape::Definition& shape, int group, int mask) noexcept
        : PhysicsCollisionObject(controller, node, group, mask) {
        Vector3 centerOfMassOffset;
        // Create and set the collision shape for the ghost object.
        _collisionShape = createShape(node, shape, &centerOfMassOffset, false);
        assert(_collisionShape);

        // Create the ghost object.
        _ghostObject = std::make_unique<btPairCachingGhostObject>();
        _ghostObject->setCollisionShape(_collisionShape->getShape());
        _ghostObject->setCollisionFlags(_ghostObject->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);

        // Initialize a physics motion state object for syncing the transform.
        _motionState = std::make_unique<PhysicsMotionState>(_node, this, &centerOfMassOffset);
        _motionState->getWorldTransform(_ghostObject->getWorldTransform());

        // Add the ghost object to the physics world.
        addToWorld();

        assert(_node);
        _nodeChanged = _node->onChanged.connect<&PhysicsGhostObject::transformChanged>(*this);
    }

    //----------------------------------------------------------------------------
    PhysicsGhostObject::~PhysicsGhostObject() {
        removeFromWorld(true);
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<PhysicsGhostObject> PhysicsGhostObject::create(PhysicsController& controller, Node* node,
                                                                   Properties* properties) noexcept {
        // Check if the properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "collisionObject") {
            Log::Error(
                "Failed to load ghost object from properties object: must be non-null object and "
                "have namespace equal to 'collisionObject'.");
            return nullptr;
        }

        // Check that the type is specified and correct.
        const auto& type = properties->getString("type");
        if (type.empty()) {
            Log::Error(
                "Failed to load ghost object from properties object; required attribute 'type' is "
                "missing.");
            return nullptr;
        }

        if (type != "GHOST_OBJECT") {
            Log::Error(
                "Failed to load ghost object from properties object; attribute 'type' must be "
                "equal to 'GHOST_OBJECT'.");
            return nullptr;
        }

        // Load the physics collision shape definition.
        PhysicsCollisionShape::Definition shape = PhysicsCollisionShape::Definition::create(node, properties);
        if (shape.isEmpty()) {
            Log::Error("Failed to create collision shape during ghost object creation.");
            return nullptr;
        }

        // Create the ghost object.
        return std::make_shared<PhysicsGhostObject>(Core::FactoryKey<PhysicsGhostObject, CollisionObjectFactory>{},
                                                    controller, node, shape);
    }

    //----------------------------------------------------------------------------
    void PhysicsGhostObject::transformChanged(Transform* transform) noexcept {
        assert(_motionState);
        assert(_ghostObject);

        // Update the motion state with the transform from the node.
        _motionState->updateTransformFromNode();

        // Update the transform on the ghost object.
        _motionState->getWorldTransform(_ghostObject->getWorldTransform());
    }

    //----------------------------------------------------------------------------
    btCollisionObject* PhysicsGhostObject::getCollisionObject() const noexcept {
        return _ghostObject.get();
    }

}  // namespace OnePlay::Physics

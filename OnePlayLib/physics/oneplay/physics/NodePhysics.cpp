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
#include <oneplay/physics/NodePhysics.h>
#include <oneplay/physics/PhysicsCharacter.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsGhostObject.h>
#include <oneplay/physics/PhysicsVehicle.h>
#include <oneplay/physics/PhysicsVehicleWheel.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Properties.h>

namespace {
    LOG_DECLARE_MODULE(NodePhysics);
}

using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    /**
     * Returns the physics controller the collision objects are made for, or nullptr (and logs why)
     * when the physics module is not running. These free functions are where the objects get it:
     * the objects themselves are given it.
     */
    [[nodiscard]] static PhysicsController* findController() noexcept {
        PhysicsController* controller = Framework::Game::getInstance()->getModule<PhysicsController>();
        if (!controller)
            Log::Error("No collision object without the physics module: it is not running.");
        return controller;
    }

    //----------------------------------------------------------------------------
    /** Makes the collision objects: their constructors and create functions are for it only. */
    struct CollisionObjectFactory {
        template <typename T, typename... Args>
        [[nodiscard]] static std::shared_ptr<T> construct(Args&&... args) noexcept {
            return std::make_shared<T>(Core::FactoryKey<T, CollisionObjectFactory>{}, std::forward<Args>(args)...);
        }

        template <typename T>
        [[nodiscard]] static std::shared_ptr<T> load(PhysicsController& controller, Node* node,
                                                     Properties* properties) noexcept {
            return T::create(controller, node, properties);
        }
    };

    //----------------------------------------------------------------------------
    /** Makes object the node's collision object, replacing any it had, and returns it. */
    static PhysicsCollisionObject* attach(Node& node, std::shared_ptr<PhysicsCollisionObject> object) noexcept {
        PhysicsCollisionObject* attached = object.get();
        if (object)
            node.addComponent(std::move(object));
        return attached;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject* getCollisionObject(const Node& node) noexcept {
        return node.getComponent<PhysicsCollisionObject>();
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject* setCollisionObject(Node& node, PhysicsCollisionObject::Type type,
                                               const PhysicsCollisionShape::Definition& shape,
                                               PhysicsRigidBody::Parameters* rigidBodyParameters, int group,
                                               int mask) noexcept {
        if (type == PhysicsCollisionObject::NONE) {
            node.removeComponent<PhysicsCollisionObject>();
            return nullptr;
        }
        PhysicsController* controller = findController();
        if (!controller)
            return nullptr;

        PhysicsCollisionObject* object = nullptr;
        switch (type) {
            case PhysicsCollisionObject::RIGID_BODY: {
                object = attach(node, CollisionObjectFactory::construct<PhysicsRigidBody>(
                                          *controller, &node, shape,
                                          rigidBodyParameters ? *rigidBodyParameters : PhysicsRigidBody::Parameters(),
                                          group, mask));
            } break;

            case PhysicsCollisionObject::GHOST_OBJECT: {
                object = attach(node, CollisionObjectFactory::construct<PhysicsGhostObject>(*controller, &node, shape,
                                                                                            group, mask));
            } break;

            case PhysicsCollisionObject::CHARACTER: {
                object = attach(node,
                                CollisionObjectFactory::construct<PhysicsCharacter>(
                                    *controller, &node, shape, rigidBodyParameters ? rigidBodyParameters->mass : 1.0f));
            } break;

            case PhysicsCollisionObject::VEHICLE: {
                // The vehicle owns its rigid body, which no node holds.
                object =
                    attach(node, CollisionObjectFactory::construct<PhysicsVehicle>(
                                     *controller, &node,
                                     CollisionObjectFactory::construct<PhysicsRigidBody>(
                                         *controller, &node, shape,
                                         rigidBodyParameters ? *rigidBodyParameters : PhysicsRigidBody::Parameters())));
            } break;

            case PhysicsCollisionObject::VEHICLE_WHEEL: {
                object = attach(node, CollisionObjectFactory::construct<PhysicsVehicleWheel>(*controller, &node));
            } break;

            case PhysicsCollisionObject::NONE: break;  // above
        }

        return object;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject* setCollisionObject(Node& node, const std::string& url) noexcept {
        // Load the collision object properties from file.
        const Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
        if (!loaded) {
            Log::Error("Failed to load collision object file: {}", url);
            return nullptr;
        }
        const std::unique_ptr<Properties>& properties = *loaded;

        PhysicsCollisionObject* collisionObject = setCollisionObject(
            node, properties->getNamespace().length() > 0 ? properties.get() : properties->getNextNamespace());

        return collisionObject;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionObject* setCollisionObject(Node& node, Properties* properties) noexcept {
        // Check if the properties is valid.
        if (!properties || properties->getNamespace() != "collisionObject") {
            Log::Error(
                "Failed to load collision object from properties object: must be non-null object "
                "and have namespace equal to 'collisionObject'.");
            return nullptr;
        }
        PhysicsController* controller = findController();
        if (!controller)
            return nullptr;

        PhysicsCollisionObject* object = nullptr;
        const auto& type = properties->getString("type");
        if (type != kEmptyString) {
            if (type == "CHARACTER") {
                object = attach(node, CollisionObjectFactory::load<PhysicsCharacter>(*controller, &node, properties));
            } else if (type == "GHOST_OBJECT") {
                object = attach(node, CollisionObjectFactory::load<PhysicsGhostObject>(*controller, &node, properties));
            } else if (type == "RIGID_BODY") {
                object = attach(node, CollisionObjectFactory::load<PhysicsRigidBody>(*controller, &node, properties));
            } else if (type == "VEHICLE") {
                object = attach(node, CollisionObjectFactory::load<PhysicsVehicle>(*controller, &node, properties));
            } else if (type == "VEHICLE_WHEEL") {
                object =
                    attach(node, CollisionObjectFactory::load<PhysicsVehicleWheel>(*controller, &node, properties));
            } else {
                Log::Error("Unsupported collision object type '{}'.", type);
                return nullptr;
            }
        } else {
            Log::Error(
                "Failed to load collision object from properties object; required attribute "
                "'type' is missing.");
            return nullptr;
        }

        return object;
    }

}  // namespace OnePlay::Physics

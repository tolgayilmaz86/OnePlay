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
#include <oneplay/graphics/Model.h>
#include <oneplay/physics/NodePhysics.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsGenericConstraint.h>
#include <oneplay/physics/PhysicsHingeConstraint.h>
#include <oneplay/physics/PhysicsModule.h>
#include <oneplay/physics/PhysicsRigidBody.h>
#include <oneplay/physics/PhysicsSocketConstraint.h>
#include <oneplay/physics/PhysicsSpringConstraint.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/scenes/SceneLoader.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsModule);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    static PhysicsController* controller() noexcept {
        return Game::getInstance()->getModule<PhysicsController>();
    }

    //----------------------------------------------------------------------------
    /** Returns the constraint a handle refers to, or nullptr if it was not created. */
    template <typename T>
    static T* get(PhysicsConstraintHandle<T> handle) noexcept {
        return controller()->getConstraint(handle);
    }

    //----------------------------------------------------------------------------
    static PhysicsConstraint* loadGenericConstraint(const Properties* constraint, PhysicsRigidBody* rbA,
                                                    PhysicsRigidBody* rbB) noexcept {
        assert(rbA);
        assert(constraint);
        assert(controller());
        PhysicsGenericConstraint* physicsConstraint = nullptr;

        // Create the constraint from the specified properties.
        const std::optional<Quaternion> rotationA = constraint->get<AxisAngle>("rotationOffsetA");
        const std::optional<Vector3> translationA = constraint->get<Vector3>("translationOffsetA");

        if (rotationA || translationA) {
            const Quaternion roA = rotationA.value_or(Quaternion());
            const Vector3 toA = translationA.value_or(Vector3());
            if (rbB) {
                const Quaternion roB = constraint->get<AxisAngle>("rotationOffsetB").value_or(Quaternion());
                const Vector3 toB = constraint->get<Vector3>("translationOffsetB").value_or(Vector3());

                physicsConstraint = get(controller()->createGenericConstraint(rbA, roA, toA, rbB, roB, toB));
            } else {
                physicsConstraint = get(controller()->createGenericConstraint(rbA, roA, toA));
            }
        } else {
            physicsConstraint = get(controller()->createGenericConstraint(rbA, rbB));
        }
        if (!physicsConstraint)
            return nullptr;

        // Set the optional parameters that were specified.
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("angularLowerLimit"))
            physicsConstraint->setAngularLowerLimit(*limit);
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("angularUpperLimit"))
            physicsConstraint->setAngularUpperLimit(*limit);
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("linearLowerLimit"))
            physicsConstraint->setLinearLowerLimit(*limit);
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("linearUpperLimit"))
            physicsConstraint->setLinearUpperLimit(*limit);

        return physicsConstraint;
    }

    //----------------------------------------------------------------------------
    static PhysicsConstraint* loadHingeConstraint(const Properties* constraint, PhysicsRigidBody* rbA,
                                                  PhysicsRigidBody* rbB) noexcept {
        assert(rbA);
        assert(constraint);
        assert(controller());
        PhysicsHingeConstraint* physicsConstraint = nullptr;

        // Create the constraint from the specified properties.
        const Quaternion roA = constraint->get<AxisAngle>("rotationOffsetA").value_or(Quaternion());
        const Vector3 toA = constraint->get<Vector3>("translationOffsetA").value_or(Vector3());
        if (rbB) {
            const Quaternion roB = constraint->get<AxisAngle>("rotationOffsetB").value_or(Quaternion());
            const Vector3 toB = constraint->get<Vector3>("translationOffsetB").value_or(Vector3());

            physicsConstraint = get(controller()->createHingeConstraint(rbA, roA, toA, rbB, roB, toB));
        } else {
            physicsConstraint = get(controller()->createHingeConstraint(rbA, roA, toA));
        }
        if (!physicsConstraint)
            return nullptr;

        // Load the hinge angle limits (lower and upper) and the hinge bounciness (if specified).
        const std::string limitsString(constraint->getString("limits"));
        if (!limitsString.empty()) {
            float lowerLimit, upperLimit;
            int scanned;
            scanned = sscanf(limitsString.c_str(), "%f,%f", &lowerLimit, &upperLimit);
            if (scanned == 2) {
                physicsConstraint->setLimits(Degrees(lowerLimit), Degrees(upperLimit));
            } else {
                float bounciness;
                scanned = sscanf(limitsString.c_str(), "%f,%f,%f", &lowerLimit, &upperLimit, &bounciness);
                if (scanned == 3) {
                    physicsConstraint->setLimits(Degrees(lowerLimit), Degrees(upperLimit), bounciness);
                } else {
                    Log::Error("Failed to parse 'limits' attribute for hinge constraint '{}'.", constraint->getId());
                }
            }
        }

        return physicsConstraint;
    }

    //----------------------------------------------------------------------------
    static PhysicsConstraint* loadSocketConstraint(const Properties* constraint, PhysicsRigidBody* rbA,
                                                   PhysicsRigidBody* rbB) noexcept {
        assert(rbA);
        assert(constraint);
        assert(controller());

        PhysicsSocketConstraint* physicsConstraint = nullptr;
        if (const std::optional<Vector3> toA = constraint->get<Vector3>("translationOffsetA")) {
            if (rbB) {
                const Vector3 toB = constraint->get<Vector3>("translationOffsetB").value_or(Vector3());
                physicsConstraint = get(controller()->createSocketConstraint(rbA, *toA, rbB, toB));
            } else {
                physicsConstraint = get(controller()->createSocketConstraint(rbA, *toA));
            }
        } else {
            physicsConstraint = get(controller()->createSocketConstraint(rbA, rbB));
        }

        return physicsConstraint;
    }

    //----------------------------------------------------------------------------
    static PhysicsConstraint* loadSpringConstraint(const Properties* constraint, PhysicsRigidBody* rbA,
                                                   PhysicsRigidBody* rbB) noexcept {
        assert(rbA);
        assert(constraint);
        assert(controller());

        if (!rbB) {
            Log::Error("Spring constraints require two rigid bodies.");
            return nullptr;
        }

        PhysicsSpringConstraint* physicsConstraint = nullptr;

        // Create the constraint from the specified properties.
        const std::optional<Quaternion> rotationA = constraint->get<AxisAngle>("rotationOffsetA");
        const std::optional<Vector3> translationA = constraint->get<Vector3>("translationOffsetA");
        const std::optional<Quaternion> rotationB = constraint->get<AxisAngle>("rotationOffsetB");
        const std::optional<Vector3> translationB = constraint->get<Vector3>("translationOffsetB");

        if (rotationA || translationA || rotationB || translationB) {
            physicsConstraint = get(controller()->createSpringConstraint(
                rbA, rotationA.value_or(Quaternion()), translationA.value_or(Vector3()), rbB,
                rotationB.value_or(Quaternion()), translationB.value_or(Vector3())));
        } else {
            physicsConstraint = get(controller()->createSpringConstraint(rbA, rbB));
        }
        if (!physicsConstraint)
            return nullptr;

        // Set the optional parameters that were specified.
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("angularLowerLimit"))
            physicsConstraint->setAngularLowerLimit(*limit);
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("angularUpperLimit"))
            physicsConstraint->setAngularUpperLimit(*limit);
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("linearLowerLimit"))
            physicsConstraint->setLinearLowerLimit(*limit);
        if (const std::optional<Vector3> limit = constraint->get<Vector3>("linearUpperLimit"))
            physicsConstraint->setLinearUpperLimit(*limit);
        if (const std::optional<float> value = constraint->get<float>("angularDampingX"))
            physicsConstraint->setAngularDampingX(*value);
        if (const std::optional<float> value = constraint->get<float>("angularDampingY"))
            physicsConstraint->setAngularDampingY(*value);
        if (const std::optional<float> value = constraint->get<float>("angularDampingZ"))
            physicsConstraint->setAngularDampingZ(*value);
        if (const std::optional<float> value = constraint->get<float>("angularStrengthX"))
            physicsConstraint->setAngularStrengthX(*value);
        if (const std::optional<float> value = constraint->get<float>("angularStrengthY"))
            physicsConstraint->setAngularStrengthY(*value);
        if (const std::optional<float> value = constraint->get<float>("angularStrengthZ"))
            physicsConstraint->setAngularStrengthZ(*value);
        if (const std::optional<float> value = constraint->get<float>("linearDampingX"))
            physicsConstraint->setLinearDampingX(*value);
        if (const std::optional<float> value = constraint->get<float>("linearDampingY"))
            physicsConstraint->setLinearDampingY(*value);
        if (const std::optional<float> value = constraint->get<float>("linearDampingZ"))
            physicsConstraint->setLinearDampingZ(*value);
        if (const std::optional<float> value = constraint->get<float>("linearStrengthX"))
            physicsConstraint->setLinearStrengthX(*value);
        if (const std::optional<float> value = constraint->get<float>("linearStrengthY"))
            physicsConstraint->setLinearStrengthY(*value);
        if (const std::optional<float> value = constraint->get<float>("linearStrengthZ"))
            physicsConstraint->setLinearStrengthZ(*value);

        return physicsConstraint;
    }

    //----------------------------------------------------------------------------
    static void loadPhysics(Scene& scene, Properties& section) noexcept {
        assert(controller());
        Properties* physics = &section;

        // Go through the supported global physics properties and apply them.
        if (const std::optional<Vector3> gravity = physics->get<Vector3>("gravity"))
            controller()->setGravity(*gravity);

        Properties* constraint;
        std::string name;
        while ((constraint = physics->getNextNamespace()) != nullptr) {
            if (constraint->getNamespace() == "constraint") {
                // Get the constraint type.
                const std::string type(constraint->getString("type"));

                // Attempt to load the first rigid body. If the first rigid body cannot
                // be loaded or found, then continue to the next constraint (error).
                name = constraint->getString("rigidBodyA");
                if (name.empty()) {
                    Log::Error("Missing property 'rigidBodyA' for constraint '{}'.", constraint->getId());
                    continue;
                }
                Node* rbANode = scene.findNode(name);
                if (!rbANode) {
                    Log::Error(
                        "Node '{}' to be used as 'rigidBodyA' for constraint '{}' cannot be "
                        "found.",
                        name, constraint->getId());
                    continue;
                }
                PhysicsRigidBody* rbA = getCollisionObject<PhysicsRigidBody>(*rbANode);
                if (!rbA) {
                    Log::Error("Node '{}' to be used as 'rigidBodyA' does not have a rigid body.", name);
                    continue;
                }

                // Attempt to load the second rigid body. If the second rigid body is not
                // specified, that is usually okay (only spring constraints require both and
                // we check that below), but if the second rigid body is specified and it doesn't
                // load properly, then continue to the next constraint (error).
                name = constraint->getString("rigidBodyB");
                PhysicsRigidBody* rbB = nullptr;
                if (!name.empty()) {
                    Node* rbBNode = scene.findNode(name);
                    if (!rbBNode) {
                        Log::Error(
                            "Node '{}' to be used as 'rigidBodyB' for constraint '{}' cannot be "
                            "found.",
                            name, constraint->getId());
                        continue;
                    }
                    rbB = getCollisionObject<PhysicsRigidBody>(*rbBNode);
                    if (!rbB) {
                        Log::Error("Node '{}' to be used as 'rigidBodyB' does not have a rigid body.", name);
                        continue;
                    }
                }

                PhysicsConstraint* physicsConstraint = nullptr;

                // Load the constraint based on its type.
                if (type == "FIXED") {
                    physicsConstraint = get(controller()->createFixedConstraint(rbA, rbB));
                } else if (type == "GENERIC") {
                    physicsConstraint = loadGenericConstraint(constraint, rbA, rbB);
                } else if (type == "HINGE") {
                    physicsConstraint = loadHingeConstraint(constraint, rbA, rbB);
                } else if (type == "SOCKET") {
                    physicsConstraint = loadSocketConstraint(constraint, rbA, rbB);
                } else if (type == "SPRING") {
                    physicsConstraint = loadSpringConstraint(constraint, rbA, rbB);
                } else {
                    Log::Error("Unsupported physics constraint type '{}'.", type);
                }

                // If the constraint failed to load, continue on to the next one.
                if (!physicsConstraint) {
                    Log::Error("Failed to create physics constraint.");
                    continue;
                }

                // If the breaking impulse was specified, apply it to the constraint.
                if (constraint->exists("breakingImpulse"))
                    physicsConstraint->setBreakingImpulse(constraint->getFloat("breakingImpulse"));
            } else {
                Log::Error("Unsupported 'physics' child namespace '{}'.", physics->getNamespace());
            }
        }
    }

    //----------------------------------------------------------------------------
    /** Loads a node's "collisionObject" property of a .scene file. */
    static void loadCollisionObject(Node& nodeRef, Properties& definition,
                                    const SceneLoader::NodePropertyContext& context) noexcept {
        Node* node = &nodeRef;
        Properties* p = &definition;
        // Check to make sure the type of the namespace used to load the physics collision
        // object is correct.
        if (p->getNamespace() != "collisionObject") {
            Log::Error(
                "Attempting to set a physics collision object on a node using a '{}' "
                "definition.",
                p->getNamespace());
            return;
        } else {
            // If the scene file specifies a rigid body model, use it for creating the
            // collision object.
            const Properties* np = context.nodeProperties;
            std::string name(np ? np->getString("rigidBodyModel") : std::string_view());

            // Allow both property names
            if (np && name.empty()) {
                name = np->getString("collisionMesh");
            }

            if (!name.empty()) {
                Node* modelNode = context.scene.findNode(name);
                if (!modelNode) {
                    Log::Error(
                        "Node '{}' does not exist; attempting to use its model for "
                        "collision object creation.",
                        name);
                    return;
                } else {
                    if (modelNode->getDrawableAs<Model>() == nullptr) {
                        Log::Error(
                            "Node '{}' does not have a model; attempting to use its "
                            "model for collision object creation.",
                            name);
                    } else {
                        // Temporarily set rigidBody model on model so it's used during
                        // collision object creation.
                        // Store the original drawable - Node manages its lifetime
                        Drawable* originalDrawable = node->getDrawable();

                        // Create collision object with new rigidBodyModel (aka
                        // collisionMesh) set.
                        node->setDrawable(modelNode->getDrawableAs<Model>());
                        std::ignore = setCollisionObject(*node, p);

                        // Restore original model.
                        node->setDrawable(originalDrawable);
                    }
                }
            } else
                std::ignore = setCollisionObject(*node, p);
        }
    }

    //----------------------------------------------------------------------------
    void registerModule(Game& game) noexcept {
        game.addModule(std::make_unique<PhysicsController>());
        SceneLoader::addNodePropertyLoader({.name = "collisionObject",
                                            .load = &loadCollisionObject,
                                            .afterOtherProperties = true,
                                            .readsAttributes = {"rigidBodyModel", "collisionMesh"}});
        SceneLoader::addSceneSectionLoader({.name = "physics", .load = &loadPhysics});
    }

}  // namespace OnePlay::Physics

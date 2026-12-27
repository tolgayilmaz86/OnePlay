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
#pragma once

#include <oneplay/Base.h>
#include <oneplay/physics/PhysicsCollisionObject.h>
#include <oneplay/physics/PhysicsCollisionShape.h>
#include <oneplay/physics/PhysicsRigidBody.h>

#include <string>

namespace OnePlay::Scenes {
    class Node;
    class Properties;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {

    /**
     * Returns the node's collision object, or nullptr if it has none. Its getType() tells which kind
     * it is.
     */
    [[nodiscard]] PhysicsCollisionObject* getCollisionObject(const Scenes::Node& node) noexcept;

    /**
     * Returns the node's collision object as a T, or nullptr if it has none or it is not a T:
     *
     *     PhysicsRigidBody* body = getCollisionObject<PhysicsRigidBody>(*node);
     */
    template <Core::DeclaresKind T>
        requires std::derived_from<T, PhysicsCollisionObject>
    [[nodiscard]] T* getCollisionObject(const Scenes::Node& node) noexcept {
        return Core::checkedCast<T>(getCollisionObject(node));
    }

    /**
     * Gives the node a collision object, replacing any it had, or removes it.
     *
     * The supported collision object types include rigid bodies, ghost objects, characters, vehicles
     * and vehicle wheels.
     *
     * Rigid bodies represent un-deformable objects that physics simulates as other rigid bodies or
     * collision objects collide with them; the node must have a model for the shape to fit. Ghost
     * objects are not simulated, but they receive collision events, which makes them useful for
     * volumetric triggers, power-ups and the like. Characters are ghost objects that move like
     * game characters, which a simulated rigid body models poorly.
     *
     * @param node The node.
     * @param type The type of collision object; PhysicsCollisionObject::NONE removes the node's.
     * @param shape The collision shape. The static methods of PhysicsCollisionShape, such as box(),
     *        define one.
     * @param rigidBodyParameters For RIGID_BODY and VEHICLE, the rigid body's parameters; nullptr
     *        uses the defaults.
     * @param group Group identifier of the object for collision filtering.
     * @param mask Bitmask field for filtering collisions with this object.
     * @return The new collision object, or nullptr for NONE.
     */
    PhysicsCollisionObject* setCollisionObject(
        Scenes::Node& node, PhysicsCollisionObject::Type type,
        const PhysicsCollisionShape::Definition& shape = PhysicsCollisionShape::box(),
        PhysicsRigidBody::Parameters* rigidBodyParameters = nullptr, int group = kPhysicsCollisionGroupDefault,
        int mask = kPhysicsCollisionMaskDefault) noexcept;

    /**
     * Gives the node the collision object the properties file at url defines, of the form
     * "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>" (the part from #
     * is optional).
     */
    PhysicsCollisionObject* setCollisionObject(Scenes::Node& node, const std::string& url) noexcept;

    /**
     * Gives the node a collision object of type T, replacing any it had; see setCollisionObject.
     *
     *     auto* body = setCollisionObject<PhysicsRigidBody>(*node, PhysicsCollisionShape::sphere());
     *
     * @return The new collision object.
     */
    template <typename T>
        requires std::derived_from<T, PhysicsCollisionObject> && requires { T::kType; }
    T* setCollisionObject(Scenes::Node& node,
                          const PhysicsCollisionShape::Definition& shape = PhysicsCollisionShape::box(),
                          PhysicsRigidBody::Parameters* rigidBodyParameters = nullptr,
                          int group = kPhysicsCollisionGroupDefault, int mask = kPhysicsCollisionMaskDefault) noexcept {
        return static_cast<T*>(setCollisionObject(node, T::kType, shape, rigidBodyParameters, group, mask));
    }

    /**
     * Gives the node the collision object the file at url defines, and returns it as a T: nullptr if
     * the file defines another type, or none.
     */
    template <Core::DeclaresKind T>
        requires std::derived_from<T, PhysicsCollisionObject>
    T* setCollisionObject(Scenes::Node& node, const std::string& url) noexcept {
        return Core::checkedCast<T>(setCollisionObject(node, url));
    }

    /** Gives the node the collision object a "collisionObject" namespace defines. */
    PhysicsCollisionObject* setCollisionObject(Scenes::Node& node, Scenes::Properties* properties) noexcept;

}  // namespace OnePlay::Physics

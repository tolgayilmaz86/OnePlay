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
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/HeightField.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/physics/BulletFwd.h>

#include <memory>
#include <variant>
#include <vector>

namespace OnePlay::Scenes {
    class Node;
    class Properties;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {
    class PhysicsCollisionShape;
    class PhysicsController;

    /** Shared pointer type for PhysicsCollisionShape. */
    using PhysicsCollisionShapePtr = std::shared_ptr<PhysicsCollisionShape>;

    /**
     * Defines the physics collision shape class that all supported shapes derive from.
     *
     * @note PhysicsCollisionShape uses std::shared_ptr for memory management.
     */
    class PhysicsCollisionShape {
        friend class PhysicsController;
        friend class PhysicsRigidBody;

    public:
        enum class Type : std::uint8_t {
            SHAPE_NONE,
            SHAPE_BOX,
            SHAPE_SPHERE,
            SHAPE_CAPSULE,
            SHAPE_MESH,
            SHAPE_HEIGHTFIELD
        };
        using enum Type;

        struct Definition {
            friend class PhysicsCollisionShape;
            friend class PhysicsController;
            friend class PhysicsRigidBody;
            friend class PhysicsCharacter;
            friend class PhysicsGhostObject;

        public:
            /** Returns true if the definition describes no shape. */
            [[nodiscard]] bool isEmpty() const noexcept {
                return getType() == SHAPE_NONE;
            }

            /** The shape type; it follows from which shape data the definition holds. */
            [[nodiscard]] PhysicsCollisionShape::Type getType() const noexcept {
                return static_cast<PhysicsCollisionShape::Type>(data.index());
            }

        private:
            [[nodiscard]] static Definition create(Scenes::Node* node, Scenes::Properties* properties) noexcept;

            struct BoxShape {
                Math::Vector3 center;
                Math::Vector3 extents;
            };

            struct SphereShape {
                Math::Vector3 center;
                float radius{0.0f};
            };

            struct CapsuleShape {
                Math::Vector3 center;
                float radius{0.0f};
                float height{0.0f};
            };

            struct MeshShape {
                Graphics::Mesh* mesh{nullptr};
            };

            struct HeightfieldShape {
                Graphics::HeightFieldPtr heightfield;
            };

            // The alternatives are listed in PhysicsCollisionShape::Type order, so the index is
            // the type (checked in PhysicsCollisionShape.cpp).
            std::variant<std::monostate, BoxShape, SphereShape, CapsuleShape, MeshShape, HeightfieldShape> data;

            bool isExplicit{false};
            bool centerAbsolute{false};
        };

        /**
         * Constructor.
         *
         * @param key Only PhysicsController can make it.
         * @param type The shape's type.
         * @param shape The Bullet shape.
         * @param meshInterface The mesh data of a mesh shape.
         */
        PhysicsCollisionShape(Core::FactoryKey<PhysicsCollisionShape, PhysicsController> key, Type type,
                              std::unique_ptr<btCollisionShape> shape,
                              std::unique_ptr<btStridingMeshInterface> meshInterface = nullptr) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsCollisionShape();

        /**
         * Returns the shape's type.
         */
        [[nodiscard]] PhysicsCollisionShape::Type getType() const noexcept {
            return _type;
        }

        /**
         * Returns the Bullet shape.
         */
        [[nodiscard]] btCollisionShape* getShape() const noexcept {
            return _shape.get();
        }

        /**
         * Defines a box that fits the bounding box of the node's model.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition box() noexcept;

        /**
         * Defines a box of a given size.
         *
         * @param extents The box's size along each axis.
         * @param center The box's center.
         * @param absolute true if center is in the node's local space; false if it is an offset
         *        from the center of the node's model.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition box(const Math::Vector3& extents,
                                                                   const Math::Vector3& center = Math::Vector3::zero(),
                                                                   bool absolute = false) noexcept;

        /**
         * Defines a sphere that fits the bounding sphere of the node's model.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition sphere() noexcept;

        /**
         * Defines a sphere of a given radius.
         *
         * @param radius The sphere's radius.
         * @param center The sphere's center.
         * @param absolute true if center is in the node's local space; false if it is an offset
         *        from the center of the node's model.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition sphere(
            float radius, const Math::Vector3& center = Math::Vector3::zero(), bool absolute = false) noexcept;

        /**
         * Defines an upright capsule that fits the bounding box of the node's model.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition capsule() noexcept;

        /**
         * Defines an upright capsule of a given size.
         *
         * @param radius The radius of the capsule's rounded ends and middle.
         * @param height The capsule's total height, ends included.
         * @param center The capsule's center.
         * @param absolute true if center is in the node's local space; false if it is an offset
         *        from the center of the node's model.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition capsule(
            float radius, float height, const Math::Vector3& center = Math::Vector3::zero(),
            bool absolute = false) noexcept;

        /**
         * Defines a height field from the node's height-field drawable, a terrain for example.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition heightfield() noexcept;

        /**
         * Defines a height field from given heights.
         *
         * @param heightfield The heights. The node's scale sets the size of the field.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition heightfield(Graphics::HeightField* heightfield) noexcept;

        /**
         * Defines a triangle mesh with the shape of a mesh. Use it only for static objects:
         * Bullet cannot simulate moving triangle meshes well.
         *
         * @param mesh The mesh.
         */
        [[nodiscard]] static PhysicsCollisionShape::Definition mesh(Graphics::Mesh* mesh) noexcept;

    private:
        // Bullet reads these buffers through raw pointers, so they are never resized after creation.
        struct MeshData {
            std::unique_ptr<float[]> vertexData;
            std::vector<std::unique_ptr<unsigned char[]>> indexData;
        };

        struct HeightfieldData {
            Graphics::HeightFieldPtr heightfield;
            bool inverseIsDirty{true};
            Math::Matrix inverse;
            float minHeight{0.0f};
            float maxHeight{0.0f};
        };

        /** Returns the heightfield data, or nullptr if this is not a heightfield shape. */
        [[nodiscard]] HeightfieldData* getHeightfieldData() const noexcept {
            const auto* data = std::get_if<std::unique_ptr<HeightfieldData>>(&_shapeData);
            return data ? data->get() : nullptr;
        }

        PhysicsCollisionShape(const PhysicsCollisionShape& copy) = delete;
        PhysicsCollisionShape& operator=(const PhysicsCollisionShape&) = delete;

        Type _type;
        std::unique_ptr<btCollisionShape> _shape;
        std::unique_ptr<btStridingMeshInterface> _meshInterface;

        std::variant<std::monostate, std::unique_ptr<MeshData>, std::unique_ptr<HeightfieldData>> _shapeData;
    };

}  // namespace OnePlay::Physics

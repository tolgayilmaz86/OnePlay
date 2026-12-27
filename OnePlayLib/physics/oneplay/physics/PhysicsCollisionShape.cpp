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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/graphics/HeightField.h>
#include <oneplay/graphics/HeightFieldDrawable.h>
#include <oneplay/graphics/Image.h>
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsCollisionShape.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Properties.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsCollisionShape);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::PhysicsCollisionShape(Core::FactoryKey<PhysicsCollisionShape, PhysicsController> /*key*/,
                                                 Type type, std::unique_ptr<btCollisionShape> shape,
                                                 std::unique_ptr<btStridingMeshInterface> meshInterface) noexcept
        : _type(type)
        , _shape(std::move(shape))
        , _meshInterface(std::move(meshInterface)) {
        using ShapeData = decltype(Definition::data);
        static_assert(variant_index_v<std::monostate, ShapeData> == toUnderlying(SHAPE_NONE));
        static_assert(variant_index_v<Definition::BoxShape, ShapeData> == toUnderlying(SHAPE_BOX));
        static_assert(variant_index_v<Definition::SphereShape, ShapeData> == toUnderlying(SHAPE_SPHERE));
        static_assert(variant_index_v<Definition::CapsuleShape, ShapeData> == toUnderlying(SHAPE_CAPSULE));
        static_assert(variant_index_v<Definition::MeshShape, ShapeData> == toUnderlying(SHAPE_MESH));
        static_assert(variant_index_v<Definition::HeightfieldShape, ShapeData> == toUnderlying(SHAPE_HEIGHTFIELD));
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::~PhysicsCollisionShape() {
        // Free the mesh or heightfield data and the mesh interface before the Bullet shape that uses them.
        _shapeData = std::monostate{};
        _meshInterface.reset();
        _shape.reset();
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::Definition::create(Node* node,
                                                                                Properties* properties) noexcept {
        assert(node);

        if (!properties || properties->getNamespace() != "collisionObject") {
            Log::Error(
                "Failed to load physics collision shape from properties object: must be non-null "
                "object and have namespace equal to 'collisionObject'.");
            return Definition();
        }

        // Each optional stays empty until the matching property is found.
        std::optional<PhysicsCollisionShape::Type> type;
        std::optional<Vector3> extents;
        std::optional<Vector3> center;
        std::optional<float> radius;
        std::optional<float> width;
        std::optional<float> height;
        bool centerIsAbsolute = false;
        std::string imagePath;
        float maxHeight = 0;
        float minHeight = 0;

        properties->rewind();

        while (auto property = properties->getNextProperty()) {
            const auto& name = property->name;

            if (name == "shape") {
                const std::string shapeStr(properties->getString());
                if (shapeStr == "BOX")
                    type = SHAPE_BOX;
                else if (shapeStr == "SPHERE")
                    type = SHAPE_SPHERE;
                else if (shapeStr == "MESH")
                    type = SHAPE_MESH;
                else if (shapeStr == "HEIGHTFIELD")
                    type = SHAPE_HEIGHTFIELD;
                else if (shapeStr == "CAPSULE")
                    type = SHAPE_CAPSULE;
                else {
                    Log::Error(
                        "Could not create physics collision shape; unsupported value for "
                        "collision shape type: '{}'.",
                        shapeStr);
                    return Definition();
                }
            } else if (name == "image") {
                imagePath = properties->getString();
            } else if (name == "maxHeight") {
                maxHeight = properties->getFloat();
            } else if (name == "minHeight") {
                minHeight = properties->getFloat();
            } else if (name == "radius") {
                radius = properties->getFloat();
            } else if (name == "width") {
                width = properties->getFloat();
            } else if (name == "height") {
                height = properties->getFloat();
            } else if (name == "extents") {
                extents = properties->get<Vector3>("extents");
            } else if (name == "center") {
                center = properties->get<Vector3>("center");
            } else if (name == "centerAbsolute") {
                centerIsAbsolute = properties->getBool();
            }
        }

        if (!type) {
            Log::Error("Missing 'shape' specifier for collision shape definition.");
            return Definition();
        }

        Definition shape;
        switch (*type) {
            case SHAPE_BOX:
                if (extents) {
                    if (center)
                        shape = box(*extents, *center, centerIsAbsolute);
                    else
                        shape = box(*extents);
                } else {
                    shape = box();
                }
                break;

            case SHAPE_SPHERE:
                if (radius) {
                    if (center)
                        shape = sphere(*radius, *center, centerIsAbsolute);
                    else
                        shape = sphere(*radius);
                } else {
                    shape = sphere();
                }
                break;

            case SHAPE_CAPSULE:
                if (radius && height) {
                    if (center)
                        shape = capsule(*radius, *height, *center, centerIsAbsolute);
                    else
                        shape = capsule(*radius, *height);
                } else {
                    shape = capsule();
                }
                break;

            case SHAPE_MESH: {
                Mesh* nodeMesh = node->getDrawable() ? node->getDrawableAs<Model>()->getMesh() : nullptr;
                if (nodeMesh == nullptr) {
                    Log::Error("Cannot create mesh collision object for node without model/mesh.");
                } else {
                    switch (nodeMesh->getPrimitiveType()) {
                        case Mesh::TRIANGLES: shape = mesh(nodeMesh); break;
                        case Mesh::LINES:
                        case Mesh::LINE_STRIP:
                        case Mesh::POINTS:
                        case Mesh::TRIANGLE_STRIP:
                            Log::Error(
                                "Mesh collision objects are currently only supported on meshes "
                                "with primitive type equal to TRIANGLES.");
                            break;
                    }
                }
            } break;

            case SHAPE_HEIGHTFIELD: {
                if (imagePath.empty()) {
                    if (!node->getDrawable() || !node->getDrawable()->asHeightFieldDrawable()) {
                        Log::Error(
                            "Heightfield collision objects can only be specified on nodes that "
                            "have a valid terrain, or that specify an image path.");
                    } else {
                        shape = PhysicsCollisionShape::heightfield();
                    }
                } else {
                    std::string ext = FileSystem::getExtension(imagePath);
                    HeightFieldPtr heightfield = nullptr;
                    if (ext == ".PNG")
                        heightfield = HeightField::createFromImage(imagePath, minHeight, maxHeight);
                    else if (ext == ".RAW" || ext == ".R16") {
                        if (!width || !height || *width <= 0.0f || *height <= 0.0f) {
                            Log::Error("RAW heightfield '{}' needs positive 'width' and 'height'.", imagePath);
                            return Definition();
                        }
                        heightfield =
                            HeightField::createFromRAW(imagePath, static_cast<unsigned int>(*width),
                                                       static_cast<unsigned int>(*height), minHeight, maxHeight);
                    }

                    if (heightfield) {
                        shape = PhysicsCollisionShape::heightfield(heightfield.get());
                        // No need to release - shared_ptr handles it
                    }
                }
            } break;

            default: Log::Error("Unsupported physics collision shape type ({}).", static_cast<int>(*type)); break;
        }

        return shape;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::box() noexcept {
        Definition d;
        d.data = Definition::BoxShape{};
        d.isExplicit = false;
        d.centerAbsolute = false;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::box(const Vector3& extents, const Vector3& center,
                                                                 bool absolute) noexcept {
        Definition d;
        d.data = Definition::BoxShape{center, extents};
        d.isExplicit = true;
        d.centerAbsolute = absolute;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::sphere() noexcept {
        Definition d;
        d.data = Definition::SphereShape{};
        d.isExplicit = false;
        d.centerAbsolute = false;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::sphere(float radius, const Vector3& center,
                                                                    bool absolute) noexcept {
        Definition d;
        d.data = Definition::SphereShape{center, radius};
        d.isExplicit = true;
        d.centerAbsolute = absolute;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::capsule() noexcept {
        Definition d;
        d.data = Definition::CapsuleShape{};
        d.isExplicit = false;
        d.centerAbsolute = false;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::capsule(float radius, float height, const Vector3& center,
                                                                     bool absolute) noexcept {
        Definition d;
        d.data = Definition::CapsuleShape{center, radius, height};
        d.isExplicit = true;
        d.centerAbsolute = absolute;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::heightfield() noexcept {
        Definition d;
        d.data = Definition::HeightfieldShape{};
        d.isExplicit = false;
        d.centerAbsolute = false;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::heightfield(HeightField* heightfield) noexcept {
        assert(heightfield);

        Definition d;
        d.data = Definition::HeightfieldShape{heightfield->shared_from_this()};
        d.isExplicit = true;
        d.centerAbsolute = false;
        return d;
    }

    //----------------------------------------------------------------------------
    PhysicsCollisionShape::Definition PhysicsCollisionShape::mesh(Mesh* mesh) noexcept {
        assert(mesh);

        Definition d;
        d.data = Definition::MeshShape{mesh};
        d.isExplicit = true;
        d.centerAbsolute = false;
        return d;
    }

}  // namespace OnePlay::Physics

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
#include <oneplay/GlTypes.h>
#include <oneplay/core/Concepts.h>
#include <oneplay/graphics/BoundingBox.h>
#include <oneplay/graphics/BoundingSphere.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/renderer/VertexFormat.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <vector>

namespace OnePlay::Renderer {
    class Material;
}  // namespace OnePlay::Renderer

namespace OnePlay::Scenes {
    class Bundle;
}  // namespace OnePlay::Scenes

namespace OnePlay::Graphics {

    class MeshPart;
    class Model;

    /** The types a mesh part's indices may have: 8-, 16- or 32-bit unsigned integers. */
    template <typename T>
    concept IndexType =
        std::same_as<T, std::uint8_t> || std::same_as<T, std::uint16_t> || std::same_as<T, std::uint32_t>;

    /** A contiguous range of vertices, such as an array or a std::vector of a vertex struct or floats. */
    template <typename R>
    concept VertexRange = std::ranges::contiguous_range<R> && std::ranges::sized_range<R> &&
                          Core::VertexLike<std::ranges::range_value_t<R>>;

    /** A contiguous range of indices of one IndexType. */
    template <typename R>
    concept IndexRange =
        std::ranges::contiguous_range<R> && std::ranges::sized_range<R> && IndexType<std::ranges::range_value_t<R>>;

    /**
     * Defines a mesh supporting various vertex formats and 1 or more
     * MeshPart(s) to define how the vertices are connected.
     */
    class Mesh {
        friend class Model;
        friend class Scenes::Bundle;

    public:
        /**
         * Constructor.
         */
        explicit Mesh(const Renderer::VertexFormat& vertexFormat) noexcept;

        /**
         * Destructor.
         */
        virtual ~Mesh();

        /**
         * Defines supported index formats.
         */
        enum class IndexFormat : std::uint8_t { INDEX8, INDEX16, INDEX32 };
        using enum IndexFormat;

        /** Returns the index format of an index type: INDEX16 for std::uint16_t, and so on. */
        template <IndexType T>
        [[nodiscard]] static constexpr IndexFormat indexFormatOf() noexcept {
            if constexpr (sizeof(T) == 1)
                return INDEX8;
            else if constexpr (sizeof(T) == 2)
                return INDEX16;
            else
                return INDEX32;
        }

        /**
         * Defines supported primitive types.
         */
        enum class PrimitiveType : std::uint8_t { TRIANGLES, TRIANGLE_STRIP, LINES, LINE_STRIP, POINTS };
        using enum PrimitiveType;

        /**
         * Constructs a new mesh with the specified vertex format.
         *
         * @param vertexFormat The vertex format.
         * @param vertexCount The number of vertices.
         * @param dynamic true if the mesh is dynamic; false otherwise.
         *
         * @return The created mesh.
         */
        [[nodiscard]] static std::shared_ptr<Mesh> createMesh(const Renderer::VertexFormat& vertexFormat,
                                                              unsigned int vertexCount, bool dynamic = false) noexcept;

        /**
         * Creates a new textured 3D quad.
         *
         * The specified points should describe a triangle strip with the first 3 points
         * forming a triangle wound in counter-clockwise direction, with the second triangle
         * formed from the last three points in clockwise direction.
         *
         * @param p1 The first point.
         * @param p2 The second point.
         * @param p3 The third point.
         * @param p4 The fourth point.
         *
         * @return The created mesh.
         */
        [[nodiscard]] static std::shared_ptr<Mesh> createQuad(const Math::Vector3& p1, const Math::Vector3& p2,
                                                              const Math::Vector3& p3,
                                                              const Math::Vector3& p4) noexcept;

        /**
         * Constructs a new textured 2D quad.
         *
         * @param x The x coordinate.
         * @param y The y coordinate.
         * @param width The width of the quad.
         * @param height The height of the quad.
         * @param s1 The S texture coordinate of the bottom left point.
         * @param t1 The T texture coordinate of the bottom left point.
         * @param s2 The S texture coordinate of the top right point.
         * @param t2 The T texture coordinate of the top right point.
         *
         * @return The newly created mesh.
         */
        [[nodiscard]] static std::shared_ptr<Mesh> createQuad(float x, float y, float width, float height,
                                                              float s1 = 0.0f, float t1 = 0.0f, float s2 = 1.0f,
                                                              float t2 = 1.0f) noexcept;

        /**
         * Creates a new full-screen 2D quad.
         *
         * The returned mesh's vertex format includes a 2-element (x,y) position
         * and a 2-element texture coordinate.
         *
         * This method returns a mesh describing a fullscreen quad using
         * normalized device coordinates for vertex positions.
         *
         * @return The newly created mesh.
         */
        [[nodiscard]] static std::shared_ptr<Mesh> createQuadFullscreen() noexcept;

        /**
         * Creates lines between 2 or more points passed in as a Vector3 array.
         *
         * The mesh contains only position data using lines to connect the vertices.
         * This is useful for drawing basic color elements into a scene.
         *
         * @param points The points to connect; must not be empty.
         *
         * @return The newly created mesh.
         */
        [[nodiscard]] static std::shared_ptr<Mesh> createLines(std::span<const Math::Vector3> points) noexcept;

        /**
         * Creates a bounding box mesh when passed a BoundingBox.
         *
         * The mesh contains only position data using lines to connect the vertices.
         *
         * @param box The BoundingBox that will be used to create the mesh.
         *
         * @return The newly created bounding box mesh.
         */
        [[nodiscard]] static std::shared_ptr<Mesh> createBoundingBox(const BoundingBox& box) noexcept;

        /**
         * Returns a URL from which the mesh was loaded from.
         *
         * For meshes loaded from a Bundle, this URL will point
         * to the file and ID of the mesh within the bundle. For
         * all other meshes, an empty string will be returned.
         */
        [[nodiscard]] const std::string& getUrl() const noexcept {
            return _url;
        }

        /**
         * Gets the vertex format for the mesh.
         *
         * @return The vertex format.
         */
        [[nodiscard]] const Renderer::VertexFormat& getVertexFormat() const noexcept {
            return _vertexFormat;
        }

        /**
         * Gets the number of vertices in the mesh.
         *
         * @return The number of vertices in the mesh.
         */
        [[nodiscard]] unsigned int getVertexCount() const noexcept {
            return _vertexCount;
        }

        /**
         * Gets the size of a single vertex in the mesh.
         *
         * @return The size of 1 vertex in the mesh.
         */
        [[nodiscard]] unsigned int getVertexSize() const noexcept {
            return _vertexFormat.getVertexSize();
        }

        /**
         * Returns a handle to the vertex buffer for the mesh.
         *
         * @return The vertex buffer object handle.
         */
        [[nodiscard]] GlVertexBufferName getVertexBuffer() const noexcept {
            return _vertexBuffer;
        }

        /**
         * Determines if the mesh is dynamic.
         *
         * @return true if the mesh is dynamic; false otherwise.
         */
        [[nodiscard]] bool isDynamic() const noexcept {
            return _dynamic;
        }

        /**
         * Returns the primitive type of the vertices in the mesh.
         *
         * The default primitive type for a Mesh is TRIANGLES.
         *
         * @return The primitive type.
         *
         * @see setPrimitiveType(PrimitiveType)
         */
        [[nodiscard]] Mesh::PrimitiveType getPrimitiveType() const noexcept {
            return _primitiveType;
        }

        /**
         * Sets the primitive type for the vertices in the mesh.
         *
         * The primitive type for a Mesh is only meaningful for meshes that do not
         * have any MeshParts. When there are no MeshParts associated with a mesh,
         * the Mesh is drawn as non-indexed geometry and the PrimitiveType of the Mesh
         * determines how the vertices are interpreted when drawn.
         *
         * @param type The new primitive type.
         */
        void setPrimitiveType(PrimitiveType type) noexcept {
            _primitiveType = type;
        }

        /**
         * Copies vertices into the vertex buffer, from vertex vertexStart on:
         *
         *     mesh->setVertexData(vertices);  // a std::array or std::vector of a vertex struct, or floats
         *
         * The size of the data must be a whole number of vertices of the mesh's vertex format, and fit
         * in the mesh; otherwise nothing is copied and an error is logged.
         *
         * @param vertices The vertices.
         * @param vertexStart The first vertex to set.
         */
        template <VertexRange R>
        void setVertexData(const R& vertices, unsigned int vertexStart = 0) noexcept {
            setVertexBytes(std::ranges::data(vertices),
                           std::ranges::size(vertices) * sizeof(std::ranges::range_value_t<R>), vertexStart);
        }

        /**
         * Creates and adds a new part of primitive data defining how the vertices are connected.
         *
         * @param primitiveType The type of primitive data to connect the indices as.
         * @param indexFormat The format of the indices. SHORT or INT.
         * @param indexCount The number of indices to be contained in the part.
         * @param dynamic true if the index data is dynamic; false otherwise.
         *
         * @return The newly created/added mesh part.
         */
        [[nodiscard]]
        MeshPart* addPart(PrimitiveType primitiveType, Mesh::IndexFormat indexFormat, unsigned int indexCount,
                          bool dynamic = false) noexcept;

        /**
         * Creates and adds a part that connects the vertices with the given indices. Their type sets
         * the part's index format, so the two cannot disagree:
         *
         *     const std::uint16_t indices[] = {0, 1, 2};
         *     mesh->addPart(Mesh::TRIANGLES, indices);
         *
         * @param primitiveType The type of primitive the indices describe.
         * @param indices The indices.
         * @param dynamic true if the indices will change; false otherwise.
         * @return The new part.
         */
        template <IndexRange R>
        MeshPart* addPart(PrimitiveType primitiveType, const R& indices, bool dynamic = false) noexcept {
            return addPart(primitiveType, indexFormatOf<std::ranges::range_value_t<R>>(), std::ranges::data(indices),
                           static_cast<unsigned int>(std::ranges::size(indices)), dynamic);
        }

        /**
         * Gets the number of mesh parts contained within the mesh.
         *
         * @return The number of mesh parts contained within the mesh.
         */
        [[nodiscard]] unsigned int getPartCount() const noexcept {
            return _partCount;
        }

        /**
         * Gets a MeshPart by index.
         *
         * @param index The index of the MeshPart to get.
         *
         * @return The MeshPart at the specified index.
         */
        [[nodiscard]] MeshPart* getPart(unsigned int index) noexcept {
            return _parts[index].get();
        }

        /**
         * Returns the bounding box for the points in this mesh.
         *
         * Only meshes loaded from bundle files are imported with valid
         * bounding volumes. Programmatically created meshes will contain
         * empty bounding volumes until the setBoundingBox and/or
         * setBoundingSphere methods are called to specify the mesh's
         * local bounds.
         *
         * Meshes that are attached to a Model with a MeshSkin will have
         * a bounding volume that is not necessarily tight fighting on the
         * Mesh vertices. Instead, the bounding volume will be an approximation
         * that contains all possible vertex positions in all possible poses after
         * skinning is applied. This is necessary since skinning vertices
         * result in vertex positions that lie outside the original mesh bounds
         * and could otherwise result in a bounding volume that does not fully
         * contain an animated/skinned mesh.
         *
         * @return The bounding box for the mesh.
         */
        [[nodiscard]] const BoundingBox& getBoundingBox() const noexcept {
            return _boundingBox;
        }

        /**
         * Sets the bounding box for this mesh.
         *
         * @param box The new bounding box for the mesh.
         */
        void setBoundingBox(const BoundingBox& box) noexcept {
            _boundingBox = box;
        }

        /**
         * Returns the bounding sphere for the points in the mesh.
         *
         * Only meshes loaded from bundle files are imported with valid
         * bounding volumes. Programmatically created meshes will contain
         * empty bounding volumes until the setBoundingBox and/or
         * setBoundingSphere methods are called to specify the mesh's
         * local bounds.
         *
         * Meshes that are attached to a Model with a MeshSkin will have
         * a bounding volume that is not necessarily tight fighting on the
         * Mesh vertices. Instead, the bounding volume will be an approximation
         * that contains all possible vertex positions in all possible poses after
         * skinning is applied. This is necessary since skinning vertices
         * result in vertex positions that lie outside the original mesh bounds
         * and could otherwise result in a bounding volume that does not fully
         * contain an animated/skinned mesh.
         *
         * @return The bounding sphere for the mesh.
         */
        [[nodiscard]] const BoundingSphere& getBoundingSphere() const noexcept {
            return _boundingSphere;
        }

        /**
         * Sets the bounding sphere for this mesh.
         *
         * @param sphere The new bounding sphere for the mesh.
         */
        void setBoundingSphere(const BoundingSphere& sphere) noexcept {
            _boundingSphere = sphere;
        }

    private:
        /**
         * Constructor.
         */
        Mesh(const Mesh& copy) noexcept;

        /** Copies vertex data of the given size, a whole number of vertices, from vertex vertexStart on. */
        void setVertexBytes(const void* data, std::size_t bytes, unsigned int vertexStart) noexcept;

        /** Adds a part and copies its indices, of the given format. */
        MeshPart* addPart(PrimitiveType primitiveType, IndexFormat indexFormat, const void* indices,
                          unsigned int indexCount, bool dynamic) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Mesh& operator=(const Mesh&) = delete;

        std::string _url{};
        const Renderer::VertexFormat _vertexFormat;
        unsigned int _vertexCount{0};
        GlVertexBufferName _vertexBuffer{};
        PrimitiveType _primitiveType{TRIANGLES};
        unsigned int _partCount{0};
        std::vector<std::unique_ptr<MeshPart>> _parts{};
        bool _dynamic{false};
        BoundingBox _boundingBox{};
        BoundingSphere _boundingSphere{};
    };

}  // namespace OnePlay::Graphics

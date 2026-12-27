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
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/renderer/Material.h>

#include <cassert>
#include <memory>
#include <ranges>
#include <span>

namespace OnePlay::Renderer {
    class Material;
}  // namespace OnePlay::Renderer

namespace OnePlay::Graphics {

    /**
     * Defines a class for rendering multiple mesh into a single draw call on the graphics device.
     *
     * The batch collects vertices and indices in memory, then copies them into its own vertex and
     * index buffer objects when it draws. OpenGL ES 3 and WebGL 2 cannot draw from client memory.
     */
    class MeshBatch {
    public:
        /**
         * Creates a new mesh batch.
         *
         * @param vertexFormat The format of vertices in the new batch.
         * @param primitiveType The type of primitives that will be added to the batch.
         * @param materialPath Path to a material file to be used for drawing the batch.
         * @param indexed True if the batched primitives will contain index data, false otherwise.
         * @param initialCapacity The initial capacity of the batch, in triangles.
         * @param growSize Amount to grow the batch by when it overflows (a value of zero prevents batch growing).
         *
         * @return A new mesh batch.
         */
        [[nodiscard]] static std::unique_ptr<MeshBatch> create(const Renderer::VertexFormat& vertexFormat,
                                                               Mesh::PrimitiveType primitiveType,
                                                               const std::string& materialPath, bool indexed,
                                                               unsigned int initialCapacity = 1024,
                                                               unsigned int growSize = 1024) noexcept;

        /**
         * Creates a new mesh batch.
         *
         * @param vertexFormat The format of vertices in the new batch.
         * @param primitiveType The type of primitives that will be added to the batch.
         * @param material Material to be used for drawing the batch.
         * @param indexed True if the batched primitives will contain index data, false otherwise.
         * @param initialCapacity The initial capacity of the batch, in triangles.
         * @param growSize Amount to grow the batch by when it overflows (a value of zero prevents batch growing).
         *
         * @return A new mesh batch.
         */
        [[nodiscard]] static std::unique_ptr<MeshBatch> create(const Renderer::VertexFormat& vertexFormat,
                                                               Mesh::PrimitiveType primitiveType,
                                                               Renderer::MaterialPtr material, bool indexed,
                                                               unsigned int initialCapacity = 1024,
                                                               unsigned int growSize = 1024) noexcept;

        /**
         * Constructor.
         *
         * @param key Only MeshBatch's own factories can make it.
         */
        MeshBatch(Core::FactoryKey<MeshBatch> key, const Renderer::VertexFormat& vertexFormat,
                  Mesh::PrimitiveType primitiveType, Renderer::MaterialPtr material, bool indexed,
                  unsigned int initialCapacity, unsigned int growSize) noexcept;

        /**
         * Destructor. Deletes the batch's buffer objects.
         */
        ~MeshBatch();

        /**
         * Returns the current capacity of the batch.
         *
         * @return The batch capacity.
         */
        [[nodiscard]] unsigned int getCapacity() const noexcept {
            return _capacity;
        }

        /**
         * Explicitly sets a new capacity for the batch.
         *
         * @param capacity The new batch capacity.
         */
        void setCapacity(unsigned int capacity) noexcept {
            std::ignore = resize(capacity);
        }

        /**
         * Returns the material for this mesh batch.
         *
         * @return The material used to draw the batch.
         */
        [[nodiscard]] Renderer::Material* getMaterial() const noexcept {
            return _material.get();
        }

        /**
         * Adds a group of primitives to the batch.
         *
         * The vertices are a contiguous range of structs (an array, std::vector or std::span),
         * where each struct represents a single vertex (e.g. {x,y,z,u,v}). The struct size must
         * match the vertex size of the batch's vertex format.
         *
         * If the batch was created with 'indexed' set to true, then valid index data should be
         * passed in this method. However, if 'indexed' was set to false, the indices can be
         * omitted since only vertex data will be used.
         *
         * If the batch created to draw triangle strips, this method assumes that separate calls to
         * add specify separate triangle strips. In this case, this method will automatically stitch
         * separate triangle strips together using degenerate (zero-area) triangles.
         *
         * @param vertices The vertices to add.
         * @param indices Indices into the vertex range (empty for non-indexed batches).
         */
        template <std::ranges::contiguous_range Vertices>
            requires std::ranges::sized_range<Vertices> && Core::VertexLike<std::ranges::range_value_t<Vertices>>
        void add(const Vertices& vertices, std::span<const unsigned short> indices = {}) noexcept {
            using Vertex = std::ranges::range_value_t<Vertices>;
            assert(sizeof(Vertex) == _vertexFormat.getVertexSize());
            add(std::ranges::data(vertices), sizeof(Vertex), static_cast<unsigned int>(std::ranges::size(vertices)),
                indices.data(), static_cast<unsigned int>(indices.size()));
        }

        /**
         * Starts batching.
         *
         * This method should be called before calling add() to add primitives to the batch.
         * After all primitives have been added to the batch, call the finish() method to
         * complete the batch.
         *
         * Calling this method will clear any primitives currently in the batch and set the
         * position of the batch back to the beginning.
         */
        void start() noexcept;

        /**
         * Determines if the batch has been started and not yet finished.
         */
        [[nodiscard]] bool isStarted() const noexcept {
            return _started;
        }

        /**
         * Indicates that batching is complete and prepares the batch for drawing.
         */
        void finish() noexcept {
            _started = false;
        }

        /**
         * Draws the primitives currently in batch.
         */
        void draw() noexcept;

    private:
        /**
         * Hidden copy constructor.
         */
        MeshBatch(const MeshBatch& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        MeshBatch& operator=(const MeshBatch&) = delete;

        void add(const void* vertices, size_t size, unsigned int vertexCount, const unsigned short* indices,
                 unsigned int indexCount) noexcept;

        void updateVertexAttributeBinding() noexcept;

        [[nodiscard]] bool resize(unsigned int capacity) noexcept;

        /** Copies the batched vertices and indices into the buffer objects. */
        void upload() noexcept;

        const Renderer::VertexFormat _vertexFormat;
        Mesh::PrimitiveType _primitiveType;
        Renderer::MaterialPtr _material;
        bool _indexed;
        unsigned int _capacity;
        unsigned int _growSize;
        unsigned int _vertexCapacity;
        unsigned int _indexCapacity;
        unsigned int _vertexCount;
        unsigned int _indexCount;
        std::unique_ptr<unsigned char[]> _vertices;
        unsigned char* _verticesPtr;
        std::unique_ptr<unsigned short[]> _indices;
        unsigned short* _indicesPtr;
        bool _started;
        GlVertexBufferName _vertexBuffer{0};  // Holds the vertices while drawing.
        GlIndexBufferName _indexBuffer{0};    // Holds the indices while drawing (indexed batches only).
        bool _uploaded{false};                // Whether the buffers hold the current batch.
        std::size_t _vertexBufferBytes{0};    // Current size of _vertexBuffer (see MemoryUsage).
        std::size_t _indexBufferBytes{0};     // Current size of _indexBuffer.
    };

}  // namespace OnePlay::Graphics

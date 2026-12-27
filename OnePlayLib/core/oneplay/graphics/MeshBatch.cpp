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
#include <oneplay/GL.h>
#include <oneplay/graphics/MeshBatch.h>
#include <oneplay/renderer/GlEnums.h>
#include <oneplay/renderer/Material.h>
#include <oneplay/renderer/Pass.h>
#include <oneplay/renderer/VertexAttributeBinding.h>
#include <oneplay/utils/MemoryUsage.h>

namespace {
    LOG_DECLARE_MODULE(MeshBatch);
}

using namespace OnePlay::Renderer;
using namespace OnePlay::Utils;

namespace OnePlay::Graphics {

    //----------------------------------------------------------------------------
    MeshBatch::MeshBatch(Core::FactoryKey<MeshBatch> /*key*/, const VertexFormat& vertexFormat,
                         Mesh::PrimitiveType primitiveType, MaterialPtr material, bool indexed,
                         unsigned int initialCapacity, unsigned int growSize) noexcept
        : _vertexFormat(vertexFormat)
        , _primitiveType(primitiveType)
        , _material(material)
        , _indexed(indexed)
        , _capacity(0)
        , _growSize(growSize)
        , _vertexCapacity(0)
        , _indexCapacity(0)
        , _vertexCount(0)
        , _indexCount(0)
        , _vertices(nullptr)
        , _verticesPtr(nullptr)
        , _indices(nullptr)
        , _indicesPtr(nullptr)
        , _started(false) {
        GL_ASSERT(glGenBuffers(1, &_vertexBuffer));
        if (_indexed)
            GL_ASSERT(glGenBuffers(1, &_indexBuffer));

        std::ignore = resize(initialCapacity);

        // The bindings point into _vertexBuffer, which keeps its handle when the batch grows,
        // so they are made once.
        updateVertexAttributeBinding();
    }

    //----------------------------------------------------------------------------
    MeshBatch::~MeshBatch() {
        if (_vertexBuffer)
            GL_ASSERT(glDeleteBuffers(1, &_vertexBuffer));
        if (_indexBuffer)
            GL_ASSERT(glDeleteBuffers(1, &_indexBuffer));
        trackBufferMemory(-static_cast<std::ptrdiff_t>(_vertexBufferBytes + _indexBufferBytes));
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<MeshBatch> MeshBatch::create(const VertexFormat& vertexFormat, Mesh::PrimitiveType primitiveType,
                                                 const std::string& materialPath, bool indexed,
                                                 unsigned int initialCapacity, unsigned int growSize) noexcept {
        const Core::Result<MaterialPtr> material = Material::create(materialPath);
        if (!material) {
            Log::Error("Failed to create material for mesh batch from file '{}'.", materialPath);
            return nullptr;
        }
        return create(vertexFormat, primitiveType, *material, indexed, initialCapacity, growSize);
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<MeshBatch> MeshBatch::create(const VertexFormat& vertexFormat, Mesh::PrimitiveType primitiveType,
                                                 MaterialPtr material, bool indexed, unsigned int initialCapacity,
                                                 unsigned int growSize) noexcept {
        assert(material);

        return std::make_unique<MeshBatch>(Core::FactoryKey<MeshBatch>{}, vertexFormat, primitiveType,
                                           std::move(material), indexed, initialCapacity, growSize);
    }

    //----------------------------------------------------------------------------
    void MeshBatch::add(const void* vertices, size_t size, unsigned int vertexCount, const unsigned short* indices,
                        unsigned int indexCount) noexcept {
        assert(vertices);

        unsigned int newVertexCount = _vertexCount + vertexCount;
        unsigned int newIndexCount = _indexCount + indexCount;
        if (_primitiveType == Mesh::TRIANGLE_STRIP && _vertexCount > 0)
            newIndexCount += 2;  // need an extra 2 indices for connecting strips with degenerate triangles

        // Do we need to grow the batch?
        while (newVertexCount > _vertexCapacity || (_indexed && newIndexCount > _indexCapacity)) {
            if (_growSize == 0)
                return;  // growing disabled, just clip batch
            if (!resize(_capacity + _growSize))
                return;  // failed to grow
        }

        // Copy vertex data.
        assert(_verticesPtr);
        unsigned int vBytes = vertexCount * _vertexFormat.getVertexSize();
        memcpy(_verticesPtr, vertices, vBytes);

        // Copy index data.
        if (_indexed) {
            assert(indices);
            assert(_indicesPtr);

            if (_vertexCount == 0) {
                // Simply copy values directly into the start of the index array.
                memcpy(_indicesPtr, indices, indexCount * sizeof(unsigned short));
            } else {
                if (_primitiveType == Mesh::TRIANGLE_STRIP) {
                    // Create a degenerate triangle to connect separate triangle strips
                    // by duplicating the previous and next vertices.
                    _indicesPtr[0] = *(_indicesPtr - 1);
                    _indicesPtr[1] = _vertexCount;
                    _indicesPtr += 2;
                }

                // Loop through all indices and insert them, with their values offset by
                // 'vertexCount' so that they are relative to the first newly inserted vertex.
                for (size_t i = 0; i < indexCount; ++i) {
                    _indicesPtr[i] = indices[i] + _vertexCount;
                }
            }
            _indicesPtr += indexCount;
            _indexCount = newIndexCount;
        }

        _verticesPtr += vBytes;
        _vertexCount = newVertexCount;
        _uploaded = false;
    }

    //----------------------------------------------------------------------------
    void MeshBatch::updateVertexAttributeBinding() noexcept {
        assert(_material);

        // Update our vertex attribute bindings.
        for (size_t i = 0, techniqueCount = _material->getTechniqueCount(); i < techniqueCount; ++i) {
            Technique* t = _material->getTechniqueByIndex(i);
            assert(t);
            for (size_t j = 0, passCount = t->getPassCount(); j < passCount; ++j) {
                Pass* pass = t->getPassByIndex(j);
                assert(pass);
                VertexAttributeBindingPtr binder =
                    VertexAttributeBinding::create(_vertexFormat, _vertexBuffer, pass->getEffect());
                pass->setVertexAttributeBinding(binder);
            }
        }
    }

    //----------------------------------------------------------------------------
    bool MeshBatch::resize(unsigned int capacity) noexcept {
        if (capacity == 0) {
            Log::Error("Invalid resize capacity (0).");
            return false;
        }

        if (capacity == _capacity)
            return true;

        unsigned int vertexCapacity = 0;
        switch (_primitiveType) {
            case Mesh::LINES: vertexCapacity = capacity * 2; break;
            case Mesh::LINE_STRIP: vertexCapacity = capacity + 1; break;
            case Mesh::POINTS: vertexCapacity = capacity; break;
            case Mesh::TRIANGLES: vertexCapacity = capacity * 3; break;
            case Mesh::TRIANGLE_STRIP: vertexCapacity = capacity + 2; break;
            default:
                Log::Error("Unsupported primitive type for mesh batch ({}).", static_cast<int>(_primitiveType));
                return false;
        }

        // We have no way of knowing how many vertices will be stored in the batch
        // (we only know how many indices will be stored). Assume the worst case
        // for now, which is the same number of vertices as indices.
        unsigned int indexCapacity = vertexCapacity;
        if (_indexed && indexCapacity > USHRT_MAX) {
            Log::Error("Index capacity is greater than the maximum unsigned short value ({} > {}).", indexCapacity,
                       USHRT_MAX);
            return false;
        }

        // Store old batch data, now that nothing can fail: a batch that cannot grow keeps its data.
        auto oldVertices = std::move(_vertices);
        auto oldIndices = std::move(_indices);

        // Calculate the offset based on actual vertex count, not pointer arithmetic
        // This avoids undefined behavior when oldVertices was null
        unsigned int voffset = _vertexCount * _vertexFormat.getVertexSize();
        unsigned int vBytes = vertexCapacity * _vertexFormat.getVertexSize();
        _vertices = std::make_unique<unsigned char[]>(vBytes);
        if (voffset > vBytes)
            voffset = vBytes;
        _verticesPtr = _vertices.get() + voffset;

        if (_indexed) {
            // Calculate the offset based on actual index count, not pointer arithmetic
            unsigned int ioffset = _indexCount;
            _indices = std::make_unique<unsigned short[]>(indexCapacity);
            if (ioffset > indexCapacity)
                ioffset = indexCapacity;
            _indicesPtr = _indices.get() + ioffset;
        }

        // Copy old data back in
        if (oldVertices)
            memcpy(_vertices.get(), oldVertices.get(),
                   std::min(_vertexCapacity, vertexCapacity) * _vertexFormat.getVertexSize());
        if (oldIndices)
            memcpy(_indices.get(), oldIndices.get(), std::min(_indexCapacity, indexCapacity) * sizeof(unsigned short));

        // Assign new capacities
        _capacity = capacity;
        _vertexCapacity = vertexCapacity;
        _indexCapacity = indexCapacity;

        return true;
    }

    //----------------------------------------------------------------------------
    void MeshBatch::start() noexcept {
        _vertexCount = 0;
        _indexCount = 0;
        _verticesPtr = _vertices.get();
        _indicesPtr = _indices.get();
        _started = true;
        _uploaded = false;
    }

    //----------------------------------------------------------------------------
    void MeshBatch::upload() noexcept {
        // No vertex array object may be bound: binding the index buffer would change it.
        GL_ASSERT(glBindVertexArray(0));

        // glBufferData gives the buffer new storage each time, so the driver never waits
        // for an earlier draw that still reads the old contents.
        const std::size_t vertexBytes = _vertexCount * _vertexFormat.getVertexSize();
        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, _vertexBuffer));
        GL_ASSERT(glBufferData(GL_ARRAY_BUFFER, vertexBytes, _vertices.get(), GL_STREAM_DRAW));
        trackBufferMemory(static_cast<std::ptrdiff_t>(vertexBytes) - static_cast<std::ptrdiff_t>(_vertexBufferBytes));
        _vertexBufferBytes = vertexBytes;
        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, 0));

        if (_indexed) {
            const std::size_t indexBytes = _indexCount * sizeof(unsigned short);
            GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _indexBuffer));
            GL_ASSERT(glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexBytes, _indices.get(), GL_STREAM_DRAW));
            trackBufferMemory(static_cast<std::ptrdiff_t>(indexBytes) - static_cast<std::ptrdiff_t>(_indexBufferBytes));
            _indexBufferBytes = indexBytes;
            GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
        }

        _uploaded = true;
    }

    //----------------------------------------------------------------------------
    void MeshBatch::draw() noexcept {
        if (_vertexCount == 0 || (_indexed && _indexCount == 0))
            return;  // nothing to draw

        assert(_material);
        if (_indexed)
            assert(_indices);

        if (!_uploaded)
            upload();

        // Bind the material.
        Technique* technique = _material->getTechnique();
        assert(technique);
        unsigned int passCount = technique->getPassCount();
        for (size_t i = 0; i < passCount; ++i) {
            Pass* pass = technique->getPassByIndex(i);
            assert(pass);
            pass->bind();

            if (_indexed) {
                // The pass's vertex array object is bound, so it records this index buffer.
                GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _indexBuffer));
                GL_ASSERT(glDrawElements(toGl(_primitiveType), _indexCount, GL_UNSIGNED_SHORT, nullptr));
            } else {
                GL_ASSERT(glDrawArrays(toGl(_primitiveType), 0, _vertexCount));
            }

            pass->unbind();
        }
    }

}  // namespace OnePlay::Graphics

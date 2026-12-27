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
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/utils/MemoryUsage.h>

namespace {
    LOG_DECLARE_MODULE(MeshPart);
}

using namespace OnePlay::Utils;

namespace OnePlay::Graphics {

    namespace {

        //----------------------------------------------------------------------------
        /** Bytes per index for an index format; 0 for an unknown one. */
        unsigned int bytesPerIndex(Mesh::IndexFormat format) noexcept {
            switch (format) {
                case Mesh::INDEX8: return 1;
                case Mesh::INDEX16: return 2;
                case Mesh::INDEX32: return 4;
                default: return 0;
            }
        }
    }  // namespace

    //----------------------------------------------------------------------------
    MeshPart::~MeshPart() {
        if (_indexBuffer) {
            glDeleteBuffers(1, &_indexBuffer);
            trackBufferMemory(-static_cast<std::ptrdiff_t>(std::size_t{bytesPerIndex(_indexFormat)} * _indexCount));
        }
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<MeshPart> MeshPart::create(unsigned int meshIndex, Mesh::PrimitiveType primitiveType,
                                               Mesh::IndexFormat indexFormat, unsigned int indexCount,
                                               bool dynamic) noexcept {
        const unsigned int indexSize = bytesPerIndex(indexFormat);
        if (indexSize == 0) {
            Log::Error("Unsupported index format ({}).", static_cast<int>(indexFormat));
            return nullptr;
        }

        // Create a VBO for our index buffer.
        GLuint vbo;
        GL_ASSERT(glGenBuffers(1, &vbo));
        GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vbo));

        // In size_t, so a large index count does not overflow unsigned int before the size is widened.
        const std::size_t bytes = std::size_t{indexSize} * indexCount;
        GL_ASSERT(glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr,
                               dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW));
        trackBufferMemory(static_cast<std::ptrdiff_t>(bytes));

        auto part = std::make_unique<MeshPart>();
        part->_meshIndex = meshIndex;
        part->_primitiveType = primitiveType;
        part->_indexFormat = indexFormat;
        part->_indexCount = indexCount;
        part->_indexBuffer = vbo;
        part->_dynamic = dynamic;

        return part;
    }

    //----------------------------------------------------------------------------
    void MeshPart::setIndexBytes(const void* indices, unsigned int indexStart, unsigned int indexCount) const noexcept {
        if (indexStart > _indexCount || indexCount > _indexCount - indexStart) {
            Log::Error("{} indices from index {} do not fit in a mesh part of {} indices.", indexCount, indexStart,
                       _indexCount);
            assert(false);
            return;
        }

        const std::size_t indexSize = bytesPerIndex(_indexFormat);
        GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _indexBuffer));
        if (indexStart == 0 && indexCount == _indexCount) {
            GL_ASSERT(glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indexSize * indexCount), indices,
                                   _dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW));
        } else {
            GL_ASSERT(glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLintptr>(indexStart * indexSize),
                                      static_cast<GLsizeiptr>(indexCount * indexSize), indices));
        }
    }

    //----------------------------------------------------------------------------
    void MeshPart::logIndexTypeMismatch() const noexcept {
        Log::Error("Indices of another type than the mesh part's index format ({}) are not copied.",
                   toUnderlying(_indexFormat));
        assert(false);
    }

}  // namespace OnePlay::Graphics

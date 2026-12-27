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
#include <oneplay/graphics/Mesh.h>

namespace OnePlay::Graphics {

    /**
     * Defines a part of a mesh describing the way the
     * mesh's vertices are connected together.
     */
    class MeshPart {
        friend class Mesh;
        friend class Model;
        friend class Scenes::Bundle;

    public:
        /**
         * Constructor.
         */
        MeshPart() = default;

        /**
         * Destructor.
         */
        ~MeshPart();

        /**
         * Gets the part index in mesh.
         *
         * @return The part offset index.
         */
        [[nodiscard]] unsigned int getMeshIndex() const noexcept {
            return _meshIndex;
        }

        /**
         * Gets the type of primitive to define how the indices are connected.
         *
         * @return The type of primitive.
         */
        [[nodiscard]] Mesh::PrimitiveType getPrimitiveType() const noexcept {
            return _primitiveType;
        }

        /**
         * Gets the number of indices in the part.
         *
         * @return The number of indices in the part.
         */
        [[nodiscard]] unsigned int getIndexCount() const noexcept {
            return _indexCount;
        }

        /**
         * Returns the format of the part indices.
         *
         * @return The part index format.
         */
        [[nodiscard]] Mesh::IndexFormat getIndexFormat() const noexcept {
            return _indexFormat;
        }

        /**
         * Returns a handle to the index buffer for the mesh part.
         *
         * @return The index buffer object handle.
         */
        [[nodiscard]] GlIndexBufferName getIndexBuffer() const noexcept {
            return _indexBuffer;
        }

        /**
         * Copies indices into the index buffer, from index indexStart on. Their type must be the one
         * of the part's index format, std::uint16_t for INDEX16 and so on, and they must fit in the
         * part; otherwise nothing is copied and an error is logged.
         *
         * @param indices The indices.
         * @param indexStart The first index to set.
         */
        template <IndexRange R>
        void setIndexData(const R& indices, unsigned int indexStart = 0) const noexcept {
            if (Mesh::indexFormatOf<std::ranges::range_value_t<R>>() != _indexFormat) {
                logIndexTypeMismatch();
                return;
            }
            setIndexBytes(std::ranges::data(indices), indexStart,
                          static_cast<unsigned int>(std::ranges::size(indices)));
        }

        /**
         * Determines if the indices are dynamic.
         *
         * @return true if the part is dynamic; false otherwise.
         */
        [[nodiscard]] bool isDynamic() const noexcept {
            return _dynamic;
        }

    private:
        /**
         * Constructor.
         */
        MeshPart(const MeshPart& copy) noexcept;

        /** Copies indices of the part's format into the index buffer. */
        void setIndexBytes(const void* indices, unsigned int indexStart, unsigned int indexCount) const noexcept;

        /** Logs that setIndexData was given indices of another type than the part's. */
        void logIndexTypeMismatch() const noexcept;

        /**
         * Creates a mesh part for the specified mesh.
         *
         * @param mesh The mesh that this is part of.
         * @param meshIndex The index of the part within the mesh.
         * @param primitiveType The primitive type.
         * @param indexFormat The index format.
         * @param indexCount The number of indices.
         * @param dynamic true if the part if dynamic; false otherwise.
         */
        [[nodiscard]]
        static std::unique_ptr<MeshPart> create(unsigned int meshIndex, Mesh::PrimitiveType primitiveType,
                                                Mesh::IndexFormat indexFormat, unsigned int indexCount,
                                                bool dynamic = false) noexcept;

        unsigned int _meshIndex{0};
        Mesh::PrimitiveType _primitiveType{Mesh::TRIANGLES};
        Mesh::IndexFormat _indexFormat;
        unsigned int _indexCount{0};
        GlIndexBufferName _indexBuffer;
        bool _dynamic{false};
    };

}  // namespace OnePlay::Graphics

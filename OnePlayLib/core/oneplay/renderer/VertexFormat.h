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

#include <cstdint>
#include <span>

namespace OnePlay::Renderer {

    /**
     * Defines the format of a vertex layout used by a mesh.
     *
     * A VertexFormat is immutable and cannot be changed once created.
     */
    class VertexFormat {
    public:
        /**
         * Defines a set of usages for vertex elements.
         */
        enum class Usage : uint8_t {
            POSITION = 1,
            NORMAL = 2,
            COLOR = 3,
            TANGENT = 4,
            BINORMAL = 5,
            BLENDWEIGHTS = 6,
            BLENDINDICES = 7,
            TEXCOORD0 = 8,
            TEXCOORD1 = 9,
            TEXCOORD2 = 10,
            TEXCOORD3 = 11,
            TEXCOORD4 = 12,
            TEXCOORD5 = 13,
            TEXCOORD6 = 14,
            TEXCOORD7 = 15
        };
        using enum Usage;

        /**
         * Defines a single element within a vertex format.
         *
         * All vertex elements are assumed to be of type float, but can
         * have a varying number of float values (1-4), which is represented
         * by the size attribute. Additionally, vertex elements are assumed
         * to be tightly packed.
         */
        class Element {
        public:
            /**
             * The vertex element usage semantic.
             */
            Usage usage{Usage::POSITION};

            /**
             * The number of values in the vertex element.
             */
            unsigned int size{0};

            /**
             * Constructor.
             */
            Element() = default;

            /**
             * Constructor.
             *
             * @param usage The vertex element usage semantic.
             * @param size The number of float values in the vertex element.
             */
            Element(Usage usage, unsigned int size) noexcept;

            /**
             * Compares two vertex elements for equality.
             *
             * @param e The vertex element to compare.
             *
             * @return true if this element matches the specified one, false otherwise.
             */
            [[nodiscard]] bool operator==(const Element& e) const noexcept;

            /**
             * Compares to vertex elements for inequality.
             *
             * @param e The vertex element to compare.
             *
             * @return true if this element does not match the specified one, false otherwise.
             */
            [[nodiscard]] bool operator!=(const Element& e) const noexcept;
        };

        /**
         * Constructor.
         *
         * The passed in elements are copied into the new VertexFormat.
         *
         * @param elements The vertex elements defining the vertex format.
         */
        explicit VertexFormat(std::span<const Element> elements) noexcept;

        /**
         * Destructor.
         */
        ~VertexFormat() = default;

        /**
         * Gets the vertex element at the specified index.
         *
         * @param index The index of the element to retrieve.
         */
        [[nodiscard]] const Element& getElement(unsigned int index) const noexcept;

        /**
         * Gets the number of elements in this VertexFormat.
         *
         * @return The number of items in the elements array.
         */
        [[nodiscard]] unsigned int getElementCount() const noexcept {
            return (unsigned int)_elements.size();
        }

        /**
         * Gets all vertex elements of this VertexFormat, in order.
         */
        [[nodiscard]] std::span<const Element> getElements() const noexcept {
            return _elements;
        }

        /**
         * Gets the size (in bytes) of a single vertex using this format.
         */
        [[nodiscard]] unsigned int getVertexSize() const noexcept {
            return _vertexSize;
        }

        /**
         * Compares two vertex formats for equality.
         *
         * @param f The vertex format to compare.
         *
         * @return true if the elements in this VertexFormat matches the specified one, false otherwise.
         */
        [[nodiscard]] bool operator==(const VertexFormat& f) const noexcept;

        /**
         * Compares to vertex formats for inequality.
         *
         * @param f The vertex format to compare.
         *
         * @return true if the elements in this VertexFormat are not equal to the specified one, false otherwise.
         */
        [[nodiscard]] bool operator!=(const VertexFormat& f) const noexcept {
            return !(*this == f);
        }

        /**
         * Returns a string representation of a Usage enumeration value.
         */
        [[nodiscard]] static const char* toString(Usage usage) noexcept;

    private:
        std::vector<Element> _elements{};
        unsigned int _vertexSize{0};
    };

}  // namespace OnePlay::Renderer

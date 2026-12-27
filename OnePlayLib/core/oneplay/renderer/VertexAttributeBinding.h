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
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/renderer/VertexFormat.h>

#include <memory>

namespace OnePlay::Graphics {
    class Mesh;
}  // namespace OnePlay::Graphics

namespace OnePlay::Renderer {

    class VertexAttributeBinding;

    /** Shared pointer type for VertexAttributeBinding. */
    using VertexAttributeBindingPtr = std::shared_ptr<VertexAttributeBinding>;

    /** Weak pointer type for VertexAttributeBinding. */
    using VertexAttributeBindingWeakPtr = std::weak_ptr<VertexAttributeBinding>;

    /**
     * Defines a binding between the vertex layout of a vertex buffer and the vertex
     * input attributes of a vertex shader (Effect).
     *
     * The binding is an OpenGL vertex array object (VAO). OpenGL needs one VAO per
     * vertex buffer object (VBO), so a binding is made for a vertex buffer, such as
     * a Mesh's, and an Effect, rather than for a VertexFormat alone.
     *
     * Vertex data always lives in a buffer object. Client-side vertex arrays are not
     * supported, because OpenGL ES 3 with VAOs and WebGL 2 do not allow them.
     *
     * @note VertexAttributeBinding uses std::shared_ptr for memory management.
     * Use the static create() methods which return VertexAttributeBindingPtr.
     */
    class VertexAttributeBinding {
        friend class Pass;

    public:
        /**
         * Creates a new VertexAttributeBinding between the given Mesh and Effect.
         *
         * If a VertexAttributeBinding matching the specified Mesh and Effect already
         * exists, it will be returned. Otherwise, a new VertexAttributeBinding will
         * be returned.
         *
         * @param mesh The mesh.
         * @param effect The effect.
         *
         * @return A VertexAttributeBinding for the requested parameters.
         */
        [[nodiscard]] static VertexAttributeBindingPtr create(std::shared_ptr<Graphics::Mesh> mesh,
                                                              Graphics::Effect* effect) noexcept;

        /**
         * Creates a vertex attribute binding for a vertex buffer that the caller owns,
         * such as a MeshBatch's.
         *
         * @param vertexFormat The format of the vertices in the buffer.
         * @param vertexBuffer The vertex buffer object. The caller keeps it alive for the
         *        lifetime of the binding, and may replace its contents at any time.
         * @param effect The effect.
         *
         * @return A VertexAttributeBinding for the requested parameters.
         */
        [[nodiscard]] static VertexAttributeBindingPtr create(const VertexFormat& vertexFormat,
                                                              GlVertexBufferName vertexBuffer,
                                                              Graphics::Effect* effect) noexcept;

        /**
         * Constructor.
         *
         * @param key Only VertexAttributeBinding's own factories can make it.
         */
        explicit VertexAttributeBinding(Core::FactoryKey<VertexAttributeBinding> /*key*/) noexcept {}

        /**
         * Forgets the cached vertex attribute bindings that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        ~VertexAttributeBinding();

        /**
         * Binds this vertex array object.
         */
        void bind() noexcept;

        /**
         * Unbinds this vertex array object.
         */
        void unbind() noexcept;

    private:
        /**
         * Hidden copy assignment operator.
         */
        VertexAttributeBinding& operator=(const VertexAttributeBinding&) = delete;

        [[nodiscard]] static VertexAttributeBindingPtr create(std::shared_ptr<Graphics::Mesh> mesh,
                                                              const VertexFormat& vertexFormat,
                                                              GlVertexBufferName vertexBuffer,
                                                              Graphics::Effect* effect) noexcept;

        GlVertexArrayName _handle{0};
        std::shared_ptr<Graphics::Mesh> _mesh;
        Graphics::EffectPtr _effect;
    };

}  // namespace OnePlay::Renderer

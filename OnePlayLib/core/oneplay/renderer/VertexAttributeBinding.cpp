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
#include <oneplay/graphics/Effect.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/renderer/VertexAttributeBinding.h>

namespace {
    LOG_DECLARE_MODULE(VertexAttributeBinding);
}

using namespace OnePlay::Graphics;

namespace OnePlay::Renderer {

    static GLuint g_maxVertexAttribs = 0;

    //----------------------------------------------------------------------------
    static std::vector<VertexAttributeBindingWeakPtr>& getVertexAttributeBindingCache() noexcept {
        static std::vector<VertexAttributeBindingWeakPtr> cache;
        return cache;
    }

    //----------------------------------------------------------------------------
    void VertexAttributeBinding::purgeUnused() noexcept {
        std::erase_if(getVertexAttributeBindingCache(), [](const VertexAttributeBindingWeakPtr& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    VertexAttributeBinding::~VertexAttributeBinding() {
        _effect.reset();

        if (_handle) {
            GL_ASSERT(glDeleteVertexArrays(1, &_handle));
            _handle = 0;
        }
    }

    //----------------------------------------------------------------------------
    VertexAttributeBindingPtr VertexAttributeBinding::create(std::shared_ptr<Mesh> mesh, Effect* effect) noexcept {
        assert(mesh);

        // Search for an existing vertex attribute binding that can be used.
        auto& cache = getVertexAttributeBindingCache();

        // Clean up expired weak pointers and search for existing binding
        for (auto it = cache.begin(); it != cache.end();) {
            if (auto b = it->lock()) {
                if (b->_mesh == mesh && b->_effect.get() == effect) {
                    // Found a match!
                    return b;
                }
                ++it;
            } else {
                // Remove expired weak pointer
                it = cache.erase(it);
            }
        }

        auto b = create(mesh, mesh->getVertexFormat(), mesh->getVertexBuffer(), effect);

        // Add the new vertex attribute binding to the cache.
        if (b) {
            cache.push_back(b);
        }

        return b;
    }

    //----------------------------------------------------------------------------
    VertexAttributeBindingPtr VertexAttributeBinding::create(const VertexFormat& vertexFormat,
                                                             GlVertexBufferName vertexBuffer, Effect* effect) noexcept {
        return create(nullptr, vertexFormat, vertexBuffer, effect);
    }

    //----------------------------------------------------------------------------
    VertexAttributeBindingPtr VertexAttributeBinding::create(std::shared_ptr<Mesh> mesh,
                                                             const VertexFormat& vertexFormat,
                                                             GlVertexBufferName vertexBuffer, Effect* effect) noexcept {
        assert(effect);

        // One-time initialization.
        if (g_maxVertexAttribs == 0) {
            GLint temp;
            GL_ASSERT(glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &temp));

            g_maxVertexAttribs = temp;
            if (g_maxVertexAttribs <= 0) {
                Log::Error(
                    "The maximum number of vertex attributes supported by OpenGL on the current "
                    "device is 0 or less.");
                return nullptr;
            }
        }

        // Create a new VertexAttributeBinding.
        auto b = std::make_shared<VertexAttributeBinding>(Core::FactoryKey<VertexAttributeBinding>{});

        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, 0));
        GL_ASSERT(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));

        GL_ASSERT(glGenVertexArrays(1, &b->_handle));
        if (b->_handle == 0) {
            Log::Error("Failed to create VAO handle.");
            return nullptr;
        }

        // Bind the new VAO, and the VBO so that the glVertexAttribPointer calls below point into it.
        GL_ASSERT(glBindVertexArray(b->_handle));
        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

        if (mesh) {
            b->_mesh = mesh;
        }

        b->_effect = effect->shared_from_this();  // Get shared_ptr from raw pointer

        // Point each vertex element at its shader attribute.
        std::string name;
        size_t offset = 0;
        for (const VertexFormat::Element& e : vertexFormat.getElements()) {
            OnePlay::VertexAttribute attrib;

            // Constructor vertex attribute name expected in shader.
            switch (e.usage) {
                case VertexFormat::POSITION: attrib = effect->getVertexAttribute(kVertexAttributePositionName); break;
                case VertexFormat::NORMAL: attrib = effect->getVertexAttribute(kVertexAttributeNormalName); break;
                case VertexFormat::COLOR: attrib = effect->getVertexAttribute(kVertexAttributeColorName); break;
                case VertexFormat::TANGENT: attrib = effect->getVertexAttribute(kVertexAttributeTangentName); break;
                case VertexFormat::BINORMAL: attrib = effect->getVertexAttribute(kVertexAttributeBinormalName); break;
                case VertexFormat::BLENDWEIGHTS:
                    attrib = effect->getVertexAttribute(kVertexAttributeBlendWeightsName);
                    break;
                case VertexFormat::BLENDINDICES:
                    attrib = effect->getVertexAttribute(kVertexAttributeBlendIndicesName);
                    break;
                case VertexFormat::TEXCOORD0:
                    if ((attrib = effect->getVertexAttribute(kVertexAttributeTexCoordPrefixName)) != -1)
                        break;
                    // No "a_texCoord" attribute: look for "a_texCoord0" instead.
                    [[fallthrough]];
                case VertexFormat::TEXCOORD1:
                case VertexFormat::TEXCOORD2:
                case VertexFormat::TEXCOORD3:
                case VertexFormat::TEXCOORD4:
                case VertexFormat::TEXCOORD5:
                case VertexFormat::TEXCOORD6:
                case VertexFormat::TEXCOORD7:
                    name = kVertexAttributeTexCoordPrefixName;
                    name += static_cast<char>('0' + (toUnderlying(e.usage) - toUnderlying(VertexFormat::TEXCOORD0)));
                    attrib = effect->getVertexAttribute(name);
                    break;
                default:
                    // This happens whenever vertex data contains extra information (not an error).
                    attrib = -1;
                    break;
            }

            // An element the effect has no attribute for is skipped: meshes often carry more data than an
            // effect uses.
            if (attrib != -1) {
                assert(static_cast<GLuint>(attrib) < g_maxVertexAttribs);

                // With a buffer bound, the "pointer" is a byte offset into it.
                GL_ASSERT(glVertexAttribPointer(attrib, (GLint)e.size, GL_FLOAT, GL_FALSE,
                                                (GLsizei)vertexFormat.getVertexSize(),
                                                reinterpret_cast<const void*>(offset)));
                GL_ASSERT(glEnableVertexAttribArray(attrib));
            }

            offset += e.size * sizeof(float);
        }

        GL_ASSERT(glBindVertexArray(0));
        GL_ASSERT(glBindBuffer(GL_ARRAY_BUFFER, 0));

        return b;
    }

    //----------------------------------------------------------------------------
    void VertexAttributeBinding::bind() noexcept {
        GL_ASSERT(glBindVertexArray(_handle));
    }

    //----------------------------------------------------------------------------
    void VertexAttributeBinding::unbind() noexcept {
        GL_ASSERT(glBindVertexArray(0));
    }

}  // namespace OnePlay::Renderer

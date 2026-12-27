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
#include <oneplay/renderer/DepthStencilTarget.h>
#include <oneplay/utils/MemoryUsage.h>

using namespace OnePlay::Utils;

namespace OnePlay::Renderer {

    static std::vector<std::weak_ptr<DepthStencilTarget>> g_depthStencilTargets;

    //----------------------------------------------------------------------------
    DepthStencilTarget::DepthStencilTarget(Core::FactoryKey<DepthStencilTarget> /*key*/, const std::string& id,
                                           Format format, unsigned int width, unsigned int height) noexcept
        : _id(id)
        , _format(format)
        , _depthBuffer(0)
        , _stencilBuffer(0)
        , _width(width)
        , _height(height)
        , _packed(false) {}

    //----------------------------------------------------------------------------
    void DepthStencilTarget::purgeUnused() noexcept {
        std::erase_if(g_depthStencilTargets, [](const std::weak_ptr<DepthStencilTarget>& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    DepthStencilTarget::~DepthStencilTarget() {
        // Destroy GL resources.
        if (_depthBuffer) {
            GL_ASSERT(glDeleteRenderbuffers(1, &_depthBuffer));
            trackTextureMemory(-static_cast<std::ptrdiff_t>(static_cast<std::size_t>(_width) * _height * 4));
        }
        if (_stencilBuffer)
            GL_ASSERT(glDeleteRenderbuffers(1, &_stencilBuffer));

        // Remove from vector (remove expired weak_ptrs).
        std::erase_if(g_depthStencilTargets, [](const std::weak_ptr<DepthStencilTarget>& wp) {
            return wp.expired();
        });
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<DepthStencilTarget> DepthStencilTarget::create(const std::string& id, Format format,
                                                                   unsigned int width, unsigned int height) noexcept {
        // Create the depth stencil target
        auto depthStencilTarget =
            std::make_shared<DepthStencilTarget>(Core::FactoryKey<DepthStencilTarget>{}, id, format, width, height);

        // Add to the cache as a weak_ptr
        g_depthStencilTargets.push_back(depthStencilTarget);

        // Create a render buffer for this new depth+stencil target
        GL_ASSERT(glGenRenderbuffers(1, &depthStencilTarget->_depthBuffer));
        GL_ASSERT(glBindRenderbuffer(GL_RENDERBUFFER, depthStencilTarget->_depthBuffer));

        // Packed 24-bit depth and 8-bit stencil is core in OpenGL 3.0, OpenGL ES 3.0 and WebGL 2.
        GL_ASSERT(glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height));
        depthStencilTarget->_packed = true;
        trackTextureMemory(static_cast<std::ptrdiff_t>(static_cast<std::size_t>(width) * height * 4));

        return depthStencilTarget;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<DepthStencilTarget> DepthStencilTarget::getDepthStencilTarget(const std::string& id) noexcept {
        for (auto& weakTarget : g_depthStencilTargets) {
            if (auto target = weakTarget.lock()) {
                if (id == target->getId()) {
                    return target;
                }
            }
        }

        return nullptr;
    }
}  // namespace OnePlay::Renderer

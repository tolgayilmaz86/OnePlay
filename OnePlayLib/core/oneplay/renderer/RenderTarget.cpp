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
#include <oneplay/renderer/RenderTarget.h>

#include <memory>
#include <vector>

namespace {
    LOG_DECLARE_MODULE(RenderTarget);
}

namespace OnePlay::Renderer {

    static std::vector<std::weak_ptr<RenderTarget>> g_renderTargets;

    //----------------------------------------------------------------------------
    RenderTarget::RenderTarget(Core::FactoryKey<RenderTarget> /*key*/, const std::string& id) noexcept : _id(id) {}

    //----------------------------------------------------------------------------
    void RenderTarget::purgeUnused() noexcept {
        std::erase_if(g_renderTargets, [](const std::weak_ptr<RenderTarget>& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<RenderTarget> RenderTarget::create(const std::string& id, unsigned int width, unsigned int height,
                                                       Texture::Format format) noexcept {
        // Create a new texture with the given width.
        TexturePtr texture = Texture::create(format, width, height, nullptr, false);
        if (texture == nullptr) {
            Log::Error("Failed to create texture for render target.");
            return nullptr;
        }

        auto renderTarget = std::make_shared<RenderTarget>(Core::FactoryKey<RenderTarget>{}, id);
        renderTarget->_texture = texture;

        // Add to cache as weak_ptr
        g_renderTargets.push_back(renderTarget);

        return renderTarget;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<RenderTarget> RenderTarget::getRenderTarget(const std::string& id) noexcept {
        for (auto& weakTarget : g_renderTargets) {
            if (auto target = weakTarget.lock()) {
                if (id == target->getId()) {
                    return target;
                }
            }
        }

        return nullptr;
    }

}  // namespace OnePlay::Renderer

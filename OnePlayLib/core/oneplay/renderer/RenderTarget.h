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
#include <oneplay/core/Factory.h>
#include <oneplay/renderer/Texture.h>

namespace OnePlay::Renderer {

    /**
     * Defines a linear area of display memory and usually resides
     * in the display memory of the graphics device.
     */
    class RenderTarget {
        friend class FrameBuffer;

    public:
        /**
         * Create a RenderTarget and add it to the list of available RenderTargets.
         *
         * The created RenderTarget contains a 32-bit texture with a single/base mipmap level only.
         *
         * @param id The ID of the new RenderTarget.
         * @param width The width of the new RenderTarget.
         * @param height The height of the new RenderTarget.
         *
         * @return A newly created RenderTarget.
         */
        [[nodiscard]] static std::shared_ptr<RenderTarget> create(const std::string& id, unsigned int width,
                                                                  unsigned int height,
                                                                  Texture::Format format = Texture::RGBA) noexcept;

        /**
         * Get a named RenderTarget from its ID.
         *
         * @param id The ID of the RenderTarget to search for.
         *
         * @return The RenderTarget with the specified ID, or nullptr if one was not found.
         */
        static std::shared_ptr<RenderTarget> getRenderTarget(const std::string& id) noexcept;

        /**
         * Constructor.
         *
         * @param key Only RenderTarget's own factories can make it.
         */
        RenderTarget(Core::FactoryKey<RenderTarget> key, const std::string& id) noexcept;

        /**
         * Forgets the cached render targets that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        ~RenderTarget() = default;

        /**
         * Get the ID of this RenderTarget.
         *
         * @return The ID of this RenderTarget.
         */
        [[nodiscard]] const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Get the backing texture of this RenderTarget.
         *
         * @return The backing texture of this RenderTarget.
         */
        [[nodiscard]] Texture* getTexture() const noexcept {
            return _texture.get();
        }

        /**
         * Get the backing texture shared_ptr of this RenderTarget.
         *
         * @return The backing texture shared_ptr of this RenderTarget.
         */
        [[nodiscard]] const TexturePtr& getTexturePtr() const noexcept {
            return _texture;
        }

        /**
         * Returns the width of the RenderTarget.
         *
         * @return The width.
         */
        [[nodiscard]] unsigned int getWidth() const noexcept {
            return _texture->getWidth();
        }

        /**
         * Returns the height of the RenderTarget.
         *
         * @return The height.
         */
        [[nodiscard]] unsigned int getHeight() const noexcept {
            return _texture->getHeight();
        }

    private:
        /**
         * Hidden copy assignment operator.
         */
        RenderTarget& operator=(const RenderTarget&) = delete;

        std::string _id{};
        TexturePtr _texture;
    };

}  // namespace OnePlay::Renderer

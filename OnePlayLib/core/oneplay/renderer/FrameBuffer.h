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
#include <oneplay/graphics/Image.h>
#include <oneplay/renderer/DepthStencilTarget.h>
#include <oneplay/renderer/RenderTarget.h>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Renderer {

    class FrameBuffer;

    /** Shared pointer type for FrameBuffer. */
    using FrameBufferPtr = std::shared_ptr<FrameBuffer>;

    /** Weak pointer type for FrameBuffer. */
    using FrameBufferWeakPtr = std::weak_ptr<FrameBuffer>;

    /**
     * Defines a frame buffer object that may contain one or more render targets and optionally
     * a depth-stencil target.
     *
     * Frame buffers can be created and used for off-screen rendering, which is useful for
     * techniques such as shadow mapping and post-processing. Render targets within a frame
     * buffer can be both written to and read (by calling RenderTarget::getTexture).
     *
     * When binding a custom frame buffer, you should always store the return value of
     * FrameBuffer::bind and restore it when you are finished drawing to your frame buffer.
     *
     * To bind the default frame buffer, call FrameBuffer::bindDefault.
     */
    class FrameBuffer : public std::enable_shared_from_this<FrameBuffer> {
        friend class Framework::Game;

    public:
        /** What a frame buffer is bound for. */
        enum class Target : std::uint8_t {
            DrawAndRead,  ///< Drawing and reading pixels (GL_FRAMEBUFFER).
            Draw,         ///< Drawing only (GL_DRAW_FRAMEBUFFER).
            Read,         ///< Reading pixels only (GL_READ_FRAMEBUFFER).
        };

        /**
         * Creates a new, empty FrameBuffer object.
         *
         * The new FrameBuffer does not have any render targets or a depth/stencil target and these
         * must be added before it can be used. The FrameBuffer is added to the list of available
         * FrameBuffers.
         *
         * @param id The ID of the new FrameBuffer. Uniqueness is recommended but not enforced.
         *
         * @return A newly created FrameBuffer.
         */
        [[nodiscard]] static FrameBufferPtr create(const std::string& id) noexcept;

        /**
         * Creates a new FrameBuffer with a single RenderTarget of the specified width and height,
         * and adds the FrameBuffer to the list of available FrameBuffers.
         *
         * If width and height are non-zero a default RenderTarget of type RGBA will be created
         * and added to the FrameBuffer, with the same ID. The ID of the render target can be
         * changed later via RenderTarget::setId(const char*).
         *
         * You can additionally add a DepthStencilTarget using FrameBuffer::setDepthStencilTarget.
         *
         * @param id The ID of the new FrameBuffer. Uniqueness is recommended but not enforced.
         * @param width The width of the RenderTarget to be created and attached.
         * @param height The height of the RenderTarget to be created and attached.
         *
         * @return A newly created FrameBuffer.
         */
        [[nodiscard]] static FrameBufferPtr create(const std::string& id, unsigned int width, unsigned int height,
                                                   Texture::Format format = Texture::RGBA) noexcept;

        /**
         * Constructor.
         *
         * @param key Only FrameBuffer's own factories can make it.
         */
        FrameBuffer(Core::FactoryKey<FrameBuffer> key, const std::string& id, unsigned int width, unsigned int height,
                    GlFrameBufferName handle) noexcept;

        /**
         * Forgets the cached frame buffers that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        ~FrameBuffer();

        /**
         * Get a named FrameBuffer from its ID.
         *
         * @param id The ID of the FrameBuffer to search for.
         *
         * @return The FrameBuffer with the specified ID, or nullptr if one was not found.
         */
        [[nodiscard]] static FrameBufferPtr getFrameBuffer(const std::string& id) noexcept;

        /**
         * Get the ID of this FrameBuffer.
         *
         * @return The ID of this FrameBuffer.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Gets the width of the frame buffer.
         *
         * @return The width of its first render target, or of the window for the default frame buffer.
         */
        [[nodiscard]] unsigned int getWidth() const noexcept;

        /**
         * Gets the height of the frame buffer.
         *
         * @return The height of its first render target, or of the window for the default frame buffer.
         */
        [[nodiscard]] unsigned int getHeight() const noexcept;

        /**
         * Get the number of color attachments available on the current hardware.
         *
         * @return The number of color attachments available on the current hardware.
         */
        [[nodiscard]] unsigned int getMaxRenderTargets() noexcept {
            return _maxRenderTargets;
        }

        /**
         * Set a RenderTarget on this FrameBuffer's color attachment at the specified index.
         *
         * @param target The 2D RenderTarget to set.
         * @param index The index of the color attachment to set.
         */
        void setRenderTarget(std::shared_ptr<RenderTarget> target, unsigned int index = 0) noexcept;

        /**
         * Set a RenderTarget on this FrameBuffer's color attachment at the specified index.
         *
         * @param target The Cubemap RenderTarget to set.
         * @param face The face of the cubemap to target.
         * @param index The index of the color attachment to set.
         */
        void setRenderTarget(std::shared_ptr<RenderTarget> target, Texture::CubeFace face,
                             unsigned int index = 0) noexcept;

        /**
         * Get the RenderTarget attached to the FrameBuffer's color attachment at the specified index.
         *
         * @param index The index of the color attachment to retrieve a RenderTarget from.
         *
         * @return The RenderTarget attached at the specified index.
         */
        [[nodiscard]] std::shared_ptr<RenderTarget> getRenderTarget(unsigned int index = 0) const noexcept;

        /**
         * Returns the current number of render targets attached to this frame buffer.
         *
         * @return The number of render targets attached.
         */
        unsigned int getRenderTargetCount() const noexcept {
            return _renderTargetCount;
        }

        /**
         * Set this FrameBuffer's DepthStencilTarget.
         *
         * @param target The DepthStencilTarget to set on this FrameBuffer.
         */
        void setDepthStencilTarget(std::shared_ptr<DepthStencilTarget> target) noexcept;

        /**
         * Get this FrameBuffer's DepthStencilTarget.
         *
         * @return This FrameBuffer's DepthStencilTarget.
         */
        std::shared_ptr<DepthStencilTarget> getDepthStencilTarget() const noexcept {
            return _depthStencilTarget;
        }

        /**
         * Determines whether this is the default frame buffer.
         *
         * @return true if this is the default frame buffer, false otherwise.
         */
        [[nodiscard]] bool isDefault() const noexcept {
            return (this == _defaultFrameBuffer.get());
        }

        /**
         * Binds this FrameBuffer for off-screen rendering and return you the currently bound one.
         *
         * You should keep the return FrameBuffer and store it and call bind() when you rendering is complete.
         *
         * @ return The currently bound framebuffer.
         */
        FrameBufferPtr bind(Target target = Target::DrawAndRead) noexcept;

        /**
         * Records a screenshot of what is stored on the current FrameBuffer.
         *
         * @param format The format the Image should be in.
         * @return A screenshot of the current framebuffer's content.
         */
        [[nodiscard]] static std::shared_ptr<Graphics::Image> createScreenshot(
            Graphics::Image::Format format = Graphics::Image::RGBA) noexcept;

        /**
         * Records a screenshot of what is stored on the current FrameBuffer to an Image.
         *
         * The Image must be the same size as the FrameBuffer, otherwise the operation will fail.
         *
         * @param image The Image to write the current framebuffer's content to.
         */
        static void getScreenshot(const std::shared_ptr<Graphics::Image>& image) noexcept;

        /**
         * Binds the default FrameBuffer for rendering to the display.
         *
         * @ return The default framebuffer.
         */
        [[nodiscard]] static FrameBufferPtr bindDefault(Target target = Target::DrawAndRead) noexcept;

        /**
         * Gets the currently bound FrameBuffer.
         *
         * @return The currently bound FrameBuffer.
         */
        [[nodiscard]] static FrameBufferPtr getCurrent() noexcept {
            return _currentFrameBuffer;
        }

        /**
         * Gets the default FrameBuffer.
         *
         * @return The default FrameBuffer.
         */
        [[nodiscard]] static FrameBufferPtr getDefault() noexcept {
            return _defaultFrameBuffer;
        }

    private:
        /**
         * Hidden copy assignment operator.
         */
        FrameBuffer& operator=(const FrameBuffer&) = delete;

        // textureTarget is the OpenGL texture target: GL_TEXTURE_2D or a cube face.
        void setRenderTarget(std::shared_ptr<RenderTarget> target, unsigned int index, GlEnum textureTarget) noexcept;

        static void initialize() noexcept;

        static void finalize() noexcept;

        static bool isPowerOfTwo(unsigned int value) = delete;

        std::string _id{};
        GlFrameBufferName _handle;
        std::vector<std::shared_ptr<RenderTarget>> _renderTargets;
        unsigned int _renderTargetCount{0};
        std::shared_ptr<DepthStencilTarget> _depthStencilTarget{nullptr};

        static unsigned int _maxRenderTargets;
        // Every frame buffer created, for getFrameBuffer(). Weak, so a frame buffer (with its render
        // targets and depth buffer) is freed as soon as its users release it.
        static std::vector<FrameBufferWeakPtr> _frameBuffers;
        static FrameBufferPtr _defaultFrameBuffer;
        static FrameBufferPtr _currentFrameBuffer;
    };

}  // namespace OnePlay::Renderer

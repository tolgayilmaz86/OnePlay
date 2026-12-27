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
#include <oneplay/framework/Game.h>
#include <oneplay/renderer/FrameBuffer.h>
#include <oneplay/renderer/GlEnums.h>

namespace {
    LOG_DECLARE_MODULE(FrameBuffer);
}

using namespace OnePlay::Graphics;

static constexpr auto kFrameBufferIdDefault = "org.gameplay3d.framebuffer.default";

namespace OnePlay::Renderer {

    unsigned int FrameBuffer::_maxRenderTargets = 0;
    std::vector<FrameBufferWeakPtr> FrameBuffer::_frameBuffers;
    FrameBufferPtr FrameBuffer::_defaultFrameBuffer;
    FrameBufferPtr FrameBuffer::_currentFrameBuffer;

    //----------------------------------------------------------------------------
    FrameBuffer::FrameBuffer(Core::FactoryKey<FrameBuffer> /*key*/, const std::string& id, unsigned int width,
                             unsigned int height, GlFrameBufferName handle) noexcept
        : _id(id)
        , _handle(handle)
        , _renderTargetCount(0) {}

    //----------------------------------------------------------------------------
    void FrameBuffer::purgeUnused() noexcept {
        std::erase_if(_frameBuffers, [](const FrameBufferWeakPtr& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    FrameBuffer::~FrameBuffer() {
        // Release GL resource.
        if (_handle)
            GL_ASSERT(glDeleteFramebuffers(1, &_handle));

        // _frameBuffers drops expired entries when frame buffers are created; not touching it here
        // keeps destruction safe in any order, even after the static list is gone.
        // _renderTargets and _depthStencilTarget are automatically cleaned up
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::initialize() noexcept {
        // Query the current/initial FBO handle and store is as out 'default' frame buffer.
        // On many platforms this will simply be the zero (0) handle, but this is not always the case.
        GLint fbo;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
        _defaultFrameBuffer = std::make_shared<FrameBuffer>(Core::FactoryKey<FrameBuffer>{}, kFrameBufferIdDefault, 0,
                                                            0, (GlFrameBufferName)fbo);
        _currentFrameBuffer = _defaultFrameBuffer;

        // Query the max supported color attachments. This glGet operation is not supported
        // on GL ES 2.x, so if the define does not exist, assume a value of 1.
#ifdef GL_MAX_COLOR_ATTACHMENTS
        GLint val;
        GL_ASSERT(glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &val));
        _maxRenderTargets = (unsigned int)std::max(1, val);
#else
        _maxRenderTargets = 1;
#endif
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::finalize() noexcept {
        _currentFrameBuffer.reset();
        _defaultFrameBuffer.reset();
        _frameBuffers.clear();
    }

    //----------------------------------------------------------------------------
    FrameBufferPtr FrameBuffer::create(const std::string& id) noexcept {
        return create(id, 0, 0);
    }

    //----------------------------------------------------------------------------
    FrameBufferPtr FrameBuffer::create(const std::string& id, unsigned int width, unsigned int height,
                                       Texture::Format format) noexcept {
        std::shared_ptr<RenderTarget> renderTarget = nullptr;
        if (width > 0 && height > 0) {
            // Create a default RenderTarget with same ID.
            renderTarget = RenderTarget::create(id, width, height, format);
            if (renderTarget == nullptr) {
                Log::Error("Failed to create render target for frame buffer.");
                return nullptr;
            }
        }

        // Create the frame buffer
        GLuint handle = 0;
        GL_ASSERT(glGenFramebuffers(1, &handle));

        auto frameBuffer = std::make_shared<FrameBuffer>(Core::FactoryKey<FrameBuffer>{}, id, width, height, handle);
        std::erase_if(_frameBuffers, [](const FrameBufferWeakPtr& weak) {
            return weak.expired();
        });
        _frameBuffers.push_back(frameBuffer);

        // Initialize the render target vector with the correct size
        frameBuffer->_renderTargets.resize(_maxRenderTargets);

        if (renderTarget) {
            frameBuffer->setRenderTarget(renderTarget, 0);
        }

        return frameBuffer;
    }

    //----------------------------------------------------------------------------
    FrameBufferPtr FrameBuffer::getFrameBuffer(const std::string& id) noexcept {
        // Search the vector for a matching ID among the frame buffers still alive.
        for (const FrameBufferWeakPtr& weak : _frameBuffers) {
            if (FrameBufferPtr frameBuffer = weak.lock(); frameBuffer && frameBuffer->getId() == id)
                return frameBuffer;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    unsigned int FrameBuffer::getWidth() const noexcept {
        if (_renderTargetCount > 0 && !_renderTargets.empty() && _renderTargets[0] != nullptr)
            return _renderTargets[0]->getWidth();

        // The default frame buffer is the window's.
        return isDefault() ? Framework::Game::getInstance()->getWidth() : 0;
    }

    //----------------------------------------------------------------------------
    unsigned int FrameBuffer::getHeight() const noexcept {
        if (_renderTargetCount > 0 && !_renderTargets.empty() && _renderTargets[0] != nullptr)
            return _renderTargets[0]->getHeight();

        return isDefault() ? Framework::Game::getInstance()->getHeight() : 0;
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::setRenderTarget(std::shared_ptr<RenderTarget> target, unsigned int index) noexcept {
        assert(!target || (target->getTexture() && target->getTexture()->getType() == Texture::TEXTURE_2D));

        // No change
        if (_renderTargets[index] == target)
            return;

        setRenderTarget(target, index, GL_TEXTURE_2D);
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::setRenderTarget(std::shared_ptr<RenderTarget> target, Texture::CubeFace face,
                                      unsigned int index) noexcept {
        assert(face >= Texture::POSITIVE_X && face <= Texture::NEGATIVE_Z);
        assert(!target || (target->getTexture() && target->getTexture()->getType() == Texture::TEXTURE_CUBE));

        setRenderTarget(target, index, GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(face));
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::setRenderTarget(std::shared_ptr<RenderTarget> target, unsigned int index,
                                      GLenum textureTarget) noexcept {
        assert(index < _maxRenderTargets);
        assert(!_renderTargets.empty());

        // Release our reference to the current RenderTarget at this index.
        if (_renderTargets[index]) {
            _renderTargets[index].reset();
            --_renderTargetCount;
        }

        _renderTargets[index] = target;

        if (target) {
            ++_renderTargetCount;

            // Now set this target as the color attachment corresponding to index.
            GL_ASSERT(glBindFramebuffer(GL_FRAMEBUFFER, _handle));
            GLenum attachment;
            if (target->getTexture()->getFormat() == Texture::DEPTH) {
                attachment = GL_DEPTH_ATTACHMENT;
                GL_ASSERT(glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, textureTarget,
                                                 _renderTargets[index]->getTexture()->getHandle(), 0));
                // A depth-only frame buffer draws to and reads from no color buffer.
                // glDrawBuffers, unlike glDrawBuffer, exists in OpenGL ES 3 too.
                const GLenum noColorBuffer = GL_NONE;
                glDrawBuffers(1, &noColorBuffer);
                glReadBuffer(GL_NONE);
            } else {
                attachment = GL_COLOR_ATTACHMENT0 + index;
                GL_ASSERT(glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, textureTarget,
                                                 _renderTargets[index]->getTexture()->getHandle(), 0));
            }

            GLenum fboStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            if (fboStatus != GL_FRAMEBUFFER_COMPLETE) {
                Log::Error("Framebuffer status incomplete: 0x{:x}", fboStatus);
            }

            // Restore the FBO binding
            GL_ASSERT(glBindFramebuffer(GL_FRAMEBUFFER, _currentFrameBuffer->_handle));
        }
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<RenderTarget> FrameBuffer::getRenderTarget(unsigned int index) const noexcept {
        if (index < _renderTargets.size()) {
            return _renderTargets[index];
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::setDepthStencilTarget(std::shared_ptr<DepthStencilTarget> target) noexcept {
        if (_depthStencilTarget == target)
            return;

        _depthStencilTarget = target;

        if (target) {
            // Now set this target as the color attachment corresponding to index.
            GL_ASSERT(glBindFramebuffer(GL_FRAMEBUFFER, _handle));

            // Attach the render buffer to the framebuffer
            GL_ASSERT(glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                                                _depthStencilTarget->_depthBuffer));
            if (target->isPacked()) {
                GL_ASSERT(glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                                                    _depthStencilTarget->_depthBuffer));
            } else if (target->getFormat() == DepthStencilTarget::DEPTH_STENCIL) {
                GL_ASSERT(glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                                                    _depthStencilTarget->_stencilBuffer));
            }

            // Check the framebuffer is good to go.
            GLenum fboStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            if (fboStatus != GL_FRAMEBUFFER_COMPLETE) {
                Log::Error("Framebuffer status incomplete: 0x{:x}", fboStatus);
            }

            // Restore the FBO binding
            GL_ASSERT(glBindFramebuffer(GL_FRAMEBUFFER, _currentFrameBuffer->_handle));
        }
    }

    //----------------------------------------------------------------------------
    FrameBufferPtr FrameBuffer::bind(Target target) noexcept {
        GL_ASSERT(glBindFramebuffer(toGl(target), _handle));
        FrameBufferPtr previousFrameBuffer = _currentFrameBuffer;
        _currentFrameBuffer = shared_from_this();
        return previousFrameBuffer;
    }

    //----------------------------------------------------------------------------
    void FrameBuffer::getScreenshot(const std::shared_ptr<Image>& image) noexcept {
        assert(image);

        unsigned int width = _currentFrameBuffer->getWidth();
        unsigned int height = _currentFrameBuffer->getHeight();

        if (image->getWidth() == width && image->getHeight() == height) {
            GLenum format = image->getFormat() == Image::RGB ? GL_RGB : GL_RGBA;
            // The image's rows are packed without padding, which RGB rows of any width need.
            GL_ASSERT(glPixelStorei(GL_PACK_ALIGNMENT, 1));
            GL_ASSERT(glReadPixels(0, 0, width, height, format, GL_UNSIGNED_BYTE, image->getData()));
        }
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Image> FrameBuffer::createScreenshot(Image::Format format) noexcept {
        auto screenshot =
            Image::create(_currentFrameBuffer->getWidth(), _currentFrameBuffer->getHeight(), format, nullptr);
        getScreenshot(screenshot);

        return screenshot;
    }

    //----------------------------------------------------------------------------
    FrameBufferPtr FrameBuffer::bindDefault(Target target) noexcept {
        GL_ASSERT(glBindFramebuffer(toGl(target), _defaultFrameBuffer->_handle));
        _currentFrameBuffer = _defaultFrameBuffer;
        return _defaultFrameBuffer;
    }

}  // namespace OnePlay::Renderer

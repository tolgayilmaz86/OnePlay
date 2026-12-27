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
#include <oneplay/framework/Display.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/renderer/RenderState.h>

using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    void Display::setViewport(const Rectangle& viewport) noexcept {
        _viewport = viewport;
        glViewport((GLuint)viewport.x, (GLuint)viewport.y, (GLuint)viewport.width, (GLuint)viewport.height);
    }

    //----------------------------------------------------------------------------
    void Display::clear(ClearFlags flags, const Vector4& clearColor, float clearDepth, int clearStencil) noexcept {
        GLbitfield bits = 0;
        if (flags.has(CLEAR_COLOR)) {
            if (clearColor.x != _clearColor.x || clearColor.y != _clearColor.y || clearColor.z != _clearColor.z ||
                clearColor.w != _clearColor.w) {
                glClearColor(clearColor.x, clearColor.y, clearColor.z, clearColor.w);
                _clearColor.set(clearColor);
            }
            bits |= GL_COLOR_BUFFER_BIT;
        }

        if (flags.has(CLEAR_DEPTH)) {
            if (clearDepth != _clearDepth) {
#ifdef OPENGL_ES
                glClearDepthf(clearDepth);
#else
                // glClearDepthf needs OpenGL 4.1; the desktop context may be older.
                glClearDepth(clearDepth);
#endif
                _clearDepth = clearDepth;
            }
            bits |= GL_DEPTH_BUFFER_BIT;

            // We need to explicitly call the static enableDepthWrite() method on StateBlock
            // to ensure depth writing is enabled before clearing the depth buffer (and to
            // update the global StateBlock render state to reflect this).
            RenderState::StateBlock::enableDepthWrite();
        }

        if (flags.has(CLEAR_STENCIL)) {
            if (clearStencil != _clearStencil) {
                glClearStencil(clearStencil);
                _clearStencil = clearStencil;
            }
            bits |= GL_STENCIL_BUFFER_BIT;
        }
        glClear(bits);
    }

    //----------------------------------------------------------------------------
    bool Display::resize(unsigned int width, unsigned int height) noexcept {
        if (_width == width && _height == height)
            return false;

        // A viewport that covered the whole old window covers the whole new one. (A web page
        // resizes its canvas, for example; a game that set a smaller viewport keeps it.)
        if (_viewport.x == 0 && _viewport.y == 0 && _viewport.width == _width && _viewport.height == _height)
            setViewport(Rectangle(0.0f, 0.0f, (float)width, (float)height));

        _width = width;
        _height = height;
        return true;
    }

    //----------------------------------------------------------------------------
    bool Display::isVsync() noexcept {
        return Platform::isVsync();
    }

    //----------------------------------------------------------------------------
    void Display::setVsync(bool enable) noexcept {
        Platform::setVsync(enable);
    }

    //----------------------------------------------------------------------------
    void Display::setMultiSampling(bool enabled) noexcept {
        Platform::setMultiSampling(enabled);
    }

    //----------------------------------------------------------------------------
    bool Display::isMultiSampling() noexcept {
        return Platform::isMultiSampling();
    }

    //----------------------------------------------------------------------------
    void Display::setCursorVisible(bool visible) noexcept {
        Platform::setCursorVisible(visible);
    }

    //----------------------------------------------------------------------------
    bool Display::isCursorVisible() noexcept {
        return Platform::isCursorVisible();
    }

}  // namespace OnePlay::Framework

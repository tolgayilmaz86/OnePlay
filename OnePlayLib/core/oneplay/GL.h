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

// Internal to the engine: the engine's .cpp files include it, and its headers do not.

#include <oneplay/Base.h>
#include <oneplay/GlTypes.h>

// OpenGL. With ONEPLAY_GLES on, CMake defines OPENGL_ES and the engine renders with OpenGL ES 3,
// which is also what WebGL 2 offers. Mesa, the Raspberry Pi and Emscripten all ship these headers
// and export the functions, so no loader is needed. Desktop OpenGL loads its functions with GLEW,
// whose header replaces GL/gl.h (which must not be included before it).
#ifdef OPENGL_ES
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

// The engine's headers keep OpenGL's names and values as the plain integers of GlTypes.h.
static_assert(std::is_same_v<GLuint, std::uint32_t>);
static_assert(std::is_same_v<GLint, std::int32_t>);
static_assert(std::is_same_v<GLenum, std::uint32_t>);
static_assert(std::is_same_v<GLsizei, std::int32_t>);
static_assert(std::is_same_v<GLubyte, std::uint8_t>);

/**
 * GL assertion that can be used for any OpenGL function call.
 *
 * This macro will assert if an error is detected when executing
 * the specified GL code. This macro will do nothing in release
 * mode and is therefore safe to use for realtime/per-frame GL
 * function calls.
 */
// ONEPLAY_NO_GL_CHECKS (the CMake option ONEPLAY_GL_CHECKS=OFF) skips the checks in debug builds
// too: glGetError after every call stalls a WebGL renderer.
#if defined(NDEBUG) || defined(ONEPLAY_NO_GL_CHECKS)
    #define GL_ASSERT(gl_code) gl_code
#else
    #define GL_ASSERT(gl_code)                    \
        do {                                      \
            gl_code;                              \
            g_glErrorCode = glGetError();         \
            assert(g_glErrorCode == GL_NO_ERROR); \
        } while (0)
#endif

/** Global variable to hold GL errors */
extern GLenum g_glErrorCode;

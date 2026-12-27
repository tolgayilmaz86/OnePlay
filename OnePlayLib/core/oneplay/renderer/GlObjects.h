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
#include <oneplay/GL.h>

#include <utility>

namespace OnePlay::Renderer {

    /**
     * Owns one OpenGL object name, such as a shader or a buffer, and deletes it when it goes out of
     * scope. It is one integer, with the deleter inlined.
     *
     * Use it for an object being built, so that every early return on an error deletes it; then
     * release() it into the engine object that keeps it:
     *
     *     UniqueShader shader(glCreateShader(GL_VERTEX_SHADER));
     *     ...
     *     if (!compiled) {
     *         Log::Error("...");
     *         return fail(ErrorCode::GpuError);  // the shader is deleted here
     *     }
     *     effect->_program = program.release();
     *
     * @tparam Deleter A stateless callable that deletes a name, e.g. ShaderDeleter.
     */
    template <typename Deleter>
    class UniqueGlName {
    public:
        /** Owns nothing. */
        UniqueGlName() noexcept = default;

        /**
         * Takes ownership of a name.
         *
         * @param name The name, or 0 for none.
         */
        explicit UniqueGlName(GLuint name) noexcept : _name(name) {}

        UniqueGlName(const UniqueGlName&) = delete;
        UniqueGlName& operator=(const UniqueGlName&) = delete;

        /** Takes the name from another owner, which is left empty. */
        UniqueGlName(UniqueGlName&& other) noexcept : _name(std::exchange(other._name, 0)) {}

        /** Deletes the name owned now, and takes the name from another owner. */
        UniqueGlName& operator=(UniqueGlName&& other) noexcept {
            if (this != &other)
                reset(std::exchange(other._name, 0));
            return *this;
        }

        /** Deletes the name, if there is one. */
        ~UniqueGlName() {
            reset();
        }

        /** Returns the name, or 0. It stays owned. */
        [[nodiscard]] GLuint get() const noexcept {
            return _name;
        }

        /** Returns true if a name is owned. */
        explicit operator bool() const noexcept {
            return _name != 0;
        }

        /** Gives up ownership and returns the name, which the caller must delete. */
        [[nodiscard]] GLuint release() noexcept {
            return std::exchange(_name, 0);
        }

        /**
         * Deletes the name owned now, and takes ownership of another.
         *
         * @param name The new name, or 0 for none.
         */
        void reset(GLuint name = 0) noexcept {
            const GLuint old = std::exchange(_name, name);
            if (old != 0)
                Deleter{}(old);
        }

    private:
        GLuint _name{0};
    };

    /** Deletes a shader object. */
    struct ShaderDeleter {
        void operator()(GLuint name) const noexcept {
            GL_ASSERT(glDeleteShader(name));
        }
    };

    /** Deletes a program object. */
    struct ProgramDeleter {
        void operator()(GLuint name) const noexcept {
            GL_ASSERT(glDeleteProgram(name));
        }
    };

    /** Deletes a buffer object. */
    struct BufferDeleter {
        void operator()(GLuint name) const noexcept {
            GL_ASSERT(glDeleteBuffers(1, &name));
        }
    };

    /** Deletes a texture object. */
    struct TextureDeleter {
        void operator()(GLuint name) const noexcept {
            GL_ASSERT(glDeleteTextures(1, &name));
        }
    };

    using UniqueShader = UniqueGlName<ShaderDeleter>;
    using UniqueProgram = UniqueGlName<ProgramDeleter>;
    using UniqueBuffer = UniqueGlName<BufferDeleter>;
    using UniqueTexture = UniqueGlName<TextureDeleter>;

}  // namespace OnePlay::Renderer

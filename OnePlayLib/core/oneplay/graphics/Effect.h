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
#include <oneplay/core/Result.h>
#include <oneplay/math/Matrix.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/renderer/Texture.h>

#include <memory>
#include <span>

namespace OnePlay::Graphics {

    class Uniform;
    class Effect;

    /** Shared pointer type for Effect. */
    using EffectPtr = std::shared_ptr<Effect>;

    /**
     * Defines an effect which can be applied during rendering.
     *
     * An effect essentially wraps an OpenGL program object, which includes the
     * vertex and fragment shader.
     *
     * In the future, this class may be extended to support additional logic that
     * typical effect systems support, such as GPU render state management,
     * techniques and passes.
     */
    class Effect : public std::enable_shared_from_this<Effect> {
    public:
        /**
         * Constructor.
         */
        Effect() = default;

        /**
         * Forgets the cached effects that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        ~Effect();

        /**
         * Creates an effect using the specified vertex and fragment shader.
         *
         * @param vshPath The path to the vertex shader file.
         * @param fshPath The path to the fragment shader file.
         * @param defines Preprocessor defines, separated by ';'. May be empty.
         *
         * @return The effect, which may be one already loaded with the same shaders and defines;
         *         or FileNotFound if a shader file cannot be read, InvalidData for a malformed
         *         #include, or GpuError if a shader does not compile or the program does not link.
         *         The details are logged.
         */
        [[nodiscard]] static Core::Result<EffectPtr> createFromFile(const std::string& vshPath,
                                                                    const std::string& fshPath,
                                                                    const std::string& defines = kEmptyString) noexcept;

        /**
         * Creates an effect from the given vertex and fragment shader source code.
         *
         * @param vshSource The vertex shader source code.
         * @param fshSource The fragment shader source code.
         * @param defines Preprocessor defines, separated by ';'. May be empty.
         *
         * @return The effect, or GpuError if a shader does not compile or the program does not
         *         link. The details are logged.
         */
        [[nodiscard]] static Core::Result<EffectPtr> createFromSource(
            const std::string& vshSource, const std::string& fshSource,
            const std::string& defines = kEmptyString) noexcept;

        /**
         * Returns the unique string identifier for the effect, which is a concatenation of
         * the shader paths it was loaded from.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Returns the vertex attribute handle for the vertex attribute with the specified name.
         *
         * @param name The name of the vertex attribute to return.
         *
         * @return The vertex attribute, or -1 if no such vertex attribute exists.
         */
        [[nodiscard]] VertexAttribute getVertexAttribute(const std::string& name) const noexcept;

        /**
         * Returns the uniform handle for the uniform with the specified name.
         *
         * @param name The name of the uniform to return.
         *
         * @return The uniform, or nullptr if no such uniform exists.
         */
        [[nodiscard]] Uniform* getUniform(std::string_view name) const noexcept;

        /**
         * Returns the specified active uniform.
         *
         * @param index The index of the uniform to return.
         *
         * @return The uniform, or nullptr if index is invalid.
         */
        [[nodiscard]] Uniform* getUniform(unsigned int index) const noexcept;

        /**
         * Returns the number of active uniforms in this effect.
         *
         * @return The number of active uniforms.
         */
        unsigned int getUniformCount() const noexcept {
            return (unsigned int)_uniforms.size();
        }

        /**
         * Sets a float uniform value.
         */
        void setValue(const Uniform& uniform, float value) noexcept;

        /**
         * Sets a float array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const float> values) noexcept;

        /**
         * Sets an integer uniform value.
         */
        void setValue(const Uniform& uniform, int value) noexcept;

        /**
         * Sets an integer array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const int> values) noexcept;

        /**
         * Sets a matrix uniform value.
         */
        void setValue(const Uniform& uniform, const Math::Matrix& value) noexcept;

        /**
         * Sets a matrix array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const Math::Matrix> values) noexcept;

        /**
         * Sets a vector uniform value.
         */
        void setValue(const Uniform& uniform, const Math::Vector2& value) noexcept;

        /**
         * Sets a vector array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const Math::Vector2> values) noexcept;

        /**
         * Sets a vector uniform value.
         */
        void setValue(const Uniform& uniform, const Math::Vector3& value) noexcept;

        /**
         * Sets a vector array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const Math::Vector3> values) noexcept;

        /**
         * Sets a vector uniform value.
         */
        void setValue(const Uniform& uniform, const Math::Vector4& value) noexcept;

        /**
         * Sets a vector array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const Math::Vector4> values) noexcept;

        /**
         * Sets a sampler uniform value.
         */
        void setValue(const Uniform& uniform, const Renderer::Texture::Sampler* sampler) noexcept;

        /**
         * Sets a sampler array uniform value.
         */
        void setValue(const Uniform& uniform, std::span<const Renderer::Texture::Sampler* const> values) noexcept;

        /**
         * Binds this effect to make it the currently active effect for the rendering system.
         */
        void bind() noexcept;

        /**
         * Returns the currently bound effect for the rendering system.
         *
         * @return The currently bound effect, or nullptr if no effect is currently bound.
         */
        [[nodiscard]] static Effect* getCurrentEffect() noexcept;

    private:
        Effect& operator=(const Effect&) = delete;

        [[nodiscard]] static Core::Result<EffectPtr> createFromSource(
            const std::string& vshPath, const std::string& vshSource, const std::string& fshPath,
            const std::string& fshSource, const std::string& defines = kEmptyString) noexcept;

        GlProgramName _program{0};
        std::string _id{};
        std::map<std::string, VertexAttribute> _vertexAttributes;
        mutable std::map<std::string, std::unique_ptr<Uniform>, std::less<>> _uniforms;
        static Uniform _emptyUniform;
    };

    /**
     * Represents a uniform variable within an effect.
     */
    class Uniform {
        friend class Effect;

    public:
        /**
         * Returns the name of this uniform.
         */
        [[nodiscard]] const std::string& getName() const noexcept;

        /**
         * Returns the OpenGL uniform type.
         */
        [[nodiscard]] GlEnum getType() const noexcept;

        /**
         * Returns the effect for this uniform.
         */
        [[nodiscard]] Effect* getEffect() const noexcept;

        /**
         * Default constructor.
         */
        Uniform() noexcept;

        /**
         * Destructor.
         */
        ~Uniform();

    private:
        Uniform(const Uniform& copy) noexcept;
        Uniform& operator=(const Uniform&) = delete;

        std::string _name;
        std::int32_t _location;
        GlEnum _type;
        unsigned int _index;
        Effect* _effect;
    };

}  // namespace OnePlay::Graphics

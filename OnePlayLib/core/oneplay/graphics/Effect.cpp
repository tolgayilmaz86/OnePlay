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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Game.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/renderer/GlObjects.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/utils/AllocationStats.h>

namespace {
    LOG_DECLARE_MODULE(Effect);
}

using namespace OnePlay::Core;
using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

[[maybe_unused]] static constexpr auto kOpenGLEsDefine = "OPENGL_ES";  // used by OpenGL ES builds only

// The shaders are written in GLSL 1.x, OpenGL 2 style. OpenGL ES 3 and WebGL 2 compile them as
// GLSL ES 3.00 with these lines in front, which map the old keywords to the new ones. The
// #version line must be the very first line, so the preludes come before the defines.
#ifdef OPENGL_ES
static constexpr auto kVertexShaderPrelude =
    "#version 300 es\n"
    "#define attribute in\n"
    "#define varying out\n"
    "#define texture2D texture\n";
static constexpr auto kFragmentShaderPrelude =
    "#version 300 es\n"
    "#define varying in\n"
    "#define texture2D texture\n"
    "#define gl_FragColor oneplay_FragColor\n"
    "out highp vec4 oneplay_FragColor;\n";
#else
static constexpr auto kVertexShaderPrelude = "";
static constexpr auto kFragmentShaderPrelude = "";
#endif

namespace OnePlay::Graphics {

    // Cache of unique effects (uses weak_ptr to allow automatic cleanup when not in use).
    static std::map<std::string, std::weak_ptr<Effect>> g_effectCache;
    static Effect* g_currentEffect = nullptr;
    static bool g_effectCacheDestroyed = false;

    // Guard to track when the static cache is destroyed during program shutdown
    struct EffectCacheGuard {
        ~EffectCacheGuard() {
            g_effectCacheDestroyed = true;
        }
    };

    static EffectCacheGuard g_effectCacheGuard;

    //----------------------------------------------------------------------------
    void Effect::purgeUnused() noexcept {
        std::erase_if(g_effectCache, [](const auto& entry) {
            return entry.second.expired();
        });
    }

    //----------------------------------------------------------------------------
    Effect::~Effect() {
        // Remove this effect from the cache (only if cache hasn't been destroyed yet).
        if (!g_effectCacheDestroyed) {
            g_effectCache.erase(_id);
        }
        // Uniforms are automatically cleaned up by unique_ptr

        if (_program) {
            // If our program object is currently bound, unbind it before we're destroyed.
            if (g_currentEffect == this) {
                GL_ASSERT(glUseProgram(0));
                g_currentEffect = nullptr;
            }

            GL_ASSERT(glDeleteProgram(_program));
            _program = 0;
        }
    }

    //----------------------------------------------------------------------------
    Result<EffectPtr> Effect::createFromFile(const std::string& vshPath, const std::string& fshPath,
                                             const std::string& defines) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame

        // Search the effect cache for an identical effect that is already loaded.
        std::string uniqueId = vshPath;
        uniqueId += ';';
        uniqueId += fshPath;
        uniqueId += ';';
        if (!defines.empty()) {
            uniqueId += defines;
        }

        const auto itr = g_effectCache.find(uniqueId);
        if (itr != g_effectCache.end()) {
            if (auto existing = itr->second.lock())
                return existing;
            // The effect was destroyed; remove the stale entry.
            g_effectCache.erase(itr);
        }

        const std::optional<std::string> vshSource = FileSystem::readAll(vshPath);
        if (!vshSource) {
            Log::Error("Failed to read vertex shader from file '{}'.", vshPath);
            return fail(ErrorCode::FileNotFound);
        }
        const std::optional<std::string> fshSource = FileSystem::readAll(fshPath);
        if (!fshSource) {
            Log::Error("Failed to read fragment shader from file '{}'.", fshPath);
            return fail(ErrorCode::FileNotFound);
        }

        Result<EffectPtr> effect = createFromSource(vshPath, *vshSource, fshPath, *fshSource, defines);
        if (!effect) {
            Log::Error("Failed to create effect from shaders '{}', '{}'.", vshPath, fshPath);
            return effect;
        }

        (*effect)->_id = uniqueId;
        g_effectCache[uniqueId] = *effect;
        return effect;
    }

    //----------------------------------------------------------------------------
    Result<EffectPtr> Effect::createFromSource(const std::string& vshSource, const std::string& fshSource,
                                               const std::string& defines) noexcept {
        return createFromSource(kEmptyString, vshSource, kEmptyString, fshSource, defines);
    }

    //----------------------------------------------------------------------------
    static void replaceDefines(const std::string& defines, std::string& out) noexcept {
        Properties* graphicsConfig = Game::getInstance()->getConfig()->getNamespace("graphics", {.byName = true});
        auto globalDefines = graphicsConfig ? graphicsConfig->getString("shaderDefines") : kEmptyString;

#ifdef OPENGL_ES
        out = kOpenGLEsDefine;
#else
        out = "";
#endif
        if (!globalDefines.empty()) {
            if (out.length() > 0)
                out += ';';
            out += globalDefines;
        }
        if (!defines.empty()) {
            if (out.length() > 0)
                out += ';';
            out += defines;
        }

        if (out.length() > 0) {
            size_t pos;
            out.insert(0, "#define ");
            while ((pos = out.find(';')) != std::string::npos) {
                out.replace(pos, 1, "\n#define ");
            }
            out += "\n";
        }
    }

    // Deeper #include nesting than this is taken to be an include cycle.
    static constexpr int kMaxIncludeDepth = 16;

    //----------------------------------------------------------------------------
    /**
     * Appends a shader's source to out, with each #include "file" replaced by the contents of that
     * file, relative to the including file's folder. Included files may include others in turn.
     */
    [[nodiscard]] static Result<void> replaceIncludes(const std::string& filepath, const std::string& source,
                                                      std::string& out, int depth = 0) noexcept {
        if (depth > kMaxIncludeDepth) {
            Log::Error("Shader '{}' nests #include more than {} deep; is there an include cycle?", filepath,
                       kMaxIncludeDepth);
            return fail(ErrorCode::InvalidData);
        }

        std::size_t position = 0;
        while (position < source.size()) {
            const std::size_t include = source.find("#include", position);
            if (include == std::string::npos) {
                out.append(source, position);
                break;
            }
            out.append(source, position, include - position);

            const std::size_t openQuote = source.find('"', include);
            if (openQuote == std::string::npos) {
                Log::Error("Shader '{}' has an #include without a leading \".", filepath);
                return fail(ErrorCode::InvalidData);
            }
            const std::size_t closeQuote = source.find('"', openQuote + 1);
            if (closeQuote == std::string::npos) {
                Log::Error("Shader '{}' has an #include without a trailing \".", filepath);
                return fail(ErrorCode::InvalidData);
            }
            position = closeQuote + 1;

            // The included path is relative to the folder of the including file.
            std::string includePath = filepath.substr(0, filepath.rfind('/') + 1);
            includePath.append(source, openQuote + 1, closeQuote - openQuote - 1);
            const std::optional<std::string> includedSource = FileSystem::readAll(includePath);
            if (!includedSource) {
                Log::Error("Shader '{}' includes '{}', which cannot be read.", filepath, includePath);
                return fail(ErrorCode::FileNotFound);
            }
            if (Result<void> included = replaceIncludes(includePath, *includedSource, out, depth + 1); !included)
                return included;
        }
        return {};
    }

    //----------------------------------------------------------------------------
    static void writeShaderToErrorFile(const std::string& filePath, const std::string& source) noexcept {
        std::string path = filePath;
        path += ".err";
        std::unique_ptr<Stream> stream(FileSystem::open(path, FileSystem::WRITE));
        if (stream.get() != nullptr && stream->canWrite()) {
            std::ignore = stream->write(source.c_str(), 1, source.length());
        }
    }

    //----------------------------------------------------------------------------
    /** Returns a shader's info log: the compiler's messages. */
    [[nodiscard]] static std::string getShaderInfoLog(GLuint shader) noexcept {
        GLint length = 0;
        GL_ASSERT(glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length));
        if (length <= 0)
            return {};
        std::string log(static_cast<std::size_t>(length), '\0');
        GL_ASSERT(glGetShaderInfoLog(shader, length, nullptr, log.data()));
        log.resize(std::strlen(log.c_str()));
        return log;
    }

    //----------------------------------------------------------------------------
    /** Returns a program's info log: the linker's messages. */
    [[nodiscard]] static std::string getProgramInfoLog(GLuint program) noexcept {
        GLint length = 0;
        GL_ASSERT(glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length));
        if (length <= 0)
            return {};
        std::string log(static_cast<std::size_t>(length), '\0');
        GL_ASSERT(glGetProgramInfoLog(program, length, nullptr, log.data()));
        log.resize(std::strlen(log.c_str()));
        return log;
    }

    //----------------------------------------------------------------------------
    /**
     * Compiles one shader: its header (prelude and defines), then its source. The source is read
     * from path, with its #includes expanded, or is the given source when path is empty.
     */
    [[nodiscard]] static Result<UniqueShader> compileShader(GLenum type, const std::string& header,
                                                            const std::string& path,
                                                            const std::string& source) noexcept {
        std::string expanded;
        if (!path.empty()) {
            if (Result<void> included = replaceIncludes(path, source, expanded); !included)
                return fail(included.error());
            if (!source.empty())
                expanded += "\n";
        }
        const std::string& body = path.empty() ? source : expanded;

        const GLchar* sources[] = {header.c_str(), "\n", body.c_str()};
        GLuint name = 0;
        GL_ASSERT(name = glCreateShader(type));
        UniqueShader shader(name);
        GL_ASSERT(glShaderSource(shader.get(), 3, sources, nullptr));
        GL_ASSERT(glCompileShader(shader.get()));

        GLint success = GL_FALSE;
        GL_ASSERT(glGetShaderiv(shader.get(), GL_COMPILE_STATUS, &success));
        if (success != GL_TRUE) {
            // Write out the expanded shader, so the line numbers in the error can be looked up.
            if (!path.empty())
                writeShaderToErrorFile(path, body);
            Log::Error("Compile failed for {} shader '{}': {}", type == GL_VERTEX_SHADER ? "vertex" : "fragment",
                       path.empty() ? source : path, getShaderInfoLog(shader.get()));
            return fail(ErrorCode::GpuError);
        }
        return shader;
    }

    //----------------------------------------------------------------------------
    Result<EffectPtr> Effect::createFromSource(const std::string& vshPath, const std::string& vshSource,
                                               const std::string& fshPath, const std::string& fshSource,
                                               const std::string& defines) noexcept {
        // Replace all comma separated definitions with #define prefix and \n suffix
        std::string definesStr = "";
        replaceDefines(defines, definesStr);

        const Result<UniqueShader> vertexShader =
            compileShader(GL_VERTEX_SHADER, kVertexShaderPrelude + definesStr, vshPath, vshSource);
        if (!vertexShader)
            return fail(vertexShader.error());
        const Result<UniqueShader> fragmentShader =
            compileShader(GL_FRAGMENT_SHADER, kFragmentShaderPrelude + definesStr, fshPath, fshSource);
        if (!fragmentShader)
            return fail(fragmentShader.error());

        // The shaders are deleted when this function returns; the program keeps what it needs.
        GLuint programName = 0;
        GL_ASSERT(programName = glCreateProgram());
        UniqueProgram program(programName);
        GL_ASSERT(glAttachShader(program.get(), vertexShader->get()));
        GL_ASSERT(glAttachShader(program.get(), fragmentShader->get()));
        GL_ASSERT(glLinkProgram(program.get()));

        GLint success = GL_FALSE;
        GL_ASSERT(glGetProgramiv(program.get(), GL_LINK_STATUS, &success));
        if (success != GL_TRUE) {
            Log::Error("Linking program failed ({}, {}): {}", vshPath.empty() ? "source" : vshPath,
                       fshPath.empty() ? "source" : fshPath, getProgramInfoLog(program.get()));
            return fail(ErrorCode::GpuError);
        }

        auto effect = std::make_shared<Effect>();
        effect->_program = program.release();
        const GLuint linked = effect->_program;
        GLint length = 0;

        // Query and store vertex attribute meta-data from the program.
        GLint activeAttributes;
        GL_ASSERT(glGetProgramiv(linked, GL_ACTIVE_ATTRIBUTES, &activeAttributes));
        if (activeAttributes > 0) {
            GL_ASSERT(glGetProgramiv(linked, GL_ACTIVE_ATTRIBUTE_MAX_LENGTH, &length));
            if (length > 0) {
                auto attribName = std::make_unique<GLchar[]>(length + 1);
                GLint attribSize;
                GLenum attribType;
                GLint attribLocation;
                for (GLint i = 0; i < activeAttributes; ++i) {
                    // Query attribute info.
                    GL_ASSERT(
                        glGetActiveAttrib(linked, i, length, nullptr, &attribSize, &attribType, attribName.get()));
                    attribName[length] = '\0';

                    // Query the pre-assigned attribute location.
                    GL_ASSERT(attribLocation = glGetAttribLocation(linked, attribName.get()));

                    // Assign the vertex attribute mapping for the effect.
                    effect->_vertexAttributes[attribName.get()] = attribLocation;
                }
            }
        }

        // Query and store uniforms from the program.
        GLint activeUniforms;
        GL_ASSERT(glGetProgramiv(linked, GL_ACTIVE_UNIFORMS, &activeUniforms));
        if (activeUniforms > 0) {
            GL_ASSERT(glGetProgramiv(linked, GL_ACTIVE_UNIFORM_MAX_LENGTH, &length));
            if (length > 0) {
                auto uniformName = std::make_unique<GLchar[]>(length + 1);
                GLint uniformSize;
                GLenum uniformType;
                GLint uniformLocation;
                unsigned int samplerIndex = 0;
                for (GLint i = 0; i < activeUniforms; ++i) {
                    // Query uniform info.
                    GL_ASSERT(
                        glGetActiveUniform(linked, i, length, nullptr, &uniformSize, &uniformType, uniformName.get()));
                    uniformName[length] = '\0';  // null terminate
                    if (length > 3) {
                        // If this is an array uniform, strip array indexers off it since GL does not
                        // seem to be consistent across different drivers/implementations in how it
                        // returns array uniforms. On some systems it will return "u_matrixArray", while
                        // on others it will return "u_matrixArray[0]".
                        char* c = strrchr(uniformName.get(), '[');
                        if (c) {
                            *c = '\0';
                        }
                    }

                    // Query the pre-assigned uniform location.
                    GL_ASSERT(uniformLocation = glGetUniformLocation(linked, uniformName.get()));

                    auto uniform = std::make_unique<Uniform>();
                    uniform->_effect = effect.get();
                    uniform->_name = uniformName.get();
                    uniform->_location = uniformLocation;
                    uniform->_type = uniformType;
                    if (uniformType == GL_SAMPLER_2D || uniformType == GL_SAMPLER_CUBE) {
                        uniform->_index = samplerIndex;
                        samplerIndex += uniformSize;
                    } else {
                        uniform->_index = 0;
                    }

                    effect->_uniforms[uniformName.get()] = std::move(uniform);
                }
            }
        }

        return effect;
    }

    //----------------------------------------------------------------------------
    VertexAttribute Effect::getVertexAttribute(const std::string& name) const noexcept {
        std::map<std::string, VertexAttribute>::const_iterator itr = _vertexAttributes.find(name);
        return (itr == _vertexAttributes.end() ? -1 : itr->second);
    }

    //----------------------------------------------------------------------------
    Uniform* Effect::getUniform(std::string_view name) const noexcept {
        auto itr = _uniforms.find(name);

        if (itr != _uniforms.end()) {
            return itr->second.get();
        }

        // Not seen before: an element of an array uniform, such as "u_lights[2]". GL needs a C string.
        const std::string uniformName(name);
        GLint uniformLocation;
        GL_ASSERT(uniformLocation = glGetUniformLocation(_program, uniformName.c_str()));
        if (uniformLocation > -1) {
            auto parentname = std::make_unique<char[]>(uniformName.length() + 1);
            strcpy(parentname.get(), uniformName.c_str());
            if (strtok(parentname.get(), "[") != nullptr) {
                auto parentItr = _uniforms.find(parentname.get());
                if (parentItr != _uniforms.end()) {
                    Uniform* puniform = parentItr->second.get();

                    auto uniform = std::make_unique<Uniform>();
                    uniform->_effect = const_cast<Effect*>(this);
                    uniform->_name = uniformName;
                    uniform->_location = uniformLocation;
                    uniform->_index = 0;
                    uniform->_type = puniform->getType();
                    Uniform* result = uniform.get();
                    _uniforms[uniformName] = std::move(uniform);

                    return result;
                }
            }
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    Uniform* Effect::getUniform(unsigned int index) const noexcept {
        auto itr = std::next(_uniforms.begin(), index);
        return itr->second.get();
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, float value) noexcept {
        GL_ASSERT(glUniform1f(uniform._location, value));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const float> values) noexcept {
        GL_ASSERT(glUniform1fv(uniform._location, static_cast<GLsizei>(values.size()), values.data()));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, int value) noexcept {
        GL_ASSERT(glUniform1i(uniform._location, value));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const int> values) noexcept {
        GL_ASSERT(glUniform1iv(uniform._location, static_cast<GLsizei>(values.size()), values.data()));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, const Matrix& value) noexcept {
        GL_ASSERT(glUniformMatrix4fv(uniform._location, 1, GL_FALSE, value.m));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const Matrix> values) noexcept {
        GL_ASSERT(glUniformMatrix4fv(uniform._location, static_cast<GLsizei>(values.size()), GL_FALSE,
                                     reinterpret_cast<const GLfloat*>(values.data())));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, const Vector2& value) noexcept {
        GL_ASSERT(glUniform2f(uniform._location, value.x, value.y));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const Vector2> values) noexcept {
        GL_ASSERT(glUniform2fv(uniform._location, static_cast<GLsizei>(values.size()),
                               reinterpret_cast<const GLfloat*>(values.data())));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, const Vector3& value) noexcept {
        GL_ASSERT(glUniform3f(uniform._location, value.x, value.y, value.z));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const Vector3> values) noexcept {
        GL_ASSERT(glUniform3fv(uniform._location, static_cast<GLsizei>(values.size()),
                               reinterpret_cast<const GLfloat*>(values.data())));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, const Vector4& value) noexcept {
        GL_ASSERT(glUniform4f(uniform._location, value.x, value.y, value.z, value.w));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const Vector4> values) noexcept {
        GL_ASSERT(glUniform4fv(uniform._location, static_cast<GLsizei>(values.size()),
                               reinterpret_cast<const GLfloat*>(values.data())));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, const Texture::Sampler* sampler) noexcept {
        assert(uniform._type == GL_SAMPLER_2D || uniform._type == GL_SAMPLER_CUBE);
        assert(sampler);
        assert((sampler->getTexture()->getType() == Texture::TEXTURE_2D && uniform._type == GL_SAMPLER_2D) ||
               (sampler->getTexture()->getType() == Texture::TEXTURE_CUBE && uniform._type == GL_SAMPLER_CUBE));

        GL_ASSERT(glActiveTexture(GL_TEXTURE0 + uniform._index));
        const_cast<Texture::Sampler*>(sampler)->bind();
        GL_ASSERT(glUniform1i(uniform._location, uniform._index));
    }

    //----------------------------------------------------------------------------
    void Effect::setValue(const Uniform& uniform, std::span<const Texture::Sampler* const> values) noexcept {
        assert(uniform._type == GL_SAMPLER_2D || uniform._type == GL_SAMPLER_CUBE);

        GLint units[32];
        assert(values.size() <= std::size(units));
        for (size_t i = 0; i < values.size(); ++i) {
            Texture::Sampler* sampler = const_cast<Texture::Sampler*>(values[i]);
            assert((sampler->getTexture()->getType() == Texture::TEXTURE_2D && uniform._type == GL_SAMPLER_2D) ||
                   (sampler->getTexture()->getType() == Texture::TEXTURE_CUBE && uniform._type == GL_SAMPLER_CUBE));
            GL_ASSERT(glActiveTexture(GL_TEXTURE0 + uniform._index + i));
            sampler->bind();
            units[i] = uniform._index + i;
        }

        GL_ASSERT(glUniform1iv(uniform._location, static_cast<GLsizei>(values.size()), units));
    }

    //----------------------------------------------------------------------------
    void Effect::bind() noexcept {
        GL_ASSERT(glUseProgram(_program));
        g_currentEffect = this;
    }

    //----------------------------------------------------------------------------
    Effect* Effect::getCurrentEffect() noexcept {
        return g_currentEffect;
    }

    //----------------------------------------------------------------------------
    Uniform::Uniform() noexcept : _location(-1), _type(0), _index(0), _effect(nullptr) {}

    //----------------------------------------------------------------------------
    Uniform::~Uniform() {}

    //----------------------------------------------------------------------------
    Effect* Uniform::getEffect() const noexcept {
        return _effect;
    }

    //----------------------------------------------------------------------------
    const std::string& Uniform::getName() const noexcept {
        return _name;
    }

    //----------------------------------------------------------------------------
    GLenum Uniform::getType() const noexcept {
        return _type;
    }

}  // namespace OnePlay::Graphics

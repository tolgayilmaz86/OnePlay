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
#include <oneplay/core/Result.h>
#include <oneplay/renderer/RenderState.h>
#include <oneplay/renderer/Technique.h>
#include <oneplay/scenes/Properties.h>

#include <memory>

namespace OnePlay::Graphics {
    class Model;
}  // namespace OnePlay::Graphics

namespace OnePlay::Scenes {
    class Node;
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Renderer {

    class Material;
    class Technique;

    /** Shared pointer type for Material. */
    using MaterialPtr = std::shared_ptr<Material>;

    /** Shared pointer type for Technique. */
    using TechniquePtr = std::shared_ptr<Technique>;

    /**
     * Defines a material for an object to be rendered.
     *
     * This class encapsulates a set of rendering techniques that can be used to render an
     * object. This class facilitates loading of techniques using specified shaders or
     * material files (.material). When multiple techniques are loaded using a material file,
     * the current technique for an object can be set at runtime.
     */
    class Material : public RenderState {
        friend class Technique;
        friend class Pass;
        friend class RenderState;
        friend class Scenes::Node;
        friend class Graphics::Model;

    public:
        /**
         * Pass creation callback function definition.
         */
        typedef std::string (*PassCallback)(Pass*, void*);

        /**
         * Creates a material using the data from the Properties object defined at the specified URL,
         * where the URL is of the format "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>"
         * (and "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param url The URL pointing to the Properties object defining the material.
         *
         * @return The material; or the error Properties::create returned for the URL, InvalidData
         *         if it holds no 'material' namespace, or the error of a shader that does not load
         *         or compile. The details are logged.
         */
        [[nodiscard]] static Core::Result<MaterialPtr> create(const std::string& url) noexcept;

        /**
         * Creates a material from a Properties file.
         *
         * This overloaded method allows you to pass a function pointer to be called back for each
         * pass that is loaded for the material. The passed in callback receives a pointer to each
         * Pass being created and returns a string of optional defines to append to the shaders
         * being compiled for each Pass. The function is called during Pass creation, prior to
         * compiling the shaders for that Pass. MaterialParameters can be safely modified in this
         * callback even though the shader is not yet compiled.
         *
         * @param url The URL pointing to the Properties object defining the material.
         * @param callback Function pointer to be called during Pass creation.
         * @param cookie Optional custom parameter to be passed to the callback function.
         *
         * @return The material, or why it could not be created; see create(url).
         */
        [[nodiscard]] static Core::Result<MaterialPtr> create(const std::string& url, PassCallback callback,
                                                              void* cookie = nullptr) noexcept;

        /**
         * Creates a material from the specified properties object.
         *
         * @param materialProperties The properties object defining the
         *      material (must have namespace equal to 'material').
         * @return The material; or InvalidData if the properties are not a material, or the
         *         error of a shader that does not load or compile. The details are logged.
         */
        [[nodiscard]] static Core::Result<MaterialPtr> create(Scenes::Properties* materialProperties) noexcept;

        /**
         * Creates a material from the specified effect.
         *
         * The returned material has a single technique and a single pass for the
         * given effect.
         *
         * @param effect Effect for the new material.
         *
         * @return A new Material.
         */
        [[nodiscard]] static MaterialPtr create(Graphics::Effect* effect) noexcept;

        /**
         * Creates a material using the specified vertex and fragment shader.
         *
         * The returned material has a single technique and a single pass for the
         * given effect.
         *
         * @param vshPath Path to the vertex shader file.
         * @param fshPath Path to the fragment shader file.
         * @param defines Preprocessor defines, separated by ';'.
         *
         * @return The material, or the error of a shader that does not load or compile (see
         *         Effect::createFromFile). The details are logged.
         */
        [[nodiscard]] static Core::Result<MaterialPtr> create(const std::string& vshPath, const std::string& fshPath,
                                                              const std::string& defines = kEmptyString) noexcept;

        /**
         * Constructor.
         *
         * @param key Only Material's own factories can make it.
         */
        explicit Material(Core::FactoryKey<Material> /*key*/) noexcept {}

        /**
         * Destructor.
         */
        ~Material() override;

        /**
         * Returns the number of techniques in the material.
         *
         * @return The technique count.
         */
        unsigned int getTechniqueCount() const noexcept {
            return (unsigned int)_techniques.size();
        }

        /**
         * Returns the technique at the specified index in this material.
         *
         * @param index The index of the technique to return.
         *
         * @return The specified technique.
         */
        [[nodiscard]] Technique* getTechniqueByIndex(unsigned int index) const noexcept;

        /**
         * Returns the technique with the specified ID in this material.
         *
         * @param id The ID of the technique to return.
         *
         * @return The specified technique.
         */
        Technique* getTechnique(std::string_view id) const noexcept;

        /**
         * Returns this material's current technique.
         *
         * @return The current technique.
         */
        Technique* getTechnique() const noexcept {
            return _currentTechnique;
        }

        /**
         * Sets the current material technique.
         *
         * @param id ID of the technique to set.
         */
        void setTechnique(std::string_view id) noexcept;

        /**
         * @see RenderState::setNodeBinding
         */
        void setNodeBinding(Scenes::Node* node) noexcept override;

        /**
         * Clones this material.
         *
         * @param context The clone context.
         *
         * @return The newly created material.
         */
        [[nodiscard]] MaterialPtr clone(Scenes::NodeCloneContext& context) const noexcept;

    private:
        /**
         * Constructor.
         */
        Material(const Material& m) noexcept;

        /**
         * Creates a new material with optional pass callback function.
         */
        [[nodiscard]] static Core::Result<MaterialPtr> create(Scenes::Properties* materialProperties,
                                                              PassCallback callback, void* cookie) noexcept;

        /**
         * Loads a technique from the given properties object into the specified material.
         */
        [[nodiscard]] static Core::Result<void> loadTechnique(Material* material,
                                                              Scenes::Properties* techniqueProperties,
                                                              PassCallback callback, void* cookie) noexcept;

        /**
         * Load a pass from the given properties object into the specified technique.
         */
        [[nodiscard]] static Core::Result<void> loadPass(Technique* technique, Scenes::Properties* passProperites,
                                                         PassCallback callback, void* cookie) noexcept;

        /**
         * Loads render state from the specified properties object.
         */
        static void loadRenderState(RenderState* renderState, Scenes::Properties* properties) noexcept;

        Technique* _currentTechnique{nullptr};
        std::vector<TechniquePtr> _techniques{};
    };

}  // namespace OnePlay::Renderer

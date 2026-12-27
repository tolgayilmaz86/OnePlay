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
#include <oneplay/graphics/Effect.h>
#include <oneplay/renderer/RenderState.h>
#include <oneplay/renderer/VertexAttributeBinding.h>

#include <memory>

namespace OnePlay::Scenes {
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Renderer {

    class Technique;
    class Pass;

    /**
     * Defines a pass for an object to be rendered.
     *
     * This class encapsulates the parameters and logic required to apply a shader
     * to an object to be rendered. This includes specifying both a vertex and fragment
     * shader, as well as any uniforms and vertex attributes to be applied to these.
     */
    class Pass : public RenderState {
        friend class Technique;
        friend class Material;
        friend class RenderState;

    public:
        /**
         * Constructor.
         *
         * @param key Only Pass's own factories can make it.
         */
        Pass(Core::FactoryKey<Pass> key, const std::string& id, Technique* technique) noexcept;

        /**
         * Destructor.
         */
        ~Pass() override = default;

        /**
         * Returns the Id of this pass.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Returns the effect for this Pass.
         */
        Graphics::Effect* getEffect() const noexcept {
            return _effect.get();
        }

        /**
         * Sets a vertex attribute binding for this pass.
         *
         * When a mesh binding is set, the VertexAttributeBinding will be automatically
         * bound when the bind() method is called for the pass.
         *
         * @param binding The VertexAttributeBinding to set (or nullptr to remove an existing binding).
         */
        void setVertexAttributeBinding(VertexAttributeBindingPtr binding) noexcept;

        /**
         * Sets a vertex attribute binding for this pass.
         *
         * @return The vertex attribute binding for this pass.
         */
        VertexAttributeBinding* getVertexAttributeBinding() const noexcept {
            return _vaBinding.get();
        }

        /**
         * Binds the render state for this pass.
         *
         * This method should be called before executing any drawing code that should
         * use this pass. When drawing code is complete, the unbind() method should be called.
         */
        void bind() noexcept;

        /**
         * Unbinds the render state for this pass.
         *
         * This method should always be called when rendering for a pass is complete, to
         * restore the render state to the state it was in previous to calling bind().
         */
        void unbind() noexcept;

    private:
        /**
         * Hidden copy constructor.
         */
        Pass(const Pass& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Pass& operator=(const Pass&) = delete;

        /**
         * Creates a new Pass (factory method for internal use).
         */
        [[nodiscard]] static std::shared_ptr<Pass> create(const std::string& id, Technique* technique) noexcept;

        /**
         * Creates a new pass for the given shaders.
         */
        [[nodiscard]] Core::Result<void> initialize(const std::string& vshPath, const std::string& fshPath,
                                                    const std::string& defines) noexcept;

        /**
         * Clones the Pass and assigns it the given Technique.
         *
         * @param technique The technique to assign to the new Pass.
         * @param context The clone context.
         *
         * @return The newly created Pass.
         */
        [[nodiscard]] std::shared_ptr<Pass> clone(Technique* technique,
                                                  Scenes::NodeCloneContext& context) const noexcept;

        std::string _id{};
        Technique* _technique{nullptr};
        Graphics::EffectPtr _effect;
        VertexAttributeBindingPtr _vaBinding;
    };

}  // namespace OnePlay::Renderer

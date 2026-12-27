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
#include <oneplay/renderer/RenderState.h>

#include <memory>

namespace OnePlay::Scenes {
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Renderer {
    class Pass;
    class Material;
    class Technique;

    /** Shared pointer type for Pass. */
    using PassPtr = std::shared_ptr<Pass>;

    /**
     * Defines a technique for how an object to be rendered.
     *
     * You should use techniques to support different sets of
     * shader + definitions that will be all loaded when a material
     * is loaded. You can then change the rendering technique at
     * runtime without having to first load the shaders.
     *
     * A technique has one or more passes for supporting multi pass rendering.
     */
    class Technique : public RenderState {
        friend class Material;
        friend class Pass;
        friend class RenderState;

    public:
        /**
         * Constructor.
         *
         * @param key Only Technique's own factories can make it.
         */
        Technique(Core::FactoryKey<Technique> key, const std::string& id, Material* material) noexcept;

        /**
         * Destructor.
         */
        ~Technique() override;

        /**
         * Gets the id of this technique.
         *
         * @return The Id of this technique.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Gets the number of passes in this technique.
         *
         * @return The number of passes in this technique.
         */
        unsigned int getPassCount() const noexcept {
            return (unsigned int)_passes.size();
        }

        /**
         * Gets the pass at the specified index.
         *
         * @return The pass at the specified index.
         */
        [[nodiscard]] Pass* getPassByIndex(unsigned int index) const noexcept;

        /**
         * Gets the pass with the specified id.
         *
         * @return The pass at the specified id.
         */
        [[nodiscard]] Pass* getPass(std::string_view id) const noexcept;

        /**
         * @see RenderState::setNodeBinding
         */
        void setNodeBinding(Scenes::Node* node) noexcept override;

    private:
        /**
         * Hidden copy constructor.
         */
        Technique(const Technique&) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Technique& operator=(const Technique&) = delete;

        /**
         * Creates a new Technique (factory method for internal use).
         */
        [[nodiscard]] static std::shared_ptr<Technique> create(const std::string& id, Material* material) noexcept;

        /**
         * Clones this technique.
         */
        [[nodiscard]] std::shared_ptr<Technique> clone(Material* material,
                                                       Scenes::NodeCloneContext& context) const noexcept;

        std::string _id;
        Material* _material;
        std::vector<PassPtr> _passes{};
    };

}  // namespace OnePlay::Renderer

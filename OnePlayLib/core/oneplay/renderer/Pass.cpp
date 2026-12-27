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
#include <oneplay/renderer/Material.h>
#include <oneplay/renderer/Pass.h>
#include <oneplay/renderer/Technique.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(Pass);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Scenes;

namespace OnePlay::Renderer {

    //----------------------------------------------------------------------------
    Pass::Pass(Core::FactoryKey<Pass> /*key*/, const std::string& id, Technique* technique) noexcept
        : _id(id)
        , _technique(technique) {
        RenderState::_parent = _technique;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Pass> Pass::create(const std::string& id, Technique* technique) noexcept {
        return std::make_shared<Pass>(Core::FactoryKey<Pass>{}, id, technique);
    }

    //----------------------------------------------------------------------------
    Core::Result<void> Pass::initialize(const std::string& vshPath, const std::string& fshPath,
                                        const std::string& defines) noexcept {
        _effect.reset();
        _vaBinding.reset();

        // Attempt to create/load the effect.
        Core::Result<EffectPtr> effect = Effect::createFromFile(vshPath, fshPath, defines);
        if (!effect) {
            Log::Warning("Failed to create effect for pass. vertexShader = {}, fragmentShader = {}, defines = {}",
                         vshPath, fshPath, defines);
            return Core::fail(effect.error());
        }

        _effect = *std::move(effect);
        return {};
    }

    //----------------------------------------------------------------------------
    void Pass::setVertexAttributeBinding(VertexAttributeBindingPtr binding) noexcept {
        _vaBinding = binding;
    }

    //----------------------------------------------------------------------------
    void Pass::bind() noexcept {
        assert(_effect);

        // Bind our effect.
        _effect->bind();

        // Bind our render state
        RenderState::bind(this);

        // If we have a vertex attribute binding, bind it
        if (_vaBinding) {
            _vaBinding->bind();
        }
    }

    //----------------------------------------------------------------------------
    void Pass::unbind() noexcept {
        // If we have a vertex attribute binding, unbind it
        if (_vaBinding) {
            _vaBinding->unbind();
        }
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Pass> Pass::clone(Technique* technique, NodeCloneContext& context) const noexcept {
        assert(_effect);

        auto pass = Pass::create(getId(), technique);
        pass->_effect = _effect;  // shared_ptr copy increments ref count automatically

        RenderState::cloneInto(pass.get(), context);
        pass->_parent = technique;
        return pass;
    }

}  // namespace OnePlay::Renderer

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

using namespace OnePlay::Scenes;

namespace OnePlay::Renderer {

    //----------------------------------------------------------------------------
    Technique::Technique(Core::FactoryKey<Technique> /*key*/, const std::string& id, Material* material) noexcept
        : _id(id)
        , _material(material) {
        RenderState::_parent = material;
    }

    //----------------------------------------------------------------------------
    Technique::~Technique() {
        // shared_ptr handles cleanup automatically
        _passes.clear();
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Technique> Technique::create(const std::string& id, Material* material) noexcept {
        return std::make_shared<Technique>(Core::FactoryKey<Technique>{}, id, material);
    }

    //----------------------------------------------------------------------------
    Pass* Technique::getPassByIndex(unsigned int index) const noexcept {
        assert(index < _passes.size());
        return _passes[index].get();
    }

    //----------------------------------------------------------------------------
    Pass* Technique::getPass(std::string_view id) const noexcept {
        for (size_t i = 0, count = _passes.size(); i < count; ++i) {
            Pass* pass = _passes[i].get();
            assert(pass);
            if (pass->getId() == id) {
                return pass;
            }
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    void Technique::setNodeBinding(Node* node) noexcept {
        RenderState::setNodeBinding(node);

        for (size_t i = 0, count = _passes.size(); i < count; ++i) {
            _passes[i]->setNodeBinding(node);
        }
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Technique> Technique::clone(Material* material, NodeCloneContext& context) const noexcept {
        auto technique = Technique::create(getId(), material);
        for (const auto& pass : _passes) {
            assert(pass);
            technique->_passes.emplace_back(pass->clone(technique.get(), context));
        }

        RenderState::cloneInto(technique.get(), context);
        technique->_parent = material;
        return technique;
    }

}  // namespace OnePlay::Renderer

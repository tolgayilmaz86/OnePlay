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
#include <oneplay/graphics/MeshSkin.h>
#include <oneplay/graphics/Model.h>
#include <oneplay/scenes/Joint.h>

using namespace OnePlay::Graphics;
using namespace OnePlay::Math;

namespace OnePlay::Scenes {

    //----------------------------------------------------------------------------
    Joint::Joint(Core::FactoryKey<Joint> /*key*/, const std::string& id) noexcept : Node(id) {}

    //----------------------------------------------------------------------------
    JointPtr Joint::create(const std::string& id) noexcept {
        return std::make_shared<Joint>(Core::FactoryKey<Joint>{}, id);
    }

    //----------------------------------------------------------------------------
    NodePtr Joint::cloneSingleNode(NodeCloneContext& context) const noexcept {
        JointPtr copy = Joint::create(getId());
        assert(copy);
        context.registerClonedNode(this, copy);
        copy->_bindPose = _bindPose;
        Node::cloneInto(copy.get(), context);
        return copy;
    }

    //----------------------------------------------------------------------------
    Scene* Joint::getScene() const noexcept {
        // Overrides Node::getScene() to search the node our skins.
        for (const MeshSkin* skin : _skins) {
            Model* model = skin->getModel();
            if (model) {
                Node* node = model->getNode();
                if (node) {
                    Scene* scene = node->getScene();
                    if (scene)
                        return scene;
                }
            }
        }

        return Node::getScene();
    }

    //----------------------------------------------------------------------------
    void Joint::transformChanged() noexcept {
        _jointMatrixDirty = true;
        Node::transformChanged();  // last: a listener may release the joint
    }

    //----------------------------------------------------------------------------
    void Joint::updateJointMatrix(const Matrix& bindShape, std::span<Vector4, 3> matrixPalette) noexcept {
        // Note: If more than one MeshSkin influences this Joint, we need to skip
        // the _jointMatrixDirty optimization since updateJointMatrix() may be
        // called multiple times a frame with different bindShape matrices (and
        // different matrixPallete pointers).
        if (_skins.size() > 1 || _jointMatrixDirty) {
            _jointMatrixDirty = false;

            static Matrix t;
            Matrix::multiply(Node::getWorldMatrix(), getInverseBindPose(), &t);
            Matrix::multiply(t, bindShape, &t);

            matrixPalette[0].set(t.m[0], t.m[4], t.m[8], t.m[12]);
            matrixPalette[1].set(t.m[1], t.m[5], t.m[9], t.m[13]);
            matrixPalette[2].set(t.m[2], t.m[6], t.m[10], t.m[14]);
        }
    }

    //----------------------------------------------------------------------------
    void Joint::setInverseBindPose(const Matrix& m) noexcept {
        _bindPose = m;
        _jointMatrixDirty = true;
    }

    //----------------------------------------------------------------------------
    void Joint::addSkin(MeshSkin* skin) noexcept {
        assert(skin);
        _skins.push_back(skin);
    }

    //----------------------------------------------------------------------------
    void Joint::removeSkin(MeshSkin* skin) noexcept {
        const auto itr = std::ranges::find(_skins, skin);
        if (itr != _skins.end())
            _skins.erase(itr);
    }

}  // namespace OnePlay::Scenes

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
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Graphics {

    // The number of rows in each palette matrix.
    static constexpr size_t kPaletteRows = 3;

    //----------------------------------------------------------------------------
    MeshSkin::~MeshSkin() {
        clearJoints();
        // _matrixPalette is automatically cleaned up by unique_ptr
    }

    //----------------------------------------------------------------------------
    Joint* MeshSkin::getJoint(unsigned int index) const noexcept {
        assert(index < _joints.size());
        return _joints[index].get();
    }

    //----------------------------------------------------------------------------
    Joint* MeshSkin::getJoint(const std::string& id) const noexcept {
        for (size_t i = 0, count = _joints.size(); i < count; ++i) {
            Joint* j = _joints[i].get();
            if (j && j->getId() != kEmptyString && j->getId() == id) {
                return j;
            }
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<MeshSkin> MeshSkin::clone(NodeCloneContext& context) const noexcept {
        auto skin = std::make_unique<MeshSkin>(Core::FactoryKey<MeshSkin, Scenes::Bundle>{});
        skin->_bindShape = _bindShape;
        if (_rootNode && _rootJoint) {
            const unsigned int jointCount = getJointCount();
            skin->setJointCount(jointCount);

            assert(!skin->_rootNode);

            // Check if the root node has already been cloned.
            if (NodePtr rootNode = context.findClonedNode(_rootNode.get())) {
                skin->_rootNode = rootNode;
            } else {
                skin->_rootNode = _rootNode->cloneRecursive(context);
            }

            Node* node = nullptr;
            if (skin->_rootNode->getId() == _rootJoint->getId()) {
                node = skin->_rootNode.get();
            } else {
                node = skin->_rootNode->findNode(_rootJoint->getId());
            }
            assert(node);
            skin->_rootJoint = static_cast<Joint*>(node);
            for (size_t i = 0; i < jointCount; ++i) {
                Joint* oldJoint = getJoint(i);
                assert(oldJoint);

                Joint* newJoint = static_cast<Joint*>(skin->_rootNode->findNode(oldJoint->getId()));
                if (!newJoint) {
                    if (skin->_rootJoint->getId() == oldJoint->getId())
                        newJoint = static_cast<Joint*>(skin->_rootJoint);
                }
                assert(newJoint);
                // Find the JointPtr from the clone context or create one
                NodePtr nodePtr = context.findClonedNode(oldJoint);
                JointPtr jointPtr = jointCast(nodePtr);
                if (!jointPtr && newJoint) {
                    // If not in context, we need to find it from the root node's hierarchy
                    // The joint should already be part of the cloned hierarchy
                    // Just use a weak reference pattern here
                    jointPtr = jointCast(skin->_rootNode);
                    if (jointPtr.get() != newJoint) {
                        // Search in children - for now just store raw and handle later
                        // This is a complex case - the joint is part of the hierarchy
                        // We'll create a temporary shared_ptr that shares ownership with _rootNode
                    }
                }
                skin->setJoint(jointCast(nodePtr), i);
            }
        }
        return skin;
    }

    //----------------------------------------------------------------------------
    void MeshSkin::setJointCount(unsigned int jointCount) noexcept {
        // Erase the joints vector and release all joints.
        clearJoints();

        // Resize the joints vector and initialize to nullptr.
        _joints.resize(jointCount);

        // Rebuild the matrix palette. Each matrix is 3 rows of Vector4.
        _matrixPalette.reset();

        if (jointCount > 0) {
            _matrixPalette = std::make_unique<Vector4[]>(jointCount * kPaletteRows);
            for (size_t i = 0; i < jointCount * kPaletteRows; i += kPaletteRows) {
                _matrixPalette[i + 0].set(1.0f, 0.0f, 0.0f, 0.0f);
                _matrixPalette[i + 1].set(0.0f, 1.0f, 0.0f, 0.0f);
                _matrixPalette[i + 2].set(0.0f, 0.0f, 1.0f, 0.0f);
            }
        }
    }

    //----------------------------------------------------------------------------
    void MeshSkin::setJoint(const JointPtr& joint, unsigned int index) noexcept {
        assert(index < _joints.size());

        if (_joints[index]) {
            _joints[index]->removeSkin(this);
        }

        _joints[index] = joint;

        if (joint) {
            joint->addSkin(this);
        }
    }

    //----------------------------------------------------------------------------
    std::span<const Vector4> MeshSkin::getMatrixPalette() const noexcept {
        assert(_matrixPalette);

        const std::span<Vector4> palette(_matrixPalette.get(), _joints.size() * kPaletteRows);
        for (size_t i = 0, count = _joints.size(); i < count; i++) {
            assert(_joints[i]);
            _joints[i]->updateJointMatrix(getBindShape(), palette.subspan(i * kPaletteRows).first<kPaletteRows>());
        }
        return palette;
    }

    //----------------------------------------------------------------------------
    void MeshSkin::setRootJoint(Joint* joint) noexcept {
        _rootJoint = joint;

        // If the root joint has a parent node, follow its transform.
        _rootParentChanged.disconnect();
        if (_rootJoint && _rootJoint->getParent())
            _rootParentChanged = _rootJoint->getParent()->onChanged.connect<&MeshSkin::transformChanged>(*this);

        Node* newRootNode = _rootJoint;
        if (newRootNode) {
            // Find the top level parent node of the root joint
            for (Node* node = newRootNode->getParent(); node != nullptr; node = node->getParent()) {
                if (node->getParent() == nullptr) {
                    newRootNode = node;
                    break;
                }
            }
        }

        // Get the NodePtr for the root node if available
        if (newRootNode) {
            // Empty if the node has no shared owner yet, which properly constructed nodes always have.
            setRootNode(newRootNode->weak_from_this().lock());
        } else {
            setRootNode(nullptr);
        }
    }

    //----------------------------------------------------------------------------
    void MeshSkin::transformChanged(Transform* transform) noexcept {
        // The direct parent of our joint hierarchy has changed. Dirty the bounding volume for our
        // model's node. This special case allows us to have much tighter bounding volumes for skinned
        // meshes by only considering local skin/joint transformations during bounding volume
        // computation instead of fully resolved joint transformations.
        if (_model && _model->getNode())
            _model->getNode()->setBoundsDirty();
    }

    //----------------------------------------------------------------------------
    int MeshSkin::getJointIndex(Joint* joint) const noexcept {
        for (size_t i = 0, count = _joints.size(); i < count; ++i) {
            if (_joints[i].get() == joint) {
                return (int)i;
            }
        }

        return -1;
    }

    //----------------------------------------------------------------------------
    void MeshSkin::setRootNode(const NodePtr& node) noexcept {
        _rootNode = node;
    }

    //----------------------------------------------------------------------------
    void MeshSkin::clearJoints() noexcept {
        setRootJoint(nullptr);

        for (size_t i = 0, count = _joints.size(); i < count; ++i) {
            if (_joints[i]) {
                _joints[i]->removeSkin(this);
            }
        }
        _joints.clear();
    }

}  // namespace OnePlay::Graphics

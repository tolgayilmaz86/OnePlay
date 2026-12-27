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
#include <oneplay/scenes/Node.h>

#include <span>

namespace OnePlay::Graphics {
    class MeshSkin;
}  // namespace OnePlay::Graphics

namespace OnePlay::Scenes {

    class Bundle;
    class Joint;

    /**
     * Shared pointer type for Joint.
     */
    using JointPtr = std::shared_ptr<Joint>;

    /**
     * Defines a joint node.
     *
     * This represent a joint in a skeleton that is hierarchially part of
     * a MeshSkin. This allows the vertices in the mesh to be blended and
     * animated using the sum of the blend weight that must add up to 1.0.
     */
    class Joint : public Node {
        friend class Node;
        friend class Graphics::MeshSkin;
        friend class Bundle;

    public:
        /**
         * Creates a new joint with the given id.
         *
         * @param id ID string.
         *
         * @return Newly created joint.
         */
        [[nodiscard]] static JointPtr create(const std::string& id) noexcept;

        /**
         * @see Node::getType()
         */
        Node::Type getType() const noexcept override {
            return Node::JOINT;
        }

        /**
         * @see Node::getScene()
         */
        [[nodiscard]] Scene* getScene() const noexcept override;

        /**
         * Returns the inverse bind pose matrix for this joint.
         *
         * @return Inverse bind pose matrix.
         */
        const Math::Matrix& getInverseBindPose() const noexcept {
            return _bindPose;
        }

        /**
         * Constructor.
         *
         * @param key Only Joint's own factories can make it.
         */
        Joint(Core::FactoryKey<Joint> key, const std::string& id) noexcept;

        /**
         * Destructor.
         */
        ~Joint() override = default;

    protected:
        /**
         * Clones a single node and its data but not its children.
         * This method returns a node pointer but actually creates a Joint.
         *
         * @param context The clone context.
         *
         * @return Pointer to the newly created joint.
         */
        [[nodiscard]] NodePtr cloneSingleNode(NodeCloneContext& context) const noexcept override;

        /**
         * Sets the inverse bind pose matrix.
         *
         * @param m Matrix representing the inverse bind pose for this Joint.
         */
        void setInverseBindPose(const Math::Matrix& m) noexcept;

        /**
         * Updates the joint matrix.
         *
         * @param bindShape The bind shape matrix.
         * @param matrixPalette The 3 palette rows that hold this joint's matrix.
         */
        void updateJointMatrix(const Math::Matrix& bindShape, std::span<Math::Vector4, 3> matrixPalette) noexcept;

        /**
         * Called when this Joint's transform changes.
         */
        void transformChanged() noexcept override;

    private:
        /**
         * Constructor.
         */
        Joint(const Joint& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Joint& operator=(const Joint&) = delete;

        void addSkin(Graphics::MeshSkin* skin) noexcept;

        void removeSkin(Graphics::MeshSkin* skin) noexcept;

        /**
         * The Matrix representation of the Joint's bind pose.
         */
        Math::Matrix _bindPose;

        /**
         * Flag used to mark if the Joint's matrix is dirty.
         */
        bool _jointMatrixDirty{true};

        /**
         * The mesh skins that reference this joint. A skin removes itself when it goes.
         */
        std::vector<Graphics::MeshSkin*> _skins;
    };

    /**
     * Returns node as a Joint, or nullptr if it is null or not a joint.
     * Replaces std::dynamic_pointer_cast, which needs run-time type information.
     */
    [[nodiscard]] inline JointPtr jointCast(const NodePtr& node) noexcept {
        if (!node || node->getType() != Node::JOINT)
            return nullptr;
        return std::static_pointer_cast<Joint>(node);
    }

}  // namespace OnePlay::Scenes

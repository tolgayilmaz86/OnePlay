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
#include <oneplay/core/Signal.h>
#include <oneplay/math/Matrix.h>
#include <oneplay/math/Transform.h>

#include <memory>
#include <span>
#include <vector>

namespace OnePlay::Scenes {
    class Bundle;
    class Joint;
    class Node;
    class NodeCloneContext;
    class Scene;
    using NodePtr = std::shared_ptr<Node>;
    using JointPtr = std::shared_ptr<Joint>;
}  // namespace OnePlay::Scenes

namespace OnePlay::Graphics {

    class Model;

    /**
     * Defines the skin for a mesh.
     *
     * A skin is used to support skinning otherwise known as
     * vertex blending. This allows for a Model's mesh to support
     * a skeleton on joints that will influence the vertex position
     * and which the joints can be animated.
     */
    class MeshSkin {
        friend class Scenes::Bundle;
        friend class Model;
        friend class Scenes::Joint;
        friend class Scenes::Node;
        friend class Scenes::Scene;

    public:
        /**
         * Constructor.
         *
         * @param key Only Scenes::Bundle can make it.
         */
        explicit MeshSkin(Core::FactoryKey<MeshSkin, Scenes::Bundle> /*key*/) noexcept {}

        /**
         * Destructor.
         */
        ~MeshSkin();

        /**
         * Returns the bind shape matrix.
         *
         * @return The bind shape matrix.
         */
        [[nodiscard]] const Math::Matrix& getBindShape() const noexcept {
            return _bindShape;
        }

        /**
         * Sets the bind shape of this skin.
         *
         * @param matrix The 16 floats of the bind shape matrix, in column-major order.
         */
        void setBindShape(std::span<const float, 16> matrix) noexcept {
            _bindShape.set(matrix.data());
        }

        /**
         * Returns the number of joints in this MeshSkin.
         */
        [[nodiscard]] unsigned int getJointCount() const noexcept {
            return (unsigned int)_joints.size();
        }

        /**
         * Returns the joint at the given index.
         *
         * @param index The index.
         *
         * @return The joint.
         */
        [[nodiscard]] Scenes::Joint* getJoint(unsigned int index) const noexcept;

        /**
         * Returns the joint with the given ID.
         *
         * @param id The ID of the joint to search for.
         *
         * @return The joint, or nullptr if not found.
         */
        [[nodiscard]] Scenes::Joint* getJoint(const std::string& id) const noexcept;

        /**
         * Returns the root most joint for this MeshSkin.
         *
         * @return The root joint.
         */
        [[nodiscard]] Scenes::Joint* getRootJoint() const noexcept {
            return _rootJoint;
        }

        /**
         * Sets the root joint for this MeshSkin.
         *
         * The specified Joint must belong to the joint list for this MeshSkin.
         *
         * @param joint The root joint.
         */
        void setRootJoint(Scenes::Joint* joint) noexcept;

        /**
         * Returns the index of the specified joint in this MeshSkin.
         *
         * @return The index of the joint in this MeshSkin, or -1 if the joint does not belong to this MeshSkin.
         */
        [[nodiscard]] int getJointIndex(Scenes::Joint* joint) const noexcept;

        /**
         * Updates and returns the matrix palette for the purpose of binding to a shader.
         *
         * Each joint matrix is stored as 3 rows of Vector4, so the palette holds
         * 3 elements per joint.
         *
         * @return The matrix palette.
         */
        [[nodiscard]] std::span<const Math::Vector4> getMatrixPalette() const noexcept;

        /**
         * Returns our parent Model.
         */
        [[nodiscard]] Model* getModel() const noexcept {
            return _model;
        }

        /**
         * Handles transform change events for joints.
         */
        void transformChanged(Math::Transform* transform) noexcept;

    private:
        /**
         * Constructor.
         */
        MeshSkin(const MeshSkin&) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        MeshSkin& operator=(const MeshSkin&) = delete;

        /**
         * Clones the MeshSkin and the joints that it references.
         *
         * @param context The clone context.
         *
         * @return The newly created MeshSkin.
         */
        [[nodiscard]] std::unique_ptr<MeshSkin> clone(Scenes::NodeCloneContext& context) const noexcept;

        /**
         * Sets the number of joints that can be stored in this skin.
         * This method allocates the necessary memory.
         *
         * @param jointCount The new size of the joint vector.
         */
        void setJointCount(unsigned int jointCount) noexcept;

        /**
         * Sets the joint at the given index and increments the ref count.
         *
         * @param joint The joint to be set.
         * @param index The index in the joints vector.
         */
        void setJoint(const Scenes::JointPtr& joint, unsigned int index) noexcept;

        /**
         * Sets the root node of this mesh skin.
         *
         * @param node The node to set as the root node, may be nullptr.
         */
        void setRootNode(const Scenes::NodePtr& node) noexcept;

        /**
         * Clears the list of joints and releases each joint.
         */
        void clearJoints() noexcept;

    private:
        Math::Matrix _bindShape{};
        std::vector<Scenes::JointPtr> _joints{};
        Scenes::Joint* _rootJoint{nullptr};

        // Pointer to the root node of the mesh skin.
        // The purpose is so that the joint hierarchy doesn't need to be in the scene.
        // If the joints are not in the scene then something has to hold a reference to it.
        Scenes::NodePtr _rootNode;

        // Pointer to the array of palette matrices.
        // This array is passed to the vertex shader as a uniform.
        // Each 4x3 row-wise matrix is represented as 3 Vector4's.
        // The number of Vector4's is (_joints.size() * 3).
        std::unique_ptr<Math::Vector4[]> _matrixPalette;
        Model* _model{nullptr};

        Core::ScopedConnection _rootParentChanged;  // To the root joint's parent's onChanged.
    };

}  // namespace OnePlay::Graphics

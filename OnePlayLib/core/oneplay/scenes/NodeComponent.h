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
#include <oneplay/core/TypeId.h>

#include <memory>

namespace OnePlay::Scenes {

    class Node;
    class NodeCloneContext;
    class NodeComponent;

    /** Shared pointer type for NodeComponent. */
    using NodeComponentPtr = std::shared_ptr<NodeComponent>;

    /**
     * Something an optional module attaches to a node, such as an audio source, a collision object
     * or an AI agent. A node holds at most one component of each type.
     *
     * Node::addComponent attaches one, and Node::getComponent<T> finds it. The node tells its
     * components when they are attached and removed, and when the node is enabled or cloned.
     */
    class NodeComponent {
        friend class Node;

    public:
        /**
         * Destroys the component. The node destroys its components when it is destroyed.
         */
        virtual ~NodeComponent() = default;

        /** Returns the identifier Node::getComponent looks the component up by. */
        [[nodiscard]] Core::TypeId getComponentTypeId() const noexcept {
            return _typeId;
        }

    protected:
        /**
         * @param typeId Core::typeId<T>() of the class the component is looked up as, which may be a
         *        base class (every collision object is found as a PhysicsCollisionObject).
         */
        explicit NodeComponent(Core::TypeId typeId) noexcept : _typeId(typeId) {}

        /**
         * Called when the component is attached to node, and with nullptr when it is removed or the
         * node is destroyed.
         */
        virtual void attachedTo(Node* node) noexcept {}

        /** Called when the node is enabled or disabled. */
        virtual void nodeEnabledChanged(bool enabled) noexcept {}

        /**
         * Whether the component sets the node's world transform itself, so the node ignores its
         * parent's (a rigid body that physics moves does).
         */
        [[nodiscard]] virtual bool drivesWorldTransform() const noexcept {
            return false;
        }

        /** Whether the component keeps the node from moving (a static rigid body does). */
        [[nodiscard]] virtual bool makesNodeStatic() const noexcept {
            return false;
        }

        /**
         * Returns a copy of the component for a clone of the node, or nullptr to give the clone none.
         */
        [[nodiscard]] virtual NodeComponentPtr cloneFor(Node& clone, NodeCloneContext& context) const noexcept {
            return nullptr;
        }

    private:
        Core::TypeId _typeId;
    };

}  // namespace OnePlay::Scenes

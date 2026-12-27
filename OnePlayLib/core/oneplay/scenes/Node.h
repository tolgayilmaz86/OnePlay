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
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/BoundingBox.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/Light.h>
#include <oneplay/graphics/Model.h>
#include <oneplay/math/Transform.h>
#include <oneplay/renderer/Camera.h>
#include <oneplay/scenes/NodeComponent.h>

#include <concepts>
#include <cstdint>
#include <memory>

namespace OnePlay::Graphics {
    class Drawable;
    class Light;
    class MeshSkin;
}  // namespace OnePlay::Graphics

namespace OnePlay::Renderer {
    class Camera;
}  // namespace OnePlay::Renderer

namespace OnePlay::Scenes {

    class Scene;
    class Node;

    /**
     * Shared pointer type for Node.
     */
    using NodePtr = std::shared_ptr<Node>;

    /**
     * Weak pointer type for Node (use for non-owning references to avoid cycles).
     */
    using NodeWeakPtr = std::weak_ptr<Node>;

    /**
     * How Node::findNode and Scene::findNode search: findNode("wheel", {.exactMatch = false}).
     */
    struct FindOptions {
        bool recursive{true};   ///< Search all descendants, not only the direct children.
        bool exactMatch{true};  ///< Match the whole ID; false matches IDs that start with it.
    };

    /**
     * Defines a hierarchical structure of objects in 3D transformation spaces.
     *
     * This object allow you to attach components to a scene such as:
     * Drawable's(Model, Camera, Light, etc.
     *
     * Node lifetime is managed by std::shared_ptr. Use Node::create() to create nodes.
     * Parent-child relationships use shared_ptr for children (parent owns children).
     * Child-to-parent references use raw pointers to avoid reference cycles.
     */
    class Node
        : public Math::Transform
        , public std::enable_shared_from_this<Node> {
        friend class Scene;
        friend class Graphics::MeshSkin;
        friend class Graphics::Light;

    public:
        /**
         * Defines the types of nodes.
         */
        enum class Type : uint8_t { NODE = 1, JOINT };
        using enum Type;

        /**
         * Creates a new node with the specified ID.
         *
         * @param id The ID for the new node.
         * @return A shared pointer to the newly created node.
         */
        [[nodiscard]] static NodePtr create(const std::string& id = kEmptyString) noexcept;

        /**
         * Constructor.
         *
         * @param key Only Node's own factories can make it.
         * @param id The node's ID.
         */
        Node(Core::FactoryKey<Node> /*key*/, const std::string& id) noexcept : Node(id) {}

        /**
         * Destructor.
         */
        ~Node() override;

        /**
         * Gets the identifier for the node.
         *
         * @return The node identifier.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Sets the identifier for the node.
         *
         * @param id The identifier to set for the node.
         */
        void setId(const std::string& id) noexcept {
            _id = id;
        }

        /**
         * Returns the type of the node.
         */
        virtual Node::Type getType() const noexcept {
            return Node::NODE;
        }

        /**
         * Adds a child node.
         *
         * @param child The child to add (as shared_ptr).
         */
        virtual void addChild(const NodePtr& child) noexcept;

        /**
         * Removes a child node.
         *
         * @param child The child to remove.
         */
        virtual void removeChild(Node* child) noexcept;

        /**
         * Removes all child nodes.
         */
        virtual void removeAllChildren() noexcept;

        /**
         * Returns the first child for this node.
         *
         * @return The first child.
         */
        Node* getFirstChild() const noexcept {
            return _firstChild.get();
        }

        /**
         * Returns the first child for this node as a shared_ptr.
         *
         * @return The first child as shared_ptr.
         */
        NodePtr getFirstChildPtr() const noexcept {
            return _firstChild;
        }

        /**
         * Returns the first sibling of this node.
         *
         * @return The first sibling.
         */
        Node* getNextSibling() const noexcept {
            return _nextSibling.get();
        }

        /**
         * Returns the first sibling of this node as a shared_ptr.
         *
         * @return The first sibling as shared_ptr.
         */
        NodePtr getNextSiblingPtr() const noexcept {
            return _nextSibling;
        }

        /**
         * Returns the previous sibling to this node.
         *
         * @return The previous sibling.
         */
        Node* getPreviousSibling() const noexcept {
            return _prevSibling;
        }

        /**
         * Returns the parent of this node.
         *
         * @return The parent (raw pointer, does not affect lifetime).
         */
        Node* getParent() const noexcept {
            return _parent;
        }

        /**
         * Returns the number of direct children of this item.
         *
         * @return The number of children.
         */
        unsigned int getChildCount() const noexcept {
            return _childCount;
        }

        /**
         * Gets the top level node in this node's parent hierarchy.
         */
        [[nodiscard]] Node* getRootNode() const noexcept;

        /**
         * Returns the first child node that matches the given ID.
         *
         * This method checks the specified ID against its immediate child nodes
         * but does not check the ID against itself.
         * If recursive is true, it also traverses the Node's hierarchy with a breadth first search.
         *
         * @param id The ID of the child to find.
         * @param options Whether to search all descendants, and to match the whole ID.
         *
         * @return The Node found or nullptr if not found.
         */
        [[nodiscard]] Node* findNode(std::string_view id, FindOptions options = {}) const noexcept;

        /**
         * Returns all child nodes that match the given ID.
         *
         * @param id The ID of the node to find.
         * @param nodes A vector of nodes to be populated with matches.
         * @param options Whether to search all descendants, and to match the whole ID.
         *
         * @return The number of matches found.
         */
        unsigned int findNodes(const std::string& id, std::vector<Node*>& nodes,
                               FindOptions options = {}) const noexcept;

        /**
         * Gets the scene this node is currenlty within.
         *
         * @return The scene.
         */
        [[nodiscard]] virtual Scene* getScene() const noexcept;

        /**
         * Sets a tag on this Node.
         *
         * tags can be used for a variety of purposes within a game. For example,
         * a tag called "transparent" can be added to nodes, to indicate which nodes in
         * a scene are transparent. This tag can then be read during rendering to sort
         * transparent and opaque objects for correct drawing order.
         *
         * Setting a tag to nullptr removes the tag from the Node.
         *
         * @param name Name of the tag to set.
         * @param value Optional value of the tag (empty string by default).
         */
        void setTag(const std::string& name, const std::string& value = kEmptyString) noexcept;

        /**
         * Removes a custom tag from this Node.
         *
         * @param name Name of the tag to remove.
         */
        void removeTag(const std::string& name) noexcept;

        /**
         * Returns the value of the custom tag with the given name.
         *
         * @param name Name of the tag to return.
         *
         * @return The value of the given tag, or nullptr if the tag is not set.
         */
        [[nodiscard]] const std::string& getTag(const std::string& name) const noexcept;

        /**
         * Determines if a custom tag with the specified name is set.
         *
         * @param name Name of the tag to query.
         *
         * @return true if the tag is set, false otherwise.
         */
        [[nodiscard]] bool hasTag(const std::string& name) const noexcept;

        /**
         * Sets if the node is enabled in the scene.
         *
         * @param enabled if the node is enabled in the scene.
         */
        void setEnabled(bool enabled) noexcept;

        /**
         * Gets if the node is enabled in the scene.
         *
         * @return if the node is enabled in the scene.
         */
        [[nodiscard]] bool isEnabled() const noexcept {
            return _enabled;
        }

        /**
         * Gets if the node inherently enabled.
         *
         * @return if components attached on this node should be running.
         */
        [[nodiscard]] bool isEnabledInHierarchy() const noexcept;

        /**
         * Called to update the state of this Node.
         *
         * This method is called by Scene::update(float) to update the state of all active
         * nodes in a scene. A Node is considered active if Node::isActive() returns true.
         *
         * @param elapsedTime Elapsed time in milliseconds.
         */
        void update(float elapsedTime) noexcept;

        /**
         * Returns whether the transformation of this node is static.
         *
         * Nodes that have static rigid bodies attached to them are considered static.
         *
         * @return True if the transformation of this Node is static, false otherwise.
         *
         * @see Transform::isStatic()
         */
        [[nodiscard]] bool isStatic() const noexcept override;

        /**
         * Gets the world matrix corresponding to this node.
         *
         * @return The world matrix of this node.
         */
        [[nodiscard]] virtual const Math::Matrix& getWorldMatrix() const noexcept;

        /**
         * Gets the world view matrix corresponding to this node.
         *
         * @return The world view matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getWorldViewMatrix() const noexcept;

        /**
         * Gets the inverse transpose world matrix corresponding to this node.
         *
         * This matrix is typically used to transform normal vectors into world space.
         *
         * @return The inverse world matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getInverseTransposeWorldMatrix() const noexcept;

        /**
         * Gets the inverse transpose world view matrix corresponding to this node.
         *
         * This matrix is typically used to transform normal vectors into view space.
         *
         * @return The inverse world view matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getInverseTransposeWorldViewMatrix() const noexcept;

        /**
         * Gets the view matrix corresponding to this node based
         * on the scene's active camera.
         *
         * @return The view matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getViewMatrix() const noexcept;

        /**
         * Gets the inverse view matrix corresponding to this node based
         * on the scene's active camera.
         *
         * @return The inverse view matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getInverseViewMatrix() const noexcept;

        /**
         * Gets the projection matrix corresponding to this node based
         * on the scene's active camera.
         *
         * @return The projection matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getProjectionMatrix() const noexcept;

        /**
         * Gets the view * projection matrix corresponding to this node based
         * on the scene's active camera.
         *
         * @return The view * projection matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getViewProjectionMatrix() const noexcept;

        /**
         * Gets the inverse view * projection matrix corresponding to this node based
         * on the scene's active camera.
         *
         * @return The inverse view * projection matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getInverseViewProjectionMatrix() const noexcept;

        /**
         * Gets the world * view * projection matrix corresponding to this node based
         * on the scene's active camera.
         *
         * @return The world * view * projection matrix of this node.
         */
        [[nodiscard]] const Math::Matrix& getWorldViewProjectionMatrix() const noexcept;

        /**
         * Gets the translation vector (or position) of this Node in world space.
         *
         * @return The world translation vector.
         */
        [[nodiscard]] Math::Vector3 getTranslationWorld() const noexcept;

        /**
         * Gets the translation vector (or position) of this Node in view space.
         *
         * @return The view space translation vector.
         */
        [[nodiscard]] Math::Vector3 getTranslationView() const noexcept;

        /**
         * Returns the forward vector of the Node in world space.
         *
         * @return The forward vector in world space.
         */
        Math::Vector3 getForwardVectorWorld() const noexcept {
            return getWorldMatrix().getForwardVector();
        }

        /**
         * Returns the forward vector of the Node in view space.
         *
         * @return The forward vector in view space.
         */
        [[nodiscard]] Math::Vector3 getForwardVectorView() const noexcept;

        /**
         * Returns the right vector of the Node in world space.
         *
         * @return The right vector in world space.
         */
        Math::Vector3 getRightVectorWorld() const noexcept {
            return getWorldMatrix().getRightVector();
        }

        /**
         * Returns the up vector of the Node in world space.
         *
         * @return The up vector in world space.
         */
        Math::Vector3 getUpVectorWorld() const noexcept {
            return getWorldMatrix().getUpVector();
        }

        /**
         * Returns the translation vector of the currently active camera for this node's scene.
         *
         * @return The translation vector of the scene's active camera.
         */
        [[nodiscard]] Math::Vector3 getActiveCameraTranslationWorld() const noexcept;

        /**
         * Returns the view-space translation vector of the currently active camera for this node's scene.
         *
         * @return The translation vector of the scene's active camera, in view-space.
         */
        [[nodiscard]] Math::Vector3 getActiveCameraTranslationView() const noexcept;

        /**
         * Gets the first animation in the node hierarchy with the specified ID.
         *
         * @param id The ID of the animation to get. Returns the first animation if ID is nullptr.
         * @return The first animation with the specified ID.
         */
        [[nodiscard]] Animations::Animation* getAnimation(std::string_view id = {}) const noexcept;

        /**
         * Gets the drawable object attached to this node.
         *
         * @return The drawable component attached to this node.
         */
        Graphics::Drawable* getDrawable() const noexcept {
            return _drawable;
        }

        /**
         * Returns the attached drawable cast to the requested type, or nullptr if
         * no drawable is attached or it is a different type.
         *
         * The KnownDrawable constraint checks the type at compile time: passing a type without a
         * kType constant is a compile error, not a silent nullptr.
         *
         * Prefer this over static_cast<T*>(getDrawable()) because it checks the
         * runtime type without dynamic_cast overhead.
         *
         * @tparam T  A concrete Drawable subtype (Model, Sprite, Text, Form, …), whose header the caller includes.
         * @return    Pointer to T, or nullptr.
         */
        template <Graphics::KnownDrawable T>
        T* getDrawableAs() const noexcept {
            return Graphics::drawableCast<T>(_drawable);
        }

        /**
         * Set the drawable object to be attached to this node
         *
         * This is typically a Model, ParticleEmiiter, Form, Terrrain, Sprite, TileSet or Text.
         *
         * This will increase the reference count of the new drawble and decrease
         * the reference count of the old drawable.
         *
         * @param drawable The new drawable component. May be nullptr.
         */
        void setDrawable(Graphics::Drawable* drawable) noexcept;

        /**
         * Set the drawable object to be attached to this node using a shared pointer.
         *
         * This overload is for Drawable types that use std::shared_ptr for lifetime management.
         * The node will keep a reference to the shared pointer internally.
         *
         * @param drawable The new drawable component as a shared pointer. May be nullptr.
         */
        template <std::derived_from<Graphics::Drawable> T>
        void setDrawable(const std::shared_ptr<T>& drawable) noexcept {
            setDrawableInternal(drawable.get(), drawable);
        }

        /**
         * Gets the camera attached to this node.
         *
         * @return Gets the camera attached to this node.
         */
        Renderer::Camera* getCamera() const noexcept {
            return _camera.get();
        }

        /**
         * Gets the camera attached to this node, to share it; see Scene::setActiveCamera.
         */
        [[nodiscard]] const Renderer::CameraPtr& getCameraPtr() const noexcept {
            return _camera;
        }

        /**
         * Attaches a camera to this node.
         *
         * This will increase the reference count of the new camera and decrease
         * the reference count of the old camera.
         *
         * @param camera The new camera. May be nullptr.
         */
        void setCamera(const Renderer::CameraPtr& camera) noexcept;

        /**
         * Get the light attached to this node.
         *
         * @return The light attached to this node.
         */
        Graphics::Light* getLight() const noexcept {
            return _light.get();
        }

        /**
         * Attaches a light to this node.
         *
         * This will increase the reference count of the new light and decrease
         * the reference count of the old light.
         *
         * @param light The new light. May be nullptr.
         */
        void setLight(const Graphics::LightPtr& light) noexcept;

        /**
         * Attaches a component, such as an audio source or an AI agent, replacing the node's
         * component of the same type.
         */
        void addComponent(NodeComponentPtr component) noexcept;

        /** Removes the node's component of the given type, if it has one. */
        void removeComponent(Core::TypeId typeId) noexcept;

        /** Removes the node's component of type T, if it has one. */
        template <typename T>
        void removeComponent() noexcept {
            removeComponent(Core::typeId<T>());
        }

        /**
         * Returns the node's component looked up as T (such as AI::AIAgent), or nullptr if it has
         * none.
         */
        template <typename T>
        [[nodiscard]] T* getComponent() const noexcept {
            return static_cast<T*>(findComponent(Core::typeId<T>()));
        }

        /** Returns the node's component of type T as a shared pointer, or nullptr. */
        template <typename T>
        [[nodiscard]] std::shared_ptr<T> getComponentPtr() const noexcept {
            for (const auto& component : _components) {
                if (component->getComponentTypeId() == Core::typeId<T>())
                    return std::static_pointer_cast<T>(component);
            }
            return nullptr;
        }

        /** Returns the node's component with the given type identifier, or nullptr. */
        [[nodiscard]] NodeComponent* findComponent(Core::TypeId typeId) const noexcept;

        /**
         * Returns the bounding sphere for the Node, in world space.
         *
         * The bounding sphere for a node represents the area, in world
         * space, that the node contains. This includes the space occupied
         * by any child nodes as well as the space occupied by any data
         * inside the node (such as models).
         *
         * Bounding spheres for nodes are rough approximations of the data
         * contained within a node and they are intended for visibility
         * testing or first-pass intersection testing only. They are not
         * appropriate for accurate collision detection since they most often
         * do not tightly contain a node's content.
         *
         * A node that does not occupy any space will return a bounding sphere
         * with a center point equal to the node translation and a radius of zero.
         *
         * @return The world-space bounding sphere for the node.
         */
        [[nodiscard]] const Graphics::BoundingSphere& getBoundingSphere() const noexcept;

        /**
         * Clones the node and all of its child nodes.
         *
         * @return A new node as shared_ptr.
         */
        [[nodiscard]] NodePtr clone() const noexcept;

    protected:
        /**
         * Constructor for derived classes, such as Joint.
         */
        explicit Node(const std::string& id) noexcept;

        /**
         * Clones a single node and its data but not its children.
         *
         * @param context The clone context.
         *
         * @return Pointer to the newly created node.
         */
        [[nodiscard]] virtual NodePtr cloneSingleNode(NodeCloneContext& context) const noexcept;

        /**
         * Recursively clones this node and its children.
         *
         * @param context The clone context.
         *
         * @return The newly created node.
         */
        [[nodiscard]] NodePtr cloneRecursive(NodeCloneContext& context) const noexcept;

        /**
         * Copies the data from this node into the given node.
         *
         * @param node The node to copy the data to.
         * @param context The clone context.
         */
        void cloneInto(Node* node, NodeCloneContext& context) const noexcept;

        /**
         * Removes this node from its parent.
         */
        void remove() noexcept;

        /**
         * Called when this Node's transform changes.
         */
        void transformChanged() noexcept override;

        /**
         * Called when this Node's hierarchy changes.
         */
        void hierarchyChanged() noexcept;

        /**
         * Marks the bounding volume of the node as dirty.
         */
        void setBoundsDirty() noexcept;

        /**
         * Returns the first child node that matches the given ID.
         *
         * This method checks the specified ID against its immediate child nodes
         * but does not check the ID against itself.
         * If recursive is true, it also traverses the Node's hierarchy with a breadth first search.
         *
         * @param id The ID of the child to find.
         * @param options Whether to search all descendants, and to match the whole ID.
         * @param skipSkin Set true to skip skin hierarchy, initial find may set false to include skin hierarchy.
         *
         * @return The Node found or nullptr if not found.
         */
        [[nodiscard]] Node* findNode(std::string_view id, FindOptions options, bool skipSkin) const noexcept;

        /**
         * Returns all child nodes that match the given ID.
         *
         * @param id The ID of the node to find.
         * @param nodes A vector of nodes to be populated with matches.
         * @param options Whether to search all descendants, and to match the whole ID.
         * @param skipSkin Set true to skip skin hierarchy, initial find may set false to include skin hierarchy.
         *
         * @return The number of matches found.
         */
        unsigned int findNodes(const std::string& id, std::vector<Node*>& nodes, FindOptions options,
                               bool skipSkin) const noexcept;

    private:
        /**
         * Hidden copy constructor.
         */
        Node(const Node& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Node& operator=(const Node&) = delete;

        /**
         * Internal method to set drawable with optional shared_ptr holder.
         */
        void setDrawableInternal(Graphics::Drawable* drawable, Graphics::DrawablePtr holder) noexcept;

    protected:
        /** The scene this node is attached to. */
        Scene* _scene{nullptr};
        /** The nodes id. */
        std::string _id{};
        /** The nodes first child (owned). */
        NodePtr _firstChild;
        /** The nodes next sibling (owned by parent). */
        NodePtr _nextSibling;
        /** The nodes previous sibling (weak reference to avoid cycles). */
        Node* _prevSibling{nullptr};
        /** The nodes parent (weak reference to avoid cycles). */
        Node* _parent{nullptr};
        /** The number of child nodes. */
        unsigned int _childCount{0};
        /** If this node is enabled. Maybe different if parent is enabled/disabled. */
        bool _enabled{true};
        /** Tags assigned to this node. */
        std::unique_ptr<std::map<std::string, std::string>> _tags;
        /** The drawble component attached to this node. */
        Graphics::Drawable* _drawable{nullptr};
        /** Owns the drawable when it was set as a shared_ptr; empty for a raw pointer. */
        Graphics::DrawablePtr _drawableHolder;
        /** The camera component attached to this node. */
        Renderer::CameraPtr _camera;
        /** The light component attached to this node. */
        Graphics::LightPtr _light;
        /** The components optional modules attached, at most one of each type. */
        std::vector<NodeComponentPtr> _components;
        /** The world matrix for this node. */
        mutable Math::Matrix _world;
        /** The bounding sphere for this node. */
        mutable Graphics::BoundingSphere _bounds;
        /** The dirty bits used for optimization. */
        mutable int _dirtyBits;
    };

    /**
     * NodeCloneContext represents the context data that is kept when cloning a node.
     * The NodeCloneContext is used to make sure objects don't get cloned twice.
     */
    class NodeCloneContext {
    public:
        /**
         * Constructor.
         */
        NodeCloneContext() = default;

        /**
         * Destructor.
         */
        ~NodeCloneContext() = default;

        /**
         * Finds the cloned animation of the given animation or nullptr if this animation was not
         * registered with this context.
         *
         * @param animation The animation to search for the cloned copy of.
         *
         * @return The cloned animation or nullptr if not found.
         */
        [[nodiscard]] Animations::AnimationPtr findClonedAnimation(const Animations::Animation* animation) noexcept;

        /**
         * Registers the cloned animation with this context so that it doesn't get cloned twice.
         *
         * @param original The pointer to the original animation.
         * @param clone The cloned animation shared pointer.
         */
        void registerClonedAnimation(const Animations::Animation* original,
                                     const Animations::AnimationPtr& clone) noexcept;

        /**
         * Finds the cloned node of the given node or nullptr if this node was not registered with this context.
         *
         * @param node The node to search for the cloned copy of.
         *
         * @return The cloned node or nullptr if not found.
         */
        [[nodiscard]] NodePtr findClonedNode(const Node* node) noexcept;

        /**
         * Registers the cloned node with this context so that it doens't get cloned twice.
         *
         * @param original The pointer to the original node.
         * @param clone The pointer to the cloned node.
         */
        void registerClonedNode(const Node* original, const NodePtr& clone) noexcept;

    private:
        /**
         * Hidden copy constructor.
         */
        NodeCloneContext(const NodeCloneContext&) = delete;

        /**
         * Hidden copy assignment operator.
         */
        NodeCloneContext& operator=(const NodeCloneContext&) = delete;

        std::map<const Animations::Animation*, Animations::AnimationPtr> _clonedAnimations{};
        std::map<const Node*, NodePtr> _clonedNodes{};
    };

}  // namespace OnePlay::Scenes

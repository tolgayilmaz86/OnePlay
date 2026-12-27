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
#include <oneplay/graphics/Light.h>
#include <oneplay/graphics/MeshBatch.h>
#include <oneplay/graphics/Model.h>
#include <oneplay/graphics/Ray.h>
#include <oneplay/scenes/Node.h>

#include <memory>

namespace OnePlay::Scenes {

    class Scene;

    /**
     * Shared pointer type for Scene.
     */
    using ScenePtr = std::shared_ptr<Scene>;

    /**
     * Defines the root container for a hierarchy of Node objects.
     */
    class Scene : public std::enable_shared_from_this<Scene> {
    public:
        /**
         * Creates a new empty scene.
         *
         * @param id ID of the new scene, or nullptr to use an empty string for the ID (default).
         *
         * @return The newly created empty scene.
         */
        [[nodiscard]] static ScenePtr create(const std::string& id = kEmptyString) noexcept;

        /**
         * Loads a scene from the given '.scene' or '.gpb' file.
         *
         * A scene file whose parts cannot all be applied, such as a node it names that the bundle
         * lacks, still loads; each such part is logged and skipped.
         *
         * @param filePath The path to the '.scene.yaml' or '.gpb' file to load from.
         * @return The scene; or FileNotFound, InvalidData (a file that does not parse or is
         *         corrupt, or a scene file without a 'scene' namespace), UnsupportedFormat or
         *         NotFound, from the scene file or its main bundle. The details are logged.
         */
        [[nodiscard]] static Core::Result<ScenePtr> load(const std::string& filePath) noexcept;

        /**
         * Gets a currently active scene.
         *
         * If id is an nullptr, the first active scene is returned.
         *
         * @param id ID of the scene to retrieve, or nullptr to retrieve the first active scene.
         *
         * @return The scene that matches the specified ID, or nullptr if no matching scene could be found.
         */
        [[nodiscard]] static Scene* getScene(const std::string& id = kEmptyString) noexcept;

        /**
         * Constructor.
         */
        Scene() noexcept;

        /**
         * Destructor.
         */
        virtual ~Scene();

        /**
         * Gets the identifier for the scene.
         *
         * @return The scene identifier.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Sets the identifier for the scene.
         *
         * @param id The identifier to set for the scene.
         */
        void setId(const std::string& id) noexcept {
            _id = id;
        }

        /**
         * Returns the first node in the scene that matches the given ID.
         *
         * @param id The ID of the node to find.
         * @param options Whether to search all descendants, and to match the whole ID.
         *
         * @return The first node found that matches the given ID.
         */
        [[nodiscard]] Node* findNode(std::string_view id, FindOptions options = {}) const noexcept;

        /**
         * Returns all nodes in the scene that match the given ID.
         *
         * @param id The ID of the node to find.
         * @param nodes Vector of nodes to be populated with matches.
         * @param options Whether to search all descendants, and to match the whole ID.
         *
         * @return The number of matches found.
         */
        unsigned int findNodes(const std::string& id, std::vector<Node*>& nodes,
                               FindOptions options = {}) const noexcept;

        /**
         * Finds the nearest node with a model that a ray hits, to select an object under the mouse
         * or a finger. Make the ray with Camera::pickRay.
         *
         * Each enabled node's model is tested by its mesh's bounding box, in the node's own space, so
         * the box turns and scales with the node.
         *
         * @param ray The ray, in world space.
         * @param hitPoint If not nullptr, receives the world-space point where the ray enters the
         *        node's box.
         *
         * @return The nearest node the ray hits; nullptr if it hits none.
         */
        [[nodiscard]] Node* pick(const Graphics::Ray& ray, Math::Vector3* hitPoint = nullptr) const noexcept;

        /**
         * Creates and adds a new node to the scene.
         *
         * @param id An optional node ID.
         *
         * @return The new node.
         */
        [[nodiscard]] NodePtr addNode(const std::string& id = kEmptyString) noexcept;

        /**
         * Adds the specified node to the scene.
         *
         * @param node The node to be added to the scene.
         */
        void addNode(const NodePtr& node) noexcept;

        /**
         * Removes the specified node from the scene.
         *
         * @param node The node to remove.
         */
        void removeNode(Node* node) noexcept;

        /**
         * Removes all nodes from the scene.
         */
        void removeAllNodes() noexcept;

        /**
         * Returns the number of nodes at the root level of the scene.
         *
         * @return The node count.
         */
        unsigned int getNodeCount() const noexcept {
            return _nodeCount;
        }

        /**
         * Returns the first node in the scene.
         *
         * @return The first node in the scene.
         */
        Node* getFirstNode() const noexcept {
            return _firstNode.get();
        }

        /**
         * Returns the first node in the scene as shared_ptr.
         *
         * @return The first node in the scene as shared_ptr.
         */
        NodePtr getFirstNodePtr() const noexcept {
            return _firstNode;
        }

        /**
         * Gets the active camera for the scene.
         *
         * @return The active camera for the scene.
         * @see VisibleSet#getActiveCamera
         */
        [[nodiscard]] Renderer::Camera* getActiveCamera() noexcept {
            return _activeCamera.get();
        }

        /**
         * Returns the active camera as the scene holds it, to set it again later.
         */
        [[nodiscard]] const Renderer::CameraPtr& getActiveCameraPtr() const noexcept {
            return _activeCamera;
        }

        /**
         * Sets the active camera on the scene, which shares it. The camera need not be on a node of
         * this scene, or on any node.
         *
         * @param camera The camera, or nullptr for none.
         */
        void setActiveCamera(const Renderer::CameraPtr& camera) noexcept;

        /**
         * Sets the audio listener to transform along with the active camera if set to true.
         * If you have a 2D game that doesn't require it, then set to false.  This is on by default for the scene.
         *
         * @param bind true if you want to the audio listener to follow the active camera's transform.
         */
        void bindAudioListenerToCamera(bool bind) noexcept;

        /** Whether the audio listener follows the active camera (see bindAudioListenerToCamera). */
        [[nodiscard]] bool isAudioListenerBoundToCamera() const noexcept {
            return _bindAudioListenerToCamera;
        }

        /**
         * Told when a scene's active camera changes from previous to current, either of which may be
         * nullptr. The audio module keeps its listener on the active camera this way.
         */
        using ActiveCameraObserver = void (*)(Scene& scene, Renderer::Camera* previous,
                                              const Renderer::CameraPtr& current) noexcept;

        /** Adds an observer of every scene's active camera. */
        static void addActiveCameraObserver(ActiveCameraObserver observer) noexcept;

        /**
         * Returns the ambient color of the scene.
         *
         * The default ambient light color is black (0,0,0).
         *
         * This value can be bound to materials using the SCENE_LIGHT_AMBIENT_COLOR auto binding.
         *
         * @return The scene's ambient color.
         */
        const Math::Vector3& getAmbientColor() const noexcept {
            return _ambientColor;
        }

        /**
         * Sets the ambient color of the scene.
         *
         * @param red The red channel between 0.0 and 1.0.
         * @param green The green channel between 0.0 and 1.0.
         * @param blue The blue channel between 0.0 and 1.0.
         *
         * @see getAmbientColor()
         */
        void setAmbientColor(float red, float green, float blue) noexcept;

        /**
         * Updates all active nodes in the scene.
         *
         * This method is recursively calls the Node::update(float) method on all nodes that
         * are active within the scene. A Node is considered active if Node::isActive()
         * returns true.
         *
         * @param elapsedTime Elapsed time in milliseconds.
         */
        void update(float elapsedTime) noexcept;

        /**
         * What a scene visitor tells the walk to do next.
         */
        enum class VisitResult : std::uint8_t {
            Continue,      ///< Visit the node's children, then go on.
            SkipChildren,  ///< Skip the node's children, and go on with its next sibling.
            Stop,          ///< End the walk.
        };

        /**
         * Visits each node in the scene, depth first, and calls the visitor with it:
         *
         *     scene->visit([&](Node& node) noexcept {
         *         if (node.getId() == wanted) {
         *             found = &node;
         *             return Scene::VisitResult::Stop;
         *         }
         *         return Scene::VisitResult::Continue;
         *     });
         *
         * The visitor may remove the node it is given from the scene. Nodes it removes elsewhere may
         * still be visited, or end the walk of their siblings.
         *
         * @param visitor A function that takes a Node& and returns a VisitResult.
         */
        template <typename F>
            requires std::is_invocable_r_v<VisitResult, F&, Node&>
        void visit(F&& visitor) noexcept {
            visitSiblings(getFirstNodePtr(), visitor);
        }

        /**
         * Visits each node in the scene and calls the specified method pointer.
         *
         * Calling this method invokes the specified method pointer for each node
         * in the scene hierarchy.
         *
         * The visitMethod parameter must be a pointer to a method that has a bool
         * return type and accepts a single parameter of type Node*.
         *
         * The traversal is depth first. When the visit method returns false, the
         * children of that node are skipped and the traversal goes on with its next
         * sibling; it does not stop.
         *
         * The visit method may remove the node it is given from the scene. Nodes it
         * removes elsewhere may still be visited, or ending the walk of their siblings.
         *
         * @param instance The pointer to an instance of the object that contains visitMethod.
         * @param visitMethod The pointer to the class method to call for each node in the scene.
         */
        template <class T>
        void visit(T* instance, bool (T::*visitMethod)(Node*)) noexcept;

        /**
         * Visits each node in the scene and calls the specified method pointer.
         *
         * Calling this method invokes the specified method pointer for each node
         * in the scene hierarchy, passing the Node and the specified cookie value.
         *
         * The visitMethod parameter must be a pointer to a method that has a bool
         * return type and accepts two parameters: a Node pointer and a cookie of a
         * user-specified type.
         *
         * The traversal is depth first. When the visit method returns false, the
         * children of that node are skipped and the traversal goes on with its next
         * sibling; it does not stop.
         *
         * The visit method may remove the node it is given from the scene. Nodes it
         * removes elsewhere may still be visited, or ending the walk of their siblings.
         *
         * @param instance The pointer to an instance of the object that contains visitMethod.
         * @param visitMethod The pointer to the class method to call for each node in the scene.
         * @param cookie An optional user-defined parameter that will be passed to each invocation of visitMethod.
         */
        template <class T, class C>
        void visit(T* instance, bool (T::*visitMethod)(Node*, C), C cookie) noexcept;

        /**
         * @see VisibleSet#getNext
         */
        [[nodiscard]] Node* getNext() noexcept;

        /**
         * @see VisibleSet#reset
         */
        void reset() noexcept;

    private:
        /**
         * Hidden copy constructor.
         */
        Scene(const Scene& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Scene& operator=(const Scene&) = delete;

        /**
         * Visits node and, as the visitor says, its subtree. Returns false if the visitor stopped
         * the walk.
         *
         * Each node is held while it is visited, and the sibling after it is taken before, so a
         * visitor that removes the node it is given does not free it under the traversal.
         */
        template <class Visitor>
        static bool visitTree(const NodePtr& node, Visitor& visitor) noexcept;

        /**
         * Visits first and the siblings after it, each with its subtree. Returns false if the
         * visitor stopped the walk.
         */
        template <class Visitor>
        static bool visitSiblings(NodePtr first, Visitor& visitor) noexcept;

        [[nodiscard]] Node* findNextVisibleSibling(Node* node) noexcept;

        [[nodiscard]] bool isNodeVisible(Node* node) noexcept;

        std::string _id{};
        Renderer::CameraPtr _activeCamera;
        NodePtr _firstNode;
        NodePtr _lastNode;
        unsigned int _nodeCount{0};
        Math::Vector3 _ambientColor{Math::Vector3 ::zero()};
        bool _bindAudioListenerToCamera{true};

        /** Calls every ActiveCameraObserver. */
        void notifyActiveCameraObservers(Renderer::Camera* previous, const Renderer::CameraPtr& current) noexcept;
        Node* _nextItr{nullptr};
        bool _nextReset{true};
    };

    template <class T>
    void Scene::visit(T* instance, bool (T::*visitMethod)(Node*)) noexcept {
        visit([instance, visitMethod](Node& node) noexcept {
            return (instance->*visitMethod)(&node) ? VisitResult::Continue : VisitResult::SkipChildren;
        });
    }

    template <class T, class C>
    void Scene::visit(T* instance, bool (T::*visitMethod)(Node*, C), C cookie) noexcept {
        visit([instance, visitMethod, &cookie](Node& node) noexcept {
            return (instance->*visitMethod)(&node, cookie) ? VisitResult::Continue : VisitResult::SkipChildren;
        });
    }

    template <class Visitor>
    bool Scene::visitTree(const NodePtr& node, Visitor& visitor) noexcept {
        switch (static_cast<VisitResult>(visitor(*node))) {
            case VisitResult::Stop: return false;
            case VisitResult::SkipChildren: return true;
            case VisitResult::Continue: break;
        }

        // A model with a mesh skin: its joint hierarchy is not in the scene itself, and nodes embedded
        // in it that hold models would otherwise never be visited (and so never drawn).
        Graphics::Model* model = node->getDrawableAs<Graphics::Model>();
        if (model && model->_skin && model->_skin->_rootNode && !visitTree(model->_skin->_rootNode, visitor))
            return false;

        return visitSiblings(node->_firstChild, visitor);
    }

    template <class Visitor>
    bool Scene::visitSiblings(NodePtr first, Visitor& visitor) noexcept {
        for (NodePtr node = std::move(first); node != nullptr;) {
            // Taken before the visit, which may remove node and so unlink it from its siblings.
            NodePtr next = node->_nextSibling;
            if (!visitTree(node, visitor))
                return false;
            node = std::move(next);
        }
        return true;
    }

}  // namespace OnePlay::Scenes

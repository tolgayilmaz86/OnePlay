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
#include <oneplay/scenes/Bundle.h>
#include <oneplay/scenes/Joint.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/scenes/SceneLoader.h>
#include <oneplay/utils/AllocationStats.h>
#include <oneplay/utils/StringUtil.h>

using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Utils;

namespace OnePlay::Scenes {

    // Global list of active scenes (raw pointers for lookup only, not owning)
    static std::vector<Scene*> g_sceneList;

    //----------------------------------------------------------------------------
    Scene::Scene() noexcept {
        g_sceneList.push_back(this);
    }

    //----------------------------------------------------------------------------
    Scene::~Scene() {
        // Tell the observers (the audio listener) the active camera goes away.
        if (_activeCamera)
            notifyActiveCameraObservers(_activeCamera.get(), nullptr);

        // Remove all nodes from the scene
        removeAllNodes();

        // Remove the scene from global list
        std::vector<Scene*>::iterator itr = std::find(g_sceneList.begin(), g_sceneList.end(), this);
        if (itr != g_sceneList.end())
            g_sceneList.erase(itr);
    }

    //----------------------------------------------------------------------------
    ScenePtr Scene::create(const std::string& id) noexcept {
        auto scene = std::make_shared<Scene>();
        scene->setId(id);
        return scene;
    }

    //----------------------------------------------------------------------------
    Core::Result<ScenePtr> Scene::load(const std::string& filePath) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        if (endsWithIgnoreCase(filePath, ".gpb")) {
            const Core::Result<BundlePtr> bundle = Bundle::create(filePath);
            if (!bundle)
                return Core::fail(bundle.error());
            return (*bundle)->loadScene();
        }
        return SceneLoader::load(filePath);
    }

    //----------------------------------------------------------------------------
    Scene* Scene::getScene(const std::string& id) noexcept {
        if (id.empty())
            return g_sceneList.size() ? g_sceneList[0] : nullptr;

        for (size_t i = 0, count = g_sceneList.size(); i < count; ++i) {
            if (g_sceneList[i]->_id == id)
                return g_sceneList[i];
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    Node* Scene::findNode(std::string_view id, FindOptions options) const noexcept {
        const auto [recursive, exactMatch] = options;
        // Search immediate children first.
        for (Node* child = getFirstNode(); child != nullptr; child = child->getNextSibling()) {
            // Does this child's ID match?
            if ((exactMatch && child->_id == id) || (!exactMatch && child->_id.find(id) == 0)) {
                return child;
            }
        }

        // Recurse.
        if (recursive) {
            for (Node* child = getFirstNode(); child != nullptr; child = child->getNextSibling()) {
                Node* match = child->findNode(id, {.exactMatch = exactMatch});
                if (match) {
                    return match;
                }
            }
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    Node* Scene::pick(const Ray& ray, Vector3* hitPoint) const noexcept {
        Node* nearest = nullptr;
        float nearestDistance = std::numeric_limits<float>::max();
        Vector3 nearestPoint;

        // Tests a node and its children; a disabled node hides its children too.
        auto test = [&](auto& self, Node* node) -> void {
            if (!node->isEnabled())
                return;

            const Model* model = node->getDrawableAs<Model>();
            Matrix worldToLocal;
            if (model && model->getMesh() && node->getWorldMatrix().invert(&worldToLocal)) {
                Ray localRay(ray);
                localRay.transform(worldToLocal);
                if (const auto localDistance = localRay.intersects(model->getMesh()->getBoundingBox())) {
                    // Scaling changes distances, so compare the hits in world space.
                    Vector3 point = localRay.getOrigin() + localRay.getDirection() * *localDistance;
                    node->getWorldMatrix().transformPoint(&point);
                    const float distance = point.distance(ray.getOrigin());
                    if (distance < nearestDistance) {
                        nearest = node;
                        nearestDistance = distance;
                        nearestPoint = point;
                    }
                }
            }

            for (Node* child = node->getFirstChild(); child != nullptr; child = child->getNextSibling())
                self(self, child);
        };
        for (Node* node = getFirstNode(); node != nullptr; node = node->getNextSibling())
            test(test, node);

        if (nearest && hitPoint)
            *hitPoint = nearestPoint;
        return nearest;
    }

    //----------------------------------------------------------------------------
    unsigned int Scene::findNodes(const std::string& id, std::vector<Node*>& nodes,
                                  FindOptions options) const noexcept {
        const auto [recursive, exactMatch] = options;
        unsigned int count = 0;

        // Search immediate children first.
        for (Node* child = getFirstNode(); child != nullptr; child = child->getNextSibling()) {
            // Does this child's ID match?
            if ((exactMatch && child->_id == id) || (!exactMatch && child->_id.find(id) == 0)) {
                nodes.push_back(child);
                ++count;
            }
        }

        // Recurse.
        if (recursive) {
            for (Node* child = getFirstNode(); child != nullptr; child = child->getNextSibling()) {
                count += child->findNodes(id, nodes, {.exactMatch = exactMatch});
            }
        }

        return count;
    }

    //----------------------------------------------------------------------------
    NodePtr Scene::addNode(const std::string& id) noexcept {
        NodePtr node = Node::create(id);
        assert(node);
        addNode(node);
        return node;
    }

    //----------------------------------------------------------------------------
    void Scene::addNode(const NodePtr& node) noexcept {
        assert(node);

        if (node->_scene == this) {
            // The node is already a member of this scene.
            return;
        }

        // If the node is part of another scene, remove it.
        if (node->_scene && node->_scene != this) {
            node->_scene->removeNode(node.get());
        }

        // If the node is part of another node hierarchy, remove it.
        if (node->getParent()) {
            node->getParent()->removeChild(node.get());
        }

        // Link the new node into the end of our list.
        if (_lastNode) {
            _lastNode->_nextSibling = node;
            node->_prevSibling = _lastNode.get();
            _lastNode = node;
        } else {
            _firstNode = _lastNode = node;
        }

        node->_scene = this;

        ++_nodeCount;

        // If we don't have an active camera set, then check for one and set it.
        if (_activeCamera == nullptr) {
            if (const CameraPtr& camera = node->getCameraPtr())
                setActiveCamera(camera);
        }
    }

    //----------------------------------------------------------------------------
    void Scene::removeNode(Node* node) noexcept {
        assert(node);

        if (node->_scene != this)
            return;

        // Find the shared_ptr for this node
        NodePtr nodePtr;
        if (_firstNode.get() == node) {
            nodePtr = _firstNode;
            _firstNode = node->_nextSibling;
        } else {
            for (NodePtr n = _firstNode; n != nullptr; n = n->_nextSibling) {
                if (n->_nextSibling.get() == node) {
                    nodePtr = n->_nextSibling;
                    break;
                }
            }
        }

        if (_lastNode.get() == node) {
            // Find new last node
            if (_firstNode) {
                NodePtr n = _firstNode;
                while (n->_nextSibling && n->_nextSibling.get() != node)
                    n = n->_nextSibling;
                _lastNode = n;
            } else {
                _lastNode.reset();
            }
        }

        node->remove();
        node->_scene = nullptr;

        --_nodeCount;
        // nodePtr will be released when it goes out of scope
    }

    //----------------------------------------------------------------------------
    void Scene::removeAllNodes() noexcept {
        while (_firstNode) {
            removeNode(_firstNode.get());
        }
    }

    //----------------------------------------------------------------------------
    void Scene::setActiveCamera(const CameraPtr& camera) noexcept {
        if (_activeCamera == camera)
            return;

        // Keep the previous camera alive until its observers have heard of the change.
        const CameraPtr previous = std::exchange(_activeCamera, camera);
        notifyActiveCameraObservers(previous.get(), _activeCamera);
    }

    //----------------------------------------------------------------------------
    static std::vector<Scene::ActiveCameraObserver>& activeCameraObservers() noexcept {
        static std::vector<Scene::ActiveCameraObserver> observers;
        return observers;
    }

    //----------------------------------------------------------------------------
    void Scene::addActiveCameraObserver(ActiveCameraObserver observer) noexcept {
        activeCameraObservers().push_back(observer);
    }

    //----------------------------------------------------------------------------
    void Scene::notifyActiveCameraObservers(Camera* previous, const CameraPtr& current) noexcept {
        for (ActiveCameraObserver observer : activeCameraObservers())
            observer(*this, previous, current);
    }

    //----------------------------------------------------------------------------
    void Scene::bindAudioListenerToCamera(bool bind) noexcept {
        if (_bindAudioListenerToCamera != bind) {
            _bindAudioListenerToCamera = bind;
            notifyActiveCameraObservers(_activeCamera.get(), _activeCamera);
        }
    }

    //----------------------------------------------------------------------------
    void Scene::setAmbientColor(float red, float green, float blue) noexcept {
        _ambientColor.set(red, green, blue);
    }

    //----------------------------------------------------------------------------
    void Scene::update(float elapsedTime) noexcept {
        for (Node* node = getFirstNode(); node != nullptr; node = node->getNextSibling()) {
            if (node->isEnabled())
                node->update(elapsedTime);
        }
    }

    //----------------------------------------------------------------------------
    void Scene::reset() noexcept {
        _nextItr = nullptr;
        _nextReset = true;
    }

    //----------------------------------------------------------------------------
    Node* Scene::getNext() noexcept {
        if (_nextReset) {
            _nextItr = findNextVisibleSibling(getFirstNode());
            _nextReset = false;
        } else if (_nextItr) {
            Node* node = findNextVisibleSibling(_nextItr->getFirstChild());
            if (node == nullptr) {
                node = findNextVisibleSibling(_nextItr->getNextSibling());
                if (node == nullptr) {
                    // Find first parent with a sibling
                    node = _nextItr->getParent();
                    while (node && (!findNextVisibleSibling(node->getNextSibling()))) {
                        node = node->getParent();
                    }
                    if (node) {
                        node = findNextVisibleSibling(node->getNextSibling());
                    }
                }
            }
            _nextItr = node;
        }
        return _nextItr;
    }

    //----------------------------------------------------------------------------
    Node* Scene::findNextVisibleSibling(Node* node) noexcept {
        while (node != nullptr && !isNodeVisible(node)) {
            node = node->getNextSibling();
        }
        return node;
    }

    //----------------------------------------------------------------------------
    bool Scene::isNodeVisible(Node* node) noexcept {
        if (!node->isEnabled())
            return false;

        if (node->getDrawable() || node->getLight() || node->getCamera()) {
            return true;
        } else {
            return node->getBoundingSphere().intersects(_activeCamera->getFrustum());
        }
    }

}  // namespace OnePlay::Scenes

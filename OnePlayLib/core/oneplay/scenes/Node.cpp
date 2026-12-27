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
#include <oneplay/framework/Game.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/HeightFieldDrawable.h>
#include <oneplay/scenes/Joint.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;

// Node dirty flags
static constexpr auto kNodeDirtyWorld = 1;
static constexpr auto kNodeDirtyBounds = 2;
static constexpr auto kNodeDirtyHierarchy = 4;
static constexpr auto kNodeDirtyAll = kNodeDirtyWorld | kNodeDirtyBounds | kNodeDirtyHierarchy;

namespace OnePlay::Scenes {

    //----------------------------------------------------------------------------
    NodePtr Node::create(const std::string& id) noexcept {
        return std::make_shared<Node>(Core::FactoryKey<Node>{}, id);
    }

    //----------------------------------------------------------------------------
    Node::Node(const std::string& id) noexcept : _id(id), _dirtyBits(kNodeDirtyAll) {}

    //----------------------------------------------------------------------------
    Node::~Node() {
        removeAllChildren();
        if (_drawable) {
            _drawable->setNode(nullptr);
        }
        _drawable = nullptr;

        if (_camera)
            _camera->setNode(nullptr);
        if (_light)
            _light->setNode(nullptr);

        // Tell each component it is detached; they may need the node until then.
        std::vector<NodeComponentPtr> components = std::move(_components);
        for (const auto& component : components)
            component->attachedTo(nullptr);
    }

    //----------------------------------------------------------------------------
    void Node::addChild(const NodePtr& child) noexcept {
        assert(child);

        if (child->_parent == this) {
            // This node is already present in our hierarchy
            return;
        }

        // If the item belongs to another hierarchy, remove it first.
        if (child->_parent) {
            child->_parent->removeChild(child.get());
        } else if (child->_scene) {
            child->_scene->removeNode(child.get());
        }

        // Add child to the end of the list.
        // NOTE: This is different than the original behavior which inserted nodes
        // into the beginning of the list. Although slightly slower to add to the
        // end of the list, it makes scene traversal and drawing order more
        // predictable, so I've changed it.
        if (_firstChild) {
            NodePtr n = _firstChild;
            while (n->_nextSibling)
                n = n->_nextSibling;
            n->_nextSibling = child;
            child->_prevSibling = n.get();
        } else {
            _firstChild = child;
        }
        child->_parent = this;
        ++_childCount;
        setBoundsDirty();

        if (_dirtyBits & kNodeDirtyHierarchy) {
            hierarchyChanged();
        }
    }

    //----------------------------------------------------------------------------
    void Node::removeChild(Node* child) noexcept {
        if (child == nullptr || child->_parent != this) {
            // The child is not in our hierarchy.
            return;
        }

        // Find the shared_ptr for this child
        NodePtr childPtr;
        if (_firstChild.get() == child) {
            childPtr = _firstChild;
        } else {
            for (NodePtr n = _firstChild; n != nullptr; n = n->_nextSibling) {
                if (n->_nextSibling.get() == child) {
                    childPtr = n->_nextSibling;
                    break;
                }
            }
        }

        if (!childPtr)
            return;

        // Call remove on the child.
        child->remove();
        // childPtr will be released when it goes out of scope
    }

    //----------------------------------------------------------------------------
    void Node::removeAllChildren() noexcept {
        _dirtyBits &= ~kNodeDirtyHierarchy;
        while (_firstChild) {
            removeChild(_firstChild.get());
        }
        _dirtyBits |= kNodeDirtyHierarchy;
        hierarchyChanged();
    }

    //----------------------------------------------------------------------------
    void Node::remove() noexcept {
        // Re-link our neighbours.
        if (_prevSibling) {
            _prevSibling->_nextSibling = _nextSibling;
        }
        if (_nextSibling) {
            _nextSibling->_prevSibling = _prevSibling;
        }
        // Update our parent.
        Node* parent = _parent;
        if (parent) {
            if (_firstChild && parent->_firstChild.get() == this) {
                // This shouldn't happen - we're checking _firstChild which is wrong
            }
            if (parent->_firstChild.get() == this) {
                parent->_firstChild = _nextSibling;
            }
            --parent->_childCount;
        }
        _nextSibling.reset();
        _prevSibling = nullptr;
        _parent = nullptr;

        if (parent && parent->_dirtyBits & kNodeDirtyHierarchy) {
            parent->hierarchyChanged();
        }
    }

    //----------------------------------------------------------------------------
    Node* Node::getRootNode() const noexcept {
        Node* n = const_cast<Node*>(this);
        while (n->getParent()) {
            n = n->getParent();
        }
        return n;
    }

    //----------------------------------------------------------------------------
    Node* Node::findNode(std::string_view id, FindOptions options) const noexcept {
        return findNode(id, options, false);
    }

    //----------------------------------------------------------------------------
    Node* Node::findNode(std::string_view id, FindOptions options, bool skipSkin) const noexcept {
        const auto [recursive, exactMatch] = options;
        // If not skipSkin hierarchy, try searching the skin hierarchy
        if (!skipSkin) {
            // If the drawable is a model with a mesh skin, search the skin's hierarchy as well.
            Node* rootNode = nullptr;
            Model* model = getDrawableAs<Model>();
            if (model) {
                // Check the branchNode of the model's skin.
                if (model->getSkin() != nullptr && (rootNode = model->getSkin()->_rootNode.get()) != nullptr) {
                    if ((exactMatch && rootNode->_id == id) || (!exactMatch && rootNode->_id.find(id) == 0))
                        return rootNode;

                    Node* match = rootNode->findNode(id, {.exactMatch = exactMatch}, true);
                    if (match) {
                        return match;
                    }
                }
            }
        }
        // Search immediate children first.
        for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
            // Does this child's ID match?
            if ((exactMatch && child->_id == id) || (!exactMatch && child->_id.find(id) == 0)) {
                return child;
            }
        }
        // Recurse.
        if (recursive) {
            for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
                Node* match = child->findNode(id, {.exactMatch = exactMatch}, skipSkin);
                if (match) {
                    return match;
                }
            }
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    unsigned int Node::findNodes(const std::string& id, std::vector<Node*>& nodes, FindOptions options) const noexcept {
        return findNodes(id, nodes, options, false);
    }

    //----------------------------------------------------------------------------
    unsigned int Node::findNodes(const std::string& id, std::vector<Node*>& nodes, FindOptions options,
                                 bool skipSkin) const noexcept {
        const auto [recursive, exactMatch] = options;
        // If the drawable is a model with a mesh skin, search the skin's hierarchy as well.
        unsigned int count = 0;

        if (!skipSkin) {
            Node* rootNode = nullptr;
            Model* model = getDrawableAs<Model>();
            if (model) {
                // Check the branchNode of the model's skin.
                if (model->getSkin() != nullptr && (rootNode = model->getSkin()->_rootNode.get()) != nullptr) {
                    if ((exactMatch && rootNode->_id == id) || (!exactMatch && rootNode->_id.find(id) == 0)) {
                        nodes.push_back(rootNode);
                        ++count;
                    }
                    count += rootNode->findNodes(id, nodes, options, true);
                }
            }
        }

        // Search immediate children first.
        for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
            // Does this child's ID match?
            if ((exactMatch && child->_id == id) || (!exactMatch && child->_id.find(id) == 0)) {
                nodes.push_back(child);
                ++count;
            }
        }
        // Recurse.
        if (recursive) {
            for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
                count += child->findNodes(id, nodes, options, skipSkin);
            }
        }

        return count;
    }

    //----------------------------------------------------------------------------
    Scene* Node::getScene() const noexcept {
        if (_scene)
            return _scene;

        // Search our parent for the scene
        if (_parent) {
            Scene* scene = _parent->getScene();
            if (scene)
                return scene;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool Node::hasTag(const std::string& name) const noexcept {
        return (_tags ? _tags->find(name) != _tags->end() : false);
    }

    //----------------------------------------------------------------------------
    const std::string& Node::getTag(const std::string& name) const noexcept {
        if (!_tags)
            return emptyString();

        std::map<std::string, std::string>::const_iterator itr = _tags->find(name);
        return (itr == _tags->end() ? emptyString() : itr->second);
    }

    //----------------------------------------------------------------------------
    void Node::setTag(const std::string& name, const std::string& value) noexcept {
        // Setting tag
        if (_tags == nullptr) {
            _tags = std::make_unique<std::map<std::string, std::string>>();
        }
        (*_tags)[name] = value;
    }

    //----------------------------------------------------------------------------
    void Node::removeTag(const std::string& name) noexcept {
        // Removing tag
        if (_tags) {
            _tags->erase(name);
            if (_tags->size() == 0) {
                _tags.reset();
            }
        }
    }

    //----------------------------------------------------------------------------
    void Node::setEnabled(bool enabled) noexcept {
        if (_enabled != enabled) {
            for (const auto& component : _components)
                component->nodeEnabledChanged(enabled);
            _enabled = enabled;
        }
    }

    //----------------------------------------------------------------------------
    bool Node::isEnabledInHierarchy() const noexcept {
        if (!_enabled)
            return false;

        Node* node = _parent;
        while (node) {
            if (!node->_enabled) {
                return false;
            }
            node = node->_parent;
        }
        return true;
    }

    //----------------------------------------------------------------------------
    void Node::update(float elapsedTime) noexcept {
        for (Node* node = getFirstChild(); node != nullptr; node = node->getNextSibling()) {
            if (node->isEnabled()) {
                node->update(elapsedTime);
            }
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getWorldMatrix() const noexcept {
        if (_dirtyBits & kNodeDirtyWorld) {
            // Clear our dirty flag immediately to prevent this block from being entered if our
            // parent calls our getWorldMatrix() method as a result of the following calculations.
            _dirtyBits &= ~kNodeDirtyWorld;

            if (!isStatic()) {
                // If we have a parent, multiply our parent world transform by our local
                // transform to obtain our final resolved world transform.
                Node* parent = getParent();
                const bool drivenByComponent = std::ranges::any_of(_components, [](const auto& c) {
                    return c->drivesWorldTransform();
                });
                if (parent && !drivenByComponent) {
                    Matrix::multiply(parent->getWorldMatrix(), getMatrix(), &_world);
                } else {
                    _world = getMatrix();
                }

                // Our world matrix was just updated, so call getWorldMatrix() on all child nodes
                // to force their resolved world matrices to be updated.
                for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
                    std::ignore = child->getWorldMatrix();
                }
            }
        }
        return _world;
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getWorldViewMatrix() const noexcept {
        static Matrix worldView;
        Matrix::multiply(getViewMatrix(), getWorldMatrix(), &worldView);
        return worldView;
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getInverseTransposeWorldViewMatrix() const noexcept {
        static Matrix invTransWorldView;
        Matrix::multiply(getViewMatrix(), getWorldMatrix(), &invTransWorldView);
        std::ignore = invTransWorldView.invert();
        invTransWorldView.transpose();
        return invTransWorldView;
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getInverseTransposeWorldMatrix() const noexcept {
        static Matrix invTransWorld;
        invTransWorld = getWorldMatrix();
        std::ignore = invTransWorld.invert();
        invTransWorld.transpose();
        return invTransWorld;
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getViewMatrix() const noexcept {
        Scene* scene = getScene();
        Camera* camera = scene ? scene->getActiveCamera() : nullptr;
        if (camera) {
            return camera->getViewMatrix();
        } else {
            return Matrix::identity();
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getInverseViewMatrix() const noexcept {
        Scene* scene = getScene();
        Camera* camera = scene ? scene->getActiveCamera() : nullptr;
        if (camera) {
            return camera->getInverseViewMatrix();
        } else {
            return Matrix::identity();
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getProjectionMatrix() const noexcept {
        Scene* scene = getScene();
        Camera* camera = scene ? scene->getActiveCamera() : nullptr;
        if (camera) {
            return camera->getProjectionMatrix();
        } else {
            return Matrix::identity();
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getViewProjectionMatrix() const noexcept {
        Scene* scene = getScene();
        Camera* camera = scene ? scene->getActiveCamera() : nullptr;
        if (camera) {
            return camera->getViewProjectionMatrix();
        } else {
            return Matrix::identity();
        }
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getInverseViewProjectionMatrix() const noexcept {
        Scene* scene = getScene();
        Camera* camera = scene ? scene->getActiveCamera() : nullptr;
        if (camera) {
            return camera->getInverseViewProjectionMatrix();
        }
        return Matrix::identity();
    }

    //----------------------------------------------------------------------------
    const Matrix& Node::getWorldViewProjectionMatrix() const noexcept {
        // Always re-calculate worldViewProjection matrix since it's extremely difficult
        // to track whether the camera has changed (it may frequently change every frame).
        static Matrix worldViewProj;
        Matrix::multiply(getViewProjectionMatrix(), getWorldMatrix(), &worldViewProj);
        return worldViewProj;
    }

    //----------------------------------------------------------------------------
    Vector3 Node::getTranslationWorld() const noexcept {
        Vector3 translation;
        getWorldMatrix().getTranslation(&translation);
        return translation;
    }

    //----------------------------------------------------------------------------
    Vector3 Node::getTranslationView() const noexcept {
        Vector3 translation;
        getWorldMatrix().getTranslation(&translation);
        getViewMatrix().transformPoint(&translation);
        return translation;
    }

    //----------------------------------------------------------------------------
    Vector3 Node::getForwardVectorView() const noexcept {
        Vector3 vector = getWorldMatrix().getForwardVector();
        getViewMatrix().transformVector(&vector);
        return vector;
    }

    //----------------------------------------------------------------------------
    Vector3 Node::getActiveCameraTranslationWorld() const noexcept {
        Scene* scene = getScene();
        if (scene) {
            Camera* camera = scene->getActiveCamera();
            if (camera) {
                Node* cameraNode = camera->getNode();
                if (cameraNode) {
                    return cameraNode->getTranslationWorld();
                }
            }
        }
        return Vector3::zero();
    }

    //----------------------------------------------------------------------------
    Vector3 Node::getActiveCameraTranslationView() const noexcept {
        Scene* scene = getScene();
        if (scene) {
            Camera* camera = scene->getActiveCamera();
            if (camera) {
                Node* cameraNode = camera->getNode();
                if (cameraNode) {
                    return cameraNode->getTranslationView();
                }
            }
        }
        return Vector3::zero();
    }

    //----------------------------------------------------------------------------
    void Node::hierarchyChanged() noexcept {
        // When our hierarchy changes our world transform is affected, so we must dirty it.
        _dirtyBits |= kNodeDirtyHierarchy;
        transformChanged();
    }

    //----------------------------------------------------------------------------
    void Node::transformChanged() noexcept {
        // Our local transform was changed, so mark our world matrices dirty.
        _dirtyBits |= kNodeDirtyWorld | kNodeDirtyBounds;

        // A listener may release this node, or the child it hears from: each is held while it is used.
        const NodePtr self = _firstChild ? weak_from_this().lock() : nullptr;

        // Notify our children that their transform has also changed (since transforms are
        // inherited). When a listener removes the child, the walk ends: removing it has already
        // notified the others.
        for (NodePtr n = _firstChild; n != nullptr && n->_parent == this; n = n->_nextSibling) {
            if (Transform::isTransformChangedSuspended()) {
                // If the DIRTY_NOTIFY bit is not set
                if (!n->isDirty(Transform::DIRTY_NOTIFY)) {
                    n->transformChanged();
                    suspendTransformChange(n.get());
                }
            } else {
                n->transformChanged();
            }
        }
        Transform::transformChanged();
    }

    //----------------------------------------------------------------------------
    void Node::setBoundsDirty() noexcept {
        // Mark ourself and our parent nodes as dirty
        _dirtyBits |= kNodeDirtyBounds;

        // Mark our parent bounds as dirty as well
        if (_parent)
            _parent->setBoundsDirty();
    }

    //----------------------------------------------------------------------------
    Animation* Node::getAnimation(std::string_view id) const noexcept {
        Animation* animation = ((AnimationTarget*)this)->getAnimation(id);
        if (animation)
            return animation;

        // See if this node has a model, then drill down.
        Model* model = getDrawableAs<Model>();
        if (model) {
            // Check to see if there's any animations with the ID on the joints.
            MeshSkin* skin = model->getSkin();
            if (skin) {
                Node* rootNode = skin->_rootNode.get();
                if (rootNode) {
                    animation = rootNode->getAnimation(id);
                    if (animation)
                        return animation;
                }
            }

            // Check to see if any of the model's material parameter's has an animation
            // with the given ID.
            Material* material = model->getMaterial();
            if (material) {
                // How to access material parameters? hidden on the Material::RenderState.
                auto itr = std::ranges::find_if(material->_parameters, [&](const MaterialParameterPtr& param) {
                    assert(param);
                    animation = param->getAnimation(id);
                    return animation != nullptr;
                });

                if (itr != material->_parameters.end())
                    return animation;
            }
        }

        // Look through the drawable's own parts (a form's controls, say) for animations.
        if (_drawable) {
            animation = _drawable->findAnimation(id);
            if (animation)
                return animation;
        }

        // Look through this node's children for an animation with the specified ID.
        for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
            animation = child->getAnimation(id);
            if (animation)
                return animation;
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    void Node::setCamera(const CameraPtr& camera) noexcept {
        if (_camera == camera)
            return;

        if (_camera) {
            _camera->setNode(nullptr);
        }

        _camera = camera;

        if (_camera) {
            _camera->setNode(this);
        }
    }

    //----------------------------------------------------------------------------
    void Node::setLight(const LightPtr& light) noexcept {
        if (_light == light)
            return;

        if (_light) {
            _light->setNode(nullptr);
        }

        _light = light;

        if (_light) {
            _light->setNode(this);
        }

        setBoundsDirty();
    }

    //----------------------------------------------------------------------------
    void Node::setDrawable(Drawable* drawable) noexcept {
        setDrawableInternal(drawable, nullptr);
    }

    //----------------------------------------------------------------------------
    void Node::setDrawableInternal(Drawable* drawable, DrawablePtr holder) noexcept {
        if (_drawable != drawable) {
            if (_drawable) {
                _drawable->setNode(nullptr);
            }

            _drawable = drawable;
            _drawableHolder = std::move(holder);

            if (_drawable) {
                _drawable->setNode(this);
            }
        }
        setBoundsDirty();
    }

    //----------------------------------------------------------------------------
    const BoundingSphere& Node::getBoundingSphere() const noexcept {
        if (!(_dirtyBits & kNodeDirtyBounds))
            return _bounds;
        _dirtyBits &= ~kNodeDirtyBounds;

        // The node's own bounds in world space: its drawable's, and a point light's reach. (Spot
        // lights add no bounds yet.)
        std::optional<BoundingSphere> bounds = _drawable ? _drawable->getWorldBoundingSphere() : std::nullopt;
        if (_light && _light->getLightType() == Light::POINT) {
            BoundingSphere reach(Vector3::zero(), _light->getRange());
            reach.transform(getWorldMatrix());
            if (bounds)
                bounds->merge(reach);
            else
                bounds = reach;
        }

        if (bounds) {
            _bounds = *bounds;
        } else {
            // Empty: a sphere of no radius at the node's world translation.
            getWorldMatrix().getTranslation(&_bounds.center);
            _bounds.radius = 0;
        }

        // Merge this world-space bounding sphere with the children's.
        bool empty = !bounds;
        for (Node* n = getFirstChild(); n != nullptr; n = n->getNextSibling()) {
            const BoundingSphere& childSphere = n->getBoundingSphere();
            if (childSphere.isEmpty())
                continue;
            if (empty)
                _bounds.set(childSphere);
            else
                _bounds.merge(childSphere);
            empty = false;
        }

        return _bounds;
    }

    //----------------------------------------------------------------------------
    NodePtr Node::clone() const noexcept {
        NodeCloneContext context;
        return cloneRecursive(context);
    }

    //----------------------------------------------------------------------------
    NodePtr Node::cloneSingleNode(NodeCloneContext& context) const noexcept {
        NodePtr copy = Node::create(getId());
        context.registerClonedNode(this, copy);
        cloneInto(copy.get(), context);
        return copy;
    }

    //----------------------------------------------------------------------------
    NodePtr Node::cloneRecursive(NodeCloneContext& context) const noexcept {
        NodePtr copy = cloneSingleNode(context);
        assert(copy);

        // Add child nodes
        for (Node* child = getFirstChild(); child != nullptr; child = child->getNextSibling()) {
            NodePtr childCopy = child->cloneRecursive(context);
            assert(childCopy);
            copy->addChild(childCopy);
        }

        return copy;
    }

    //----------------------------------------------------------------------------
    void Node::cloneInto(Node* node, NodeCloneContext& context) const noexcept {
        assert(node);

        Transform::cloneInto(node, context);

        if (Drawable* drawable = getDrawable()) {
            if (auto clonedDrawable = drawable->cloneDrawable(context)) {
                node->setDrawable(clonedDrawable);
            }
        }
        if (Camera* camera = getCamera()) {
            CameraPtr clone = camera->clone(context);
            node->setCamera(clone);
        }
        if (Light* light = getLight()) {
            LightPtr clone = light->clone(context);
            node->setLight(clone);
        }
        for (const auto& component : _components) {
            if (NodeComponentPtr clone = component->cloneFor(*node, context))
                node->addComponent(clone);
        }
        if (_tags) {
            node->_tags = std::make_unique<std::map<std::string, std::string>>(*_tags);
        }

        node->_enabled = _enabled;
        node->_world = _world;
        node->_bounds = _bounds;
    }

    //----------------------------------------------------------------------------
    void Node::addComponent(NodeComponentPtr component) noexcept {
        assert(component);
        removeComponent(component->getComponentTypeId());
        _components.push_back(component);
        component->attachedTo(this);
    }

    //----------------------------------------------------------------------------
    void Node::removeComponent(Core::TypeId typeId) noexcept {
        auto found = std::ranges::find_if(_components, [typeId](const auto& c) {
            return c->getComponentTypeId() == typeId;
        });
        if (found == _components.end())
            return;

        // Keep the component alive while it is told it is detached.
        NodeComponentPtr component = *found;
        _components.erase(found);
        component->attachedTo(nullptr);
    }

    //----------------------------------------------------------------------------
    bool Node::isStatic() const noexcept {
        return std::ranges::any_of(_components, [](const auto& c) {
            return c->makesNodeStatic();
        });
    }

    //----------------------------------------------------------------------------
    NodeComponent* Node::findComponent(Core::TypeId typeId) const noexcept {
        for (const auto& component : _components) {
            if (component->getComponentTypeId() == typeId)
                return component.get();
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    AnimationPtr NodeCloneContext::findClonedAnimation(const Animation* animation) noexcept {
        assert(animation);

        auto it = _clonedAnimations.find(animation);
        return it != _clonedAnimations.end() ? it->second : nullptr;
    }

    //----------------------------------------------------------------------------
    void NodeCloneContext::registerClonedAnimation(const Animation* original, const AnimationPtr& clone) noexcept {
        assert(original);
        assert(clone);

        _clonedAnimations[original] = clone;
    }

    //----------------------------------------------------------------------------
    NodePtr NodeCloneContext::findClonedNode(const Node* node) noexcept {
        assert(node);

        auto it = _clonedNodes.find(node);
        return it != _clonedNodes.end() ? it->second : nullptr;
    }

    //----------------------------------------------------------------------------
    void NodeCloneContext::registerClonedNode(const Node* original, const NodePtr& clone) noexcept {
        assert(original);
        assert(clone);

        _clonedNodes[original] = clone;
    }

}  // namespace OnePlay::Scenes

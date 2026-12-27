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
#include <oneplay/graphics/Light.h>
#include <oneplay/scenes/Bundle.h>
#include <oneplay/scenes/SceneLoader.h>

#include <charconv>
#include <deque>

namespace {
    LOG_DECLARE_MODULE(SceneLoader);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;

namespace OnePlay::Scenes {

    //----------------------------------------------------------------------------
    // Utility functions (shared with Properties).
    extern void calculateNamespacePath(const std::string& urlString, std::string& fileString,
                                       std::vector<std::string>& namespacePath) noexcept;

    //----------------------------------------------------------------------------
    extern Properties* getPropertiesFromNamespacePath(Properties* properties,
                                                      const std::vector<std::string>& namespacePath) noexcept;

    //----------------------------------------------------------------------------
    // Loaders the optional modules registered. A deque, so pointers to loaders stay valid as more are
    // added.
    static std::deque<SceneLoader::NodePropertyLoader>& nodePropertyLoaders() noexcept {
        static std::deque<SceneLoader::NodePropertyLoader> loaders;
        return loaders;
    }

    //----------------------------------------------------------------------------
    void SceneLoader::addNodePropertyLoader(NodePropertyLoader loader) noexcept {
        assert(loader.load);
        nodePropertyLoaders().push_back(std::move(loader));
    }

    //----------------------------------------------------------------------------
    const SceneLoader::NodePropertyLoader* SceneLoader::findNodePropertyLoader(const std::string& name) noexcept {
        for (const auto& loader : nodePropertyLoaders()) {
            if (loader.name == name)
                return &loader;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool SceneLoader::isReadByLoader(const std::string& attribute) noexcept {
        for (const auto& loader : nodePropertyLoaders()) {
            if (std::ranges::find(loader.readsAttributes, attribute) != loader.readsAttributes.end())
                return true;
        }
        return false;
    }

    //----------------------------------------------------------------------------
    static std::deque<SceneLoader::SceneSectionLoader>& sceneSectionLoaders() noexcept {
        static std::deque<SceneLoader::SceneSectionLoader> loaders;
        return loaders;
    }

    //----------------------------------------------------------------------------
    void SceneLoader::addSceneSectionLoader(SceneSectionLoader loader) noexcept {
        assert(loader.load);
        sceneSectionLoaders().push_back(std::move(loader));
    }

    //----------------------------------------------------------------------------
    const SceneLoader::SceneSectionLoader* SceneLoader::findSceneSectionLoader(const std::string& name) noexcept {
        for (const auto& loader : sceneSectionLoaders()) {
            if (loader.name == name)
                return &loader;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    Core::Result<ScenePtr> SceneLoader::load(const std::string& url) noexcept {
        SceneLoader loader;
        return loader.loadInternal(url);
    }

    //----------------------------------------------------------------------------
    Core::Result<ScenePtr> SceneLoader::loadInternal(const std::string& url) noexcept {
        using Core::ErrorCode;
        using Core::fail;

        // Get the file part of the url that we are loading the scene from.
        std::string id;
        splitURL(url, &_path, &id);

        // Load the scene properties from file.
        const Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
        if (!loaded) {
            Log::Error("Failed to load scene file '{}'.", url);
            return fail(loaded.error());
        }
        const std::unique_ptr<Properties>& properties = *loaded;

        // Check if the properties object is valid and has a valid namespace.
        Properties* sceneProperties =
            !properties->getNamespace().empty() ? properties.get() : properties->getNextNamespace();
        if (!sceneProperties || sceneProperties->getNamespace() != "scene") {
            Log::Error("Failed to load scene '{}': the file must hold a 'scene' namespace.", url);
            return fail(ErrorCode::InvalidData);
        }

        // Get the path to the main GPB. A scene without one starts empty; a scene whose GPB is
        // missing is an error, rather than an empty scene.
        if (sceneProperties->exists("path")) {
            _gpbPath = sceneProperties->get<FilePath>("path").value_or(std::string());
            if (_gpbPath.empty()) {
                Log::Error("Scene '{}' is made from '{}', which does not exist.", url,
                           sceneProperties->getString("path"));
                return fail(ErrorCode::FileNotFound);
            }
        }

        // Build the node URL/property and animation reference tables and load the referenced
        // files/store the inline properties objects.
        buildReferenceTables(sceneProperties);
        loadReferencedFiles();

        // Load the main scene data from GPB and apply the global scene properties.
        if (!_gpbPath.empty()) {
            // Load scene from bundle
            Core::Result<ScenePtr> mainScene = loadMainSceneData(sceneProperties);
            if (!mainScene) {
                Log::Error("Failed to load the main scene of '{}' from its bundle.", url);
                return fail(mainScene.error());
            }
            _scene = *std::move(mainScene);
        } else {
            // Create a new empty scene
            _scene = Scene::create(sceneProperties->getId());
        }

        // First apply the node url properties. Following that,
        // apply the normal node properties and create the animations.
        // We apply physics properties after all other node properties
        // so that the transform (SRT) properties get applied before
        // processing physics collision objects.
        applyNodeUrls();
        applyNodeProperties(sceneProperties, SceneNodeProperty::MATERIAL | SceneNodeProperty::LOADER |
                                                 SceneNodeProperty::LIGHT | SceneNodeProperty::CAMERA |
                                                 SceneNodeProperty::ROTATE | SceneNodeProperty::SCALE |
                                                 SceneNodeProperty::TRANSLATE | SceneNodeProperty::ENABLED);
        applyNodeProperties(sceneProperties, SceneNodeProperty::LATE_LOADER);

        // Apply node tags
        for (size_t i = 0, sncount = _sceneNodes.size(); i < sncount; ++i) {
            applyTags(_sceneNodes[i]);
        }

        // Set active camera
        const std::string activeCamera(sceneProperties->getString("activeCamera"));
        if (!activeCamera.empty()) {
            Node* camera = _scene->findNode(activeCamera);
            if (camera && camera->getCamera())
                _scene->setActiveCamera(camera->getCameraPtr());
        }

        // Set ambient and light properties
        if (const std::optional<Vector3> ambient = sceneProperties->get<Vector3>("ambientColor"))
            _scene->setAmbientColor(ambient->x, ambient->y, ambient->z);

        // Create animations for scene
        createAnimations();

        // Load the sections modules registered, such as "physics", now that every node exists.
        sceneProperties->rewind();
        while (Properties* ns = sceneProperties->getNextNamespace()) {
            if (const SceneSectionLoader* loader = findSceneSectionLoader(ns->getNamespace()))
                loader->load(*_scene, *ns);
        }

        return _scene;
    }

    //----------------------------------------------------------------------------
    void SceneLoader::applyTags(SceneNode& sceneNode) noexcept {
        // Apply tags for this scene node
        // Type of std::map<std::string, std::string>
        for (const auto& tag : sceneNode._tags) {
            for (const auto& node : sceneNode._nodes) {
                node->setTag(tag.first, tag.second);
            }
        }

        // Process children
        for (auto& node : sceneNode._children) {
            applyTags(node);
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::addSceneAnimation(const std::string& animationID, const std::string& targetID,
                                        const std::string& url) noexcept {
        // If there is a file that needs to be loaded later, add an
        // empty entry to the properties table to signify it.
        if (url.length() > 0 && _properties.count(url) == 0)
            _properties[url] = nullptr;

        // Add the animation to the list of animations to be resolved later.
        _animations.emplace_back(SceneAnimation(animationID, targetID, url));
    }

    //----------------------------------------------------------------------------
    void SceneLoader::addSceneNodeProperty(SceneNode& sceneNode, SceneNodeProperty::Type type, const std::string& value,
                                           bool supportsUrl, int index, const NodePropertyLoader* loader) noexcept {
        bool isUrl = false;

        if (supportsUrl) {
            // If there is a non-GPB file that needs to be loaded later, add an
            // empty entry to the properties table to signify it.
            if (value.length() > 0 && value.find(".") != std::string::npos && value.find(".gpb") == std::string::npos &&
                _properties.count(value) == 0) {
                isUrl = true;
                _properties[value] = nullptr;
            }
        }

        SceneNodeProperty prop(type, value, index, isUrl, loader);

        // Parse for wildcharacter character (only supported on the URL attribute)
        if (type == SceneNodeProperty::URL) {
            if (value.length() > 1 && value.at(value.length() - 1) == '*') {
                prop._value = value.substr(0, value.length() - 1);
                sceneNode._exactMatch = false;
            }
        }

        // Add the node property to the list of node properties to be resolved later.
        sceneNode._properties.push_back(prop);
    }

    //----------------------------------------------------------------------------
    void SceneLoader::applyNodeProperties(const Properties* sceneProperties,
                                          SceneNodeProperty::Types typeFlags) noexcept {
        for (auto& node : _sceneNodes) {
            applyNodeProperties(node, sceneProperties, typeFlags);
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::applyNodeProperties(SceneNode& sceneNode, const Properties* sceneProperties,
                                          SceneNodeProperty::Types typeFlags) noexcept {
        // Apply properties for this node
        for (size_t i = 0, pcount = sceneNode._properties.size(); i < pcount; ++i) {
            SceneNodeProperty& snp = sceneNode._properties[i];
            if (typeFlags.has(snp._type)) {
                for (auto& node : sceneNode._nodes)
                    applyNodeProperty(sceneNode, node, sceneProperties, snp);
            }
        }

        // Apply properties to child nodes
        for (auto& child : sceneNode._children) {
            applyNodeProperties(child, sceneProperties, typeFlags);
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::applyNodeProperty(SceneNode& sceneNode, Node* node, const Properties* sceneProperties,
                                        const SceneNodeProperty& snp) noexcept {
        const SceneNodeProperty::Types drawableOrLoaded = SceneNodeProperty::MATERIAL | SceneNodeProperty::LOADER |
                                                          SceneNodeProperty::LATE_LOADER | SceneNodeProperty::LIGHT |
                                                          SceneNodeProperty::CAMERA;
        if (drawableOrLoaded.has(snp._type)) {
            // Check to make sure the referenced properties object was loaded properly.
            Properties* p = _properties[snp._value];
            if (!p) {
                Log::Error("The referenced node data at url '{}' failed to load.", snp._value);
                return;
            }
            p->rewind();

            // If the URL didn't specify a particular namespace within the file, pick the first one.
            p = p->getNamespace().length() > 0 ? p : p->getNextNamespace();
            if (!p) {
                Log::Error("The node data at url '{}' is empty.", snp._value);
                return;
            }

            switch (snp._type) {
                case SceneNodeProperty::MATERIAL: {
                    Model* model = node->getDrawableAs<Model>();
                    if (model) {
                        if (const Core::Result<MaterialPtr> material = Material::create(p))
                            model->setMaterial(*material, snp._index);
                    } else {
                        Log::Error("Attempting to set a material on node '{}', which has no model.", sceneNode._nodeID);
                        return;
                    }
                    break;
                }
                case SceneNodeProperty::LOADER:
                case SceneNodeProperty::LATE_LOADER: {
                    const NodePropertyContext context{*_scene, sceneProperties->getNamespace(sceneNode._nodeID)};
                    snp._loader->load(*node, *p, context);
                    break;
                }
                case SceneNodeProperty::LIGHT: {
                    if (auto light = Light::create(p))
                        node->setLight(light);
                    break;
                }
                case SceneNodeProperty::CAMERA: {
                    if (auto camera = Camera::create(p))
                        node->setCamera(camera);
                    break;
                }
                default: Log::Error("Unsupported node property type ({}).", static_cast<int>(snp._type)); break;
            }
        } else {
            // Handle simple types (scale, rotate, translate, enabled)
            switch (snp._type) {
                case SceneNodeProperty::TRANSLATE: {
                    Vector3 t;
                    if (Properties::parseVector3(snp._value, &t))
                        node->translate(t);
                    break;
                }
                case SceneNodeProperty::ROTATE: {
                    Quaternion r;
                    if (Properties::parseAxisAngle(snp._value, &r))
                        node->rotate(r);
                    break;
                }
                case SceneNodeProperty::SCALE: {
                    Vector3 s;
                    if (Properties::parseVector3(snp._value, &s))
                        node->scale(s);
                    break;
                }
                case SceneNodeProperty::ENABLED: node->setEnabled(snp._value.compare("true") == 0); break;
                default: Log::Error("Unsupported node property type ({}).", static_cast<int>(snp._type)); break;
            }
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::applyNodeUrls() noexcept {
        // Apply all URL node properties so that when we go to apply
        // the other node properties, the node is in the scene.
        for (size_t i = 0, count = _sceneNodes.size(); i < count; ++i) {
            applyNodeUrls(_sceneNodes[i], nullptr);
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::applyNodeUrls(SceneNode& sceneNode, Node* parent) noexcept {
        // Iterate backwards over the properties list so we can remove properties as we go
        // without danger of indexing out of bounds.
        bool hasURL = false;
        for (auto it = sceneNode._properties.rbegin(); it != sceneNode._properties.rend(); ++it) {
            const auto& snp = *it;
            if (snp._type != SceneNodeProperty::URL)
                continue;  // skip nodes without urls

            hasURL = true;

            std::string file;
            std::string id;
            splitURL(snp._value, &file, &id);

            if (file.empty()) {
                // The node is from the main GPB and should just be renamed.

                // TODO: Should we do all nodes with this case first to allow users to stitch in nodes
                // with IDs equal to IDs that were in the original GPB file but were changed in the
                // scene file?
                if (sceneNode._exactMatch) {
                    processExactMatchNode(sceneNode, parent, id);
                } else {
                    processPartialMatchNodes(sceneNode, parent, id);
                }
            }
            // An external file was referenced, so load the node(s) from file and then insert it into
            // the scene with the new ID.
            else {
                processExternalFile(sceneNode, parent, file, id);
            }

            // Convert reverse iterator to forward iterator for erase
            auto forward_it = std::next(it).base();
            // Remove the 'url' node property since we are done applying it.
            sceneNode._properties.erase(forward_it);

            // Processed URL property, no need to inspect remaining properties
            break;
        }

        if (!hasURL) {
            // No explicit URL, find the node in the main scene with the existing ID
            Node* node = parent ? parent->findNode(sceneNode._nodeID) : _scene->findNode(sceneNode._nodeID);
            if (node) {
                sceneNode._nodes.push_back(node);
            } else {
                // There is no node in the scene with this ID, so create a new empty node
                NodePtr nodePtr = Node::create(sceneNode._nodeID);
                node = nodePtr.get();
                if (parent)
                    parent->addChild(nodePtr);
                else
                    _scene->addNode(nodePtr);
                sceneNode._nodes.push_back(node);
            }
        }

        // Apply to child nodes
        for (Node* node : sceneNode._nodes) {
            for (auto& child : sceneNode._children) {
                applyNodeUrls(child, node);
            }
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::buildReferenceTables(Properties* sceneProperties) noexcept {
        // Go through the child namespaces of the scene.
        sceneProperties->rewind();
        Properties* ns;
        while ((ns = sceneProperties->getNextNamespace()) != nullptr) {
            if (ns->getNamespace() == "node") {
                if (ns->getId().empty()) {
                    Log::Error("Attempting to load a node without an ID.");
                    continue;
                }

                parseNode(ns, nullptr, _path + "#" + ns->getId() + "/");
            } else if (ns->getNamespace() == "animations") {
                // Load all the animations.
                Properties* animation;
                while ((animation = ns->getNextNamespace()) != nullptr) {
                    if (animation->getNamespace() == "animation") {
                        auto animationID = animation->getId();
                        if (animationID.empty()) {
                            Log::Error("Attempting to load an animation without an ID.");
                            continue;
                        }

                        const std::string url(animation->getString("url"));
                        if (url.empty()) {
                            Log::Error("Attempting to load animation '{}' without a URL.", animationID);
                            continue;
                        }
                        const std::string targetID(animation->getString("target"));
                        if (targetID.empty()) {
                            Log::Error("Attempting to load animation '{}' without a target.", animationID);
                            continue;
                        }

                        addSceneAnimation(animationID, targetID, url);
                    } else {
                        Log::Error("Unsupported child namespace (of 'animations'): {}", ns->getNamespace());
                    }
                }
            } else if (findSceneSectionLoader(ns->getNamespace())) {
                // Loaded after the whole scene, so that it can refer to any node (physics constraints
                // do).
            } else {
                // A build without the module that loads it (physics, say) skips the section.
                Log::Warning("Skipping the unsupported '{}' namespace of the scene.", ns->getNamespace());
            }
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::parseNode(Properties* ns, SceneNode* parent, const std::string& path) noexcept {
        std::string propertyUrl;

        // Add a SceneNode to the end of the list.
        std::vector<SceneNode>& list = parent ? parent->_children : _sceneNodes;
        list.emplace_back(SceneNode());
        SceneNode& sceneNode = list[list.size() - 1];
        sceneNode._nodeID = ns->getId();

        // Parse the node's sub-namespaces.
        Properties* subns;
        while ((subns = ns->getNextNamespace()) != nullptr) {
            if (subns->getNamespace() == "node") {
                parseNode(subns, &sceneNode, path + subns->getId() + "/");
            } else if (subns->getNamespace() == "material") {
                propertyUrl = path + "material/" + std::string(subns->getId());
                addSceneNodeProperty(sceneNode, SceneNodeProperty::MATERIAL, propertyUrl);
                _properties[propertyUrl] = subns;
            } else if (subns->getNamespace() == "light") {
                propertyUrl = path + "light/" + std::string(subns->getId());
                addSceneNodeProperty(sceneNode, SceneNodeProperty::LIGHT, propertyUrl);
                _properties[propertyUrl] = subns;
            } else if (subns->getNamespace() == "camera") {
                propertyUrl = path + "camera/" + std::string(subns->getId());
                addSceneNodeProperty(sceneNode, SceneNodeProperty::CAMERA, propertyUrl);
                _properties[propertyUrl] = subns;
            } else if (subns->getNamespace() == "tags") {
                while (auto property = subns->getNextProperty()) {
                    sceneNode._tags[property->name] = subns->getString();
                }
            } else if (const NodePropertyLoader* loader = findNodePropertyLoader(subns->getNamespace())) {
                propertyUrl = path + subns->getNamespace() + "/" + std::string(subns->getId());
                addSceneNodeProperty(sceneNode, loaderType(*loader), propertyUrl, false, 0, loader);
                _properties[propertyUrl] = subns;
            } else {
                // A build without the module that loads it (particles, say) skips the property.
                Log::Warning("Skipping the unsupported '{}' namespace of node '{}'.", subns->getNamespace(),
                             sceneNode._nodeID);
            }
        }

        // Parse the node's attributes.
        while (auto property = ns->getNextProperty()) {
            const std::string& name = property->name;
            if (name == "url") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::URL, std::string(ns->getString()), true);
            } else if (name.rfind("material", 0) == 0) {
                int materialIndex = -1;
                auto bracketPos = name.find('[');
                if (bracketPos != std::string::npos && name.size() >= bracketPos + 3) {
                    std::string indexString = name.substr(bracketPos + 1, name.size() - bracketPos - 2);
                    const char* first = indexString.data();
                    const char* last = first + indexString.size();
                    int index = 0;
                    if (auto [end, error] = std::from_chars(first, last, index); error == std::errc() && end == last)
                        materialIndex = index;
                    else
                        Log::Warning("Ignoring the invalid material index in '{}'.", name);
                }
                addSceneNodeProperty(sceneNode, SceneNodeProperty::MATERIAL, std::string(ns->getString()), true,
                                     materialIndex);
            } else if (name == "light") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::LIGHT, std::string(ns->getString()), true);
            } else if (name == "camera") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::CAMERA, std::string(ns->getString()), true);
            } else if (name == "translate") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::TRANSLATE, std::string(ns->getString()));
            } else if (name == "rotate") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::ROTATE, std::string(ns->getString()));
            } else if (name == "scale") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::SCALE, std::string(ns->getString()));
            } else if (name == "enabled") {
                addSceneNodeProperty(sceneNode, SceneNodeProperty::ENABLED, std::string(ns->getString()));
            } else if (const NodePropertyLoader* loader = findNodePropertyLoader(name)) {
                addSceneNodeProperty(sceneNode, loaderType(*loader), std::string(ns->getString()), true, 0, loader);
            } else if (!isReadByLoader(name)) {
                // A build without the module that loads it (particles, say) skips the property.
                Log::Warning("Skipping the unsupported property '{}' of node '{}'.", name, sceneNode._nodeID);
            }
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::createAnimations() noexcept {
        // Create the scene animations.
        for (size_t i = 0, count = _animations.size(); i < count; i++) {
            // If the target node doesn't exist in the scene, then we
            // can't do anything so we skip to the next animation.
            Node* node = _scene->findNode(_animations[i]._targetID);
            if (!node) {
                Log::Error(
                    "Attempting to create an animation targeting node '{}', which does not exist "
                    "in the scene.",
                    _animations[i]._targetID);
                continue;
            }

            // Check to make sure the referenced properties object was loaded properly.
            Properties* p = _properties[_animations[i]._url];
            if (!p) {
                Log::Error("The referenced animation data at url '{}' failed to load.", _animations[i]._url);
                continue;
            }

            node->createAnimation(_animations[i]._animationID, p);
        }
    }

    //----------------------------------------------------------------------------
    Core::Result<ScenePtr> SceneLoader::loadMainSceneData(const Properties* sceneProperties) noexcept {
        assert(sceneProperties);

        // Load the main scene from the specified path.
        const Core::Result<BundlePtr> bundle = Bundle::create(_gpbPath);
        if (!bundle) {
            Log::Warning("Failed to load scene GPB file '{}'.", _gpbPath);
            return Core::fail(bundle.error());
        }

        // TODO: Support loading a specific scene from a GPB file using the URL syntax (i.e.
        // "res/scene.gpb#myscene").
        Core::Result<ScenePtr> scene = (*bundle)->loadScene();
        if (!scene)
            Log::Warning("Failed to load scene from '{}'.", _gpbPath);
        return scene;
    }

    //----------------------------------------------------------------------------
    void SceneLoader::loadReferencedFiles() noexcept {
        // Load all referenced properties files.
        // Pair is type of std::map<std::string, Properties*>
        for (auto& pair : _properties) {
            if (pair.second == nullptr) {
                std::string fileString;
                std::vector<std::string> namespacePath;
                calculateNamespacePath(pair.first, fileString, namespacePath);

                // Check if the referenced properties file has already been loaded.
                Properties* properties = nullptr;
                const auto pffIter = _propertiesFromFile.find(fileString);
                if (pffIter != _propertiesFromFile.end()) {
                    properties = pffIter->second.get();
                } else {
                    Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(fileString);
                    if (!loaded) {
                        Log::Warning("Failed to load referenced properties file '{}'.", fileString);
                        continue;
                    }

                    // Add the properties object to the cache, which the loader frees when it is done.
                    properties = loaded->get();
                    _propertiesFromFile.emplace(fileString, *std::move(loaded));
                }

                Properties* p = getPropertiesFromNamespacePath(properties, namespacePath);
                if (!p) {
                    Log::Warning("Failed to load referenced properties from url '{}'.", pair.first);
                    continue;
                }
                pair.second = p;
            }
        }
    }

    //----------------------------------------------------------------------------
    void splitURL(const std::string& url, std::string* file, std::string* id) noexcept {
        if (url.empty())
            return;  // Early exit if the URL is empty.

        id->clear();
        file->clear();

        size_t loc = url.rfind("#");
        if (loc != std::string::npos) {
            *file = url.substr(0, loc);
            *id = url.substr(loc + 1);
        } else {
            *file = url;  // No '#' means the entire URL is the file.
        }

        // Check if the file exists
        if (!file->empty() && FileSystem::fileExists(*file)) {
            // If the file exists, the ID is already set correctly.
            return;
        }

        // If the file does not exist, clear it and set the ID to the original URL
        file->clear();
        *id = url;
    }

    //----------------------------------------------------------------------------
    void SceneLoader::processExactMatchNode(SceneNode& sceneNode, Node* parent, const std::string& id) noexcept {
        Node* node = parent ? parent->findNode(id) : _scene->findNode(id);
        if (node) {
            node->setId(sceneNode._nodeID);
            sceneNode._nodes.push_back(node);
        } else {
            Log::Error("Could not find node '{}' in main scene GPB file.", id);
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::processPartialMatchNodes(SceneNode& sceneNode, Node* parent, const std::string& id) noexcept {
        // Search for nodes using a partial match
        std::vector<Node*> nodes;
        size_t nodeCount = parent ? parent->findNodes(id, nodes, {.exactMatch = false})
                                  : _scene->findNodes(id, nodes, {.exactMatch = false});
        if (nodeCount > 0) {
            for (size_t k = 0; k < nodeCount; ++k) {
                // Construct a new node ID using _nodeID plus the remainder of the partial match.
                Node* node = nodes[k];
                std::string newID(sceneNode._nodeID);
                newID += (node->getId() + std::to_string(id.length()));
                node->setId(newID);
                sceneNode._nodes.push_back(node);
            }
        } else {
            Log::Error("Could not find any nodes matching '{}' in main scene GPB file.", id);
        }
    }

    //----------------------------------------------------------------------------
    void SceneLoader::processExternalFile(SceneNode& sceneNode, Node* parent, const std::string& file,
                                          const std::string& id) noexcept {
        // TODO: Revisit this to determine if we should cache Bundle objects for the duration of the
        // scene load to prevent constantly creating/destroying the same externally referenced bundles
        // each time a url with a file is encountered.
        const Core::Result<BundlePtr> loaded = Bundle::create(file);
        if (loaded) {
            const BundlePtr& tmpBundle = *loaded;
            if (sceneNode._exactMatch) {
                NodePtr nodePtr = tmpBundle->loadNode(id, _scene.get());
                if (nodePtr) {
                    nodePtr->setId(sceneNode._nodeID);
                    if (parent)
                        parent->addChild(nodePtr);
                    else
                        _scene->addNode(nodePtr);
                    sceneNode._nodes.push_back(nodePtr.get());
                } else {
                    Log::Error("Could not load node '{}' from GPB file '{}'.", id, file);
                }
            } else {
                // Search for nodes in the package using a partial match
                size_t objectCount = tmpBundle->getObjectCount();
                size_t matchCount = 0;
                for (size_t k = 0; k < objectCount; ++k) {
                    std::string objid = tmpBundle->getObjectId(k);
                    if (objid.starts_with(id)) {
                        // This object ID matches (starts with).
                        // Try to load this object as a Node.
                        NodePtr nodePtr = tmpBundle->loadNode(objid).value_or(nullptr);
                        if (nodePtr) {
                            // Construct a new node ID using _nodeID plus the remainder of the partial
                            // match.
                            std::string newID(sceneNode._nodeID);
                            newID += (nodePtr->getId() + std::to_string(id.length()));
                            nodePtr->setId(newID);
                            if (parent)
                                parent->addChild(nodePtr);
                            else
                                _scene->addNode(nodePtr);
                            sceneNode._nodes.push_back(nodePtr.get());
                            matchCount++;
                        }
                    }
                }
                if (matchCount == 0) {
                    Log::Error("Could not find any nodes matching '{}' in GPB file '{}'.", id, file);
                }
            }
            // tmpBundle is automatically cleaned up when BundlePtr goes out of scope
        } else {
            Log::Error("Failed to load GPB file '{}' for node stitching.", file);
        }
    }

    //----------------------------------------------------------------------------
    SceneLoader::SceneNodeProperty::SceneNodeProperty(Type type, const std::string& value, int index, bool isUrl,
                                                      const NodePropertyLoader* loader) noexcept
        : _type(type)
        , _value(value)
        , _isUrl(isUrl)
        , _index(index)
        , _loader(loader) {}

}  // namespace OnePlay::Scenes

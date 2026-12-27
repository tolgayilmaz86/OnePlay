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
#include <oneplay/core/Flags.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/scenes/Scene.h>

namespace OnePlay::Scenes {

    /**
     * Defines an internal helper class for loading scenes from .scene files.
     *
     */
    class SceneLoader {
        friend class Scene;

    public:
        /** What a node property loader gets besides the property's definition. */
        struct NodePropertyContext {
            /** The scene being loaded. */
            Scene& scene;
            /** The node's namespace in the .scene file, or nullptr if it has none. */
            const Properties* nodeProperties;
        };

        /**
         * Loads one kind of node property of a .scene file, such as "particle". The core loads
         * materials, lights, cameras and transforms; each optional module adds loaders for its own
         * properties when it is registered (see Framework::registerEngineModules).
         */
        struct NodePropertyLoader {
            /** The property's attribute and child namespace name, such as "particle". */
            std::string name;
            /** Sets the node up from the property's definition. */
            void (*load)(Node& node, Properties& definition, const NodePropertyContext& context) noexcept;
            /**
             * Whether to load the property after the node's transform and its other properties, as
             * collision objects need.
             */
            bool afterOtherProperties{false};
            /** Other node attributes the loader reads itself, which the scene loader then skips. */
            std::vector<std::string> readsAttributes{};
        };

        /** Adds a loader for a kind of node property. Add loaders before loading scenes. */
        static void addNodePropertyLoader(NodePropertyLoader loader) noexcept;

        /**
         * Loads a child namespace of a .scene file's "scene" namespace, such as "physics". It runs
         * after every node and node property is loaded, so it can refer to any node.
         */
        struct SceneSectionLoader {
            /** The namespace name, such as "physics". */
            std::string name;
            /** Loads the section into the scene. */
            void (*load)(Scene& scene, Properties& section) noexcept;
        };

        /** Adds a loader for a kind of scene section. Add loaders before loading scenes. */
        static void addSceneSectionLoader(SceneSectionLoader loader) noexcept;

    private:
        /**
         * Loads a scene using the data from the Properties object defined at the specified URL,
         * where the URL is of the format
         * "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>" (and
         * "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param url The URL pointing to the Properties object defining the scene.
         *
         * @return The scene, or why it could not be loaded; see Scene::load.
         */
        [[nodiscard]] static Core::Result<ScenePtr> load(const std::string& url) noexcept;

        /**
         * Helper structures and functions for SceneLoader::load(const char*).
         */
        struct SceneAnimation {
            SceneAnimation(const std::string& animationID, const std::string& targetID, std::string url) noexcept
                : _animationID(animationID)
                , _targetID(targetID)
                , _url(url) {}

            std::string _animationID;
            std::string _targetID;
            std::string _url;
        };

        struct SceneNodeProperty {
            enum class Type : std::uint32_t {
                MATERIAL = 2,
                LIGHT = 16,
                CAMERA = 32,
                TRANSLATE = 128,
                ROTATE = 256,
                SCALE = 512,
                URL = 1024,
                ENABLED = 32768,
                // A property that a registered NodePropertyLoader loads, before or after the others.
                LOADER = 65536,
                LATE_LOADER = 131072
            };
            using enum Type;

            /** A set of node property types. */
            using Types = Core::Flags<Type>;

            [[nodiscard]] friend constexpr Types operator|(Type a, Type b) noexcept {
                return Types(a) | b;
            }

            SceneNodeProperty(Type type, const std::string& value, int index, bool isUrl,
                              const NodePropertyLoader* loader = nullptr) noexcept;

            Type _type;
            std::string _value{};
            bool _isUrl{false};
            int _index{0};
            const NodePropertyLoader* _loader{nullptr};
        };

        struct SceneNode {
            SceneNode() = default;

            std::string _nodeID{};
            bool _exactMatch{true};
            Properties* _namespace{nullptr};
            std::vector<Node*> _nodes{};         // list of nodes sharing properties defined in this SceneNode
            std::vector<SceneNode> _children{};  // list of unique child nodes
            std::vector<SceneNodeProperty> _properties{};
            std::map<std::string, std::string> _tags{};
        };

        SceneLoader() = default;

        [[nodiscard]] Core::Result<ScenePtr> loadInternal(const std::string& url) noexcept;

        void applyTags(SceneNode& sceneNode) noexcept;

        void addSceneAnimation(const std::string& animationID, const std::string& targetID,
                               const std::string& url) noexcept;

        void addSceneNodeProperty(SceneNode& sceneNode, SceneNodeProperty::Type type,
                                  const std::string& value = kEmptyString, bool supportsUrl = false, int index = 0,
                                  const NodePropertyLoader* loader = nullptr) noexcept;

        /** Returns the registered loader for a scene section, or nullptr. */
        [[nodiscard]] static const SceneSectionLoader* findSceneSectionLoader(const std::string& name) noexcept;

        /** Returns the registered loader for a node property, or nullptr. */
        [[nodiscard]] static const NodePropertyLoader* findNodePropertyLoader(const std::string& name) noexcept;

        /** Whether a registered loader reads the node attribute itself. */
        [[nodiscard]] static bool isReadByLoader(const std::string& attribute) noexcept;

        /** The property type a loader's properties get: LOADER, or LATE_LOADER. */
        [[nodiscard]] static SceneNodeProperty::Type loaderType(const NodePropertyLoader& loader) noexcept {
            return loader.afterOtherProperties ? SceneNodeProperty::LATE_LOADER : SceneNodeProperty::LOADER;
        }

        void applyNodeProperties(const Properties* sceneProperties, SceneNodeProperty::Types typeFlags) noexcept;

        void applyNodeProperties(SceneNode& sceneNode, const Properties* sceneProperties,
                                 SceneNodeProperty::Types typeFlags) noexcept;

        void applyNodeProperty(SceneNode& sceneNode, Node* node, const Properties* sceneProperties,
                               const SceneNodeProperty& snp) noexcept;
        /**
         * @brief Applies or updates URLs for nodes.
         */
        void applyNodeUrls() noexcept;

        void applyNodeUrls(SceneNode& sceneNode, Node* parent) noexcept;

        void buildReferenceTables(Properties* sceneProperties) noexcept;

        void parseNode(Properties* ns, SceneNode* parent, const std::string& path) noexcept;

        void calculateNodesWithMeshRigidBodies(const Properties* sceneProperties) noexcept;

        void createAnimations() noexcept;

        [[nodiscard]] Core::Result<ScenePtr> loadMainSceneData(const Properties* sceneProperties) noexcept;

        void loadReferencedFiles() noexcept;

        void processExactMatchNode(SceneNode& sceneNode, Node* parent, const std::string& id) noexcept;

        void processPartialMatchNodes(SceneNode& sceneNode, Node* parent, const std::string& id) noexcept;

        void processExternalFile(SceneNode& sceneNode, Node* parent, const std::string& file,
                                 const std::string& id) noexcept;

        std::map<std::string, std::unique_ptr<Properties>> _propertiesFromFile;  // The properties of each file.
        std::map<std::string, Properties*> _properties;  // Holds the properties object for a given URL.
        std::vector<SceneAnimation> _animations;         // Holds the animations declared in the .scene file.
        std::vector<SceneNode> _sceneNodes;              // Holds all the nodes+properties declared in the .scene file.
        std::string _gpbPath;                            // The path of the main GPB for the scene being loaded.
        std::string _path;                               // The path of the scene file being loaded.
        ScenePtr _scene;                                 // The scene being loaded
    };

    /**
     * Utility function for splitting up a URL of the form 'file#id', where one or both of file and id
     * may be empty.
     *
     * @param url The url to split.
     * @param file The out parameter containing the file part of the url.
     * @param id The out parameter containing the id part of the url.
     */
    void splitURL(const std::string& url, std::string* file, std::string* id) noexcept;

}  // namespace OnePlay::Scenes

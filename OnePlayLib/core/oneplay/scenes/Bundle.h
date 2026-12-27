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
#include <oneplay/core/Concepts.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Result.h>
#include <oneplay/framework/Game.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/graphics/MeshSkin.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>

#include <map>
#include <optional>

namespace OnePlay::Physics {
    class PhysicsController;
}  // namespace OnePlay::Physics

namespace OnePlay::Scenes {

    class Bundle;

    /**
     * Unique pointer type for Bundle.
     * Bundles are typically loaded, used once, and released - they don't need shared ownership.
     */
    using BundlePtr = std::unique_ptr<Bundle>;

    /**
     * Defines a gameplay bundle file (.gpb) that contains a
     * collection of binary game assets that can be loaded.
     */
    class Bundle {
        friend class Physics::PhysicsController;
        friend class SceneLoader;

    public:
        /**
         * Opens the bundle file at the given path and reads its table of contents. The objects
         * are read later, by loadScene, loadNode and loadMesh.
         *
         * @return The bundle; or FileNotFound, InvalidData (not a bundle, or a corrupt one),
         *         UnsupportedFormat (a version the engine does not read) or ReadFailed. The
         *         details are logged.
         */
        [[nodiscard]] static Core::Result<BundlePtr> create(const std::string& path) noexcept;

        /**
         * Constructor.
         *
         * @param key Only Bundle's own factories can make it.
         * @param path The path of the bundle file.
         */
        Bundle(Core::FactoryKey<Bundle> key, const std::string& path) noexcept;

        /**
         * Destructor.
         */
        ~Bundle();

        /**
         * Loads the scene with the specified ID from the bundle.
         *
         * @param id The ID of the scene to load; empty to load the first scene.
         *
         * @return The scene; or NotFound if the bundle has no such scene, or InvalidData if its
         *         data is corrupt. The details are logged.
         */
        [[nodiscard]] Core::Result<ScenePtr> loadScene(const std::string& id = kEmptyString) noexcept;

        /**
         * Loads a node with the specified ID from the bundle, with its children, the joints its
         * skins use, and the animations that target them.
         *
         * @param id The ID of the node to load in the bundle.
         *
         * @return The node; or NotFound if the bundle has no such node, or InvalidData if its data
         *         is corrupt. The details are logged.
         */
        [[nodiscard]] Core::Result<NodePtr> loadNode(const std::string& id) noexcept;

        /**
         * Loads a mesh with the specified ID from the bundle.
         *
         * @param id The ID of the mesh to load.
         *
         * @return The mesh; or NotFound if the bundle has no such mesh, or InvalidData if its data
         *         is corrupt. The details are logged.
         */
        [[nodiscard]] Core::Result<std::shared_ptr<Graphics::Mesh>> loadMesh(const std::string& id) noexcept;

        /**
         * Moves to the data of a top-level object, for a module that reads its own object types
         * from bundles (the UI module reads fonts: see UI::Font::create).
         *
         * @param id The ID of the object.
         * @param type The object's type, as the bundle format numbers it.
         *
         * @return The bundle's stream, at the start of the object's data; nullptr if the bundle has
         *         no object with that ID and type.
         */
        [[nodiscard]] Framework::Stream* seekToObject(const std::string& id, unsigned int type) noexcept;

        /**
         * Reads a string the way bundles store them: a 4-byte length, then the characters.
         *
         * @param stream The stream to read from.
         *
         * @return The string; empty if it could not be read.
         */
        [[nodiscard]] static std::string readString(Framework::Stream* stream) noexcept;

        /**
         * Gets the path of the bundle file.
         */
        [[nodiscard]] const std::string& getPath() const noexcept {
            return _path;
        }

        /**
         * Determines if this bundle contains a top-level object with the given ID.
         *
         * This method performs a case-sensitive comparison.
         *
         * @param id The ID of the object to search for.
         */
        [[nodiscard]] bool contains(const std::string& id) const noexcept {
            return (find(id) != nullptr);
        }

        /**
         * Returns the number of top-level objects in this bundle.
         */
        [[nodiscard]] size_t getObjectCount() const noexcept {
            return _referencesSpan.size();
        }

        /**
         * Gets the unique identifier of the top-level object at the specified index in this bundle.
         *
         * @param index The index of the object.
         *
         * @return The ID of the object at the given index, or nullptr if index is invalid.
         */
        [[nodiscard]] const std::string& getObjectId(unsigned int index) const noexcept;

        /**
         * Gets the major version of the loaded bundle.
         *
         * @return The major version of the loaded bundle.
         */
        [[nodiscard]] unsigned int getVersionMajor() const noexcept {
            return (unsigned int)_version[0];
        }

        /**
         * Gets the minor version of the loaded bundle.
         *
         * @return The minor version of the loaded bundle.
         */
        [[nodiscard]] unsigned int getVersionMinor() const noexcept {
            return (unsigned int)_version[1];
        }

    private:
        /**
         * Internal structure to hold skin data while loading.
         */
        struct MeshSkinData {
            Graphics::MeshSkin* skin{nullptr};  // Owned by the model the skin is attached to.
            std::vector<std::string> joints{};
            std::vector<Math::Matrix> inverseBindPoseMatrices{};
        };

        class Reference {
        public:
            /**
             * Constructor.
             */
            Reference() = default;

            /**
             * Destructor.
             */
            ~Reference() = default;

        public:
            std::string id{};
            unsigned int type{0};
            unsigned int offset{0};
        };

        struct MeshPartData {
            Graphics::Mesh::PrimitiveType primitiveType{Graphics::Mesh::TRIANGLES};
            Graphics::Mesh::IndexFormat indexFormat{Graphics::Mesh::INDEX32};
            unsigned int indexCount{0};
            std::unique_ptr<unsigned char[]> indexData;
        };

        struct MeshData {
            /**
             * Constructor.
             */
            explicit MeshData(const Renderer::VertexFormat& vertexFormat) noexcept : vertexFormat(vertexFormat) {}

            Renderer::VertexFormat vertexFormat;
            unsigned int vertexCount{0};
            std::unique_ptr<float[]> vertexData;  // every vertex element is made of floats
            Graphics::BoundingBox boundingBox;
            Graphics::BoundingSphere boundingSphere;
            Graphics::Mesh::PrimitiveType primitiveType{Graphics::Mesh::TRIANGLES};
            std::vector<MeshPartData> parts{};
        };

        /**
         * Hidden copy constructor.
         */
        Bundle(const Bundle&) = delete;

        /**
         * Hidden copy assignment operator.
         */
        Bundle& operator=(const Bundle&) = delete;

        /**
         * Finds a reference by ID.
         */
        [[nodiscard]] Reference* find(const std::string& id) const noexcept;

        /**
         * Resets any load session specific state for the bundle.
         */
        void clearLoadSession() noexcept;

        /**
         * Returns the ID of the object at the current file position.
         * Returns nullptr if not found.
         *
         * @return The ID string or nullptr if not found.
         */
        [[nodiscard]] const std::string& getIdFromOffset() const noexcept;

        /**
         * Returns the ID of the object at the given file offset by searching through the reference
         * table. Returns nullptr if not found.
         *
         * @param offset The file offset.
         *
         * @return The ID string or nullptr if not found.
         */
        [[nodiscard]] const std::string& getIdFromOffset(unsigned int offset) const noexcept;

        /**
         * Gets the path to the bundle's default material file, if it exists.
         *
         * @return The bundle's default material path. Returns an empty string if the default material does not exist.
         */
        [[nodiscard]] const std::string& getMaterialPath() noexcept;

        /**
         * Seeks the file pointer to the object with the given ID and type
         * and returns the relevant Reference.
         *
         * @param id The ID string to search for.
         * @param type The object type.
         *
         * @return The reference object or nullptr if there was an error.
         */
        [[nodiscard]] Reference* seekTo(const std::string& id, unsigned int type) noexcept;

        /**
         * Seeks the file pointer to the first object that matches the given type.
         *
         * @param type The object type.
         *
         * @return The reference object or nullptr if there was an error.
         */
        [[nodiscard]] Reference* seekToFirstType(unsigned int type) noexcept;

        /**
         * Internal method to load a node.
         *
         * Only one of node or scene should be passed as non-nullptr (or neither).
         */
        [[nodiscard]] NodePtr loadNode(const std::string& id, Scene* sceneContext, Node* nodeContext) noexcept;

        /**
         * Internal method for SceneLoader to load a node into a scene.
         *
         * @return The node, or nullptr if it could not be loaded (the details are logged).
         */
        [[nodiscard]] NodePtr loadNode(const std::string& id, Scene* sceneContext) noexcept;

        /**
         * Loads a mesh with the specified ID from the bundle.
         *
         * @param id The ID of the mesh to load.
         * @param nodeId The id of the mesh's model's parent node.
         *
         * @return The loaded mesh, or nullptr if the mesh could not be loaded.
         */
        [[nodiscard]] std::shared_ptr<Graphics::Mesh> loadMesh(const std::string& id,
                                                               const std::string& nodeId) noexcept;

        /**
         * Reads an unsigned int from the current file position.
         *
         * @param ptr A pointer to load the value into.
         *
         * @return True if successful, false if an error occurred.
         */
        [[nodiscard]] bool read(unsigned int* ptr) noexcept {
            return readBytes(ptr, sizeof(unsigned int), 1);
        }

        /**
         * Reads an unsigned char from the current file position.
         *
         * @param ptr A pointer to load the value into.
         *
         * @return True if successful, false if an error occurred.
         */
        [[nodiscard]] bool read(unsigned char* ptr) noexcept {
            return readBytes(ptr, sizeof(unsigned char), 1);
        }

        /**
         * Reads a float from the current file position.
         *
         * @param ptr A pointer to load the value into.
         *
         * @return True if successful, false if an error occurred.
         */
        [[nodiscard]] bool read(float* ptr) noexcept {
            return readBytes(ptr, sizeof(float), 1);
        }

        /**
         * Reads count items of size bytes each from the current file position. A short read marks
         * the data as corrupt, so the load that is under way fails.
         *
         * @return True if all were read, false otherwise.
         */
        [[nodiscard]] bool readBytes(void* ptr, std::size_t size, std::size_t count) noexcept {
            if (_stream->read(ptr, size, count) == count)
                return true;
            _corrupt = true;
            return false;
        }

        /**
         * Reads a string from the current file position, as the static readString does. A string
         * that cannot be read marks the data as corrupt.
         *
         * @return The string; empty if it could not be read.
         */
        [[nodiscard]] std::string readString() noexcept;

        /**
         * Reads an array of values and the array length from the current file position.
         *
         * @param length A pointer to where the length of the array will be copied to.
         * @param values A pointer to the vector to copy the values to. The vector will be resized if it
         * is smaller than length.
         *
         * @return True if successful, false if an error occurred.
         */
        template <Core::TriviallyReadable T>
        [[nodiscard]] bool readArray(unsigned int* length, std::vector<T>* values) noexcept;

        /**
         * Reads an array of values and the array length from the current file position.
         *
         * @param length A pointer to where the length of the array will be copied to.
         * @param values A pointer to the vector to copy the values to. The vector will be resized if it
         * is smaller than length.
         * @param readSize The size that reads will be performed at, size must be the same as or smaller
         * then the sizeof(T)
         *
         * @return True if successful, false if an error occurred.
         */
        template <Core::TriviallyReadable T>
        [[nodiscard]] bool readArray(unsigned int* length, std::vector<T>* values, unsigned int readSize) noexcept;

        /**
         * Reads 16 floats from the current file position.
         *
         * @param m The array of 16 floats to read into.
         *
         * @return True if successful, false if an error occurred.
         */
        [[nodiscard]] bool readMatrix(std::span<float, 16> m) noexcept {
            return readBytes(m.data(), sizeof(float), m.size());
        }

        /**
         * Recursively reads nodes from the current file position.
         * This method will load cameras, lights and models in the nodes.
         *
         * @return A pointer to new node or nullptr if there was an error.
         */
        [[nodiscard]] Node* readNode(Scene* sceneContext, Node* nodeContext) noexcept;

        /**
         * Recursively reads nodes from the current file position and returns a shared_ptr.
         * This method will load cameras, lights and models in the nodes.
         *
         * @return A shared pointer to new node or nullptr if there was an error.
         */
        [[nodiscard]] NodePtr readNodePtr(Scene* sceneContext, Node* nodeContext) noexcept;

        /**
         * Reads a camera from the current file position.
         *
         * @return A shared pointer to a new camera or nullptr if there was an error.
         */
        [[nodiscard]] Renderer::CameraPtr readCamera() noexcept;

        /**
         * Reads a light from the current file position.
         *
         * @return A shared pointer to a new light or nullptr if there was an error.
         */
        [[nodiscard]] Graphics::LightPtr readLight() noexcept;

        /**
         * Reads a model from the current file position.
         *
         * @return A shared pointer to a new model or nullptr if there was an error.
         */
        [[nodiscard]] Graphics::ModelPtr readModel(const std::string& nodeId) noexcept;

        /**
         * Reads mesh data from the current file position.
         */
        [[nodiscard]] std::unique_ptr<Bundle::MeshData> readMeshData() noexcept;

        /**
         * Reads mesh data for the specified URL.
         *
         * The specified URL should be formatted as 'bundle#id', where
         * 'bundle' is the bundle file containing the mesh and 'id' is the ID
         * of the mesh to read data for.
         *
         * @param url The URL to read mesh data from.
         *
         * @return The mesh rigid body data.
         */
        [[nodiscard]] static std::unique_ptr<Bundle::MeshData> readMeshData(const std::string& url) noexcept;

        /**
         * Reads a mesh skin from the current file position.
         *
         * @param data Receives the joint ids and bind poses, which are resolved once all the nodes
         *        are loaded.
         *
         * @return The new mesh skin, or nullptr if there was an error.
         */
        [[nodiscard]] std::unique_ptr<Graphics::MeshSkin> readMeshSkin(MeshSkinData& data) noexcept;

        /**
         * Reads an animation from the current file position.
         *
         * @param scene The scene to load the animations into.
         */
        void readAnimation(Scene* scene) noexcept;

        /**
         * Reads an "animations" object from the current file position and all of the animations contained in it.
         *
         * @param scene The scene to load the animations into.
         */
        void readAnimations(Scene* scene) noexcept;

        /**
         * Reads an animation channel at the current file position into the given animation.
         *
         * @param scene The scene that the animation is in.
         * @param animation The animation to the load channel into.
         * @param animationId The ID of the animation that this channel is loaded into.
         *
         * @return The animation that the channel was loaded into.
         */
        [[nodiscard]] Animations::AnimationPtr readAnimationChannel(Scene* scene, Animations::AnimationPtr animation,
                                                                    const std::string& animationId) noexcept;

        /**
         * Reads the animation channel data at the current file position into the given animation
         * (with the given animation target and target attribute).
         *
         * Note: this is used by Bundle::loadNode(const char*, Scene*) and
         * Bundle::readAnimationChannel(Scene*, Animation*, const char*).
         *
         * @param animation The animation to the load channel into.
         * @param id The ID of the animation that this channel is loaded into.
         * @param target The animation target.
         * @param targetAttribute The target attribute being animated.
         *
         * @return The animation that the channel was loaded into.
         */
        [[nodiscard]] Animations::AnimationPtr readAnimationChannelData(Animations::AnimationPtr animation,
                                                                        const std::string& id,
                                                                        Core::AnimationTarget* target,
                                                                        unsigned int targetAttribute) noexcept;

        /**
         * Sets the transformation matrix.
         *
         * @param values The 16 floats of the transformation matrix.
         * @param transform The transform to set the values in.
         */
        void setTransform(std::span<const float, 16> values, Math::Transform* transform) noexcept;

        /**
         * Resolves joint references for all pending mesh skins.
         */
        void resolveJointReferences(Scene* sceneContext, Node* nodeContext) noexcept;

        // Loads the joints a skin names, and gives them to it.
        void loadSkinJoints(MeshSkinData& skinData, Scene* sceneContext, Node* nodeContext) noexcept;

        // Follows the parent ids in the file up from a node, and returns the topmost one's id, or
        // nothing (the data is corrupt) when a node is missing or the parents form a cycle.
        [[nodiscard]] std::optional<std::string> findTopmostNodeId(std::string nodeId) noexcept;

    private:
        /**
         * Skips over a Node's data within a bundle.
         *
         * @return True if the Node was successfully skipped; false otherwise.
         */
        [[nodiscard]] bool skipNode() noexcept;

    private:
        unsigned char _version[2]{0, 0};
        std::string _path{};
        std::string _materialPath{};
        std::unique_ptr<Reference[]> _references;
        std::span<Reference> _referencesSpan;
        std::unique_ptr<Framework::Stream> _stream{nullptr};
        std::vector<std::unique_ptr<MeshSkinData>> _meshSkins{};
        // The nodes read so far, by id, while loadNode loads a node and the joints it refers to.
        std::optional<std::map<std::string, NodePtr>> _trackedNodes;
        // Set when data read during the current load is truncated or invalid; the load then fails.
        bool _corrupt{false};
    };

}  // namespace OnePlay::Scenes

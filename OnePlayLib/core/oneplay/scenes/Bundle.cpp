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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/renderer/GlEnums.h>
#include <oneplay/scenes/Bundle.h>
#include <oneplay/scenes/Joint.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/utils/AllocationStats.h>

namespace {
    LOG_DECLARE_MODULE(Bundle);
}

using namespace OnePlay::Animations;
using namespace OnePlay::Core;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;

// Minimum version numbers supported
static constexpr auto kBundleVersionMajorRequired = 1;
static constexpr auto kBundleVersionMinorRequired = 2;

// Object types and font format versions of the .gpb file format. The loader reads only some of
// them; the others document the format.
[[maybe_unused]] static constexpr auto kBundleTypeScene = 1;
[[maybe_unused]] static constexpr auto kBundleTypeNode = 2;
[[maybe_unused]] static constexpr auto kBundleTypeAnimations = 3;
[[maybe_unused]] static constexpr auto kBundleTypeAnimation = 4;
[[maybe_unused]] static constexpr auto kBundleTypeAnimationChannel = 5;
[[maybe_unused]] static constexpr auto kBundleTypeModel = 10;
[[maybe_unused]] static constexpr auto kBundleTypeMaterial = 16;
[[maybe_unused]] static constexpr auto kBundleTypeEffect = 18;
[[maybe_unused]] static constexpr auto kBundleTypeCamera = 32;
[[maybe_unused]] static constexpr auto kBundleTypeLight = 33;
[[maybe_unused]] static constexpr auto kBundleTypeMesh = 34;
[[maybe_unused]] static constexpr auto kBundleTypeMeshPart = 35;
[[maybe_unused]] static constexpr auto kBundleTypeMeshSkin = 36;

// The longest string a bundle may hold: an id or a file name. A longer length is corrupt data.
static constexpr unsigned int kBundleMaxStringLength = 5000;

[[maybe_unused]] static constexpr auto kBundleVersionMajorFontFormat = 1;
[[maybe_unused]] static constexpr auto kBundleVersionMinorFontFormat = 5;

namespace OnePlay::Scenes {

    namespace {

        /**
         * Tracks the nodes loadNode reads, so that the joints and animations it resolves find them,
         * and stops tracking when it goes out of scope, on every return path.
         */
        class NodeTrackingScope {
        public:
            explicit NodeTrackingScope(std::optional<std::map<std::string, NodePtr>>& trackedNodes) noexcept
                : _trackedNodes(trackedNodes) {
                _trackedNodes.emplace();
            }

            NodeTrackingScope(const NodeTrackingScope&) = delete;
            NodeTrackingScope& operator=(const NodeTrackingScope&) = delete;

            ~NodeTrackingScope() {
                _trackedNodes.reset();
            }

        private:
            std::optional<std::map<std::string, NodePtr>>& _trackedNodes;
        };

        //----------------------------------------------------------------------------
        /** Reads a bundle string: a 4-byte length, then the characters. Nothing if it cannot be read. */
        [[nodiscard]] std::optional<std::string> tryReadString(Stream* stream) noexcept {
            unsigned int length;
            if (stream->read(&length, 4, 1) != 1) {
                Log::Error("Failed to read the length of a string from a bundle.");
                return std::nullopt;
            }

            // A checked limit, not an assert: the length comes from the file.
            if (length >= kBundleMaxStringLength || !stream->hasBytesFor(length)) {
                Log::Error("Corrupt bundle: a string of {} bytes is too long.", length);
                return std::nullopt;
            }

            std::string str(length, '\0');
            if (length > 0 && stream->read(str.data(), 1, length) != length) {
                Log::Error("Failed to read string from bundle.");
                return std::nullopt;
            }
            return str;
        }

    }  // namespace

    //----------------------------------------------------------------------------
    Bundle::Bundle(Core::FactoryKey<Bundle> /*key*/, const std::string& path) noexcept : _path(path) {}

    //----------------------------------------------------------------------------
    Bundle::~Bundle() = default;

    //----------------------------------------------------------------------------
    template <TriviallyReadable T>
    bool Bundle::readArray(unsigned int* length, std::vector<T>* values) noexcept {
        assert(length);
        assert(_stream);

        if (!read(length)) {
            Log::Error("Failed to read the length of an array of data (to be read into a std::vector).");
            return false;
        }
        if (!_stream->hasBytesFor(*length, sizeof(T))) {
            Log::Error("Bundle '{}' is corrupt: an array of {} items is longer than the file.", _path, *length);
            *length = 0;
            _corrupt = true;
            return false;
        }
        if (*length > 0 && values) {
            values->resize(*length);
            if (!readBytes(values->data(), sizeof(T), *length)) {
                Log::Error("Failed to read an array of data from bundle (into a std::vector).");
                return false;
            }
        }
        return true;
    }

    //----------------------------------------------------------------------------
    template <TriviallyReadable T>
    bool Bundle::readArray(unsigned int* length, std::vector<T>* values, unsigned int readSize) noexcept {
        assert(length);
        assert(_stream);
        assert(sizeof(T) >= readSize);

        if (!read(length)) {
            Log::Error(
                "Failed to read the length of an array of data (to be read into a std::vector "
                "with a specified single element read size).");
            return false;
        }
        if (!_stream->hasBytesFor(*length, readSize)) {
            Log::Error("Bundle '{}' is corrupt: an array of {} items is longer than the file.", _path, *length);
            *length = 0;
            _corrupt = true;
            return false;
        }
        if (*length > 0 && values) {
            values->resize(*length);
            if (!readBytes(values->data(), readSize, *length)) {
                Log::Error(
                    "Failed to read an array of data from bundle (into a std::vector with a "
                    "specified single element read size).");
                return false;
            }
        }
        return true;
    }

    //----------------------------------------------------------------------------
    std::string Bundle::readString(Stream* stream) noexcept {
        assert(stream);
        return tryReadString(stream).value_or(std::string());
    }

    //----------------------------------------------------------------------------
    std::string Bundle::readString() noexcept {
        std::optional<std::string> str = tryReadString(_stream.get());
        if (!str) {
            _corrupt = true;
            return {};
        }
        return *std::move(str);
    }

    //----------------------------------------------------------------------------
    Result<BundlePtr> Bundle::create(const std::string& path) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        // Open the bundle.
        auto stream = FileSystem::open(path);
        if (!stream) {
            Log::Error("Failed to open file '{}'.", path);
            return fail(ErrorCode::FileNotFound);
        }

        // Read the GPB header info.
        char sig[9];
        if (stream->read(sig, 1, 9) != 9 || memcmp(sig, "\xABGPB\xBB\r\n\x1A\n", 9) != 0) {
            Log::Error("Invalid GPB header for bundle '{}'.", path);
            return fail(ErrorCode::InvalidData);
        }

        // Read version.
        unsigned char version[2];
        if (stream->read(version, 1, 2) != 2) {
            Log::Error("Failed to read GPB version for bundle '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }
        // Check for the minimal
        if (version[0] != kBundleVersionMajorRequired || version[1] < kBundleVersionMinorRequired) {
            Log::Error("Unsupported version ({}.{}) for bundle '{}' (expected {}.{}).", (int)version[0],
                       (int)version[1], path, kBundleVersionMajorRequired, kBundleVersionMinorRequired);
            return fail(ErrorCode::UnsupportedFormat);
        }

        // Read ref table. Each entry takes at least 12 bytes (an id's length, a type and an offset),
        // so a count the file cannot hold is corrupt data, not an allocation to make.
        unsigned int refCount;
        if (stream->read(&refCount, 4, 1) != 1) {
            Log::Error("Failed to read ref table for bundle '{}'.", path);
            return fail(ErrorCode::ReadFailed);
        }
        if (!stream->hasBytesFor(refCount, 12)) {
            Log::Error("Bundle '{}' is corrupt: it claims {} objects, more than the file holds.", path, refCount);
            return fail(ErrorCode::InvalidData);
        }

        // Read all refs.
        auto refs = std::make_unique<Reference[]>(refCount);
        for (size_t i = 0; i < refCount; ++i) {
            if ((refs[i].id = Bundle::readString(stream.get())).empty() || stream->read(&refs[i].type, 4, 1) != 1 ||
                stream->read(&refs[i].offset, 4, 1) != 1) {
                Log::Error("Failed to read ref number {} for bundle '{}'.", i, path);
                return fail(ErrorCode::InvalidData);
            }
        }

        // Keep file open for faster reading later.
        auto bundle = std::make_unique<Bundle>(Core::FactoryKey<Bundle>{}, path);
        bundle->_version[0] = version[0];
        bundle->_version[1] = version[1];
        bundle->_references = std::move(refs);
        bundle->_referencesSpan = std::span<Reference>(bundle->_references.get(), refCount);
        bundle->_stream = std::move(stream);

        return bundle;
    }

    //----------------------------------------------------------------------------
    Bundle::Reference* Bundle::find(const std::string& id) const noexcept {
        assert(_references);

        // Search the ref table for the given id (case-sensitive).
        for (auto& ref : _referencesSpan)
            if (ref.id == id)
                return &ref;

        return nullptr;
    }

    //----------------------------------------------------------------------------
    void Bundle::clearLoadSession() noexcept {
        _meshSkins.clear();
        _corrupt = false;
    }

    //----------------------------------------------------------------------------
    const std::string& Bundle::getIdFromOffset() const noexcept {
        assert(_stream);
        return getIdFromOffset((unsigned int)_stream->position());
    }

    //----------------------------------------------------------------------------
    const std::string& Bundle::getIdFromOffset(unsigned int offset) const noexcept {
        // Search the ref table for the given offset.
        if (offset > 0) {
            assert(_references);
            for (auto& ref : _referencesSpan) {
                if (ref.offset == offset) {
                    return ref.id;
                }
            }
        }
        return emptyString();
    }

    //----------------------------------------------------------------------------
    const std::string& Bundle::getMaterialPath() noexcept {
        if (_materialPath.empty()) {
            // duck.gpb takes its materials from duck.material.yaml, or from duck.material in the
            // older Properties format.
            int pos = _path.find_last_of('.');
            if (pos > 2) {
                for (const char* extension : {".material.yaml", ".material"}) {
                    _materialPath = _path.substr(0, pos) + extension;
                    if (FileSystem::fileExists(_materialPath))
                        break;
                    _materialPath.clear();
                }
            }
        }
        return _materialPath;
    }

    //----------------------------------------------------------------------------
    Bundle::Reference* Bundle::seekTo(const std::string& id, unsigned int type) noexcept {
        Reference* ref = find(id);
        if (ref == nullptr) {
            Log::Error("No object with name '{}' in bundle '{}'.", id, _path);
            return nullptr;
        }

        if (ref->type != type) {
            Log::Error("Object '{}' in bundle '{}' has type {} (expected type {}).", id, _path, (int)ref->type,
                       (int)type);
            return nullptr;
        }

        // Seek to the offset of this object.
        assert(_stream);
        if (_stream->seek(ref->offset, SEEK_SET) == false) {
            Log::Error("Failed to seek to object '{}' in bundle '{}'.", id, _path);
            _corrupt = true;
            return nullptr;
        }

        return ref;
    }

    //----------------------------------------------------------------------------
    Bundle::Reference* Bundle::seekToFirstType(unsigned int type) noexcept {
        assert(_references);
        assert(_stream);

        for (auto& ref : _referencesSpan) {
            if (ref.type == type) {
                if (_stream->seek(ref.offset, SEEK_SET) == false) {
                    Log::Error("Failed to seek to object '{}' in bundle '{}'.", ref.id, _path);
                    _corrupt = true;
                    return nullptr;
                }
                return &ref;
            }
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    Result<ScenePtr> Bundle::loadScene(const std::string& id) noexcept {
        clearLoadSession();

        if (!id.empty()) {
            if (!seekTo(id, kBundleTypeScene)) {
                Log::Error("Failed to load scene with id '{}' from bundle '{}'.", id, _path);
                return fail(_corrupt ? ErrorCode::InvalidData : ErrorCode::NotFound);
            }
        } else if (!seekToFirstType(kBundleTypeScene)) {
            Log::Error("Failed to load scene from bundle '{}'; it contains no scene objects.", _path);
            return fail(_corrupt ? ErrorCode::InvalidData : ErrorCode::NotFound);
        }

        ScenePtr scene = Scene::create(getIdFromOffset());

        // Read the number of children.
        unsigned int childrenCount;
        if (!read(&childrenCount)) {
            Log::Error("Failed to read the scene's number of children in bundle '{}'.", _path);
            return fail(ErrorCode::InvalidData);
        }
        // Read each child directly into the scene.
        for (size_t i = 0; i < childrenCount && !_corrupt; i++) {
            NodePtr node = readNodePtr(scene.get(), nullptr);
            if (node) {
                scene->addNode(node);
            }
        }

        // Read active camera.
        const std::string xref = readString();
        if (xref.length() > 1 && xref[0] == '#')  // TODO: Handle full xrefs
        {
            Node* node = scene->findNode(xref.substr(1));
            if (node && node->getCamera())
                scene->setActiveCamera(node->getCameraPtr());
            else
                Log::Warning("Bundle '{}' names '{}' as the scene's camera, which is not a camera node.", _path,
                             xref.substr(1));
        }

        // Read ambient color.
        float red, blue, green;
        if (!read(&red) || !read(&green) || !read(&blue)) {
            Log::Error("Failed to read the scene's ambient color in bundle '{}'.", _path);
            return fail(ErrorCode::InvalidData);
        }
        scene->setAmbientColor(red, green, blue);

        // Parse animations.
        assert(_references);
        assert(_stream);
        for (auto& reference : _referencesSpan) {
            if (reference.type == kBundleTypeAnimations) {
                // Found a match.
                if (_stream->seek(reference.offset, SEEK_SET) == false) {
                    Log::Error("Failed to seek to object '{}' in bundle '{}'.", reference.id, _path);
                    return fail(ErrorCode::InvalidData);
                }
                readAnimations(scene.get());
            }
        }

        resolveJointReferences(scene.get(), nullptr);

        if (_corrupt) {
            Log::Error("Failed to load the scene from bundle '{}': its data is corrupt.", _path);
            return fail(ErrorCode::InvalidData);
        }
        return scene;
    }

    //----------------------------------------------------------------------------
    Result<NodePtr> Bundle::loadNode(const std::string& id) noexcept {
        if (!find(id)) {
            Log::Error("No node '{}' in bundle '{}'.", id, _path);
            return fail(ErrorCode::NotFound);
        }
        NodePtr node = loadNode(id, nullptr);
        if (!node)
            return fail(ErrorCode::InvalidData);
        return node;
    }

    //----------------------------------------------------------------------------
    NodePtr Bundle::loadNode(const std::string& id, Scene* sceneContext) noexcept {
        assert(_references);
        assert(_stream);

        clearLoadSession();

        // Load the node and any referenced joints with node tracking enabled.
        const NodeTrackingScope tracking(_trackedNodes);
        NodePtr node = loadNode(id, sceneContext, nullptr);
        if (node)
            resolveJointReferences(sceneContext, node.get());

        // Load all animations targeting any nodes or mesh skins under this node's hierarchy.
        for (auto& ref : _referencesSpan) {
            if (_corrupt)
                break;
            if (ref.type != kBundleTypeAnimations)
                continue;

            if (_stream->seek(ref.offset, SEEK_SET) == false) {
                Log::Error("Failed to seek to object '{}' in bundle '{}'.", ref.id, _path);
                _corrupt = true;
                break;
            }

            // Read the number of animations in this object.
            unsigned int animationCount;
            if (!read(&animationCount)) {
                Log::Error("Failed to read the number of animations for object '{}'.", ref.id);
                break;
            }

            for (size_t j = 0; j < animationCount && !_corrupt; j++) {
                const std::string animationId = readString();

                // Read the number of animation channels in this animation.
                unsigned int animationChannelCount;
                if (!read(&animationChannelCount)) {
                    Log::Error("Failed to read the number of animation channels for animation '{}'.", animationId);
                    break;
                }

                AnimationPtr animation = nullptr;
                for (size_t k = 0; k < animationChannelCount && !_corrupt; k++) {
                    // Read target id.
                    const std::string targetId = readString();
                    if (targetId.empty()) {
                        Log::Error("Failed to read target id for animation '{}'.", animationId);
                        _corrupt = true;
                        break;
                    }

                    // Read target attribute.
                    unsigned int targetAttribute;
                    if (!read(&targetAttribute)) {
                        Log::Error("Failed to read target attribute for animation '{}'.", animationId);
                        break;
                    }

                    // If the target is one of the loaded nodes/joints, then load the animation. Otherwise
                    // skip the channel: a target attribute of 0 reads it without creating an animation.
                    const auto iter = _trackedNodes->find(targetId);
                    if (iter != _trackedNodes->end() && iter->second) {
                        animation =
                            readAnimationChannelData(animation, animationId, iter->second.get(), targetAttribute);
                    } else {
                        std::ignore = readAnimationChannelData(nullptr, animationId, nullptr, 0);
                    }
                }
            }
        }

        if (_corrupt) {
            Log::Error("Failed to load node '{}' from bundle '{}': its data is corrupt.", id, _path);
            return nullptr;
        }
        return node;
    }

    //----------------------------------------------------------------------------
    NodePtr Bundle::loadNode(const std::string& id, Scene* sceneContext, Node* nodeContext) noexcept {
        // Search the passed in loading contexts (scene/node) first to see
        // if we've already loaded this node during this load session.
        Node* node = nullptr;
        if (sceneContext) {
            node = sceneContext->findNode(id);
        }
        if (node == nullptr && nodeContext) {
            node = nodeContext->findNode(id);
        }

        if (node == nullptr) {
            // If not yet found, search the ref table and read.
            if (seekTo(id, kBundleTypeNode) == nullptr)
                return nullptr;

            NodePtr nodePtr = readNodePtr(sceneContext, nodeContext);
            // Store in tracked nodes to keep alive
            if (nodePtr && _trackedNodes)
                (*_trackedNodes)[id] = nodePtr;
            return nodePtr;
        }

        // Node was found in context, get shared_ptr if available
        if (_trackedNodes) {
            auto iter = _trackedNodes->find(id);
            if (iter != _trackedNodes->end()) {
                return iter->second;
            }
        }

        // Fallback: use shared_from_this for nodes already in a scene
        return node->shared_from_this();
    }

    //----------------------------------------------------------------------------
    Node* Bundle::readNode(Scene* sceneContext, Node* nodeContext) noexcept {
        NodePtr nodePtr = readNodePtr(sceneContext, nodeContext);
        return nodePtr.get();
    }

    //----------------------------------------------------------------------------
    NodePtr Bundle::readNodePtr(Scene* sceneContext, Node* nodeContext) noexcept {
        const auto& id = getIdFromOffset();
        assert(_stream);

        // If we are tracking nodes and this one was read already, skip over it and return it.
        if (_trackedNodes) {
            const auto iter = _trackedNodes->find(id);
            if (iter != _trackedNodes->end()) {
                if (!skipNode())
                    return nullptr;
                return iter->second;
            }
        }

        // Read node type.
        unsigned int nodeType;
        if (!read(&nodeType)) {
            Log::Error("Failed to read node type for node '{}'.", id);
            return nullptr;
        }

        NodePtr node = nullptr;
        switch (nodeType) {
            case toUnderlying(Node::NODE): node = Node::create(id); break;
            case toUnderlying(Node::JOINT): node = Joint::create(id); break;
            default:
                Log::Error("Node '{}' in bundle '{}' has an unknown type ({}).", id, _path, nodeType);
                _corrupt = true;
                return nullptr;
        }

        // Add the new node to the list of tracked nodes
        if (_trackedNodes)
            (*_trackedNodes)[id] = node;

        // If no loading context is set, set this node as the loading context.
        if (sceneContext == nullptr && nodeContext == nullptr) {
            nodeContext = node.get();
        }

        // Read transform.
        float transform[16];
        if (!readMatrix(transform)) {
            Log::Error("Failed to read transform for node '{}'.", id);
            return nullptr;
        }
        setTransform(transform, node.get());

        // Skip the parent ID.
        std::ignore = readString();

        // Read children.
        unsigned int childrenCount;
        if (!read(&childrenCount)) {
            Log::Error("Failed to read children count for node '{}'.", id);
            return nullptr;
        }
        for (size_t i = 0; i < childrenCount && !_corrupt; i++) {
            // Search the passed in loading contexts (scene/node) first to see
            // if we've already loaded this child node during this load session.
            Node* child = nullptr;
            const auto& childId = getIdFromOffset();

            if (sceneContext) {
                child = sceneContext->findNode(childId);
            }
            if (child == nullptr && nodeContext) {
                child = nodeContext->findNode(childId);
            }

            // If the child was already loaded, skip it, otherwise read it
            if (child) {
                std::ignore = skipNode();
            } else {
                NodePtr childPtr = readNodePtr(sceneContext, nodeContext);
                if (childPtr) {
                    node->addChild(childPtr);
                }
            }
        }

        // Read camera.
        auto camera = readCamera();
        if (camera) {
            node->setCamera(camera);
        }

        // Read light.
        LightPtr light = readLight();
        if (light) {
            node->setLight(light);
        }

        // Read model.
        ModelPtr model = readModel(node->getId());
        if (model) {
            node->setDrawable(model);
        }
        return node;
    }

    //----------------------------------------------------------------------------
    bool Bundle::skipNode() noexcept {
        const auto& id = getIdFromOffset();
        assert(_stream);

        // Skip the node's type.
        unsigned int nodeType;
        if (!read(&nodeType)) {
            Log::Error("Failed to skip node type for node '{}'.", id);
            return false;
        }

        // Skip over the node's transform and parent ID.
        if (_stream->seek(sizeof(float) * 16, SEEK_CUR) == false) {
            Log::Error("Failed to skip over node transform for node '{}'.", id);
            _corrupt = true;
            return false;
        }
        std::ignore = readString();

        // Skip over the node's children.
        unsigned int childrenCount;
        if (!read(&childrenCount)) {
            Log::Error("Failed to skip over node's children count for node '{}'.", id);
            return false;
        }
        for (size_t i = 0; i < childrenCount; i++) {
            if (!skipNode())
                return false;
        }

        // Skip over the node's camera, light, and model attachments.
        std::ignore = readCamera();
        std::ignore = readLight();
        std::ignore = readModel(id);

        return !_corrupt;
    }

    //----------------------------------------------------------------------------
    CameraPtr Bundle::readCamera() noexcept {
        unsigned char cameraType;
        if (!read(&cameraType)) {
            Log::Error("Failed to load camera type in bundle '{}'.", _path);
            return nullptr;
        }

        // Check if there isn't a camera to load.
        if (cameraType == 0) {
            return nullptr;
        }

        float aspectRatio;
        float nearPlane;
        float farPlane;
        if (!read(&aspectRatio) || !read(&nearPlane) || !read(&farPlane)) {
            Log::Error("Failed to load camera aspect ratio and planes in bundle '{}'.", _path);
            return nullptr;
        }

        if (cameraType == toUnderlying(Camera::PERSPECTIVE)) {
            float fieldOfView;
            if (!read(&fieldOfView)) {
                Log::Error("Failed to load camera field of view in bundle '{}'.", _path);
                return nullptr;
            }
            return Camera::createPerspective(Degrees(fieldOfView), aspectRatio, nearPlane, farPlane);
        }

        if (cameraType == toUnderlying(Camera::ORTHOGRAPHIC)) {
            float zoomX;
            float zoomY;
            if (!read(&zoomX) || !read(&zoomY)) {
                Log::Error("Failed to load camera zoom in bundle '{}'.", _path);
                return nullptr;
            }
            return Camera::createOrthographic(zoomX, zoomY, aspectRatio, nearPlane, farPlane);
        }

        Log::Error("Unsupported camera type ({}) in bundle '{}'.", cameraType, _path);
        _corrupt = true;
        return nullptr;
    }

    //----------------------------------------------------------------------------
    LightPtr Bundle::readLight() noexcept {
        unsigned char type;
        if (!read(&type)) {
            Log::Error("Failed to load light type in bundle '{}'.", _path);
            return nullptr;
        }

        // Check if there isn't a light to load.
        if (type == 0) {
            return nullptr;
        }

        // Read color.
        float red, blue, green;
        if (!read(&red) || !read(&blue) || !read(&green)) {
            Log::Error("Failed to load light color in bundle '{}'.", _path);
            return nullptr;
        }
        Vector3 color(red, blue, green);

        if (type == toUnderlying(Light::DIRECTIONAL))
            return Light::createDirectional(color);

        if (type == toUnderlying(Light::POINT)) {
            float range;
            if (!read(&range)) {
                Log::Error("Failed to load point light range in bundle '{}'.", _path);
                return nullptr;
            }
            return Light::createPoint(color, range);
        }

        if (type == toUnderlying(Light::SPOT)) {
            float range, innerAngle, outerAngle;
            if (!read(&range) || !read(&innerAngle) || !read(&outerAngle)) {
                Log::Error("Failed to load spot light range and angles in bundle '{}'.", _path);
                return nullptr;
            }
            return Light::createSpot(color, range, Radians(innerAngle), Radians(outerAngle));
        }

        Log::Error("Unsupported light type ({}) in bundle '{}'.", type, _path);
        _corrupt = true;
        return nullptr;
    }

    //----------------------------------------------------------------------------
    ModelPtr Bundle::readModel(const std::string& nodeId) noexcept {
        const std::string xref = readString();
        if (xref.length() <= 1 || xref[0] != '#')  // TODO: Handle full xrefs
            return nullptr;

        // A mesh that cannot be loaded leaves the stream in the middle of the model.
        auto mesh = loadMesh(xref.substr(1), nodeId);
        if (!mesh) {
            _corrupt = true;
            return nullptr;
        }
        ModelPtr model = Model::create(mesh);

        // Read skin. Its joints are resolved once the whole node tree is loaded, and only if the
        // model is complete: an early return here frees the skin before anything refers to it.
        unsigned char hasSkin;
        if (!read(&hasSkin)) {
            Log::Error("Failed to load whether model with mesh '{}' has a mesh skin in bundle '{}'.", xref.c_str() + 1,
                       _path);
            return nullptr;
        }
        std::unique_ptr<MeshSkinData> skinData;
        if (hasSkin) {
            skinData = std::make_unique<MeshSkinData>();
            std::unique_ptr<MeshSkin> skin = readMeshSkin(*skinData);
            if (!skin)
                return nullptr;
            skinData->skin = skin.get();
            model->setSkin(std::move(skin));
        }

        // Read material.
        unsigned int materialCount;
        if (!read(&materialCount)) {
            Log::Error("Failed to load material count for model with mesh '{}' in bundle '{}'.", xref.c_str() + 1,
                       _path);
            return nullptr;
        }
        for (size_t i = 0; i < materialCount && !_corrupt; ++i) {
            const std::string materialName = readString();
            std::string materialPath = getMaterialPath();
            if (materialPath.length() > 0) {
                materialPath.append("#");
                materialPath.append(materialName);
                if (const Result<MaterialPtr> material = Material::create(materialPath)) {
                    int partIndex = model->getMesh()->getPartCount() > 0 ? i : -1;
                    model->setMaterial(*material, partIndex);
                }
            }
        }
        if (_corrupt)
            return nullptr;

        if (skinData)
            _meshSkins.push_back(std::move(skinData));
        return model;
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<MeshSkin> Bundle::readMeshSkin(MeshSkinData& data) noexcept {
        auto meshSkin = std::make_unique<MeshSkin>(Core::FactoryKey<MeshSkin, Bundle>{});

        // Read bindShape.
        float bindShape[16];
        if (!readMatrix(bindShape)) {
            Log::Error("Failed to load bind shape for mesh skin in bundle '{}'.", _path);
            return nullptr;
        }
        meshSkin->setBindShape(bindShape);

        // Read joint count. Each joint is an id of at least 4 bytes, so a count the file cannot hold
        // is corrupt data.
        unsigned int jointCount;
        if (!read(&jointCount)) {
            Log::Error("Failed to load joint count for mesh skin in bundle '{}'.", _path);
            return nullptr;
        }
        if (jointCount == 0 || !_stream->hasBytesFor(jointCount, 4)) {
            Log::Error("Invalid joint count ({}) for mesh skin in bundle '{}'.", jointCount, _path);
            _corrupt = true;
            return nullptr;
        }
        meshSkin->setJointCount(jointCount);

        // Read joint xref strings for all joints in the list.
        data.joints.reserve(jointCount);
        for (size_t i = 0; i < jointCount && !_corrupt; i++) {
            data.joints.push_back(readString());
        }

        // Read bind poses: none, or one matrix for each joint.
        unsigned int jointsBindPosesCount;
        if (!read(&jointsBindPosesCount)) {
            Log::Error("Failed to load number of joint bind poses in bundle '{}'.", _path);
            return nullptr;
        }
        if (jointsBindPosesCount != 0 && jointsBindPosesCount != jointCount * 16) {
            Log::Error("Mesh skin in bundle '{}' has {} bind pose values for {} joints; expected {}.", _path,
                       jointsBindPosesCount, jointCount, jointCount * 16);
            _corrupt = true;
            return nullptr;
        }
        if (jointsBindPosesCount > 0) {
            data.inverseBindPoseMatrices.reserve(jointCount);
            float m[16];
            for (size_t i = 0; i < jointCount; i++) {
                if (!readMatrix(m)) {
                    Log::Error("Failed to load joint bind pose matrix (for joint with index {}) in bundle '{}'.", i,
                               _path);
                    return nullptr;
                }
                data.inverseBindPoseMatrices.emplace_back(std::span<const float, 16>(m));
            }
        }

        if (_corrupt)
            return nullptr;
        return meshSkin;
    }

    //----------------------------------------------------------------------------
    void Bundle::loadSkinJoints(MeshSkinData& skinData, Scene* sceneContext, Node* nodeContext) noexcept {
        const size_t jointCount = skinData.joints.size();
        for (size_t j = 0; j < jointCount; ++j) {
            // TODO: Handle full xrefs (not just local # xrefs).
            const std::string& reference = skinData.joints[j];
            if (reference.length() <= 1 || reference[0] != '#')
                continue;

            NodePtr nodePtr = loadNode(reference.substr(1), sceneContext, nodeContext);
            if (!nodePtr || nodePtr->getType() != Node::JOINT)
                continue;

            JointPtr jointPtr = jointCast(nodePtr);
            if (j < skinData.inverseBindPoseMatrices.size())
                jointPtr->setInverseBindPose(skinData.inverseBindPoseMatrices[j]);
            skinData.skin->setJoint(jointPtr, (unsigned int)j);
        }
    }

    //----------------------------------------------------------------------------
    std::optional<std::string> Bundle::findTopmostNodeId(std::string nodeId) noexcept {
        // A chain longer than the number of objects is a cycle in corrupt data.
        for (size_t steps = 0;; ++steps) {
            Reference* ref = find(nodeId);
            if (ref == nullptr || steps > _referencesSpan.size()) {
                Log::Error("Bundle '{}' has no node '{}', or its parents form a cycle.", _path, nodeId);
                _corrupt = true;
                return std::nullopt;
            }

            // Seek to the node, skip over its type (1 unsigned int) and transform (16 floats),
            // and read its parent id.
            if (seekTo(nodeId, ref->type) == nullptr ||
                _stream->seek(sizeof(unsigned int) + sizeof(float) * 16, SEEK_CUR) == false) {
                Log::Error("Failed to skip over node type and transform for node '{}' in bundle '{}'.", nodeId, _path);
                _corrupt = true;
                return std::nullopt;
            }
            std::string parentId = readString();
            if (parentId.empty())
                return nodeId;
            nodeId = std::move(parentId);
        }
    }

    //----------------------------------------------------------------------------
    void Bundle::resolveJointReferences(Scene* sceneContext, Node* nodeContext) noexcept {
        assert(_stream);

        for (const std::unique_ptr<MeshSkinData>& skinData : _meshSkins) {
            assert(skinData->skin);
            MeshSkin& skin = *skinData->skin;
            loadSkinJoints(*skinData, sceneContext, nodeContext);

            // Set the root joint.
            Joint* rootJoint = skin.getJoint((unsigned int)0);
            if (!rootJoint) {
                Log::Error("A mesh skin in bundle '{}' has no joint '{}'.", _path,
                           skinData->joints.empty() ? std::string() : skinData->joints.front());
                _corrupt = true;
                continue;
            }

            // A parent that is a joint of the skin is the root instead.
            Node* top = rootJoint;
            for (Node* parent = top->getParent(); parent != nullptr; parent = parent->getParent()) {
                if (skin.getJointIndex(static_cast<Joint*>(parent)) != -1)
                    rootJoint = static_cast<Joint*>(parent);
                top = parent;
            }

            // No parent currently set for this joint. Look up its parent id in case it references a
            // node that was not yet loaded as part of the mesh skin's joint list.
            const std::optional<std::string> topId = findTopmostNodeId(top->getId());
            if (!topId)
                return;

            // Kept alive by the node tree it joins.
            if (*topId != rootJoint->getId())
                std::ignore = loadNode(*topId, sceneContext, nodeContext);

            skin.setRootJoint(rootJoint);

            // Remove the joint hierarchy from the scene since it is owned by the mesh skin.
            if (sceneContext)
                sceneContext->removeNode(skin._rootNode.get());
        }
        _meshSkins.clear();
    }

    //----------------------------------------------------------------------------
    void Bundle::readAnimation(Scene* scene) noexcept {
        const std::string animationId = readString();

        // Read the number of animation channels in this animation.
        unsigned int animationChannelCount;
        if (!read(&animationChannelCount)) {
            Log::Error("Failed to read animation channel count for animation '{}'.", animationId);
            return;
        }

        AnimationPtr animation = nullptr;
        for (size_t i = 0; i < animationChannelCount && !_corrupt; i++) {
            animation = readAnimationChannel(scene, animation, animationId);
        }
    }

    //----------------------------------------------------------------------------
    void Bundle::readAnimations(Scene* scene) noexcept {
        // Read the number of animations in this object.
        unsigned int animationCount;
        if (!read(&animationCount)) {
            Log::Error("Failed to read the number of animations in the scene.");
            return;
        }

        for (size_t i = 0; i < animationCount && !_corrupt; i++) {
            readAnimation(scene);
        }
    }

    //----------------------------------------------------------------------------
    AnimationPtr Bundle::readAnimationChannel(Scene* scene, AnimationPtr animation,
                                              const std::string& animationId) noexcept {
        // Read target id.
        const std::string targetId = readString();
        if (targetId.empty()) {
            Log::Error("Failed to read target id for animation '{}'.", animationId);
            _corrupt = true;
            return nullptr;
        }

        // Read target attribute.
        unsigned int targetAttribute;
        if (!read(&targetAttribute)) {
            Log::Error("Failed to read target attribute for animation '{}'.", animationId);
            return nullptr;
        }

        // Search for a node that matches the target. Without one, the channel is read and skipped.
        AnimationTarget* target = scene->findNode(targetId);
        if (!target) {
            Log::Error("Failed to find the animation target (with id '{}') for animation '{}'.", targetId, animationId);
            std::ignore = readAnimationChannelData(nullptr, animationId, nullptr, 0);
            return animation;
        }

        return readAnimationChannelData(animation, animationId, target, targetAttribute);
    }

    //----------------------------------------------------------------------------
    AnimationPtr Bundle::readAnimationChannelData(AnimationPtr animation, const std::string& id,
                                                  AnimationTarget* target, unsigned int targetAttribute) noexcept {
        std::vector<unsigned int> keyTimes;
        std::vector<float> values;
        std::vector<float> tangentsIn;
        std::vector<float> tangentsOut;
        std::vector<unsigned int> interpolation;

        // Length of the arrays.
        unsigned int keyTimesCount;
        unsigned int valuesCount;
        unsigned int tangentsInCount;
        unsigned int tangentsOutCount;
        unsigned int interpolationCount;

        if (!readArray(&keyTimesCount, &keyTimes, sizeof(unsigned int)) || !readArray(&valuesCount, &values) ||
            !readArray(&tangentsInCount, &tangentsIn) || !readArray(&tangentsOutCount, &tangentsOut) ||
            !readArray(&interpolationCount, &interpolation, sizeof(unsigned int))) {
            Log::Error("Failed to read the key frames of animation '{}'.", id);
            return nullptr;
        }

        if (targetAttribute > 0) {
            // The counts come from the file; creating the channel checks that they match.
            assert(target);
            if (animation == nullptr) {
                // TODO: This code currently assumes LINEAR only.
                animation = target->createAnimation(id, targetAttribute, std::span(keyTimes).first(keyTimesCount),
                                                    values, Curve::LINEAR);
            } else {
                target->addToAnimation(*animation, targetAttribute, std::span(keyTimes).first(keyTimesCount), values,
                                       Curve::LINEAR);
            }
        }

        return animation;
    }

    //----------------------------------------------------------------------------
    Result<std::shared_ptr<Mesh>> Bundle::loadMesh(const std::string& id) noexcept {
        if (!find(id)) {
            Log::Error("No mesh '{}' in bundle '{}'.", id, _path);
            return fail(ErrorCode::NotFound);
        }
        clearLoadSession();
        std::shared_ptr<Mesh> mesh = loadMesh(id, emptyString());
        if (!mesh)
            return fail(ErrorCode::InvalidData);
        return mesh;
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<Mesh> Bundle::loadMesh(const std::string& id, const std::string& nodeId) noexcept {
        assert(_stream);

        // Save the file position.
        long position = _stream->position();
        if (position == -1L) {
            Log::Error("Failed to save the current file position before loading mesh '{}'.", id);
            return nullptr;
        }

        // Seek to the specified mesh.
        if (seekTo(id, kBundleTypeMesh) == nullptr) {
            Log::Error("Failed to locate ref for mesh '{}'.", id);
            _corrupt = true;
            return nullptr;
        }

        // Read mesh data.
        auto meshData = readMeshData();
        if (meshData == nullptr) {
            Log::Error("Failed to load mesh data for mesh '{}'.", id);
            _corrupt = true;
            return nullptr;
        }

        // Create mesh.
        auto mesh = Mesh::createMesh(meshData->vertexFormat, meshData->vertexCount, false);
        if (mesh == nullptr) {
            Log::Error("Failed to create mesh '{}'.", id);
            return nullptr;
        }

        mesh->_url = _path;
        mesh->_url += "#";
        mesh->_url += id;

        mesh->setVertexBytes(meshData->vertexData.get(),
                             std::size_t{meshData->vertexCount} * meshData->vertexFormat.getVertexSize(), 0);

        mesh->_boundingBox.set(meshData->boundingBox);
        mesh->_boundingSphere.set(meshData->boundingSphere);

        // Create mesh parts.
        for (const MeshPartData& partData : meshData->parts) {
            auto part = mesh->addPart(partData.primitiveType, partData.indexFormat, partData.indexCount, false);
            if (part == nullptr) {
                Log::Error("Failed to create mesh part for mesh '{}'.", id);
                return nullptr;
            }
            part->setIndexBytes(partData.indexData.get(), 0, partData.indexCount);
        }

        // Restore file pointer.
        if (_stream->seek(position, SEEK_SET) == false) {
            Log::Error("Failed to restore file pointer after loading mesh '{}'.", id);
            _corrupt = true;
            return nullptr;
        }

        return mesh;
    }

    //----------------------------------------------------------------------------
    /**
     * Returns true if every index in a mesh part's data refers to one of the mesh's vertices, so
     * neither the GPU nor the physics module reads past the vertex data.
     */
    [[nodiscard]] static bool indicesAreInRange(const unsigned char* data, unsigned int indexCount,
                                                unsigned int indexSize, unsigned int vertexCount) noexcept {
        for (unsigned int i = 0; i < indexCount; ++i) {
            std::uint32_t index = 0;
            switch (indexSize) {
                case 1: index = data[i]; break;
                case 2: {
                    std::uint16_t value;
                    memcpy(&value, data + std::size_t{i} * 2, 2);
                    index = value;
                    break;
                }
                default: memcpy(&index, data + std::size_t{i} * 4, 4); break;
            }
            if (index >= vertexCount)
                return false;
        }
        return true;
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Bundle::MeshData> Bundle::readMeshData() noexcept {
        // Read vertex format/elements. There are at most one element per usage.
        unsigned int vertexElementCount;
        if (!read(&vertexElementCount)) {
            Log::Error("Failed to load vertex element count.");
            return nullptr;
        }
        if (vertexElementCount < 1 || vertexElementCount > toUnderlying(VertexFormat::TEXCOORD7)) {
            Log::Error("Failed to load mesh data; invalid vertex element count ({}).", vertexElementCount);
            _corrupt = true;
            return nullptr;
        }

        auto vertexElements = std::make_unique<VertexFormat::Element[]>(vertexElementCount);
        for (size_t i = 0; i < vertexElementCount; ++i) {
            unsigned int vUsage, vSize;
            if (!read(&vUsage) || !read(&vSize)) {
                Log::Error("Failed to load vertex usage and size.");
                return nullptr;
            }
            if (vUsage < toUnderlying(VertexFormat::POSITION) || vUsage > toUnderlying(VertexFormat::TEXCOORD7) ||
                vSize < 1 || vSize > 4) {
                Log::Error("Failed to load mesh data; invalid vertex element (usage {}, size {}).", vUsage, vSize);
                _corrupt = true;
                return nullptr;
            }

            vertexElements[i].usage = static_cast<VertexFormat::Usage>(vUsage);
            vertexElements[i].size = vSize;
        }

        auto meshData = std::make_unique<MeshData>(VertexFormat(std::span(vertexElements.get(), vertexElementCount)));

        // Read vertex data.
        const unsigned int vertexSize = meshData->vertexFormat.getVertexSize();
        unsigned int vertexByteCount;
        if (!read(&vertexByteCount)) {
            Log::Error("Failed to load vertex byte count.");
            return nullptr;
        }
        if (vertexByteCount == 0 || vertexByteCount % vertexSize != 0 || !_stream->hasBytesFor(vertexByteCount)) {
            Log::Error("Failed to load mesh data; invalid vertex byte count ({} for vertices of {} bytes).",
                       vertexByteCount, vertexSize);
            _corrupt = true;
            return nullptr;
        }

        meshData->vertexCount = vertexByteCount / vertexSize;
        // The vertex size is a whole number of floats, so the data is too.
        meshData->vertexData = std::make_unique_for_overwrite<float[]>(vertexByteCount / sizeof(float));
        if (!readBytes(meshData->vertexData.get(), 1, vertexByteCount)) {
            Log::Error("Failed to load vertex data.");
            return nullptr;
        }

        // Read mesh bounds (bounding box and bounding sphere).
        if (!readBytes(&meshData->boundingBox.min.x, 4, 3) || !readBytes(&meshData->boundingBox.max.x, 4, 3) ||
            !readBytes(&meshData->boundingSphere.center.x, 4, 3) ||
            !readBytes(&meshData->boundingSphere.radius, 4, 1)) {
            Log::Error("Failed to load mesh bounds.");
            return nullptr;
        }

        // Read mesh parts.
        unsigned int meshPartCount;
        if (!read(&meshPartCount)) {
            Log::Error("Failed to load mesh part count.");
            return nullptr;
        }
        for (size_t i = 0; i < meshPartCount; ++i) {
            // Read primitive type, index format and index count.
            unsigned int pType, iFormat, iByteCount;
            if (!read(&pType) || !read(&iFormat) || !read(&iByteCount)) {
                Log::Error("Failed to load the type and index format of mesh part {}.", i);
                return nullptr;
            }

            // Bundles store both as GL values.
            const std::optional<Mesh::PrimitiveType> primitiveType = primitiveTypeFromGl(pType);
            const std::optional<Mesh::IndexFormat> indexFormat = indexFormatFromGl(iFormat);
            if (!primitiveType || !indexFormat) {
                Log::Error("Unsupported primitive type ({}) or index format ({}) for mesh part with index {}.", pType,
                           iFormat, i);
                _corrupt = true;
                return nullptr;
            }

            MeshPartData& partData = meshData->parts.emplace_back();
            partData.primitiveType = *primitiveType;
            partData.indexFormat = *indexFormat;

            unsigned int indexSize = 0;
            switch (partData.indexFormat) {
                case Mesh::INDEX8: indexSize = 1; break;
                case Mesh::INDEX16: indexSize = 2; break;
                case Mesh::INDEX32: indexSize = 4; break;
            }

            if (iByteCount % indexSize != 0 || !_stream->hasBytesFor(iByteCount)) {
                Log::Error("Mesh part {} is corrupt: {} bytes of indices.", i, iByteCount);
                _corrupt = true;
                return nullptr;
            }
            partData.indexCount = iByteCount / indexSize;
            partData.indexData = std::make_unique_for_overwrite<unsigned char[]>(iByteCount);
            if (!readBytes(partData.indexData.get(), 1, iByteCount)) {
                Log::Error("Failed to read index data for mesh part with index {}.", i);
                return nullptr;
            }
            if (!indicesAreInRange(partData.indexData.get(), partData.indexCount, indexSize, meshData->vertexCount)) {
                Log::Error("Mesh part {} is corrupt: an index is past its {} vertices.", i, meshData->vertexCount);
                _corrupt = true;
                return nullptr;
            }
        }

        return meshData;
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Bundle::MeshData> Bundle::readMeshData(const std::string& url) noexcept {
        if (url.empty()) {
            Log::Error("Mesh data URL must be non-empty.");
            return nullptr;
        }

        // Parse URL (formatted as 'bundle#id').
        std::string urlstring(url);
        size_t pos = urlstring.find('#');
        if (pos == std::string::npos) {
            Log::Error("Invalid mesh data URL '{}' (must be of the form 'bundle#id').", url);
            return nullptr;
        }

        std::string file = urlstring.substr(0, pos);
        std::string id = urlstring.substr(pos + 1);

        // Load bundle.
        const Result<BundlePtr> bundle = Bundle::create(file);
        if (!bundle) {
            Log::Error("Failed to load bundle '{}'.", file);
            return nullptr;
        }

        // Seek to mesh with specified ID in bundle.
        if ((*bundle)->seekTo(id, kBundleTypeMesh) == nullptr) {
            Log::Error("Failed to load ref from bundle '{}' for mesh with id '{}'.", file, id);
            return nullptr;
        }

        // Read mesh data from current file position.
        return (*bundle)->readMeshData();
    }

    //----------------------------------------------------------------------------
    Stream* Bundle::seekToObject(const std::string& id, unsigned int type) noexcept {
        return seekTo(id, type) ? _stream.get() : nullptr;
    }

    //----------------------------------------------------------------------------
    void Bundle::setTransform(std::span<const float, 16> values, Transform* transform) noexcept {
        assert(transform);

        // Load array into transform.
        Matrix matrix(values.data());
        Vector3 scale, translation;
        Quaternion rotation;
        std::ignore = matrix.decompose(&scale, &rotation, &translation);
        transform->setScale(scale);
        transform->setTranslation(translation);
        transform->setRotation(rotation);
    }

    //----------------------------------------------------------------------------
    const std::string& Bundle::getObjectId(unsigned int index) const noexcept {
        assert(_references);

        if (index >= _referencesSpan.size()) {
            return emptyString();
        }

        return _references[index].id;
    }

}  // namespace OnePlay::Scenes

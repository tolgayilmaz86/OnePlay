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
#include <oneplay/graphics/Effect.h>
#include <oneplay/renderer/Material.h>
#include <oneplay/renderer/Pass.h>
#include <oneplay/renderer/Technique.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/utils/AllocationStats.h>

#include <array>
#include <string_view>

namespace {
    LOG_DECLARE_MODULE(Material);
}

using namespace OnePlay::Core;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Renderer {

    //----------------------------------------------------------------------------
    Material::~Material() {
        // shared_ptr handles cleanup automatically
        _techniques.clear();
    }

    //----------------------------------------------------------------------------
    Result<MaterialPtr> Material::create(const std::string& url) noexcept {
        return create(url, (PassCallback) nullptr, nullptr);
    }

    //----------------------------------------------------------------------------
    Result<MaterialPtr> Material::create(const std::string& url, PassCallback callback, void* cookie) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        // Load the material properties from file.
        const Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
        if (!loaded) {
            Log::Warning("Failed to create material from file: {}", url);
            return fail(loaded.error());
        }
        const std::unique_ptr<Properties>& properties = *loaded;

        return create(properties->getNamespace().length() > 0 ? properties.get() : properties->getNextNamespace(),
                      callback, cookie);
    }

    //----------------------------------------------------------------------------
    Result<MaterialPtr> Material::create(Properties* materialProperties) noexcept {
        return create(materialProperties, (PassCallback) nullptr, nullptr);
    }

    //----------------------------------------------------------------------------
    Result<MaterialPtr> Material::create(Properties* materialProperties, PassCallback callback, void* cookie) noexcept {
        // Check if the Properties is valid and has a valid namespace.
        if (!materialProperties || materialProperties->getNamespace() != "material") {
            Log::Error("Properties object must be non-null and have namespace equal to 'material'.");
            return fail(ErrorCode::InvalidData);
        }

        // Create new material from the file passed in.
        MaterialPtr material = std::make_shared<Material>(Core::FactoryKey<Material>{});

        // Load uniform value parameters for this material.
        loadRenderState(material.get(), materialProperties);

        materialProperties->rewind();
        // Go through all the material properties and create techniques under this material.
        Properties* techniqueProperties = nullptr;
        while ((techniqueProperties = materialProperties->getNextNamespace())) {
            if (techniqueProperties->getNamespace() == "technique") {
                if (Result<void> loaded = loadTechnique(material.get(), techniqueProperties, callback, cookie);
                    !loaded) {
                    Log::Error("Failed to load technique for material.");
                    return fail(loaded.error());
                }
            }
        }

        // Set the current technique to the first found technique.
        if (material->getTechniqueCount() > 0) {
            Technique* t = material->getTechniqueByIndex(0);
            if (t)
                material->_currentTechnique = t;
        }
        return material;
    }

    //----------------------------------------------------------------------------
    MaterialPtr Material::create(Effect* effect) noexcept {
        assert(effect);

        // Create a new material with a single technique and pass for the given effect.
        MaterialPtr material = std::make_shared<Material>(Core::FactoryKey<Material>{});

        auto technique = Technique::create(kEmptyString, material.get());
        material->_techniques.push_back(technique);

        auto pass = Pass::create(kEmptyString, technique.get());
        pass->_effect = effect->shared_from_this();
        technique->_passes.push_back(pass);

        material->_currentTechnique = technique.get();

        return material;
    }

    //----------------------------------------------------------------------------
    Result<MaterialPtr> Material::create(const std::string& vshPath, const std::string& fshPath,
                                         const std::string& defines) noexcept {
        // Create a new material with a single technique and pass for the given effect
        MaterialPtr material = std::make_shared<Material>(Core::FactoryKey<Material>{});

        auto technique = Technique::create(kEmptyString, material.get());
        material->_techniques.push_back(technique);

        auto pass = Pass::create(kEmptyString, technique.get());
        if (Result<void> initialized = pass->initialize(vshPath, fshPath, defines); !initialized) {
            Log::Warning("Failed to create pass for material: vertexShader = {}, fragmentShader = {}, defines = {}",
                         vshPath, fshPath, defines);
            return fail(initialized.error());
        }
        technique->_passes.push_back(pass);

        material->_currentTechnique = technique.get();

        return material;
    }

    //----------------------------------------------------------------------------
    Technique* Material::getTechniqueByIndex(unsigned int index) const noexcept {
        assert(index < _techniques.size());
        return _techniques.at(index).get();
    }

    //----------------------------------------------------------------------------
    Technique* Material::getTechnique(std::string_view id) const noexcept {
        auto it = std::ranges::find_if(_techniques, [&id](const TechniquePtr& t) {
            return t->getId() == id;
        });

        return it != _techniques.end() ? it->get() : nullptr;
    }

    //----------------------------------------------------------------------------
    void Material::setTechnique(std::string_view id) noexcept {
        Technique* t = getTechnique(id);
        if (t)
            _currentTechnique = t;
    }

    //----------------------------------------------------------------------------
    void Material::setNodeBinding(Node* node) noexcept {
        RenderState::setNodeBinding(node);

        for (size_t i = 0, count = _techniques.size(); i < count; ++i)
            _techniques[i]->setNodeBinding(node);
    }

    //----------------------------------------------------------------------------
    MaterialPtr Material::clone(NodeCloneContext& context) const noexcept {
        MaterialPtr material = std::make_shared<Material>(Core::FactoryKey<Material>{});
        RenderState::cloneInto(material.get(), context);

        for (const auto& technique : _techniques) {
            assert(technique);
            auto techniqueClone = technique->clone(material.get(), context);
            material->_techniques.push_back(techniqueClone);
            if (_currentTechnique == technique.get()) {
                material->_currentTechnique = techniqueClone.get();
            }
        }
        return material;
    }

    //----------------------------------------------------------------------------
    Result<void> Material::loadTechnique(Material* material, Properties* techniqueProperties, PassCallback callback,
                                         void* cookie) noexcept {
        assert(material);
        assert(techniqueProperties);

        // Create a new technique.
        auto technique = Technique::create(techniqueProperties->getId(), material);
        material->_techniques.push_back(technique);

        // Load uniform value parameters for this technique.
        loadRenderState(technique.get(), techniqueProperties);

        // Go through all the properties and create passes under this technique.
        techniqueProperties->rewind();
        Properties* passProperties = nullptr;
        while ((passProperties = techniqueProperties->getNextNamespace())) {
            if (passProperties->getNamespace() == "pass") {
                // Create and load passes.
                if (Result<void> loaded = loadPass(technique.get(), passProperties, callback, cookie); !loaded) {
                    Log::Error("Failed to create pass for technique.");
                    return loaded;
                }
            }
        }

        return {};
    }

    //----------------------------------------------------------------------------
    Result<void> Material::loadPass(Technique* technique, Properties* passProperties, PassCallback callback,
                                    void* cookie) noexcept {
        assert(passProperties);
        assert(technique);

        // Fetch shader info required to create the effect of this technique.
        const std::string vertexShaderPath(passProperties->getString("vertexShader"));
        const std::string fragmentShaderPath(passProperties->getString("fragmentShader"));
        const std::string passDefines(passProperties->getString("defines"));

        // Create the pass
        auto pass = Pass::create(passProperties->getId(), technique);

        // Load render state.
        loadRenderState(pass.get(), passProperties);

        // If a pass callback was specified, call it and add the result to our list of defines
        std::string allDefines = !passDefines.empty() ? passDefines : "";
        if (callback) {
            std::string customDefines = callback(pass.get(), cookie);
            if (customDefines.length() > 0) {
                if (allDefines.length() > 0)
                    allDefines += ';';
                allDefines += customDefines;
            }
        }

        // Initialize/compile the effect with the full set of defines
        if (Result<void> initialized = pass->initialize(vertexShaderPath, fragmentShaderPath, allDefines);
            !initialized) {
            Log::Warning("Failed to create pass for technique.");
            return initialized;
        }

        // Add the new pass to the technique.
        technique->_passes.push_back(pass);

        return {};
    }

    //----------------------------------------------------------------------------
    static bool isMaterialKeyword(const std::string& str) noexcept {
        static constexpr std::array<std::string_view, 3> reservedKeywords = {"vertexShader", "fragmentShader",
                                                                             "defines"};
        for (const auto keyword : reservedKeywords) {
            if (keyword == str) {
                return true;
            }
        }
        return false;
    }

    //----------------------------------------------------------------------------
    static Texture::Filter parseTextureFilterMode(std::string_view str, Texture::Filter defaultValue) noexcept {
        if (str.empty()) {
            Log::Error("Texture filter mode string must be non-null and non-empty.");
            return defaultValue;
        } else if (str == "NEAREST") {
            return Texture::NEAREST;
        } else if (str == "LINEAR") {
            return Texture::LINEAR;
        } else if (str == "NEAREST_MIPMAP_NEAREST") {
            return Texture::NEAREST_MIPMAP_NEAREST;
        } else if (str == "LINEAR_MIPMAP_NEAREST") {
            return Texture::LINEAR_MIPMAP_NEAREST;
        } else if (str == "NEAREST_MIPMAP_LINEAR") {
            return Texture::NEAREST_MIPMAP_LINEAR;
        } else if (str == "LINEAR_MIPMAP_LINEAR") {
            return Texture::LINEAR_MIPMAP_LINEAR;
        } else {
            Log::Error("Unsupported texture filter mode string ('{}').", str);
            return defaultValue;
        }
    }

    //----------------------------------------------------------------------------
    static Texture::Wrap parseTextureWrapMode(std::string_view str, Texture::Wrap defaultValue) noexcept {
        if (str.empty()) {
            Log::Error("Texture wrap mode string must be non-null and non-empty.");
            return defaultValue;
        } else if (str == "REPEAT") {
            return Texture::REPEAT;
        } else if (str == "CLAMP") {
            return Texture::CLAMP;
        } else {
            Log::Error("Unsupported texture wrap mode string ('{}').", str);
            return defaultValue;
        }
    }

    //----------------------------------------------------------------------------
    void Material::loadRenderState(RenderState* renderState, Properties* properties) noexcept {
        assert(renderState);
        assert(properties);

        // Rewind the properties to start reading from the start.
        properties->rewind();

        while (auto property = properties->getNextProperty()) {
            const auto& name = property->name;

            if (isMaterialKeyword(name))
                continue;  // keyword - skip

            switch (properties->getType()) {
                case Properties::NUMBER: renderState->getParameter(name)->setValue(properties->getFloat()); break;
                case Properties::VECTOR2:
                    if (const auto vector2 = properties->get<Vector2>(kEmptyString))
                        renderState->getParameter(name)->setValue(*vector2);
                    break;
                case Properties::VECTOR3:
                    if (const auto vector3 = properties->get<Vector3>(kEmptyString))
                        renderState->getParameter(name)->setValue(*vector3);
                    break;
                case Properties::VECTOR4:
                    if (const auto vector4 = properties->get<Vector4>(kEmptyString))
                        renderState->getParameter(name)->setValue(*vector4);
                    break;
                case Properties::MATRIX:
                    if (const auto matrix = properties->get<Matrix>(kEmptyString))
                        renderState->getParameter(name)->setValue(*matrix);
                    break;
                default: {
                    // Assume this is a parameter auto-binding.
                    renderState->setParameterAutoBinding(name, std::string(properties->getString()));
                } break;
            }
        }

        // Rewind the properties to start reading from the start.
        properties->rewind();

        // Iterate through all child namespaces searching for samplers and render state blocks.
        Properties* ns;
        while ((ns = properties->getNextNamespace())) {
            std::string name;
            if (ns->getNamespace() == "sampler") {
                // Read the texture uniform name.
                name = ns->getId();
                if (name.empty()) {
                    Log::Error("Texture sampler is missing required uniform name.");
                    continue;
                }

                // Get the texture path.
                const std::optional<std::string> path = ns->get<FilePath>("path");
                if (!path) {
                    Log::Error("Texture sampler '{}' is missing required image file path.", name);
                    continue;
                }

                // Read texture state (booleans default to 'false' if not present).
                bool mipmap = ns->getBool("mipmap");
                Texture::Wrap wrapS = parseTextureWrapMode(ns->getString("wrapS"), Texture::REPEAT);
                Texture::Wrap wrapT = parseTextureWrapMode(ns->getString("wrapT"), Texture::REPEAT);
                Texture::Wrap wrapR = Texture::REPEAT;
                if (ns->exists("wrapR")) {
                    wrapR = parseTextureWrapMode(ns->getString("wrapR"), Texture::REPEAT);
                }
                Texture::Filter minFilter = parseTextureFilterMode(
                    ns->getString("minFilter"), mipmap ? Texture::NEAREST_MIPMAP_LINEAR : Texture::LINEAR);
                Texture::Filter magFilter = parseTextureFilterMode(ns->getString("magFilter"), Texture::LINEAR);

                // Set the sampler parameter.
                assert(renderState->getParameter(name));
                Texture::Sampler* sampler = renderState->getParameter(name)->setValue(*path, mipmap);
                if (sampler) {
                    sampler->setWrapMode(wrapS, wrapT, wrapR);
                    sampler->setFilterMode(minFilter, magFilter);
                }
            } else if (ns->getNamespace() == "renderState") {
                while (auto property = ns->getNextProperty()) {
                    assert(renderState->getStateBlock());
                    renderState->getStateBlock()->setState(property->name, std::string(ns->getString()));
                }
            }
        }
    }

}  // namespace OnePlay::Renderer

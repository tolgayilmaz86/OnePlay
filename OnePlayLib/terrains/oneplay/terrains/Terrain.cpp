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
#include <oneplay/scenes/Node.h>
#include <oneplay/terrains/Terrain.h>
#include <oneplay/terrains/TerrainPatch.h>

namespace {
    LOG_DECLARE_MODULE(Terrain);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Terrains {

    // Default terrain material path
    static constexpr auto kTerrainMaterial = "res/materials/terrain.material.yaml";

    // The default square size of terrain patches for a terrain that
    // does not have an explicitly specified patch size.
    static constexpr unsigned int kDefaultTerrainPatchSize = 32;

    // The default height of a terrain that does not have an explicitly
    // specified terrain size, expressed as a ratio of the average
    // of the dimensions of the terrain heightfield:
    //
    //   heightMax = (image.width + image.height) / 2 * kDefaultTerrainHeightRatio
    //
    static constexpr float kDefaultTerrainHeightRatio = 0.3f;

    //----------------------------------------------------------------------------
    static float getDefaultHeight(unsigned int width, unsigned int height) noexcept;

    //----------------------------------------------------------------------------
    TerrainPtr Terrain::create(const std::string& path) noexcept {
        return create(path, nullptr);
    }

    //----------------------------------------------------------------------------
    TerrainPtr Terrain::create(Properties* properties) noexcept {
        return create(properties->getNamespace(), properties);
    }

    //----------------------------------------------------------------------------
    TerrainPtr Terrain::create(const std::string& path, Properties* properties) noexcept {
        // Terrain properties
        Properties* p = properties;
        std::unique_ptr<Properties> ownedProperties;
        Properties* pTerrain = nullptr;
        HeightFieldPtr heightfield = nullptr;
        Vector3 terrainSize;
        int patchSize = 0;
        int detailLevels = 1;
        float skirtScale = 0;
        std::string normalMap;
        std::string materialPath;

        if (!p && !path.empty()) {
            if (Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(path))
                ownedProperties = *std::move(loaded);
            p = ownedProperties.get();
        }

        if (!p) {
            Log::Warning("Failed to properties for terrain: {}", path);
            return nullptr;
        }

        pTerrain = p->getNamespace().length() > 0 ? p : p->getNextNamespace();
        if (pTerrain == nullptr) {
            Log::Warning("Invalid terrain definition.");
            return nullptr;
        }

        // Read heightmap info
        Properties* pHeightmap = pTerrain->getNamespace("heightmap", {.byName = true});
        if (pHeightmap) {
            // Read heightmap path
            const std::string heightmap = pHeightmap->get<FilePath>("path").value_or(std::string());
            if (heightmap.empty()) {
                Log::Warning(
                    "No 'path' property supplied in heightmap section of terrain definition: "
                    "{}",
                    path);
                return nullptr;
            }

            const auto ext = FileSystem::getExtension(heightmap);
            if (ext == ".PNG") {
                // Read normalized height values from heightmap image
                heightfield = HeightField::createFromImage(heightmap, 0, 1);
            } else if (ext == ".RAW" || ext == ".R16") {
                // Require additional properties to be specified for RAW files
                const std::optional<Vector2> size = pHeightmap->get<Vector2>("size");
                if (!size) {
                    Log::Warning(
                        "Invalid or missing 'size' attribute in heightmap defintion of terrain "
                        "definition: {}",
                        path);
                    return nullptr;
                }

                // Read normalized height values from RAW file
                heightfield = HeightField::createFromRAW(heightmap, (unsigned int)size->x, (unsigned int)size->y, 0, 1);
            } else {
                // Unsupported heightmap format
                Log::Warning("Unsupported heightmap format ('{}') in terrain definition: {}", heightmap, path);
                return nullptr;
            }
        } else {
            // Try to read 'heightmap' as a simple string property
            const std::string heightmap = pTerrain->get<FilePath>("heightmap").value_or(std::string());
            if (heightmap.empty()) {
                Log::Warning("No 'heightmap' property supplied in terrain definition: {}", path);
                return nullptr;
            }

            std::string ext = FileSystem::getExtension(heightmap);
            if (ext == ".PNG") {
                // Read normalized height values from heightmap image
                heightfield = HeightField::createFromImage(heightmap, 0, 1);
            } else if (ext == ".RAW" || ext == ".R16") {
                Log::Warning(
                    "RAW heightmaps must be specified inside a heightmap block with width and "
                    "height properties.");
                return nullptr;
            } else {
                Log::Warning("Unsupported 'heightmap' format ('{}') in terrain definition: {}.", heightmap, path);
                return nullptr;
            }
        }

        // Read terrain 'size'
        if (pTerrain->exists("size")) {
            if (const std::optional<Vector3> size = pTerrain->get<Vector3>("size")) {
                terrainSize = *size;
            } else {
                Log::Warning("Invalid 'size' value ('{}') in terrain definition: {}", pTerrain->getString("size"),
                             path);
            }
        }

        // Read terrain 'patch size'
        if (pTerrain->exists("patchSize")) {
            patchSize = pTerrain->getInt("patchSize");
        }

        // Read terrain 'detailLevels'
        if (pTerrain->exists("detailLevels")) {
            detailLevels = pTerrain->getInt("detailLevels");
        }

        // Read 'skirtScale'
        if (pTerrain->exists("skirtScale")) {
            skirtScale = pTerrain->getFloat("skirtScale");
        }

        // Read 'normalMap'
        normalMap = pTerrain->getString("normalMap");

        // Read 'material'
        materialPath = pTerrain->getString("material", "");

        if (heightfield == nullptr) {
            Log::Warning("Failed to read heightfield heights for terrain definition: {}", path);
            return nullptr;
        }

        if (terrainSize.isZero()) {
            terrainSize.set(heightfield->getColumnCount(),
                            getDefaultHeight(heightfield->getColumnCount(), heightfield->getRowCount()),
                            heightfield->getRowCount());
        }

        if (patchSize <= 0 || patchSize > (int)heightfield->getColumnCount() ||
            patchSize > (int)heightfield->getRowCount()) {
            patchSize =
                std::min(heightfield->getRowCount(), std::min(heightfield->getColumnCount(), kDefaultTerrainPatchSize));
        }

        if (detailLevels <= 0)
            detailLevels = 1;

        if (skirtScale < 0)
            skirtScale = 0;

        // Compute terrain scale
        Vector3 scale(terrainSize.x / (heightfield->getColumnCount() - 1), terrainSize.y,
                      terrainSize.z / (heightfield->getRowCount() - 1));

        // Create terrain
        TerrainPtr terrain = create(heightfield.get(), scale, (unsigned int)patchSize, (unsigned int)detailLevels,
                                    skirtScale, normalMap, materialPath, pTerrain);

        return terrain;
    }

    //----------------------------------------------------------------------------
    TerrainPtr Terrain::create(HeightField* heightfield, const Vector3& scale, unsigned int patchSize,
                               unsigned int detailLevels, float skirtScale, const std::string& normalMapPath,
                               const std::string& materialPath) noexcept {
        return create(heightfield, scale, patchSize, detailLevels, skirtScale, normalMapPath, materialPath, nullptr);
    }

    //----------------------------------------------------------------------------
    TerrainPtr Terrain::create(HeightField* heightfield, const Vector3& scale, unsigned int patchSize,
                               unsigned int detailLevels, float skirtScale, const std::string& normalMapPath,
                               const std::string& materialPath, Properties* properties) noexcept {
        assert(heightfield);

        // Create the terrain object
        TerrainPtr terrain = std::make_shared<Terrain>(Core::FactoryKey<Terrain>{});
        terrain->_heightfield = heightfield->shared_from_this();
        terrain->_materialPath = materialPath.empty() ? kTerrainMaterial : materialPath;

        // Store terrain local scaling so it can be applied to the heightfield
        terrain->_localScale.set(scale);

        if (!normalMapPath.empty()) {
            // Without its normal map (the error is logged), the terrain is lit by its vertex normals.
            if (Core::Result<SamplerPtr> normalMap = Texture::Sampler::create(normalMapPath, true)) {
                terrain->_normalMap = *std::move(normalMap);
                terrain->_normalMap->setWrapMode(Texture::CLAMP, Texture::CLAMP);
                assert(terrain->_normalMap->getTexture()->getType() == Texture::TEXTURE_2D);
            }
        }

        // Compute the maximum step size, which is a function of our lowest level of detail.
        // This determines how many vertices will be skipped per triange/quad on the lowest
        // level detail terrain patch.
        unsigned int maxStep = (unsigned int)std::pow(2.0, (double)(detailLevels - 1));
        terrain->createPatches(patchSize, maxStep, skirtScale);

        // Read additional layer information from properties (if specified)
        if (properties)
            terrain->readLayers(*properties);

        // Load materials for all patches
        std::ranges::for_each(terrain->_patches, [](const auto& patch) {
            std::ignore = patch->updateMaterial();
        });

        return terrain;
    }

    //----------------------------------------------------------------------------
    void Terrain::createPatches(unsigned int patchSize, unsigned int maxStep, float skirtScale) noexcept {
        const unsigned int width = _heightfield->getColumnCount();
        const unsigned int height = _heightfield->getRowCount();
        float halfWidth = (width - 1) * 0.5f;
        float halfHeight = (height - 1) * 0.5f;

        unsigned int x1, x2, z1, z2;
        unsigned int row = 0;
        for (size_t z = 0; z < height - 1; z = z2, ++row) {
            z1 = z;
            z2 = std::min(z1 + patchSize, height - 1);

            // Columns count from 0 in every row.
            unsigned int column = 0;
            for (size_t x = 0; x < width - 1; x = x2, ++column) {
                x1 = x;
                x2 = std::min(x1 + patchSize, width - 1);

                // Create this patch
                std::unique_ptr<TerrainPatch> patch =
                    TerrainPatch::create(this, _patches.size(), row, column, _heightfield->getArray(), width, height,
                                         x1, z1, x2, z2, -halfWidth, -halfHeight, maxStep, skirtScale);

                // Append the new patch's local bounds to the terrain local bounds (the patches keep
                // the bounds up to date).
                _boundingBox.merge(patch->getBoundingBox(false));

                _patches.push_back(std::move(patch));
            }
        }
    }

    //----------------------------------------------------------------------------
    /** Returns the channel of a blend map a name picks: R, G, B or A, or 0 to 3; 0 for another. */
    static int blendChannelOf(std::string_view channel) noexcept {
        if (channel.empty())
            return 0;
        switch (std::toupper(channel[0])) {
            case 'G':
            case '1': return 1;
            case 'B':
            case '2': return 2;
            case 'A':
            case '3': return 3;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    void Terrain::readLayers(Properties& properties) noexcept {
        Properties* lp;
        int index = -1;
        while ((lp = properties.getNextNamespace()) != nullptr) {
            if (lp->getNamespace() != "layer")
                continue;

            // If there is no explicitly specified index for this layer, assume it's the 'next' layer
            if (lp->exists("index"))
                index = lp->getInt("index");
            else
                ++index;

            // Read layer textures
            std::string textureMap;
            Vector2 textureRepeat;
            if (Properties* t = lp->getNamespace("texture", {.byName = true})) {
                textureMap = t->get<FilePath>("path").value_or(textureMap);
                textureRepeat = t->get<Vector2>("repeat").value_or(Vector2(1, 1));
            }

            std::string blendMap;
            int blendChannel = 0;
            if (Properties* b = lp->getNamespace("blend", {.byName = true})) {
                blendMap = b->get<FilePath>("path").value_or(blendMap);
                blendChannel = blendChannelOf(b->getString("channel"));
            }

            // Get the patch row and column this layer applies to (-1: all).
            const int layerRow = lp->exists("row") ? lp->getInt("row") : -1;
            const int layerColumn = lp->exists("column") ? lp->getInt("column") : -1;

            if (!setLayer(index, textureMap, textureRepeat, blendMap, blendChannel, layerRow, layerColumn))
                Log::Warning("Failed to load terrain layer: {}", textureMap);
        }
    }

    //----------------------------------------------------------------------------
    void Terrain::setNode(Node* node) noexcept {
        if (_node != node) {
            Drawable::setNode(node);

            _nodeChanged.disconnect();
            if (_node)
                _nodeChanged = _node->onChanged.connect<&Terrain::transformChanged>(*this);

            // Update patch node bindings
            for (size_t i = 0, count = _patches.size(); i < count; ++i) {
                _patches[i]->updateNodeBindings();
            }
            _dirtyFlags |= DIRTY_FLAG_INVERSE_WORLD;
        }
    }

    //----------------------------------------------------------------------------
    void Terrain::transformChanged(Transform* transform) noexcept {
        _dirtyFlags |= DIRTY_FLAG_INVERSE_WORLD;
    }

    //----------------------------------------------------------------------------
    const Matrix& Terrain::getInverseWorldMatrix() const noexcept {
        if (_dirtyFlags & DIRTY_FLAG_INVERSE_WORLD) {
            _dirtyFlags &= ~DIRTY_FLAG_INVERSE_WORLD;

            if (_node) {
                _inverseWorldMatrix.set(_node->getWorldMatrix());
            } else {
                _inverseWorldMatrix = Matrix::identity();
            }
            // Apply local scale and invert
            _inverseWorldMatrix.scale(_localScale);
            std::ignore = _inverseWorldMatrix.invert();
        }
        return _inverseWorldMatrix;
    }

    //----------------------------------------------------------------------------
    bool Terrain::setLayer(int index, const std::string& texturePath, const Vector2& textureRepeat,
                           const std::string& blendPath, int blendChannel, int row, int column) noexcept {
        if (texturePath.empty())
            return false;

        // Set layer on applicable patches
        bool result = true;
        for (size_t i = 0, count = _patches.size(); i < count; ++i) {
            TerrainPatch* patch = _patches[i].get();

            if ((row == -1 || (int)patch->_row == row) && (column == -1 || (int)patch->_column == column)) {
                if (!patch->setLayer(index, texturePath, textureRepeat, blendPath, blendChannel))
                    result = false;
            }
        }
        return result;
    }

    //----------------------------------------------------------------------------
    void Terrain::setFlag(Flags flag, bool on) noexcept {
        const bool changed = _flags.has(flag) != on;
        _flags.set(flag, on);

        if (flag == DEBUG_PATCHES && changed) {
            // Dirty all materials since they need to be updated to support debug drawing
            for (size_t i = 0, count = _patches.size(); i < count; ++i) {
                _patches[i]->setMaterialDirty();
            }
        }
    }

    //----------------------------------------------------------------------------
    float Terrain::getHeight(float x, float z) const noexcept {
        // Calculate the correct x, z position relative to the heightfield data.
        float cols = _heightfield->getColumnCount();
        float rows = _heightfield->getRowCount();

        assert(cols > 0);
        assert(rows > 0);

        // Since the specified coordinates are in world space, we need to use the
        // inverse of our world matrix to transform the world x,z coords back into
        // local heightfield coordinates for indexing into the height array.
        Vector3 v = getInverseWorldMatrix() * Vector3(x, 0.0f, z);
        x = v.x + (cols - 1) * 0.5f;
        z = v.z + (rows - 1) * 0.5f;

        // Get the unscaled height value from the HeightField
        float height = _heightfield->getHeight(x, z);

        // Apply world scale to the height value
        if (_node) {
            Vector3 worldScale;
            _node->getWorldMatrix().getScale(&worldScale);
            height *= worldScale.y;
        }

        // Apply local scale
        height *= _localScale.y;

        return height;
    }

    //----------------------------------------------------------------------------
    unsigned int Terrain::draw(bool wireframe) noexcept {
        size_t visibleCount = 0;
        for (size_t i = 0, count = _patches.size(); i < count; ++i) {
            visibleCount += _patches[i]->draw(wireframe);
        }
        return visibleCount;
    }

    //----------------------------------------------------------------------------
    DrawablePtr Terrain::cloneDrawable(NodeCloneContext& context) const noexcept {
        // A terrain owns its patches, height field and materials; cloning one is not supported.
        Log::Warning("A terrain is not cloned: terrains cannot be cloned; create another one instead.");
        return nullptr;
    }

    //----------------------------------------------------------------------------
    static float getDefaultHeight(unsigned int width, unsigned int height) noexcept {
        // When terrain height is not specified, we'll use a default height of ~ 0.3 of the image dimensions
        return ((width + height) * 0.5f) * kDefaultTerrainHeightRatio;
    }

}  // namespace OnePlay::Terrains

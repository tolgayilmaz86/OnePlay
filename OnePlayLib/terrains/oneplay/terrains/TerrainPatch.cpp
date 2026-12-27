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
#include <oneplay/graphics/MeshPart.h>
#include <oneplay/renderer/Pass.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/terrains/Terrain.h>
#include <oneplay/terrains/TerrainPatch.h>

namespace {
    LOG_DECLARE_MODULE(TerrainPatch);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Terrains {

    /**
     * Custom material auto-binding resolver for terrain.
     */
    class TerrainAutoBindingResolver : RenderState::AutoBindingResolver {
        bool resolveAutoBinding(const std::string& autoBinding, Node* node,
                                MaterialParameter* parameter) noexcept override;
    };

    static TerrainAutoBindingResolver g_autoBindingResolver;
    static int g_currentPatchIndex = -1;

    //----------------------------------------------------------------------------
    TerrainPatch::~TerrainPatch() = default;

    //----------------------------------------------------------------------------
    std::unique_ptr<TerrainPatch> TerrainPatch::create(Terrain* terrain, unsigned int index, unsigned int row,
                                                       unsigned int column, float* heights, unsigned int width,
                                                       unsigned int height, unsigned int x1, unsigned int z1,
                                                       unsigned int x2, unsigned int z2, float xOffset, float zOffset,
                                                       unsigned int maxStep, float verticalSkirtSize) noexcept {
        // Create patch
        auto patch = std::make_unique<TerrainPatch>(Core::FactoryKey<TerrainPatch>{});
        patch->_terrain = terrain;
        patch->_index = index;
        patch->_row = row;
        patch->_column = column;

        // Add patch lods
        for (size_t step = 1; step <= maxStep; step *= 2) {
            patch->addLOD(heights, width, height, x1, z1, x2, z2, xOffset, zOffset, step, verticalSkirtSize);
        }

        // Set our bounding box using the base LOD mesh
        BoundingBox& bounds = patch->_boundingBox;
        bounds.set(patch->_levels[0]->model->getMesh()->getBoundingBox());

        return patch;
    }

    //----------------------------------------------------------------------------
    Material* TerrainPatch::getMaterial(int index) const noexcept {
        if (index == -1) {
            Scene* scene = _terrain->_node ? _terrain->_node->getScene() : nullptr;
            Camera* camera = scene ? scene->getActiveCamera() : nullptr;
            // Without a camera there is no distance to choose by: take the most detailed level.
            if (!camera)
                return _levels[0]->model->getMaterial();
            _level = const_cast<TerrainPatch*>(this)->computeLOD(camera, getBoundingBox(true));
            return _levels[_level]->model->getMaterial();
        }
        return _levels[index]->model->getMaterial();
    }

    //----------------------------------------------------------------------------
    /**
     * Steps along a row or a column of a patch: from its start (a skirt first, when there are skirts)
     * in steps to its end, and a skirt last. Returns false past the end.
     */
    static bool nextGridLine(unsigned int& i, unsigned int end, unsigned int step, bool noSkirts,
                             bool& skirt) noexcept {
        if (i == end) {
            if (noSkirts || skirt)
                return false;
            skirt = true;
            return true;
        }
        if (skirt)
            skirt = false;
        else
            i = std::min(i + step, end);
        return true;
    }

    //----------------------------------------------------------------------------
    /** Returns the indices of a patch's triangle strip, of the given number of vertices across and down. */
    static std::vector<std::uint16_t> stripIndices(unsigned int patchWidth, unsigned int patchHeight,
                                                   unsigned int indexCount) noexcept {
        std::vector<std::uint16_t> indices(indexCount);
        unsigned int index = 0;
        for (unsigned int z = 0; z < patchHeight - 1; ++z) {
            unsigned int i1 = z * patchWidth;
            unsigned int i2 = (z + 1) * patchWidth;

            // Move left to right for even rows and right to left for odd rows.
            // Note that this results in two degenerate triangles between rows
            // for stitching purposes, but actually does not require any extra
            // indices to achieve this.
            if (z > 0) {
                // Add degenerate indices to connect strips
                indices[index] = indices[index - 1];
                ++index;
                indices[index++] = z % 2 == 0 ? i1 : i2 + ((int)patchWidth - 1);
            }

            // Add row strip
            if (z % 2 == 0) {
                for (size_t x = 0; x < patchWidth; ++x) {
                    indices[index++] = i1 + x;
                    indices[index++] = i2 + x;
                }
            } else {
                for (int x = (int)patchWidth - 1; x >= 0; --x) {
                    indices[index++] = i2 + x;
                    indices[index++] = i1 + x;
                }
            }
        }
        assert(index == indexCount);
        return indices;
    }

    //----------------------------------------------------------------------------
    Vector3 TerrainPatch::computeNormal(const LodGrid& grid, unsigned int x, unsigned int z, float vx,
                                        float vz) noexcept {
        float* heights = grid.heights;
        const unsigned int width = grid.width;
        const unsigned int height = grid.height;
        const unsigned int step = grid.step;
        float stepXScaled = step * _terrain->_localScale.x;
        float stepZScaled = step * _terrain->_localScale.z;

        Vector3 p(vx, computeHeight(heights, width, x, z), vz);
        Vector3 w(
            Vector3(x >= step ? vx - stepXScaled : vx, computeHeight(heights, width, x >= step ? x - step : x, z), vz),
            p);
        Vector3 e(Vector3(x < width - step ? vx + stepXScaled : vx,
                          computeHeight(heights, width, x < width - step ? x + step : x, z), vz),
                  p);
        Vector3 s(
            Vector3(vx, computeHeight(heights, width, x, z >= step ? z - step : z), z >= step ? vz - stepZScaled : vz),
            p);
        Vector3 n(Vector3(vx, computeHeight(heights, width, x, z < height - step ? z + step : z),
                          z < height - step ? vz + stepZScaled : vz),
                  p);
        Vector3 normals[4];
        Vector3::cross(n, w, &normals[0]);
        Vector3::cross(w, s, &normals[1]);
        Vector3::cross(e, n, &normals[2]);
        Vector3::cross(s, e, &normals[3]);
        Vector3 normal = -(normals[0] + normals[1] + normals[2] + normals[3]);
        normal.normalize();
        return normal;
    }

    //----------------------------------------------------------------------------
    void TerrainPatch::writeLodVertex(const LodGrid& grid, unsigned int x, unsigned int z, bool xskirt, bool zskirt,
                                      float* v, Vector3& min, Vector3& max) noexcept {
        // Compute position - apply the local scale of the terrain into the vertex data
        v[0] = (x + grid.xOffset) * _terrain->_localScale.x;
        v[1] = computeHeight(grid.heights, grid.width, x, z);
        if (xskirt || zskirt)
            v[1] -= grid.verticalSkirtSize * _terrain->_localScale.y;
        v[2] = (z + grid.zOffset) * _terrain->_localScale.z;

        // Update bounding box min/max (don't include vertical skirt vertices in bounding box)
        if (!(xskirt || zskirt)) {
            min.x = std::min(min.x, v[0]);
            min.y = std::min(min.y, v[1]);
            min.z = std::min(min.z, v[2]);
            max.x = std::max(max.x, v[0]);
            max.y = std::max(max.y, v[1]);
            max.z = std::max(max.z, v[2]);
        }

        // Compute normal
        if (!_terrain->_normalMap) {
            const Vector3 normal = computeNormal(grid, x, z, v[0], v[2]);
            v[3] = normal.x;
            v[4] = normal.y;
            v[5] = normal.z;
            v += 3;
        }

        v += 3;

        // Compute texture coord
        v[0] = (float)x / (grid.width - 1);
        v[1] = 1.0f - (float)z / (grid.height - 1);
        if (xskirt) {
            float offset = grid.verticalSkirtSize / grid.width;
            v[0] = x == grid.x1 ? v[0] - offset : v[0] + offset;
        } else if (zskirt) {
            float offset = grid.verticalSkirtSize / grid.height;
            v[1] = z == grid.z1 ? v[1] - offset : v[1] + offset;
        }
    }

    //----------------------------------------------------------------------------
    unsigned int TerrainPatch::writeLodVertices(const LodGrid& grid, std::vector<float>& vertices,
                                                unsigned int vertexElements, Vector3& min, Vector3& max) noexcept {
        const bool skirts = grid.verticalSkirtSize > 0;
        const bool noSkirts = grid.verticalSkirtSize == 0;
        const size_t vertexCount = vertices.size() / vertexElements;
        unsigned int index = 0;
        bool zskirt = skirts;
        for (unsigned int z = grid.z1;;) {
            bool xskirt = skirts;
            for (unsigned int x = grid.x1;;) {
                assert(index < vertexCount);
                writeLodVertex(grid, x, z, xskirt, zskirt, vertices.data() + (index * vertexElements), min, max);
                index++;
                if (!nextGridLine(x, grid.x2, grid.step, noSkirts, xskirt))
                    break;
            }
            if (!nextGridLine(z, grid.z2, grid.step, noSkirts, zskirt))
                break;
        }
        return index;
    }

    //----------------------------------------------------------------------------
    void TerrainPatch::addLOD(float* heights, unsigned int width, unsigned int height, unsigned int x1, unsigned int z1,
                              unsigned int x2, unsigned int z2, float xOffset, float zOffset, unsigned int step,
                              float verticalSkirtSize) noexcept {
        // Allocate vertex data for this patch
        unsigned int patchWidth;
        unsigned int patchHeight;
        if (step == 1) {
            patchWidth = (x2 - x1) + 1;
            patchHeight = (z2 - z1) + 1;
        } else {
            patchWidth = (x2 - x1) / step + ((x2 - x1) % step == 0 ? 0 : 1) + 1;
            patchHeight = (z2 - z1) / step + ((z2 - z1) % step == 0 ? 0 : 1) + 1;
        }

        if (patchWidth < 2 || patchHeight < 2)
            return;  // ignore this level, not enough geometry

        if (verticalSkirtSize > 0.0f) {
            patchWidth += 2;
            patchHeight += 2;
        }

        unsigned int vertexCount = patchHeight * patchWidth;
        unsigned int vertexElements = _terrain->_normalMap ? 5 : 8;  //<x,y,z>[i,j,k]<u,v>
        std::vector<float> vertices(vertexCount * vertexElements);

        Vector3 min(FLT_MAX, FLT_MAX, FLT_MAX);
        Vector3 max(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        const LodGrid grid{heights, width, height, x1, z1, x2, z2, xOffset, zOffset, step, verticalSkirtSize};
        [[maybe_unused]] const unsigned int written = writeLodVertices(grid, vertices, vertexElements, min, max);
        assert(written == vertexCount);

        Vector3 center(min + ((max - min) * 0.5f));

        // Create mesh
        VertexFormat::Element elements[3];
        elements[0] = VertexFormat::Element(VertexFormat::POSITION, 3);
        if (_terrain->_normalMap) {
            elements[1] = VertexFormat::Element(VertexFormat::TEXCOORD0, 2);
        } else {
            elements[1] = VertexFormat::Element(VertexFormat::NORMAL, 3);
            elements[2] = VertexFormat::Element(VertexFormat::TEXCOORD0, 2);
        }
        // Braces: with parentheses, GCC reads this line as a function declaration.
        VertexFormat format{std::span(elements).first(_terrain->_normalMap ? 2 : 3)};
        auto mesh = Mesh::createMesh(format, vertexCount);
        mesh->setVertexData(vertices);
        mesh->setBoundingBox(BoundingBox(min, max));
        mesh->setBoundingSphere(BoundingSphere(center, center.distance(max)));

        // Add mesh part for indices
        unsigned int indexCount = (patchWidth * 2) *       // # indices per row of tris
                                      (patchHeight - 1) +  // # rows of tris
                                  (patchHeight - 2) * 2;   // # degenerate tris

        // Support a maximum number of indices of USHRT_MAX. Any more indices we will require breaking
        // up the terrain into smaller patches.
        if (indexCount > USHRT_MAX) {
            Log::Warning(
                "Index count of {} for terrain patch exceeds the limit of 65535. Please "
                "specifiy a "
                "smaller patch size.",
                indexCount);
            assert(indexCount <= USHRT_MAX);
        }

        auto part = mesh->addPart(Mesh::TRIANGLE_STRIP, Mesh::INDEX16, indexCount);
        part->setIndexData(stripIndices(patchWidth, patchHeight, indexCount));

        // Add this level - vectors clean up automatically when function exits
        _levels.push_back(std::make_unique<Level>());
        _levels.back()->model = Model::create(mesh);
    }

    //----------------------------------------------------------------------------
    void TerrainPatch::deleteLayer(std::unique_ptr<Layer>& layer) noexcept {
        // Release layer samplers - with shared_ptr, just reset the entry
        if (layer->textureIndex != -1 && layer->textureIndex < (int)_samplers.size()) {
            // Check if this sampler is only referenced by this layer (use_count == 1)
            if (_samplers[layer->textureIndex].use_count() == 1) {
                _samplers[layer->textureIndex].reset();
            }
            // Note: If use_count > 1, other layers share this sampler, so we don't reset
        }

        if (layer->blendIndex != -1 && layer->blendIndex < (int)_samplers.size()) {
            if (_samplers[layer->blendIndex].use_count() == 1) {
                _samplers[layer->blendIndex].reset();
            }
        }
        // unique_ptr will be automatically deleted when erased from set
    }

    //----------------------------------------------------------------------------
    int TerrainPatch::addSampler(const std::string& path) noexcept {
        // TODO: Support shared samplers stored in Terrain class for layers that span all patches
        // on the terrain (row == col == -1).

        // Load the texture. If this texture is already loaded, it will return
        // a pointer to the same one, with its ref count incremented.
        const Core::Result<TexturePtr> loaded = Texture::create(path, true);
        if (!loaded)
            return -1;
        const TexturePtr& texture = *loaded;

        // Textures should only be 2D
        if (texture->getType() != Texture::TEXTURE_2D) {
            return -1;
        }

        int firstAvailableIndex = -1;
        for (size_t i = 0, count = _samplers.size(); i < count; ++i) {
            SamplerPtr& sampler = _samplers[i];

            if (!sampler && firstAvailableIndex == -1) {
                firstAvailableIndex = (int)i;
            } else if (sampler && sampler->getTexture() == texture.get()) {
                // A sampler was already added for this texture.
                // With shared_ptr, it's already reference counted.
                return (int)i;
            }
        }

        // Add a new sampler to the list
        SamplerPtr sampler = Texture::Sampler::create(texture);

        // This may need to be clamp in some cases to prevent edge bleeding?  Possibly a
        // configuration variable in the future.
        sampler->setWrapMode(Texture::REPEAT, Texture::REPEAT);
        sampler->setFilterMode(Texture::LINEAR_MIPMAP_LINEAR, Texture::LINEAR);
        if (firstAvailableIndex != -1) {
            _samplers[firstAvailableIndex] = sampler;
            return firstAvailableIndex;
        }

        _samplers.push_back(sampler);
        return (int)(_samplers.size() - 1);
    }

    //----------------------------------------------------------------------------
    bool TerrainPatch::setLayer(int index, const std::string& texturePath, const Vector2& textureRepeat,
                                const std::string& blendPath, int blendChannel) noexcept {
        // If there is an existing layer at this index, delete it
        for (auto it = _layers.begin(); it != _layers.end(); ++it) {
            if ((*it)->index == index) {
                deleteLayer(const_cast<std::unique_ptr<Layer>&>(*it));
                _layers.erase(it);
                break;
            }
        }

        // Load texture sampler
        int textureIndex = addSampler(texturePath);
        if (textureIndex == -1)
            return false;

        // Load blend sampler
        int blendIndex = -1;
        if (!blendPath.empty()) {
            blendIndex = addSampler(blendPath);
        }

        // Create the layer
        auto layer = std::make_unique<Layer>();
        layer->index = index;
        layer->textureIndex = textureIndex;
        layer->textureRepeat = textureRepeat;
        layer->blendIndex = blendIndex;
        layer->blendChannel = blendChannel;

        _layers.insert(std::move(layer));

        _bits |= _kTerrainPatchDirtyMaterial;

        return true;
    }

    //----------------------------------------------------------------------------
    std::string TerrainPatch::passCallback(Pass* pass, void* cookie) noexcept {
        TerrainPatch* patch = reinterpret_cast<TerrainPatch*>(cookie);
        assert(patch);

        return patch->passCreated(pass);
    }

    //----------------------------------------------------------------------------
    std::string TerrainPatch::passCreated(Pass* pass) noexcept {
        // Build preprocessor string to be passed to the terrain shader.
        // NOTE: I make heavy use of preprocessor definitions, rather than passing in arrays and doing
        // non-constant array access in the shader. This is due to the fact that non-constant array
        // access in GLES is very slow on some hardware.
        std::ostringstream defines;
        defines << "LAYER_COUNT " << _layers.size();
        defines << ";SAMPLER_COUNT " << _samplers.size();

        if (_terrain->isFlagSet(Terrain::DEBUG_PATCHES)) {
            defines << ";DEBUG_PATCHES";
            pass->getParameter("u_row")->setFloat(_row);
            pass->getParameter("u_column")->setFloat(_column);
        }

        if (_terrain->_normalMap)
            defines << ";NORMAL_MAP";

        // Append texture and blend index constants to preprocessor definition.
        // We need to do this since older versions of GLSL only allow sampler arrays
        // to be indexed using constant expressions (otherwise we could simply pass an
        // array of indices to use for sampler lookup).
        //
        // Rebuild layer lists while we're at it.
        //
        int layerIndex = 0;
        for (const auto& layer : _layers) {
            defines << ";TEXTURE_INDEX_" << layerIndex << " " << layer->textureIndex;
            defines << ";TEXTURE_REPEAT_" << layerIndex << " vec2(" << layer->textureRepeat.x << ","
                    << layer->textureRepeat.y << ")";

            if (layerIndex > 0) {
                defines << ";BLEND_INDEX_" << layerIndex << " " << layer->blendIndex;
                defines << ";BLEND_CHANNEL_" << layerIndex << " " << layer->blendChannel;
            }
            ++layerIndex;
        }

        return defines.str();
    }

    //----------------------------------------------------------------------------
    bool TerrainPatch::updateMaterial() noexcept {
        if (!(_bits & _kTerrainPatchDirtyMaterial))
            return true;

        _bits &= ~_kTerrainPatchDirtyMaterial;

        g_currentPatchIndex = _index;

        for (size_t i = 0, count = _levels.size(); i < count; ++i) {
            Core::Result<MaterialPtr> loaded = Material::create(_terrain->_materialPath, &passCallback, this);
            if (!loaded) {
                Log::Warning("Failed to load material for terrain patch: {}", _terrain->_materialPath);
                g_currentPatchIndex = -1;
                return false;
            }
            MaterialPtr material = *std::move(loaded);

            material->setNodeBinding(_terrain->_node);

            // Set material on this lod level
            _levels[i]->model->setMaterial(material);
        }

        g_currentPatchIndex = -1;

        return true;
    }

    //----------------------------------------------------------------------------
    void TerrainPatch::updateNodeBindings() noexcept {
        g_currentPatchIndex = _index;
        for (size_t i = 0, count = _levels.size(); i < count; ++i) {
            _levels[i]->model->getMaterial()->setNodeBinding(_terrain->_node);
        }
        g_currentPatchIndex = -1;
    }

    //----------------------------------------------------------------------------
    unsigned int TerrainPatch::draw(bool wireframe) noexcept {
        Scene* scene = _terrain->_node ? _terrain->_node->getScene() : nullptr;
        Camera* camera = scene ? scene->getActiveCamera() : nullptr;
        if (!camera)
            return 0;

        // Get our world-space bounding box
        BoundingBox bounds = getBoundingBox(true);

        // If the box does not intersect the view frustum, cull it
        if (_terrain->isFlagSet(Terrain::FRUSTUM_CULLING) && !camera->getFrustum().intersects(bounds))
            return 0;

        if (!updateMaterial())
            return 0;

        // Compute the LOD level from the camera's perspective
        _level = computeLOD(camera, bounds);

        // Draw the model for the current LOD
        return _levels[_level]->model->draw(wireframe);
    }

    //----------------------------------------------------------------------------
    const BoundingBox& TerrainPatch::getBoundingBox(bool worldSpace) const noexcept {
        if (!worldSpace)
            return _boundingBox;

        if (!(_bits & _kTerrainPatchDirtyBounds))
            return _boundingBoxWorld;

        _bits &= ~_kTerrainPatchDirtyBounds;

        // Apply a world-space transformation to our bounding box
        _boundingBoxWorld.set(_boundingBox);

        // Transform the bounding box by the terrain node's world transform.
        if (_terrain->_node)
            _boundingBoxWorld.transform(_terrain->_node->getWorldMatrix());

        return _boundingBoxWorld;
    }

    //----------------------------------------------------------------------------
    unsigned int TerrainPatch::computeLOD(Camera* camera, const BoundingBox& worldBounds) noexcept {
        auto cachedCamera = _camera.lock();
        if (!cachedCamera || cachedCamera.get() != camera) {
            _cameraChanged.disconnect();
            if (camera && camera->getNode()) {
                _camera = camera->getNode()->getCameraPtr();
                if (auto newCamera = _camera.lock())
                    _cameraChanged = newCamera->onChanged.connect<&TerrainPatch::cameraChanged>(*this);
            } else {
                _camera.reset();
            }
            _bits |= _kTerrainPatchDirtyLevel;
        }

        // base level
        if (!_terrain->isFlagSet(Terrain::LEVEL_OF_DETAIL) || _levels.size() == 0)
            return 0;

        if (!(_bits & _kTerrainPatchDirtyLevel))
            return _level;

        _bits &= ~_kTerrainPatchDirtyLevel;

        // Compute LOD to use based on very simple distance metric. TODO: Optimize me.
        Game* game = Game::getInstance();
        Rectangle vp(0, 0, game->getWidth(), game->getHeight());
        Vector3 corners[8];
        Vector2 min(FLT_MAX, FLT_MAX);
        Vector2 max(-FLT_MAX, -FLT_MAX);
        worldBounds.getCorners(corners);
        for (size_t i = 0; i < 8; ++i) {
            const Vector3& corner = corners[i];
            float x, y;
            camera->project(vp, corner, &x, &y);
            min.x = std::min<float>(min.x, x);
            min.y = std::min<float>(min.y, y);

            max.x = std::max<float>(max.x, x);
            max.y = std::max<float>(max.y, y);
        }
        float area = (max.x - min.x) * (max.y - min.y);
        float screenArea = game->getWidth() * game->getHeight() / 10.0f;
        float error = screenArea / area;

        // Level LOD based on distance from camera
        size_t maxLod = _levels.size() - 1;
        size_t lod = (size_t)error;
        lod = std::max(lod, (size_t)0);
        lod = std::min(lod, maxLod);
        _level = lod;

        return _level;
    }

    //----------------------------------------------------------------------------
    const Vector3& TerrainPatch::getAmbientColor() const noexcept {
        Scene* scene = _terrain->_node ? _terrain->_node->getScene() : nullptr;
        return scene ? scene->getAmbientColor() : Vector3::zero();
    }

    //----------------------------------------------------------------------------
    float TerrainPatch::computeHeight(float* heights, unsigned int width, unsigned int x, unsigned int z) noexcept {
        return heights[z * width + x] * _terrain->_localScale.y;
    }

    //----------------------------------------------------------------------------
    bool TerrainPatch::LayerCompare::operator()(const std::unique_ptr<Layer>& lhs,
                                                const std::unique_ptr<Layer>& rhs) const noexcept {
        return (lhs->index < rhs->index);
    }

    //----------------------------------------------------------------------------
    bool TerrainAutoBindingResolver::resolveAutoBinding(const std::string& autoBinding, Node* node,
                                                        MaterialParameter* parameter) noexcept {
        // Local helper functions
        struct HelperFunctions {
            static TerrainPatch* getPatch(Node* node) {
                Terrain* terrain = node->getDrawableAs<Terrain>();
                if (terrain) {
                    if (g_currentPatchIndex >= 0 && g_currentPatchIndex < (int)terrain->_patches.size()) {
                        return terrain->_patches[g_currentPatchIndex].get();
                    }
                }
                return nullptr;
            }
        };

        if (autoBinding == "TERRAIN_LAYER_MAPS") {
            TerrainPatch* patch = HelperFunctions::getPatch(node);
            if (patch && patch->_layers.size() > 0) {
                // Build a temporary array of raw pointers from SamplerPtr vector
                std::vector<const Texture::Sampler*> rawSamplers;
                rawSamplers.reserve(patch->_samplers.size());
                for (const auto& sampler : patch->_samplers) {
                    rawSamplers.push_back(sampler.get());
                }
                // Copied: the vector is temporary.
                parameter->setValues(rawSamplers);
            }
            return true;
        } else if (autoBinding == "TERRAIN_NORMAL_MAP") {
            Terrain* terrain = node->getDrawableAs<Terrain>();
            if (terrain && terrain->_normalMap)
                parameter->setValue(terrain->_normalMap.get());
            return true;
        } else if (autoBinding == "TERRAIN_ROW") {
            TerrainPatch* patch = HelperFunctions::getPatch(node);
            if (patch)
                parameter->setValue((float)patch->_row);
            return true;
        } else if (autoBinding == "TERRAIN_COLUMN") {
            TerrainPatch* patch = HelperFunctions::getPatch(node);
            if (patch)
                parameter->setValue((float)patch->_column);
            return true;
        }

        return false;
    }

}  // namespace OnePlay::Terrains

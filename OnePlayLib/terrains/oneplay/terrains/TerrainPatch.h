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
#include <oneplay/core/Factory.h>
#include <oneplay/graphics/Model.h>
#include <oneplay/renderer/Camera.h>

namespace OnePlay::Terrains {

    class Terrain;
    class TerrainAutoBindingResolver;

    /**
     * Defines a single patch for a Terrain.
     */
    class TerrainPatch {
        friend class Terrain;
        friend class TerrainAutoBindingResolver;

    public:
        /**
         * Constructor.
         *
         * @param key Only TerrainPatch's own factories can make it.
         */
        explicit TerrainPatch(Core::FactoryKey<TerrainPatch> /*key*/) noexcept {}

        /**
         * Destructor.
         */
        ~TerrainPatch();

        /**
         * Gets the number of material for this patch for all level of details.
         *
         * @return The number of material for this patch for all level of details.
         */
        size_t getMaterialCount() const noexcept {
            return _levels.size();
        };

        /**
         * Gets the material for the specified level of detail index or -1 for the current level of
         * detail based on the scene camera.
         *
         * @param index The index for the level of detail to get the material for.
         */
        [[nodiscard]] Renderer::Material* getMaterial(int index = -1) const noexcept;

        /**
         * Gets the local bounding box for this patch, at the base LOD level.
         */
        [[nodiscard]] const Graphics::BoundingBox& getBoundingBox(bool worldSpace) const noexcept;

        /** Called when the camera the level of detail was chosen for changes. */
        void cameraChanged(Renderer::Camera* camera) noexcept {
            _bits |= _kTerrainPatchDirtyLevel;
        };

        /**
         * Internal use only.
         *
         */
        [[nodiscard]] static std::string passCallback(Renderer::Pass* pass, void* cookie) noexcept;

    private:
        /**
         * Hidden copy constructor.
         */
        TerrainPatch(const TerrainPatch&) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        TerrainPatch& operator=(const TerrainPatch&) = delete;

        struct Layer {
            Layer() = default;

            Layer(const Layer&) = default;

            ~Layer() = default;

            Layer& operator=(const Layer&) = delete;

            int index{0};
            int row{-1};
            int column{-1};
            int textureIndex{-1};
            int blendIndex{-1};
            int blendChannel{0};
            Math::Vector2 textureRepeat;
        };

        struct Level {
            Graphics::ModelPtr model;

            Level() = default;
        };

        struct LayerCompare {
            bool operator()(const std::unique_ptr<Layer>& lhs, const std::unique_ptr<Layer>& rhs) const noexcept;
        };

        [[nodiscard]] static std::unique_ptr<TerrainPatch> create(
            Terrain* terrain, unsigned int index, unsigned int row, unsigned int column, float* heights,
            unsigned int width, unsigned int height, unsigned int x1, unsigned int z1, unsigned int x2, unsigned int z2,
            float xOffset, float zOffset, unsigned int maxStep, float verticalSkirtSize) noexcept;

        void addLOD(float* heights, unsigned int width, unsigned int height, unsigned int x1, unsigned int z1,
                    unsigned int x2, unsigned int z2, float xOffset, float zOffset, unsigned int step,
                    float verticalSkirtSize) noexcept;

        [[nodiscard]] bool setLayer(int index, const std::string& texturePath, const Math::Vector2& textureRepeat,
                                    const std::string& blendPath, int blendChannel) noexcept;

        void deleteLayer(std::unique_ptr<Layer>& layer) noexcept;

        [[nodiscard]] int addSampler(const std::string& path) noexcept;

        unsigned int draw(bool wireframe) noexcept;

        [[nodiscard]] bool updateMaterial() noexcept;

        [[nodiscard]] unsigned int computeLOD(Renderer::Camera* camera,
                                              const Graphics::BoundingBox& worldBounds) noexcept;

        [[nodiscard]] const Math::Vector3& getAmbientColor() const noexcept;

        void setMaterialDirty() noexcept {
            _bits |= _kTerrainPatchDirtyMaterial;
        };

        [[nodiscard]] float computeHeight(float* heights, unsigned int width, unsigned int x, unsigned int z) noexcept;

        // The part of a height field one level of detail of a patch covers, and its skirts.
        struct LodGrid {
            float* heights;
            unsigned int width;
            unsigned int height;
            unsigned int x1;
            unsigned int z1;
            unsigned int x2;
            unsigned int z2;
            float xOffset;
            float zOffset;
            unsigned int step;
            float verticalSkirtSize;
        };

        // Writes the vertices of a level of detail, and the box they span; returns how many.
        [[nodiscard]] unsigned int writeLodVertices(const LodGrid& grid, std::vector<float>& vertices,
                                                    unsigned int vertexElements, Math::Vector3& min,
                                                    Math::Vector3& max) noexcept;

        // Writes one vertex: its position, its normal (without a normal map) and its texture coordinates.
        void writeLodVertex(const LodGrid& grid, unsigned int x, unsigned int z, bool xskirt, bool zskirt, float* v,
                            Math::Vector3& min, Math::Vector3& max) noexcept;

        // Returns the normal of the height field at a vertex.
        [[nodiscard]] Math::Vector3 computeNormal(const LodGrid& grid, unsigned int x, unsigned int z, float vx,
                                                  float vz) noexcept;

        void updateNodeBindings() noexcept;

        [[nodiscard]] std::string passCreated(Renderer::Pass* pass) noexcept;

    private:
        static constexpr auto _kTerrainPatchDirtyMaterial = 1;
        static constexpr auto _kTerrainPatchDirtyBounds = 2;
        static constexpr auto _kTerrainPatchDirtyLevel = 4;

        Terrain* _terrain{nullptr};
        unsigned int _index{0};
        unsigned int _row{0};
        unsigned int _column{0};
        std::vector<std::unique_ptr<Level>> _levels{};
        std::set<std::unique_ptr<Layer>, LayerCompare> _layers{};
        std::vector<Renderer::SamplerPtr> _samplers{};
        mutable Graphics::BoundingBox _boundingBox{};
        mutable Graphics::BoundingBox _boundingBoxWorld{};
        mutable Renderer::CameraWeakPtr _camera;
        mutable unsigned int _level{0};
        mutable int _bits{_kTerrainPatchDirtyMaterial | _kTerrainPatchDirtyBounds | _kTerrainPatchDirtyLevel};

        Core::ScopedConnection _cameraChanged;  // To the camera's onChanged.
    };

}  // namespace OnePlay::Terrains

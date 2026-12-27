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
#include <oneplay/math/Matrix.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/sprites/TileSet.h>

namespace {
    LOG_DECLARE_MODULE(TileSet);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Sprites {

    // The most tiles a tile set may have, far more than a map needs: their sources take 128 MiB.
    static constexpr std::uint64_t kMaxTileCount = 16'777'216;

    //----------------------------------------------------------------------------
    TileSet::~TileSet() = default;

    //----------------------------------------------------------------------------
    TileSetPtr TileSet::create(const std::string& imagePath, float tileWidth, float tileHeight, unsigned int rowCount,
                               unsigned int columnCount) noexcept {
        assert(tileWidth > 0 && tileHeight > 0);
        assert(rowCount > 0 && columnCount > 0);

        // In 64 bits, so that large counts cannot overflow into a small one.
        if (std::uint64_t{rowCount} * columnCount > kMaxTileCount) {
            Log::Error("A tile set of {} rows and {} columns has more than {} tiles.", rowCount, columnCount,
                       kMaxTileCount);
            return nullptr;
        }

        std::shared_ptr<SpriteBatch> batch = SpriteBatch::create(imagePath);
        if (!batch)
            return nullptr;
        batch->getSampler()->setWrapMode(Texture::CLAMP, Texture::CLAMP);
        batch->getSampler()->setFilterMode(Texture::Filter::NEAREST, Texture::Filter::NEAREST);
        batch->getStateBlock()->setDepthWrite(false);
        batch->getStateBlock()->setDepthTest(true);

        TileSetPtr tileset = std::make_shared<TileSet>(Core::FactoryKey<TileSet>{});
        tileset->_batch = std::move(batch);
        tileset->_tiles = std::make_unique<Vector2[]>(rowCount * columnCount);
        // (-1, -1) marks an empty tile: draw() skips tiles with a negative source.
        std::fill_n(tileset->_tiles.get(), rowCount * columnCount, Vector2(-1.0f, -1.0f));
        tileset->_tileWidth = tileWidth;
        tileset->_tileHeight = tileHeight;
        tileset->_rowCount = rowCount;
        tileset->_columnCount = columnCount;
        tileset->_width = tileWidth * columnCount;
        tileset->_height = tileHeight * rowCount;
        return tileset;
    }

    //----------------------------------------------------------------------------
    TileSetPtr TileSet::create(Properties* properties) noexcept {
        // Check if the Properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "tileset") {
            Log::Error("Properties object must be non-null and have namespace equal to 'tileset'.");
            return nullptr;
        }

        // Get image path.
        const std::string imagePath(properties->getString("path"));
        if (imagePath.empty()) {
            Log::Error("TileSet is missing required image file path.");
            return nullptr;
        }

        // Get set size
        int rows = properties->getInt("rows");
        if (rows <= 0) {
            Log::Error("TileSet row count must be greater then zero.");
            return nullptr;
        }
        int columns = properties->getInt("columns");
        if (columns <= 0) {
            Log::Error("TileSet column count must be greater then zero.");
            return nullptr;
        }

        // Get tile size
        float tileWidth = properties->getFloat("tileWidth");
        if (tileWidth <= 0) {
            Log::Error("TileSet tile width must be greater then zero.");
            return nullptr;
        }
        float tileHeight = properties->getFloat("tileHeight");
        if (tileHeight <= 0) {
            Log::Error("TileSet tile height must be greater then zero.");
            return nullptr;
        }

        // Create tile set
        TileSetPtr set = TileSet::create(imagePath, tileWidth, tileHeight, rows, columns);
        if (!set)
            return nullptr;

        // Get color
        if (const std::optional<Vector4> color = properties->get<Color>("color"))
            set->setColor(*color);

        // Get opacity
        if (properties->exists("opacity")) {
            set->setOpacity(properties->getFloat("opacity"));
        }

        // Get tile sources
        properties->rewind();
        Properties* tileProperties = nullptr;
        while ((tileProperties = properties->getNextNamespace())) {
            if (tileProperties->getNamespace() == "tile") {
                const std::optional<Vector2> cell = tileProperties->get<Vector2>("cell");
                const std::optional<Vector2> source = tileProperties->get<Vector2>("source");
                if (cell && source && cell->x >= 0 && cell->y >= 0 && cell->x < set->_columnCount &&
                    cell->y < set->_rowCount) {
                    set->_tiles[(int)cell->y * set->_columnCount + (int)cell->x] = *source;
                }
            }
        }

        return set;
    }

    //----------------------------------------------------------------------------
    void TileSet::setTileSource(unsigned int column, unsigned int row, const Vector2& source) noexcept {
        assert(column < _columnCount);
        assert(row < _rowCount);

        _tiles[row * _columnCount + column] = source;
    }

    //----------------------------------------------------------------------------
    void TileSet::getTileSource(unsigned int column, unsigned int row, Vector2* source) noexcept {
        assert(column < _columnCount);
        assert(row < _rowCount);
        assert(source);

        source->x = _tiles[row * _columnCount + column].x;
        source->y = _tiles[row * _columnCount + column].y;
    }

    //----------------------------------------------------------------------------
    unsigned int TileSet::draw(bool wireframe) noexcept {
        // Apply scene camera projection and translation offsets
        Vector3 position = Vector3::zero();
        if (_node && _node->getScene()) {
            Camera* activeCamera = _node->getScene()->getActiveCamera();
            if (activeCamera) {
                Node* cameraNode = _node->getScene()->getActiveCamera()->getNode();
                if (cameraNode) {
                    // Scene projection
                    Matrix projectionMatrix;
                    projectionMatrix = _node->getProjectionMatrix();
                    _batch->setProjectionMatrix(projectionMatrix);

                    position.x -= cameraNode->getTranslationWorld().x;
                    position.y -= cameraNode->getTranslationWorld().y;
                }
            }

            // Apply node translation offsets
            Vector3 translation = _node->getTranslationWorld();
            position.x += translation.x;
            position.y += translation.y;
            position.z += translation.z;
        }

        // Draw each cell in the tile set
        position.y += _tileHeight * (_rowCount - 1);
        float xStart = position.x;
        _batch->start();
        for (size_t row = 0; row < _rowCount; row++) {
            for (size_t col = 0; col < _columnCount; col++) {
                Vector2 scale = Vector2(_tileWidth, _tileHeight);

                // Negative values are skipped to allow blank tiles
                if (_tiles[row * _columnCount + col].x >= 0 && _tiles[row * _columnCount + col].y >= 0) {
                    Rectangle source = Rectangle(_tiles[row * _columnCount + col].x, _tiles[row * _columnCount + col].y,
                                                 _tileWidth, _tileHeight);
                    _batch->draw(position, source, scale, Vector4(_color.x, _color.y, _color.z, _color.w * _opacity),
                                 Vector2(0.5f, 0.5f), Radians());
                }

                position.x += _tileWidth;
            }
            position.x = xStart;
            position.y -= _tileHeight;
        }
        _batch->finish();
        return 1;
    }

    //----------------------------------------------------------------------------
    DrawablePtr TileSet::cloneDrawable(NodeCloneContext& context) const noexcept {
        auto tilesetClone = std::make_shared<TileSet>(Core::FactoryKey<TileSet>{});

        // Clone properties
        tilesetClone->_rowCount = _rowCount;
        tilesetClone->_columnCount = _columnCount;
        tilesetClone->_tiles = std::make_unique<Vector2[]>(_rowCount * _columnCount);
        std::copy_n(_tiles.get(), _rowCount * _columnCount, tilesetClone->_tiles.get());
        tilesetClone->_tileWidth = _tileWidth;
        tilesetClone->_tileHeight = _tileHeight;
        tilesetClone->_width = _tileWidth * _columnCount;
        tilesetClone->_height = _tileHeight * _rowCount;
        tilesetClone->_opacity = _opacity;
        tilesetClone->_color = _color;
        // The clone draws with the same sprite batch; without one it would crash when drawn.
        tilesetClone->_batch = _batch;

        return tilesetClone;
    }

}  // namespace OnePlay::Sprites

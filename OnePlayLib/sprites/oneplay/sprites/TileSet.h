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
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/graphics/SpriteBatch.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/scenes/Properties.h>

#include <memory>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Sprites {

    class TileSet;

    /** Shared pointer type for TileSet. */
    using TileSetPtr = std::shared_ptr<TileSet>;

    /**
     * Defines a grid of tiles for rendering a 2D planer region.
     *
     * The UVs are sourced from the texture atlas image.
     * The columns(x) and rows(y) are set individually for each
     * in the tile set. Specifying a source (x,y) of -1, -1 will allow
     * for tiles in the set to be empty.
     * The size of all the tiles must be equal to the tileWidth/tileHeight
     * provided.
     *
     * To avoid seams in the tiles the tile should be padded with
     * a gutter of duplicate pixels on each side of the region.
     *
     * The tile set does not support rotation or scaling.
     */
    class TileSet final : public Graphics::Drawable {
        friend class Scenes::Node;

    public:
        /** This drawable's type: getType() returns it, and drawableCast checks it. */
        static constexpr Type kType = Type::TILESET;

        /**
         * Returns the type of this drawable.
         */
        [[nodiscard]] Type getType() const noexcept override {
            return kType;
        }

        /**
         * Creates a tile set.
         *
         * @param imagePath The path to the image to create the sprite from.
         * @param tileWidth The width of each tile in the tile set.
         * @param tileHeight The height of each tile in the tile set.
         * @param rowCount The number of tile rows.
         * @param columnCount The number of tile columns.
         *
         * @return The tile set created.
         */
        [[nodiscard]] static TileSetPtr create(const std::string& imagePath, float tileWidth, float tileHeight,
                                               unsigned int rowCount, unsigned int columnCount) noexcept;

        /**
         * Creates a tile set from a properties object.
         *
         * @param properties The properties object to load from.
         * @return The tile set created.
         */
        [[nodiscard]] static TileSetPtr create(Scenes::Properties* properties) noexcept;

        /**
         * Constructor
         *
         * @param key Only TileSet's own factories can make it.
         */
        explicit TileSet(Core::FactoryKey<TileSet> /*key*/) noexcept {}

        /**
         * Destructor
         */
        ~TileSet() override;

        /**
         * Sets the tile source location for the specified column and row.
         *
         * @param column The column to set the source for.
         * @param row The row to set the source for.
         * @param source The source top-left corner where the tile is positioned.
         */
        void setTileSource(unsigned int column, unsigned int row, const Math::Vector2& source) noexcept;

        /**
         * Gets the source clip region and flip flags for the specified column and row.
         *
         * @param column The column to get the source clip region and flip flags for.
         * @param row The row to specify the source clip region and flip flags for.
         * @param source The source region to be returned back.
         * @see Sprite::FlipFlags
         */
        void getTileSource(unsigned int column, unsigned int row, Math::Vector2* source) noexcept;

        /**
         * Gets the width of each tile in the tile set.
         *
         * @return The width of each tile in the tile set.
         */
        [[nodiscard]] float getTileWidth() const noexcept {
            return _tileWidth;
        }

        /**
         * Gets the height of each tile in the tile set.
         *
         * @return The height of each tile in the tile set.
         */
        [[nodiscard]] float getTileHeight() const noexcept {
            return _tileHeight;
        }

        /**
         * Gets the number of tile rows.
         *
         * @return The number of tile rows.
         */
        [[nodiscard]] unsigned int getRowCount() const noexcept {
            return _rowCount;
        }

        /**
         * Gets the number of tile columns.
         *
         * @return The number of tile columns.
         */
        [[nodiscard]] unsigned int getColumnCount() const noexcept {
            return _columnCount;
        }

        /**
         * Gets the overall width of the tileset.
         *
         * @return The overall width of the tileset.
         */
        [[nodiscard]] float getWidth() const noexcept {
            return _width;
        }

        /**
         * Gets the overall width of the tileset.
         *
         * @return The overall width of the tileset.
         */
        [[nodiscard]] float getHeight() const noexcept {
            return _height;
        }

        /**
         * Sets the opacity for the sprite.
         *
         * The range is from full transparent to opaque [0.0,1.0].
         *
         * @param opacity The opacity for the sprite.
         */
        void setOpacity(float opacity) noexcept {
            _opacity = opacity;
        }

        /**
         * Gets the opacity for the sprite.
         *
         * The range is from full transparent to opaque [0.0,1.0].
         *
         * @return The opacity for the sprite.
         */
        [[nodiscard]] float getOpacity() const noexcept {
            return _opacity;
        }

        /**
         * Sets the color (RGBA) for the sprite.
         *
         * @param color The color(RGBA) for the sprite.
         */
        void setColor(const Math::Vector4& color) noexcept {
            _color = color;
        }

        /**
         * Gets the color (RGBA) for the sprite.
         *
         * @return The color(RGBA) for the sprite.
         */
        [[nodiscard]] const Math::Vector4& getColor() const noexcept {
            return _color;
        }

        /**
         * @see Drawable::draw
         */
        unsigned int draw(bool wireframe = false) noexcept override;

    protected:
        /**
         * operator=
         */
        TileSet& operator=(const TileSet& set) noexcept {
            return *this;
        }

        /**
         * @see Drawable::clone
         */
        [[nodiscard]] Graphics::DrawablePtr cloneDrawable(Scenes::NodeCloneContext& context) const noexcept override;

    private:
        std::unique_ptr<Math::Vector2[]> _tiles;
        float _tileWidth{0.0f};
        float _tileHeight{0.0f};
        unsigned int _rowCount{0};
        unsigned int _columnCount{0};
        float _width{0.0f};
        float _height{0.0f};
        std::shared_ptr<Graphics::SpriteBatch> _batch;
        float _opacity{1.0f};
        Math::Vector4 _color{Math::Vector4::one()};
    };

}  // namespace OnePlay::Sprites

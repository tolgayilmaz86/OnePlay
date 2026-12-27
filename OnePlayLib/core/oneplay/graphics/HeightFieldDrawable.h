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
#include <oneplay/graphics/BoundingBox.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/HeightField.h>
#include <oneplay/math/Vector3.h>

namespace OnePlay::Graphics {

    /**
     * A drawable made from a height field, such as a terrain.
     *
     * Physics builds a heightfield collision shape from it, and nodes take their bounds from it,
     * through this interface, so neither needs the terrains module.
     * Drawable::asHeightFieldDrawable returns it.
     */
    class HeightFieldDrawable : public Drawable {
    public:
        /** Returns the heights the drawable is made from. */
        [[nodiscard]] virtual HeightFieldPtr getHeightField() const noexcept = 0;

        /**
         * Returns the scale from height field cells and heights to the node's local space. The node's
         * own world scale applies on top of it.
         */
        [[nodiscard]] virtual const Math::Vector3& getHeightFieldScale() const noexcept = 0;

        /**
         * Returns the height at a point, interpolated between the neighbouring heights and clamped to
         * the drawable's edges.
         *
         * @param x The X coordinate, in world space.
         * @param z The Z coordinate, in world space.
         */
        [[nodiscard]] virtual float getHeight(float x, float z) const noexcept = 0;

        /** Returns the bounding box in the node's local space. */
        [[nodiscard]] virtual const BoundingBox& getBoundingBox() const noexcept = 0;

        /** @copydoc Drawable::getWorldBoundingSphere */
        [[nodiscard]] std::optional<BoundingSphere> getWorldBoundingSphere() const noexcept override;

        /**
         * Returns this drawable, which is a height field.
         *
         * @see Drawable::asHeightFieldDrawable
         */
        [[nodiscard]] HeightFieldDrawable* asHeightFieldDrawable() noexcept override {
            return this;
        }
    };

}  // namespace OnePlay::Graphics

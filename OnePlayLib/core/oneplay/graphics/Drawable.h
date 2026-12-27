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
#include <oneplay/graphics/BoundingSphere.h>

#include <concepts>
#include <memory>
#include <optional>

namespace OnePlay::Animations {
    class Animation;
}  // namespace OnePlay::Animations

namespace OnePlay::Scenes {
    class Node;
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Graphics {

    class Drawable;
    class HeightFieldDrawable;

    /** Shared pointer type for Drawable. */
    using DrawablePtr = std::shared_ptr<Drawable>;

    /**
     * Defines a drawable object that can be attached to a Node.
     *
     * Drawable classes support cloning via the clone() method which returns
     * a shared_ptr for consistent lifetime management across the engine.
     */
    class Drawable {
        friend class Scenes::Node;

    public:
        /**
         * Enumeration of drawable types for fast type identification.
         * Use getType() instead of dynamic_cast for better performance.
         */
        enum class Type { MODEL, SPRITE, PARTICLE_EMITTER, TERRAIN, TILESET, TEXT, FORM };

        /**
         * Constructor.
         */
        Drawable() = default;

        /**
         * Destructor.
         */
        virtual ~Drawable() = default;

        /**
         * Returns this drawable as a height field (a terrain, say), or nullptr if it is not one.
         */
        [[nodiscard]] virtual HeightFieldDrawable* asHeightFieldDrawable() noexcept {
            return nullptr;
        }

        /**
         * Finds an animation of this drawable's own parts (a form's controls, say). Node::getAnimation
         * calls it.
         *
         * @param id The animation's ID; empty for the first animation found.
         * @return The animation, or nullptr if the drawable has none with that ID.
         */
        [[nodiscard]] virtual Animations::Animation* findAnimation(std::string_view id) const noexcept {
            return nullptr;
        }

        /**
         * Returns the type of this drawable.
         * Use this instead of dynamic_cast for type checking.
         *
         * @return The drawable type.
         */
        [[nodiscard]] virtual Type getType() const noexcept = 0;

        /**
         * Draws the object.
         *
         * @param wireframe true if you want to request to draw the wireframe only.
         * @return The number of graphics draw calls required to draw the object.
         */
        virtual unsigned int draw(bool wireframe = false) noexcept = 0;

        /**
         * Gets the node this drawable is attached to.
         *
         * @return The node this drawable is attached to.
         */
        [[nodiscard]] Scenes::Node* getNode() const noexcept {
            return _node;
        }

        /**
         * Clones the drawable and returns a new drawable as shared_ptr.
         *
         * @param context The clone context for tracking cloned objects.
         * @return The newly created drawable as shared_ptr.
         */
        [[nodiscard]] virtual DrawablePtr cloneDrawable(Scenes::NodeCloneContext& context) const noexcept = 0;

        /**
         * Returns the drawable's bounding sphere in world space, which its node's bounding sphere
         * starts from.
         *
         * @return The sphere, or nothing when the drawable adds no bounds, as a sprite or a form.
         */
        [[nodiscard]] virtual std::optional<BoundingSphere> getWorldBoundingSphere() const noexcept {
            return std::nullopt;
        }

    protected:
        /**
         * Sets the node this drawable is attached to.
         *
         * @param node The node this drawable is attached to.
         */
        virtual void setNode(Scenes::Node* node) noexcept {
            _node = node;
        }

        /**
         * Node this drawable is attached to.
         */
        Scenes::Node* _node{nullptr};
    };

    /**
     * A concrete Drawable subtype. Each one names its Drawable::Type in a kType constant, so its
     * run-time type can be checked without dynamic_cast.
     */
    template <typename T>
    concept KnownDrawable = std::derived_from<T, Drawable> && requires {
        { T::kType } -> std::convertible_to<Drawable::Type>;
    };

    /**
     * Returns drawable as a T, or nullptr if it is null or a different type.
     *
     * The engine builds without run-time type information (-fno-rtti), so this replaces
     * dynamic_cast: it compares Drawable::getType() and then uses static_cast.
     */
    template <KnownDrawable T>
    [[nodiscard]] T* drawableCast(Drawable* drawable) noexcept {
        if (!drawable || drawable->getType() != T::kType)
            return nullptr;
        return static_cast<T*>(drawable);
    }

}  // namespace OnePlay::Graphics

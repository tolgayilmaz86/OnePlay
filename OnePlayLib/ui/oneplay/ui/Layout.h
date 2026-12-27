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
#include <oneplay/input/Touch.h>
#include <oneplay/math/Vector2.h>

#include <memory>

namespace OnePlay::UI {

    class Container;
    class Control;
    class Layout;

    /** Shared pointer type for Layout. */
    using LayoutPtr = std::shared_ptr<Layout>;

    /**
     * Defines the layout for containers.
     *
     * Implementations are responsible for positioning, resizing and
     * calling update on all the controls within a container.
     */
    class Layout {
        friend class Container;
        friend class Form;

    public:
        /**
         * Layout types available to containers.
         */
        enum class Type : std::uint8_t {
            /**
             * Flow layout: Controls are placed next to one another horizontally
             * until the right-most edge of the container is reached, at which point
             * a new row is started.
             */
            LAYOUT_FLOW,

            /**
             * Vertical layout: Controls are placed next to one another vertically until
             * the bottom-most edge of the container is reached.
             */
            LAYOUT_VERTICAL,

            /**
             * Absolute layout: Controls are not modified at all by this layout.
             * They must be positioned and sized manually.
             */
            LAYOUT_ABSOLUTE
        };
        using enum Type;

        /**
         * Virtual destructor.
         */
        virtual ~Layout() = default;

        /**
         * Get the type of this layout.
         *
         * @return The type of this layout.
         */
        [[nodiscard]] virtual Type getType() const noexcept = 0;

    protected:
        /**
         * Default constructor.
         */
        Layout() = default;

        /**
         * Position, resize, and update the controls within a container.
         *
         * @param container The container to update.
         */
        virtual void update(const Container* container) noexcept = 0;

        /**
         * Touch callback on touch events.  Coordinates are given relative to the container's
         * content area.
         *
         * @param evt The touch event that occurred.
         * @param x The x position of the touch in pixels. Left edge is zero.
         * @param y The y position of the touch in pixels. Top edge is zero.
         * @param contactIndex The order of occurrence for multiple touch contacts starting at zero.
         *
         * @see Touch::TouchEvent
         */
        [[nodiscard]] virtual bool touchEvent(Input::Touch::TouchEvent evt, int x, int y,
                                              unsigned int contactIndex) noexcept;
    };

}  // namespace OnePlay::UI

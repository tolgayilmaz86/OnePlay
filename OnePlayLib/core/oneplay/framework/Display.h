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
#include <oneplay/core/Flags.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/math/Vector4.h>

#include <cstdint>

namespace OnePlay::Framework {

    /**
     * The game's display: the window's size, the viewport, clearing the frame buffer, and the
     * platform's display settings (vertical sync, multisampling, the cursor). Game owns one, and
     * offers the same functions itself.
     */
    class Display {
        friend class Game;
        friend class InputDispatcher;

    public:
        /**
         * The frame buffer targets to clear; combine them into ClearFlags with |.
         */
        enum class ClearFlag : std::uint8_t {
            CLEAR_COLOR = 1,
            CLEAR_DEPTH = 2,
            CLEAR_STENCIL = 4,
            CLEAR_COLOR_DEPTH = CLEAR_COLOR | CLEAR_DEPTH,
            CLEAR_COLOR_STENCIL = CLEAR_COLOR | CLEAR_STENCIL,
            CLEAR_DEPTH_STENCIL = CLEAR_DEPTH | CLEAR_STENCIL,
            CLEAR_COLOR_DEPTH_STENCIL = CLEAR_COLOR | CLEAR_DEPTH | CLEAR_STENCIL
        };
        using enum ClearFlag;

        /** A set of frame buffer targets to clear. */
        using ClearFlags = Core::Flags<ClearFlag>;

        //----------------------------------------------------------------------------
        [[nodiscard]] friend constexpr ClearFlags operator|(ClearFlag a, ClearFlag b) noexcept {
            return ClearFlags(a) | b;
        }

        /** Makes a display of no size, until the game starts. */
        Display() noexcept = default;

        /** Destroys the display. */
        ~Display() = default;

        Display(const Display&) = delete;
        Display& operator=(const Display&) = delete;

        /**
         * Gets the window width.
         *
         * @return The window width.
         */
        [[nodiscard]] constexpr unsigned int getWidth() const noexcept {
            return _width;
        }

        /**
         * Gets the window height.
         *
         * @return The window height.
         */
        [[nodiscard]] constexpr unsigned int getHeight() const noexcept {
            return _height;
        }

        /**
         * Gets the aspect ratio of the window. (width / height)
         *
         * @return The aspect ratio of the window, or 1 before the window has a size.
         */
        [[nodiscard]] constexpr float getAspectRatio() const noexcept {
            return _height == 0 ? 1.0f : static_cast<float>(_width) / static_cast<float>(_height);
        }

        /**
         * Gets the current viewport.
         *
         * The default viewport is Rectangle(0, 0, getWidth(), getHeight()).
         */
        [[nodiscard]] constexpr const Graphics::Rectangle& getViewport() const noexcept {
            return _viewport;
        }

        /**
         * Sets the current viewport.
         *
         * The x, y, width and height of the viewport must all be positive.
         *
         * @param viewport The viewport.
         */
        void setViewport(const Graphics::Rectangle& viewport) noexcept;

        /**
         * Clears the specified resource buffers to the specified clear values.
         *
         * @param flags The flags indicating which buffers to be cleared.
         * @param clearColor The color value to clear to when the flags includes the color buffer.
         * @param clearDepth The depth value to clear to when the flags includes the depth buffer.
         * @param clearStencil The stencil value to clear to when the flags includes the stencil buffer.
         */
        void clear(ClearFlags flags, const Math::Vector4& clearColor, float clearDepth, int clearStencil) noexcept;

        /**
         * Gets whether vertical sync is enabled.
         *
         * @return true if vsync is enabled; false if not.
         */
        [[nodiscard]] static bool isVsync() noexcept;

        /**
         * Sets whether vertical sync is enabled.
         *
         * @param enable true if vsync is enabled; false if not.
         */
        static void setVsync(bool enable) noexcept;

        /**
         * Sets whether multi-sampling is to be enabled/disabled. Default is disabled.
         *
         * @param enabled true sets multi-sampling to be enabled, false to be disabled.
         */
        static void setMultiSampling(bool enabled) noexcept;

        /**
         * Is multi-sampling enabled.
         *
         * @return true if multi-sampling is enabled.
         */
        [[nodiscard]] static bool isMultiSampling() noexcept;

        /**
         * Sets the visibility of the platform cursor.
         *
         * @param visible true to show the platform cursor, false to hide it.
         */
        static void setCursorVisible(bool visible) noexcept;

        /**
         * Determines whether the platform cursor is currently visible.
         *
         * @return true if the platform cursor is visible, false otherwise.
         */
        [[nodiscard]] static bool isCursorVisible() noexcept;

    private:
        // Sets the window's size; a viewport that covered the whole old window covers the whole
        // new one. Returns whether the size changed.
        [[nodiscard]] bool resize(unsigned int width, unsigned int height) noexcept;

        unsigned int _width{0};                             // The window width.
        unsigned int _height{0};                            // The window height.
        Graphics::Rectangle _viewport{0, 0, 0, 0};          // The current viewport.
        Math::Vector4 _clearColor{0.0f, 0.0f, 0.0f, 0.0f};  // The color the color buffer was last cleared to.
        float _clearDepth{0.0f};                            // The value the depth buffer was last cleared to.
        int _clearStencil{0};                               // The value the stencil buffer was last cleared to.
    };

}  // namespace OnePlay::Framework

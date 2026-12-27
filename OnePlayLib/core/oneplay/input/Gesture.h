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

#include <cstdint>

namespace OnePlay::Input {

    /**
     * Defines a gesture touch screen event.
     */
    class Gesture {
    public:
        /**
         * The gesture event type.
         */
        enum class GestureEvent : int8_t {
            GESTURE_TAP = 0,
            GESTURE_SWIPE,
            GESTURE_PINCH,
            GESTURE_LONG_TAP,
            GESTURE_DRAG,
            GESTURE_DROP,
            GESTURE_ANY_SUPPORTED = -1,
        };
        using enum GestureEvent;

        /**
         * The up direction for a swipe event.
         */
        static constexpr int kSwipeDirectionUp = 1 << 0;

        /**
         * The down direction for a swipe event.
         */
        static constexpr int kSwipeDirectionDown = 1 << 1;

        /**
         * The left direction for a swipe event.
         */
        static constexpr int kSwipeDirectionLeft = 1 << 2;

        /**
         * The right direction for a swipe event.
         */
        static constexpr int kSwipeDirectionRight = 1 << 3;

    private:
        /**
         * Constructor. Used internally.
         */
        Gesture() noexcept;
    };

}  // namespace OnePlay::Input

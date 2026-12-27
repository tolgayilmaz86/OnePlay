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
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Platform.h>

#include <chrono>
#include <concepts>
#include <functional>
#include <memory>

namespace OnePlay::Framework {

    /**
     * Defines a helper class for displaying images on screen for a duration of time.
     *
     * Ex. A splash or level loading screens.
     */
    class ScreenDisplayer {
    public:
        /**
         * Constructor.
         */
        ScreenDisplayer() = default;

        /**
         * Destructor. If the minimum display time has not passed yet, the game keeps drawing the
         * screen, frame by frame, until it has. It never blocks.
         */
        ~ScreenDisplayer();

        /**
         * Draws a screen with Game::renderOnce, and keeps it for at least the given time.
         *
         *     splash.run([this]() noexcept { drawSplash(); }, std::chrono::seconds(1));
         *
         * @param draw The function that draws the screen; it is called again while the screen is held.
         * @param time The minimum time to display the screen.
         */
        template <std::invocable F>
        void run(F draw, std::chrono::milliseconds time) noexcept;

    private:
        std::function<void()> _draw;  // Draws the screen again while the game holds it.
        long _time{0L};
        double _startTime{0.0};
    };

    /**
     * Call it at the beginning of a block of code that runs while the screen is displayed, such as
     * Game::initialize. At the end of that block, if the time has not yet elapsed, the game keeps
     * drawing the screen in the following frames until it has.
     */
    template <std::invocable F>
    void ScreenDisplayer::run(F draw, std::chrono::milliseconds time) noexcept {
        _time = static_cast<long>(time.count());
        Game::getInstance()->renderOnce(draw);
        _draw = std::move(draw);
        _startTime = Game::getInstance()->getAbsoluteTime();
    }
}  // namespace OnePlay::Framework

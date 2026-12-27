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
#include <oneplay/core/Signal.h>

#include <cstdint>

namespace OnePlay::Framework {

    /**
     * The game's timers: calls functions once, a number of game milliseconds from now. Game owns
     * one, fires the timers that are due at the start of each frame, and schedules through it
     * (Game::schedule).
     */
    class Scheduler {
        friend class Game;

    public:
        /**
         * The timers, each tagged with its due game time in microseconds, in the order they
         * are due. A timer is called once, with the game time of the frame that fires it, in
         * milliseconds, which is its due time or a little later.
         */
        using TimerSignal = Core::Signal<Scheduler, double>;

        /** Makes a scheduler without timers. */
        Scheduler() noexcept = default;

        /** Destroys the scheduler, and cancels its timers. */
        ~Scheduler() = default;

        Scheduler(const Scheduler&) = delete;
        Scheduler& operator=(const Scheduler&) = delete;

        /**
         * Calls a member function of an object once, a number of game milliseconds from now, if the
         * returned connection still lives then. Game time stops while the game is paused; an offset
         * of zero calls it in the next frame. Destroying the connection cancels the timer.
         *
         *     _hideMessage = game->schedule<&Hud::hideMessage>(3000.0f, *this);  // void hideMessage(double)
         *
         * @tparam Method The member function, which takes the game time.
         * @param timeOffset The number of game milliseconds from now.
         * @param object The object to call it on.
         * @return The connection; it reports connected() until the timer fires.
         */
        template <auto Method, typename T>
        [[nodiscard]] Core::ScopedConnection schedule(float timeOffset, T& object) noexcept {
            return _timers.connectSorted(dueTag(timeOffset), TimerSignal::delegate<Method>(object));
        }

        /**
         * Calls a function without captures, with an object and the game time, once, a number of
         * game milliseconds from now. See the other schedule.
         *
         * @param timeOffset The number of game milliseconds from now.
         * @param object The object to pass to the function.
         * @param function A lambda without captures, taking the object and the game time.
         * @return The connection; destroying it cancels the timer.
         */
        template <typename T, typename F>
        [[nodiscard]] Core::ScopedConnection schedule(float timeOffset, T& object, F function) noexcept {
            return _timers.connectSorted(dueTag(timeOffset), TimerSignal::delegate(object, function));
        }

        /**
         * Cancels every scheduled timer; their connections report connected() false.
         */
        void clear() noexcept;

    private:
        // Calls the timers due by the given game time, in milliseconds. One scheduled from a timer's
        // function fires in a later frame.
        void fire(double frameTime) noexcept;

        // The tag of a timer due timeOffset game milliseconds from now: its due time in microseconds.
        [[nodiscard]] static std::uint64_t dueTag(float timeOffset) noexcept;

        TimerSignal _timers;
    };

}  // namespace OnePlay::Framework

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

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace OnePlay::Utils {

    /**
     * A list of entries, such as listeners, that may change while it is being walked.
     *
     * Listeners are called from forEach(), and a listener often adds or removes listeners from its
     * callback: removes itself after a one-shot event, say. Iterating a std::vector or std::list
     * while that happens is undefined behaviour. Here, during forEach() and forEachWhile():
     * - a removed entry is only marked, is skipped from then on, and is erased when the outermost
     *   forEach() returns;
     * - an added entry is not visited by the forEach() calls already running.
     * forEach() calls may nest, as when a callback triggers the same event again.
     *
     * @tparam Entry What the list holds: a listener pointer, or a listener with its settings.
     */
    template <typename Entry>
    class ReentrantList {
    public:
        /**
         * Adds an entry at the end of the list.
         */
        void add(Entry entry) noexcept {
            _slots.push_back({std::move(entry), true});
        }

        /**
         * Removes every entry that pred(entry) is true for.
         *
         * @return The number of entries removed.
         */
        template <std::predicate<const Entry&> Predicate>
        std::size_t removeIf(Predicate pred) noexcept {
            std::size_t removed = 0;
            for (Slot& slot : _slots) {
                if (slot.live && pred(slot.entry)) {
                    slot.live = false;
                    ++removed;
                }
            }
            if (_walking == 0)
                compact();
            return removed;
        }

        /**
         * Removes the entries equal to entry.
         *
         * @return The number of entries removed.
         */
        std::size_t remove(const Entry& entry) noexcept
            requires std::equality_comparable<Entry>
        {
            return removeIf([&entry](const Entry& candidate) {
                return candidate == entry;
            });
        }

        /** The order forEachWhile() walks the entries in. */
        enum class Order : uint8_t { Forward, Backward };

        /**
         * Calls f(entry) for each entry, in the order they were added. See the class description
         * for what happens when f adds or removes entries.
         *
         * f gets a copy of the entry: an entry that f adds may move the others in memory.
         */
        template <std::invocable<const Entry&> F>
        void forEach(F&& f) noexcept
            requires std::copy_constructible<Entry>
        {
            forEachWhile([&f](const Entry& entry) {
                f(entry);
                return true;
            });
        }

        /**
         * Calls f(entry) for each entry until f returns false, from the first entry added or, with
         * Order::Backward, from the last. Otherwise as forEach().
         *
         * @return false if f stopped the walk, true if it saw every entry.
         */
        template <std::predicate<const Entry&> F>
        bool forEachWhile(F&& f, Order order = Order::Forward) noexcept
            requires std::copy_constructible<Entry>
        {
            ++_walking;
            // By index, and only over the entries there were at the start.
            const std::size_t count = _slots.size();
            bool completed = true;
            for (std::size_t n = 0; n < count && completed; ++n) {
                const std::size_t i = order == Order::Forward ? n : count - 1 - n;
                if (!_slots[i].live)
                    continue;
                const Entry entry = _slots[i].entry;
                completed = f(entry);
            }
            if (--_walking == 0)
                compact();
            return completed;
        }

        /**
         * Tells whether the list has no entries (removed entries do not count).
         */
        [[nodiscard]] bool empty() const noexcept {
            return size() == 0;
        }

        /**
         * Returns the number of entries (removed entries do not count).
         */
        [[nodiscard]] std::size_t size() const noexcept {
            std::size_t live = 0;
            for (const Slot& slot : _slots)
                live += slot.live ? 1 : 0;
            return live;
        }

    private:
        struct Slot {
            Entry entry;
            bool live;
        };

        void compact() noexcept {
            std::erase_if(_slots, [](const Slot& slot) {
                return !slot.live;
            });
        }

        std::vector<Slot> _slots;
        unsigned int _walking{0};
    };

}  // namespace OnePlay::Utils

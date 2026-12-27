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

// Counts the heap allocations the program makes with operator new, by the part of the engine that
// makes them, and finds the ones made where none should be, such as in a running frame.
//
// With ONEPLAY_ALLOCATION_STATS (on in the debug presets) the engine replaces the global operator
// new and delete to count. Without it, getAllocationStats() returns zeros and the scopes below
// compile to nothing, so code can use them in every build.

#include <array>
#include <cstddef>
#include <cstdint>
#include <tuple>

namespace OnePlay::Utils {

    /**
     * The part of the program an allocation is made for. The game's frame tags each module's work,
     * the loaders tag theirs, and anything else is Game.
     */
    enum class AllocationTag : std::uint8_t {
        Engine,     ///< The engine's own frame work: timers, input, rendering.
        Loading,    ///< Loading assets and scenes.
        Physics,    ///< The physics module.
        Audio,      ///< The audio module.
        UI,         ///< Forms and controls.
        Animation,  ///< The animation module.
        AI,         ///< The AI module.
        Game,       ///< The game's own code, and everything not tagged otherwise.
    };

    /** How many AllocationTag values there are. */
    inline constexpr std::size_t kAllocationTagCount = 8;

    /** Whether this build counts allocations (ONEPLAY_ALLOCATION_STATS). */
#ifdef ONEPLAY_ALLOCATION_STATS
    inline constexpr bool kAllocationStats = true;
#else
    inline constexpr bool kAllocationStats = false;
#endif

    /** Counts of operator new and delete. */
    struct AllocationCounters {
        /** Allocations made since the program started. */
        std::uint64_t allocations{0};

        /** Allocations freed since the program started. */
        std::uint64_t frees{0};

        /** Bytes allocated and not freed yet. */
        std::size_t liveBytes{0};

        /** The most bytes that were live at once. */
        std::size_t peakBytes{0};
    };

    /** What getAllocationStats() reports. */
    struct AllocationStats {
        /** Every allocation. */
        AllocationCounters total;

        /** The allocations of each tag, indexed by AllocationTag. */
        std::array<AllocationCounters, kAllocationTagCount> byTag;

        /** Allocations made inside a NoAllocationScope and outside an AllowAllocationScope. */
        std::uint64_t unexpected{0};
    };

    /**
     * Returns the allocation counts; all zero in a build without ONEPLAY_ALLOCATION_STATS.
     *
     * The counts cover operator new and delete; memory from malloc or a library's own allocator
     * (Bullet's, OpenAL's) is not counted.
     */
    [[nodiscard]] AllocationStats getAllocationStats() noexcept;

    /**
     * Starts a new peak for the total counts: AllocationStats::total.peakBytes drops to the bytes
     * live now, and from then on holds the most bytes live at once since this call. The heap tests
     * (tests/heap) measure the peak of one test, or of one piece of code, this way.
     *
     * @return The peak it had, to give to endAllocationPeak; 0 in a build without
     *         ONEPLAY_ALLOCATION_STATS.
     */
    [[nodiscard]] std::size_t beginAllocationPeak() noexcept;

    /**
     * Ends what beginAllocationPeak started: the total peak becomes the higher of the one since and
     * the one before, so it is the program's peak again. Peaks nest. The peaks by tag are not changed.
     *
     * @param earlierPeak What beginAllocationPeak returned.
     */
    void endAllocationPeak(std::size_t earlierPeak) noexcept;

    /** Returns the name of a tag, such as "Physics". */
    [[nodiscard]] const char* getAllocationTagName(AllocationTag tag) noexcept;

    /**
     * What an allocation where none should be does (see NoAllocationScope). Every policy counts it
     * in AllocationStats::unexpected.
     */
    enum class AllocationPolicy : std::uint8_t {
        Ignore,  ///< Count it only.
        Warn,    ///< Count it; Game logs how many there were, at most once a second.
        Break,   ///< Count it and stop in the debugger, at the allocation.
    };

    /** Sets what an unexpected allocation does; Warn by default. Game::setFrameAllocationPolicy calls it. */
    void setAllocationPolicy(AllocationPolicy policy) noexcept;

    /** Returns what an unexpected allocation does. */
    [[nodiscard]] AllocationPolicy getAllocationPolicy() noexcept;

    /**
     * Starts or stops telling the Tracy profiler (ONEPLAY_TRACY) of each allocation and free. Game
     * starts it once the game runs, when Tracy is up, and stops it as the game shuts down.
     *
     * @param enabled Whether to tell Tracy.
     */
    void setAllocationProfiling(bool enabled) noexcept;

    namespace detail {
        /** Whether operator new and delete tell Tracy; see setAllocationProfiling. */
        [[nodiscard]] bool isProfilingAllocations() noexcept;
    }  // namespace detail

    /**
     * Prints the call stack of the first unexpected allocation since the last call, if there was
     * one, and forgets it. The Warn policy's warning shows it; it needs no debugger.
     */
    void printUnexpectedAllocationStack() noexcept;

#ifdef ONEPLAY_ALLOCATION_STATS
    namespace detail {
        /** The tag of the calling thread's allocations. */
        [[nodiscard]] AllocationTag currentAllocationTag() noexcept;

        /** Sets the tag of the calling thread's allocations and returns the one it had. */
        AllocationTag exchangeAllocationTag(AllocationTag tag) noexcept;

        /** Enters (+1) or leaves (-1) a NoAllocationScope on the calling thread. */
        void addNoAllocationDepth(int change) noexcept;

        /** Enters (+1) or leaves (-1) an AllowAllocationScope on the calling thread. */
        void addAllowAllocationDepth(int change) noexcept;

        /** Counts an allocation of the given size, and returns the tag it is counted under. */
        AllocationTag onAllocate(std::size_t size) noexcept;

        /** Counts the freeing of an allocation of the given size and tag. */
        void onFree(std::size_t size, AllocationTag tag) noexcept;
    }  // namespace detail
#endif

    /**
     * Tags the allocations the calling thread makes while it lives.
     *
     *     const Utils::AllocationTagScope tag(Utils::AllocationTag::Physics);
     */
    class AllocationTagScope {
    public:
        /**
         * Tags the calling thread's allocations.
         *
         * @param tag The tag to count them under.
         */
        [[nodiscard]] explicit AllocationTagScope(AllocationTag tag) noexcept {
#ifdef ONEPLAY_ALLOCATION_STATS
            _previous = detail::exchangeAllocationTag(tag);
#else
            static_cast<void>(tag);
#endif
        }

        /** Restores the tag the thread had. */
        ~AllocationTagScope() {
#ifdef ONEPLAY_ALLOCATION_STATS
            std::ignore = detail::exchangeAllocationTag(_previous);
#endif
        }

        AllocationTagScope(const AllocationTagScope&) = delete;
        AllocationTagScope& operator=(const AllocationTagScope&) = delete;

    private:
#ifdef ONEPLAY_ALLOCATION_STATS
        AllocationTag _previous{AllocationTag::Game};
#endif
    };

    /**
     * Declares that the calling thread allocates nothing while it lives: an allocation then follows
     * the AllocationPolicy. Game::frame puts the running game's frames in one.
     */
    class NoAllocationScope {
    public:
        /** Starts the scope. */
        [[nodiscard]] NoAllocationScope() noexcept {
#ifdef ONEPLAY_ALLOCATION_STATS
            detail::addNoAllocationDepth(1);
#endif
        }

        /** Ends the scope. */
        ~NoAllocationScope() {
#ifdef ONEPLAY_ALLOCATION_STATS
            detail::addNoAllocationDepth(-1);
#endif
        }

        NoAllocationScope(const NoAllocationScope&) = delete;
        NoAllocationScope& operator=(const NoAllocationScope&) = delete;
    };

    /**
     * Allows the calling thread to allocate inside a NoAllocationScope while it lives: for work that
     * must allocate in a frame, such as loading a level or saving a screenshot.
     */
    class AllowAllocationScope {
    public:
        /** Starts the scope. */
        [[nodiscard]] AllowAllocationScope() noexcept {
#ifdef ONEPLAY_ALLOCATION_STATS
            detail::addAllowAllocationDepth(1);
#endif
        }

        /** Ends the scope. */
        ~AllowAllocationScope() {
#ifdef ONEPLAY_ALLOCATION_STATS
            detail::addAllowAllocationDepth(-1);
#endif
        }

        AllowAllocationScope(const AllowAllocationScope&) = delete;
        AllowAllocationScope& operator=(const AllowAllocationScope&) = delete;
    };

    /**
     * The scope of a loader: its allocations are expected, even in a frame, and are tagged Loading.
     *
     *     const Utils::LoadingScope loading;
     */
    class LoadingScope {
    public:
        /** Starts the scope. */
        [[nodiscard]] LoadingScope() noexcept = default;

    private:
        AllowAllocationScope _allow;
        AllocationTagScope _tag{AllocationTag::Loading};
    };

}  // namespace OnePlay::Utils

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

// What the heap tests share: measuring what a piece of code does with the heap, checks on the
// result for Google Test's EXPECT_TRUE, and the leak check that main.cpp runs after every test.
//
//     const HeapTest::Usage usage = HeapTest::measure([&] { std::ignore = scene->findNode("leaf"); });
//     EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
//
// The numbers are the engine's own (utils/AllocationStats.h): operator new and delete, on every
// thread. Memory from malloc or a library's own allocator is not counted, and neither is memory
// aligned beyond operator new's default (alignas(32) and more).
//
// Keep EXPECT and ASSERT out of measured code: a failing one allocates its message, which then
// looks like a leak.

#include <oneplay/utils/AllocationStats.h>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

namespace HeapTest {

    /** What a piece of code did with the heap; see HeapScope and measure(). */
    struct Usage {
        /** Bytes allocated at the end that were not at the start; negative if it freed older memory. */
        std::int64_t leakedBytes{0};

        /** Allocations live at the end that were not at the start; negative if it freed older ones. */
        std::int64_t leakedAllocations{0};

        /** The most bytes live at once, above what was live at the start. */
        std::size_t peakBytes{0};

        /** Allocations made. */
        std::uint64_t allocations{0};

        /** Allocations freed, including older ones. */
        std::uint64_t frees{0};
    };

    /**
     * Measures the heap while it lives. Scopes nest: an outer scope's peak includes an inner one's.
     *
     *     const HeapTest::HeapScope scope;
     *     ...
     *     EXPECT_TRUE(HeapTest::noLeaks(scope.usage()));
     */
    class HeapScope {
    public:
        /** Starts measuring. */
        [[nodiscard]] HeapScope() noexcept;

        /** Stops measuring. */
        ~HeapScope();

        HeapScope(const HeapScope&) = delete;
        HeapScope& operator=(const HeapScope&) = delete;

        /** Returns what happened on the heap since the scope started. */
        [[nodiscard]] Usage usage() const noexcept;

    private:
        OnePlay::Utils::AllocationCounters _start;
        std::size_t _earlierPeak{0};
    };

    /**
     * Runs a function and returns what it did with the heap. A value the function returns is
     * destroyed before the measuring ends, so returning a container is not a leak.
     *
     * @param function What to measure.
     */
    template <std::invocable F>
    [[nodiscard]] Usage measure(F&& function) noexcept {
        const HeapScope scope;
        std::invoke(std::forward<F>(function));
        return scope.usage();
    }

    /** Passes if the measured code left nothing allocated. */
    [[nodiscard]] testing::AssertionResult noLeaks(const Usage& usage);

    /**
     * Passes if the measured code made at most maxAllocations allocations; 0 for code that must
     * not allocate, such as a running frame's.
     */
    [[nodiscard]] testing::AssertionResult allocationsAtMost(const Usage& usage, std::uint64_t maxAllocations);

    /** Passes if the measured code's heap peaked at most maxBytes above where it started. */
    [[nodiscard]] testing::AssertionResult peakAtMost(const Usage& usage, std::size_t maxBytes);

    /**
     * Exempts the running test from the leak check, for a test that fills a cache meant to last
     * as long as the program.
     */
    void allowLeaksInCurrentTest() noexcept;

    /** Returns a size for people: "512 B", "1.5 KiB", "3.2 MiB". */
    [[nodiscard]] std::string formatBytes(std::int64_t bytes);

    /** Prints a Usage in Google Test's messages, such as a failed EXPECT_EQ. */
    void PrintTo(const Usage& usage, std::ostream* stream);

    /** What LeakCheckListener does besides checking. */
    struct LeakCheckOptions {
        /** Print each test's peak and allocations, in a "[   HEAP   ]" line. */
        bool report{false};
    };

    /**
     * Fails each test that ends with more heap allocated than it started with, and records its
     * peak and allocations as test properties, which --gtest_output=xml or json writes out.
     * main.cpp installs it.
     */
    class LeakCheckListener final : public testing::EmptyTestEventListener {
    public:
        /**
         * Makes the listener.
         *
         * @param options What it does besides checking.
         */
        explicit LeakCheckListener(LeakCheckOptions options) noexcept : _options(options) {}

        void OnTestStart(const testing::TestInfo& test) override;
        void OnTestEnd(const testing::TestInfo& test) override;

    private:
        LeakCheckOptions _options;
        std::optional<HeapScope> _scope;
    };

    namespace Literals {
        /** A size in KiB: 64_KiB. */
        consteval std::size_t operator""_KiB(unsigned long long kib) {
            return static_cast<std::size_t>(kib) * 1024U;
        }

        /** A size in MiB: 2_MiB. */
        consteval std::size_t operator""_MiB(unsigned long long mib) {
            return static_cast<std::size_t>(mib) * 1024U * 1024U;
        }
    }  // namespace Literals

}  // namespace HeapTest

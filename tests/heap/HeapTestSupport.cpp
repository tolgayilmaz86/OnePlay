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

#include "HeapTestSupport.h"

#include <atomic>
#include <cstdio>
#include <format>
#include <ostream>

namespace HeapTest {

    namespace {

        using OnePlay::Utils::AllocationCounters;

        constinit std::atomic<bool> leaksAllowed{false};

        //----------------------------------------------------------------------------
        [[nodiscard]] std::int64_t signedDifference(std::uint64_t a, std::uint64_t b) noexcept {
            return static_cast<std::int64_t>(a) - static_cast<std::int64_t>(b);
        }

        //----------------------------------------------------------------------------
        /** "1.5 KiB (1536 B)" from a KiB up, "40 B" below. */
        [[nodiscard]] std::string describeBytes(std::int64_t bytes) {
            if (bytes > -1024 && bytes < 1024)
                return formatBytes(bytes);
            return std::format("{} ({} B)", formatBytes(bytes), bytes);
        }

        //----------------------------------------------------------------------------
        [[nodiscard]] std::string describeBytes(std::size_t bytes) {
            return describeBytes(static_cast<std::int64_t>(bytes));
        }

        //----------------------------------------------------------------------------
        void printHeapLine(const std::string& text) {
            std::fputs(std::format("[   HEAP   ] {}\n", text).c_str(), stdout);
            std::fflush(stdout);
        }

    }  // namespace

    //----------------------------------------------------------------------------
    HeapScope::HeapScope() noexcept
        : _start(OnePlay::Utils::getAllocationStats().total)
        , _earlierPeak(OnePlay::Utils::beginAllocationPeak()) {}

    //----------------------------------------------------------------------------
    HeapScope::~HeapScope() {
        OnePlay::Utils::endAllocationPeak(_earlierPeak);
    }

    //----------------------------------------------------------------------------
    Usage HeapScope::usage() const noexcept {
        const AllocationCounters now = OnePlay::Utils::getAllocationStats().total;
        return {
            .leakedBytes = signedDifference(now.liveBytes, _start.liveBytes),
            .leakedAllocations = signedDifference(now.allocations - now.frees, _start.allocations - _start.frees),
            .peakBytes = now.peakBytes > _start.liveBytes ? now.peakBytes - _start.liveBytes : 0,
            .allocations = now.allocations - _start.allocations,
            .frees = now.frees - _start.frees,
        };
    }

    //----------------------------------------------------------------------------
    testing::AssertionResult noLeaks(const Usage& usage) {
        if (usage.leakedBytes <= 0 && usage.leakedAllocations <= 0)
            return testing::AssertionSuccess();
        return testing::AssertionFailure()
               << "the heap grew by " << describeBytes(usage.leakedBytes) << " in " << usage.leakedAllocations
               << " allocation(s): " << usage.allocations << " allocated, " << usage.frees << " freed";
    }

    //----------------------------------------------------------------------------
    testing::AssertionResult allocationsAtMost(const Usage& usage, std::uint64_t maxAllocations) {
        if (usage.allocations <= maxAllocations)
            return testing::AssertionSuccess();
        return testing::AssertionFailure()
               << "made " << usage.allocations << " allocation(s), at most " << maxAllocations
               << " expected; the heap peaked at " << describeBytes(usage.peakBytes);
    }

    //----------------------------------------------------------------------------
    testing::AssertionResult peakAtMost(const Usage& usage, std::size_t maxBytes) {
        if (usage.peakBytes <= maxBytes)
            return testing::AssertionSuccess();
        return testing::AssertionFailure() << "the heap peaked at " << describeBytes(usage.peakBytes)
                                           << ", more than the " << describeBytes(maxBytes) << " allowed";
    }

    //----------------------------------------------------------------------------
    void allowLeaksInCurrentTest() noexcept {
        leaksAllowed.store(true);
    }

    //----------------------------------------------------------------------------
    std::string formatBytes(std::int64_t bytes) {
        constexpr double kKiB = 1024.0;
        constexpr double kMiB = 1024.0 * 1024.0;
        const double size = static_cast<double>(bytes);
        const double magnitude = size < 0.0 ? -size : size;
        if (magnitude < kKiB)
            return std::format("{} B", bytes);
        if (magnitude < kMiB)
            return std::format("{:.1f} KiB", size / kKiB);
        return std::format("{:.1f} MiB", size / kMiB);
    }

    //----------------------------------------------------------------------------
    void PrintTo(const Usage& usage, std::ostream* stream) {
        *stream << std::format("{{leaked {} in {} allocation(s), peak {}, {} allocated, {} freed}}",
                               formatBytes(usage.leakedBytes), usage.leakedAllocations,
                               formatBytes(static_cast<std::int64_t>(usage.peakBytes)), usage.allocations, usage.frees);
    }

    //----------------------------------------------------------------------------
    void LeakCheckListener::OnTestStart(const testing::TestInfo& /*test*/) {
        leaksAllowed.store(false);
        _scope.emplace();
    }

    //----------------------------------------------------------------------------
    void LeakCheckListener::OnTestEnd(const testing::TestInfo& test) {
        if (!_scope)
            return;
        // Read first: everything below allocates.
        const Usage usage = _scope->usage();
        _scope.reset();

        // Google Test keeps a test's failure messages and recorded properties until the program
        // ends, so a test that has any cannot be checked for leaks.
        const testing::TestResult& result = *test.result();
        const bool checkable = result.total_part_count() == 0 && result.test_property_count() == 0;
        const bool grew = usage.leakedBytes > 0 || usage.leakedAllocations > 0;

        testing::Test::RecordProperty("heap_peak_bytes", std::to_string(usage.peakBytes));
        testing::Test::RecordProperty("heap_allocations", std::to_string(usage.allocations));
        if (checkable)
            testing::Test::RecordProperty("heap_leaked_bytes", std::to_string(usage.leakedBytes));

        if (_options.report) {
            std::string line = std::format("peak {}, {} allocation(s)",
                                           formatBytes(static_cast<std::int64_t>(usage.peakBytes)), usage.allocations);
            if (checkable)
                line += std::format(", net {}{}", usage.leakedBytes > 0 ? "+" : "", formatBytes(usage.leakedBytes));
            printHeapLine(line);
        }

        if (!grew || leaksAllowed.load() || result.Skipped())
            return;
        if (!checkable) {
            printHeapLine(
                std::format("not checked for leaks, because the test failed or recorded properties (the "
                            "heap grew by {})",
                            describeBytes(usage.leakedBytes)));
            return;
        }
        ADD_FAILURE_AT(test.file(), test.line())
            << "Leak: " << describeBytes(usage.leakedBytes) << " in " << usage.leakedAllocations
            << " allocation(s) still allocated when the test ended (" << usage.allocations << " allocated, "
            << usage.frees << " freed).\n"
            << "If the test fills a cache meant to last as long as the program, call "
               "HeapTest::allowLeaksInCurrentTest().";
    }

}  // namespace HeapTest

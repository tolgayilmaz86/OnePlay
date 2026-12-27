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

// The heap tests' own tools: HeapScope, measure() and the checks, and the leak check main.cpp runs.

#include <oneplay/utils/AllocationStats.h>

#include <memory>
#include <tuple>

#include "HeapTestSupport.h"

using namespace HeapTest::Literals;

namespace {

    //----------------------------------------------------------------------------
    /** Allocates and frees one int, which the optimizer must not drop. */
    void allocateOne() noexcept {
        auto value = std::make_unique<volatile int>(1);
        *value = 2;
    }

    /** Kept by DISABLED_ALeakFailsTheTest beyond the test, which is the leak. */
    std::unique_ptr<int[]> leaked;

}  // namespace

TEST(HeapScope, CountsAnAllocationAndItsFree) {
    const HeapTest::Usage usage = HeapTest::measure(allocateOne);

    EXPECT_EQ(usage.allocations, 1U);
    EXPECT_EQ(usage.frees, 1U);
    EXPECT_GE(usage.peakBytes, sizeof(int));
    EXPECT_TRUE(HeapTest::noLeaks(usage));
}

TEST(HeapScope, ReportsMemoryStillAllocated) {
    std::unique_ptr<int[]> kept;
    const HeapTest::Usage usage = HeapTest::measure([&kept] {
        kept = std::make_unique<int[]>(100);
    });

    EXPECT_EQ(usage.leakedBytes, static_cast<std::int64_t>(100 * sizeof(int)));
    EXPECT_EQ(usage.leakedAllocations, 1);
    EXPECT_FALSE(HeapTest::noLeaks(usage));

    // Freeing older memory makes the heap shrink, which is not a leak.
    const HeapTest::Usage release = HeapTest::measure([&kept] {
        kept.reset();
    });
    EXPECT_EQ(release.leakedBytes, -usage.leakedBytes);
    EXPECT_TRUE(HeapTest::noLeaks(release));
}

TEST(HeapScope, MeasuresThePeakOfItsOwnCode) {
    {
        auto big = std::make_unique<char[]>(64_KiB);  // a peak before the scope
        big[0] = 1;
    }
    const HeapTest::Usage usage = HeapTest::measure([] {
        auto small = std::make_unique<char[]>(1_KiB);
        small[0] = 1;
    });

    EXPECT_EQ(usage.peakBytes, 1_KiB);
    EXPECT_TRUE(HeapTest::peakAtMost(usage, 1_KiB));
    EXPECT_FALSE(HeapTest::peakAtMost(usage, 1_KiB - 1));
}

TEST(HeapScope, NestsAndKeepsTheOuterPeak) {
    const HeapTest::HeapScope outer;
    {
        auto big = std::make_unique<char[]>(16_KiB);
        big[0] = 1;
    }
    const HeapTest::Usage inner = HeapTest::measure([] {
        auto small = std::make_unique<char[]>(512);
        small[0] = 1;
    });

    EXPECT_EQ(inner.peakBytes, 512U);
    EXPECT_GE(outer.usage().peakBytes, 16_KiB);
}

TEST(HeapScope, LeavesTheProgramsPeakAsItWas) {
    const std::size_t before = OnePlay::Utils::getAllocationStats().total.peakBytes;
    std::ignore = HeapTest::measure(allocateOne);
    EXPECT_GE(OnePlay::Utils::getAllocationStats().total.peakBytes, before);
}

TEST(HeapScope, ChecksFailOverTheirLimit) {
    const HeapTest::Usage usage{.peakBytes = 5000, .allocations = 3};

    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 3));
    EXPECT_FALSE(HeapTest::allocationsAtMost(usage, 2));
    EXPECT_TRUE(HeapTest::peakAtMost(usage, 5000));
    EXPECT_FALSE(HeapTest::peakAtMost(usage, 4_KiB));
}

TEST(HeapScope, FormatsSizesForPeople) {
    EXPECT_EQ(HeapTest::formatBytes(512), "512 B");
    EXPECT_EQ(HeapTest::formatBytes(1536), "1.5 KiB");
    EXPECT_EQ(HeapTest::formatBytes(-2048), "-2.0 KiB");
    EXPECT_EQ(HeapTest::formatBytes(3'145'728), "3.0 MiB");
}

TEST(LeakCheck, AllowsACacheThatLastsAsLongAsTheProgram) {
    HeapTest::allowLeaksInCurrentTest();
    static std::unique_ptr<int[]> cache;
    cache = std::make_unique<int[]>(16);
}

// Shows what a leak looks like: oneplay-heap-tests --gtest_also_run_disabled_tests
// --gtest_filter=LeakCheck.DISABLED_*
TEST(LeakCheck, DISABLED_ALeakFailsTheTest) {
    leaked = std::make_unique<int[]>(64);
}

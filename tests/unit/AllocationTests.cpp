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

// The allocation statistics: counts by tag, and the allocations made in a no-allocation scope.
// They are counted in builds with ONEPLAY_ALLOCATION_STATS (the debug presets) only.

#include <oneplay/Base.h>
#include <oneplay/utils/AllocationStats.h>

#include <memory>

#include "TestSupport.h"

using namespace OnePlay::Utils;

namespace {

    //----------------------------------------------------------------------------
    /** Allocates and frees one int, which the optimizer must not drop. */
    void allocateOne() noexcept {
        auto value = std::make_unique<volatile int>(1);
        *value = 2;
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] const AllocationCounters& counters(const AllocationStats& stats, AllocationTag tag) noexcept {
        return stats.byTag[static_cast<std::size_t>(tag)];
    }

    /** Sets the allocation policy for a test, and restores it after. */
    class PolicyScope {
    public:
        explicit PolicyScope(AllocationPolicy policy) noexcept : _previous(getAllocationPolicy()) {
            setAllocationPolicy(policy);
        }

        ~PolicyScope() {
            setAllocationPolicy(_previous);
        }

        PolicyScope(const PolicyScope&) = delete;
        PolicyScope& operator=(const PolicyScope&) = delete;

    private:
        AllocationPolicy _previous;
    };

    /** The allocation counting tests, skipped in builds that do not count. */
    class AllocationCounting : public testing::Test {
    protected:
        //----------------------------------------------------------------------------
        void SetUp() override {
            if constexpr (!kAllocationStats)
                GTEST_SKIP() << "Allocations are counted only with ONEPLAY_ALLOCATION_STATS.";
        }
    };

}  // namespace

TEST_F(AllocationCounting, AllocationsAreCountedUnderTheTagOfTheirScope) {
    const AllocationStats before = getAllocationStats();
    {
        const AllocationTagScope tag(AllocationTag::Physics);
        allocateOne();
    }
    const AllocationStats after = getAllocationStats();

    EXPECT_EQ(counters(after, AllocationTag::Physics).allocations,
              counters(before, AllocationTag::Physics).allocations + 1);
    EXPECT_EQ(counters(after, AllocationTag::Physics).frees, counters(before, AllocationTag::Physics).frees + 1);
    EXPECT_EQ(counters(after, AllocationTag::Physics).liveBytes, counters(before, AllocationTag::Physics).liveBytes);
    EXPECT_GE(after.total.allocations, before.total.allocations + 1);
    EXPECT_STREQ(getAllocationTagName(AllocationTag::Physics), "Physics");
}

TEST_F(AllocationCounting, AnAllocationInANoAllocationScopeIsUnexpectedUnlessAScopeAllowsIt) {
    const PolicyScope ignore(AllocationPolicy::Ignore);
    const std::uint64_t before = getAllocationStats().unexpected;
    {
        const NoAllocationScope none;
        allocateOne();  // unexpected
        {
            const AllowAllocationScope allow;
            allocateOne();  // allowed
        }
        {
            const LoadingScope loading;
            allocateOne();  // allowed, and tagged Loading
        }
    }
    allocateOne();  // outside: fine
    const std::uint64_t after = getAllocationStats().unexpected;
    EXPECT_EQ(after, before + 1);
}

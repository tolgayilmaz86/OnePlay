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

// The heap tests' runner: Google Test's main(), with a leak check after every test.
//
//     oneplay-heap-tests                          run the tests
//     oneplay-heap-tests --heap_report            also print each test's peak and allocations
//     oneplay-heap-tests --gtest_filter=Scene*    Google Test's options; --help lists them

#include <oneplay/utils/AllocationStats.h>

#include <cstdio>
#include <memory>
#include <string_view>

#include "HeapTestSupport.h"

namespace {

    //----------------------------------------------------------------------------
    /**
     * Returns true if the engine's operator new counts this program's allocations. Under Valgrind,
     * which brings its own operator new, it does not, and every check would pass without looking.
     */
    [[nodiscard]] bool countsAllocations() noexcept {
        const std::uint64_t before = OnePlay::Utils::getAllocationStats().total.allocations;
        {
            auto value = std::make_unique<volatile int>(1);  // volatile: the optimizer must not drop it
            *value = 2;
        }
        return OnePlay::Utils::getAllocationStats().total.allocations > before;
    }

}  // namespace

int
main(int argc, char** argv) {
    if (!countsAllocations()) {
        std::fputs(
            "oneplay-heap-tests: the engine's operator new counts nothing here, so the heap tests cannot "
            "run. They need ONEPLAY_ALLOCATION_STATS, and do not work under Valgrind.\n",
            stderr);
        return 2;
    }

    testing::InitGoogleTest(&argc, argv);

    HeapTest::LeakCheckOptions options;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--heap_report")
            options.report = true;
    }

    // After Google Test's own printer, so a leak is reported before the test's "[       OK ]" line.
    // Google Test owns the listener.
    testing::UnitTest::GetInstance()->listeners().Append(
        std::make_unique<HeapTest::LeakCheckListener>(options).release());
    return RUN_ALL_TESTS();
}

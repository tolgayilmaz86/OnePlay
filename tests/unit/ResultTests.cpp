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

// Core::Result. These tests use only what std::expected also has, so they pass unchanged in the
// ONEPLAY_STD_EXPECTED build, where Result is std::expected.

#include <oneplay/Base.h>
#include <oneplay/core/Result.h>

#include <format>
#include <memory>
#include <string>

#include "TestSupport.h"

using OnePlay::Core::ErrorCode;
using OnePlay::Core::fail;
using OnePlay::Core::Result;

namespace {

    /** Counts its live instances, to check that a Result destroys what it holds exactly once. */
    struct Counted {
        explicit Counted(int value) noexcept : value(value) {
            ++live;
        }

        Counted(const Counted& other) noexcept : value(other.value) {
            ++live;
        }

        Counted(Counted&& other) noexcept : value(other.value) {
            ++live;
        }

        Counted& operator=(const Counted&) noexcept = default;
        Counted& operator=(Counted&&) noexcept = default;

        ~Counted() {
            --live;
        }

        int value;
        static inline int live = 0;
    };

    //----------------------------------------------------------------------------
    [[nodiscard]] Result<int> parseDigit(char c) noexcept {
        if (c < '0' || c > '9')
            return fail(ErrorCode::InvalidData);
        return c - '0';
    }

    //----------------------------------------------------------------------------
    [[nodiscard]] Result<void> check(bool ok) noexcept {
        if (!ok)
            return fail(ErrorCode::InvalidArgument);
        return {};
    }

}  // namespace

TEST(Result, HoldsAValueOrAnError) {
    const Result<int> seven = parseDigit('7');
    ASSERT_TRUE(seven.has_value());
    EXPECT_TRUE(static_cast<bool>(seven));
    EXPECT_EQ(*seven, 7);

    const Result<int> bad = parseDigit('x');
    ASSERT_FALSE(bad.has_value());
    EXPECT_FALSE(static_cast<bool>(bad));
    EXPECT_EQ(bad.error(), ErrorCode::InvalidData);
    EXPECT_EQ(bad.value_or(-1), -1);
    EXPECT_EQ(seven.value_or(-1), 7);
}

TEST(Result, OfVoidSaysOnlyWhetherItWorked) {
    EXPECT_TRUE(check(true).has_value());
    const Result<void> failed = check(false);
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error(), ErrorCode::InvalidArgument);
}

TEST(Result, HoldsAMoveOnlyValueSuchAsAUniquePtr) {
    Result<std::unique_ptr<int>> owned = std::make_unique<int>(5);
    ASSERT_TRUE(owned.has_value());
    EXPECT_EQ(**owned, 5);

    Result<std::unique_ptr<int>> moved = std::move(owned);
    ASSERT_TRUE(moved.has_value());
    const std::unique_ptr<int> taken = *std::move(moved);
    EXPECT_EQ(*taken, 5);
}

TEST(Result, DestroysWhatItHoldsExactlyOnceThroughCopiesMovesAndAssignments) {
    {
        Result<Counted> value = Counted(1);
        Result<Counted> error = fail(ErrorCode::NotFound);
        EXPECT_EQ(Counted::live, 1);

        Result<Counted> copy = value;
        EXPECT_EQ(Counted::live, 2);
        EXPECT_EQ(copy->value, 1);

        error = value;  // error to value
        EXPECT_EQ(Counted::live, 3);
        value = fail(ErrorCode::ReadFailed);  // value to error
        EXPECT_EQ(Counted::live, 2);
        EXPECT_EQ(value.error(), ErrorCode::ReadFailed);

        Result<Counted> moved = std::move(copy);
        EXPECT_EQ(moved->value, 1);
        copy = moved;  // value to value
        EXPECT_EQ(copy->value, 1);
    }
    EXPECT_EQ(Counted::live, 0);
}

TEST(Result, AndThenChainsStepsThatMayFailAndStopsAtTheFirstFailure) {
    const auto doubled = [](int digit) noexcept -> Result<int> {
        if (digit > 4)
            return fail(ErrorCode::OutOfMemory);
        return digit * 2;
    };
    EXPECT_EQ(*parseDigit('3').and_then(doubled), 6);
    EXPECT_EQ(parseDigit('7').and_then(doubled).error(), ErrorCode::OutOfMemory);
    EXPECT_EQ(parseDigit('x').and_then(doubled).error(), ErrorCode::InvalidData);
}

TEST(Result, TransformChangesTheValueAndPassesErrorsOnOrElseRecoversFromErrors) {
    const Result<std::string> text = parseDigit('4').transform([](int digit) noexcept {
        return std::string(static_cast<std::size_t>(digit), '*');
    });
    ASSERT_TRUE(text.has_value());
    EXPECT_EQ(*text, "****");
    EXPECT_EQ(text->size(), 4U);

    const Result<int> recovered = parseDigit('x').or_else([](ErrorCode) noexcept -> Result<int> {
        return 0;
    });
    ASSERT_TRUE(recovered.has_value());
    EXPECT_EQ(*recovered, 0);

    const Result<int> unchanged = parseDigit('2').or_else([](ErrorCode) noexcept -> Result<int> {
        return 0;
    });
    EXPECT_EQ(*unchanged, 2);
}

TEST(ErrorCode, FormatsByName) {
    EXPECT_EQ(std::format("{}", ErrorCode::FileNotFound), "FileNotFound");
    EXPECT_EQ(std::format("{}", ErrorCode::GpuError), "GpuError");
}

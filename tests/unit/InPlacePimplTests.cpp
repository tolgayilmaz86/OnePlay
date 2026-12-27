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

// Core::InPlacePimpl: a private part kept inside its owner, constructed and destroyed with it.

#include <oneplay/Base.h>
#include <oneplay/core/InPlacePimpl.h>

#include "TestSupport.h"

using OnePlay::Core::InPlacePimpl;

namespace {

    // An owner as a header would declare it: Impl is only named there.
    class Counter {
    public:
        Counter(int start, int* destroyed) noexcept;
        ~Counter() noexcept;

        Counter(const Counter&) = delete;
        Counter& operator=(const Counter&) = delete;

        [[nodiscard]] int next() noexcept;
        [[nodiscard]] bool isInside() const noexcept;

    private:
        struct Impl;
        InPlacePimpl<Impl, 32, 16> _impl;
    };

    // And its .cpp: Impl is defined, and the constructor and destructor with it.
    struct alignas(16) Counter::Impl {
        Impl(int start, int* destroyed) noexcept : value(start), destroyed(destroyed) {}

        Impl(const Impl&) = delete;
        Impl& operator=(const Impl&) = delete;

        ~Impl() {
            ++*destroyed;
        }

        int value;
        int* destroyed;
    };

    //----------------------------------------------------------------------------
    Counter::Counter(int start, int* destroyed) noexcept : _impl(std::in_place, start, destroyed) {}

    //----------------------------------------------------------------------------
    Counter::~Counter() noexcept = default;

    //----------------------------------------------------------------------------
    int Counter::next() noexcept {
        return _impl->value++;
    }

    //----------------------------------------------------------------------------
    bool Counter::isInside() const noexcept {
        const auto* self = reinterpret_cast<const std::byte*>(this);
        const auto* impl = reinterpret_cast<const std::byte*>(&_impl.get());
        return impl >= self && impl + sizeof(Impl) <= self + sizeof(Counter);
    }

}  // namespace

TEST(InPlacePimpl, IsConstructedWithItsOwnersArgumentsAndDestroyedWithItsOwner) {
    int destroyed = 0;
    {
        Counter counter(5, &destroyed);
        EXPECT_EQ(counter.next(), 5);
        EXPECT_EQ(counter.next(), 6);
        EXPECT_EQ(destroyed, 0);
    }
    EXPECT_EQ(destroyed, 1);
}

TEST(InPlacePimpl, LivesInsideItsOwnerAlignedAsItsPrivatePartNeeds) {
    int destroyed = 0;
    const Counter counter(0, &destroyed);
    EXPECT_TRUE(counter.isInside());
    EXPECT_GE(alignof(Counter), 16U);
}

TEST(InPlacePimpl, CanBeNeitherCopiedNorMoved) {
    using Pimpl = InPlacePimpl<int, sizeof(int), alignof(int)>;
    EXPECT_FALSE(std::is_copy_constructible_v<Pimpl>);
    EXPECT_FALSE(std::is_move_constructible_v<Pimpl>);
    EXPECT_FALSE(std::is_copy_assignable_v<Pimpl>);
    EXPECT_FALSE(std::is_move_assignable_v<Pimpl>);
}

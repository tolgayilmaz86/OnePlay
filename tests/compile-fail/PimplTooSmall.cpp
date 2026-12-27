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

// An in-place pimpl whose private part does not fit the room its owner's header gives it is a
// compile error where the private part is defined, on every compiler and platform.
// expect-error: does not fit

#include <oneplay/Base.h>
#include <oneplay/core/InPlacePimpl.h>

#include <array>

class Owner {
public:
    Owner() noexcept;
    ~Owner() noexcept;

    Owner(const Owner&) = delete;
    Owner& operator=(const Owner&) = delete;

private:
    struct Impl;
    OnePlay::Core::InPlacePimpl<Impl, 16> _impl;
};

struct Owner::Impl {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    std::array<char, 17> bytes{};
#else
    std::array<char, 16> bytes{};
#endif
};

//----------------------------------------------------------------------------
Owner::Owner() noexcept : _impl(std::in_place) {}

//----------------------------------------------------------------------------
Owner::~Owner() noexcept = default;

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

// What every engine file needs: the standard library headers, logging (LOG_DECLARE_MODULE and
// Log::Warning and the rest, from utils/Logger.h), and the math constants. The standard headers come before
// utils/DebugNew.h, which redefines `new` for leak detection and would break the placement new inside them. Include
// this first, in every source file.

#include <algorithm>
#include <bitset>
#include <cassert>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <climits>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <cwctype>
#include <functional>
#include <iostream>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <queue>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <stack>
#include <string>
#include <thread>
#include <tuple>
#include <typeinfo>
#include <unordered_map>
#include <vector>
// The rest of the standard headers the engine uses. They must come before utils/DebugNew.h,
// which redefines `new` for leak detection and would break the placement new inside them.
#include <oneplay/utils/Logger.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <execution>
#include <filesystem>
#include <format>
#include <fstream>
#include <istream>
#include <ostream>
#include <regex>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

// Bring common functions from C into global namespace
using std::atoi;
using std::cos;
using std::fabs;
using std::isdigit;
using std::isspace;
using std::max;
using std::memcpy;
using std::min;
using std::modf;
using std::sin;
using std::size_t;
using std::sqrt;
using std::tan;
using std::tolower;
using std::toupper;
using std::va_list;

namespace OnePlay {
    inline constexpr auto kEmptyString{""};

    /**
     * Returns an empty string that lives for the whole program.
     *
     * Use it where a function returns `const std::string&`. Returning kEmptyString there would
     * build a temporary std::string and return a dangling reference to it.
     */
    [[nodiscard]] inline const std::string& emptyString() noexcept {
        static const std::string empty;
        return empty;
    }

    /**
     * Print logging (implemented per platform).
     */
    ONEPLAY_PRINTF_FORMAT(1, 2) extern void print(const char* format, ...) noexcept;

    /**
     * Writes text exactly as given, to the same places as print (implemented per platform).
     * The logger uses it for lines it has already formatted, so they are not formatted again.
     */
    extern void printText(const char* text) noexcept;

    /**
     * Stops in the debugger when one is attached to a debug build (implemented per platform).
     * Does nothing in release builds.
     */
    extern void debugBreak() noexcept;

    /** Gamepad handle */
    using GamepadHandle = unsigned long;
}  // namespace OnePlay

#include <oneplay/core/Concepts.h>

// Debug new for memory leak detection
#include <oneplay/utils/DebugNew.h>

namespace OnePlay {
    // Math
    inline constexpr auto kFloatSmall = 1.0e-37f;
    inline constexpr auto kTolerance = 2e-37f;
    inline constexpr auto kE = 2.71828182845904523536f;
    inline constexpr auto kLog10E = 0.4342944819032518f;
    inline constexpr auto kLog2E = 1.442695040888963387f;
    inline constexpr auto kPi = 3.14159265358979323846f;
    inline constexpr auto kPiOver2 = 1.57079632679489661923f;
    inline constexpr auto kPiOver4 = 0.785398163397448309616f;
    inline constexpr auto kTwoPi = 6.28318530717958647693f;
    inline constexpr auto kEpsilon = 0.000001f;

    /** Converts an angle from degrees to radians. */
    [[nodiscard]] constexpr float degToRad(float degrees) noexcept {
        return degrees * (kPi / 180.0f);
    }

    /** Converts an angle from radians to degrees. */
    [[nodiscard]] constexpr float radToDeg(float radians) noexcept {
        return radians * (180.0f / kPi);
    }

    /** Returns a random float between 0 and 1, using rand(). */
    [[nodiscard]] inline float random0To1() noexcept {
        return static_cast<float>(static_cast<double>(rand()) / RAND_MAX);
    }

    /** Returns a random float between -1 and 1, using rand(). */
    [[nodiscard]] inline float randomMinus1To1() noexcept {
        return 2.0f * random0To1() - 1.0f;
    }

    /**
     * Returns an enum value as its underlying integer, for a file format or an index. It is C++23's
     * std::to_underlying; a scoped enum does not convert on its own.
     */
    template <typename E>
        requires std::is_enum_v<E>
    [[nodiscard]] constexpr std::underlying_type_t<E> toUnderlying(E value) noexcept {
        return static_cast<std::underlying_type_t<E>>(value);
    }
}  // namespace OnePlay

#ifndef M_1_PI
inline constexpr auto M_1_PI = 0.31830988618379067154;
#endif

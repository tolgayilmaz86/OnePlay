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

// What every unit test needs: Google Test, and how it prints the engine's types when a check fails.
// tests/CMakeLists.txt makes it the precompiled header of the tests.
//
// EXPECT_* checks a condition and lets the test go on. ASSERT_* checks one that the rest of the
// test needs, such as a Result holding a value, and ends the test when it fails: it returns from
// the function it is in, so it belongs in the test itself rather than in a helper.

#include <oneplay/core/Result.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/math/Vector4.h>

#include <format>
#include <optional>
#include <ostream>

#include <gtest/gtest.h>

/**
 * Returns the error a Result holds, or nothing if it holds a value, so a test can check both at
 * once:
 * EXPECT_EQ(errorOf(Image::create(path)), ErrorCode::FileNotFound).
 */
template <typename T>
[[nodiscard]] std::optional<OnePlay::Core::ErrorCode>
errorOf(const OnePlay::Core::Result<T>& result) noexcept {
    if (result.has_value())
        return std::nullopt;
    return result.error();
}

// Google Test prints a value it cannot stream as its bytes. These print the engine's types in a
// failed EXPECT_EQ instead; Google Test finds them by argument-dependent lookup, so they are in the
// types' namespaces.

namespace OnePlay::Core {

    /** Prints an error code by name: FileNotFound. */
    inline void PrintTo(ErrorCode code, std::ostream* stream) {
        *stream << getErrorName(code);
    }

}  // namespace OnePlay::Core

namespace OnePlay::Math {

    /** Prints a vector as (x, y, z). */
    inline void PrintTo(const Vector3& vector, std::ostream* stream) {
        *stream << std::format("({}, {}, {})", vector.x, vector.y, vector.z);
    }

    /** Prints a vector as (x, y, z, w). */
    inline void PrintTo(const Vector4& vector, std::ostream* stream) {
        *stream << std::format("({}, {}, {}, {})", vector.x, vector.y, vector.z, vector.w);
    }

}  // namespace OnePlay::Math

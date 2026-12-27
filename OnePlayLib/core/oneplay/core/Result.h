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

#include <cstdint>
#include <format>
#include <string_view>

/**
 * 1 to build Core::Result on C++23 std::expected, 0 (the default) for the engine's own stand-in.
 * CMake sets it with the ONEPLAY_STD_EXPECTED option, which also switches the build to C++23.
 */
#ifndef ONEPLAY_STD_EXPECTED
    #define ONEPLAY_STD_EXPECTED 0
#endif

#if ONEPLAY_STD_EXPECTED
    #include <expected>
#else
    #include <oneplay/core/detail/Expected.h>
#endif

namespace OnePlay::Core {

    /**
     * Why an operation failed. A Result carries only this code; the details, such as the file name,
     * are logged with Log::Error where the failure happens.
     */
    enum class ErrorCode : std::uint8_t {
        FileNotFound,       ///< A file does not exist, or cannot be opened.
        ReadFailed,         ///< A file or stream ended early, or could not be read.
        InvalidData,        ///< The data is corrupt, or breaks the format's rules.
        UnsupportedFormat,  ///< The data is valid, but in a format or version the engine does not read.
        NotFound,           ///< Something named, such as a node, style or uniform, does not exist.
        InvalidArgument,    ///< The caller passed a value the function does not accept.
        OutOfMemory,        ///< The data asks for more memory than the engine allows.
        GpuError,           ///< The graphics driver refused a request, such as a shader that does not compile.
        AudioError,         ///< The audio device refused a request.
    };

    /**
     * Returns the name of an error code, such as "FileNotFound", for log messages. (Not a free
     * toString: argument-dependent lookup would offer that to every unqualified toString call, such
     * as a test framework's.)
     *
     * @param code The error code.
     */
    [[nodiscard]] constexpr std::string_view getErrorName(ErrorCode code) noexcept {
        switch (code) {
            case ErrorCode::FileNotFound: return "FileNotFound";
            case ErrorCode::ReadFailed: return "ReadFailed";
            case ErrorCode::InvalidData: return "InvalidData";
            case ErrorCode::UnsupportedFormat: return "UnsupportedFormat";
            case ErrorCode::NotFound: return "NotFound";
            case ErrorCode::InvalidArgument: return "InvalidArgument";
            case ErrorCode::OutOfMemory: return "OutOfMemory";
            case ErrorCode::GpuError: return "GpuError";
            case ErrorCode::AudioError: return "AudioError";
        }
        return "Unknown";
    }

    // The one place that says what a Result is. Engine code names only Result, Failure and fail,
    // never the type behind them, so moving to C++23 changes nothing but these lines, and then
    // detail/Expected.h is deleted.
#if ONEPLAY_STD_EXPECTED
    /** A value of type T, or the ErrorCode that says why there is none. */
    template <typename T>
    using Result = std::expected<T, ErrorCode>;

    /** An ErrorCode on its way to becoming a failed Result. */
    using Failure = std::unexpected<ErrorCode>;
#else
    /** A value of type T, or the ErrorCode that says why there is none. */
    template <typename T>
    using Result = Detail::Expected<T, ErrorCode>;

    /** An ErrorCode on its way to becoming a failed Result. */
    using Failure = Detail::Unexpected<ErrorCode>;
#endif

    /**
     * Makes a failure that converts to any Result:
     *
     *     [[nodiscard]] Result<TexturePtr> load(std::string_view path) noexcept {
     *         if (!FileSystem::fileExists(path)) {
     *             Log::Error("No texture at {}", path);
     *             return fail(ErrorCode::FileNotFound);
     *         }
     *         ...
     *     }
     *
     * A function that returns a Result is always [[nodiscard]], so its caller cannot ignore it. Check
     * the result before using the value: `if (!texture) return fail(texture.error());`, then
     * `*texture` or `texture->`. There is no value(): the standard one throws, which ends a program
     * built without exceptions.
     *
     * @param code Why the operation failed.
     */
    [[nodiscard]] constexpr Failure fail(ErrorCode code) noexcept {
        return Failure(code);
    }

}  // namespace OnePlay::Core

/** Formats an ErrorCode by name, so log messages can print it: Log::Error("... {}", result.error()). */
template <>
struct std::formatter<OnePlay::Core::ErrorCode> : std::formatter<std::string_view> {
    /** Writes the code's name. */
    auto format(OnePlay::Core::ErrorCode code, std::format_context& context) const noexcept {
        return std::formatter<std::string_view>::format(OnePlay::Core::getErrorName(code), context);
    }
};

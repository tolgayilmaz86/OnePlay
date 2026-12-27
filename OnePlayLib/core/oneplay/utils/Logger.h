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

#include <oneplay/Base.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <format>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

/**
 * Marks a printf-style function so GCC and Clang check its format string against its arguments.
 * The arguments are 1-based positions: the format string, then the first variadic argument.
 * MSVC has no equivalent attribute, so there it expands to nothing.
 */
#if defined(__GNUC__) || defined(__clang__)
    #define ONEPLAY_PRINTF_FORMAT(formatIndex, firstArgumentIndex) \
        [[gnu::format(printf, formatIndex, firstArgumentIndex)]]
#else
    #define ONEPLAY_PRINTF_FORMAT(formatIndex, firstArgumentIndex)
#endif

/**
 * Declares the log module for a source file or a class, and makes `Log` refer to it:
 *
 *     namespace { LOG_DECLARE_MODULE(Texture); }
 *
 *     Log::Warning("Unsupported wrap mode {}", mode);   // [WARN] Texture: Unsupported ...
 *
 * Use it once at file scope in a .cpp file, or inside a class to give the class its own module.
 */
#define LOG_DECLARE_MODULE(Name)                    \
    static constexpr char kLogModuleName[] = #Name; \
    using Log = ::OnePlay::Utils::Logger::Module<kLogModuleName>

/**
 * The lowest level that is compiled in: 0 Debug, 1 Info, 2 Warning, 3 Error.
 * Calls below it compile to nothing. Fatal messages are always compiled in.
 */
#ifndef ONEPLAY_LOG_MIN_LEVEL
    #ifdef NDEBUG
        #define ONEPLAY_LOG_MIN_LEVEL 1
    #else
        #define ONEPLAY_LOG_MIN_LEVEL 0
    #endif
#endif

namespace OnePlay::Utils {

    /**
     * Writes the engine's log messages.
     *
     * Code logs through a module that LOG_DECLARE_MODULE declares, with Log::Debug, Log::Info,
     * Log::Warning, Log::Error and Log::Fatal. Each takes a std::format string, which the compiler
     * checks against the arguments. A message is formatted on the stack, so logging does not
     * allocate.
     *
     * By default, messages go to OnePlay::print, which writes to stderr and to other platform
     * specific places. Logger::set sends one level to a C callback instead, and
     * Logger::setEnabled turns a level off.
     */
    class Logger {
    public:
        /**
         * Log levels, from the least to the most severe.
         */
        enum class Level : uint8_t { Debug = 0, Info = 1, Warning = 2, Error = 3 };

        /**
         * A format string together with where it was written, so a log function can report the
         * file and line of its caller.
         *
         * The compiler builds it from the string literal a caller passes, and checks the literal
         * against the argument types.
         */
        template <typename... Args>
        struct FormatWithLocation {
            /**
             * Takes the format string and the caller's source location.
             *
             * @param text The format string literal.
             * @param location Where the caller is; the compiler fills it in.
             */
            template <typename Text>
                requires std::convertible_to<const Text&, std::string_view>
            // Implicit on purpose: Log::Info("...", args) passes the literal straight to it.
            // NOLINTNEXTLINE(google-explicit-constructor)
            consteval FormatWithLocation(const Text& text,
                                         std::source_location location = std::source_location::current()) noexcept
                : format(text)
                , location(location) {}

            std::format_string<Args...> format;
            std::source_location location;
        };

        /**
         * The log functions for one module. Declare it with LOG_DECLARE_MODULE, which names it
         * `Log`, rather than naming this template directly.
         *
         * @tparam Name The module name that starts every message.
         */
        template <const char* Name>
        class Module {
        public:
            using Level = Logger::Level;

            /**
             * Tells whether a message at this level would be written: false at compile time for a
             * level the build leaves out, otherwise the level's runtime setting.
             *
             * A log call evaluates its arguments even when its level is off. Check this first when
             * an argument is costly to build, such as a std::string returned by value:
             *
             *     if (Log::isEnabled<Log::Level::Debug>())
             *         Log::Debug("Size is {}", properties->getString("size"));
             */
            template <Level level>
            [[nodiscard]] static bool isEnabled() noexcept {
                if constexpr (level < kMinimumLevel)
                    return false;
                else
                    return Logger::isEnabled(level);
            }

            /**
             * Logs a message for developers. Release builds leave it out, but still evaluate the
             * arguments; see isEnabled.
             */
            template <typename... Args>
            static void Debug(FormatWithLocation<std::type_identity_t<Args>...> format, Args&&... args) noexcept {
                log<Level::Debug, Args...>(format.format, nullptr, std::forward<Args>(args)...);
            }

            /** Logs a normal event. The arguments are evaluated even when Info is off; see isEnabled. */
            template <typename... Args>
            static void Info(FormatWithLocation<std::type_identity_t<Args>...> format, Args&&... args) noexcept {
                log<Level::Info, Args...>(format.format, nullptr, std::forward<Args>(args)...);
            }

            /** Logs something unexpected that the engine can continue from. */
            template <typename... Args>
            static void Warning(FormatWithLocation<std::type_identity_t<Args>...> format, Args&&... args) noexcept {
                log<Level::Warning, Args...>(format.format, &format.location, std::forward<Args>(args)...);
            }

            /** Logs a failure. The caller handles it and the program continues. */
            template <typename... Args>
            static void Error(FormatWithLocation<std::type_identity_t<Args>...> format, Args&&... args) noexcept {
                log<Level::Error, Args...>(format.format, &format.location, std::forward<Args>(args)...);
            }

            /**
             * Logs a failure the program cannot continue from, then stops in the debugger if one
             * is attached and ends the program. It logs even when the Error level is disabled.
             *
             * The engine never calls it: a missing or broken file, a GPU or audio failure and a
             * platform that cannot start are logged with Error and returned (see Core::Result), so
             * the game decides what to do. tools/check.sh keeps it out of OnePlayLib. A game may
             * call it for what it cannot run without.
             */
            template <typename... Args>
            [[noreturn]] static void Fatal(FormatWithLocation<std::type_identity_t<Args>...> format,
                                           Args&&... args) noexcept {
                MessageBuffer message;
                const std::string_view text = message.format(format.format, std::forward<Args>(args)...);
                Logger::writeFatal(Name, text, format.location);
            }

        private:
            template <Level level, typename... Args>
            static void log(std::format_string<Args...> format, const std::source_location* location,
                            Args&&... args) noexcept {
                if constexpr (level >= kMinimumLevel) {
                    if (!Logger::isEnabled(level))
                        return;

                    MessageBuffer message;
                    const std::string_view text = message.format(format, std::forward<Args>(args)...);
                    Logger::write(level, Name, text, location);
                }
            }
        };

        /**
         * Determines if logging is currently enabled for the given level.
         *
         * @param level Log level.
         *
         * @return True if logging is enabled for this level, or false if it is disabled.
         */
        [[nodiscard]] static bool isEnabled(Level level) noexcept;

        /**
         * Enables or disables logging at the given level.
         *
         * @param level Log level to enable or disable.
         * @param enabled True to enable the logger for the given level, false to disable it.
         */
        static void setEnabled(Level level, bool enabled) noexcept;

        /**
         * Sends the messages of one log level to a C function instead of the default output.
         *
         * The function receives each message as one line without a line break, for example
         * "[WARN] Texture: Unsupported wrap mode 3 (Texture.cpp:412)".
         *
         * Passing nullptr for logFunction restores the default output for this level.
         *
         * @param level Log level to set logging callback for.
         * @param logFunction Pointer to a C function to call for each message at the given level.
         */
        static void set(Level level, void (*logFunction)(Level, const char*)) noexcept;

        Logger() = delete;

    private:
        static constexpr Level kMinimumLevel = static_cast<Level>(ONEPLAY_LOG_MIN_LEVEL);
        static constexpr std::size_t kLevelCount = 4;
        static constexpr std::size_t kMessageCapacity = 1024;

        /**
         * Formats one message into a buffer on the stack. A message longer than the buffer is cut
         * and ends in "...".
         */
        class MessageBuffer {
        public:
            template <typename... Args>
            [[nodiscard]] std::string_view format(std::format_string<Args...> format, Args&&... args) noexcept {
                const auto result = std::format_to_n(_text.data(), _text.size(), format, std::forward<Args>(args)...);
                if (static_cast<std::size_t>(result.size) <= _text.size())
                    return {_text.data(), static_cast<std::size_t>(result.size)};

                constexpr std::string_view kEllipsis = "...";
                std::ranges::copy(kEllipsis, _text.end() - kEllipsis.size());
                return {_text.data(), _text.size()};
            }

        private:
            std::array<char, kMessageCapacity> _text;
        };

        struct State {
            void (*logFunction)(Level, const char*) = nullptr;
            bool enabled = true;
        };

        /**
         * Writes one formatted message as a line: the level, the module, the message and, when
         * location is not null, the file and line it came from.
         */
        static void write(Level level, std::string_view module, std::string_view message,
                          const std::source_location* location) noexcept;

        /**
         * Writes a fatal message at the Error level even if that level is disabled, then stops in
         * the debugger if one is attached and ends the program.
         */
        [[noreturn]] static void writeFatal(std::string_view module, std::string_view message,
                                            const std::source_location& location) noexcept;

        static State _state[kLevelCount];
    };

}  // namespace OnePlay::Utils

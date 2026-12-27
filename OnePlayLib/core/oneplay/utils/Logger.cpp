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

#include <oneplay/Base.h>

namespace OnePlay::Utils {

    namespace {
        // Room for the level, the module and the source location around a full message.
        constexpr std::size_t kLineCapacity = 1024 + 256;

        //----------------------------------------------------------------------------
        [[nodiscard]] constexpr std::size_t indexOf(Logger::Level level) noexcept {
            return static_cast<std::size_t>(level);
        }

        //----------------------------------------------------------------------------
        [[nodiscard]] constexpr std::string_view labelOf(Logger::Level level) noexcept {
            switch (level) {
                case Logger::Level::Debug: return "DEBUG";
                case Logger::Level::Info: return "INFO";
                case Logger::Level::Warning: return "WARN";
                case Logger::Level::Error: return "ERROR";
            }
            return "LOG";
        }

        //----------------------------------------------------------------------------
        // source_location gives the full path the compiler saw. The file name alone is enough to find
        // the line and keeps messages short.
        [[nodiscard]] constexpr std::string_view fileNameOf(const std::source_location& location) noexcept {
            const std::string_view path = location.file_name();
            const std::size_t lastSeparator = path.find_last_of("/\\");
            return lastSeparator == std::string_view::npos ? path : path.substr(lastSeparator + 1);
        }

        //----------------------------------------------------------------------------
        /**
         * Builds "[LABEL] Module: message (File.cpp:12)" and sends it to the level's callback, or to
         * OnePlay::printText when the level has none. The line is built on the stack and written as it
         * is, so writing it does not allocate.
         */
        void writeLine(Logger::Level level, std::string_view label, std::string_view module, std::string_view message,
                       const std::source_location* location, void (*logFunction)(Logger::Level, const char*)) noexcept {
            std::array<char, kLineCapacity> line;
            // Leave two characters for the line break and the terminating null. format_to_n stops at
            // the capacity, so result.out never passes it.
            const auto capacity = static_cast<std::ptrdiff_t>(line.size() - 2);
            const auto result = location
                                    ? std::format_to_n(line.data(), capacity, "[{}] {}: {} ({}:{})", label, module,
                                                       message, fileNameOf(*location), location->line())
                                    : std::format_to_n(line.data(), capacity, "[{}] {}: {}", label, module, message);
            char* const end = result.out;

            // A callback receives the line without a line break, as Logger::set documents.
            if (logFunction) {
                end[0] = '\0';
                logFunction(level, line.data());
            } else {
                end[0] = '\n';
                end[1] = '\0';
                OnePlay::printText(line.data());
            }
        }
    }  // namespace

    Logger::State Logger::_state[Logger::kLevelCount];

    //----------------------------------------------------------------------------
    bool Logger::isEnabled(Level level) noexcept {
        return _state[indexOf(level)].enabled;
    }

    //----------------------------------------------------------------------------
    void Logger::setEnabled(Level level, bool enabled) noexcept {
        _state[indexOf(level)].enabled = enabled;
    }

    //----------------------------------------------------------------------------
    void Logger::set(Level level, void (*logFunction)(Level, const char*)) noexcept {
        _state[indexOf(level)].logFunction = logFunction;
    }

    //----------------------------------------------------------------------------
    void Logger::write(Level level, std::string_view module, std::string_view message,
                       const std::source_location* location) noexcept {
        writeLine(level, labelOf(level), module, message, location, _state[indexOf(level)].logFunction);
    }

    //----------------------------------------------------------------------------
    void Logger::writeFatal(std::string_view module, std::string_view message,
                            const std::source_location& location) noexcept {
        writeLine(Level::Error, "FATAL", module, message, &location, _state[indexOf(Level::Error)].logFunction);
        OnePlay::debugBreak();
        assert(false);
        std::exit(-1);
    }

}  // namespace OnePlay::Utils

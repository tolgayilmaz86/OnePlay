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

#include <chrono>
#include <string_view>

#ifdef ONEPLAY_TRACY
    #include <tracy/Tracy.hpp>

    /** Marks a zone of the Tracy profile, from here to the end of the scope; name is a string literal. */
    #define ONEPLAY_PROFILE_ZONE(name) ZoneScopedN(name)

    /** Marks the end of a frame in the Tracy profile. */
    #define ONEPLAY_PROFILE_FRAME() FrameMark
#else
    /** Marks a zone of the Tracy profile (ONEPLAY_TRACY); nothing without it. */
    #define ONEPLAY_PROFILE_ZONE(name) static_cast<void>(0)

    /** Marks the end of a frame in the Tracy profile (ONEPLAY_TRACY); nothing without it. */
    #define ONEPLAY_PROFILE_FRAME()    static_cast<void>(0)
#endif

namespace OnePlay::Utils {
    /**
     * Measures the time between its construction and destruction and prints it with OnePlay::print.
     *
     *     const Utils::Profiler profiler("scene load");
     *
     * A profiler that is not kept in a variable measures nothing, so that does not compile.
     */
    class Profiler {
    public:
        /**
         * Starts measuring.
         *
         * @param name The name to print with the time. It is not copied, so it must outlive the
         * profiler; a string literal does.
         */
        [[nodiscard]] explicit Profiler(std::string_view name) noexcept
            : _name(name)
            , _start(std::chrono::high_resolution_clock::now()) {}

        Profiler(const Profiler&) = delete;
        Profiler& operator=(const Profiler&) = delete;

        /**
         * Stops measuring and prints the time since construction, in milliseconds.
         */
        ~Profiler() {
            const auto end = std::chrono::high_resolution_clock::now();
            const std::chrono::duration<double, std::milli> elapsed = end - _start;
            print("Time taken for %.*s: %f milliseconds\n", static_cast<int>(_name.size()), _name.data(),
                  elapsed.count());
        }

    private:
        std::string_view _name;
        std::chrono::high_resolution_clock::time_point _start;
    };
}  // namespace OnePlay::Utils

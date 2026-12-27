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
// Stack traces for the memory leak report in DebugNew.cpp, and for AllocationStats.cpp's unexpected
// allocations.
// Each platform folder (utils/windows, utils/posix, ...) defines these two functions.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace OnePlay::Utils::DebugNew {
    /** The most program counters kept for one allocation. */
    inline constexpr std::size_t kMaxStackFrames = 16;

    /** Program counters of one call stack, innermost first. A zero ends the list early. */
    using StackTrace = std::array<std::uintptr_t, kMaxStackFrames>;

    /**
     * Records the current call stack into trace.
     * Must not allocate with operator new: it runs inside operator new.
     */
    void captureStackTrace(StackTrace& trace) noexcept;

    /** Prints trace with OnePlay::print, one frame per line, resolving function names where it can. */
    void printStackTrace(const StackTrace& trace) noexcept;

    /**
     * Whether a frame belongs to the allocator itself, which every allocation's stack starts with.
     * printStackTrace skips these frames, so a trace starts at the code that allocated.
     */
    [[nodiscard]] inline bool isAllocatorFrame(const char* name) noexcept {
        return std::strstr(name, "debugAlloc") || std::strstr(name, "operator new") ||
               std::strstr(name, "captureStackTrace") || std::strstr(name, "recordAllocationProfile") ||
               std::strstr(name, "countedAlloc") || std::strstr(name, "onAllocate");
    }
}  // namespace OnePlay::Utils::DebugNew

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

#if defined(GP_USE_MEM_LEAK_DETECTION) || defined(ONEPLAY_ALLOCATION_STATS)

    #include <oneplay/utils/DebugNewStackTrace.h>

    #include <cxxabi.h>
    #include <execinfo.h>

namespace OnePlay::Utils::DebugNew {

    namespace {

        //----------------------------------------------------------------------------
        /**
         * Returns the demangled function name in a backtrace_symbols line, "file(mangled+0x1f) [0x...]",
         * or the line itself if it has none. free() the result when it differs from line.
         */
        char* demangleSymbol(char* line) noexcept {
            char* open = std::strchr(line, '(');
            char* plus = open ? std::strchr(open, '+') : nullptr;
            if (!open || !plus || plus == open + 1)
                return line;

            *plus = '\0';
            int status = 0;
            char* name = abi::__cxa_demangle(open + 1, nullptr, nullptr, &status);
            *plus = '+';
            return status == 0 && name ? name : line;
        }
    }  // namespace

    //----------------------------------------------------------------------------
    void captureStackTrace(StackTrace& trace) noexcept {
        // backtrace() allocates with malloc, never operator new, so it is safe inside operator new.
        void* frames[kMaxStackFrames];
        const int count = backtrace(frames, static_cast<int>(kMaxStackFrames));

        trace.fill(0);
        for (int i = 0; i < count; ++i)
            trace[static_cast<std::size_t>(i)] = reinterpret_cast<std::uintptr_t>(frames[i]);
    }

    //----------------------------------------------------------------------------
    void printStackTrace(const StackTrace& trace) noexcept {
        void* frames[kMaxStackFrames];
        int count = 0;
        while (count < static_cast<int>(kMaxStackFrames) && trace[static_cast<std::size_t>(count)] != 0) {
            frames[count] = reinterpret_cast<void*>(trace[static_cast<std::size_t>(count)]);
            ++count;
        }

        // Names need the executable linked with -rdynamic (CMake adds it to leak-detection builds);
        // without it, each line shows an address.
        char** symbols = backtrace_symbols(frames, count);
        for (int i = 0; i < count; ++i) {
            if (!symbols) {
                OnePlay::print("[memory] STACK TRACE: %p\n", frames[i]);
                continue;
            }
            char* name = demangleSymbol(symbols[i]);
            if (!isAllocatorFrame(name))
                OnePlay::print("[memory] STACK TRACE: %s\n", name);
            if (name != symbols[i])
                free(name);
        }
        free(symbols);
    }

}  // namespace OnePlay::Utils::DebugNew

#endif

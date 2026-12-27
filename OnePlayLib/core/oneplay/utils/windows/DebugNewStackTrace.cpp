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

    // windows.h must come first: dbghelp.h uses its types.
    #include <windows.h>
    #include <dbghelp.h>

    // CMake links dbghelp.lib; the Visual Studio solution relies on this pragma instead.
    #ifdef _MSC_VER
        #pragma comment(lib, "dbghelp.lib")
    #endif

    #include <oneplay/utils/DebugNewStackTrace.h>

namespace OnePlay::Utils::DebugNew {

    //----------------------------------------------------------------------------
    void captureStackTrace(StackTrace& trace) noexcept {
        static bool initialized = false;
        if (!initialized) {
            if (!SymInitialize(GetCurrentProcess(), nullptr, true))
                OnePlay::print("Stack trace tracking will not work.\n");
            initialized = true;
        }

        // Get the current context (state of EBP, EIP, ESP registers).
        // The statics are safe: DebugNew.cpp calls this with its allocation mutex held, and
        // AllocationStats.cpp for one allocation only.
        static CONTEXT context;
        RtlCaptureContext(&context);

        static STACKFRAME64 stackFrame;
        memset(&stackFrame, 0, sizeof(STACKFRAME64));

        // Initialize the stack frame based on the machine architecture.
    #if defined(_M_IX86)
        static constexpr DWORD machineType = IMAGE_FILE_MACHINE_I386;
        stackFrame.AddrPC.Offset = context.Eip;
        stackFrame.AddrPC.Mode = AddrModeFlat;
        stackFrame.AddrFrame.Offset = context.Ebp;
        stackFrame.AddrFrame.Mode = AddrModeFlat;
        stackFrame.AddrStack.Offset = context.Esp;
        stackFrame.AddrStack.Mode = AddrModeFlat;
    #elif defined(_M_X64)
        static constexpr DWORD machineType = IMAGE_FILE_MACHINE_AMD64;
        stackFrame.AddrPC.Offset = context.Rip;
        stackFrame.AddrPC.Mode = AddrModeFlat;
        stackFrame.AddrFrame.Offset = context.Rdi;
        stackFrame.AddrFrame.Mode = AddrModeFlat;
        stackFrame.AddrStack.Offset = context.Rsp;
        stackFrame.AddrStack.Mode = AddrModeFlat;
    #else
        #error "Machine architecture not supported!"
    #endif

        // Walk up the stack and store the program counters.
        trace.fill(0);
        for (auto& pc : trace) {
            pc = static_cast<std::uintptr_t>(stackFrame.AddrPC.Offset);
            if (!StackWalk64(machineType, GetCurrentProcess(), GetCurrentThread(), &stackFrame, &context, nullptr,
                             SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
                break;
            }
        }
    }

    //----------------------------------------------------------------------------
    void printStackTrace(const StackTrace& trace) noexcept {
        const unsigned int bufferSize = 512;

        // Resolve the program counter to the corresponding function names.
        for (const std::uintptr_t address : trace) {
            // Check to see if we are at the end of the stack trace.
            const DWORD64 pc = address;
            if (pc == 0)
                break;

            // Get the function name.
            unsigned char buffer[sizeof(IMAGEHLP_SYMBOL64) + bufferSize];
            IMAGEHLP_SYMBOL64* symbol = (IMAGEHLP_SYMBOL64*)buffer;
            DWORD64 displacement;
            memset(symbol, 0, sizeof(IMAGEHLP_SYMBOL64) + bufferSize);
            symbol->SizeOfStruct = sizeof(IMAGEHLP_SYMBOL64);
            symbol->MaxNameLength = bufferSize;
            if (!SymGetSymFromAddr64(GetCurrentProcess(), pc, &displacement, symbol)) {
                OnePlay::print("[memory] STACK TRACE: <unknown location>\n");
                continue;
            }

            symbol->Name[bufferSize - 1] = '\0';

            // Frames inside the allocator are the same for every allocation: go further up the stack.
            if (isAllocatorFrame(symbol->Name))
                continue;

            // Get the file and line number.
            IMAGEHLP_LINE64 line;
            DWORD lineDisplacement;
            memset(&line, 0, sizeof(line));
            line.SizeOfStruct = sizeof(line);
            if (!SymGetLineFromAddr64(GetCurrentProcess(), pc, &lineDisplacement, &line)) {
                OnePlay::print("[memory] STACK TRACE: %s - <unknown file>:<unknown line number>\n", symbol->Name);
                continue;
            }

            const char* file = strrchr(line.FileName, '\\');
            file = file ? file + 1 : line.FileName;
            OnePlay::print("[memory] STACK TRACE: %s - %s:%lu\n", symbol->Name, file, line.LineNumber);
        }
    }

}  // namespace OnePlay::Utils::DebugNew

#endif

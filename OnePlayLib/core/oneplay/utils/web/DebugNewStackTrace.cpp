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

namespace OnePlay::Utils::DebugNew {

    //----------------------------------------------------------------------------
    void captureStackTrace(StackTrace& trace) noexcept {
        // WebAssembly cannot walk its own stack; the browser's developer tools can.
        trace.fill(0);
    }

    //----------------------------------------------------------------------------
    void printStackTrace(const StackTrace& /*trace*/) noexcept {
        OnePlay::print("[memory] STACK TRACE: not available in the browser; use its developer tools.\n");
    }

}  // namespace OnePlay::Utils::DebugNew

#endif

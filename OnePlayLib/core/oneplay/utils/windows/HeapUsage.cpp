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
#include <oneplay/utils/HeapUsage.h>

#include <windows.h>

namespace OnePlay::Utils {

    //----------------------------------------------------------------------------
    HeapUsage getHeapUsage() noexcept {
        // The C runtime allocates from the process heap, so its summary covers malloc and new
        // (and whatever else in the process uses that heap, such as the graphics driver).
        HeapUsage usage;
        HEAP_SUMMARY summary{};
        summary.cb = sizeof(summary);
        if (HeapSummary(GetProcessHeap(), 0, &summary)) {
            usage.used = summary.cbAllocated;
            usage.reserved = summary.cbCommitted;
        }
        return usage;
    }

}  // namespace OnePlay::Utils

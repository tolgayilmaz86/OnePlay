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

#include <emscripten/heap.h>
#include <malloc.h>

namespace OnePlay::Utils {

    //----------------------------------------------------------------------------
    HeapUsage getHeapUsage() noexcept {
        // The WebAssembly memory grows, up to MAXIMUM_MEMORY, but never shrinks: its size is the
        // high-water mark to set that limit from.
        const struct mallinfo info = mallinfo();
        HeapUsage usage;
        usage.used = static_cast<std::size_t>(info.uordblks);
        usage.reserved = emscripten_get_heap_size();
        return usage;
    }

}  // namespace OnePlay::Utils

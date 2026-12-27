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
#include <oneplay/utils/MemoryUsage.h>

namespace OnePlay::Utils {

    namespace {
        // The renderer runs on one thread, so plain counters are enough.
        std::ptrdiff_t g_textureBytes = 0;
        std::ptrdiff_t g_bufferBytes = 0;
    }  // namespace

    //----------------------------------------------------------------------------
    MemoryUsage getMemoryUsage() noexcept {
        const HeapUsage heap = getHeapUsage();

        MemoryUsage usage;
        usage.heapUsed = heap.used;
        usage.heapReserved = heap.reserved;
        usage.textureBytes = static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, g_textureBytes));
        usage.bufferBytes = static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, g_bufferBytes));
        return usage;
    }

    //----------------------------------------------------------------------------
    void trackTextureMemory(std::ptrdiff_t bytes) noexcept {
        g_textureBytes += bytes;
    }

    //----------------------------------------------------------------------------
    void trackBufferMemory(std::ptrdiff_t bytes) noexcept {
        g_bufferBytes += bytes;
    }

}  // namespace OnePlay::Utils

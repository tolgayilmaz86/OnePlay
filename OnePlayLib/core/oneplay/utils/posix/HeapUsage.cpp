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

#if defined(__GLIBC__)
    #include <malloc.h>
#endif

namespace OnePlay::Utils {

    //----------------------------------------------------------------------------
    HeapUsage getHeapUsage() noexcept {
        HeapUsage usage;
#if defined(__GLIBC__) && __GLIBC_PREREQ(2, 33)
        // uordblks: bytes in use; arena + hblkhd: bytes held from the system (heap and mmap).
        const struct mallinfo2 info = mallinfo2();
        usage.used = info.uordblks;
        usage.reserved = info.arena + info.hblkhd;
#elif defined(__GLIBC__)
        // glibc before 2.33 has only mallinfo(), whose fields are ints.
        const struct mallinfo info = mallinfo();
        usage.used = static_cast<std::size_t>(static_cast<unsigned int>(info.uordblks));
        usage.reserved = static_cast<std::size_t>(static_cast<unsigned int>(info.arena)) +
                         static_cast<std::size_t>(static_cast<unsigned int>(info.hblkhd));
#endif
        // Other C libraries report nothing: both figures stay 0.
        return usage;
    }

}  // namespace OnePlay::Utils

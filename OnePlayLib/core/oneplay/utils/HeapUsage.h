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
// The heap part of MemoryUsage. Each platform folder (utils/windows, utils/posix, utils/web)
// defines getHeapUsage() with what that platform can report.

#include <cstddef>

namespace OnePlay::Utils {

    /** How much heap memory the process uses. */
    struct HeapUsage {
        std::size_t used{0};      // allocated and not freed; 0 if unknown
        std::size_t reserved{0};  // held by the process for its heap
    };

    /**
     * Returns how much heap memory the process uses, as far as the platform can tell.
     */
    [[nodiscard]] HeapUsage getHeapUsage() noexcept;

}  // namespace OnePlay::Utils

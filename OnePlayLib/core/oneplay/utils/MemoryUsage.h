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

#include <cstddef>

namespace OnePlay::Utils {

    /**
     * How much memory the game uses, to check it against a device's budget, such as the 2 GB
     * that a small board shares with its browser, or the WebAssembly heap limit of a web build.
     */
    struct MemoryUsage {
        /** Bytes of heap the program has allocated and not freed; 0 where the platform cannot tell. */
        std::size_t heapUsed{0};

        /** Bytes the process holds for its heap, used or not (the WebAssembly memory on the web). */
        std::size_t heapReserved{0};

        /** Bytes of GPU memory in textures, render targets and depth buffers. */
        std::size_t textureBytes{0};

        /** Bytes of GPU memory in vertex and index buffers. */
        std::size_t bufferBytes{0};
    };

    /**
     * Returns the game's current memory use.
     *
     * The GPU figures are what the engine asked for: width, height and format for textures, sizes
     * for buffers. Drivers may round them up.
     */
    [[nodiscard]] MemoryUsage getMemoryUsage() noexcept;

    /**
     * Records GPU memory for textures: positive when the renderer allocates it, negative when it
     * frees it. Only the renderer calls this.
     */
    void trackTextureMemory(std::ptrdiff_t bytes) noexcept;

    /**
     * Records GPU memory for vertex and index buffers: positive when the renderer allocates it,
     * negative when it frees it. Only the renderer calls this.
     */
    void trackBufferMemory(std::ptrdiff_t bytes) noexcept;

}  // namespace OnePlay::Utils

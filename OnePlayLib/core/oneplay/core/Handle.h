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

#include <cstdint>

namespace OnePlay::Core {

    /**
     * Type-safe handle to an object that an owner keeps in a pool, parameterised by a tag type.
     *
     * Each distinct tag produces a separate type, so passing a handle to one kind of object where
     * another is expected is a compile-time error. The tag is often the pooled class itself, as in
     * Physics::PhysicsConstraintHandle<PhysicsHingeConstraint>.
     *
     * The handle is 32 bits: 20-bit index + 12-bit generation counter. The owner changes a slot's
     * generation when its object goes, so a stale handle finds nothing instead of another object.
     *
     * @tparam Tag The type that makes this handle type unique.
     */
    template <typename Tag>
    struct Handle {
        std::uint32_t index : 20 {0};    ///< The slot's index plus one; 0 means no slot.
        std::uint32_t version : 12 {0};  ///< The slot's generation when the handle was made.

        /** The largest index a handle can hold. */
        static constexpr std::uint32_t kMaxIndex = (1u << 20) - 1;

        /** The versions wrap around at this mask. */
        static constexpr std::uint32_t kVersionMask = (1u << 12) - 1;

        /**
         * Makes a handle.
         *
         * @param index The slot's index, from 1 to kMaxIndex (0 means no slot).
         * @param version The slot's version; only its low 12 bits are kept.
         *
         * @return The handle.
         */
        [[nodiscard]] static constexpr Handle make(std::uint32_t index, std::uint32_t version) noexcept {
            Handle handle;
            handle.index = index & kMaxIndex;
            handle.version = version & kVersionMask;
            return handle;
        }

        /**
         * Returns true if this handle refers to a valid slot (index != 0).
         * Does not guarantee the resource is still alive — check version too.
         */
        [[nodiscard]] constexpr bool valid() const noexcept {
            return index != 0;
        }

        /**
         * Returns true if both handles have the same index and version.
         */
        constexpr bool operator==(const Handle&) const noexcept = default;

        /**
         * Returns true if the handles differ in index or version.
         */
        constexpr bool operator!=(const Handle&) const noexcept = default;
    };

}  // namespace OnePlay::Core

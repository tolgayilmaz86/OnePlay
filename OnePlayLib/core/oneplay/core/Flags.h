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

#include <concepts>
#include <type_traits>

namespace OnePlay::Core {

    /**
     * A set of flags from a scoped enum whose enumerators are bits.
     *
     * A scoped enum does not convert to or from an integer, so a set of its flags cannot be an
     * int: a stray number, or a flag of another enum, would pass. Flags<E> holds only flags of E:
     *
     *     enum class ClearFlag : std::uint8_t { COLOR = 1, DEPTH = 2, STENCIL = 4 };
     *     using ClearFlags = Core::Flags<ClearFlag>;
     *
     *     ClearFlags flags = ClearFlag::COLOR | ClearFlag::DEPTH;  // needs the operator below
     *     if (flags.has(ClearFlag::DEPTH)) ...
     *
     * The enum opts in to `a | b` with a hidden friend next to it, in the class that owns it:
     *
     *     friend constexpr ClearFlags operator|(ClearFlag a, ClearFlag b) noexcept { return ClearFlags(a) | b; }
     *
     * @tparam E The enum; each enumerator is one bit, or a combination of bits.
     */
    template <typename E>
        requires std::is_enum_v<E>
    class Flags {
    public:
        /** The integer the flags are stored in: the enum's underlying type. */
        using Bits = std::underlying_type_t<E>;

        /** No flags. */
        constexpr Flags() noexcept = default;

        /**
         * One flag, or the flags an enumerator combines.
         *
         * @param flag The flag.
         */
        constexpr Flags(E flag) noexcept  // NOLINT(google-explicit-constructor): a flag is a set of one
            : _bits(static_cast<Bits>(flag)) {}

        /**
         * The flags in an integer, such as a value read from a file. Use it only at such borders.
         *
         * @param bits The flags' bits.
         * @return The flags.
         */
        [[nodiscard]] static constexpr Flags fromBits(Bits bits) noexcept {
            Flags flags;
            flags._bits = bits;
            return flags;
        }

        /** Returns the flags' bits, for storing or for an API that takes an integer. */
        [[nodiscard]] constexpr Bits bits() const noexcept {
            return _bits;
        }

        /**
         * Returns true if every bit of the given flag is set.
         *
         * @param flag The flag, or a combination of flags.
         */
        [[nodiscard]] constexpr bool has(Flags flag) const noexcept {
            return (_bits & flag._bits) == flag._bits;
        }

        /**
         * Returns true if any bit of the given flags is set.
         *
         * @param flags The flags.
         */
        [[nodiscard]] constexpr bool hasAny(Flags flags) const noexcept {
            return (_bits & flags._bits) != 0;
        }

        /** Returns true if no flag is set. */
        [[nodiscard]] constexpr bool none() const noexcept {
            return _bits == 0;
        }

        /** Returns true if any flag is set. */
        [[nodiscard]] constexpr explicit operator bool() const noexcept {
            return _bits != 0;
        }

        /**
         * Sets or clears the given flags.
         *
         * @param flags The flags.
         * @param on True to set them, false to clear them.
         * @return These flags.
         */
        constexpr Flags& set(Flags flags, bool on = true) noexcept {
            _bits = on ? static_cast<Bits>(_bits | flags._bits) : static_cast<Bits>(_bits & ~flags._bits);
            return *this;
        }

        /**
         * Clears the given flags.
         *
         * @param flags The flags.
         * @return These flags.
         */
        constexpr Flags& clear(Flags flags) noexcept {
            return set(flags, false);
        }

        // Hidden friends, so a flag converts on either side: flags | E::X and E::X | flags.
        [[nodiscard]] friend constexpr Flags operator|(Flags a, Flags b) noexcept {
            return fromBits(static_cast<Bits>(a._bits | b._bits));
        }

        [[nodiscard]] friend constexpr Flags operator&(Flags a, Flags b) noexcept {
            return fromBits(static_cast<Bits>(a._bits & b._bits));
        }

        [[nodiscard]] friend constexpr Flags operator^(Flags a, Flags b) noexcept {
            return fromBits(static_cast<Bits>(a._bits ^ b._bits));
        }

        constexpr Flags& operator|=(Flags other) noexcept {
            _bits = static_cast<Bits>(_bits | other._bits);
            return *this;
        }

        constexpr Flags& operator&=(Flags other) noexcept {
            _bits = static_cast<Bits>(_bits & other._bits);
            return *this;
        }

        [[nodiscard]] constexpr bool operator==(const Flags&) const noexcept = default;

    private:
        Bits _bits{0};
    };

    /**
     * Returns true if every bit of flag is set in value: for an enum whose values combine bits, such
     * as an alignment of ALIGN_TOP_LEFT, where one value is kept rather than a set of Flags.
     *
     * @param value The value.
     * @param flag The bit, or bits, to test.
     */
    template <typename E>
        requires std::is_enum_v<E>
    [[nodiscard]] constexpr bool hasFlag(E value, E flag) noexcept {
        return Flags<E>(value).has(flag);
    }

    /**
     * Returns value without the bits of flag; see hasFlag.
     *
     * @param value The value.
     * @param flag The bit, or bits, to clear.
     */
    template <typename E>
        requires std::is_enum_v<E>
    [[nodiscard]] constexpr E withoutFlag(E value, E flag) noexcept {
        return static_cast<E>(Flags<E>(value).clear(flag).bits());
    }

}  // namespace OnePlay::Core

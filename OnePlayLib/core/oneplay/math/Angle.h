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

#include <compare>

namespace OnePlay::Math {

    class Radians;

    /**
     * An angle in degrees.
     *
     * Functions that take an angle take Radians, and a Degrees converts to Radians on its own, so
     * either unit may be passed: `node->rotateY(90_deg)` or `node->rotateY(Radians(kPiOver2))`.
     * A plain float does not convert: its unit must be written down, `Degrees(yaw)`.
     */
    class Degrees {
    public:
        /** A zero angle. */
        constexpr Degrees() noexcept = default;

        /**
         * An angle of the given number of degrees.
         *
         * @param value The angle, in degrees.
         */
        constexpr explicit Degrees(float value) noexcept : _value(value) {}

        /**
         * The same angle as the given one, in degrees.
         *
         * @param radians The angle.
         */
        constexpr explicit Degrees(Radians radians) noexcept;

        /** Returns the angle in degrees. */
        [[nodiscard]] constexpr float value() const noexcept {
            return _value;
        }

        [[nodiscard]] constexpr Degrees operator-() const noexcept {
            return Degrees(-_value);
        }

        [[nodiscard]] constexpr Degrees operator+(Degrees other) const noexcept {
            return Degrees(_value + other._value);
        }

        [[nodiscard]] constexpr Degrees operator-(Degrees other) const noexcept {
            return Degrees(_value - other._value);
        }

        [[nodiscard]] constexpr Degrees operator*(float scale) const noexcept {
            return Degrees(_value * scale);
        }

        [[nodiscard]] constexpr Degrees operator/(float divisor) const noexcept {
            return Degrees(_value / divisor);
        }

        [[nodiscard]] friend constexpr Degrees operator*(float scale, Degrees angle) noexcept {
            return angle * scale;
        }

        constexpr Degrees& operator+=(Degrees other) noexcept {
            _value += other._value;
            return *this;
        }

        constexpr Degrees& operator-=(Degrees other) noexcept {
            _value -= other._value;
            return *this;
        }

        constexpr Degrees& operator*=(float scale) noexcept {
            _value *= scale;
            return *this;
        }

        [[nodiscard]] constexpr auto operator<=>(const Degrees&) const noexcept = default;

    private:
        float _value{0.0f};
    };

    /**
     * An angle in radians: the unit every function that takes an angle takes.
     *
     * A Degrees converts to it on its own; a plain float must say its unit, `Radians(angle)`.
     */
    class Radians {
    public:
        /** A zero angle. */
        constexpr Radians() noexcept = default;

        /**
         * An angle of the given number of radians.
         *
         * @param value The angle, in radians.
         */
        constexpr explicit Radians(float value) noexcept : _value(value) {}

        /**
         * The same angle as the given one, in radians.
         *
         * @param degrees The angle.
         */
        constexpr Radians(Degrees degrees) noexcept  // NOLINT(google-explicit-constructor): the point
            : _value(degrees.value() * (kPi / 180.0f)) {}

        /** Returns the angle in radians. */
        [[nodiscard]] constexpr float value() const noexcept {
            return _value;
        }

        [[nodiscard]] constexpr Radians operator-() const noexcept {
            return Radians(-_value);
        }

        [[nodiscard]] constexpr Radians operator+(Radians other) const noexcept {
            return Radians(_value + other._value);
        }

        [[nodiscard]] constexpr Radians operator-(Radians other) const noexcept {
            return Radians(_value - other._value);
        }

        [[nodiscard]] constexpr Radians operator*(float scale) const noexcept {
            return Radians(_value * scale);
        }

        [[nodiscard]] constexpr Radians operator/(float divisor) const noexcept {
            return Radians(_value / divisor);
        }

        [[nodiscard]] friend constexpr Radians operator*(float scale, Radians angle) noexcept {
            return angle * scale;
        }

        constexpr Radians& operator+=(Radians other) noexcept {
            _value += other._value;
            return *this;
        }

        constexpr Radians& operator-=(Radians other) noexcept {
            _value -= other._value;
            return *this;
        }

        constexpr Radians& operator*=(float scale) noexcept {
            _value *= scale;
            return *this;
        }

        [[nodiscard]] constexpr auto operator<=>(const Radians&) const noexcept = default;

    private:
        float _value{0.0f};
    };

    //----------------------------------------------------------------------------
    constexpr Degrees::Degrees(Radians radians) noexcept : _value(radians.value() * (180.0f / kPi)) {}

}  // namespace OnePlay::Math

namespace OnePlay::Literals {

    /** An angle in degrees: `90_deg`, `22.5_deg`. */
    [[nodiscard]] constexpr Math::Degrees operator""_deg(long double value) noexcept {
        return Math::Degrees(static_cast<float>(value));
    }

    /** An angle in degrees: `90_deg`, `22.5_deg`. */
    [[nodiscard]] constexpr Math::Degrees operator""_deg(unsigned long long value) noexcept {
        return Math::Degrees(static_cast<float>(value));
    }

    /** An angle in radians: `0.5_rad`. */
    [[nodiscard]] constexpr Math::Radians operator""_rad(long double value) noexcept {
        return Math::Radians(static_cast<float>(value));
    }

    /** An angle in radians: `1_rad`. */
    [[nodiscard]] constexpr Math::Radians operator""_rad(unsigned long long value) noexcept {
        return Math::Radians(static_cast<float>(value));
    }

}  // namespace OnePlay::Literals

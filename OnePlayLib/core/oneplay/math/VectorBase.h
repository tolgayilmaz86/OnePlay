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

#include <cassert>
#include <cmath>
#include <concepts>
#include <type_traits>

namespace OnePlay::Math {

    /**
     * CRTP base class for N-dimensional Scalaring point vectors.
     *
     * This template provides common operations shared across Vector2, Vector3, and Vector4,
     * eliminating code duplication while maintaining zero-overhead abstraction through
     * static polymorphism.
     *
     * @tparam Derived The derived vector class (Vector2, Vector3, or Vector4).
     * @tparam N The number of components in the vector.
     * @tparam Scalar The component type; must be a floating-point type.
     */
    template <typename Derived, size_t N, std::floating_point Scalar = float>
    class VectorBase {
    public:
        using scalar_type = Scalar;

        /**
         * Returns a pointer to the underlying data array.
         * Derived classes must have contiguous Scalar members starting with x.
         */
        [[nodiscard]] Scalar* data() noexcept {
            static_assert(sizeof(Derived) == N * sizeof(Scalar) && std::is_standard_layout_v<Derived>,
                          "Derived must hold exactly N contiguous Scalar members and nothing else.");
            return &(static_cast<Derived*>(this)->x);
        }

        /**
         * Returns a pointer to the underlying data array, for reading.
         */
        [[nodiscard]] const Scalar* data() const noexcept {
            return &(static_cast<const Derived*>(this)->x);
        }

        /**
         * Returns the number of components in this vector.
         */
        [[nodiscard]] static constexpr size_t size() noexcept {
            return N;
        }

        /**
         * Computes the squared length of this vector.
         * Prefer this over length() when comparing magnitudes.
         *
         * @return The squared length of the vector.
         */
        [[nodiscard]] Scalar lengthSquared() const noexcept {
            const Scalar* d = data();
            Scalar sum = Scalar(0);
            for (size_t i = 0; i < N; ++i)
                sum += d[i] * d[i];
            return sum;
        }

        /**
         * Computes the length of this vector.
         *
         * @return The length of the vector.
         */
        [[nodiscard]] Scalar length() const noexcept {
            return std::sqrt(lengthSquared());
        }

        /**
         * Returns the distance between this vector and v.
         *
         * @param v The other vector.
         * @return The distance between this vector and v.
         */
        [[nodiscard]] Scalar distance(const Derived& v) const noexcept {
            return std::sqrt(distanceSquared(v));
        }

        /**
         * Returns the squared distance between this vector and v.
         * Prefer this over distance() when comparing distances.
         *
         * @param v The other vector.
         * @return The squared distance between this vector and v.
         */
        [[nodiscard]] Scalar distanceSquared(const Derived& v) const noexcept {
            const Scalar* d1 = data();
            const Scalar* d2 = v.data();
            Scalar sum = Scalar(0);
            for (size_t i = 0; i < N; ++i) {
                Scalar diff = d2[i] - d1[i];
                sum += diff * diff;
            }
            return sum;
        }

        /**
         * Returns the dot product of this vector and the specified vector.
         *
         * @param v The vector to compute the dot product with.
         * @return The dot product.
         */
        [[nodiscard]] Scalar dot(const Derived& v) const noexcept {
            const Scalar* d1 = data();
            const Scalar* d2 = v.data();
            Scalar sum = Scalar(0);
            for (size_t i = 0; i < N; ++i)
                sum += d1[i] * d2[i];
            return sum;
        }

        /**
         * Negates this vector in place.
         */
        void negate() noexcept {
            Scalar* d = data();
            for (size_t i = 0; i < N; ++i)
                d[i] = -d[i];
        }

        /**
         * Normalizes this vector to unit length.
         * If the vector is zero or already normalized, no change is made.
         *
         * @return Reference to this vector after normalization.
         */
        Derived& normalize() noexcept {
            Scalar n = lengthSquared();
            if (n == Scalar(1))
                return self();

            n = std::sqrt(n);
            if (n < Scalar(kTolerance))
                return self();

            Scalar invN = Scalar(1) / n;
            Scalar* d = data();
            for (size_t i = 0; i < N; ++i)
                d[i] *= invN;

            return self();
        }

        /**
         * Normalizes this vector and stores the result in dst.
         *
         * @param dst The destination vector.
         */
        void normalize(Derived* dst) const noexcept {
            assert(dst);
            const Scalar* src = data();
            Scalar* d = dst->data();

            if (dst != &self()) {
                for (size_t i = 0; i < N; ++i)
                    d[i] = src[i];
            }

            Scalar n = lengthSquared();
            if (n == Scalar(1))
                return;

            n = std::sqrt(n);
            if (n < Scalar(kTolerance))
                return;

            Scalar invN = Scalar(1) / n;
            for (size_t i = 0; i < N; ++i)
                d[i] *= invN;
        }

        /**
         * Scales all elements of this vector by the specified value.
         *
         * @param scalar The scalar value.
         */
        void scale(Scalar scalar) noexcept {
            Scalar* d = data();
            for (size_t i = 0; i < N; ++i)
                d[i] *= scalar;
        }

        /**
         * Adds the elements of the specified vector to this one.
         *
         * @param v The vector to add.
         */
        void add(const Derived& v) noexcept {
            Scalar* d = data();
            const Scalar* vd = v.data();
            for (size_t i = 0; i < N; ++i)
                d[i] += vd[i];
        }

        /**
         * Subtracts the specified vector from this one.
         *
         * @param v The vector to subtract.
         */
        void subtract(const Derived& v) noexcept {
            Scalar* d = data();
            const Scalar* vd = v.data();
            for (size_t i = 0; i < N; ++i)
                d[i] -= vd[i];
        }

        /**
         * Updates this vector towards the given target using a smoothing function.
         *
         * @param target Target value.
         * @param elapsedTime Elapsed time between calls.
         * @param responseTime Response time (in the same units as elapsedTime).
         */
        void smooth(const Derived& target, Scalar elapsedTime, Scalar responseTime) noexcept {
            if (elapsedTime > Scalar(0)) {
                Scalar factor = elapsedTime / (elapsedTime + responseTime);
                Scalar* d = data();
                const Scalar* td = target.data();
                for (size_t i = 0; i < N; ++i)
                    d[i] += (td[i] - d[i]) * factor;
            }
        }

        // ==================== Operators ====================

        /**
         * Calculates the sum of this vector with the given vector.
         */
        [[nodiscard]] Derived operator+(const Derived& v) const noexcept {
            Derived result(self());
            result.add(v);
            return result;
        }

        /**
         * Adds the given vector to this vector.
         */
        Derived& operator+=(const Derived& v) noexcept {
            add(v);
            return self();
        }

        /**
         * Calculates the difference of this vector with the given vector.
         */
        [[nodiscard]] Derived operator-(const Derived& v) const noexcept {
            Derived result(self());
            result.subtract(v);
            return result;
        }

        /**
         * Subtracts the given vector from this vector.
         */
        Derived& operator-=(const Derived& v) noexcept {
            subtract(v);
            return self();
        }

        /**
         * Calculates the negation of this vector.
         */
        [[nodiscard]] Derived operator-() const noexcept {
            Derived result(self());
            result.negate();
            return result;
        }

        /**
         * Calculates the scalar product of this vector with the given value.
         */
        [[nodiscard]] Derived operator*(Scalar scalar) const noexcept {
            Derived result(self());
            result.scale(scalar);
            return result;
        }

        /**
         * Scales this vector by the given value.
         */
        Derived& operator*=(Scalar scalar) noexcept {
            scale(scalar);
            return self();
        }

        /**
         * Returns the components of this vector divided by the given constant.
         */
        [[nodiscard]] Derived operator/(Scalar scalar) const noexcept {
            Derived result(self());
            Scalar invScalar = Scalar(1) / scalar;
            result.scale(invScalar);
            return result;
        }

        /**
         * Divides this vector by the given value.
         */
        Derived& operator/=(Scalar scalar) noexcept {
            Scalar invScalar = Scalar(1) / scalar;
            scale(invScalar);
            return self();
        }

        /**
         * Determines if this vector is equal to the given vector.
         */
        [[nodiscard]] bool operator==(const Derived& v) const noexcept {
            const Scalar* d1 = data();
            const Scalar* d2 = v.data();
            for (size_t i = 0; i < N; ++i) {
                if (d1[i] != d2[i])
                    return false;
            }
            return true;
        }

        /**
         * Determines if this vector is not equal to the given vector.
         */
        [[nodiscard]] bool operator!=(const Derived& v) const noexcept {
            return !(*this == v);
        }

    protected:
        /**
         * Constructs the base. Only the vector classes derive from it.
         */
        VectorBase() = default;

        /**
         * Destroys the base. It is not virtual: vectors are never deleted through a VectorBase pointer.
         */
        ~VectorBase() = default;

    private:
        Derived& self() noexcept {
            return *static_cast<Derived*>(this);
        }

        [[nodiscard]] const Derived& self() const noexcept {
            return *static_cast<const Derived*>(this);
        }
    };

    /**
     * Calculates the scalar product of the given vector with the given value (commutative).
     *
     * The scalar has its own type S, so `2 * v` and `2.0 * v` work as well as `2.0f * v`.
     */
    template <typename Derived, size_t N, std::floating_point Scalar, typename S>
        requires std::is_arithmetic_v<S> && std::convertible_to<S, Scalar>
    [[nodiscard]] inline Derived operator*(S scalar, const VectorBase<Derived, N, Scalar>& v) noexcept {
        return static_cast<const Derived&>(v) * static_cast<Scalar>(scalar);
    }

}  // namespace OnePlay::Math

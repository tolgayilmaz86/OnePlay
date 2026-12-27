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

// The engine's stand-in for C++23 std::expected, until the project moves to C++23.
//
// Do not name these types directly: use Core::Result, Core::Failure and Core::fail from
// <oneplay/core/Result.h>, which is the only place that chooses between this file and <expected>.
// When the project moves to C++23, this file is deleted.
//
// Only a subset of std::expected is here, with the same names and meaning, so that code written
// against it compiles unchanged against std::expected. The ONEPLAY_STD_EXPECTED build checks that.
// Left out on purpose:
//   - value(), which throws std::bad_expected_access, and so ends the program without exceptions.
//     Check the result, then use * or ->.
//   - in-place construction, emplace, swap, comparisons and transform_error, until code needs them.

#include <cassert>
#include <concepts>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace OnePlay::Core::Detail {

    /**
     * An error, wrapped so that it converts to a failed Expected. Stands in for std::unexpected.
     *
     * @tparam E The error type.
     */
    template <typename E>
    class Unexpected {
    public:
        /**
         * Wraps an error.
         *
         * @param error The error.
         */
        constexpr explicit Unexpected(E error) noexcept : _error(std::move(error)) {}

        /** Returns the error. */
        [[nodiscard]] constexpr const E& error() const& noexcept {
            return _error;
        }

        /** Returns the error. */
        [[nodiscard]] constexpr E& error() & noexcept {
            return _error;
        }

        /** Returns the error. */
        [[nodiscard]] constexpr E&& error() && noexcept {
            return std::move(_error);
        }

    private:
        E _error;
    };

    template <typename E>
    Unexpected(E) -> Unexpected<E>;

    template <typename T, typename E>
    class Expected;

    /** True for any Unexpected, so a value constructor does not take one. */
    template <typename T>
    inline constexpr bool kIsUnexpected = false;

    template <typename E>
    inline constexpr bool kIsUnexpected<Unexpected<E>> = true;

    /** True for any Expected, so the monadic functions can check what their callable returns. */
    template <typename T>
    inline constexpr bool kIsExpected = false;

    template <typename T, typename E>
    inline constexpr bool kIsExpected<Expected<T, E>> = true;

    /**
     * Either a value or an error. Stands in for std::expected; see the notes at the top of this file.
     *
     * It is [[nodiscard]], so a discarded result is a compile error with the engine's warning flags.
     * It holds the value or the error in place, and never allocates.
     *
     * @tparam T The value type.
     * @tparam E The error type.
     */
    template <typename T, typename E>
    class [[nodiscard]] Expected {
        static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_constructible_v<E>,
                      "Expected holds only types that move without throwing");

    public:
        using value_type = T;
        using error_type = E;
        using unexpected_type = Unexpected<E>;

        template <typename U>
        using rebind = Expected<U, E>;

        /** Holds a default-constructed value. */
        constexpr Expected() noexcept
            requires std::is_default_constructible_v<T>
            : _value()
            , _hasValue(true) {}

        /**
         * Holds a value.
         *
         * @param value The value, or something T can be constructed from.
         */
        template <typename U = T>
            requires(!std::same_as<std::remove_cvref_t<U>, Expected> &&
                     !std::same_as<std::remove_cvref_t<U>, std::in_place_t> && !kIsUnexpected<std::remove_cvref_t<U>> &&
                     std::is_constructible_v<T, U>)
        constexpr explicit(!std::is_convertible_v<U, T>) Expected(U&& value) noexcept
            : _value(std::forward<U>(value))
            , _hasValue(true) {}

        /**
         * Holds an error.
         *
         * @param failure The error, as returned by Core::fail.
         */
        template <typename G>
            requires std::is_constructible_v<E, const G&>
        constexpr explicit(!std::is_convertible_v<const G&, E>) Expected(const Unexpected<G>& failure) noexcept
            : _error(failure.error())
            , _hasValue(false) {}

        /**
         * Holds an error.
         *
         * @param failure The error, as returned by Core::fail.
         */
        template <typename G>
            requires std::is_constructible_v<E, G>
        constexpr explicit(!std::is_convertible_v<G, E>) Expected(Unexpected<G>&& failure) noexcept
            : _error(std::move(failure).error())
            , _hasValue(false) {}

        /** Copies the value or the error. */
        constexpr Expected(const Expected& other) noexcept
            requires(std::is_copy_constructible_v<T> && std::is_copy_constructible_v<E>)
            : _hasValue(other._hasValue) {
            if (_hasValue)
                std::construct_at(std::addressof(_value), other._value);
            else
                std::construct_at(std::addressof(_error), other._error);
        }

        /** Moves the value or the error. */
        constexpr Expected(Expected&& other) noexcept : _hasValue(other._hasValue) {
            if (_hasValue)
                std::construct_at(std::addressof(_value), std::move(other._value));
            else
                std::construct_at(std::addressof(_error), std::move(other._error));
        }

        /** Copies the value or the error. */
        constexpr Expected& operator=(const Expected& other) noexcept
            requires(std::is_copy_constructible_v<T> && std::is_copy_constructible_v<E>)
        {
            if (this == std::addressof(other))
                return *this;

            destroy();
            _hasValue = other._hasValue;
            if (_hasValue)
                std::construct_at(std::addressof(_value), other._value);
            else
                std::construct_at(std::addressof(_error), other._error);
            return *this;
        }

        /** Moves the value or the error. */
        constexpr Expected& operator=(Expected&& other) noexcept {
            if (this == std::addressof(other))
                return *this;

            destroy();
            _hasValue = other._hasValue;
            if (_hasValue)
                std::construct_at(std::addressof(_value), std::move(other._value));
            else
                std::construct_at(std::addressof(_error), std::move(other._error));
            return *this;
        }

        /** Destroys the value or the error. */
        constexpr ~Expected() {
            destroy();
        }

        /** Returns true if this holds a value, false if it holds an error. */
        [[nodiscard]] constexpr bool has_value() const noexcept {
            return _hasValue;
        }

        /** Returns true if this holds a value, false if it holds an error. */
        constexpr explicit operator bool() const noexcept {
            return _hasValue;
        }

        /** Returns the value. Check has_value() first. */
        [[nodiscard]] constexpr const T& operator*() const& noexcept {
            assert(_hasValue);
            return _value;
        }

        /** Returns the value. Check has_value() first. */
        [[nodiscard]] constexpr T& operator*() & noexcept {
            assert(_hasValue);
            return _value;
        }

        /** Returns the value. Check has_value() first. */
        [[nodiscard]] constexpr T&& operator*() && noexcept {
            assert(_hasValue);
            return std::move(_value);
        }

        /** Accesses the value's members. Check has_value() first. */
        [[nodiscard]] constexpr const T* operator->() const noexcept {
            assert(_hasValue);
            return std::addressof(_value);
        }

        /** Accesses the value's members. Check has_value() first. */
        [[nodiscard]] constexpr T* operator->() noexcept {
            assert(_hasValue);
            return std::addressof(_value);
        }

        /** Returns the error. Check that has_value() is false first. */
        [[nodiscard]] constexpr const E& error() const& noexcept {
            assert(!_hasValue);
            return _error;
        }

        /** Returns the error. Check that has_value() is false first. */
        [[nodiscard]] constexpr E& error() & noexcept {
            assert(!_hasValue);
            return _error;
        }

        /** Returns the error. Check that has_value() is false first. */
        [[nodiscard]] constexpr E&& error() && noexcept {
            assert(!_hasValue);
            return std::move(_error);
        }

        /**
         * Returns the value, or the given fallback if this holds an error.
         *
         * @param fallback What to return instead of an error.
         */
        template <typename U>
        [[nodiscard]] constexpr T value_or(U&& fallback) const& noexcept {
            return _hasValue ? _value : static_cast<T>(std::forward<U>(fallback));
        }

        /**
         * Returns the value, or the given fallback if this holds an error.
         *
         * @param fallback What to return instead of an error.
         */
        template <typename U>
        [[nodiscard]] constexpr T value_or(U&& fallback) && noexcept {
            return _hasValue ? std::move(_value) : static_cast<T>(std::forward<U>(fallback));
        }

        /**
         * Passes the value to a function that may itself fail, or passes the error on.
         *
         * @param f Called with the value; returns an Expected with the same error type.
         * @return What f returns, or the error.
         */
        template <typename F>
        constexpr auto and_then(F&& f) & noexcept {
            return andThen(*this, std::forward<F>(f));
        }

        /** @copydoc and_then */
        template <typename F>
        constexpr auto and_then(F&& f) const& noexcept {
            return andThen(*this, std::forward<F>(f));
        }

        /** @copydoc and_then */
        template <typename F>
        constexpr auto and_then(F&& f) && noexcept {
            return andThen(std::move(*this), std::forward<F>(f));
        }

        /**
         * Turns the value into another value, or passes the error on.
         *
         * @param f Called with the value; returns the new value, or nothing.
         * @return What f returns, or the error.
         */
        template <typename F>
        constexpr auto transform(F&& f) & noexcept {
            return transformValue(*this, std::forward<F>(f));
        }

        /** @copydoc transform */
        template <typename F>
        constexpr auto transform(F&& f) const& noexcept {
            return transformValue(*this, std::forward<F>(f));
        }

        /** @copydoc transform */
        template <typename F>
        constexpr auto transform(F&& f) && noexcept {
            return transformValue(std::move(*this), std::forward<F>(f));
        }

        /**
         * Passes the error to a function that may recover from it, or passes the value on.
         *
         * @param f Called with the error; returns an Expected with the same value type.
         * @return What f returns, or the value.
         */
        template <typename F>
        constexpr auto or_else(F&& f) & noexcept {
            return orElse(*this, std::forward<F>(f));
        }

        /** @copydoc or_else */
        template <typename F>
        constexpr auto or_else(F&& f) const& noexcept {
            return orElse(*this, std::forward<F>(f));
        }

        /** @copydoc or_else */
        template <typename F>
        constexpr auto or_else(F&& f) && noexcept {
            return orElse(std::move(*this), std::forward<F>(f));
        }

    private:
        constexpr void destroy() noexcept {
            if (_hasValue)
                std::destroy_at(std::addressof(_value));
            else
                std::destroy_at(std::addressof(_error));
        }

        template <typename Self, typename F>
        static constexpr auto andThen(Self&& self, F&& f) noexcept {
            using Next = std::remove_cvref_t<std::invoke_result_t<F, decltype(*std::forward<Self>(self))>>;
            static_assert(kIsExpected<Next>, "and_then needs a function that returns an Expected");
            static_assert(std::same_as<typename Next::error_type, E>, "and_then cannot change the error type");
            if (self._hasValue)
                return std::invoke(std::forward<F>(f), *std::forward<Self>(self));
            return Next(Unexpected<E>(std::forward<Self>(self)._error));
        }

        template <typename Self, typename F>
        static constexpr auto transformValue(Self&& self, F&& f) noexcept {
            using U = std::remove_cv_t<std::invoke_result_t<F, decltype(*std::forward<Self>(self))>>;
            using Next = Expected<U, E>;
            if (!self._hasValue)
                return Next(Unexpected<E>(std::forward<Self>(self)._error));
            if constexpr (std::is_void_v<U>) {
                std::invoke(std::forward<F>(f), *std::forward<Self>(self));
                return Next();
            } else {
                return Next(std::invoke(std::forward<F>(f), *std::forward<Self>(self)));
            }
        }

        template <typename Self, typename F>
        static constexpr auto orElse(Self&& self, F&& f) noexcept {
            using Next = std::remove_cvref_t<std::invoke_result_t<F, decltype(std::forward<Self>(self)._error)>>;
            static_assert(kIsExpected<Next>, "or_else needs a function that returns an Expected");
            static_assert(std::same_as<typename Next::value_type, T>, "or_else cannot change the value type");
            if (self._hasValue)
                return Next(*std::forward<Self>(self));
            return std::invoke(std::forward<F>(f), std::forward<Self>(self)._error);
        }

        union {
            T _value;
            E _error;
        };

        bool _hasValue;
    };

    /**
     * Success without a value, or an error. Stands in for std::expected<void, E>.
     *
     * @tparam E The error type.
     */
    template <typename E>
    class [[nodiscard]] Expected<void, E> {
    public:
        using value_type = void;
        using error_type = E;
        using unexpected_type = Unexpected<E>;

        template <typename U>
        using rebind = Expected<U, E>;

        /** Holds success. `return {};` returns it from a function. */
        constexpr Expected() noexcept = default;

        /**
         * Holds an error.
         *
         * @param failure The error, as returned by Core::fail.
         */
        template <typename G>
            requires std::is_constructible_v<E, const G&>
        constexpr explicit(!std::is_convertible_v<const G&, E>) Expected(const Unexpected<G>& failure) noexcept
            : _error(failure.error())
            , _hasValue(false) {}

        /**
         * Holds an error.
         *
         * @param failure The error, as returned by Core::fail.
         */
        template <typename G>
            requires std::is_constructible_v<E, G>
        constexpr explicit(!std::is_convertible_v<G, E>) Expected(Unexpected<G>&& failure) noexcept
            : _error(std::move(failure).error())
            , _hasValue(false) {}

        /** Returns true on success, false if this holds an error. */
        [[nodiscard]] constexpr bool has_value() const noexcept {
            return _hasValue;
        }

        /** Returns true on success, false if this holds an error. */
        constexpr explicit operator bool() const noexcept {
            return _hasValue;
        }

        /** Does nothing; there is no value. It is here so generic code can write *result. */
        constexpr void operator*() const noexcept {
            assert(_hasValue);
        }

        /** Returns the error. Check that has_value() is false first. */
        [[nodiscard]] constexpr const E& error() const& noexcept {
            assert(!_hasValue);
            return _error;
        }

        /** Returns the error. Check that has_value() is false first. */
        [[nodiscard]] constexpr E& error() & noexcept {
            assert(!_hasValue);
            return _error;
        }

        /** Returns the error. Check that has_value() is false first. */
        [[nodiscard]] constexpr E&& error() && noexcept {
            assert(!_hasValue);
            return std::move(_error);
        }

        /**
         * Calls a function that may itself fail, or passes the error on.
         *
         * @param f Called with no arguments; returns an Expected with the same error type.
         * @return What f returns, or the error.
         */
        template <typename F>
        constexpr auto and_then(F&& f) const noexcept {
            using Next = std::remove_cvref_t<std::invoke_result_t<F>>;
            static_assert(kIsExpected<Next>, "and_then needs a function that returns an Expected");
            static_assert(std::same_as<typename Next::error_type, E>, "and_then cannot change the error type");
            if (_hasValue)
                return std::invoke(std::forward<F>(f));
            return Next(Unexpected<E>(_error));
        }

        /**
         * Calls a function that makes a value, or passes the error on.
         *
         * @param f Called with no arguments; returns the new value, or nothing.
         * @return What f returns, or the error.
         */
        template <typename F>
        constexpr auto transform(F&& f) const noexcept {
            using U = std::remove_cv_t<std::invoke_result_t<F>>;
            using Next = Expected<U, E>;
            if (!_hasValue)
                return Next(Unexpected<E>(_error));
            if constexpr (std::is_void_v<U>) {
                std::invoke(std::forward<F>(f));
                return Next();
            } else {
                return Next(std::invoke(std::forward<F>(f)));
            }
        }

        /**
         * Passes the error to a function that may recover from it, or passes success on.
         *
         * @param f Called with the error; returns an Expected<void, ...>.
         * @return What f returns, or success.
         */
        template <typename F>
        constexpr auto or_else(F&& f) const noexcept {
            using Next = std::remove_cvref_t<std::invoke_result_t<F, const E&>>;
            static_assert(kIsExpected<Next>, "or_else needs a function that returns an Expected");
            static_assert(std::is_void_v<typename Next::value_type>, "or_else cannot change the value type");
            if (_hasValue)
                return Next();
            return std::invoke(std::forward<F>(f), _error);
        }

    private:
        E _error{};
        bool _hasValue{true};
    };

}  // namespace OnePlay::Core::Detail

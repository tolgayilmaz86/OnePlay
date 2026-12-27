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

#include <array>
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

namespace OnePlay::Core {

    /**
     * The private part of a class, kept inside the object rather than on the heap: a pimpl that
     * does not allocate.
     *
     * The header declares Impl and gives its size; only the .cpp defines it. The owner defines its
     * constructor and destructor in that .cpp, where Impl is complete, and there static_asserts
     * check that Impl fits, on every compiler and platform. A size too small does not compile:
     *
     * @code
     * // Header
     * class World {
     * public:
     *     World() noexcept;
     *     ~World() noexcept;
     * private:
     *     struct Impl;
     *     Core::InPlacePimpl<Impl, 256> _impl;
     * };
     *
     * // .cpp
     * struct World::Impl { btDiscreteDynamicsWorld world; ... };
     * World::World() noexcept : _impl(std::in_place) {}
     * World::~World() noexcept = default;
     * @endcode
     *
     * It can be neither copied nor moved: Impl may hold pointers into itself, as Bullet's world
     * does into its dispatcher.
     *
     * @tparam Impl The private part, declared but not defined in the owner's header.
     * @tparam kSize The bytes kept for Impl: at least sizeof(Impl) on every platform.
     * @tparam kAlign The alignment kept for Impl: at least alignof(Impl).
     */
    template <typename Impl, std::size_t kSize, std::size_t kAlign = alignof(std::max_align_t)>
    class InPlacePimpl {
    public:
        /**
         * Constructs Impl in place.
         *
         * @param args The arguments of Impl's constructor.
         */
        template <typename... Args>
        explicit InPlacePimpl(std::in_place_t /*unused*/, Args&&... args) noexcept {
            checkFits();
            static_assert(std::is_nothrow_constructible_v<Impl, Args...>,
                          "Impl's constructor must not throw: the engine builds without exceptions");
            ::new (static_cast<void*>(_storage.data())) Impl(std::forward<Args>(args)...);
        }

        /** Destroys Impl. */
        ~InPlacePimpl() noexcept {
            checkFits();
            get().~Impl();
        }

        InPlacePimpl(const InPlacePimpl&) = delete;
        InPlacePimpl& operator=(const InPlacePimpl&) = delete;
        InPlacePimpl(InPlacePimpl&&) = delete;
        InPlacePimpl& operator=(InPlacePimpl&&) = delete;

        /** Returns the private part. */
        [[nodiscard]] Impl& get() noexcept {
            return *std::launder(reinterpret_cast<Impl*>(_storage.data()));
        }

        /** Returns the private part. */
        [[nodiscard]] const Impl& get() const noexcept {
            return *std::launder(reinterpret_cast<const Impl*>(_storage.data()));
        }

        /** Accesses a member of the private part. */
        [[nodiscard]] Impl* operator->() noexcept {
            return &get();
        }

        /** Accesses a member of the private part. */
        [[nodiscard]] const Impl* operator->() const noexcept {
            return &get();
        }

    private:
        /** Checks, where Impl is complete, that it fits the storage. */
        static constexpr void checkFits() noexcept {
            static_assert(sizeof(Impl) <= kSize, "Impl does not fit: raise kSize in the owner's header");
            static_assert(alignof(Impl) <= kAlign, "Impl needs a stricter alignment: raise kAlign");
            static_assert(std::is_nothrow_destructible_v<Impl>, "Impl's destructor must not throw");
        }

        alignas(kAlign) std::array<std::byte, kSize> _storage;
    };

}  // namespace OnePlay::Core

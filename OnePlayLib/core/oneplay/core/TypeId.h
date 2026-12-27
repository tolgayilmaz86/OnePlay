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

namespace OnePlay::Core {

    /**
     * Identifies a type at run time. The engine builds without run-time type information
     * (-fno-rtti), so modules and node components are found by this instead of dynamic_cast.
     */
    using TypeId = const void*;

    namespace Detail {
        /** One variable per type. Being inline, each has a single address in the whole program. */
        template <typename T>
        inline constexpr char kTypeTag = 0;
    }  // namespace Detail

    /** Returns the identifier of T: the address of T's own tag variable. */
    template <typename T>
    [[nodiscard]] constexpr TypeId typeId() noexcept {
        return &Detail::kTypeTag<T>;
    }

    /**
     * A class hierarchy whose objects say whether they are of a given class, or derive from it,
     * without run-time type information: each class overrides isKindOf,
     *
     *     bool isKindOf(Core::TypeId type) const noexcept override {
     *         return type == Core::typeId<Slider>() || Label::isKindOf(type);
     *     }
     */
    template <typename T>
    concept KindTagged = requires(const T& object, TypeId type) {
        { object.isKindOf(type) } noexcept -> std::same_as<bool>;
    };

    /**
     * A class of a KindTagged hierarchy that declares isKindOf itself. One that only inherits it
     * would answer for its base class, so checkedCast refuses it at compile time.
     */
    template <typename T>
    concept DeclaresKind = KindTagged<T> && requires {
        { &T::isKindOf } -> std::same_as<bool (T::*)(TypeId) const noexcept>;
    };

    /**
     * Returns object as a T, or nullptr if it is not a T: a static_cast that checks first.
     *
     * @tparam T The class to cast to; it must declare isKindOf.
     * @param object The object, or nullptr.
     */
    template <DeclaresKind T, KindTagged Base>
        requires std::derived_from<T, Base>
    [[nodiscard]] T* checkedCast(Base* object) noexcept {
        return object && object->isKindOf(typeId<T>()) ? static_cast<T*>(object) : nullptr;
    }

}  // namespace OnePlay::Core

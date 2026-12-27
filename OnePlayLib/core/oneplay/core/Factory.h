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
#include <memory>
#include <type_traits>

namespace OnePlay::Core {

    template <typename T>
    class CreatableWithKey;

    template <typename T>
    class StandaloneCreatableWithKey;

    /**
     * @defgroup FactoryPatterns Factory Patterns
     * @brief The one way the engine creates the objects it hands out.
     *
     * A class whose objects are only made by its factories gives each public constructor a
     * FactoryKey<T> as first parameter. Only T (and the CreatableWithKey mixins) can make that
     * key, so nobody else can call the constructor, while std::make_shared and std::make_unique
     * still can: one allocation for the object and its control block, and no raw new.
     *
     * ### 1. A factory with its own logic
     * @code
     * class Light {
     * public:
     *     Light(Core::FactoryKey<Light>, const Vector3& color) noexcept;
     *     static LightPtr createPoint(const Vector3& color, float range) noexcept {
     *         auto light = std::make_shared<Light>(Core::FactoryKey<Light>{}, color);
     *         light->_range = range;
     *         return light;
     *     }
     * };
     * @endcode
     *
     * ### 2. CreatableWithKey<T>: a create() that only forwards
     * Adds enable_shared_from_this:
     * @code
     * class MyClass : public CreatableWithKey<MyClass> {
     * public:
     *     MyClass(Key, int value) noexcept : _value(value) {}
     * private:
     *     int _value;
     * };
     * auto obj = MyClass::create(42);
     * @endcode
     *
     * ### 3. StandaloneCreatableWithKey<T>
     * Same as above but without enable_shared_from_this.
     *
     * A derived class that is itself created by a factory (Joint derives from Node) takes its own
     * FactoryKey<Joint> and calls a protected, keyless constructor of its base.
     *
     * When another class makes the objects (Theme makes its skins, Bundle its mesh skins), the key
     * names it: FactoryKey<Skin, Theme> can be made by Skin and by Theme only.
     *
     * @{
     */

    /**
     * Passkey that only T and Maker can make: it restricts T's public constructors to their factories.
     *
     * The constructor is public so std::make_shared can call it, and the key makes that safe.
     *
     * @tparam T The class whose constructors take the key.
     * @tparam Maker The class that creates T's objects, when that is not T itself.
     */
    template <typename T, typename Maker = T>
    class FactoryKey {
        friend T;
        friend Maker;
        friend class CreatableWithKey<T>;
        friend class StandaloneCreatableWithKey<T>;

        constexpr FactoryKey() noexcept = default;

    public:
        // Copy/move must be public for std::make_shared to work

        /**
         * Copies a key, so std::make_shared can pass it on to the constructor.
         */
        constexpr FactoryKey(const FactoryKey&) noexcept = default;

        /**
         * Moves a key, so std::make_shared can pass it on to the constructor.
         */
        constexpr FactoryKey(FactoryKey&&) noexcept = default;

        /**
         * Copies a key.
         */
        constexpr FactoryKey& operator=(const FactoryKey&) noexcept = default;

        /**
         * Moves a key.
         */
        constexpr FactoryKey& operator=(FactoryKey&&) noexcept = default;
    };

    /**
     * CRTP base class using the passkey idiom for factory pattern with enable_shared_from_this.
     *
     * The derived class must have a public constructor that takes Key (FactoryKey<T>) as the first parameter.
     * This ensures objects can only be created via the create() factory method.
     *
     * @tparam T The derived class type
     *
     * Usage:
     * @code
     * class MyClass : public CreatableWithKey<MyClass> {
     * public:
     *     MyClass(Key, int value) noexcept : _value(value) {}
     *     int getValue() const noexcept { return _value; }
     * private:
     *     int _value{0};
     * };
     *
     * // Usage:
     * auto obj = MyClass::create(42);  // Works
     * // MyClass m(42);  // Error - no matching constructor without a Key
     * @endcode
     */
    template <typename T>
    class CreatableWithKey : public std::enable_shared_from_this<T> {
    public:
        using Ptr = std::shared_ptr<T>;
        using Key = FactoryKey<T>;

        /**
         * Destroys the object.
         */
        virtual ~CreatableWithKey() = default;

        /**
         * Factory method that creates a new instance of T.
         *
         * @tparam Args Constructor argument types (after the FactoryKey)
         * @param args Arguments to forward to T's constructor
         * @return A shared_ptr to the newly created instance
         */
        template <typename... Args>
            requires std::constructible_from<T, Key, Args&&...>
        static Ptr create(Args&&... args) noexcept {
            return std::make_shared<T>(Key{}, std::forward<Args>(args)...);
        }

    protected:
        /**
         * Constructs the base. Only T, through create(), makes instances.
         */
        CreatableWithKey() = default;

        /**
         * Copies the base.
         */
        CreatableWithKey(const CreatableWithKey&) = default;

        /**
         * Moves the base.
         */
        CreatableWithKey(CreatableWithKey&&) = default;

        /**
         * Copies the base.
         */
        CreatableWithKey& operator=(const CreatableWithKey&) = default;

        /**
         * Moves the base.
         */
        CreatableWithKey& operator=(CreatableWithKey&&) = default;
    };

    /**
     * Standalone version of passkey factory (without enable_shared_from_this).
     *
     * Use this for classes that don't need shared_from_this().
     *
     * @tparam T The derived class type
     */
    template <typename T>
    class StandaloneCreatableWithKey {
    public:
        using Ptr = std::shared_ptr<T>;
        using Key = FactoryKey<T>;

        /**
         * Destroys the object.
         */
        virtual ~StandaloneCreatableWithKey() = default;

        /**
         * Factory method that creates a new instance of T.
         *
         * @tparam Args Constructor argument types (after the FactoryKey)
         * @param args Arguments to forward to T's constructor
         * @return A shared_ptr to the newly created instance
         */
        template <typename... Args>
            requires std::constructible_from<T, Key, Args&&...>
        static Ptr create(Args&&... args) noexcept {
            return std::make_shared<T>(Key{}, std::forward<Args>(args)...);
        }

    protected:
        /**
         * Constructs the base. Only T, through create(), makes instances.
         */
        StandaloneCreatableWithKey() = default;

        /**
         * Copies the base.
         */
        StandaloneCreatableWithKey(const StandaloneCreatableWithKey&) = default;

        /**
         * Moves the base.
         */
        StandaloneCreatableWithKey(StandaloneCreatableWithKey&&) = default;

        /**
         * Copies the base.
         */
        StandaloneCreatableWithKey& operator=(const StandaloneCreatableWithKey&) = default;

        /**
         * Moves the base.
         */
        StandaloneCreatableWithKey& operator=(StandaloneCreatableWithKey&&) = default;
    };

    /** @} */  // end of FactoryPatterns group

}  // namespace OnePlay::Core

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
#include <oneplay/core/Factory.h>

#include <memory>

namespace OnePlay::Animations {
    class AnimationClip;
}  // namespace OnePlay::Animations

namespace OnePlay::Core {

    /**
     * Defines a running animation value which can have one or more floats.
     */
    class AnimationValue {
        friend class Animations::AnimationClip;

    public:
        /**
         * Gets the value at the specified index.
         *
         * @param index The index of the component to get the value for.
         *
         * @return The float value at the specified index.
         */
        [[nodiscard]] float getFloat(unsigned int index) const noexcept;

        /**
         * Sets the value at the specified index.
         *
         * @param index The index of the component to set the value for.
         * @param value The value to set the component to.
         */
        void setFloat(unsigned int index, float value) noexcept;

        /**
         * Copies one or more float values from this AnimationValue into the specified array.
         *
         * @param index The index to start copying from.
         * @param values Pointer to float array to copy values into.
         * @param count Number of values to copy.
         */
        void getFloats(unsigned int index, float* values, unsigned int count) const noexcept;

        /**
         * Copies one or more float values into the AnimationValue.
         *
         * @param index The index of the first component to set the value for.
         * @param values Array of values to copy into the AnimationValue.
         * @param count Number of values to in the array to copy in.
         */
        void setFloats(unsigned int index, float* values, unsigned int count) noexcept;

        /**
         * Constructor.
         *
         * @param key Only AnimationClip can make it.
         * @param componentCount The number of floats in the value.
         */
        AnimationValue(Core::FactoryKey<AnimationValue, Animations::AnimationClip> key,
                       unsigned int componentCount) noexcept;

        /**
         * Copies a value.
         *
         * @param key Only AnimationClip can make it.
         * @param copy The value to copy.
         */
        AnimationValue(Core::FactoryKey<AnimationValue, Animations::AnimationClip> /*key*/,
                       const AnimationValue& copy) noexcept
            : AnimationValue(copy) {}

        /**
         * Destructor.
         */
        ~AnimationValue() = default;

    private:
        /**
         * Copy constructor.
         */
        AnimationValue(const AnimationValue& copy) noexcept;

        /**
         * Copy assignment operator using copy-and-swap idiom.
         */
        AnimationValue& operator=(AnimationValue v) noexcept;

        unsigned int _componentCount{0};  // The number of float values for the property.
        unsigned int _componentSize{0};   // The number of bytes of memory the property is.
        std::unique_ptr<float[]> _value;  // The current value of the property.
    };

}  // namespace OnePlay::Core

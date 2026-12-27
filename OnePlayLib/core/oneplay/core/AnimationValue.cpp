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
#include <oneplay/Base.h>
#include <oneplay/core/AnimationValue.h>

namespace OnePlay::Core {

    //----------------------------------------------------------------------------
    AnimationValue::AnimationValue(Core::FactoryKey<AnimationValue, Animations::AnimationClip> /*key*/,
                                   unsigned int componentCount) noexcept
        : _componentCount(componentCount)
        , _componentSize(componentCount * sizeof(float))
        , _value(std::make_unique<float[]>(componentCount)) {
        assert(_componentCount > 0);
    }

    //----------------------------------------------------------------------------
    AnimationValue::AnimationValue(const AnimationValue& copy) noexcept
        : _componentCount(copy._componentCount)
        , _componentSize(copy._componentSize)
        , _value(std::make_unique<float[]>(copy._componentCount)) {
        memcpy(_value.get(), copy._value.get(), _componentSize);
    }

    //----------------------------------------------------------------------------
    AnimationValue& AnimationValue::operator=(AnimationValue v) noexcept {
        std::swap(_value, v._value);
        std::swap(_componentSize, v._componentSize);
        std::swap(_componentCount, v._componentCount);
        return *this;
    }

    //----------------------------------------------------------------------------
    float AnimationValue::getFloat(unsigned int index) const noexcept {
        assert(index < _componentCount);
        assert(_value);

        return _value[index];
    }

    //----------------------------------------------------------------------------
    void AnimationValue::setFloat(unsigned int index, float value) noexcept {
        assert(index < _componentCount);
        assert(_value);

        _value[index] = value;
    }

    //----------------------------------------------------------------------------
    void AnimationValue::getFloats(unsigned int index, float* values, unsigned int count) const noexcept {
        assert(_value && values && index < _componentCount && (index + count) <= _componentCount);

        memcpy(values, &_value[index], count * sizeof(float));
    }

    //----------------------------------------------------------------------------
    void AnimationValue::setFloats(unsigned int index, float* values, unsigned int count) noexcept {
        assert(_value && values && index < _componentCount && (index + count) <= _componentCount);

        memcpy(&_value[index], values, count * sizeof(float));
    }

}  // namespace OnePlay::Core

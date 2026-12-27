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
#include <oneplay/renderer/MaterialParameter.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/utils/VariantUtils.h>

namespace {
    LOG_DECLARE_MODULE(MaterialParameter);
}

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

namespace OnePlay::Renderer {

    //----------------------------------------------------------------------------
    // Returns the shared_ptr that owns the sampler, or an empty pointer if shared_ptr does not
    // manage it (then the caller keeps it alive).
    static SamplerPtr samplerOwner(const Texture::Sampler* sampler) noexcept {
        return sampler ? const_cast<Texture::Sampler*>(sampler)->weak_from_this().lock() : nullptr;
    }

    //----------------------------------------------------------------------------
    MaterialParameter::MaterialParameter(Core::FactoryKey<MaterialParameter> /*key*/, const std::string& name) noexcept
        : _name(name) {}

    //----------------------------------------------------------------------------
    MaterialParameter::MethodBinding::MethodBinding(MaterialParameter* param) noexcept : _parameter(param) {}

    //----------------------------------------------------------------------------
    MaterialParameter::~MaterialParameter() = default;

    //----------------------------------------------------------------------------
    std::shared_ptr<MaterialParameter> MaterialParameter::create(const std::string& name) noexcept {
        return std::make_shared<MaterialParameter>(Core::FactoryKey<MaterialParameter>{}, name);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::clearValue() noexcept {
        _value = std::monostate{};
    }

    //----------------------------------------------------------------------------
    Texture::Sampler* MaterialParameter::getSampler(unsigned int index) const noexcept {
        if (const auto* sampler = std::get_if<SamplerValue>(&_value))
            return const_cast<Texture::Sampler*>(sampler->sampler);
        if (const auto* samplers = std::get_if<SamplerArray>(&_value)) {
            const auto values = samplers->samplers.values();
            if (index < values.size())
                return const_cast<Texture::Sampler*>(values[index]);
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    MaterialParameter::MethodBinding* MaterialParameter::getMethodBinding() const noexcept {
        const auto* binding = std::get_if<MethodBindingPtr>(&_value);
        return binding ? binding->get() : nullptr;
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setFloatValues(FloatShape shape, const float* values, size_t floatCount,
                                           bool copy) noexcept {
        assert(values);

        FloatValues floatValues{shape};
        if (copy)
            floatValues.data.owned.assign(values, values + floatCount);
        else
            floatValues.data.borrowed = std::span<float>(const_cast<float*>(values), floatCount);
        _value = std::move(floatValues);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setSamplerValue(const Texture::Sampler* sampler, SamplerPtr owner) noexcept {
        _value = SamplerValue{std::move(owner), sampler};
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setSamplerValues(std::span<const Texture::Sampler* const> samplers, bool copy) noexcept {
        SamplerArray samplerArray;
        if (copy)
            samplerArray.samplers.owned.assign(samplers.begin(), samplers.end());
        else
            samplerArray.samplers.borrowed = std::span<const Texture::Sampler*>(
                const_cast<const Texture::Sampler**>(samplers.data()), samplers.size());

        for (const Texture::Sampler* sampler : samplers) {
            if (SamplerPtr owner = samplerOwner(sampler))
                samplerArray.owners.push_back(std::move(owner));
        }
        _value = std::move(samplerArray);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(float value) noexcept {
        _value = value;
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(int value) noexcept {
        _value = value;
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(const Vector2& value) noexcept {
        setFloatValues(FloatShape::VECTOR2, value.data(), 2, true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(const Vector3& value) noexcept {
        setFloatValues(FloatShape::VECTOR3, value.data(), 3, true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(const Vector4& value) noexcept {
        setFloatValues(FloatShape::VECTOR4, value.data(), 4, true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(const Matrix& value) noexcept {
        // If this parameter already owns a single matrix, overwrite it instead of reallocating.
        auto* floatValues = std::get_if<FloatValues>(&_value);
        if (floatValues && floatValues->shape == FloatShape::MATRIX && floatValues->data.borrowed.empty() &&
            floatValues->data.owned.size() == 16) {
            std::ranges::copy(value.m, floatValues->data.owned.begin());
            return;
        }
        setFloatValues(FloatShape::MATRIX, value.m, 16, true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(const Texture::SamplerPtr& sampler) noexcept {
        assert(sampler);
        setSamplerValue(sampler.get(), sampler);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValue(const Texture::Sampler* sampler) noexcept {
        if (!sampler)
            return;
        setSamplerValue(sampler, samplerOwner(sampler));
    }

    //----------------------------------------------------------------------------
    Texture::Sampler* MaterialParameter::setValue(const std::string& texturePath, bool generateMipmaps) noexcept {
        clearValue();

        const Core::Result<SamplerPtr> sampler = Texture::Sampler::create(texturePath, generateMipmaps);
        if (!sampler)
            return nullptr;

        setSamplerValue(sampler->get(), *sampler);
        return sampler->get();
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setSampler(const Texture::Sampler* value) noexcept {
        setValue(value);
    }

    //----------------------------------------------------------------------------
    Texture::Sampler* MaterialParameter::setSampler(const char* texturePath, bool generateMipmaps) noexcept {
        return setValue(texturePath, generateMipmaps);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setInt(int value) noexcept {
        setValue(value);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setIntValues(std::span<const int> values, bool copy) noexcept {
        ArrayValue<int> intValues;
        if (copy)
            intValues.owned.assign(values.begin(), values.end());
        else
            intValues.borrowed = std::span<int>(const_cast<int*>(values.data()), values.size());
        _value = std::move(intValues);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const float> values) noexcept {
        setFloatValues(FloatShape::FLOAT, values.data(), values.size(), true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const int> values) noexcept {
        setIntValues(values, true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const Vector2> values) noexcept {
        setFloatValues(FloatShape::VECTOR2, values.empty() ? nullptr : values.front().data(), 2 * values.size(), true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const Vector3> values) noexcept {
        setFloatValues(FloatShape::VECTOR3, values.empty() ? nullptr : values.front().data(), 3 * values.size(), true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const Vector4> values) noexcept {
        setFloatValues(FloatShape::VECTOR4, values.empty() ? nullptr : values.front().data(), 4 * values.size(), true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const Matrix> values) noexcept {
        setFloatValues(FloatShape::MATRIX, values.empty() ? nullptr : values.front().m, 16 * values.size(), true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setValues(std::span<const Texture::Sampler* const> values) noexcept {
        setSamplerValues(values, true);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const float> values) noexcept {
        setFloatValues(FloatShape::FLOAT, values.data(), values.size(), false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const int> values) noexcept {
        setIntValues(values, false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const Vector2> values) noexcept {
        setFloatValues(FloatShape::VECTOR2, values.empty() ? nullptr : values.front().data(), 2 * values.size(), false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const Vector3> values) noexcept {
        setFloatValues(FloatShape::VECTOR3, values.empty() ? nullptr : values.front().data(), 3 * values.size(), false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const Vector4> values) noexcept {
        setFloatValues(FloatShape::VECTOR4, values.empty() ? nullptr : values.front().data(), 4 * values.size(), false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const Matrix> values) noexcept {
        setFloatValues(FloatShape::MATRIX, values.empty() ? nullptr : values.front().m, 16 * values.size(), false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::borrowValues(std::span<const Texture::Sampler* const> values) noexcept {
        setSamplerValues(values, false);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::bind(Effect* effect) noexcept {
        assert(effect);

        // If we had a Uniform cached that is not from the passed in effect,
        // we need to update our uniform to point to the new effect's uniform.
        if (!_uniform || _uniform->getEffect() != effect) {
            // An effect without the uniform is asked once, not every frame.
            if (_missingFrom.lock().get() == effect)
                return;
            _uniform = effect->getUniform(_name);

            if (!_uniform) {
                _missingFrom = effect->weak_from_this();
                if (!_loggerDirtyBits.has(UNIFORM_NOT_FOUND)) {
                    // This parameter was not found in the specified effect, so do nothing.
                    Log::Warning("Material parameter for uniform '{}' not found in effect: '{}'.", _name,
                                 effect->getId());
                    _loggerDirtyBits |= UNIFORM_NOT_FOUND;
                }
                return;
            }
        }

        std::visit(
            overloaded{[&](std::monostate) {
                           if (!_loggerDirtyBits.has(PARAMETER_VALUE_NOT_SET)) {
                               Log::Warning("Material parameter value not set for: '{}' in effect: '{}'.", _name,
                                            effect->getId());
                               _loggerDirtyBits |= PARAMETER_VALUE_NOT_SET;
                           }
                       },
                       [&](float value) {
                           effect->setValue(*_uniform, value);
                       },
                       [&](int value) {
                           effect->setValue(*_uniform, value);
                       },
                       [&](const FloatValues& floatValues) {
                           const std::span<const float> values = floatValues.data.values();
                           const size_t elementSize = static_cast<size_t>(floatValues.shape);
                           const size_t count = values.size() / elementSize;
                           switch (floatValues.shape) {
                               case FloatShape::FLOAT: effect->setValue(*_uniform, values); break;
                               case FloatShape::VECTOR2:
                                   effect->setValue(*_uniform,
                                                    std::span(reinterpret_cast<const Vector2*>(values.data()), count));
                                   break;
                               case FloatShape::VECTOR3:
                                   effect->setValue(*_uniform,
                                                    std::span(reinterpret_cast<const Vector3*>(values.data()), count));
                                   break;
                               case FloatShape::VECTOR4:
                                   effect->setValue(*_uniform,
                                                    std::span(reinterpret_cast<const Vector4*>(values.data()), count));
                                   break;
                               case FloatShape::MATRIX:
                                   effect->setValue(*_uniform,
                                                    std::span(reinterpret_cast<const Matrix*>(values.data()), count));
                                   break;
                           }
                       },
                       [&](const ArrayValue<int>& intValues) {
                           effect->setValue(*_uniform, intValues.values());
                       },
                       [&](const SamplerValue& sampler) {
                           effect->setValue(*_uniform, sampler.sampler);
                       },
                       [&](const SamplerArray& samplers) {
                           effect->setValue(*_uniform, samplers.samplers.values());
                       },
                       [&](const MethodBindingPtr& binding) {
                           if (binding)
                               binding->setValue(effect);
                       }},
            _value);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::bindValue(Node* node, const char* binding) noexcept {
        assert(binding);

        if (strcmp(binding, "&Node::getBackVector") == 0) {
            bindValue<Node, Vector3>(node, &Node::getBackVector);
        } else if (strcmp(binding, "&Node::getDownVector") == 0) {
            bindValue<Node, Vector3>(node, &Node::getDownVector);
        } else if (strcmp(binding, "&Node::getTranslationWorld") == 0) {
            bindValue<Node, Vector3>(node, &Node::getTranslationWorld);
        } else if (strcmp(binding, "&Node::getTranslationView") == 0) {
            bindValue<Node, Vector3>(node, &Node::getTranslationView);
        } else if (strcmp(binding, "&Node::getForwardVector") == 0) {
            bindValue<Node, Vector3>(node, &Node::getForwardVector);
        } else if (strcmp(binding, "&Node::getForwardVectorWorld") == 0) {
            bindValue<Node, Vector3>(node, &Node::getForwardVectorWorld);
        } else if (strcmp(binding, "&Node::getForwardVectorView") == 0) {
            bindValue<Node, Vector3>(node, &Node::getForwardVectorView);
        } else if (strcmp(binding, "&Node::getLeftVector") == 0) {
            bindValue<Node, Vector3>(node, &Node::getLeftVector);
        } else if (strcmp(binding, "&Node::getRightVector") == 0) {
            bindValue<Node, Vector3>(node, &Node::getRightVector);
        } else if (strcmp(binding, "&Node::getRightVectorWorld") == 0) {
            bindValue<Node, Vector3>(node, &Node::getRightVectorWorld);
        } else if (strcmp(binding, "&Node::getUpVector") == 0) {
            bindValue<Node, Vector3>(node, &Node::getUpVector);
        } else if (strcmp(binding, "&Node::getUpVectorWorld") == 0) {
            bindValue<Node, Vector3>(node, &Node::getUpVectorWorld);
        } else if (strcmp(binding, "&Node::getActiveCameraTranslationWorld") == 0) {
            bindValue<Node, Vector3>(node, &Node::getActiveCameraTranslationWorld);
        } else if (strcmp(binding, "&Node::getActiveCameraTranslationView") == 0) {
            bindValue<Node, Vector3>(node, &Node::getActiveCameraTranslationView);
        } else if (strcmp(binding, "&Node::getScaleX") == 0) {
            bindValue<Node, float>(node, &Node::getScaleX);
        } else if (strcmp(binding, "&Node::getScaleY") == 0) {
            bindValue<Node, float>(node, &Node::getScaleY);
        } else if (strcmp(binding, "&Node::getScaleZ") == 0) {
            bindValue<Node, float>(node, &Node::getScaleZ);
        } else if (strcmp(binding, "&Node::getTranslationX") == 0) {
            bindValue<Node, float>(node, &Node::getTranslationX);
        } else if (strcmp(binding, "&Node::getTranslationY") == 0) {
            bindValue<Node, float>(node, &Node::getTranslationY);
        } else if (strcmp(binding, "&Node::getTranslationZ") == 0) {
            bindValue<Node, float>(node, &Node::getTranslationZ);
        } else {
            Log::Warning("Unsupported material parameter binding '{}'.", binding);
        }
    }

    //----------------------------------------------------------------------------
    unsigned int MaterialParameter::getAnimationPropertyComponentCount(int propertyId) const noexcept {
        if (propertyId != kAnimateUniform)
            return 0;

        // Matrices, samplers and method bindings do not support animation.
        return std::visit(overloaded{[](float) -> unsigned int {
                                         return 1;
                                     },
                                     [](int) -> unsigned int {
                                         return 1;
                                     },
                                     [](const FloatValues& floatValues) -> unsigned int {
                                         if (floatValues.shape == FloatShape::MATRIX)
                                             return 0;
                                         return static_cast<unsigned int>(floatValues.data.values().size());
                                     },
                                     [](const ArrayValue<int>& intValues) -> unsigned int {
                                         return static_cast<unsigned int>(intValues.values().size());
                                     },
                                     [](const auto&) -> unsigned int {
                                         return 0;
                                     }},
                          _value);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept {
        if (propertyId != kAnimateUniform)
            return;

        std::visit(overloaded{[&](float floatValue) {
                                  value.setFloat(0, floatValue);
                              },
                              [&](int intValue) {
                                  value.setFloat(0, static_cast<float>(intValue));
                              },
                              [&](const FloatValues& floatValues) {
                                  if (floatValues.shape == FloatShape::MATRIX)
                                      return;
                                  const auto values = floatValues.data.values();
                                  for (size_t i = 0; i < values.size(); i++)
                                      value.setFloat(static_cast<unsigned int>(i), values[i]);
                              },
                              [&](const ArrayValue<int>& intValues) {
                                  const auto values = intValues.values();
                                  for (size_t i = 0; i < values.size(); i++)
                                      value.setFloat(static_cast<unsigned int>(i), static_cast<float>(values[i]));
                              },
                              [](const auto&) {
                                  // Unsupported material parameter types for animation.
                              }},
                   _value);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::setAnimationPropertyValue(int propertyId, AnimationValue& value,
                                                      float blendWeight) noexcept {
        assert(blendWeight >= 0.0f && blendWeight <= 1.0f);
        if (propertyId != kAnimateUniform)
            return;

        std::visit(overloaded{[&](float& floatValue) {
                                  floatValue = Curve::lerp(blendWeight, floatValue, value.getFloat(0));
                              },
                              [&](int& intValue) {
                                  intValue = static_cast<int>(Curve::lerp(blendWeight, intValue, value.getFloat(0)));
                              },
                              [&](FloatValues& floatValues) {
                                  if (floatValues.shape == FloatShape::MATRIX)
                                      return;
                                  const auto values = floatValues.data.values();
                                  for (size_t i = 0; i < values.size(); i++)
                                      values[i] = Curve::lerp(blendWeight, values[i],
                                                              value.getFloat(static_cast<unsigned int>(i)));
                              },
                              [&](ArrayValue<int>& intValues) {
                                  const auto values = intValues.values();
                                  for (size_t i = 0; i < values.size(); i++)
                                      values[i] = static_cast<int>(Curve::lerp(
                                          blendWeight, values[i], value.getFloat(static_cast<unsigned int>(i))));
                              },
                              [](auto&) {
                                  // Unsupported material parameter types for animation.
                              }},
                   _value);
    }

    //----------------------------------------------------------------------------
    void MaterialParameter::cloneInto(MaterialParameter* materialParameter) const noexcept {
        assert(materialParameter);

        // Owned values are copied; borrowed values keep pointing at the caller's memory, and a
        // method binding is shared.
        materialParameter->_value = _value;
        materialParameter->_uniform = _uniform;

        NodeCloneContext context;
        this->AnimationTarget::cloneInto(materialParameter, context);
    }

}  // namespace OnePlay::Renderer

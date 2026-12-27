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
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Flags.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/math/Matrix.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/renderer/Texture.h>

#include <concepts>
#include <span>
#include <variant>
#include <vector>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Renderer {
    class MaterialParameter;

    /**
     * A value that Effect::setValue can upload to a single uniform.
     *
     * MaterialParameter::bindValue requires the bound method to return one of these, so
     * binding a method with an unsupported return type fails at the bindValue call.
     */
    template <typename T>
    concept EffectUniformValue = requires(Graphics::Effect* effect, const Graphics::Uniform& uniform, T value) {
        effect->setValue(uniform, value);
    };

    /**
     * Defines a material parameter.
     *
     * This class represents a parameter that can be set for a material.
     * The methods in this class provide a mechanism to set parameters
     * of all supported types. Some types support setting by value,
     * while others only support setting by reference/pointer.
     *
     * Setting a parameter by reference/pointer provides the ability to
     * pass an array of values as well as a convenient way to support
     * auto-binding of values to a material parameter. For example, by
     * setting the parameter value to a pointer to a Matrix, any changes
     * to the Matrix will automatically be reflected in the technique the
     * next time the parameter is applied to the render state.
     *
     * Note that for parameter values to arrays or pointers, the
     * MaterialParameter will keep a long-lived reference to the passed
     * in array/pointer. Therefore, you must ensure that the pointers
     * you pass in are valid for the lifetime of the MaterialParameter
     * object.
     */
    class MaterialParameter
        : public Core::AnimationTarget
        , public std::enable_shared_from_this<MaterialParameter> {
        friend class RenderState;

    public:
        /**
         * Animates the uniform.
         */
        static constexpr int kAnimateUniform = 1;

        /**
         * Constructor.
         *
         * @param key Only MaterialParameter's own factories can make it.
         */
        MaterialParameter(Core::FactoryKey<MaterialParameter> key, const std::string& name) noexcept;

        /**
         * Destructor.
         */
        ~MaterialParameter() override;

        /**
         * Returns the name of this material parameter.
         */
        const std::string& getName() const noexcept {
            return _name;
        }

        /**
         * Returns the texture sampler or nullptr if this MaterialParameter is not a sampler type.
         *
         * @param index Index of the sampler (if the parameter is a sampler array),
         *      or zero if it is a single sampler value.
         *
         * @return The texture sampler or nullptr if this MaterialParameter is not a sampler type.
         */
        [[nodiscard]] Texture::Sampler* getSampler(unsigned int index = 0) const noexcept;

        /**
         * Sets the value of this parameter to a float value.
         */
        void setValue(float value) noexcept;

        /**
         * Sets the value of this parameter to an integer value.
         */
        void setValue(int value) noexcept;

        /**
         * Stores a copy of the specified Vector2 value in this parameter.
         */
        void setValue(const Math::Vector2& value) noexcept;

        /**
         * Stores a copy of the specified Vector3 value in this parameter.
         */
        void setValue(const Math::Vector3& value) noexcept;

        /**
         * Stores a copy of the specified Vector4 value in this parameter.
         */
        void setValue(const Math::Vector4& value) noexcept;

        /**
         * Stores a copy of the specified Matrix value in this parameter.
         */
        void setValue(const Math::Matrix& value) noexcept;

        /**
         * Sets the value of this parameter to the specified texture sampler.
         */
        void setValue(const Texture::SamplerPtr& sampler) noexcept;

        /**
         * Sets the value of this parameter to the specified texture sampler (raw pointer).
         */
        void setValue(const Texture::Sampler* sampler) noexcept;

        /**
         * Loads a texture sampler from the specified path and sets it as the value of this parameter.
         *
         * @param texturePath The path to the texture to set.
         * @param generateMipmaps True to generate a full mipmap chain for the texture, false otherwise.
         *
         * @return The texture sampler that was set for this material parameter.
         */
        Texture::Sampler* setValue(const std::string& texturePath, bool generateMipmaps) noexcept;

        /**
         * Stores a float value in this parameter.
         *
         * @param value The value to set.
         */
        void setFloat(float value) noexcept {
            setValue(value);
        }

        /**
         * Stores an integer value in this parameter.
         *
         * @param value The value to set.
         */
        void setInt(int value) noexcept;

        /**
         * Stores a Vector2 value in this parameter.
         *
         * @param value The value to set.
         */
        void setVector2(const Math::Vector2& value) noexcept {
            setValue(value);
        }

        /**
         * Stores a Vector3 value in this parameter.
         *
         * @param value The value to set.
         */
        void setVector3(const Math::Vector3& value) noexcept {
            setValue(value);
        }

        /**
         * Stores a Vector4 value in this parameter.
         *
         * @param value The value to set.
         */
        void setVector4(const Math::Vector4& value) noexcept {
            setValue(value);
        }

        /**
         * Stores a Matrix value in this parameter.
         *
         * @param value The value to set.
         */
        void setMatrix(const Math::Matrix& value) noexcept {
            setValue(value);
        }

        /**
         * Loads a texture sampler from the specified path and sets it as the value of this parameter.
         *
         * @param texturePath The path to the texture to set.
         * @param generateMipmaps True to generate a full mipmap chain for the texture, false otherwise.
         *
         * @return The texture sampler that was set for this material parameter.
         */
        [[nodiscard]] Texture::Sampler* setSampler(const char* texturePath, bool generateMipmaps) noexcept;

        /**
         * Stores a Sampler value in this parameter.
         *
         * @param value The value to set.
         */
        void setSampler(const Texture::Sampler* value) noexcept;

        /**
         * Stores a Sampler shared_ptr value in this parameter.
         *
         * @param value The value to set.
         */
        void setSampler(const SamplerPtr& value) noexcept {
            setValue(value);
        }

        /**
         * Stores a copy of an array of values in this parameter, for an array uniform:
         * parameter->setValues(std::span(offsets)).
         *
         * @param values The values; a std::array or std::vector converts.
         */
        void setValues(std::span<const float> values) noexcept;
        void setValues(std::span<const int> values) noexcept;
        void setValues(std::span<const Math::Vector2> values) noexcept;
        void setValues(std::span<const Math::Vector3> values) noexcept;
        void setValues(std::span<const Math::Vector4> values) noexcept;
        void setValues(std::span<const Math::Matrix> values) noexcept;
        void setValues(std::span<const Texture::Sampler* const> values) noexcept;

        /**
         * Points this parameter at an array of values without copying them, for arrays that change
         * every frame. The values must stay alive, and in place, for as long as the parameter uses
         * them: until it is destroyed or given another value. When in doubt, use setValues.
         *
         * @param values The values.
         */
        void borrowValues(std::span<const float> values) noexcept;
        void borrowValues(std::span<const int> values) noexcept;
        void borrowValues(std::span<const Math::Vector2> values) noexcept;
        void borrowValues(std::span<const Math::Vector3> values) noexcept;
        void borrowValues(std::span<const Math::Vector4> values) noexcept;
        void borrowValues(std::span<const Math::Matrix> values) noexcept;
        void borrowValues(std::span<const Texture::Sampler* const> values) noexcept;

        /**
         * Binds the return value of a class method to this material parameter.
         *
         * This method enables binding of arbitrary class methods to a material
         * parameter. This is useful when you want to set a material parameter
         * to a variable that is frequently changing (such as a world matrix).
         *
         * By binding a method pointer, the method will be called automatically
         * to retrieve the updated parameter value each time the material is bound
         * for rendering.
         *
         * To bind an array uniform, bind a method that returns a std::span of a supported
         * type, such as std::span<const Vector4> for an array of vectors.
         *
         * @param classInstance The instance of the class containing the member method to bind.
         * @param valueMethod A pointer to the class method to bind (in the format '&class::method').
         */
        template <class ClassType, EffectUniformValue ParameterType>
        void bindValue(ClassType* classInstance, ParameterType (ClassType::*valueMethod)() const) noexcept;

        /**
         * Binds the return value of the supported class method for the given node to this material parameter.
         *
         * @param node The node containing the the member method to bind.
         * @param binding The name of the class method to bind (in the format '&class::method').
         *      Note: this name must be one of the following supported methods:
         *      - "&Node::getBackVector"
         *      - "&Node::getDownVector"
         *      - "&Node::getTranslationWorld"
         *      - "&Node::getTranslationView"
         *      - "&Node::getForwardVector"
         *      - "&Node::getForwardVectorWorld"
         *      - "&Node::getForwardVectorView"
         *      - "&Node::getLeftVector"
         *      - "&Node::getRightVector"
         *      - "&Node::getRightVectorWorld"
         *      - "&Node::getUpVector"
         *      - "&Node::getUpVectorWorld"
         *      - "&Node::getActiveCameraTranslationWorld"
         *      - "&Node::getActiveCameraTranslationView"
         *      - "&Node::getScaleX"
         *      - "&Node::getScaleY"
         *      - "&Node::getScaleZ"
         *      - "&Node::getTranslationX"
         *      - "&Node::getTranslationY"
         *      - "&Node::getTranslationZ"
         */
        void bindValue(Scenes::Node* node, const char* binding) noexcept;

        /**
         * @see AnimationTarget::getAnimationPropertyComponentCount
         */
        [[nodiscard]] unsigned int getAnimationPropertyComponentCount(int propertyId) const noexcept override;

        /**
         * @see AnimationTarget::getAnimationProperty
         */
        void getAnimationPropertyValue(int propertyId, Core::AnimationValue& value) noexcept override;

        /**
         * @see AnimationTarget::setAnimationProperty
         */
        void setAnimationPropertyValue(int propertyId, Core::AnimationValue& value,
                                       float blendWeight = 1.0f) noexcept override;

    private:
        /**
         * Hidden copy assignment operator.
         */
        MaterialParameter& operator=(const MaterialParameter&) = delete;

        /**
         * Creates a parameter for a RenderState.
         *
         * @param name The parameter's name.
         *
         * @return The new parameter.
         */
        [[nodiscard]] static std::shared_ptr<MaterialParameter> create(const std::string& name) noexcept;

        /**
         * Interface implemented by templated method bindings for simple storage and iteration.
         */
        class MethodBinding : public std::enable_shared_from_this<MethodBinding> {
            friend class RenderState;
            friend class MaterialParameter;

        public:
            using Ptr = std::shared_ptr<MethodBinding>;

            /**
             * Calls the bound method and sends its result to the effect's uniform.
             *
             * @param effect The effect whose uniform the parameter sets.
             */
            virtual void setValue(Graphics::Effect* effect) noexcept = 0;

        protected:
            /**
             * Constructor.
             */
            explicit MethodBinding(MaterialParameter* param) noexcept;

            /**
             * Destructor.
             */
            virtual ~MethodBinding() = default;

            /**
             * Hidden copy assignment operator.
             */
            MethodBinding& operator=(const MethodBinding&) = delete;

            MaterialParameter* _parameter{nullptr};
            bool _autoBinding{false};
        };

        /** Shared pointer type for MethodBinding. */
        using MethodBindingPtr = MethodBinding::Ptr;

        /**
         * Defines a method parameter binding for a single value.
         */
        template <class ClassType, class ParameterType>
        class MethodValueBinding : public MethodBinding {
            typedef ParameterType (ClassType::*ValueMethod)() const;

        public:
            /**
             * Binds a parameter to a method of an object.
             *
             * @param param The material parameter.
             * @param instance The object whose method returns the value.
             * @param valueMethod The method that returns the value.
             */
            MethodValueBinding(MaterialParameter* param, ClassType* instance, ValueMethod valueMethod) noexcept;

            /**
             * @see MethodBinding::setValue
             */
            void setValue(Graphics::Effect* effect) noexcept override;

        private:
            ClassType* _instance;
            ValueMethod _valueMethod;
        };

        /**
         * Values stored as an array of T. The parameter either owns a copy of the values or
         * borrows memory that the caller keeps alive for as long as the parameter uses it.
         * Animation writes into either.
         */
        template <typename T>
        struct ArrayValue {
            std::vector<T> owned;
            std::span<T> borrowed;

            /**
             * Returns the values: the borrowed memory if there is any, otherwise the owned copy.
             */
            std::span<T> values() noexcept {
                return borrowed.empty() ? std::span<T>(owned) : borrowed;
            }

            /**
             * Returns the values, for reading.
             */
            [[nodiscard]] std::span<const T> values() const noexcept {
                return borrowed.empty() ? std::span<const T>(owned) : std::span<const T>(borrowed);
            }
        };

        /** Number of floats in one element of a float-based value. */
        enum class FloatShape : unsigned char { FLOAT = 1, VECTOR2 = 2, VECTOR3 = 3, VECTOR4 = 4, MATRIX = 16 };

        /** One or more floats, vectors or matrices. */
        struct FloatValues {
            FloatShape shape{FloatShape::FLOAT};
            ArrayValue<float> data;
        };

        /**
         * A single sampler. `owner` keeps a shared sampler alive; it is empty when the caller
         * passed a sampler that shared_ptr does not manage.
         */
        struct SamplerValue {
            Texture::SamplerPtr owner;
            const Texture::Sampler* sampler{nullptr};
        };

        /** An array of samplers, with owners that keep the shared ones alive. */
        struct SamplerArray {
            std::vector<Texture::SamplerPtr> owners;
            ArrayValue<const Texture::Sampler*> samplers;
        };

        /** The value of the parameter; std::monostate means no value is set. */
        using Value = std::variant<std::monostate, float, int, FloatValues, ArrayValue<int>, SamplerValue, SamplerArray,
                                   MethodBindingPtr>;

        void clearValue() noexcept;

        void setFloatValues(FloatShape shape, const float* values, size_t floatCount, bool copy) noexcept;

        /** Stores integers, copied or borrowed. */
        void setIntValues(std::span<const int> values, bool copy) noexcept;

        void setSamplerValue(const Texture::Sampler* sampler, Texture::SamplerPtr owner) noexcept;

        void setSamplerValues(std::span<const Texture::Sampler* const> samplers, bool copy) noexcept;

        /** Returns the bound method, or nullptr if the value is not bound to a method. */
        MethodBinding* getMethodBinding() const noexcept;

        void bind(Graphics::Effect* effect) noexcept;

        void cloneInto(MaterialParameter* materialParameter) const noexcept;

        enum class LOGGER_DIRTYBITS : std::uint8_t { UNIFORM_NOT_FOUND = 0x01, PARAMETER_VALUE_NOT_SET = 0x02 };
        using enum LOGGER_DIRTYBITS;

        /** The problems already logged, so each is logged once. */
        using LoggedProblems = Core::Flags<LOGGER_DIRTYBITS>;

        [[nodiscard]] friend constexpr LoggedProblems operator|(LOGGER_DIRTYBITS a, LOGGER_DIRTYBITS b) noexcept {
            return LoggedProblems(a) | b;
        }

        Value _value;
        std::string _name{""};
        Graphics::Uniform* _uniform{nullptr};
        std::weak_ptr<Graphics::Effect> _missingFrom;  // The effect found not to have the uniform, if any.
        LoggedProblems _loggerDirtyBits;
    };

    template <class ClassType, EffectUniformValue ParameterType>
    void MaterialParameter::bindValue(ClassType* classInstance,
                                      ParameterType (ClassType::*valueMethod)() const) noexcept {
        _value = MethodBindingPtr(
            std::make_shared<MethodValueBinding<ClassType, ParameterType>>(this, classInstance, valueMethod));
    }

    template <class ClassType, class ParameterType>
    MaterialParameter::MethodValueBinding<ClassType, ParameterType>::MethodValueBinding(
        MaterialParameter* param, ClassType* instance, ValueMethod valueMethod) noexcept
        : MethodBinding(param)
        , _instance(instance)
        , _valueMethod(valueMethod) {}

    template <class ClassType, class ParameterType>
    void MaterialParameter::MethodValueBinding<ClassType, ParameterType>::setValue(Graphics::Effect* effect) noexcept {
        effect->setValue(*_parameter->_uniform, (_instance->*_valueMethod)());
    }
}  // namespace OnePlay::Renderer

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
#include <oneplay/ai/AIMessage.h>

namespace OnePlay::AI {

    //----------------------------------------------------------------------------
    AIMessage::AIMessage(unsigned int id, std::string_view sender, std::string_view receiver,
                         unsigned int parameterCount) noexcept
        : _id(id)
        , _sender(sender)
        , _receiver(receiver)
        , _parameterCount(std::min(parameterCount, kMaxParameters)) {
        assert(parameterCount <= kMaxParameters);
        using Values = ParameterValue;
        static_assert(std::variant_size_v<Values> == static_cast<std::size_t>(STRING) + 1);
        static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(STRING), Values>, Text>);
    }

    //----------------------------------------------------------------------------
    int AIMessage::getInt(unsigned int index) const noexcept {
        assert(index < _parameterCount);
        assert(std::holds_alternative<int>(_parameters[index]));

        return std::get<int>(_parameters[index]);
    }

    //----------------------------------------------------------------------------
    void AIMessage::setInt(unsigned int index, int value) noexcept {
        assert(index < _parameterCount);

        _parameters[index] = value;
    }

    //----------------------------------------------------------------------------
    long AIMessage::getLong(unsigned int index) const noexcept {
        assert(index < _parameterCount);
        assert(std::holds_alternative<long>(_parameters[index]));

        return std::get<long>(_parameters[index]);
    }

    //----------------------------------------------------------------------------
    void AIMessage::setLong(unsigned int index, long value) noexcept {
        assert(index < _parameterCount);

        _parameters[index] = value;
    }

    //----------------------------------------------------------------------------
    float AIMessage::getFloat(unsigned int index) const noexcept {
        assert(index < _parameterCount);
        assert(std::holds_alternative<float>(_parameters[index]));

        return std::get<float>(_parameters[index]);
    }

    //----------------------------------------------------------------------------
    void AIMessage::setFloat(unsigned int index, float value) noexcept {
        assert(index < _parameterCount);

        _parameters[index] = value;
    }

    //----------------------------------------------------------------------------
    double AIMessage::getDouble(unsigned int index) const noexcept {
        assert(index < _parameterCount);
        assert(std::holds_alternative<double>(_parameters[index]));

        return std::get<double>(_parameters[index]);
    }

    //----------------------------------------------------------------------------
    void AIMessage::setDouble(unsigned int index, double value) noexcept {
        assert(index < _parameterCount);

        _parameters[index] = value;
    }

    //----------------------------------------------------------------------------
    bool AIMessage::getBoolean(unsigned int index) const noexcept {
        assert(index < _parameterCount);
        assert(std::holds_alternative<bool>(_parameters[index]));

        return std::get<bool>(_parameters[index]);
    }

    //----------------------------------------------------------------------------
    void AIMessage::setBoolean(unsigned int index, bool value) noexcept {
        assert(index < _parameterCount);

        _parameters[index] = value;
    }

    //----------------------------------------------------------------------------
    std::string_view AIMessage::getString(unsigned int index) const noexcept {
        assert(index < _parameterCount);
        assert(std::holds_alternative<Text>(_parameters[index]));

        return std::get<Text>(_parameters[index]).view();
    }

    //----------------------------------------------------------------------------
    void AIMessage::setString(unsigned int index, std::string_view value) noexcept {
        assert(index < _parameterCount);

        _parameters[index] = Text(value);
    }

    //----------------------------------------------------------------------------
    AIMessage::ParameterType AIMessage::getParameterType(unsigned int index) const noexcept {
        assert(index < _parameterCount);

        // The variant's alternatives are in ParameterType's order (see the constructor).
        return static_cast<ParameterType>(_parameters[index].index());
    }

}  // namespace OnePlay::AI

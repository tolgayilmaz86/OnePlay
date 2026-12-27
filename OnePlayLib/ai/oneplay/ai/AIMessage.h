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
#include <oneplay/core/InlineString.h>

#include <array>
#include <cstdint>
#include <string_view>
#include <variant>

namespace OnePlay::AI {

    /**
     * A message passed through the AI system: an id, a sender, a receiver, and up to
     * kMaxParameters parameters.
     *
     * A message is a value that holds everything inline, so making, copying and queuing one never
     * allocates. Agent ids and string parameters longer than kMaxTextLength characters are cut off.
     *
     * @code
     *   AIMessage message(kAlarm, "guard", "");  // an empty receiver broadcasts
     *   message.setFloat(0, distance);
     *   aiController->sendMessage(message, 500.0f);
     * @endcode
     */
    class AIMessage {
        friend class AIAgent;
        friend class AIController;
        friend class AIStateMachine;

    public:
        /** The most parameters a message holds. */
        static constexpr unsigned int kMaxParameters = 4;

        /** The most characters of an agent id or a string parameter. */
        static constexpr std::size_t kMaxTextLength = 31;

        /** An agent id or a string parameter. */
        using Text = Core::InlineString<kMaxTextLength>;

        /**
         * Enumeration of supported AIMessage parameter types.
         */
        enum class ParameterType : std::uint8_t { UNDEFINED, INTEGER, LONG, FLOAT, DOUBLE, BOOLEAN, STRING };
        using enum ParameterType;

        /**
         * Makes a message, which AIController::sendMessage then routes to its receiver(s).
         *
         * @param id The message ID.
         * @param sender AIAgent sender ID (can be empty for an anonymous message).
         * @param receiver AIAgent receiver ID (can be empty for a broadcast message).
         * @param parameterCount Number of parameters for this message, at most kMaxParameters.
         */
        AIMessage(unsigned int id, std::string_view sender, std::string_view receiver,
                  unsigned int parameterCount = 0) noexcept;

        /**
         * Returns the message ID.
         *
         * @return The message ID.
         */
        [[nodiscard]] unsigned int getId() const noexcept {
            return _id;
        }

        /**
         * Returns the sender for the message.
         *
         * @return The ID of the sending AIAgent.
         */
        [[nodiscard]] std::string_view getSender() const noexcept {
            return _sender;
        }

        /**
         * Returns the receiver for the message.
         *
         * @return The ID of the receiving AIAgent; empty for a broadcast.
         */
        [[nodiscard]] std::string_view getReceiver() const noexcept {
            return _receiver;
        }

        /**
         * Returns an integer parameter.
         *
         * @param index Index of the parameter to get.
         *
         * @return The parameter value.
         */
        [[nodiscard]] int getInt(unsigned int index) const noexcept;

        /**
         * Sets an integer parameter.
         *
         * @param index The index of the parameter to set.
         * @param value The parameter value.
         */
        void setInt(unsigned int index, int value) noexcept;

        /**
         * Returns a long integer parameter.
         *
         * @param index Index of the parameter to get.
         *
         * @return The parameter value.
         */
        [[nodiscard]] long getLong(unsigned int index) const noexcept;

        /**
         * Sets a long integer parameter.
         *
         * @param index The index of the parameter to set.
         * @param value The parameter value.
         */
        void setLong(unsigned int index, long value) noexcept;

        /**
         * Returns a float parameter.
         *
         * @param index Index of the parameter to get.
         *
         * @return The parameter value.
         */
        [[nodiscard]] float getFloat(unsigned int index) const noexcept;

        /**
         * Sets a float parameter.
         *
         * @param index The index of the parameter to set.
         * @param value The parameter value.
         */
        void setFloat(unsigned int index, float value) noexcept;

        /**
         * Returns a double parameter.
         *
         * @param index Index of the parameter to get.
         *
         * @return The parameter value.
         */
        [[nodiscard]] double getDouble(unsigned int index) const noexcept;

        /**
         * Sets a double parameter.
         *
         * @param index The index of the parameter to set.
         * @param value The parameter value.
         */
        void setDouble(unsigned int index, double value) noexcept;

        /**
         * Returns a boolean parameter.
         *
         * @param index Index of the parameter to get.
         *
         * @return The parameter value.
         */
        [[nodiscard]] bool getBoolean(unsigned int index) const noexcept;

        /**
         * Sets a boolean parameter.
         *
         * @param index The index of the parameter to set.
         * @param value The parameter value.
         */
        void setBoolean(unsigned int index, bool value) noexcept;

        /**
         * Returns a string parameter.
         *
         * @param index Index of the parameter to get.
         *
         * @return The parameter value; it lives as long as the message.
         */
        [[nodiscard]] std::string_view getString(unsigned int index) const noexcept;

        /**
         * Sets a string parameter, cut off after kMaxTextLength characters.
         *
         * @param index The index of the parameter to set.
         * @param value The parameter value.
         */
        void setString(unsigned int index, std::string_view value) noexcept;

        /**
         * Returns the number of parameters for this message.
         *
         * @return The number of message parameters.
         */
        [[nodiscard]] unsigned int getParameterCount() const noexcept {
            return _parameterCount;
        }

        /**
         * Returns the type of the specified parameter.
         *
         * @param index Index of the parameter to query.
         *
         * @return The parameter type, or UNDEFINED if it was not set.
         */
        [[nodiscard]] ParameterType getParameterType(unsigned int index) const noexcept;

    private:
        /**
         * Defines the type of message.
         */
        enum class MessageType : std::uint8_t { MESSAGE_TYPE_STATE_CHANGE, MESSAGE_TYPE_CUSTOM };
        using enum MessageType;

        /** The value of a parameter; the alternatives are in ParameterType's order. */
        using ParameterValue = std::variant<std::monostate, int, long, float, double, bool, Text>;

        /**
         * Returns the delivery time for the message.
         *
         * @return The delivery time for the message, or zero if the message is not currently scheduled
         * to be delivered.
         */
        [[nodiscard]] double getDeliveryTime() const noexcept {
            return _deliveryTime;
        }

        unsigned int _id{0};
        Text _sender;
        Text _receiver;
        double _deliveryTime{0.0};
        std::array<ParameterValue, kMaxParameters> _parameters{};
        unsigned int _parameterCount{0};
        MessageType _messageType{MESSAGE_TYPE_CUSTOM};
    };

}  // namespace OnePlay::AI

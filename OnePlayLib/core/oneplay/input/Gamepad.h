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
#include <oneplay/core/TypeId.h>
#include <oneplay/math/Vector2.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Input {

    /**
     * Defines a gamepad: its buttons, joysticks and analog triggers.
     *
     * A gamepad is physical or virtual. The gamepads module finds physical gamepads and reports
     * their state every frame. A virtual gamepad is drawn on the screen: the UI module builds one
     * from each form that game.config.yaml lists in a "gamepads" namespace.
     */
    class Gamepad {
        friend class Framework::Game;

    public:
        /**
         *  Gamepad events.
         */
        enum class GamepadEvent : uint8_t { CONNECTED_EVENT, DISCONNECTED_EVENT };
        using enum GamepadEvent;

        /**
         * Gamepad buttons.
         */
        enum class ButtonMapping : uint8_t {
            BUTTON_A,
            BUTTON_B,
            BUTTON_X,
            BUTTON_Y,
            BUTTON_L1,
            BUTTON_L2,
            BUTTON_L3,
            BUTTON_R1,
            BUTTON_R2,
            BUTTON_R3,
            BUTTON_UP,
            BUTTON_DOWN,
            BUTTON_LEFT,
            BUTTON_RIGHT,
            BUTTON_MENU1,
            BUTTON_MENU2,
            BUTTON_MENU3
        };
        using enum ButtonMapping;

        /**
         * The on-screen controls of a virtual gamepad. The gamepad reads its buttons and joysticks
         * from them. Virtual gamepads have no triggers.
         */
        class VirtualControls {
        public:
            /**
             * Destroys the controls.
             */
            virtual ~VirtualControls() = default;

            /** Identifies the implementation, so its module can get it back from a gamepad. */
            [[nodiscard]] virtual Core::TypeId getTypeId() const noexcept = 0;

            /** The number of buttons. */
            [[nodiscard]] virtual unsigned int getButtonCount() const noexcept = 0;

            /** The number of joysticks. */
            [[nodiscard]] virtual unsigned int getJoystickCount() const noexcept = 0;

            /** Whether the given button is pressed. */
            [[nodiscard]] virtual bool isButtonDown(ButtonMapping button) const noexcept = 0;

            /** The given joystick's x-axis and y-axis values. */
            [[nodiscard]] virtual Math::Vector2 getJoystickValue(unsigned int joystickId) const noexcept = 0;

            /** Draws the controls, if they are enabled. */
            virtual void draw() noexcept = 0;
        };

        /**
         * Gets the number of buttons on this gamepad.
         *
         * @return The number of buttons on this gamepad.
         */
        [[nodiscard]] unsigned int getButtonCount() const noexcept {
            return _buttonCount;
        }

        /**
         * Gets whether the given button is currently pressed down.
         *
         * @param button The enum of the button on the gamepad to get the state for.
         * @return Whether the button is currently pressed or not.
         */
        [[nodiscard]] bool isButtonDown(ButtonMapping button) const noexcept;

        /**
         * Gets the number of joysticks on the gamepad.
         *
         * @return the number of joysticks on the gamepad.
         */
        [[nodiscard]] unsigned int getJoystickCount() const noexcept {
            return _joystickCount;
        }

        /**
         * Returns whether this gamepad has at least one joystick.
         *
         * @return true if this gamepad has at least one joystick; false otherwise.
         */
        [[nodiscard]] bool hasJoystick() const noexcept {
            return 0 < _joystickCount;
        }

        /**
         * Returns the specified joystick's value as a Vector2.
         *
         * @param joystickId The index of the joystick to get the value for.
         * @param outValues The current x-axis and y-axis values of the joystick.
         */
        void getJoystickValues(unsigned int joystickId, Math::Vector2* outValues) const noexcept;

        /**
         * Returns the number of analog triggers (as opposed to digital shoulder buttons)
         * on this gamepad.
         *
         * @return The number of analog triggers on this gamepad.
         */
        [[nodiscard]] unsigned int getTriggerCount() const noexcept {
            return _triggerCount;
        }

        /**
         * Returns the value of an analog trigger on this gamepad.  This value will be a
         * number between 0 and 1, where 0 means the trigger is in its resting (unpressed)
         * state and 1 means the trigger has been completely pressed down.
         *
         * @param triggerId The trigger to query.
         * @return The value of the given trigger.
         */
        [[nodiscard]] float getTriggerValue(unsigned int triggerId) const noexcept;

        /**
         * Get this gamepad's device/product name.
         *
         * @return This gamepad's device/product name.
         */
        [[nodiscard]] const std::string& getName() const noexcept {
            return _name;
        }

        /**
         * Gets the handle the platform gave this gamepad. Virtual gamepads have INT_MAX.
         */
        [[nodiscard]] GamepadHandle getHandle() const noexcept {
            return _handle;
        }

        /**
         * Returns whether the gamepad is drawn on the screen.
         *
         * @return true for a virtual gamepad; false for a physical one.
         */
        [[nodiscard]] bool isVirtual() const noexcept {
            return _virtualControls != nullptr;
        }

        /**
         * Gets the on-screen controls of a virtual gamepad.
         *
         * @return The controls; nullptr for a physical gamepad.
         */
        [[nodiscard]] VirtualControls* getVirtualControls() const noexcept {
            return _virtualControls.get();
        }

        /**
         * Draws the gamepad if it is virtual and its controls are enabled.
         */
        void draw() noexcept;

        /**
         * Sets the pressed buttons: bit n is ButtonMapping n. The gamepads module calls it.
         *
         * @param buttons The pressed buttons.
         */
        void setButtons(unsigned int buttons) noexcept;

        /**
         * @brief Sets the X and Y values for a joystick at the specified index.
         * @param index The index of the joystick to set.
         * @param x The X-axis value to assign to the joystick.
         * @param y The Y-axis value to assign to the joystick.
         */
        void setJoystickValue(unsigned int index, float x, float y) noexcept;

        /**
         * @brief Sets the value of a trigger at the specified index.
         * @param index The index of the trigger to set.
         * @param value The value to assign to the trigger, typically between 0 and 1.
         */
        void setTriggerValue(unsigned int index, float value) noexcept;

        /**
         * Adds a physical gamepad and tells the game it is connected.
         *
         * @param handle The handle the platform gave the gamepad.
         * @param buttonCount the number of buttons on the gamepad.
         * @param joystickCount the number of joysticks on the gamepad.
         * @param triggerCount the number of triggers on the gamepad.
         * @param name The product/device name.
         * @return The new gamepad.
         */
        static Gamepad* add(GamepadHandle handle, unsigned int buttonCount, unsigned int joystickCount,
                            unsigned int triggerCount, const std::string& name) noexcept;

        /**
         * Adds a virtual gamepad and tells the game it is connected.
         *
         * @param controls The on-screen controls the gamepad reads.
         * @return The new gamepad.
         */
        static Gamepad* add(std::unique_ptr<VirtualControls> controls) noexcept;

        /**
         * @brief Tells the game a gamepad is disconnected, and deletes it.
         * @param handle The handle identifying the gamepad to remove.
         */
        static void remove(GamepadHandle handle) noexcept;

        /**
         * @brief Tells the game a gamepad is disconnected, and deletes it.
         * @param gamepad A pointer to the Gamepad instance to remove.
         */
        static void remove(Gamepad* gamepad) noexcept;

        /**
         * @brief Returns the number of connected gamepads.
         * @return The number of gamepads currently connected as an unsigned integer.
         */
        [[nodiscard]] static unsigned int getGamepadCount() noexcept;

        /**
         * @brief Retrieves a pointer to a gamepad at the specified index, optionally preferring physical devices.
         * @param index The zero-based index of the gamepad to retrieve.
         * @param preferPhysical If true, prefers physical gamepads over virtual ones.
         * @return A pointer to the Gamepad at the given index, or nullptr if no gamepad is available.
         */
        [[nodiscard]] static Gamepad* getGamepad(unsigned int index, bool preferPhysical) noexcept;

        /**
         * @brief Retrieves a pointer to a gamepad using its handle.
         * @param handle The handle identifying the gamepad to retrieve.
         * @return A pointer to the Gamepad with the specified handle, or nullptr if not found.
         */
        [[nodiscard]] static Gamepad* getGamepad(GamepadHandle handle) noexcept;

        /**
         * @brief Retrieves the ButtonMapping value corresponding to the given string.
         * @param string The string representation of a button mapping.
         * @return The ButtonMapping value that matches the input string, or no value if the
         * string names no button.
         */
        [[nodiscard]] static std::optional<ButtonMapping> getButtonMappingFromString(std::string_view string) noexcept;

        /**
         * Constructs a virtual gamepad.
         *
         * @param key Only Gamepad's own factories can make it.
         */
        Gamepad(Core::FactoryKey<Gamepad> key, std::unique_ptr<VirtualControls> controls) noexcept;

        /**
         * Constructs a physical gamepad.
         *
         * @param key Only Gamepad's own factories can make it.
         */
        Gamepad(Core::FactoryKey<Gamepad> key, GamepadHandle handle, unsigned int buttonCount,
                unsigned int joystickCount, unsigned int triggerCount, const std::string& name) noexcept;

        /**
         * Destructor. Only the gamepad list destroys gamepads, when they disconnect or the game ends.
         */
        ~Gamepad() = default;

    private:
        Gamepad(const Gamepad& copy) = delete;
        Gamepad& operator=(const Gamepad&) = delete;

        /** Deletes every gamepad, without telling the game. Game::shutdown calls it. */
        static void removeAllInternal() noexcept;

        GamepadHandle _handle;
        unsigned int _buttonCount{0};
        unsigned int _joystickCount{0};
        unsigned int _triggerCount{0};
        std::string _name{};
        std::unique_ptr<VirtualControls> _virtualControls;
        unsigned int _buttons{0};
        Math::Vector2 _joysticks[2];
        float _triggers[2]{0.0f, 0.0f};
    };

}  // namespace OnePlay::Input

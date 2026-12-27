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
#include <oneplay/gamepads/GamepadController.h>
#include <oneplay/input/Gamepad.h>

#include <windows.h>
#include <XInput.h>

using namespace OnePlay::Input;

namespace {

    constexpr unsigned int kXInputButtonCount = 14;
    constexpr unsigned int kXInputJoystickCount = 2;
    constexpr unsigned int kXInputTriggerCount = 2;

    /** Whether each XInput user slot has a gamepad, as the last poll found it. */
    bool g_connectedXInput[XUSER_MAX_COUNT]{};

    //----------------------------------------------------------------------------
    /**
     * @brief Normalize a raw joystick X-axis integer into a floating-point value, applying a dead zone.
     * @param axisValue Raw integer joystick axis reading (typically in the range -32768 to 32767).
     * @param deadZone Dead-zone threshold; absolute axis values smaller than this are treated as zero.
     * @return A float in the range [-1.0, 1.0] representing the normalized axis value (0.0 if inside
     * the dead zone). Negative values indicate one direction, positive the other.
     */
    float normalizeXInputJoystickAxis(int axisValue, int deadZone) noexcept {
        const int absAxisValue = std::abs(axisValue);

        if (absAxisValue < deadZone) {
            return 0.0f;
        }

        // Determine the sign and max value
        const int sign = (axisValue < 0) ? -1 : 1;
        const int maxVal = (axisValue < 0) ? 32768 : 32767;

        return sign * (absAxisValue - deadZone) / static_cast<float>(maxVal - deadZone);
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Normalizes a trigger value with dead zone applied.
     * @param triggerValue Raw trigger value (0-255).
     * @return Normalized trigger value (0.0-1.0).
     */
    float normalizeXInputTrigger(BYTE triggerValue) noexcept {
        if (triggerValue < XINPUT_GAMEPAD_TRIGGER_THRESHOLD) {
            return 0.0f;
        }

        return static_cast<float>(triggerValue) / 255.0f;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Maps XInput button bits to Gamepad button flags.
     * @param buttons Raw XInput button state (WORD).
     * @return Mapped button flags compatible with Gamepad::ButtonMappings.
     */
    unsigned int mapXInputButtons(WORD buttons) noexcept {
        // The engine button for each XInput button bit; kUnused for the bits XInput leaves unused.
        constexpr int kUnused = -1;
        static constexpr int xInputMapping[16] = {
            OnePlay::toUnderlying(Gamepad::BUTTON_UP),     // 0x0001
            OnePlay::toUnderlying(Gamepad::BUTTON_DOWN),   // 0x0002
            OnePlay::toUnderlying(Gamepad::BUTTON_LEFT),   // 0x0004
            OnePlay::toUnderlying(Gamepad::BUTTON_RIGHT),  // 0x0008
            OnePlay::toUnderlying(Gamepad::BUTTON_MENU2),  // 0x0010
            OnePlay::toUnderlying(Gamepad::BUTTON_MENU1),  // 0x0020
            OnePlay::toUnderlying(Gamepad::BUTTON_L3),     // 0x0040
            OnePlay::toUnderlying(Gamepad::BUTTON_R3),     // 0x0080
            OnePlay::toUnderlying(Gamepad::BUTTON_L1),     // 0x0100
            OnePlay::toUnderlying(Gamepad::BUTTON_R1),     // 0x0200
            kUnused,                                       // 0x0400
            kUnused,                                       // 0x0800
            OnePlay::toUnderlying(Gamepad::BUTTON_A),      // 0x1000
            OnePlay::toUnderlying(Gamepad::BUTTON_B),      // 0x2000
            OnePlay::toUnderlying(Gamepad::BUTTON_X),      // 0x4000
            OnePlay::toUnderlying(Gamepad::BUTTON_Y)       // 0x8000
        };

        unsigned int mappedButtons = 0;
        for (unsigned int bit = 0; bit < 16; ++bit) {
            if ((buttons & (1 << bit)) && xInputMapping[bit] != kUnused) {
                mappedButtons |= (1u << xInputMapping[bit]);
            }
        }

        return mappedButtons;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Copies an XInput state into a gamepad: buttons, joysticks and triggers.
     */
    void readState(Gamepad& gamepad, const XINPUT_STATE& state) noexcept {
        gamepad.setButtons(mapXInputButtons(state.Gamepad.wButtons));

        gamepad.setJoystickValue(
            0, normalizeXInputJoystickAxis(state.Gamepad.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE),
            normalizeXInputJoystickAxis(state.Gamepad.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE));
        gamepad.setJoystickValue(
            1, normalizeXInputJoystickAxis(state.Gamepad.sThumbRX, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE),
            normalizeXInputJoystickAxis(state.Gamepad.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE));

        gamepad.setTriggerValue(0, normalizeXInputTrigger(state.Gamepad.bLeftTrigger));
        gamepad.setTriggerValue(1, normalizeXInputTrigger(state.Gamepad.bRightTrigger));
    }

}  // namespace

namespace OnePlay::Gamepads {

    //----------------------------------------------------------------------------
    void GamepadController::initialize() noexcept {
        update(0.0f);
    }

    //----------------------------------------------------------------------------
    void GamepadController::finalize() noexcept {
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (g_connectedXInput[i])
                Gamepad::remove(static_cast<GamepadHandle>(i));
            g_connectedXInput[i] = false;
        }
    }

    //----------------------------------------------------------------------------
    void GamepadController::update(float elapsedTime) noexcept {
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            XINPUT_STATE state{};
            const bool connected = XInputGetState(i, &state) == ERROR_SUCCESS;

            if (connected && !g_connectedXInput[i]) {
                std::ignore = Gamepad::add(static_cast<GamepadHandle>(i), kXInputButtonCount, kXInputJoystickCount,
                                           kXInputTriggerCount, "Microsoft XBox360 Controller");
            } else if (!connected && g_connectedXInput[i]) {
                Gamepad::remove(static_cast<GamepadHandle>(i));
            }
            g_connectedXInput[i] = connected;

            if (connected) {
                if (Gamepad* gamepad = Gamepad::getGamepad(static_cast<GamepadHandle>(i)))
                    readState(*gamepad, state);
            }
        }
    }

}  // namespace OnePlay::Gamepads

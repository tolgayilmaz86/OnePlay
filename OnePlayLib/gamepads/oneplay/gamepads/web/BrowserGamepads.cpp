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

#include <emscripten/html5.h>

using namespace OnePlay::Input;

namespace {

    // Gamepads report the same layout as the XInput controllers on Windows.
    constexpr unsigned int kGamepadButtonCount = 14;
    constexpr unsigned int kGamepadJoystickCount = 2;
    constexpr unsigned int kGamepadTriggerCount = 2;
    constexpr int kMaxGamepads = 4;

    // Dead zones, as fractions of the full axis range. They match XInput's defaults.
    constexpr double kLeftStickDeadZone = 7849.0 / 32767.0;
    constexpr double kRightStickDeadZone = 8689.0 / 32767.0;
    constexpr double kTriggerThreshold = 30.0 / 255.0;

    // The browser's "standard" gamepad layout: button indexes.
    enum StandardButton {
        kButtonA = 0,
        kButtonB = 1,
        kButtonX = 2,
        kButtonY = 3,
        kButtonLeftShoulder = 4,
        kButtonRightShoulder = 5,
        kButtonLeftTrigger = 6,
        kButtonRightTrigger = 7,
        kButtonBack = 8,
        kButtonStart = 9,
        kButtonLeftStick = 10,
        kButtonRightStick = 11,
        kButtonUp = 12,
        kButtonDown = 13,
        kButtonLeft = 14,
        kButtonRight = 15,
    };

    std::array<bool, kMaxGamepads> g_gamepadConnected{};

    //----------------------------------------------------------------------------
    /** Normalizes a stick axis (-1..1) with a dead zone. */
    float normalizeStickAxis(double value, double deadZone) noexcept {
        const double magnitude = std::fabs(value);
        if (magnitude < deadZone)
            return 0.0f;
        return static_cast<float>(std::copysign((magnitude - deadZone) / (1.0 - deadZone), value));
    }

    //----------------------------------------------------------------------------
    /** Copies the browser's gamepad state into an engine gamepad: buttons, joysticks and triggers. */
    void readState(Gamepad& gamepad, const EmscriptenGamepadEvent& state) noexcept {
        struct ButtonMapping {
            int browser;
            Gamepad::ButtonMapping engine;
        };

        static constexpr ButtonMapping kButtons[] = {
            {kButtonUp, Gamepad::BUTTON_UP},
            {kButtonDown, Gamepad::BUTTON_DOWN},
            {kButtonLeft, Gamepad::BUTTON_LEFT},
            {kButtonRight, Gamepad::BUTTON_RIGHT},
            {kButtonStart, Gamepad::BUTTON_MENU2},
            {kButtonBack, Gamepad::BUTTON_MENU1},
            {kButtonLeftStick, Gamepad::BUTTON_L3},
            {kButtonRightStick, Gamepad::BUTTON_R3},
            {kButtonLeftShoulder, Gamepad::BUTTON_L1},
            {kButtonRightShoulder, Gamepad::BUTTON_R1},
            {kButtonA, Gamepad::BUTTON_A},
            {kButtonB, Gamepad::BUTTON_B},
            {kButtonX, Gamepad::BUTTON_X},
            {kButtonY, Gamepad::BUTTON_Y},
        };

        unsigned int buttons = 0;
        for (const auto& mapping : kButtons)
            if (mapping.browser < state.numButtons && state.digitalButton[mapping.browser])
                buttons |= 1u << OnePlay::toUnderlying(mapping.engine);
        gamepad.setButtons(buttons);

        // The browser's Y axes point down; the engine's, like XInput's, point up.
        if (state.numAxes >= 2)
            gamepad.setJoystickValue(0, normalizeStickAxis(state.axis[0], kLeftStickDeadZone),
                                     -normalizeStickAxis(state.axis[1], kLeftStickDeadZone));
        if (state.numAxes >= 4)
            gamepad.setJoystickValue(1, normalizeStickAxis(state.axis[2], kRightStickDeadZone),
                                     -normalizeStickAxis(state.axis[3], kRightStickDeadZone));

        // The standard layout reports the triggers as analog buttons.
        auto trigger = [&state](int index) {
            const double value = index < state.numButtons ? state.analogButton[index] : 0.0;
            return static_cast<float>(value < kTriggerThreshold ? 0.0 : value);
        };
        gamepad.setTriggerValue(0, trigger(kButtonLeftTrigger));
        gamepad.setTriggerValue(1, trigger(kButtonRightTrigger));
    }

}  // namespace

namespace OnePlay::Gamepads {

    //----------------------------------------------------------------------------
    void GamepadController::initialize() noexcept {
        update(0.0f);
    }

    //----------------------------------------------------------------------------
    void GamepadController::finalize() noexcept {
        for (int i = 0; i < kMaxGamepads; ++i) {
            if (g_gamepadConnected[i])
                Gamepad::remove(static_cast<GamepadHandle>(i));
            g_gamepadConnected[i] = false;
        }
    }

    //----------------------------------------------------------------------------
    void GamepadController::update(float elapsedTime) noexcept {
        // The browser reports gamepads only when asked: take this frame's sample first.
        if (emscripten_sample_gamepad_data() != EMSCRIPTEN_RESULT_SUCCESS)
            return;

        const int count = std::min(emscripten_get_num_gamepads(), kMaxGamepads);
        for (int i = 0; i < kMaxGamepads; ++i) {
            EmscriptenGamepadEvent state;
            const bool connected =
                i < count && emscripten_get_gamepad_status(i, &state) == EMSCRIPTEN_RESULT_SUCCESS && state.connected;
            if (connected && !g_gamepadConnected[i]) {
                std::ignore = Gamepad::add(static_cast<GamepadHandle>(i), kGamepadButtonCount, kGamepadJoystickCount,
                                           kGamepadTriggerCount, state.id);
            } else if (!connected && g_gamepadConnected[i]) {
                Gamepad::remove(static_cast<GamepadHandle>(i));
            }
            g_gamepadConnected[i] = connected;

            if (connected) {
                if (Gamepad* gamepad = Gamepad::getGamepad(static_cast<GamepadHandle>(i)))
                    readState(*gamepad, state);
            }
        }
    }

}  // namespace OnePlay::Gamepads

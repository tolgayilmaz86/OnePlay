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

#include <SDL3/SDL.h>

namespace {
    LOG_DECLARE_MODULE(SdlGamepads);
}

using namespace OnePlay::Input;

namespace {

    // Gamepads report the same layout as the XInput controllers on Windows.
    constexpr unsigned int kGamepadButtonCount = 14;
    constexpr unsigned int kGamepadJoystickCount = 2;
    constexpr unsigned int kGamepadTriggerCount = 2;

    // Dead zones, as fractions of the full axis range. They match XInput's defaults
    // (7849 and 8689 of 32767 for the sticks, 30 of 255 for the triggers).
    constexpr float kLeftStickDeadZone = 7849.0f / 32767.0f;
    constexpr float kRightStickDeadZone = 8689.0f / 32767.0f;
    constexpr float kTriggerThreshold = 30.0f / 255.0f;

    /** A gamepad this module has opened. */
    struct OpenedGamepad {
        SDL_JoystickID id;
        SDL_Gamepad* pad;
    };

    std::vector<OpenedGamepad> g_opened;

    //----------------------------------------------------------------------------
    /** Normalizes a stick axis to -1..1, with a dead zone. */
    float normalizeStickAxis(Sint16 value, float deadZone) noexcept {
        const float normalized = value < 0 ? value / 32768.0f : value / 32767.0f;
        const float magnitude = std::fabs(normalized);
        if (magnitude < deadZone)
            return 0.0f;
        return std::copysign((magnitude - deadZone) / (1.0f - deadZone), normalized);
    }

    //----------------------------------------------------------------------------
    /** Normalizes a trigger axis to 0..1, with a threshold. */
    float normalizeTrigger(Sint16 value) noexcept {
        const float normalized = std::max(0.0f, value / 32767.0f);
        return normalized < kTriggerThreshold ? 0.0f : normalized;
    }

    //----------------------------------------------------------------------------
    /** Copies an SDL gamepad's state into an engine gamepad: buttons, joysticks and triggers. */
    void readState(Gamepad& gamepad, SDL_Gamepad* pad) noexcept {
        // SDL uses the Xbox layout names: SOUTH is A, EAST is B, WEST is X, NORTH is Y.
        struct ButtonMapping {
            SDL_GamepadButton sdl;
            Gamepad::ButtonMapping engine;
        };

        static constexpr ButtonMapping kButtons[] = {
            {SDL_GAMEPAD_BUTTON_DPAD_UP, Gamepad::BUTTON_UP},
            {SDL_GAMEPAD_BUTTON_DPAD_DOWN, Gamepad::BUTTON_DOWN},
            {SDL_GAMEPAD_BUTTON_DPAD_LEFT, Gamepad::BUTTON_LEFT},
            {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, Gamepad::BUTTON_RIGHT},
            {SDL_GAMEPAD_BUTTON_START, Gamepad::BUTTON_MENU2},
            {SDL_GAMEPAD_BUTTON_BACK, Gamepad::BUTTON_MENU1},
            {SDL_GAMEPAD_BUTTON_LEFT_STICK, Gamepad::BUTTON_L3},
            {SDL_GAMEPAD_BUTTON_RIGHT_STICK, Gamepad::BUTTON_R3},
            {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, Gamepad::BUTTON_L1},
            {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, Gamepad::BUTTON_R1},
            {SDL_GAMEPAD_BUTTON_SOUTH, Gamepad::BUTTON_A},
            {SDL_GAMEPAD_BUTTON_EAST, Gamepad::BUTTON_B},
            {SDL_GAMEPAD_BUTTON_WEST, Gamepad::BUTTON_X},
            {SDL_GAMEPAD_BUTTON_NORTH, Gamepad::BUTTON_Y},
        };

        unsigned int buttons = 0;
        for (const auto& mapping : kButtons)
            if (SDL_GetGamepadButton(pad, mapping.sdl))
                buttons |= 1u << OnePlay::toUnderlying(mapping.engine);
        gamepad.setButtons(buttons);

        // SDL's Y axes point down; the engine's, like XInput's, point up.
        gamepad.setJoystickValue(
            0, normalizeStickAxis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), kLeftStickDeadZone),
            -normalizeStickAxis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY), kLeftStickDeadZone));
        gamepad.setJoystickValue(
            1, normalizeStickAxis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX), kRightStickDeadZone),
            -normalizeStickAxis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY), kRightStickDeadZone));

        gamepad.setTriggerValue(0, normalizeTrigger(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)));
        gamepad.setTriggerValue(1, normalizeTrigger(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)));
    }

}  // namespace

namespace OnePlay::Gamepads {

    //----------------------------------------------------------------------------
    void GamepadController::initialize() noexcept {
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            Log::Warning("Gamepads are unavailable: {}", SDL_GetError());
            return;
        }
        update(0.0f);
    }

    //----------------------------------------------------------------------------
    void GamepadController::finalize() noexcept {
        if (!SDL_WasInit(SDL_INIT_GAMEPAD))
            return;

        for (const OpenedGamepad& opened : g_opened) {
            Gamepad::remove(static_cast<GamepadHandle>(opened.id));
            SDL_CloseGamepad(opened.pad);
        }
        g_opened.clear();
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }

    //----------------------------------------------------------------------------
    void GamepadController::update(float elapsedTime) noexcept {
        if (!SDL_WasInit(SDL_INIT_GAMEPAD))
            return;

        // The platform's event loop pumps SDL's events, which keeps SDL's gamepad list and state
        // current.
        int count = 0;
        SDL_JoystickID* ids = SDL_GetGamepads(&count);
        const std::span<const SDL_JoystickID> connected(ids, ids ? static_cast<size_t>(count) : 0);

        // Remove the gamepads that went away.
        std::erase_if(g_opened, [&](const OpenedGamepad& opened) {
            if (std::ranges::find(connected, opened.id) != connected.end())
                return false;
            Gamepad::remove(static_cast<GamepadHandle>(opened.id));
            SDL_CloseGamepad(opened.pad);
            return true;
        });

        // Add the new ones.
        for (const SDL_JoystickID id : connected) {
            if (std::ranges::find(g_opened, id, &OpenedGamepad::id) != g_opened.end())
                continue;

            if (SDL_Gamepad* pad = SDL_OpenGamepad(id)) {
                g_opened.push_back({id, pad});
                const char* name = SDL_GetGamepadName(pad);
                std::ignore = Gamepad::add(static_cast<GamepadHandle>(id), kGamepadButtonCount, kGamepadJoystickCount,
                                           kGamepadTriggerCount, name ? name : "Gamepad");
            }
        }
        SDL_free(ids);

        for (const OpenedGamepad& opened : g_opened) {
            if (Gamepad* gamepad = Gamepad::getGamepad(static_cast<GamepadHandle>(opened.id)))
                readState(*gamepad, opened.pad);
        }
    }

}  // namespace OnePlay::Gamepads

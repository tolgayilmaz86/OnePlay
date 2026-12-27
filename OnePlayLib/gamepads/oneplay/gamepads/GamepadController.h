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
#include <oneplay/framework/Module.h>

namespace OnePlay::Gamepads {

    /**
     * Finds the physical gamepads and reads their state. Each platform folder implements it:
     * windows/ with XInput, posix/ with SDL, web/ with the browser's Gamepad API.
     *
     * It adds each gamepad it finds with Input::Gamepad::add and removes it when it goes away.
     * Every frame, before the game's update, it sets each gamepad's buttons, joysticks and
     * triggers. Games read them from Input::Gamepad.
     */
    class GamepadController final : public Framework::Module {
    public:
        /**
         * Constructs the controller. GamepadsModule's registerModule adds it to the game.
         */
        GamepadController() noexcept : Module(Core::typeId<GamepadController>()) {}

        /**
         * Destroys the controller.
         */
        ~GamepadController() override = default;

        /** Adds the gamepads that are already connected. */
        void initialize() noexcept override;

        /** Removes the physical gamepads. */
        void finalize() noexcept override;

        /** Adds and removes gamepads as they connect and disconnect, and reads their state. */
        void update(float elapsedTime) noexcept override;

        /** The UI reads gamepads while the game is paused, so they keep updating. */
        [[nodiscard]] bool runsWhilePaused() const noexcept override {
            return true;
        }
    };

}  // namespace OnePlay::Gamepads

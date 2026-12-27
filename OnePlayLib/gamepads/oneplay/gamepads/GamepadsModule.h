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

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Gamepads {

    /**
     * Adds the gamepads module to a game: the gamepad controller, which finds the physical gamepads
     * (XInput on Windows, SDL on Linux, the browser's Gamepad API on the web) and reads their state
     * every frame. Framework::registerEngineModules calls it when the build has the module.
     *
     * Without this module, Input::Gamepad still works for virtual gamepads, which the UI module
     * draws on the screen.
     */
    void registerModule(Framework::Game& game) noexcept;

}  // namespace OnePlay::Gamepads

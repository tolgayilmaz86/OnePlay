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

namespace OnePlay::UI {

    /**
     * Adds the UI module to a game: forms and their controls, themes, fonts and text, and virtual
     * gamepads. It adds the UI controller, which runs the forms, and the scene loader for a node's
     * "text" property. Framework::registerEngineModules calls it when the build has the module.
     */
    void registerModule(Framework::Game& game) noexcept;

}  // namespace OnePlay::UI

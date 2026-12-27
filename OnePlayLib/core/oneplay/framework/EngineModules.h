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

    /**
     * Registers the optional modules this build contains (particles, physics and so on) with the
     * game, so it can load their parts of scenes and run them.
     *
     * CMake generates the definition, EngineModules.cpp, from the ONEPLAY_<MODULE> options, and
     * compiles it into each program that links OnePlayLib. Game calls it once, as the game starts.
     */
    void registerEngineModules(Game& game) noexcept;

}  // namespace OnePlay::Framework

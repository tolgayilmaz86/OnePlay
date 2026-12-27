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
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Platform.h>

using namespace OnePlay::Framework;

namespace OnePlay::Framework {
    // Defined in PlatformSdl.cpp.
    void setPlatformArguments(int argc, char** argv) noexcept;
}  // namespace OnePlay::Framework

//----------------------------------------------------------------------------
/**
 * Main entry point.
 */
int
main(int argc, char** argv) {
    setPlatformArguments(argc, argv);

    Game* game = Game::getInstance();
    const auto platform = Platform::create(game);

    return platform ? platform->enterMessagePump() : -1;
}

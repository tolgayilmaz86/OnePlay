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

// A set of flags holds only flags of its own enum: an integer, or a flag of another enum, does
// not convert to it.
// expect-error: C2440|C2664|conversion from|could not convert|no viable conversion|cannot convert

#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>

using OnePlay::Framework::Game;

//----------------------------------------------------------------------------
Game::ClearFlags
depthOnly() noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    Game::ClearFlags flags = 2;
#else
    Game::ClearFlags flags = Game::CLEAR_DEPTH;
#endif
    return flags;
}

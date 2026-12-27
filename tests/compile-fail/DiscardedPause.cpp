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

// Game::pause() returns the token that holds the game paused. One that is not kept would resume
// the game at once, so ignoring it does not compile, and a pause cannot be left without a resume.
// expect-error: C4834|unused-result|nodiscard

#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>

using OnePlay::Framework::Game;

struct PauseMenu {
    Game::PauseToken pause;
};

//----------------------------------------------------------------------------
void
show(Game& game, PauseMenu& menu) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    game.pause();
#else
    menu.pause = game.pause();
#endif
}

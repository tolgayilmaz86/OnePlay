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

// Game's parts: the input dispatcher offers input to the modules first and then to the game, and
// the scheduler's timers can be cancelled.

#include <oneplay/Base.h>
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Module.h>

#include <string>
#include <vector>

#include "TestSupport.h"

using namespace OnePlay;
using namespace OnePlay::Framework;
using namespace OnePlay::Input;

namespace {

    /** A module that takes the A key and the left mouse button, and logs every key it is offered. */
    class KeyModule final : public Module {
    public:
        explicit KeyModule(std::vector<std::string>& log) noexcept : Module(Core::typeId<KeyModule>()), _log(log) {}

        //----------------------------------------------------------------------------
        [[nodiscard]] bool keyEvent(Keyboard::KeyEvent /*evt*/, Keyboard::Key key) noexcept override {
            _log.push_back(key == Keyboard::KEY_A ? "module:a" : "module:other");
            return key == Keyboard::KEY_A;
        }

        //----------------------------------------------------------------------------
        [[nodiscard]] bool mouseEvent(Mouse::MouseEvent evt, int /*x*/, int /*y*/,
                                      int /*wheelDelta*/) noexcept override {
            return evt == Mouse::MOUSE_PRESS_LEFT_BUTTON;
        }

    private:
        std::vector<std::string>& _log;
    };

    /** A game without a window or a loop, which logs the keys it gets. */
    class KeyGame final : public Game {
    public:
        //----------------------------------------------------------------------------
        void keyEvent(Keyboard::KeyEvent /*evt*/, Keyboard::Key key) noexcept override {
            log.push_back(key == Keyboard::KEY_A ? "game:a" : "game:other");
        }

        std::vector<std::string> log;
    };

    /** Something to schedule. */
    struct Alarm {
        //----------------------------------------------------------------------------
        void ring(double /*gameTime*/) noexcept {
            ++rings;
        }

        int rings{0};
    };

}  // namespace

TEST(InputDispatcher, OffersAKeyToTheModulesFirstAndToTheGameWhenNoneTakesIt) {
    KeyGame game;
    game.addModule(std::make_unique<KeyModule>(game.log));

    game.getInputDispatcher().keyEvent(Keyboard::KEY_PRESS, Keyboard::KEY_A);
    game.getInputDispatcher().keyEvent(Keyboard::KEY_PRESS, Keyboard::KEY_B);

    EXPECT_EQ(game.log, (std::vector<std::string>{"module:a", "module:other", "game:other"}));
}

TEST(InputDispatcher, SaysWhetherAMouseEventWasTaken) {
    KeyGame game;
    game.addModule(std::make_unique<KeyModule>(game.log));

    EXPECT_TRUE(game.getInputDispatcher().mouseEvent(Mouse::MOUSE_PRESS_LEFT_BUTTON, 0, 0, 0));
    // Neither the module nor the game (Game::mouseEvent returns false) takes a move.
    EXPECT_FALSE(game.getInputDispatcher().mouseEvent(Mouse::MOUSE_MOVE, 0, 0, 0));
}

TEST(Scheduler, ATimerCanBeCancelledOneAtATimeOrAllTogether) {
    KeyGame game;
    Alarm alarm;
    Core::ScopedConnection first = game.schedule<&Alarm::ring>(1000.0f, alarm);
    Core::ScopedConnection second = game.getScheduler().schedule<&Alarm::ring>(2000.0f, alarm);
    EXPECT_TRUE(first.connected());
    EXPECT_TRUE(second.connected());

    first.disconnect();
    EXPECT_FALSE(first.connected());
    EXPECT_TRUE(second.connected());

    game.clearSchedule();
    EXPECT_FALSE(second.connected());
    EXPECT_EQ(alarm.rings, 0);
}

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

// Signals keep their connections in the ScopedConnection objects themselves, so connecting,
// emitting and disconnecting allocate nothing; Game's timers are signals too
// (docs/modernization.md, "Signals Instead of Listeners").

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>
#include <oneplay/framework/Game.h>

#include "HeapTestSupport.h"

using OnePlay::Core::ScopedConnection;
using OnePlay::Core::Signal;

namespace {

    /** An emitter: only it may emit its signal. */
    class Button {
    public:
        Signal<Button, int> onClick;

        //----------------------------------------------------------------------------
        void click(int value) noexcept {
            onClick.emit(value);
        }
    };

    /** Adds up what it hears. */
    struct Counter {
        //----------------------------------------------------------------------------
        void add(int value) noexcept {
            total += value;
        }

        int total{0};
    };

    /** A game without a window or a loop. */
    class TimerGame final : public OnePlay::Framework::Game {};

    /** Something to schedule. */
    struct Alarm {
        //----------------------------------------------------------------------------
        void ring(double /*gameTime*/) noexcept {
            ++rings;
        }

        int rings{0};
    };

}  // namespace

TEST(SignalHeap, ConnectingEmittingAndDisconnectingAllocateNothing) {
    Button button;
    Counter first;
    Counter second;
    const HeapTest::Usage usage = HeapTest::measure([&] {
        ScopedConnection toFirst = button.onClick.connect<&Counter::add>(first);
        const ScopedConnection toSecond = button.onClick.connect(second, [](Counter& counter, int value) noexcept {
            counter.add(2 * value);
        });
        button.click(1);
        toFirst.disconnect();
        button.click(2);
    });

    EXPECT_EQ(first.total, 1);
    EXPECT_EQ(second.total, 2 + 4);
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
}

TEST(SignalHeap, SchedulingAndCancellingTimersAllocateNothing) {
    TimerGame game;
    Alarm alarm;
    const HeapTest::Usage usage = HeapTest::measure([&] {
        for (int i = 0; i < 10; ++i) {
            const ScopedConnection timer = game.schedule<&Alarm::ring>(1000.0f * static_cast<float>(i), alarm);
        }
        const ScopedConnection kept = game.schedule<&Alarm::ring>(500.0f, alarm);
        game.clearSchedule();
    });

    EXPECT_EQ(alarm.rings, 0);
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
}

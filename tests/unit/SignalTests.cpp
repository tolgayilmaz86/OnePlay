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

// Core::Signal and ScopedConnection: connecting, emitting, and changing the connections from the
// callbacks themselves.

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TestSupport.h"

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

    /** A subscriber that records what it hears, and can change connections from its callback. */
    struct Recorder {
        //----------------------------------------------------------------------------
        void heard(int value) noexcept {
            log.push_back(name + std::to_string(value));
            if (onHeard)
                onHeard(*this);
        }

        std::string name;
        std::vector<std::string>& log;
        void (*onHeard)(Recorder&) noexcept {nullptr};
        ScopedConnection connection;
    };

    /** An emitter of timed events, which uses the tag functions only an owner may call. */
    class Timeline {
    public:
        Signal<Timeline, std::uint64_t> onTime;

        //----------------------------------------------------------------------------
        template <typename T, typename F>
        [[nodiscard]] ScopedConnection at(std::uint64_t time, T& object, F function) noexcept {
            return onTime.connectSorted(time, decltype(onTime)::delegate(object, function));
        }

        //----------------------------------------------------------------------------
        /** Calls the events in (from, to], in time order, or in reverse order when to < from. */
        void play(std::uint64_t from, std::uint64_t to) noexcept {
            using Visit = decltype(onTime)::Visit;
            if (from <= to) {
                onTime.emitIf(
                    [from, to](std::uint64_t time) noexcept {
                        return time <= from ? Visit::Skip : time <= to ? Visit::Call : Visit::Stop;
                    },
                    false, false, to);
            } else {
                onTime.emitIf(
                    [from, to](std::uint64_t time) noexcept {
                        return time > from ? Visit::Skip : time >= to ? Visit::Call : Visit::Stop;
                    },
                    true, false, to);
            }
        }

        //----------------------------------------------------------------------------
        /** Calls, once, every event at or before time. */
        void fireDue(std::uint64_t time) noexcept {
            using Visit = decltype(onTime)::Visit;
            onTime.emitIf(
                [time](std::uint64_t due) noexcept {
                    return due <= time ? Visit::Call : Visit::Stop;
                },
                false, true, time);
        }
    };

}  // namespace

TEST(Signal, CallsItsConnectionsInTheOrderTheyWereMade) {
    Button button;
    std::vector<std::string> log;
    Recorder a{"a", log};
    Recorder b{"b", log};

    a.connection = button.onClick.connect<&Recorder::heard>(a);
    b.connection = button.onClick.connect(b, [](Recorder& recorder, int value) noexcept {
        recorder.log.push_back("lambda" + std::to_string(value));
    });
    static int freeCalls = 0;
    const ScopedConnection free = button.onClick.connect([](int) noexcept {
        ++freeCalls;
    });

    button.click(1);
    EXPECT_EQ(log, (std::vector<std::string>{"a1", "lambda1"}));
    EXPECT_EQ(freeCalls, 1);
}

TEST(Signal, AConnectionEndsWhenItIsDestroyedOrDisconnectedAndWhenItsSignalIs) {
    std::vector<std::string> log;
    Recorder recorder{"r", log};
    {
        Button button;
        {
            const ScopedConnection temporary = button.onClick.connect<&Recorder::heard>(recorder);
            EXPECT_TRUE(temporary.connected());
            button.click(1);
        }
        button.click(2);  // not heard: the connection is gone
        EXPECT_TRUE(button.onClick.empty());

        recorder.connection = button.onClick.connect<&Recorder::heard>(recorder);
        recorder.connection.disconnect();
        EXPECT_FALSE(recorder.connection.connected());
        button.click(3);

        recorder.connection = button.onClick.connect<&Recorder::heard>(recorder);
    }
    // The signal is gone: the connection knows, and destroying it later is safe.
    EXPECT_FALSE(recorder.connection.connected());
    EXPECT_EQ(log, (std::vector<std::string>{"r1"}));
}

TEST(Signal, ACallbackMayDisconnectItselfOrOthersAndTheEmissionGoesOnCorrectly) {
    Button button;
    std::vector<std::string> log;
    Recorder a{"a", log};
    Recorder b{"b", log};
    Recorder c{"c", log};
    a.connection = button.onClick.connect<&Recorder::heard>(a);
    b.connection = button.onClick.connect<&Recorder::heard>(b);
    c.connection = button.onClick.connect<&Recorder::heard>(c);

    // a removes itself and b, which has not been called yet.
    static Recorder* bRecorder = &b;
    a.onHeard = [](Recorder& self) noexcept {
        self.connection.disconnect();
        bRecorder->connection.disconnect();
    };
    button.click(1);
    EXPECT_EQ(log, (std::vector<std::string>{"a1", "c1"}));

    log.clear();
    button.click(2);
    EXPECT_EQ(log, (std::vector<std::string>{"c2"}));
}

TEST(Signal, AConnectionMadeDuringAnEmissionIsCalledFromTheNextOne) {
    Button button;
    std::vector<std::string> log;
    Recorder adder{"adder", log};
    Recorder late{"late", log};
    adder.connection = button.onClick.connect<&Recorder::heard>(adder);

    static Recorder* lateRecorder = &late;
    static Button* theButton = &button;
    adder.onHeard = [](Recorder& self) noexcept {
        lateRecorder->connection = theButton->onClick.connect<&Recorder::heard>(*lateRecorder);
        self.onHeard = nullptr;
    };
    button.click(1);
    EXPECT_EQ(log, (std::vector<std::string>{"adder1"}));

    log.clear();
    button.click(2);
    EXPECT_EQ(log, (std::vector<std::string>{"adder2", "late2"}));
}

TEST(Signal, ConnectionsKeepWorkingWhenTheyMoveEvenIntoAVectorThatGrows) {
    Button button;
    std::vector<std::string> log;
    Recorder recorder{"r", log};

    std::vector<ScopedConnection> connections;
    for (int i = 0; i < 20; ++i)
        connections.push_back(button.onClick.connect<&Recorder::heard>(recorder));
    button.click(1);
    EXPECT_EQ(log.size(), 20U);

    ScopedConnection moved = std::move(connections.front());
    EXPECT_FALSE(connections.front().connected());
    EXPECT_TRUE(moved.connected());
    connections.clear();
    log.clear();
    button.click(2);
    EXPECT_EQ(log, (std::vector<std::string>{"r2"}));
}

TEST(Signal, MayBeEmittedFromItsOwnCallback) {
    Button button;
    std::vector<std::string> log;
    Recorder recorder{"r", log};
    recorder.connection = button.onClick.connect<&Recorder::heard>(recorder);

    static Button* theButton = &button;
    recorder.onHeard = [](Recorder& self) noexcept {
        self.onHeard = nullptr;
        theButton->click(2);
    };
    button.click(1);
    EXPECT_EQ(log, (std::vector<std::string>{"r1", "r2"}));
}

TEST(Signal, ACallbackMayDestroyTheEmitterTheEmissionStopsAndTheConnectionsKnow) {
    auto button = std::make_unique<Button>();
    std::vector<std::string> log;
    Recorder first{"first", log};
    Recorder second{"second", log};
    first.connection = button->onClick.connect<&Recorder::heard>(first);
    second.connection = button->onClick.connect<&Recorder::heard>(second);

    static std::unique_ptr<Button>* theButton = &button;
    first.onHeard = [](Recorder&) noexcept {
        theButton->reset();
    };
    button->click(1);
    EXPECT_EQ(log, (std::vector<std::string>{"first1"}));
    EXPECT_FALSE(first.connection.connected());
    EXPECT_FALSE(second.connection.connected());
}

TEST(Signal, AnOwnerMayOrderConnectionsByTagWalkThemBackwardStopEarlyAndCallThemOnce) {
    Timeline timeline;
    std::vector<std::string> log;
    Recorder recorder{"t", log};
    const auto record = [](Recorder& self, std::uint64_t time) noexcept {
        self.log.push_back(self.name + std::to_string(time));
    };
    std::vector<ScopedConnection> events;
    for (std::uint64_t time : {30u, 10u, 20u, 20u})
        events.push_back(timeline.at(time, recorder, record));

    timeline.play(0, 25);
    EXPECT_EQ(log, (std::vector<std::string>{"t25", "t25", "t25"}));  // 10, 20 and 20, in time order

    log.clear();
    timeline.play(40, 15);  // backward: 30, 20, 20
    EXPECT_EQ(log.size(), 3U);

    log.clear();
    timeline.fireDue(20);  // 10, 20 and 20, each once
    EXPECT_EQ(log.size(), 3U);
    timeline.fireDue(20);
    EXPECT_EQ(log.size(), 3U);
    EXPECT_FALSE(events[1].connected());
    EXPECT_TRUE(events[0].connected());  // 30 is not due yet
}

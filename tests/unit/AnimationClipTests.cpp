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

// Animation clips and their listeners, driven by the animation module without a window.

#include <oneplay/Base.h>
#include <oneplay/animations/Animation.h>
#include <oneplay/animations/AnimationClip.h>
#include <oneplay/animations/AnimationController.h>
#include <oneplay/animations/AnimationsModule.h>
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Node.h>

#include <string>
#include <vector>

#include "TestSupport.h"

using namespace OnePlay;
using namespace OnePlay::Animations;
using OnePlay::Core::ScopedConnection;
using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace {

    /** A game without a window or a loop: enough for Game::getInstance() and the modules. */
    class TestGame final : public Game {};

    /** Records the events it hears in a shared log, as "<name>:<event>". */
    class Recorder final {
    public:
        Recorder(std::string name, std::vector<std::string>& log) noexcept : _name(std::move(name)), _log(log) {}

        //----------------------------------------------------------------------------
        void begun(AnimationClip*) noexcept {
            _log.push_back(_name + ":begin");
        }

        //----------------------------------------------------------------------------
        void ended(AnimationClip*) noexcept {
            _log.push_back(_name + ":end");
            if (disconnectOnEnd)
                end.disconnect();
        }

        //----------------------------------------------------------------------------
        void reached(AnimationClip*) noexcept {
            _log.push_back(_name + ":time");
            if (disconnectOnTime)
                time.disconnect();
        }

        ScopedConnection end;          // To the clip's onEnd.
        ScopedConnection time;         // To a timed event.
        ScopedConnection secondTime;   // To another timed event.
        bool disconnectOnEnd{false};   // Disconnect from onEnd when it is heard.
        bool disconnectOnTime{false};  // Disconnect the first timed event when it is heard.

    private:
        std::string _name;
        std::vector<std::string>& _log;
    };

    /** A game with the animation module, and a node with a one-second animation and its clip. */
    class AnimationClipEvents : public testing::Test {
    protected:
        //----------------------------------------------------------------------------
        void SetUp() override {
            registerModule(game);
            const unsigned int keyTimes[] = {0, 1000};
            const float values[] = {0.0f, 10.0f};
            animation = node->createAnimation("move", Transform::kAnimateTranslateX, keyTimes, values, Curve::LINEAR);
            ASSERT_NE(animation, nullptr);
            clip = animation->getClip();
            ASSERT_NE(clip, nullptr);
        }

        //----------------------------------------------------------------------------
        /** Runs the animation module for the given number of 10 ms frames. */
        void run(int frames) noexcept {
            Module* controller = game.getModule<AnimationController>();
            for (int i = 0; i < frames; ++i)
                controller->update(10.0f);
        }

        TestGame game;
        NodePtr node = Node::create("node");
        AnimationPtr animation;
        AnimationClip* clip{nullptr};
    };

}  // namespace

TEST_F(AnimationClipEvents, TimedEventsAreSentInTimeOrder) {
    std::vector<std::string> log;
    Recorder late("late", log);
    Recorder early("early", log);
    late.time = clip->connectAt<&Recorder::reached>(750, late);
    early.time = clip->connectAt<&Recorder::reached>(250, early);

    clip->play();
    run(120);
    EXPECT_EQ(log, (std::vector<std::string>{"early:time", "late:time"}));
}

TEST_F(AnimationClipEvents, TimedEventsAreSentInReverseOrderWhenTheClipPlaysBackward) {
    // This used to read past the end of the listener list as soon as the clip began.
    std::vector<std::string> log;
    Recorder late("late", log);
    Recorder early("early", log);
    early.time = clip->connectAt<&Recorder::reached>(250, early);
    late.time = clip->connectAt<&Recorder::reached>(750, late);
    clip->setSpeed(-1.0f);

    clip->play();
    run(120);
    EXPECT_EQ(log, (std::vector<std::string>{"late:time", "early:time"}));
}

TEST_F(AnimationClipEvents, ATimedEventMayDisconnectItselfFromItsCallback) {
    std::vector<std::string> log;
    Recorder once("once", log);
    Recorder next("next", log);
    once.disconnectOnTime = true;
    once.time = clip->connectAt<&Recorder::reached>(300, once);
    next.time = clip->connectAt<&Recorder::reached>(300, next);
    next.secondTime = clip->connectAt<&Recorder::reached>(600, next);

    clip->play();
    run(120);
    EXPECT_EQ(log, (std::vector<std::string>{"once:time", "next:time", "next:time"}));
}

TEST_F(AnimationClipEvents, AnEndConnectionMayDisconnectItselfAndTheOthersStillHearTheEnd) {
    std::vector<std::string> log;
    Recorder first("first", log);
    Recorder second("second", log);
    first.disconnectOnEnd = true;
    first.end = clip->onEnd.connect<&Recorder::ended>(first);
    second.end = clip->onEnd.connect<&Recorder::ended>(second);

    clip->play();
    run(120);
    EXPECT_EQ(log, (std::vector<std::string>{"first:end", "second:end"}));

    // Played again, only the listener that stayed hears the end.
    log.clear();
    clip->play();
    run(120);
    EXPECT_EQ(log, (std::vector<std::string>{"second:end"}));
}

TEST_F(AnimationClipEvents, AListenerMayReleaseTheNodeTheClipMoves) {
    // The node moved in this update, so its transform was still waiting to say so.
    struct Releaser {
        void ended(AnimationClip*) noexcept {
            node.reset();
        }

        NodePtr& node;
    } releaser{node};

    const NodeWeakPtr released = node;
    const ScopedConnection end = clip->onEnd.connect<&Releaser::ended>(releaser);

    clip->play();
    run(120);
    EXPECT_TRUE(released.expired());
}

namespace {

    /**
     * Releases a node when a clip says something. The clip's animation is the node's, and nothing else
     * holds it, so both go while the clip is being updated.
     */
    struct NodeReleaser {
        //----------------------------------------------------------------------------
        void release(AnimationClip*) noexcept {
            node.reset();
        }

        NodePtr& node;
    };

    /** Clip events whose listener releases the clip's node, while another node's clip plays on. */
    class AnimationClipRelease : public AnimationClipEvents {
    protected:
        //----------------------------------------------------------------------------
        void SetUp() override {
            AnimationClipEvents::SetUp();
            animation.reset();  // the node holds it
            released = node;

            const unsigned int keyTimes[] = {0, 1000};
            const float values[] = {0.0f, 10.0f};
            other->createAnimation("move", Transform::kAnimateTranslateX, keyTimes, values, Curve::LINEAR);
        }

        //----------------------------------------------------------------------------
        /** Plays both clips to their end, and checks that the node is gone and the other one arrived. */
        void playBothAndCheck() noexcept {
            clip->play();
            other->getAnimation()->getClip()->play();
            run(120);
            EXPECT_TRUE(released.expired());
            EXPECT_FLOAT_EQ(other->getTranslation().x, 10.0f);
        }

        NodePtr other = Node::create("other");
        NodeWeakPtr released;
        NodeReleaser releaser{node};
    };

}  // namespace

TEST_F(AnimationClipRelease, AListenerMayReleaseTheNodeWhenItsClipBegins) {
    const ScopedConnection begin = clip->onBegin.connect<&NodeReleaser::release>(releaser);
    playBothAndCheck();
}

TEST_F(AnimationClipRelease, AListenerMayReleaseTheNodeAtATimedEvent) {
    const ScopedConnection time = clip->connectAt<&NodeReleaser::release>(300, releaser);
    playBothAndCheck();
}

TEST_F(AnimationClipRelease, AListenerMayReleaseTheNodeWhenItsClipIsRestarted) {
    // Playing a clip that plays ends it first, and its listeners hear that.
    clip->play();
    run(10);
    const ScopedConnection end = clip->onEnd.connect<&NodeReleaser::release>(releaser);
    playBothAndCheck();
}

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

// AI messages are values: copying and queuing one never allocates. Agents may go while they are
// updated, and each changes its own state.

#include <oneplay/Base.h>
#include <oneplay/ai/AIAgent.h>
#include <oneplay/ai/AIController.h>
#include <oneplay/ai/AIMessage.h>
#include <oneplay/ai/AIModule.h>
#include <oneplay/ai/AIState.h>
#include <oneplay/ai/AIStateMachine.h>
#include <oneplay/core/InlineString.h>
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/utils/AllocationStats.h>

#include <string>
#include <vector>

#include "TestSupport.h"

using OnePlay::AI::AIMessage;
using OnePlay::Core::InlineString;
using namespace OnePlay::AI;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

namespace {

    /** A game with the AI module, but without a window or a loop. */
    class AIGame final : public OnePlay::Framework::Game {
    public:
        AIGame() noexcept {
            registerModule(*this);
        }

        //----------------------------------------------------------------------------
        /** Updates the agents once. */
        void step() noexcept {
            OnePlay::Framework::Module* controller = getModule<AIController>();
            controller->update(16.0f);
        }
    };

    /** Releases every node the first time a state is updated, and counts the updates. */
    class NodeReleaser final : public AIState::Listener {
    public:
        //----------------------------------------------------------------------------
        void stateUpdate(AIAgent* /*agent*/, AIState* /*state*/, float /*elapsedTime*/) noexcept override {
            ++updates;
            nodes.clear();
        }

        std::vector<NodePtr> nodes;
        int updates{0};
    };

}  // namespace

TEST(InlineString, KeepsItsTextInlineAndCutsOffWhatDoesNotFit) {
    const InlineString<4> fits("abc");
    EXPECT_EQ(fits, "abc");
    EXPECT_FALSE(fits.wasTruncated());
    EXPECT_STREQ(fits.c_str(), "abc");

    const InlineString<4> cut("abcdef");
    EXPECT_EQ(cut, "abcd");
    EXPECT_TRUE(cut.wasTruncated());
    EXPECT_EQ(cut.size(), 4U);
}

TEST(AIMessage, HoldsItsParametersAndCopiesWithoutAllocating) {
    AIMessage message(7, "guard", "", 3);
    message.setFloat(0, 2.5f);
    message.setString(1, "alarm");
    message.setBoolean(2, true);

    EXPECT_EQ(message.getId(), 7U);
    EXPECT_EQ(message.getSender(), "guard");
    EXPECT_TRUE(message.getReceiver().empty());
    EXPECT_EQ(message.getParameterType(0), AIMessage::FLOAT);
    EXPECT_EQ(message.getParameterType(1), AIMessage::STRING);
    EXPECT_EQ(message.getString(1), "alarm");

    const AllocationPolicy previous = getAllocationPolicy();
    setAllocationPolicy(AllocationPolicy::Ignore);
    const std::uint64_t before = getAllocationStats().unexpected;
    {
        const NoAllocationScope none;
        const AIMessage copy = message;
        std::ignore = copy.getFloat(0);
    }
    const std::uint64_t after = getAllocationStats().unexpected;
    setAllocationPolicy(previous);
    EXPECT_EQ(after, before);

    AIMessage longIds(1, std::string(40, 'x'), "", 1);
    EXPECT_EQ(longIds.getSender().size(), AIMessage::kMaxTextLength);
}

TEST(AIController, AStateMayReleaseTheNodesOfAgentsWhileTheyAreUpdated) {
    AIGame game;
    NodeReleaser releaser;
    for (const char* id : {"first", "second", "third"}) {
        releaser.nodes.push_back(Node::create(id));
        AIStateMachine* machine = AIAgent::forNode(*releaser.nodes.back())->getStateMachine();
        machine->addState("leaving")->setListener(&releaser);
        ASSERT_NE(machine->setState("leaving"), nullptr);
    }

    game.step();
    game.step();
    EXPECT_EQ(releaser.updates, 1);  // the other two were gone before their turn
}

TEST(AIStateMachine, AStateMayReleaseItsOwnNodeWhenItIsEntered) {
    struct LeavingState final : AIState::Listener {
        //----------------------------------------------------------------------------
        void stateEnter(AIAgent* /*agent*/, AIState* /*state*/) noexcept override {
            node.reset();
        }

        NodePtr node = Node::create("leaving");
    } leaving;

    AIGame game;
    AIStateMachine* machine = AIAgent::forNode(*leaving.node)->getStateMachine();
    machine->addState("left")->setListener(&leaving);

    // The node has the only reference to the agent, which owns the state machine.
    EXPECT_NE(machine->setState("left"), nullptr);
    EXPECT_EQ(leaving.node, nullptr);
}

TEST(AIStateMachine, ChangesTheStateOfItsOwnAgentWhenAnotherNodeHasTheSameId) {
    AIGame game;
    NodePtr first = Node::create("enemy");
    NodePtr second = Node::create("enemy");
    for (const NodePtr& node : {first, second})
        std::ignore = AIAgent::forNode(*node)->getStateMachine()->addState("alert");

    ASSERT_NE(AIAgent::forNode(*second)->getStateMachine()->setState("alert"), nullptr);
    EXPECT_EQ(AIAgent::forNode(*second)->getStateMachine()->getActiveState()->getId(), "alert");
    EXPECT_EQ(AIAgent::forNode(*first)->getStateMachine()->getActiveState()->getId(), "");
}

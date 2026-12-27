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
#include <oneplay/ai/AIAgent.h>
#include <oneplay/ai/AIMessage.h>
#include <oneplay/ai/AIStateMachine.h>

namespace OnePlay::AI {

    //----------------------------------------------------------------------------
    AIStateMachine::AIStateMachine(AIAgent* agent) noexcept : _agent(agent) {
        assert(agent);
        if (!AIState::_empty)
            AIState::_empty = AIState::create("");
        _currentState = AIState::_empty;
    }

    //----------------------------------------------------------------------------
    AIStatePtr AIStateMachine::addState(const std::string& id) noexcept {
        auto state = AIState::create(id);
        _states.push_back(state);
        return state;
    }

    //----------------------------------------------------------------------------
    void AIStateMachine::addState(AIStatePtr state) noexcept {
        _states.push_back(state);
    }

    //----------------------------------------------------------------------------
    void AIStateMachine::removeState(AIStatePtr state) noexcept {
        auto itr = std::find(_states.begin(), _states.end(), state);
        if (itr != _states.end()) {
            _states.erase(itr);
        }
    }

    //----------------------------------------------------------------------------
    AIStatePtr AIStateMachine::getState(std::string_view id) const noexcept {
        for (const auto& state : _states) {
            if (state->getId() == std::string_view{id})
                return state;
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool AIStateMachine::hasState(AIStatePtr state) const noexcept {
        assert(state);

        return (std::find(_states.begin(), _states.end(), state) != _states.end());
    }

    //----------------------------------------------------------------------------
    AIStatePtr AIStateMachine::setState(const std::string& id) noexcept {
        auto state = getState(id);
        if (state)
            sendChangeStateMessage(state);
        return state;
    }

    //----------------------------------------------------------------------------
    bool AIStateMachine::setState(AIStatePtr state) noexcept {
        if (hasState(state)) {
            sendChangeStateMessage(state);
            return true;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    void AIStateMachine::sendChangeStateMessage(AIStatePtr newState) noexcept {
        AIMessage message(0, _agent->getId(), _agent->getId(), 1);
        message._messageType = AIMessage::MESSAGE_TYPE_STATE_CHANGE;
        message.setString(0, newState->getId());
        // Straight to the agent: the controller finds a receiver by id, which other nodes may share.
        // Held, because a state's listener may release the node, and with it the agent and this machine.
        const std::shared_ptr<Scenes::NodeComponent> agent = _agent->shared_from_this();
        std::ignore = _agent->processMessage(message);
    }

    //----------------------------------------------------------------------------
    void AIStateMachine::setStateInternal(AIStatePtr state) noexcept {
        assert(hasState(state));

        // Fire the exit event for the current state
        _currentState->exit(this);

        // Set the new state
        _currentState = state;

        // Fire the enter event for the new state
        _currentState->enter(this);
    }

}  // namespace OnePlay::AI

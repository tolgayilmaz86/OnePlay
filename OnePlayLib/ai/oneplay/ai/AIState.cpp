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
#include <oneplay/ai/AIState.h>
#include <oneplay/ai/AIStateMachine.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Core;

namespace OnePlay::AI {

    AIStatePtr AIState::_empty = nullptr;

    //----------------------------------------------------------------------------
    AIState::AIState(Key /*key*/, const std::string& id) noexcept : _id(id), _listener(nullptr) {}

    //----------------------------------------------------------------------------
    void AIState::setListener(Listener* listener) noexcept {
        _listener = listener;
    }

    //----------------------------------------------------------------------------
    void AIState::enter(AIStateMachine* stateMachine) noexcept {
        if (_listener)
            _listener->stateEnter(stateMachine->getAgent(), this);
    }

    //----------------------------------------------------------------------------
    void AIState::exit(AIStateMachine* stateMachine) noexcept {
        if (_listener)
            _listener->stateExit(stateMachine->getAgent(), this);
    }

    //----------------------------------------------------------------------------
    void AIState::update(AIStateMachine* stateMachine, float elapsedTime) noexcept {
        if (_listener)
            _listener->stateUpdate(stateMachine->getAgent(), this, elapsedTime);
    }

    //----------------------------------------------------------------------------
    void AIState::Listener::stateEnter(AIAgent* agent, AIState* state) noexcept {}

    //----------------------------------------------------------------------------
    void AIState::Listener::stateExit(AIAgent* agent, AIState* state) noexcept {}

    //----------------------------------------------------------------------------
    void AIState::Listener::stateUpdate(AIAgent* agent, AIState* state, float elapsedTime) noexcept {}

}  // namespace OnePlay::AI

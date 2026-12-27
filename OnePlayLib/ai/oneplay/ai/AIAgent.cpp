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
#include <oneplay/ai/AIController.h>
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Core;

namespace OnePlay::AI {

    //----------------------------------------------------------------------------
    AIAgent::AIAgent(Key /*key*/) noexcept : NodeComponent(Core::typeId<AIAgent>()) {
        _stateMachine = std::make_unique<AIStateMachine>(this);
    }

    //----------------------------------------------------------------------------
    const std::string& AIAgent::getId() const noexcept {
        if (_node)
            return _node->getId();

        return emptyString();
    }

    //----------------------------------------------------------------------------
    AIAgentPtr AIAgent::forNode(Scenes::Node& node) noexcept {
        if (AIAgentPtr agent = node.getComponentPtr<AIAgent>())
            return agent;
        AIAgentPtr agent = create();
        node.addComponent(agent);
        return agent;
    }

    //----------------------------------------------------------------------------
    void AIAgent::attachedTo(Scenes::Node* node) noexcept {
        AIController* controller = Framework::Game::getInstance()->getModule<AIController>();
        AIAgentPtr self = std::static_pointer_cast<AIAgent>(shared_from_this());
        if (_node && controller)
            controller->removeAgent(self);
        _node = node;
        if (_node && controller)
            controller->addAgent(self);
    }

    //----------------------------------------------------------------------------
    void AIAgent::update(float elapsedTime) noexcept {
        _stateMachine->update(elapsedTime);
    }

    //----------------------------------------------------------------------------
    bool AIAgent::processMessage(const AIMessage& message) noexcept {
        // Handle built-in message types.
        switch (message._messageType) {
            case AIMessage::MESSAGE_TYPE_STATE_CHANGE: {
                // Change state message
                const std::string_view stateId = message.getString(0);
                if (!stateId.empty()) {
                    auto state = _stateMachine->getState(stateId);
                    if (state)
                        _stateMachine->setStateInternal(state);
                }
            } break;
            case AIMessage::MESSAGE_TYPE_CUSTOM: break;
        }

        // Dispatch message to registered listener.
        return _listener && _listener->messageReceived(message);
    }

}  // namespace OnePlay::AI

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
#include <oneplay/ai/AIController.h>
#include <oneplay/framework/Game.h>

namespace {
    LOG_DECLARE_MODULE(AIController);
}

using namespace OnePlay::Framework;

namespace OnePlay::AI {

    //----------------------------------------------------------------------------
    void AIController::initialize() noexcept {
        _pendingMessages.reserve(kPendingCapacity);
    }

    //----------------------------------------------------------------------------
    void AIController::finalize() noexcept {
        // Clear all agents (shared_ptr handles cleanup automatically)
        _agents.removeIf([](const AIAgentPtr&) {
            return true;
        });

        _pendingMessages.clear();
    }

    //----------------------------------------------------------------------------
    void AIController::sendMessage(const AIMessage& message, float delay) noexcept {
        if (delay > 0) {
            // Queue a copy for later delivery.
            if (_pendingMessages.size() == _pendingMessages.capacity())
                Log::Warning("More than {} AI messages wait for delivery; the queue grows.", _pendingMessages.size());
            AIMessage& pending = _pendingMessages.emplace_back(message);
            pending._deliveryTime = Game::getInstance()->getGameTime() + static_cast<double>(delay);
            return;
        }

        if (message.getReceiver().empty()) {
            // Broadcast message to all agents
            _agents.forEachWhile([&message](const AIAgentPtr& agent) {
                return !agent->processMessage(message);  // stop at the agent that consumes the message
            });
        } else {
            // Single recipient
            auto agent = findAgent(message.getReceiver());
            if (agent) {
                std::ignore = agent->processMessage(message);
            } else {
                Log::Warning("Failed to locate AIAgent for message recipient: {}", message.getReceiver());
            }
        }
    }

    //----------------------------------------------------------------------------
    void AIController::update(float elapsedTime) noexcept {
        if (_paused)
            return;

        // Send the pending messages that are due. Delivering one can queue others, so the list is
        // indexed rather than iterated; the ones queued now are due later.
        const double now = Game::getInstance()->getGameTime();
        for (std::size_t i = 0; i < _pendingMessages.size();) {
            if (_pendingMessages[i].getDeliveryTime() > now) {
                ++i;
                continue;
            }
            const AIMessage message = _pendingMessages[i];
            _pendingMessages.erase(_pendingMessages.begin() + static_cast<std::ptrdiff_t>(i));
            sendMessage(message);
        }

        // Update all enabled agents
        _agents.forEach([elapsedTime](const AIAgentPtr& agent) {
            if (agent->isEnabled())
                agent->update(elapsedTime);
        });
    }

    //----------------------------------------------------------------------------
    void AIController::addAgent(const AIAgentPtr& agent) noexcept {
        _agents.add(agent);
    }

    //----------------------------------------------------------------------------
    void AIController::removeAgent(const AIAgentPtr& agent) noexcept {
        _agents.remove(agent);
    }

    //----------------------------------------------------------------------------
    AIAgentPtr AIController::findAgent(std::string_view id) const noexcept {
        AIAgentPtr found;
        _agents.forEachWhile([&found, id](const AIAgentPtr& agent) {
            if (id == agent->getId())
                found = agent;
            return !found;
        });
        return found;
    }

}  // namespace OnePlay::AI

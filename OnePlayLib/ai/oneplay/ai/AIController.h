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
#pragma once

#include <oneplay/Base.h>
#include <oneplay/ai/AIAgent.h>
#include <oneplay/ai/AIMessage.h>
#include <oneplay/framework/Module.h>
#include <oneplay/utils/ReentrantList.h>

#include <memory>
#include <vector>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::AI {

    /**
     * Defines and facilitates the state machine execution and message passing
     * between AI objects in the game. This class is generally not interfaced
     * with directly.
     */
    class AIController final : public Framework::Module {
        friend class AIAgent;

    public:
        /**
         * Routes the specified message to its intended recipient(s).
         *
         * Messages are arbitrary packets of data that are sent either to a single or to multiple
         * recipients in the game.
         *
         * A message sent with a delay is copied into the controller's queue, which holds
         * kPendingCapacity messages without allocating.
         *
         * @param message The message to send.
         * @param delay The delay (in milliseconds) to wait before sending the message.
         */
        void sendMessage(const AIMessage& message, float delay = 0) noexcept;

        /** How many delayed messages the queue holds before it has to grow. */
        static constexpr std::size_t kPendingCapacity = 64;

        /**
         * Searches for an AIAgent that is registered with the AIController with the specified ID.
         *
         * @param id ID of the agent to find.
         *
         * @return The first agent matching the specified ID, or nullptr if no matching agent could be found.
         */
        [[nodiscard]] AIAgentPtr findAgent(std::string_view id) const noexcept;

        /**
         * Constructor.
         */
        AIController() noexcept : Module(Core::typeId<AIController>()) {}

        /**
         * Destructor.
         */
        ~AIController() override = default;

    private:
        /**
         * Hidden copy constructor.
         */
        AIController(const AIController&) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        AIController& operator=(const AIController&) = delete;

        /**
         * Called during startup to initialize the AIController.
         */
        void initialize() noexcept override;

        /** @copydoc Framework::Module::getAllocationTag */
        [[nodiscard]] Utils::AllocationTag getAllocationTag() const noexcept override {
            return Utils::AllocationTag::AI;
        }

        /**
         * Called during shutdown to finalize the AIController.
         */
        void finalize() noexcept override;

        /**
         * Pauses the AIController.
         */
        void pause() noexcept override {
            _paused = true;
        }

        /**
         * Resumes the AIController.
         */
        void resume() noexcept override {
            _paused = false;
        }

        /**
         * Called each frame to update the AIController.
         *
         * @param elapsedTime The elapsed time, in milliseconds.
         */
        void update(float elapsedTime) noexcept override;

        void addAgent(const AIAgentPtr& agent) noexcept;

        void removeAgent(const AIAgentPtr& agent) noexcept;

        bool _paused{false};
        std::vector<AIMessage> _pendingMessages;  // Sent with a delay, in sending order; see kPendingCapacity.

        // Every agent on a node. A state or a listener may add or remove agents while the list is walked.
        // Mutable because walking the list, which findAgent() does too, counts the walks in it.
        mutable Utils::ReentrantList<AIAgentPtr> _agents;
    };

}  // namespace OnePlay::AI

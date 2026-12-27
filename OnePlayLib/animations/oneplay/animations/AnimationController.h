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
#include <oneplay/animations/Animation.h>
#include <oneplay/animations/AnimationClip.h>
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/framework/Module.h>
#include <oneplay/scenes/Properties.h>

#include <list>
#include <memory>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Scenes {
    class SceneLoader;
}  // namespace OnePlay::Scenes

namespace OnePlay::Animations {

    /**
     * Defines a class for controlling game animation.
     */
    class AnimationController final : public Framework::Module {
        friend class Animation;
        friend class AnimationClip;
        friend class Scenes::SceneLoader;

    public:
        /**
         * Constructor.
         */
        AnimationController() noexcept : Module(Core::typeId<AnimationController>()) {}

        /**
         * Destructor.
         */
        ~AnimationController() override = default;

        /**
         * Stops all AnimationClips currently playing on the AnimationController.
         */
        void stopAllAnimations() noexcept;

    private:
        /**
         * The states that the AnimationController may be in.
         */
        enum class State : std::uint8_t { RUNNING, IDLE, PAUSED, STOPPED };
        using enum State;

        /**
         * Constructor.
         */
        AnimationController(const AnimationController& copy) noexcept;

        /**
         * Gets the controller's state.
         *
         * @return The current state.
         */
        [[nodiscard]] AnimationController::State getState() const noexcept {
            return _state;
        }

        /** @copydoc Framework::Module::getAllocationTag */
        [[nodiscard]] Utils::AllocationTag getAllocationTag() const noexcept override {
            return Utils::AllocationTag::Animation;
        }

        /**
         * Callback for when the controller is initialized.
         */
        void initialize() noexcept override {
            _state = IDLE;
        }

        /*
         * Callback for when the controller is finalized.
         */
        void finalize() noexcept override;

        /**
         * Resumes the AnimationController.
         */
        void resume() noexcept override;

        /**
         * Pauses the AnimationController.
         */
        void pause() noexcept override {
            _state = PAUSED;
        }

        /**
         * Schedules an AnimationClip to run.
         */
        void schedule(AnimationClip* clip) noexcept;

        /**
         * Callback for when the controller receives a frame update event.
         */
        void update(float elapsedTime) noexcept override;

        /**
         * Takes a clip out of the running clips, keeping its list node for the next clip to run, and
         * returns the clip after it.
         */
        std::list<AnimationClipPtr>::iterator release(std::list<AnimationClipPtr>::iterator clip) noexcept;

        State _state{STOPPED};                        // The current state of the AnimationController.
        std::list<AnimationClipPtr> _runningClips{};  // A list of running AnimationClips.
        // Nodes of clips that stopped running, reused by schedule(): a clip played again and again, as
        // a walk cycle is, does not allocate a node each time. A list keeps the running clips'
        // iterators valid while update() walks them and a clip's callbacks schedule others.
        std::list<AnimationClipPtr> _spareNodes{};
    };

}  // namespace OnePlay::Animations

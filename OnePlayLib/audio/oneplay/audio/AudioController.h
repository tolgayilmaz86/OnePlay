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
#include <oneplay/core/InPlacePimpl.h>
#include <oneplay/framework/Module.h>

#include <array>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Audio {

    class AudioListener;
    class AudioSource;

    /**
     * Defines a class for controlling game audio.
     */
    class AudioController final : public Framework::Module {
        friend class AudioSource;

    public:
        /**
         * Constructor.
         */
        AudioController() noexcept;

        /**
         * Destructor.
         */
        ~AudioController() override;

        /** Returns the listener, creating it on first use. */
        [[nodiscard]] AudioListener* getListener() noexcept;

    private:
        /**
         * Controller initialize.
         */
        void initialize() noexcept override;

        /**
         * Forgets the cached sounds that no one holds any more.
         */
        void purgeUnused() noexcept override;

        /** @copydoc Framework::Module::getAllocationTag */
        [[nodiscard]] Utils::AllocationTag getAllocationTag() const noexcept override {
            return Utils::AllocationTag::Audio;
        }

        /**
         * Controller finalize.
         */
        void finalize() noexcept override;

        /**
         * Controller pause.
         */
        void pause() noexcept override;

        /**
         * Controller resume.
         */
        void resume() noexcept override;

        /**
         * Controller update.
         */
        void lateUpdate(float elapsedTime) noexcept override;

        /**
         * Adds a playing audio source to the controller.
         */
        void addPlayingSource(AudioSource* source) noexcept;

        /**
         * Removes a playing audio source from the controller.
         */
        void removePlayingSource(AudioSource* source) noexcept;

        /**
         * The OpenAL device and context. (OpenAL implementations name their types differently, so
         * they cannot be declared here without OpenAL's headers.)
         */
        struct Device;

    private:
        Core::InPlacePimpl<Device, 2 * sizeof(void*), alignof(void*)> _device;
        std::set<AudioSource*> _playingSources;
        std::set<AudioSource*> _streamingSources;  // refilled from update(), on the game's thread
        AudioSource* _pausingSource;

        // The listener values last sent to OpenAL: gain, orientation (6), velocity (3), position (3).
        static constexpr std::size_t kListenerStateSize = 13;
        std::array<float, kListenerStateSize> _listenerState{};
        bool _listenerStateSent{false};
        std::unique_ptr<AudioListener> _listener;  // Created by getListener.
    };

}  // namespace OnePlay::Audio

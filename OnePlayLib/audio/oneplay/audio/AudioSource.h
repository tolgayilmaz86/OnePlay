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
#include <oneplay/audio/AudioBuffer.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Result.h>
#include <oneplay/core/Signal.h>
#include <oneplay/math/Transform.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/scenes/NodeComponent.h>

#include <memory>

namespace OnePlay::Scenes {
    class Node;
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Audio {

    class AudioSource;

    /** Shared pointer type for AudioSource. */
    using AudioSourcePtr = std::shared_ptr<AudioSource>;

    /**
     * Defines an audio source in 3D space.
     *
     * This can be attached to a Node for applying its 3D transformation.
     */
    class AudioSource : public Scenes::NodeComponent {
    public:
        friend class AudioController;

        /**
         * The audio source's audio state.
         */
        enum class State : std::uint8_t { INITIAL, PLAYING, PAUSED, STOPPED };
        using enum State;

        /**
         * Constructor that takes an AudioBuffer.
         *
         * @param key Only AudioSource's own factories can make it.
         */
        AudioSource(Core::FactoryKey<AudioSource> key, AudioBufferPtr buffer, std::uint32_t source) noexcept;

        /**
         * Destructor.
         */
        ~AudioSource() override;

        /**
         * Create an audio source. This is used to instantiate an Audio Source. Currently only wav, au,
         * and raw files are supported. Alternately, a URL specifying a Properties object that defines
         * an audio source can be used (where the URL is of the format
         * "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>" and
         * "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param url The relative location on disk of the sound file or a URL specifying a Properties
         * object defining an audio source.
         * @param streamed Don't read the entire audio buffer first before playing, instead play
         * immediately from a stream that is read on demand.
         * @return The audio source; or why it cannot be created, as AudioBuffer::create and
         *         Properties::create report it. The details are logged.
         */
        [[nodiscard]] static Core::Result<AudioSourcePtr> create(const std::string& url,
                                                                 bool streamed = false) noexcept;

        /**
         * Create an audio source from the given properties object.
         *
         * @param properties The properties object defining the audio source (must have namespace equal to 'audio').
         * @return The audio source; or InvalidData if the properties are not an audio source,
         *         FileNotFound if they name no file that exists, or why the file failed to load.
         */
        [[nodiscard]] static Core::Result<AudioSourcePtr> create(Scenes::Properties* properties) noexcept;

        /**
         * Plays the audio source.
         */
        void play() noexcept;

        /**
         * Pauses the playing of the audio source.
         */
        void pause() noexcept;

        /**
         * Resumes playing of the audio source.
         */
        void resume() noexcept;

        /**
         * Stops the playing of the audio source.
         */
        void stop() noexcept;

        /**
         * Rewinds the audio source to the beginning.
         */
        void rewind() noexcept;

        /**
         * Gets the current state of the audio source.
         *
         * @return PLAYING if the source is playing, STOPPED if the source is stopped, PAUSED if the
         * source is paused and INITIAL otherwise.
         */
        [[nodiscard]] AudioSource::State getState() const noexcept;

        /**
         * Determines whether the audio source is streaming or not.
         *
         * @return true if the audio source is streaming, false if not.
         */
        [[nodiscard]] bool isStreamed() const noexcept;

        /**
         * Determines whether the audio source is looped or not.
         *
         * @return true if the audio source is looped, false if not.
         */
        [[nodiscard]] bool isLooped() const noexcept {
            return _looped;
        }

        /**
         * Sets the state of the audio source to be looping or not.
         *
         * @param looped true to loop the sound, false to not loop it.
         */
        void setLooped(bool looped) noexcept;

        /**
         * Returns the gain of the audio source.
         *
         * @return The gain.
         */
        [[nodiscard]] float getGain() const noexcept {
            return _gain;
        }

        /**
         * Sets the gain/volume of the audio source.
         *
         * @param gain The gain/volume of the source.
         */
        void setGain(float gain) noexcept;

        /**
         * Returns the pitch of the audio source.
         *
         * @return The pitch.
         */
        [[nodiscard]] float getPitch() const noexcept {
            return _pitch;
        }

        /**
         * Sets the pitch of the audio source.
         *
         * @param pitch The pitch of the source.
         */
        void setPitch(float pitch) noexcept;

        /**
         * Gets the velocity of the audio source.
         *
         * @return The velocity as a vector.
         */
        [[nodiscard]] const Math::Vector3& getVelocity() const noexcept {
            return _velocity;
        }

        /**
         * Sets the velocity of the audio source.
         *
         * @param velocity A vector representing the velocity.
         */
        void setVelocity(const Math::Vector3& velocity) noexcept;

        /**
         * Sets the velocity of the audio source.
         *
         * @param x The x coordinate of the velocity.
         * @param y The y coordinate of the velocity.
         * @param z The z coordinate of the velocity.
         */
        void setVelocity(float x, float y, float z) noexcept;

        /**
         * Gets the node that this source is attached to.
         *
         * @return The node that this audio source is attached to.
         */
        [[nodiscard]] Scenes::Node* getNode() const noexcept {
            return _node;
        }

    private:
        /**
         * Hidden copy assignment operator.
         */
        AudioSource& operator=(const AudioSource&) = delete;

        /**
         * Sets the node for this audio source.
         */
        void setNode(Scenes::Node* node) noexcept;

        /** Follows the node the source is attached to. */
        void attachedTo(Scenes::Node* node) noexcept override {
            setNode(node);
        }

        /** Gives a cloned node a copy of the source. */
        [[nodiscard]] Scenes::NodeComponentPtr cloneFor(Scenes::Node& clone,
                                                        Scenes::NodeCloneContext& context) const noexcept override {
            return const_cast<AudioSource*>(this)->clone(context);
        }

        /**
         * Called when the node's transform changes.
         */
        void transformChanged(Math::Transform* transform) noexcept;

        /**
         * Clones the audio source and returns a new audio source.
         *
         * @param context The clone context.
         * @return The newly created audio source.
         */
        [[nodiscard]] AudioSourcePtr clone(Scenes::NodeCloneContext& context) noexcept;

        [[nodiscard]] bool streamDataIfNeeded() noexcept;

        std::uint32_t _alSource;  // The OpenAL source name (ALuint).
        AudioBufferPtr _buffer;
        bool _looped;
        float _gain;
        float _pitch;
        Math::Vector3 _velocity;
        Scenes::Node* _node;

        Core::ScopedConnection _nodeChanged;  // To the node's onChanged.
    };

}  // namespace OnePlay::Audio

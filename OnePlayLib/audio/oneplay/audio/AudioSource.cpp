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
#include <oneplay/audio/AudioBuffer.h>
#include <oneplay/audio/AudioController.h>
#include <oneplay/audio/AudioSource.h>
#include <oneplay/audio/OpenAL.h>
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(AudioSource);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Audio {

    //----------------------------------------------------------------------------
    AudioSource::AudioSource(Core::FactoryKey<AudioSource> /*key*/, AudioBufferPtr buffer,
                             std::uint32_t source) noexcept
        : NodeComponent(Core::typeId<AudioSource>())
        , _alSource(source)
        , _buffer(std::move(buffer))
        , _looped(false)
        , _gain(1.0f)
        , _pitch(1.0f)
        , _node(nullptr) {
        assert(_buffer);

        if (isStreamed())
            AL_CHECK(alSourceQueueBuffers(_alSource, 1, &_buffer->_alBufferQueue[0]));
        else
            AL_CHECK(alSourcei(_alSource, AL_BUFFER, _buffer->_alBufferQueue[0]));

        AL_CHECK(alSourcei(_alSource, AL_LOOPING, _looped && !isStreamed()));

        AL_CHECK(alSourcef(_alSource, AL_PITCH, _pitch));
        AL_CHECK(alSourcef(_alSource, AL_GAIN, _gain));
        AL_CHECK(alSourcefv(_alSource, AL_VELOCITY, (const ALfloat*)&_velocity));
    }

    //----------------------------------------------------------------------------
    AudioSource::~AudioSource() {
        if (_alSource) {
            // Remove the source from the controller's set of currently playing sources
            AudioController* audioController = Game::getInstance()->getModule<AudioController>();

            assert(audioController);
            audioController->removePlayingSource(this);

            AL_CHECK(alDeleteSources(1, &_alSource));
            _alSource = 0;
        }
    }

    //----------------------------------------------------------------------------
    Core::Result<AudioSourcePtr> AudioSource::create(const std::string& url, bool streamed) noexcept {
        // Load from a .audio file.
        std::string pathStr = url;
        if (pathStr.find(".audio") != std::string::npos) {
            const Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
            if (!loaded) {
                Log::Error("Failed to create audio source from .audio file.");
                return Core::fail(loaded.error());
            }
            const std::unique_ptr<Properties>& properties = *loaded;

            return create(properties->getNamespace().length() > 0 ? properties.get() : properties->getNextNamespace());
        }

        // Create an audio buffer from this URL.
        Core::Result<AudioBufferPtr> buffer = AudioBuffer::create(url, streamed);
        if (!buffer)
            return Core::fail(buffer.error());

        // Load the audio source.
        ALuint alSource = 0;

        AL_CHECK(alGenSources(1, &alSource));
        if (AL_LAST_ERROR()) {
            Log::Error("Error generating audio source.");
            return Core::fail(Core::ErrorCode::AudioError);
        }

        return std::make_shared<AudioSource>(Core::FactoryKey<AudioSource>{}, *std::move(buffer), alSource);
    }

    //----------------------------------------------------------------------------
    Core::Result<AudioSourcePtr> AudioSource::create(Properties* properties) noexcept {
        // Check if the properties is valid and has a valid namespace.
        if (!properties || properties->getNamespace() != "audio") {
            Log::Error(
                "Failed to load audio source from properties object: must be non-null object and "
                "have namespace equal to 'audio'.");
            return Core::fail(Core::ErrorCode::InvalidData);
        }

        const std::optional<std::string> path = properties->get<FilePath>("path");
        if (!path) {
            Log::Error("Audio file failed to load; the file path was not specified, or the file does not exist.");
            return Core::fail(Core::ErrorCode::FileNotFound);
        }

        bool streamed = false;
        if (properties->exists("streamed")) {
            streamed = properties->getBool("streamed");
        }

        // Create the audio source.
        Core::Result<AudioSourcePtr> created = AudioSource::create(*path, streamed);
        if (!created) {
            Log::Error("Audio file '{}' failed to load properly.", *path);
            return created;
        }
        const AudioSourcePtr& audio = *created;

        // Set any properties that the user specified in the .audio file.
        if (properties->exists("looped")) {
            audio->setLooped(properties->getBool("looped"));
        }
        if (properties->exists("gain")) {
            audio->setGain(properties->getFloat("gain"));
        }
        if (properties->exists("pitch")) {
            audio->setPitch(properties->getFloat("pitch"));
        }
        if (const std::optional<Vector3> velocity = properties->get<Vector3>("velocity"))
            audio->setVelocity(*velocity);

        return created;
    }

    //----------------------------------------------------------------------------
    AudioSource::State AudioSource::getState() const noexcept {
        ALint state = AL_PLAYING;

        AL_CHECK(alGetSourcei(_alSource, AL_SOURCE_STATE, &state));

        switch (state) {
            case AL_PLAYING: return PLAYING;
            case AL_PAUSED: return PAUSED;
            case AL_STOPPED: return STOPPED;
            default: return INITIAL;
        }
    }

    //----------------------------------------------------------------------------
    bool AudioSource::isStreamed() const noexcept {
        assert(_buffer);
        return _buffer->_streamed;
    }

    //----------------------------------------------------------------------------
    void AudioSource::play() noexcept {
        AL_CHECK(alSourcePlay(_alSource));

        // Add the source to the controller's list of currently playing sources.
        AudioController* audioController = Game::getInstance()->getModule<AudioController>();
        assert(audioController);
        audioController->addPlayingSource(this);
    }

    //----------------------------------------------------------------------------
    void AudioSource::pause() noexcept {
        AL_CHECK(alSourcePause(_alSource));

        // Remove the source from the controller's set of currently playing sources
        // if the source is being paused by the user and not the controller itself.
        AudioController* audioController = Game::getInstance()->getModule<AudioController>();
        assert(audioController);
        audioController->removePlayingSource(this);
    }

    //----------------------------------------------------------------------------
    void AudioSource::resume() noexcept {
        if (getState() == PAUSED) {
            play();
        }
    }

    //----------------------------------------------------------------------------
    void AudioSource::stop() noexcept {
        AL_CHECK(alSourceStop(_alSource));

        // Remove the source from the controller's set of currently playing sources.
        AudioController* audioController = Game::getInstance()->getModule<AudioController>();
        assert(audioController);
        audioController->removePlayingSource(this);
    }

    //----------------------------------------------------------------------------
    void AudioSource::setLooped(bool looped) noexcept {
        AL_CHECK(alSourcei(_alSource, AL_LOOPING, (looped && !isStreamed()) ? AL_TRUE : AL_FALSE));
        if (AL_LAST_ERROR()) {
            Log::Error("Failed to set audio source's looped attribute with error: {}", AL_LAST_ERROR());
        }
        _looped = looped;
    }

    //----------------------------------------------------------------------------
    void AudioSource::setGain(float gain) noexcept {
        AL_CHECK(alSourcef(_alSource, AL_GAIN, gain));
        _gain = gain;
    }

    //----------------------------------------------------------------------------
    void AudioSource::setPitch(float pitch) noexcept {
        AL_CHECK(alSourcef(_alSource, AL_PITCH, pitch));
        _pitch = pitch;
    }

    //----------------------------------------------------------------------------
    void AudioSource::setVelocity(const Vector3& velocity) noexcept {
        AL_CHECK(alSourcefv(_alSource, AL_VELOCITY, (ALfloat*)&velocity));
        _velocity = velocity;
    }

    //----------------------------------------------------------------------------
    void AudioSource::setVelocity(float x, float y, float z) noexcept {
        setVelocity(Vector3(x, y, z));
    }

    //----------------------------------------------------------------------------
    void AudioSource::setNode(Node* node) noexcept {
        if (_node != node) {
            // Follow the new node.
            _node = node;
            _nodeChanged.disconnect();
            if (_node) {
                _nodeChanged = _node->onChanged.connect<&AudioSource::transformChanged>(*this);
                // Update the audio source position.
                transformChanged(_node);
            }
        }
    }

    //----------------------------------------------------------------------------
    void AudioSource::transformChanged(Transform* transform) noexcept {
        if (_node) {
            Vector3 translation = _node->getTranslationWorld();
            AL_CHECK(alSourcefv(_alSource, AL_POSITION, (const ALfloat*)&translation.x));
        }
    }

    //----------------------------------------------------------------------------
    AudioSourcePtr AudioSource::clone(NodeCloneContext& context) noexcept {
        assert(_buffer);

        ALuint alSource = 0;
        AL_CHECK(alGenSources(1, &alSource));
        if (AL_LAST_ERROR()) {
            Log::Error("Unable to cloning audio.");
            return nullptr;
        }
        AudioSourcePtr audioClone = std::make_shared<AudioSource>(Core::FactoryKey<AudioSource>{}, _buffer, alSource);

        audioClone->setLooped(isLooped());
        audioClone->setGain(getGain());
        audioClone->setPitch(getPitch());
        audioClone->setVelocity(getVelocity());
        if (Node* node = getNode()) {
            NodePtr clonedNode = context.findClonedNode(node);
            if (clonedNode) {
                audioClone->setNode(clonedNode.get());
            }
        }
        return audioClone;
    }

    //----------------------------------------------------------------------------
    bool AudioSource::streamDataIfNeeded() noexcept {
        assert(isStreamed());
        if (getState() != PLAYING)
            return false;

        int queuedBuffers;
        alGetSourcei(_alSource, AL_BUFFERS_QUEUED, &queuedBuffers);

        int buffersNeeded = std::min<int>(_buffer->_buffersNeededCount, AudioBuffer::_kStreamingBufferQueueSize);
        if (queuedBuffers < buffersNeeded) {
            while (queuedBuffers < buffersNeeded) {
                if (!_buffer->streamData(_buffer->_alBufferQueue[queuedBuffers], _looped))
                    return false;

                AL_CHECK(alSourceQueueBuffers(_alSource, 1, &_buffer->_alBufferQueue[queuedBuffers]));
                queuedBuffers++;
            }
        } else {
            int processedBuffers;
            alGetSourcei(_alSource, AL_BUFFERS_PROCESSED, &processedBuffers);

            while (processedBuffers-- > 0) {
                ALuint bufferID;
                AL_CHECK(alSourceUnqueueBuffers(_alSource, 1, &bufferID));
                if (!_buffer->streamData(bufferID, _looped))
                    return false;

                AL_CHECK(alSourceQueueBuffers(_alSource, 1, &bufferID));
            }
        }
        return true;
    }

    //----------------------------------------------------------------------------
    void AudioSource::rewind() noexcept {
        AL_CHECK(alSourceRewind(_alSource));
    }

}  // namespace OnePlay::Audio

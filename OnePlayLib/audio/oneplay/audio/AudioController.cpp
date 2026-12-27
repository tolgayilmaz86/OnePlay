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
#include <oneplay/audio/AudioListener.h>
#include <oneplay/audio/AudioSource.h>
#include <oneplay/audio/OpenAL.h>

namespace {
    LOG_DECLARE_MODULE(AudioController);
}

using namespace OnePlay::Math;

ALenum g_alErrorCode = AL_NO_ERROR;

namespace OnePlay::Audio {
    //----------------------------------------------------------------------------
    struct AudioController::Device {
        ALCdevice* device{nullptr};
        ALCcontext* context{nullptr};
    };

    //----------------------------------------------------------------------------
    void AudioController::initialize() noexcept {
        // Without a device the game runs silent: no sound loads (AudioBuffer::create returns an
        // error), and nothing here touches OpenAL. OpenAL Soft's "null" driver is the other way to
        // run without sound hardware (or in WSL, which has no ALSA sound card): it accepts every
        // call and plays nothing. Set the environment variable ALSOFT_DRIVERS=null for it.
        _device->device = alcOpenDevice(nullptr);
        if (!_device->device) {
            Log::Error("Sound is off: no OpenAL device could be opened.");
            return;
        }

        _device->context = alcCreateContext(_device->device, nullptr);
        ALCenum alcErr = alcGetError(_device->device);
        if (!_device->context || alcErr != ALC_NO_ERROR) {
            Log::Error("Sound is off: unable to create an OpenAL context. Error: {}", alcErr);
            if (_device->context)
                alcDestroyContext(_device->context);
            alcCloseDevice(_device->device);
            _device->context = nullptr;
            _device->device = nullptr;
            return;
        }

        alcMakeContextCurrent(_device->context);
        _listenerStateSent = false;  // a new context starts with the default listener
        alcErr = alcGetError(_device->device);
        if (alcErr != ALC_NO_ERROR) {
            Log::Error("Sound is off: unable to make the OpenAL context current. Error: {}", alcErr);
            alcMakeContextCurrent(nullptr);
            alcDestroyContext(_device->context);
            alcCloseDevice(_device->device);
            _device->context = nullptr;
            _device->device = nullptr;
        }
    }

    //----------------------------------------------------------------------------
    AudioController::AudioController() noexcept : Module(Core::typeId<AudioController>()), _device(std::in_place) {}

    //----------------------------------------------------------------------------
    AudioController::~AudioController() = default;

    //----------------------------------------------------------------------------
    AudioListener* AudioController::getListener() noexcept {
        if (!_listener)
            _listener = std::make_unique<AudioListener>();
        return _listener.get();
    }

    //----------------------------------------------------------------------------
    void AudioController::purgeUnused() noexcept {
        AudioBuffer::purgeUnused();
    }

    //----------------------------------------------------------------------------
    void AudioController::finalize() noexcept {
        _listener.reset();

        assert(_streamingSources.empty());
        AudioBuffer::finalize();

        alcMakeContextCurrent(nullptr);
        if (_device->context) {
            alcDestroyContext(_device->context);
            _device->context = nullptr;
        }
        if (_device->device) {
            alcCloseDevice(_device->device);
            _device->device = nullptr;
        }
    }

    //----------------------------------------------------------------------------
    void AudioController::pause() noexcept {
        // For each source that is playing, pause it.
        for (auto& source : _playingSources) {
            assert(source);
            _pausingSource = source;

            source->pause();
            _pausingSource = nullptr;
        }
#ifdef ALC_SOFT_pause_device
        if (_device->device)
            alcDevicePauseSOFT(_device->device);
#endif
    }

    //----------------------------------------------------------------------------
    void AudioController::resume() noexcept {
        if (!_device->context)
            return;

        alcMakeContextCurrent(_device->context);
#ifdef ALC_SOFT_pause_device
        alcDeviceResumeSOFT(_device->device);
#endif

        // For each source that is playing, resume it.
        for (auto& source : _playingSources) {
            assert(source);
            source->resume();
        }
    }

    //----------------------------------------------------------------------------
    void AudioController::lateUpdate(float elapsedTime) noexcept {
        // Send the listener to OpenAL only while something plays, and only when it has changed.
        // In a browser each call is costly: Emscripten's OpenAL re-applies it to every source's
        // panner, and WebAudio queues each value as an automation event. While the page's audio is
        // suspended (before the user touches it, or in a headless browser), those events pile up and
        // every frame gets slower.
        AudioListener* listener = _listener.get();
        if (listener && !_playingSources.empty()) {
            std::array<float, kListenerStateSize> state;
            const Vector3& velocity = listener->getVelocity();
            const Vector3& position = listener->getPosition();
            state[0] = listener->getGain();
            std::ranges::copy(listener->getOrientation(), state.begin() + 1);
            std::ranges::copy(std::array{velocity.x, velocity.y, velocity.z}, state.begin() + 7);
            std::ranges::copy(std::array{position.x, position.y, position.z}, state.begin() + 10);

            if (!_listenerStateSent || state != _listenerState) {
                AL_CHECK(alListenerf(AL_GAIN, state[0]));
                AL_CHECK(alListenerfv(AL_ORIENTATION, &state[1]));
                AL_CHECK(alListenerfv(AL_VELOCITY, &state[7]));
                AL_CHECK(alListenerfv(AL_POSITION, &state[10]));
                _listenerState = state;
                _listenerStateSent = true;
            }
        }

        // Refill the buffer queues of streamed sources. This runs every frame on the game's thread,
        // so it needs no locks and works where there are no threads, such as a WebAssembly build.
        // A source that is paused or stopped simply reports that it needs nothing.
        for (AudioSource* source : _streamingSources)
            std::ignore = source->streamDataIfNeeded();
    }

    //----------------------------------------------------------------------------
    void AudioController::addPlayingSource(AudioSource* source) noexcept {
        if (_playingSources.find(source) != _playingSources.end())
            return;

        _playingSources.insert(source);

        if (!source->isStreamed())
            return;

        assert(_streamingSources.find(source) == _streamingSources.end());
        _streamingSources.insert(source);
    }

    //----------------------------------------------------------------------------
    void AudioController::removePlayingSource(AudioSource* source) noexcept {
        if (_pausingSource != source) {
            auto iter = std::find_if(_playingSources.begin(), _playingSources.end(), [source](const auto ptr) {
                return ptr == source;
            });

            if (iter != _playingSources.end()) {
                _playingSources.erase(iter);

                if (source->isStreamed()) {
                    auto streaming_it =
                        std::find_if(_streamingSources.begin(), _streamingSources.end(), [source](const auto& ptr) {
                            return ptr == source;
                        });

                    assert(streaming_it != _streamingSources.end());
                    _streamingSources.erase(streaming_it);
                }
            }
        }
    }

}  // namespace OnePlay::Audio

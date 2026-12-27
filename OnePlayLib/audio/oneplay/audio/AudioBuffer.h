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
#include <oneplay/core/Factory.h>
#include <oneplay/core/Result.h>
#include <oneplay/framework/Stream.h>

#include <cstdint>
#include <memory>
#include <span>

namespace OnePlay::Audio {

    class AudioSource;
    class AudioBuffer;

    /** Shared pointer type for AudioBuffer. */
    using AudioBufferPtr = std::shared_ptr<AudioBuffer>;

    // State information for streaming a wav or an ogg file (AudioBuffer.cpp).
    struct AudioStreamStateWav;
    struct AudioStreamStateOgg;

    /**
     * Defines the actual audio buffer data.
     *
     * Currently only supports supported formats: .ogg, .wav, .au and .raw files.
     */
    class AudioBuffer {
        friend class AudioSource;
        friend class AudioController;

        /** Number of OpenAL buffers queued for a streamed sound. */
        static constexpr int _kStreamingBufferQueueSize = 3;

    public:
        /**
         * Constructor.
         *
         * @param key Only AudioBuffer's own factories can make it.
         * @param path The path of the audio file.
         * @param buffers The OpenAL buffers; only the first is used for sounds that are not streamed.
         * @param streamed True if the sound is streamed from the file.
         */
        AudioBuffer(Core::FactoryKey<AudioBuffer> key, const std::string& path,
                    std::span<const std::uint32_t, _kStreamingBufferQueueSize> buffers, bool streamed) noexcept;

        /**
         * Forgets the cached sounds that no one holds any more. Game::purgeUnused calls it.
         */
        static void purgeUnused() noexcept;

        /**
         * Destructor.
         */
        ~AudioBuffer();

    private:
        /**
         * Releases the cached (non-streamed) buffers. The audio controller calls this before it
         * destroys the OpenAL context, so the buffers can still delete their OpenAL objects.
         */
        static void finalize() noexcept;

        /**
         * Hidden copy assignment operator.
         */
        AudioBuffer& operator=(const AudioBuffer&) = delete;

        /**
         * Streams data from the audio buffer into the specified OpenAL buffer.
         *
         * @param buffer The OpenAL buffer to stream data into.
         * @param looped Set to true if the audio should loop when it reaches the end.
         *
         * @return True if there is more data to stream, false if the end of the audio has been reached.
         */
        [[nodiscard]] bool streamData(std::uint32_t buffer, bool looped) noexcept;

        /**
         * Creates an audio buffer from a file.
         *
         * @param path The path to the audio buffer on the filesystem.
         * @param streamed True to read the sound as it plays, false to load it whole.
         *
         * @return The buffer, which may be one already loaded from the same path; or FileNotFound,
         *         ReadFailed, InvalidData, UnsupportedFormat (not a PCM .wav or an .ogg of one or
         *         two channels), OutOfMemory (too long to load whole) or AudioError (no audio
         *         device, or OpenAL refused the data). The details are logged.
         */
        [[nodiscard]] static Core::Result<AudioBufferPtr> create(const std::string& path, bool streamed) noexcept;

    private:
        int _buffersNeededCount;
        bool _streamed;
        std::uint32_t _alBufferQueue[_kStreamingBufferQueueSize];  // OpenAL buffer names (ALuint)
        std::string _filePath;
        std::unique_ptr<Framework::Stream> _fileStream;

        std::unique_ptr<AudioStreamStateWav> _streamStateWav;
        std::unique_ptr<AudioStreamStateOgg> _streamStateOgg;
    };

}  // namespace OnePlay::Audio

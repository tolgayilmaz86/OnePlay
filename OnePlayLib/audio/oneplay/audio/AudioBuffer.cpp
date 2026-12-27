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
#include <oneplay/audio/OpenAL.h>
#include <oneplay/framework/FileSystem.h>
#include <oneplay/utils/AllocationStats.h>

#include <array>
#include <climits>

namespace {
    LOG_DECLARE_MODULE(AudioBuffer);
}

using namespace OnePlay::Core;
using namespace OnePlay::Framework;

// The headers declare OpenAL's names as std::uint32_t.
static_assert(std::is_same_v<ALuint, std::uint32_t>);

namespace OnePlay::Audio {
    // State information for streaming a wav file
    struct AudioStreamStateWav {
        long dataStart;
        unsigned int dataSize;
        ALuint format;
        ALuint frequency;
    };

    // State information for streaming an ogg file
    struct AudioStreamStateOgg {
        long dataStart;
        unsigned int dataSize;
        ALuint format;
        ALuint frequency;
        OggVorbis_File oggFile;
    };
}  // namespace OnePlay::Audio

// The sounds loaded whole (not streamed), by path. Weak: a sound lives while an audio source plays it,
// and is freed after its last source, rather than when the program ends.
static std::vector<std::weak_ptr<OnePlay::Audio::AudioBuffer>> g_buffers;
static constexpr int kStreamingBufferSize = 48000;
// The most decoded audio a sound loaded whole may hold, about six minutes of 16-bit stereo at
// 44.1 kHz. A longer sound is streamed.
static constexpr long long kMaxWholeSoundBytes = 64LL * 1024 * 1024;

namespace {

    using OnePlay::Framework::Stream;

    //----------------------------------------------------------------------------
    // Callbacks for loading an ogg file using Stream
    size_t readStream(void* ptr, size_t size, size_t nmemb, void* datasource) noexcept {
        assert(datasource);
        Stream* stream = reinterpret_cast<Stream*>(datasource);
        return stream->read(ptr, size, nmemb);
    }

    //----------------------------------------------------------------------------
    int seekStream(void* datasource, ogg_int64_t offset, int whence) noexcept {
        assert(datasource);
        Stream* stream = reinterpret_cast<Stream*>(datasource);
        return !stream->seek(offset, whence);
    }

    //----------------------------------------------------------------------------
    int closeStream(void* datasource) noexcept {
        assert(datasource);
        Stream* stream = reinterpret_cast<Stream*>(datasource);
        stream->close();
        return 0;
    }

    //----------------------------------------------------------------------------
    long tellStream(void* datasource) noexcept {
        assert(datasource);
        Stream* stream = reinterpret_cast<Stream*>(datasource);
        return stream->position();
    }

    //----------------------------------------------------------------------------
    /** Returns a little-endian unsigned number of 2 or 4 bytes. */
    [[nodiscard]] unsigned int littleEndian(const unsigned char* bytes, int count) noexcept {
        unsigned int value = 0;
        for (int i = count - 1; i >= 0; --i)
            value = (value << 8) | bytes[i];
        return value;
    }

    //----------------------------------------------------------------------------
    /** Returns the OpenAL format of a channel count and bit depth, or 0 for one OpenAL does not play. */
    [[nodiscard]] ALuint alFormat(unsigned int channels, unsigned int bits) noexcept {
        if (bits == 8 && channels == 1)
            return AL_FORMAT_MONO8;
        if (bits == 8 && channels == 2)
            return AL_FORMAT_STEREO8;
        if (bits == 16 && channels == 1)
            return AL_FORMAT_MONO16;
        if (bits == 16 && channels == 2)
            return AL_FORMAT_STEREO16;
        return 0;
    }

    //----------------------------------------------------------------------------
    /**
     * Reads the format section of a wave file, and skips its extension.
     *
     * @param stream The stream, at the format section.
     * @param format Set to the OpenAL format.
     * @param frequency Set to the sample frequency.
     * @return Nothing, or why the format cannot be read or played.
     */
    [[nodiscard]] Result<void> readWavFormat(Stream* stream, ALuint* format, ALuint* frequency) noexcept {
        unsigned char data[8];

        // Verify the wave fmt magic value meaning format.
        if (stream->read(data, 1, 8) != 8 || memcmp(data, "fmt ", 4) != 0) {
            Log::Error("Failed to verify the magic value for the wave file format.");
            return fail(ErrorCode::InvalidData);
        }
        const unsigned int sectionSize = littleEndian(data + 4, 4);

        // Check for a valid pcm format.
        if (stream->read(data, 1, 2) != 2 || data[1] != 0 || data[0] != 1) {
            Log::Error("Unsupported audio file format (must be a valid PCM format).");
            return fail(ErrorCode::UnsupportedFormat);
        }

        // Get the channel count (16-bit little-endian).
        if (stream->read(data, 1, 2) != 2) {
            Log::Error("Failed to read the wave file's channel count.");
            return fail(ErrorCode::ReadFailed);
        }
        const unsigned int channels = littleEndian(data, 2);

        // Get the sample frequency (32-bit little-endian).
        if (stream->read(data, 1, 4) != 4) {
            Log::Error("Failed to read the wave file's sample frequency.");
            return fail(ErrorCode::ReadFailed);
        }
        *frequency = littleEndian(data, 4);

        // The next 6 bytes hold the block size and bytes-per-second.
        // We don't need that info, so just read and ignore it.
        // We could use this later if we need to know the duration.
        if (stream->read(data, 1, 6) != 6) {
            Log::Error("Failed to read past the wave file's block size and bytes-per-second.");
            return fail(ErrorCode::ReadFailed);
        }

        // Get the bit depth (16-bit little-endian).
        if (stream->read(data, 1, 2) != 2) {
            Log::Error("Failed to read the wave file's bit depth.");
            return fail(ErrorCode::ReadFailed);
        }
        const unsigned int bits = littleEndian(data, 2);

        // Now convert the given channel count and bit depth into an OpenAL format.
        *format = alFormat(channels, bits);
        if (*format == 0) {
            Log::Error("Incompatible wave file format: {} channels of {} bits.", channels, bits);
            return fail(ErrorCode::UnsupportedFormat);
        }

        // A format header larger than 16 bytes has an extension, which is skipped. (It used to be
        // read into the 12-byte buffer here, whatever its size.)
        if (sectionSize > 16 && !stream->seek(sectionSize - 16, SEEK_CUR)) {
            Log::Error("Failed to skip the extension of the wave file's format header.");
            return fail(ErrorCode::ReadFailed);
        }
        return {};
    }

    //----------------------------------------------------------------------------
    /**
     * Reads the data section of a wave file into an OpenAL buffer: all of it, or the first part of a
     * streamed sound.
     *
     * @return Nothing, or why the data cannot be read or played.
     */
    [[nodiscard]] Result<void> loadWavData(Stream* stream, ALuint buffer, bool streamed,
                                           OnePlay::Audio::AudioStreamStateWav* streamState, ALuint format,
                                           ALuint frequency) noexcept {
        // Read how much data is remaining and buffer it up.
        unsigned int dataSize;
        if (stream->read(&dataSize, sizeof(int), 1) != 1) {
            Log::Error("Failed to read size of data section from wave file.");
            return fail(ErrorCode::ReadFailed);
        }

        if (streamed) {
            // Save streaming state for later use.
            streamState->dataStart = stream->position();
            streamState->dataSize = dataSize;
            streamState->format = format;
            streamState->frequency = frequency;

            // Limit data size to kStreamingBufferSize.
            if (dataSize > kStreamingBufferSize)
                dataSize = kStreamingBufferSize;
        }

        // The size comes from the file: allocate only what the file holds.
        if (!stream->hasBytesFor(dataSize)) {
            Log::Error("Failed to load wave file; its data section is longer than the file.");
            return fail(ErrorCode::InvalidData);
        }
        auto audioData = std::make_unique_for_overwrite<char[]>(dataSize);
        if (stream->read(audioData.get(), sizeof(char), dataSize) != dataSize) {
            Log::Error("Failed to load wave file; file is missing data.");
            return fail(ErrorCode::ReadFailed);
        }

        AL_CHECK(alBufferData(buffer, format, audioData.get(), dataSize, frequency));
        if (AL_LAST_ERROR())
            return fail(ErrorCode::AudioError);
        return {};
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Loads WAV audio data from a stream into an OpenAL buffer.
     * @param stream Pointer to the input stream containing WAV audio data.
     * @param buffer OpenAL buffer identifier where the audio data will be loaded.
     * @param streamed Indicates whether the audio should be streamed (true) or fully loaded (false).
     * @param streamState Pointer to an AudioStreamStateWav structure used to maintain WAV streaming state.
     * @return Nothing if the WAV audio data was loaded into the buffer; otherwise why it was not.
     */
    [[nodiscard]] Result<void> loadWav(Stream* stream, ALuint buffer, bool streamed,
                                       OnePlay::Audio::AudioStreamStateWav* streamState) noexcept {
        assert(stream);

        ALuint format = 0;
        ALuint frequency = 0;
        if (Result<void> read = readWavFormat(stream, &format, &frequency); !read)
            return read;

        // Read in the rest of the file a chunk (section) at a time, up to the data.
        unsigned char data[4];
        while (true) {
            // Check if we are at the end of the file without reading the data.
            if (stream->eof()) {
                Log::Error("Failed to load wave file; file appears to have no data.");
                return fail(ErrorCode::InvalidData);
            }

            // Read in the type of the next section of the file.
            if (stream->read(data, 1, 4) != 4) {
                Log::Error("Failed to read next section type from wave file.");
                return fail(ErrorCode::ReadFailed);
            }
            if (memcmp(data, "data", 4) == 0)
                return loadWavData(stream, buffer, streamed, streamState, format, frequency);

            // Another chunk, which is skipped: a fact ("fact"), a wave list ("wavl"), silence
            // ("slnt"), cues ("cue "), a playlist ("plst"), an associated data list ("list"), a label
            // ("labl"), a note ("note"), labeled text ("ltxt"), a sampler ("smpl") or an instrument
            // ("inst"). Its name is kept to report errors informatively.
            char chunk[5] = {0};
            memcpy(chunk, data, 4);

            // Read the chunk size.
            if (stream->read(data, 1, 4) != 4) {
                Log::Error("Failed to read size of '{}' chunk from wave file.", chunk);
                return fail(ErrorCode::ReadFailed);
            }

            // Seek past the chunk. seek() takes a long, which a corrupt size could make negative.
            const unsigned int chunkSize = littleEndian(data, 4);
            if (!stream->hasBytesFor(chunkSize) || !stream->seek(static_cast<long>(chunkSize), SEEK_CUR)) {
                Log::Error("Failed to seek past '{}' chunk in wave file.", chunk);
                return fail(ErrorCode::InvalidData);
            }
        }
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Loads Ogg Vorbis audio data from a stream into an OpenAL buffer.
     * @param stream Pointer to the input stream containing Ogg Vorbis audio data.
     * @param buffer OpenAL buffer identifier where the audio data will be loaded.
     * @param streamed Indicates whether the audio should be streamed (true) or fully loaded (false).
     * @param streamState Pointer to an AudioStreamStateOgg structure used to maintain Ogg streaming state.
     * @return Nothing if the Ogg audio data was loaded into the buffer; otherwise why it was not.
     */
    [[nodiscard]] Result<void> loadOgg(Stream* stream, ALuint buffer, bool streamed,
                                       OnePlay::Audio::AudioStreamStateOgg* streamState) noexcept {
        assert(stream);

        vorbis_info* info;
        ALenum format;
        long result;
        int section;
        long size = 0;

        std::ignore = stream->rewind();

        ov_callbacks callbacks{};
        callbacks.read_func = readStream;
        callbacks.seek_func = seekStream;
        callbacks.close_func = closeStream;
        callbacks.tell_func = tellStream;

        // ov_open_callbacks cleans up after itself when it fails.
        if ((result = ov_open_callbacks(stream, &streamState->oggFile, nullptr, 0, callbacks)) < 0) {
            Log::Error("Failed to open ogg file.");
            return fail(ErrorCode::InvalidData);
        }

        // Once open, the file is cleared on every return, except a successful one that streams:
        // the audio buffer then clears it when it is destroyed.
        struct OggFileCloser {
            OggVorbis_File* file;
            bool keepOpen;

            ~OggFileCloser() {
                if (!keepOpen)
                    ov_clear(file);
            }
        } closer{&streamState->oggFile, false};

        info = ov_info(&streamState->oggFile, -1);
        if (!info || info->channels < 1 || info->channels > 2) {
            Log::Error("Failed to load ogg file; it has {} channels, and the engine plays 1 or 2.",
                       info ? info->channels : 0);
            return fail(ErrorCode::UnsupportedFormat);
        }
        format = info->channels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16;

        // size = #samples * #channels * 2 (for 16 bit). The sample count comes from the file, and is
        // negative for a file that cannot seek.
        const ogg_int64_t sampleCount = ov_pcm_total(&streamState->oggFile, -1);
        if (sampleCount <= 0 || (!streamed && sampleCount * info->channels * 2 > kMaxWholeSoundBytes)) {
            Log::Error(
                "Failed to load ogg file; its length ({} samples) is unknown or too long to load whole: "
                "stream it instead.",
                sampleCount);
            return fail(sampleCount <= 0 ? ErrorCode::InvalidData : ErrorCode::OutOfMemory);
        }
        long data_size = static_cast<long>(std::min<ogg_int64_t>(sampleCount * info->channels * 2, LONG_MAX));

        if (streamed) {
            // Save streaming state for later use.
            streamState->dataStart = ov_pcm_tell(&streamState->oggFile);
            streamState->dataSize = data_size;
            streamState->format = format;
            streamState->frequency = info->rate;

            // Limit data size to kStreamingBufferSize.
            if (data_size > kStreamingBufferSize)
                data_size = kStreamingBufferSize;
        }

        auto data = std::make_unique_for_overwrite<char[]>(data_size);

        while (size < data_size) {
            result = ov_read(&streamState->oggFile, data.get() + size, data_size - size, 0, 2, 1, &section);
            if (result > 0) {
                size += result;
            } else if (result < 0) {
                Log::Error("Failed to read ogg file; file is missing data.");
                return fail(ErrorCode::ReadFailed);
            } else {
                break;
            }
        }

        if (size == 0) {
            Log::Error("Failed to read ogg file; unable to read any data.");
            return fail(ErrorCode::InvalidData);
        }

        AL_CHECK(alBufferData(buffer, format, data.get(), size, info->rate));
        if (AL_LAST_ERROR())
            return fail(ErrorCode::AudioError);

        closer.keepOpen = streamed;
        return {};
    }
}  // namespace

namespace OnePlay::Audio {

    //----------------------------------------------------------------------------
    AudioBuffer::AudioBuffer(Core::FactoryKey<AudioBuffer> /*key*/, const std::string& path,
                             std::span<const std::uint32_t, _kStreamingBufferQueueSize> buffers, bool streamed) noexcept
        : _buffersNeededCount(0)
        , _streamed(streamed)
        , _filePath(path) {
        std::ranges::copy(buffers, _alBufferQueue);
    }

    //----------------------------------------------------------------------------
    void AudioBuffer::purgeUnused() noexcept {
        std::erase_if(g_buffers, [](const std::weak_ptr<AudioBuffer>& cached) {
            return cached.expired();
        });
    }

    //----------------------------------------------------------------------------
    void AudioBuffer::finalize() noexcept {
        g_buffers.clear();
    }

    //----------------------------------------------------------------------------
    AudioBuffer::~AudioBuffer() {
        // The cache holds weak pointers, and drops expired ones itself when a buffer is created.
        if (_streamed && _streamStateOgg.get()) {
            ov_clear(&_streamStateOgg->oggFile);
        }

        for (size_t i = 0; i < _kStreamingBufferQueueSize; i++) {
            if (_alBufferQueue[i]) {
                AL_CHECK(alDeleteBuffers(1, &_alBufferQueue[i]));
                _alBufferQueue[i] = 0;
            }
        }
    }

    //----------------------------------------------------------------------------
    Result<AudioBufferPtr> AudioBuffer::create(const std::string& path, bool streamed) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        if (!streamed) {
            std::erase_if(g_buffers, [](const std::weak_ptr<AudioBuffer>& cached) {
                return cached.expired();
            });
            for (const std::weak_ptr<AudioBuffer>& cached : g_buffers) {
                if (AudioBufferPtr found = cached.lock(); found && found->_filePath == path)
                    return found;
            }
        }

        // Without an audio device (the audio controller logged why), there is no sound to load.
        if (alcGetCurrentContext() == nullptr) {
            Log::Error("Cannot load '{}': there is no audio device.", path);
            return fail(ErrorCode::AudioError);
        }

        // The OpenAL buffers, deleted on every return but the successful one.
        struct AlBuffers {
            std::array<ALuint, _kStreamingBufferQueueSize> names{};

            ~AlBuffers() {
                for (ALuint& name : names)
                    if (name)
                        AL_CHECK(alDeleteBuffers(1, &name));
            }
        } alBuffers;

        // Create 1 buffer for non-streamed sounds or full queue for streamed ones.
        const unsigned int queueSize = streamed ? _kStreamingBufferQueueSize : 1;
        for (size_t i = 0; i < queueSize; i++) {
            AL_CHECK(alGenBuffers(1, &alBuffers.names[i]));
            if (AL_LAST_ERROR()) {
                Log::Error("Failed to create OpenAL buffer; alGenBuffers error: {}", AL_LAST_ERROR());
                alBuffers.names[i] = 0;
                return fail(ErrorCode::AudioError);
            }
        }

        // Load sound file.
        std::unique_ptr<Stream> stream(FileSystem::open(path));
        if (stream.get() == nullptr || !stream->canRead()) {
            Log::Error("Failed to load audio file {}.", path);
            return fail(ErrorCode::FileNotFound);
        }

        // Read the file header
        char header[12];
        if (stream->read(header, 1, 12) != 12) {
            Log::Error("Invalid header for audio file {}.", path);
            return fail(ErrorCode::InvalidData);
        }

        // Check the file format, and fill at least one buffer with sound data.
        std::unique_ptr<AudioStreamStateWav> streamStateWav;
        std::unique_ptr<AudioStreamStateOgg> streamStateOgg;
        if (memcmp(header, "RIFF", 4) == 0) {
            streamStateWav = std::make_unique<AudioStreamStateWav>();
            if (Result<void> loaded = loadWav(stream.get(), alBuffers.names[0], streamed, streamStateWav.get());
                !loaded) {
                Log::Error("Invalid wave file: {}", path);
                return fail(loaded.error());
            }
        } else if (memcmp(header, "OggS", 4) == 0) {
            streamStateOgg = std::make_unique<AudioStreamStateOgg>();
            if (Result<void> loaded = loadOgg(stream.get(), alBuffers.names[0], streamed, streamStateOgg.get());
                !loaded) {
                Log::Error("Invalid ogg file: {}", path);
                return fail(loaded.error());
            }
        } else {
            Log::Error("Unsupported audio file: {}", path);
            return fail(ErrorCode::UnsupportedFormat);
        }

        const std::array<ALuint, _kStreamingBufferQueueSize> names = std::exchange(alBuffers.names, {});
        AudioBufferPtr buffer = std::make_shared<AudioBuffer>(Core::FactoryKey<AudioBuffer>{}, path, names, streamed);

        buffer->_fileStream = std::move(stream);
        buffer->_streamStateWav = std::move(streamStateWav);
        buffer->_streamStateOgg = std::move(streamStateOgg);
        if (buffer->_streamStateWav.get())
            buffer->_buffersNeededCount =
                (buffer->_streamStateWav->dataSize + kStreamingBufferSize - 1) / kStreamingBufferSize;
        else if (buffer->_streamStateOgg.get())
            buffer->_buffersNeededCount =
                (buffer->_streamStateOgg->dataSize + kStreamingBufferSize - 1) / kStreamingBufferSize;

        if (!streamed)
            g_buffers.emplace_back(buffer);

        return buffer;
    }

    //----------------------------------------------------------------------------
    bool AudioBuffer::streamData(std::uint32_t buffer, bool looped) noexcept {
        static char buffers[kStreamingBufferSize];

        if (_streamStateWav.get()) {
            ALsizei bytesRead = _fileStream->read(buffers, sizeof(char), kStreamingBufferSize);
            if (bytesRead != kStreamingBufferSize) {
                if (looped)
                    std::ignore = _fileStream->seek(_streamStateWav->dataStart, SEEK_SET);
            }
            if (bytesRead > 0)
                AL_CHECK(alBufferData(buffer, _streamStateWav->format, buffers, bytesRead, _streamStateWav->frequency));

            return bytesRead > 0 || looped;
        } else if (_streamStateOgg.get()) {
            int section;
            int result = 0;
            ALsizei bytesRead = 0;

            while (bytesRead < kStreamingBufferSize) {
                result = ov_read(&_streamStateOgg->oggFile, buffers + bytesRead, kStreamingBufferSize - bytesRead, 0, 2,
                                 1, &section);
                if (result > 0) {
                    bytesRead += result;
                } else {
                    if (looped)
                        ov_pcm_seek(&_streamStateOgg->oggFile, _streamStateOgg->dataStart);
                    break;
                }
            }

            if (bytesRead > 0)
                AL_CHECK(alBufferData(buffer, _streamStateOgg->format, buffers, bytesRead, _streamStateOgg->frequency));

            return (bytesRead > 0) || looped;
        }

        return false;
    }

}  // namespace OnePlay::Audio

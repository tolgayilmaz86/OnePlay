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

// Sound files, built byte by byte in the tests. Loading a sound needs an OpenAL device; the tests
// that parse files open the default one, and are skipped on a machine without sound.

#include <oneplay/Base.h>
#include <oneplay/audio/AudioModule.h>
#include <oneplay/audio/AudioSource.h>
#include <oneplay/audio/OpenAL.h>
#include <oneplay/framework/Game.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#include "TestSupport.h"

using OnePlay::Audio::AudioSource;
using OnePlay::Audio::AudioSourcePtr;
using OnePlay::Core::ErrorCode;
using OnePlay::Core::Result;

namespace {

    /** A game with the audio module, which audio sources need, but without a window or a loop. */
    class TestGame final : public OnePlay::Framework::Game {
    public:
        TestGame() noexcept {
            OnePlay::Audio::registerModule(*this);
        }
    };

    /** Opens the default audio device and makes it current, for as long as it lives. */
    class AudioDevice {
    public:
        AudioDevice() noexcept : _device(alcOpenDevice(nullptr)) {
            if (_device)
                _context = alcCreateContext(_device, nullptr);
            if (_context)
                alcMakeContextCurrent(_context);
        }

        AudioDevice(const AudioDevice&) = delete;
        AudioDevice& operator=(const AudioDevice&) = delete;

        ~AudioDevice() {
            alcMakeContextCurrent(nullptr);
            if (_context)
                alcDestroyContext(_context);
            if (_device)
                alcCloseDevice(_device);
        }

        explicit operator bool() const noexcept {
            return _context != nullptr;
        }

    private:
        ALCdevice* _device{nullptr};
        ALCcontext* _context{nullptr};
    };

    //----------------------------------------------------------------------------
    void appendU16(std::string& bytes, std::uint16_t value) noexcept {
        bytes.append(reinterpret_cast<const char*>(&value), sizeof(value));
    }

    //----------------------------------------------------------------------------
    void appendU32(std::string& bytes, std::uint32_t value) noexcept {
        bytes.append(reinterpret_cast<const char*>(&value), sizeof(value));
    }

    //----------------------------------------------------------------------------
    /**
     * Returns a mono wave file: a format chunk (with an extension of the given size after its 16
     * bytes), then a data chunk that claims dataSize bytes and holds four.
     */
    std::string makeWav(std::uint16_t bits, std::uint32_t extensionSize, std::uint32_t dataSize) noexcept {
        std::string bytes = "RIFF";
        appendU32(bytes, 0);  // the file size, which the loader does not read
        bytes += "WAVEfmt ";
        appendU32(bytes, 16 + extensionSize);
        appendU16(bytes, 1);  // PCM
        appendU16(bytes, 1);  // mono
        appendU32(bytes, 22050);
        appendU32(bytes, 22050 * bits / 8);
        appendU16(bytes, static_cast<std::uint16_t>(bits / 8));
        appendU16(bytes, bits);
        bytes.append(extensionSize, '\0');
        bytes += "data";
        appendU32(bytes, dataSize);
        bytes.append(4, '\0');
        return bytes;
    }

    //----------------------------------------------------------------------------
    /** Writes bytes to a file in the temporary folder and returns its path. */
    std::string writeSound(const std::string& name, const std::string& bytes) noexcept {
        const std::filesystem::path path = std::filesystem::temp_directory_path() / ("oneplay-tests-" + name);
        std::ofstream(path, std::ios::binary) << bytes;
        return path.generic_string();
    }

}  // namespace

TEST(AudioSource, WithoutADeviceLoadingASoundIsAnAudioErrorNotAHang) {
    // No context is current here: OpenAL Soft's alGetError then reports an error on every call,
    // which made the error check before each OpenAL call loop forever.
    const TestGame game;
    EXPECT_EQ(errorOf(AudioSource::create(writeSound("silent.wav", makeWav(16, 0, 4)))), ErrorCode::AudioError);
}

TEST(AudioSource, WaveFilesLoadAndCorruptOnesAreRefused) {
    const TestGame game;
    const AudioDevice device;
    if (!device)
        GTEST_SKIP() << "No audio device.";

    const Result<AudioSourcePtr> plain = AudioSource::create(writeSound("plain.wav", makeWav(16, 0, 4)));
    EXPECT_TRUE(plain.has_value());

    // A format extension used to be read into a 12-byte buffer on the stack, whatever its size.
    const Result<AudioSourcePtr> extended = AudioSource::create(writeSound("extended.wav", makeWav(16, 4096, 4)));
    EXPECT_TRUE(extended.has_value());

    EXPECT_EQ(errorOf(AudioSource::create(writeSound("huge.wav", makeWav(16, 0, 0x7FFFFFFF)))), ErrorCode::InvalidData);

    // Chunks before the data are skipped. A size over 2 GB used to go backwards where long has 32
    // bits: this one led back to its own chunk, for ever.
    std::string skipped = makeWav(16, 0, 4);
    std::string backwards = skipped;
    skipped.insert(skipped.find("data"), std::string("junk\x04\0\0\0skip", 12));
    backwards.insert(backwards.find("data"), "junk\xF8\xFF\xFF\xFF");
    EXPECT_TRUE(AudioSource::create(writeSound("skipped.wav", skipped)).has_value());
    EXPECT_EQ(errorOf(AudioSource::create(writeSound("backwards.wav", backwards))), ErrorCode::InvalidData);

    EXPECT_EQ(errorOf(AudioSource::create(writeSound("24bit.wav", makeWav(24, 0, 4)))), ErrorCode::UnsupportedFormat);
    EXPECT_EQ(errorOf(AudioSource::create(writeSound("not-a-sound.wav", "MThd, a MIDI file"))),
              ErrorCode::UnsupportedFormat);
    EXPECT_EQ(errorOf(AudioSource::create("no/such/sound.wav")), ErrorCode::FileNotFound);
}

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

#include <AL/al.h>
#include <AL/alc.h>
#include <vorbis/vorbisfile.h>

namespace OnePlay::Audio {
    /** The log module AL_CHECK reports failures under, whichever file it is used in. */
    inline constexpr char kOpenAlLogModule[] = "OpenAL";
}  // namespace OnePlay::Audio

/**
 * Executes the specified AL code, and logs the AL error it raised, if any.
 *
 * AL_LAST_ERROR() then tells the caller whether the code failed, so it can handle the failure.
 *
 * OpenAL keeps one error per context, and alGetError clears it, so one call clears an older error
 * first. (It is not called in a loop: without a current context, OpenAL Soft's alGetError reports
 * an error every time.)
 */
#define AL_CHECK(al_code)                                                                                   \
    do {                                                                                                    \
        static_cast<void>(alGetError());                                                                    \
        al_code;                                                                                            \
        g_alErrorCode = alGetError();                                                                       \
        if (g_alErrorCode != AL_NO_ERROR) {                                                                 \
            ::OnePlay::Utils::Logger::Module<::OnePlay::Audio::kOpenAlLogModule>::Error("{}: {}", #al_code, \
                                                                                        g_alErrorCode);     \
        }                                                                                                   \
    } while (0)

/** The last OpenAL error AL_CHECK read. */
extern ALenum g_alErrorCode;

/**
 * Accesses the most recently set global AL error.
 */
#define AL_LAST_ERROR() g_alErrorCode

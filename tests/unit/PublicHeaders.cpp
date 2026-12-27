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

// Every public header of the engine, through the umbrella header OnePlayLib/CMakeLists.txt makes,
// compiles without the libraries the engine hides: a game that includes the engine's headers
// compiles none of OpenGL's, OpenAL's, Vorbis', Bullet's, SDL's or windows.h. The engine's .cpp
// files include those through its internal headers (ONEPLAY_INTERNAL_HEADERS_REGEX lists them).
// Built without the precompiled header (tests/CMakeLists.txt), which could bring them in itself.

#include <oneplay/OnePlay.h>

#if defined(GL_TRIANGLES)
    #error "A public header includes OpenGL's headers: include oneplay/GL.h in the .cpp instead."
#endif
#if defined(AL_NONE) || defined(ALC_NO_ERROR)
    #error "A public header includes OpenAL's headers: include oneplay/audio/OpenAL.h in the .cpp instead."
#endif
#if defined(_OV_FILE_H_)
    #error "A public header includes Vorbis' headers: include oneplay/audio/OpenAL.h in the .cpp instead."
#endif
#if defined(BT_BULLET_VERSION)
    #error "A public header includes Bullet's headers: use oneplay/physics/BulletFwd.h."
#endif
#if defined(SDL_h_) || defined(_WINDOWS_)
    #error "A public header includes the platform's headers (SDL or windows.h)."
#endif

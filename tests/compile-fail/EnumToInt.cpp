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

// A scoped enum does not turn into an integer, or into another enum, on its own: passing a
// texture filter where a GL value or an int is expected does not compile.
// expect-error: C2440|C2664|conversion from|could not convert|no viable conversion|cannot convert|cannot initialize

#include <oneplay/Base.h>
#include <oneplay/renderer/Texture.h>

using OnePlay::Renderer::Texture;

//----------------------------------------------------------------------------
int
filterValue(Texture::Filter filter) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    int value = filter;
#else
    int value = static_cast<int>(filter);
#endif
    return value;
}

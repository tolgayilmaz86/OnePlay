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

// A profiler measures the time until it is destroyed. One that is not kept in a variable is
// destroyed at once and measures nothing, so that does not compile.
// expect-error: C4834|unused-result|nodiscard

#include <oneplay/Base.h>
#include <oneplay/utils/Profiler.h>

using OnePlay::Utils::Profiler;

//----------------------------------------------------------------------------
void
loadScene() noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    Profiler("scene load");
#else
    const Profiler profiler("scene load");
#endif
}

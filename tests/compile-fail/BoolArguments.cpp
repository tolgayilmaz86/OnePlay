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

// findNode(id, true, false) did not say which flag was which. Options are named now, and a bare
// bool does not convert to them.
// expect-error: C2660|C2664|no matching|cannot convert|could not convert|too many arguments

#include <oneplay/Base.h>
#include <oneplay/scenes/Scene.h>

using OnePlay::Scenes::Node;
using OnePlay::Scenes::Scene;

//----------------------------------------------------------------------------
Node*
findWheel(const Scene& scene) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    return scene.findNode("wheel", true, false);
#else
    return scene.findNode("wheel", {.exactMatch = false});
#endif
}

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

// An angle's unit is part of its type: a function that takes an angle takes Radians, which
// Degrees (and 90_deg) convert to, but a plain float does not. The unit must be written down.
// expect-error: C2664|cannot convert|could not convert|no viable conversion|no matching

#include <oneplay/Base.h>
#include <oneplay/math/Transform.h>

using OnePlay::Math::Radians;
using OnePlay::Math::Transform;
using namespace OnePlay::Literals;

//----------------------------------------------------------------------------
void
turn(Transform& transform, float yaw) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    transform.rotateY(yaw);
#else
    transform.rotateY(Radians(yaw));
    transform.rotateX(90_deg);
#endif
}

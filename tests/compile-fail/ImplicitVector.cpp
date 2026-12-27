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

// A pointer does not turn into a vector by accident: the constructors that read values through
// a pointer are explicit, so `Vector3 v = values;` or passing a float* where a Vector3 is expected
// does not compile.
// expect-error: C2440|C2664|conversion from|could not convert|no viable conversion

#include <oneplay/Base.h>
#include <oneplay/math/Vector3.h>

using OnePlay::Math::Vector3;

//----------------------------------------------------------------------------
Vector3
fromValues(const float* values) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    Vector3 v = values;
#else
    Vector3 v(values);
#endif
    return v;
}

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

// Result has no value(). std::expected::value() throws when there is no value, which ends a
// program built without exceptions; check the result, then use * or ->. (The ONEPLAY_STD_EXPECTED
// build leaves this test out, since std::expected has value().)
// expect-error: C2039|has no member|no member named

#include <oneplay/Base.h>
#include <oneplay/core/Result.h>

using OnePlay::Core::ErrorCode;
using OnePlay::Core::fail;
using OnePlay::Core::Result;

//----------------------------------------------------------------------------
[[nodiscard]] Result<int>
count(bool ok) noexcept {
    if (!ok)
        return fail(ErrorCode::NotFound);
    return 3;
}

//----------------------------------------------------------------------------
int
countOrZero() noexcept {
    const Result<int> result = count(true);
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    return result.value();
#else
    return result ? *result : 0;
#endif
}

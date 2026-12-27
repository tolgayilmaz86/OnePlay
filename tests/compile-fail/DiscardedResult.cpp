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

// A Result from a function cannot be thrown away, whether Result is the engine's own type or
// std::expected: every function that returns one is [[nodiscard]].
// expect-error: C4834|unused-result

#include <oneplay/Base.h>
#include <oneplay/core/Result.h>

#include <tuple>

using OnePlay::Core::ErrorCode;
using OnePlay::Core::fail;
using OnePlay::Core::Result;

//----------------------------------------------------------------------------
[[nodiscard]] Result<int>
load(bool ok) noexcept {
    if (!ok)
        return fail(ErrorCode::ReadFailed);
    return 1;
}

//----------------------------------------------------------------------------
void
loadAndForget() noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    load(true);
#else
    std::ignore = load(true);
#endif
}

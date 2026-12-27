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

// A Result of a pointer does not turn into the pointer: the caller has to check for the error
// before taking the value out.
// expect-error: C2440|conversion from|no viable conversion

#include <oneplay/Base.h>
#include <oneplay/core/Result.h>

#include <memory>

using OnePlay::Core::ErrorCode;
using OnePlay::Core::fail;
using OnePlay::Core::Result;

//----------------------------------------------------------------------------
[[nodiscard]] Result<std::shared_ptr<int>>
create(bool ok) noexcept {
    if (!ok)
        return fail(ErrorCode::InvalidArgument);
    return std::make_shared<int>(1);
}

//----------------------------------------------------------------------------
int
useUnchecked() noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    const std::shared_ptr<int> value = create(true);
#else
    const Result<std::shared_ptr<int>> result = create(true);
    if (!result)
        return 0;
    const std::shared_ptr<int> value = *result;
#endif
    return *value;
}

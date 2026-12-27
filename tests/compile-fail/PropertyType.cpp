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

// Properties::get<T> reads only the types it knows how to parse; asking for another does not
// compile, rather than reading garbage.
// expect-error: C2672|C7602|no matching|constraints not satisfied|ReadableProperty

#include <oneplay/Base.h>
#include <oneplay/scenes/Properties.h>

#include <optional>

using OnePlay::Scenes::Properties;

//----------------------------------------------------------------------------
double
readSpeed(const Properties& properties) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    return properties.get<double>("speed").value_or(1.0);
#else
    return properties.get<float>("speed").value_or(1.0f);
#endif
}

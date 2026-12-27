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

// A mesh part's index format comes from the type of its indices, so only 8-, 16- and 32-bit
// unsigned integers are indices: signed or wider ones do not compile, and no format can disagree
// with the data.
// expect-error: C2672|C2664|no matching|constraints not satisfied|IndexRange

#include <oneplay/Base.h>
#include <oneplay/graphics/Mesh.h>

#include <cstdint>

using OnePlay::Graphics::Mesh;

//----------------------------------------------------------------------------
void
addTriangle(Mesh& mesh) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    const int indices[] = {0, 1, 2};
#else
    const std::uint16_t indices[] = {0, 1, 2};
#endif
    mesh.addPart(Mesh::TRIANGLES, indices);
}

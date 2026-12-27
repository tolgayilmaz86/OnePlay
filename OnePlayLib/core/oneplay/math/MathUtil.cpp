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
#include <oneplay/Base.h>
#include <oneplay/math/MathUtil.h>

namespace OnePlay::Math {
    // smooth() is now a function template defined in MathUtil.h.
    // Explicit instantiations for float (the engine-wide default) are provided here
    // so callers that include only the header do not pay for duplicate codegen.
    template void MathUtil::smooth<float>(float*, float, float, float);
    template void MathUtil::smooth<float>(float*, float, float, float, float);
    template void MathUtil::smooth<double>(double*, double, double, double);
    template void MathUtil::smooth<double>(double*, double, double, double, double);

}  // namespace OnePlay::Math

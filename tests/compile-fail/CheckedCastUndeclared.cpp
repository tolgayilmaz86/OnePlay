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

// A class that only inherits isKindOf would answer as its base class, so a checked cast to it
// would pass for any object of the base: checkedCast refuses such a class at compile time.
// expect-error: C2672|C7602|no matching|constraints not satisfied|DeclaresKind

#include <oneplay/Base.h>
#include <oneplay/core/TypeId.h>

using OnePlay::Core::checkedCast;
using OnePlay::Core::TypeId;
using OnePlay::Core::typeId;

struct Shape {
    virtual ~Shape() = default;

    [[nodiscard]] virtual bool isKindOf(TypeId type) const noexcept {
        return type == typeId<Shape>();
    }
};

struct Tagged : Shape {
    [[nodiscard]] bool isKindOf(TypeId type) const noexcept override {
        return type == typeId<Tagged>() || Shape::isKindOf(type);
    }
};

struct Untagged : Shape {};

//----------------------------------------------------------------------------
bool
isUntagged(Shape* shape) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    return checkedCast<Untagged>(shape) != nullptr;
#else
    return checkedCast<Tagged>(shape) != nullptr;
#endif
}

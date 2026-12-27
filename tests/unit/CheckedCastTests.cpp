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

// Core::checkedCast: a downcast that checks the object's class first, without run-time type
// information.

#include <oneplay/Base.h>
#include <oneplay/core/TypeId.h>

#include "TestSupport.h"

using OnePlay::Core::checkedCast;
using OnePlay::Core::TypeId;
using OnePlay::Core::typeId;

namespace {

    struct Shape {
        virtual ~Shape() = default;

        [[nodiscard]] virtual bool isKindOf(TypeId type) const noexcept {
            return type == typeId<Shape>();
        }
    };

    struct Rectangle : Shape {
        [[nodiscard]] bool isKindOf(TypeId type) const noexcept override {
            return type == typeId<Rectangle>() || Shape::isKindOf(type);
        }
    };

    struct Square final : Rectangle {
        [[nodiscard]] bool isKindOf(TypeId type) const noexcept override {
            return type == typeId<Square>() || Rectangle::isKindOf(type);
        }
    };

    struct Circle final : Shape {
        [[nodiscard]] bool isKindOf(TypeId type) const noexcept override {
            return type == typeId<Circle>() || Shape::isKindOf(type);
        }
    };

}  // namespace

TEST(CheckedCast, GivesTheObjectAsItsClassOrABaseClassAndNullptrForAnotherClass) {
    Square square;
    Circle circle;
    Shape* shapes[] = {&square, &circle};

    EXPECT_EQ(checkedCast<Square>(shapes[0]), &square);
    EXPECT_EQ(checkedCast<Rectangle>(shapes[0]), &square);
    EXPECT_EQ(checkedCast<Circle>(shapes[0]), nullptr);
    EXPECT_EQ(checkedCast<Rectangle>(shapes[1]), nullptr);
    EXPECT_EQ(checkedCast<Circle>(shapes[1]), &circle);
    EXPECT_EQ(checkedCast<Circle>(static_cast<Shape*>(nullptr)), nullptr);
}

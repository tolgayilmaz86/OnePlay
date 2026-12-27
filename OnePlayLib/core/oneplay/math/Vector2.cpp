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
#include <oneplay/math/Vector2.h>

namespace OnePlay::Math {

    //----------------------------------------------------------------------------
    Vector2::Vector2(float x, float y) noexcept : x(x), y(y) {}

    //----------------------------------------------------------------------------
    Vector2::Vector2(const float* array) noexcept {
        set(array);
    }

    //----------------------------------------------------------------------------
    Vector2::Vector2(const Vector2& p1, const Vector2& p2) noexcept {
        set(p1, p2);
    }

    //----------------------------------------------------------------------------
    const Vector2& Vector2::zero() noexcept {
        static Vector2 value(0.0f, 0.0f);
        return value;
    }

    //----------------------------------------------------------------------------
    const Vector2& Vector2::one() noexcept {
        static Vector2 value(1.0f, 1.0f);
        return value;
    }

    //----------------------------------------------------------------------------
    const Vector2& Vector2::unitX() noexcept {
        static Vector2 value(1.0f, 0.0f);
        return value;
    }

    //----------------------------------------------------------------------------
    const Vector2& Vector2::unitY() noexcept {
        static Vector2 value(0.0f, 1.0f);
        return value;
    }

    //----------------------------------------------------------------------------
    Radians Vector2::angle(const Vector2& v1, const Vector2& v2) noexcept {
        float dz = v1.x * v2.y - v1.y * v2.x;
        return Radians(atan2f(fabsf(dz) + kFloatSmall, dot(v1, v2)));
    }

    //----------------------------------------------------------------------------
    void Vector2::add(const Vector2& v1, const Vector2& v2, Vector2* dst) noexcept {
        assert(dst);

        dst->x = v1.x + v2.x;
        dst->y = v1.y + v2.y;
    }

    //----------------------------------------------------------------------------
    void Vector2::clamp(const Vector2& min, const Vector2& max) noexcept {
        assert(!(min.x > max.x || min.y > max.y));

        // Clamp the x, y values.
        x = std::clamp(x, min.x, max.x);
        y = std::clamp(y, min.y, max.y);
    }

    //----------------------------------------------------------------------------
    void Vector2::clamp(const Vector2& v, const Vector2& min, const Vector2& max, Vector2* dst) noexcept {
        assert(dst);
        assert(!(min.x > max.x || min.y > max.y));

        // Clamp the x, y values.
        dst->x = std::clamp(v.x, min.x, max.x);
        dst->y = std::clamp(v.y, min.y, max.y);
    }

    //----------------------------------------------------------------------------
    float Vector2::dot(const Vector2& v1, const Vector2& v2) noexcept {
        return (v1.x * v2.x + v1.y * v2.y);
    }

    //----------------------------------------------------------------------------
    void Vector2::scale(const Vector2& scale) noexcept {
        x *= scale.x;
        y *= scale.y;
    }

    //----------------------------------------------------------------------------
    void Vector2::rotate(const Vector2& point, Radians angle) noexcept {
        const float sinAngle = std::sin(angle.value());
        const float cosAngle = std::cos(angle.value());

        if (point.isZero()) {
            float tempX = x * cosAngle - y * sinAngle;
            y = y * cosAngle + x * sinAngle;
            x = tempX;
        } else {
            float tempX = x - point.x;
            float tempY = y - point.y;

            x = tempX * cosAngle - tempY * sinAngle + point.x;
            y = tempY * cosAngle + tempX * sinAngle + point.y;
        }
    }

    //----------------------------------------------------------------------------
    void Vector2::set(float x, float y) noexcept {
        this->x = x;
        this->y = y;
    }

    //----------------------------------------------------------------------------
    void Vector2::set(const float* array) noexcept {
        assert(array);

        x = array[0];
        y = array[1];
    }

    //----------------------------------------------------------------------------
    void Vector2::set(const Vector2& v) noexcept {
        this->x = v.x;
        this->y = v.y;
    }

    //----------------------------------------------------------------------------
    void Vector2::set(const Vector2& p1, const Vector2& p2) noexcept {
        x = p2.x - p1.x;
        y = p2.y - p1.y;
    }

    //----------------------------------------------------------------------------
    void Vector2::subtract(const Vector2& v1, const Vector2& v2, Vector2* dst) noexcept {
        assert(dst);

        dst->x = v1.x - v2.x;
        dst->y = v1.y - v2.y;
    }

}  // namespace OnePlay::Math

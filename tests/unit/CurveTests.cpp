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

// Math::Curve: interpolation between its points, easing, and blending a loop.

#include <oneplay/Base.h>
#include <oneplay/math/Curve.h>

#include <cmath>

#include "TestSupport.h"

using OnePlay::Math::Curve;

namespace {

    //----------------------------------------------------------------------------
    /** Returns a curve of one value through the given points, all of one type. */
    OnePlay::Math::CurvePtr makeCurve(Curve::InterpolationType type) noexcept {
        auto curve = Curve::create(4u, 1u);
        const float times[] = {0.0f, 0.25f, 0.75f, 1.0f};
        const float values[] = {0.0f, 2.0f, -1.0f, 3.0f};
        for (unsigned int i = 0; i < 4; ++i)
            curve->setPoint(i, times[i], &values[i], type);
        return curve;
    }

}  // namespace

TEST(Curve, PassesThroughItsPointsAndEasesBetweenThem) {
    auto linear = makeCurve(Curve::LINEAR);
    float value = 0.0f;
    linear->evaluate(0.25f, &value);
    EXPECT_FLOAT_EQ(value, 2.0f);
    linear->evaluate(0.5f, &value);
    EXPECT_FLOAT_EQ(value, 0.5f);

    // Quadratic easing in is t squared: a quarter of the way at half the time.
    auto easing = makeCurve(Curve::QUADRATIC_IN);
    easing->evaluate(0.5f, &value);
    EXPECT_FLOAT_EQ(value, 2.0f + (-1.0f - 2.0f) * 0.25f);

    auto step = makeCurve(Curve::STEP);
    step->evaluate(0.5f, &value);
    EXPECT_FLOAT_EQ(value, 2.0f);
}

TEST(Curve, EveryKindCanBlendALoopPastItsEndAndBeforeItsStart) {
    // B-spline and smooth curves read the points around the two they blend; when blending a loop,
    // those reads went past the last point.
    for (const Curve::InterpolationType type :
         {Curve::BSPLINE, Curve::SMOOTH, Curve::HERMITE, Curve::FLAT, Curve::LINEAR, Curve::BOUNCE_IN_OUT}) {
        auto curve = makeCurve(type);
        for (const float time : {-0.2f, -0.05f, 1.05f, 1.2f}) {
            float value = 0.0f;
            curve->evaluate(time, 0.0f, 1.0f, 0.25f, &value);
            EXPECT_TRUE(std::isfinite(value));
        }
    }
}

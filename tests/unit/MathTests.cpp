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
#include <oneplay/graphics/BoundingBox.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/math/Matrix.h>
#include <oneplay/math/Quaternion.h>
#include <oneplay/math/Transform.h>
#include <oneplay/math/Vector3.h>

#include <array>
#include <cmath>
#include <format>
#include <span>

#include "TestSupport.h"

using namespace OnePlay;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Literals;

namespace {

    constexpr float kTestTolerance = 1e-5f;

    //----------------------------------------------------------------------------
    /** Returns true if two numbers are equal within kTestTolerance. */
    [[nodiscard]] bool nearlyEqual(float actual, float expected) noexcept {
        return std::abs(actual - expected) <= kTestTolerance;
    }

    //----------------------------------------------------------------------------
    /** Passes if two vectors are equal within kTestTolerance, component by component. */
    [[nodiscard]] testing::AssertionResult nearlyEqual(const Vector3& actual, const Vector3& expected) {
        if (nearlyEqual(actual.x, expected.x) && nearlyEqual(actual.y, expected.y) && nearlyEqual(actual.z, expected.z))
            return testing::AssertionSuccess();
        return testing::AssertionFailure()
               << testing::PrintToString(actual) << " is not " << testing::PrintToString(expected);
    }

    //----------------------------------------------------------------------------
    /** Passes if two quaternions are equal within kTestTolerance, component by component. */
    [[nodiscard]] testing::AssertionResult nearlyEqual(const Quaternion& actual, const Quaternion& expected) {
        if (nearlyEqual(actual.x, expected.x) && nearlyEqual(actual.y, expected.y) &&
            nearlyEqual(actual.z, expected.z) && nearlyEqual(actual.w, expected.w))
            return testing::AssertionSuccess();
        return testing::AssertionFailure()
               << std::format("({}, {}, {}, {}) is not ({}, {}, {}, {})", actual.x, actual.y, actual.z, actual.w,
                              expected.x, expected.y, expected.z, expected.w);
    }

}  // namespace

TEST(Vector3, CrossAndDotProductsFollowTheRightHandRule) {
    Vector3 cross;
    Vector3::cross(Vector3::unitX(), Vector3::unitY(), &cross);
    EXPECT_TRUE(nearlyEqual(cross, Vector3::unitZ()));

    EXPECT_FLOAT_EQ(Vector3::dot(Vector3::unitX(), Vector3::unitY()), 0.0f);
    EXPECT_FLOAT_EQ(Vector3::dot(Vector3(1, 2, 3), Vector3(4, 5, 6)), 32.0f);
}

TEST(Vector3, NormalizeGivesUnitLengthAndLeavesAZeroVectorUnchanged) {
    Vector3 v(3.0f, 0.0f, 4.0f);
    v.normalize();
    EXPECT_FLOAT_EQ(v.length(), 1.0f);
    EXPECT_TRUE(nearlyEqual(v, Vector3(0.6f, 0.0f, 0.8f)));

    Vector3 zero = Vector3::zero();
    zero.normalize();
    EXPECT_TRUE(nearlyEqual(zero, Vector3::zero()));
}

TEST(Math, VectorsMatricesAndQuaternionsTakeAnArrayOfExactlyTheirSize) {
    const std::array<float, 3> xyz{1.0f, 2.0f, 3.0f};
    EXPECT_TRUE(nearlyEqual(Vector3(xyz), Vector3(1.0f, 2.0f, 3.0f)));

    const float xyzw[4]{0.0f, 0.0f, 0.0f, 1.0f};
    EXPECT_TRUE(Quaternion(xyzw).isIdentity());

    float identity[16]{};
    for (int i = 0; i < 4; ++i)
        identity[i * 5] = 1.0f;
    EXPECT_TRUE(Matrix(std::span<const float, 16>(identity)).isIdentity());
}

TEST(Angles, DegreesConvertToRadiansAndBackOnlyWhenAsked) {
    constexpr Radians quarter = 90_deg;
    static_assert(quarter > 1.5_rad && quarter < 1.6_rad);
    EXPECT_FLOAT_EQ(quarter.value(), kPiOver2);
    EXPECT_FLOAT_EQ(Degrees(Radians(kPi)).value(), 180.0f);
    EXPECT_FLOAT_EQ((-45_deg * 2.0f).value(), -90.0f);
    EXPECT_FLOAT_EQ((Radians(1.0f) + 90_deg).value(), 1.0f + kPiOver2);

    Transform transform;
    transform.rotateY(180_deg);
    Vector3 axis;
    EXPECT_FLOAT_EQ(Degrees(transform.getRotation(axis)).value(), 180.0f);
    EXPECT_TRUE(nearlyEqual(axis, Vector3::unitY()));
}

TEST(Matrix, TimesItsInverseIsTheIdentity) {
    Matrix m = Matrix::createTranslation(1.0f, 2.0f, 3.0f) * Matrix::createRotation(Vector3::unitY(), 0.7_rad);
    Matrix inverse;
    ASSERT_TRUE(m.invert(&inverse));

    const Matrix product = m * inverse;
    for (int i = 0; i < 16; ++i)
        EXPECT_NEAR(product.m[i], Matrix::identity().m[i], kTestTolerance) << "element " << i;
}

TEST(Matrix, ASingularMatrixCannotBeInverted) {
    Matrix inverse;
    EXPECT_FALSE(Matrix::zero().invert(&inverse));
}

TEST(Matrix, TransformPointAppliesTranslationTransformVectorDoesNot) {
    const Matrix translation = Matrix::createTranslation(1.0f, 2.0f, 3.0f);

    Vector3 point;
    translation.transformPoint(Vector3::zero(), &point);
    EXPECT_TRUE(nearlyEqual(point, Vector3(1.0f, 2.0f, 3.0f)));

    Vector3 vector;
    translation.transformVector(Vector3::unitX(), &vector);
    EXPECT_TRUE(nearlyEqual(vector, Vector3::unitX()));
}

TEST(Quaternion, FromAxisAndAngleRotatesLikeTheMatchingMatrix) {
    Quaternion rotation;
    Quaternion::createFromAxisAngle(Vector3::unitY(), 90_deg, &rotation);

    Vector3 rotated;
    Matrix::createRotation(rotation).transformVector(Vector3::unitX(), &rotated);
    // Rotating +X by 90 degrees about +Y gives -Z.
    EXPECT_TRUE(nearlyEqual(rotated, Vector3(0.0f, 0.0f, -1.0f)));
}

TEST(Quaternion, SlerpReturnsItsEndPointsAt0And1AndTheHalfwayRotationAtHalf) {
    const Quaternion a = Quaternion::identity();
    Quaternion b;
    Quaternion::createFromAxisAngle(Vector3::unitZ(), 1_rad, &b);
    Quaternion half;
    Quaternion::createFromAxisAngle(Vector3::unitZ(), 0.5_rad, &half);

    Quaternion result;
    Quaternion::slerp(a, b, 0.0f, &result);
    EXPECT_TRUE(nearlyEqual(result, a));
    Quaternion::slerp(a, b, 1.0f, &result);
    EXPECT_TRUE(nearlyEqual(result, b));
    Quaternion::slerp(a, b, 0.5f, &result);
    EXPECT_TRUE(nearlyEqual(result, half));
}

TEST(Rectangle, IntersectGivesTheOverlapOrAnEmptyRectangle) {
    Rectangle overlap;
    EXPECT_TRUE(Rectangle::intersect(Rectangle(0, 0, 10, 10), Rectangle(5, 5, 10, 10), &overlap));
    EXPECT_EQ(overlap, Rectangle(5, 5, 5, 5));

    EXPECT_FALSE(Rectangle::intersect(Rectangle(0, 0, 1, 1), Rectangle(2, 2, 1, 1), &overlap));
    EXPECT_TRUE(overlap.isEmpty());
}

TEST(Rectangle, CombineCoversBothRectangles) {
    Rectangle combined;
    Rectangle::combine(Rectangle(0, 0, 1, 1), Rectangle(2, 3, 1, 1), &combined);
    EXPECT_EQ(combined, Rectangle(0, 0, 3, 4));
}

TEST(BoundingBox, IntersectsOverlappingBoxesAndNotSeparateOnes) {
    const BoundingBox box(Vector3(0, 0, 0), Vector3(1, 1, 1));
    EXPECT_TRUE(box.intersects(BoundingBox(Vector3(0.5f, 0.5f, 0.5f), Vector3(2, 2, 2))));
    EXPECT_FALSE(box.intersects(BoundingBox(Vector3(2, 2, 2), Vector3(3, 3, 3))));
}

TEST(Matrix, IsIdentityComparesValuesSoMinusZeroCountsAsZero) {
    Matrix m = Matrix::identity();
    EXPECT_TRUE(m.isIdentity());
    m.m[1] = -0.0f;
    EXPECT_TRUE(m.isIdentity());
    m.m[1] = 0.5f;
    EXPECT_FALSE(m.isIdentity());
}

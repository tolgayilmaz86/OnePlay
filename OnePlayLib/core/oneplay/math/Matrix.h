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
#pragma once

#include <oneplay/Base.h>
#include <oneplay/math/Angle.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/math/Vector4.h>

#include <span>

namespace OnePlay::Graphics {
    class Plane;
}  // namespace OnePlay::Graphics

namespace OnePlay::Math {

    class Quaternion;

    /**
     * Defines a 4 x 4 floating point matrix representing a 3D transformation.
     *
     * Vectors are treated as columns, resulting in a matrix that is represented as follows,
     * where x, y and z are the translation components of the matrix:
     *
     * 1  0  0  x
     * 0  1  0  y
     * 0  0  1  z
     * 0  0  0  1
     *
     * This matrix class is directly compatible with OpenGL since its elements are
     * laid out in memory exactly as they are expected by OpenGL.
     * The matrix uses column-major format such that array indices increase down column first.
     * Since matrix multiplication is not commutative, multiplication must be done in the
     * correct order when combining transformations. Suppose we have a translation
     * matrix T and a rotation matrix R. To first rotate an object around the origin
     * and then translate it, you would multiply the two matrices as TR.
     *
     * Likewise, to first translate the object and then rotate it, you would do RT.
     * So generally, matrices must be multiplied in the reverse order in which you
     * want the transformations to take place (this also applies to
     * the scale, rotate, and translate methods below; these methods are convenience
     * methods for post-multiplying by a matrix representing a scale, rotation, or translation).
     *
     * In the case of repeated local transformations (i.e. rotate around the Z-axis by 0.76 radians,
     * then translate by 2.1 along the X-axis, then ...), it is better to use the Transform class
     * (which is optimized for that kind of usage).
     *
     * @see Transform
     */
    class Matrix {
    public:
        /**
         * Stores the columns of this 4x4 matrix.
         * */
        float m[16];

        /**
         * Constructs a matrix initialized to the identity matrix:
         *
         * 1  0  0  0
         * 0  1  0  0
         * 0  0  1  0
         * 0  0  0  1
         */
        Matrix() noexcept;

        /**
         * Constructs a matrix initialized to the specified value.
         *
         * @param m11 The first element of the first row.
         * @param m12 The second element of the first row.
         * @param m13 The third element of the first row.
         * @param m14 The fourth element of the first row.
         * @param m21 The first element of the second row.
         * @param m22 The second element of the second row.
         * @param m23 The third element of the second row.
         * @param m24 The fourth element of the second row.
         * @param m31 The first element of the third row.
         * @param m32 The second element of the third row.
         * @param m33 The third element of the third row.
         * @param m34 The fourth element of the third row.
         * @param m41 The first element of the fourth row.
         * @param m42 The second element of the fourth row.
         * @param m43 The third element of the fourth row.
         * @param m44 The fourth element of the fourth row.
         */
        Matrix(float m11, float m12, float m13, float m14, float m21, float m22, float m23, float m24, float m31,
               float m32, float m33, float m34, float m41, float m42, float m43, float m44) noexcept;

        /**
         * Creates a matrix initialized to the specified column-major array.
         *
         * The passed-in array is in column-major order, so the memory layout of the array is as follows:
         *
         *     0   4   8   12
         *     1   5   9   13
         *     2   6   10  14
         *     3   7   11  15
         *
         * @param m An array containing 16 elements in column-major order.
         */
        explicit Matrix(const float* m) noexcept;

        /**
         * Creates a matrix from exactly 16 values in column-major order, such as a float[16] or a
         * std::array<float, 16>. Values of another count do not compile.
         *
         * @param m The 16 elements in column-major order.
         */
        explicit Matrix(std::span<const float, 16> m) noexcept : Matrix(m.data()) {}

        /**
         * Constructs a new matrix by copying the values from the specified matrix.
         *
         * @param copy The matrix to copy.
         */
        Matrix(const Matrix& copy) = default;

        /**
         * Destructor.
         */
        ~Matrix() = default;

        /**
         * Returns the identity matrix:
         *
         * 1  0  0  0
         * 0  1  0  0
         * 0  0  1  0
         * 0  0  0  1
         *
         * @return The identity matrix.
         */
        [[nodiscard]] static const Matrix& identity() noexcept;

        /**
         * Returns the matrix with all zeros.
         *
         * @return The matrix with all zeros.
         */
        [[nodiscard]] static const Matrix& zero() noexcept;

        /**
         * Creates a view matrix based on the specified input parameters.
         *
         * @param eyePosition The eye position.
         * @param targetPosition The target's center position.
         * @param up The up vector.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createLookAt(const Vector3& eyePosition, const Vector3& targetPosition,
                                                 const Vector3& up) noexcept;

        /**
         * Creates a view matrix based on the specified input parameters.
         *
         * @param eyePositionX The eye x-coordinate position.
         * @param eyePositionY The eye y-coordinate position.
         * @param eyePositionZ The eye z-coordinate position.
         * @param targetCenterX The target's center x-coordinate position.
         * @param targetCenterY The target's center y-coordinate position.
         * @param targetCenterZ The target's center z-coordinate position.
         * @param upX The up vector x-coordinate value.
         * @param upY The up vector y-coordinate value.
         * @param upZ The up vector z-coordinate value.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createLookAt(float eyePositionX, float eyePositionY, float eyePositionZ,
                                                 float targetCenterX, float targetCenterY, float targetCenterZ,
                                                 float upX, float upY, float upZ) noexcept;

        /**
         * Builds a perspective projection matrix based on a field of view and returns by value.
         *
         * Projection space refers to the space after applying projection transformation from view space.
         * After the projection transformation, visible content has x- and y-coordinates ranging from -1 to 1,
         * and a z-coordinate ranging from 0 to 1. To obtain the viewable area (in world space) of a scene,
         * create a BoundingFrustum and pass the combined view and projection matrix to the constructor.
         *
         * @param fieldOfView The field of view in the y direction, e.g. 45_deg.
         * @param aspectRatio The aspect ratio, defined as view space width divided by height.
         * @param zNearPlane The distance to the near view plane.
         * @param zFarPlane The distance to the far view plane.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createPerspective(Radians fieldOfView, float aspectRatio, float zNearPlane,
                                                      float zFarPlane) noexcept;

        /**
         * Creates an orthographic projection matrix.
         *
         * @param width The width of the view.
         * @param height The height of the view.
         * @param zNearPlane The minimum z-value of the view volume.
         * @param zFarPlane The maximum z-value of the view volume.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createOrthographic(float width, float height, float zNearPlane,
                                                       float zFarPlane) noexcept;

        /**
         * Creates an orthographic projection matrix.
         *
         * Projection space refers to the space after applying
         * projection transformation from view space. After the
         * projection transformation, visible content has
         * x and y coordinates ranging from -1 to 1, and z coordinates
         * ranging from 0 to 1.
         *
         * Unlike perspective projection, in orthographic projection
         * there is no perspective foreshortening.
         *
         * The viewable area of this orthographic projection extends
         * from left to right on the x-axis, bottom to top on the y-axis,
         * and zNearPlane to zFarPlane on the z-axis. These values are
         * relative to the position and x, y, and z-axes of the view.
         * To obtain the viewable area (in world space) of a scene,
         * create a BoundingFrustum and pass the combined view and
         * projection matrix to the constructor.
         *
         * @param left The minimum x-value of the view volume.
         * @param right The maximum x-value of the view volume.
         * @param bottom The minimum y-value of the view volume.
         * @param top The maximum y-value of the view volume.
         * @param zNearPlane The minimum z-value of the view volume.
         * @param zFarPlane The maximum z-value of the view volume.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createOrthographicOffCenter(float left, float right, float bottom, float top,
                                                                float zNearPlane, float zFarPlane) noexcept;

        /**
         * Creates a spherical billboard that rotates around a specified object position.
         *
         * This method computes the facing direction of the billboard from the object position
         * and camera position. When the object and camera positions are too close, the matrix
         * will not be accurate. To avoid this problem, this method defaults to the identity
         * rotation if the positions are too close. (See the other overload of createBillboard
         * for an alternative approach).
         *
         * @param objectPosition The position of the object the billboard will rotate around.
         * @param cameraPosition The position of the camera.
         * @param cameraUpVector The up vector of the camera.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createBillboard(const Vector3& objectPosition, const Vector3& cameraPosition,
                                                    const Vector3& cameraUpVector) noexcept;

        /**
         * Creates a spherical billboard that rotates around a specified object position with
         * provision for a safe default orientation.
         *
         * This method computes the facing direction of the billboard from the object position
         * and camera position. When the object and camera positions are too close, the matrix
         * will not be accurate. To avoid this problem, this method uses the specified camera
         * forward vector if the positions are too close. (See the other overload of createBillboard
         * for an alternative approach).
         *
         * @param objectPosition The position of the object the billboard will rotate around.
         * @param cameraPosition The position of the camera.
         * @param cameraUpVector The up vector of the camera.
         * @param cameraForwardVector The forward vector of the camera, used if the positions are too close.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createBillboard(const Vector3& objectPosition, const Vector3& cameraPosition,
                                                    const Vector3& cameraUpVector,
                                                    const Vector3& cameraForwardVector) noexcept;

        /**
         * Fills in an existing Matrix so that it reflects the coordinate system about a specified Plane.
         *
         * @param plane The Plane about which to create a reflection.
         * @param dst A matrix to store the result in.
         */
        static void createReflection(const Graphics::Plane& plane, Matrix* dst) noexcept;

        /**
         * Creates a scale matrix.
         *
         * @param scale The amount to scale.
         * @param dst A matrix to store the result in.
         */
        static void createScale(const Vector3& scale, Matrix* dst) noexcept;

        /**
         * Creates a scale matrix.
         *
         * @param xScale The amount to scale along the x-axis.
         * @param yScale The amount to scale along the y-axis.
         * @param zScale The amount to scale along the z-axis.
         * @param dst A matrix to store the result in.
         */
        static void createScale(float xScale, float yScale, float zScale, Matrix* dst) noexcept;

        /**
         * Creates a rotation matrix from the specified quaternion.
         *
         * @param quat A quaternion describing a 3D orientation.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createRotation(const Quaternion& quat) noexcept;

        /**
         * Creates a rotation matrix from the specified axis and angle.
         *
         * @param axis A vector describing the axis to rotate about.
         * @param angle The angle, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createRotation(const Vector3& axis, Radians angle) noexcept;

        /**
         * Creates a matrix describing a rotation around the x-axis.
         *
         * @param angle The angle of rotation, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createRotationX(Radians angle) noexcept;

        /**
         * Creates a matrix describing a rotation around the y-axis.
         *
         * @param angle The angle of rotation, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createRotationY(Radians angle) noexcept;

        /**
         * Creates a matrix describing a rotation around the z-axis.
         *
         * @param angle The angle of rotation, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createRotationZ(Radians angle) noexcept;

        /**
         * Creates a matrix describing the yaw, pitch and roll rotations
         *
         * @param yaw The yaw angle, about the y-axis.
         * @param pitch The pitch angle, about the x-axis.
         * @param roll The roll angle, about the z-axis.
         */
        [[nodiscard]] static Matrix createFromEuler(Radians yaw, Radians pitch, Radians roll) noexcept;

        /**
         * Creates a translation matrix.
         *
         * @param translation The translation.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createTranslation(const Vector3& translation) noexcept;

        /**
         * Creates a translation matrix.
         *
         * @param xTranslation The translation on the x-axis.
         * @param yTranslation The translation on the y-axis.
         * @param zTranslation The translation on the z-axis.
         * @param dst A matrix to store the result in.
         */
        [[nodiscard]] static Matrix createTranslation(float xTranslation, float yTranslation,
                                                      float zTranslation) noexcept;

        /**
         * Adds a scalar value to each component of this matrix.
         *
         * @param scalar The scalar to add.
         */
        void add(float scalar) noexcept;

        /**
         * Adds a scalar value to each component of this matrix and stores the result in dst.
         *
         * @param scalar The scalar value to add.
         * @param dst A matrix to store the result in.
         */
        void add(float scalar, Matrix* dst) noexcept;

        /**
         * Adds the specified matrix to this matrix.
         *
         * @param m The matrix to add.
         */
        void add(const Matrix& m) noexcept;

        /**
         * Adds the specified matrices and stores the result in dst.
         *
         * @param m1 The first matrix.
         * @param m2 The second matrix.
         * @param dst The destination matrix to add to.
         */
        static void add(const Matrix& m1, const Matrix& m2, Matrix* dst) noexcept;

        /**
         * Decomposes the scale, rotation and translation components of this matrix.
         *
         * @param scale The scale.
         * @param rotation The rotation.
         * @param translation The translation.
         */
        [[nodiscard]] bool decompose(Vector3* scale, Quaternion* rotation, Vector3* translation) const noexcept;

        /**
         * Computes the determinant of this matrix.
         *
         * @return The determinant.
         */
        [[nodiscard]] float determinant() const noexcept;

        /**
         * Gets the scalar component of this matrix in the specified vector.
         *
         * If the scalar component of this matrix has negative parts,
         * it is not possible to always extract the exact scalar component;
         * instead, a scale vector that is mathematically equivalent to the
         * original scale vector is extracted and returned.
         *
         * @param scale A vector to receive the scale.
         */
        void getScale(Vector3* scale) const noexcept;

        /**
         * Gets the rotational component of this matrix in the specified quaternion.
         *
         * @param rotation A quaternion to receive the rotation.
         *
         * @return true if the rotation is successfully extracted, false otherwise.
         */
        [[nodiscard]] bool getRotation(Quaternion* rotation) const noexcept;

        /**
         * Gets the translational component of this matrix in the specified vector.
         *
         * @param translation A vector to receive the translation.
         */
        void getTranslation(Vector3* translation) const noexcept;

        /**
         * Gets the up vector of this matrix.
         *
         * @param dst The destination vector.
         */
        [[nodiscard]] Vector3 getUpVector() const noexcept;

        /**
         * Gets the down vector of this matrix.
         *
         * @param dst The destination vector.
         */
        [[nodiscard]] Vector3 getDownVector() const noexcept;

        /**
         * Gets the left vector of this matrix.
         *
         * @param dst The destination vector.
         */
        [[nodiscard]] Vector3 getLeftVector() const noexcept;

        /**
         * Gets the right vector of this matrix.
         *
         * @param dst The destination vector.
         */
        [[nodiscard]] Vector3 getRightVector() const noexcept;

        /**
         * Gets the forward vector of this matrix.
         *
         * @param dst The destination vector.
         */
        [[nodiscard]] Vector3 getForwardVector() const noexcept;

        /**
         * Gets the backward vector of this matrix.
         *
         * @param dst The destination vector.
         */
        [[nodiscard]] Vector3 getBackVector() const noexcept;

        /**
         * Inverts this matrix.
         *
         * @return true if the the matrix can be inverted, false otherwise.
         */
        [[nodiscard]] bool invert() noexcept;

        /**
         * Stores the inverse of this matrix in the specified matrix.
         *
         * @param dst A matrix to store the invert of this matrix in.
         *
         * @return true if the the matrix can be inverted, false otherwise.
         */
        [[nodiscard]] bool invert(Matrix* dst) const noexcept;

        /**
         * Determines if this matrix is equal to the identity matrix.
         *
         * @return true if the matrix is an identity matrix, false otherwise.
         */
        [[nodiscard]] bool isIdentity() const noexcept;

        /**
         * Multiplies the components of this matrix by the specified scalar.
         *
         * @param scalar The scalar value.
         */
        void multiply(float scalar) noexcept;

        /**
         * Multiplies the components of this matrix by a scalar and stores the result in dst.
         *
         * @param scalar The scalar value.
         * @param dst A matrix to store the result in.
         */
        void multiply(float scalar, Matrix* dst) const noexcept;

        /**
         * Multiplies the components of the specified matrix by a scalar and stores the result in dst.
         *
         * @param m The matrix.
         * @param scalar The scalar value.
         * @param dst A matrix to store the result in.
         */
        static void multiply(const Matrix& m, float scalar, Matrix* dst) noexcept;

        /**
         * Multiplies this matrix by the specified one.
         *
         * @param m The matrix to multiply.
         */
        void multiply(const Matrix& m) noexcept;

        /**
         * Multiplies m1 by m2 and stores the result in dst.
         *
         * @param m1 The first matrix to multiply.
         * @param m2 The second matrix to multiply.
         * @param dst A matrix to store the result in.
         */
        static void multiply(const Matrix& m1, const Matrix& m2, Matrix* dst) noexcept;

        /**
         * Negates this matrix.
         */
        void negate() noexcept;

        /**
         * Negates this matrix and stores the result in dst.
         *
         * @param dst A matrix to store the result in.
         */
        void negate(Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified quaternion rotation.
         *
         * @param q The quaternion to rotate by.
         */
        void rotate(const Quaternion& q) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified quaternion rotation and stores the result in dst.
         *
         * @param q The quaternion to rotate by.
         * @param dst A matrix to store the result in.
         */
        void rotate(const Quaternion& q, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation about the specified axis.
         *
         * @param axis The axis to rotate about.
         * @param angle The angle, e.g. 90_deg.
         */
        void rotate(const Vector3& axis, Radians angle) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the specified
         * rotation about the specified axis and stores the result in dst.
         *
         * @param axis The axis to rotate about.
         * @param angle The angle, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        void rotate(const Vector3& axis, Radians angle, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation around the x-axis.
         *
         * @param angle The angle, e.g. 90_deg.
         */
        void rotateX(Radians angle) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation around the x-axis and stores the result in dst.
         *
         * @param angle The angle, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        void rotateX(Radians angle, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation around the y-axis.
         *
         * @param angle The angle, e.g. 90_deg.
         */
        void rotateY(Radians angle) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation around the y-axis and stores the result in dst.
         *
         * @param angle The angle, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        void rotateY(Radians angle, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation around the z-axis.
         *
         * @param angle The angle, e.g. 90_deg.
         */
        void rotateZ(Radians angle) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified rotation around the z-axis and stores the result in dst.
         *
         * @param angle The angle, e.g. 90_deg.
         * @param dst A matrix to store the result in.
         */
        void rotateZ(Radians angle, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified scale transformation.
         *
         * @param value The amount to scale along all axes.
         */
        void scale(float value) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified scale transformation and stores the result in dst.
         *
         * @param value The amount to scale along all axes.
         * @param dst A matrix to store the result in.
         */
        void scale(float value, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified scale transformation.
         *
         * @param xScale The amount to scale along the x-axis.
         * @param yScale The amount to scale along the y-axis.
         * @param zScale The amount to scale along the z-axis.
         */
        void scale(float xScale, float yScale, float zScale) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified scale transformation and stores the result in dst.
         *
         * @param xScale The amount to scale along the x-axis.
         * @param yScale The amount to scale along the y-axis.
         * @param zScale The amount to scale along the z-axis.
         * @param dst A matrix to store the result in.
         */
        void scale(float xScale, float yScale, float zScale, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified scale transformation.
         *
         * @param s The scale values along the x, y and z axes.
         */
        void scale(const Vector3& s) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified scale transformation and stores the result in dst.
         *
         * @param s The scale values along the x, y and z axes.
         * @param dst A matrix to store the result in.
         */
        void scale(const Vector3& s, Matrix* dst) const noexcept;

        /**
         * Sets the values of this matrix.
         *
         * @param m11 The first element of the first row.
         * @param m12 The second element of the first row.
         * @param m13 The third element of the first row.
         * @param m14 The fourth element of the first row.
         * @param m21 The first element of the second row.
         * @param m22 The second element of the second row.
         * @param m23 The third element of the second row.
         * @param m24 The fourth element of the second row.
         * @param m31 The first element of the third row.
         * @param m32 The second element of the third row.
         * @param m33 The third element of the third row.
         * @param m34 The fourth element of the third row.
         * @param m41 The first element of the fourth row.
         * @param m42 The second element of the fourth row.
         * @param m43 The third element of the fourth row.
         * @param m44 The fourth element of the fourth row.
         */
        void set(float m11, float m12, float m13, float m14, float m21, float m22, float m23, float m24, float m31,
                 float m32, float m33, float m34, float m41, float m42, float m43, float m44) noexcept;

        /**
         * Sets the values of this matrix to those in the specified column-major array.
         *
         * @param m An array containing 16 elements in column-major format.
         */
        void set(const float* m) noexcept;

        /**
         * Sets the values of this matrix to those of the specified matrix.
         *
         * @param m The source matrix.
         */
        void set(const Matrix& m) noexcept;

        /**
         * Sets this matrix to the identity matrix.
         */
        void setIdentity() noexcept;

        /**
         * Sets all elements of the current matrix to zero.
         */
        void setZero() noexcept;

        /**
         * Subtracts the specified matrix from the current matrix.
         *
         * @param m The matrix to subtract.
         */
        void subtract(const Matrix& m) noexcept;

        /**
         * Subtracts the specified matrix from the current matrix.
         *
         * @param m1 The first matrix.
         * @param m2 The second matrix.
         * @param dst A matrix to store the result in.
         */
        static void subtract(const Matrix& m1, const Matrix& m2, Matrix* dst) noexcept;

        /**
         * Transforms the specified point by this matrix.
         *
         * The result of the transformation is stored directly into point.
         *
         * @param point The point to transform and also a vector to hold the result in.
         */
        void transformPoint(Vector3* point) const noexcept;

        /**
         * Transforms the specified point by this matrix, and stores
         * the result in dst.
         *
         * @param point The point to transform.
         * @param dst A vector to store the transformed point in.
         */
        void transformPoint(const Vector3& point, Vector3* dst) const noexcept;

        /**
         * Transforms the specified vector by this matrix by
         * treating the fourth (w) coordinate as zero.
         *
         * The result of the transformation is stored directly into vector.
         *
         * @param vector The vector to transform and also a vector to hold the result in.
         */
        void transformVector(Vector3* vector) const noexcept;

        /**
         * Transforms the specified vector by this matrix by
         * treating the fourth (w) coordinate as zero, and stores the
         * result in dst.
         *
         * @param vector The vector to transform.
         * @param dst A vector to store the transformed vector in.
         */
        void transformVector(const Vector3& vector, Vector3* dst) const noexcept;

        /**
         * Transforms the specified vector by this matrix.
         *
         * @param x The vector x-coordinate to transform by.
         * @param y The vector y-coordinate to transform by.
         * @param z The vector z-coordinate to transform by.
         * @param w The vector w-coordinate to transform by.
         * @param dst A vector to store the transformed point in.
         */
        void transformVector(float x, float y, float z, float w, Vector3* dst) const noexcept;

        /**
         * Transforms the specified vector by this matrix.
         *
         * The result of the transformation is stored directly into vector.
         *
         * @param vector The vector to transform.
         */
        void transformVector(Vector4* vector) const noexcept;

        /**
         * Transforms the specified vector by this matrix.
         *
         * @param vector The vector to transform.
         * @param dst A vector to store the transformed point in.
         */
        void transformVector(const Vector4& vector, Vector4* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified translation.
         *
         * @param x The amount to translate along the x-axis.
         * @param y The amount to translate along the y-axis.
         * @param z The amount to translate along the z-axis.
         */
        void translate(float x, float y, float z) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified translation and stores the result in dst.
         *
         * @param x The amount to translate along the x-axis.
         * @param y The amount to translate along the y-axis.
         * @param z The amount to translate along the z-axis.
         * @param dst A matrix to store the result in.
         */
        void translate(float x, float y, float z, Matrix* dst) const noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified translation.
         *
         * @param t The translation values along the x, y and z axes.
         */
        void translate(const Vector3& t) noexcept;

        /**
         * Post-multiplies this matrix by the matrix corresponding to the
         * specified translation and stores the result in dst.
         *
         * @param t The translation values along the x, y and z axes.
         * @param dst A matrix to store the result in.
         */
        void translate(const Vector3& t, Matrix* dst) const noexcept;

        /**
         * Transposes this matrix.
         */
        void transpose() noexcept;

        /**
         * Transposes this matrix and stores the result in dst.
         *
         * @param dst A matrix to store the result in.
         */
        void transpose(Matrix* dst) const noexcept;

        /**
         * Calculates the sum of this matrix with the given matrix.
         *
         * Note: this does not modify this matrix.
         *
         * @param m The matrix to add.
         * @return The matrix sum.
         */
        [[nodiscard]] const Matrix operator+(const Matrix& m) const noexcept {
            Matrix result(*this);
            result.add(m);
            return result;
        }

        /**
         * Adds the given matrix to this matrix.
         *
         * @param m The matrix to add.
         * @return This matrix, after the addition occurs.
         */
        Matrix& operator+=(const Matrix& m) noexcept {
            add(m);
            return *this;
        }

        /**
         * Calculates the difference of this matrix with the given matrix.
         *
         * Note: this does not modify this matrix.
         *
         * @param m The matrix to subtract.
         * @return The matrix difference.
         */
        [[nodiscard]] const Matrix operator-(const Matrix& m) const noexcept {
            Matrix result(*this);
            result.subtract(m);
            return result;
        }

        /**
         * Subtracts the given matrix from this matrix.
         *
         * @param m The matrix to subtract.
         * @return This matrix, after the subtraction occurs.
         */
        Matrix& operator-=(const Matrix& m) noexcept {
            subtract(m);
            return *this;
        }

        /**
         * Calculates the negation of this matrix.
         *
         * Note: this does not modify this matrix.
         *
         * @return The negation of this matrix.
         */
        [[nodiscard]] const Matrix operator-() const noexcept {
            Matrix m(*this);
            m.negate();
            return m;
        }

        /**
         * Calculates the matrix product of this matrix with the given matrix.
         *
         * Note: this does not modify this matrix.
         *
         * @param m The matrix to multiply by.
         * @return The matrix product.
         */
        [[nodiscard]] const Matrix operator*(const Matrix& m) const noexcept {
            Matrix result(*this);
            result.multiply(m);
            return result;
        }

        /**
         * Right-multiplies this matrix by the given matrix.
         *
         * @param m The matrix to multiply by.
         * @return This matrix, after the multiplication occurs.
         */
        Matrix& operator*=(const Matrix& m) noexcept {
            multiply(m);
            return *this;
        }

    private:
        [[nodiscard]] static Matrix createBillboardHelper(const Vector3& objectPosition, const Vector3& cameraPosition,
                                                          const Vector3& cameraUpVector,
                                                          const Vector3* cameraForwardVector) noexcept;
    };

    /**
     * Transforms the given vector by the given matrix.
     *
     * Note: this treats the given vector as a vector and not as a point.
     *
     * @param v The vector to transform.
     * @param m The matrix to transform by.
     * @return This vector, after the transformation occurs.
     */
    inline Vector3& operator*=(Vector3& v, const Matrix& m) noexcept {
        m.transformVector(&v);
        return v;
    }

    /**
     * Transforms the given vector by the given matrix.
     *
     * Note: this treats the given vector as a vector and not as a point.
     *
     * @param m The matrix to transform by.
     * @param v The vector to transform.
     * @return The resulting transformed vector.
     */
    [[nodiscard]] inline const Vector3 operator*(const Matrix& m, const Vector3& v) noexcept {
        Vector3 x;
        m.transformVector(v, &x);
        return x;
    }

    /**
     * Transforms the given vector by the given matrix.
     *
     * Note: this treats the given vector as a vector and not as a point.
     *
     * @param v The vector to transform.
     * @param m The matrix to transform by.
     * @return This vector, after the transformation occurs.
     */
    inline Vector4& operator*=(Vector4& v, const Matrix& m) noexcept {
        m.transformVector(&v);
        return v;
    }

    /**
     * Transforms the given vector by the given matrix.
     *
     * Note: this treats the given vector as a vector and not as a point.
     *
     * @param m The matrix to transform by.
     * @param v The vector to transform.
     * @return The resulting transformed vector.
     */
    [[nodiscard]] inline const Vector4 operator*(const Matrix& m, const Vector4& v) noexcept {
        Vector4 x;
        m.transformVector(v, &x);
        return x;
    }

}  // namespace OnePlay::Math

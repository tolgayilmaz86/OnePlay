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
#include <oneplay/core/AnimationValue.h>
#include <oneplay/framework/Game.h>
#include <oneplay/math/Transform.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Scenes;

namespace OnePlay::Math {

    int Transform::_suspendTransformChanged(0);
    std::vector<Transform*> Transform::_transformsChanged;

    //----------------------------------------------------------------------------
    Transform::Transform() noexcept : _matrixDirtyBits() {
        _targetType = AnimationTarget::TRANSFORM;
        _scale.set(Vector3::one());
    }

    //----------------------------------------------------------------------------
    Transform::Transform(const Vector3& scale, const Quaternion& rotation, const Vector3& translation) noexcept
        : _matrixDirtyBits() {
        _targetType = AnimationTarget::TRANSFORM;
        set(scale, rotation, translation);
    }

    //----------------------------------------------------------------------------
    Transform::Transform(const Vector3& scale, const Matrix& rotation, const Vector3& translation) noexcept
        : _matrixDirtyBits() {
        _targetType = AnimationTarget::TRANSFORM;
        set(scale, rotation, translation);
    }

    //----------------------------------------------------------------------------
    // The copy starts with no animations of its own.
    Transform::Transform(const Transform& copy) noexcept : AnimationTarget(), _matrixDirtyBits() {
        _targetType = AnimationTarget::TRANSFORM;
        set(copy);
    }

    //----------------------------------------------------------------------------
    Transform::~Transform() {
        // A listener may release a transform that still waits to say it changed. Its place in the list
        // stays, empty, because the list may be being walked.
        if (isDirty(DIRTY_NOTIFY))
            std::ranges::replace(_transformsChanged, this, nullptr);
    }

    //----------------------------------------------------------------------------
    void Transform::resumeTransformChanged() noexcept {
        if (_suspendTransformChanged == 0)  // We haven't suspended transformChanged() calls, so do nothing.
            return;

        if (_suspendTransformChanged == 1) {
            // Call transformChanged() on all transforms in the list
            size_t transformCount = _transformsChanged.size();
            for (size_t i = 0; i < transformCount; i++) {
                if (Transform* t = _transformsChanged.at(i))
                    t->transformChanged();
            }

            // Go through list and reset DIRTY_NOTIFY bit. The list could potentially be larger here if
            // the transforms we were delaying calls to transformChanged() have any child nodes.
            transformCount = _transformsChanged.size();
            for (size_t i = 0; i < transformCount; i++) {
                if (Transform* t = _transformsChanged.at(i))
                    t->_matrixDirtyBits.clear(DIRTY_NOTIFY);
            }

            // empty list for next frame.
            _transformsChanged.clear();
        }
        _suspendTransformChanged--;
    }

    //----------------------------------------------------------------------------
    const Matrix& Transform::getMatrix() const noexcept {
        if (_matrixDirtyBits.hasAny(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE)) {
            if (!isStatic()) {
                bool hasScale = !_scale.isOne();
                bool hasRotation = !_rotation.isIdentity();

                // Compose the matrix in TRS order since we use column-major matrices with column
                // vectors and multiply M*v (as opposed to XNA and DirectX that use row-major matrices
                // with row vectors and multiply v*M).
                _matrix = Matrix::createTranslation(_translation);
                if (hasRotation) {
                    _matrix.rotate(_rotation);
                }
                if (hasScale) {
                    _matrix.scale(_scale);
                }
            }

            _matrixDirtyBits.clear(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
        }

        return _matrix;
    }

    //----------------------------------------------------------------------------
    Matrix Transform::getRotationMatrix() const noexcept {
        return Matrix::createRotation(_rotation);
    }

    //----------------------------------------------------------------------------
    Radians Transform::getRotation(Vector3& axis) const noexcept {
        return _rotation.toAxisAngle(&axis);
    }

    //----------------------------------------------------------------------------
    Vector3 Transform::getForwardVector() const noexcept {
        Vector3 v;
        getForwardVector(&v);
        return v;
    }

    //----------------------------------------------------------------------------
    void Transform::getForwardVector(Vector3* dst) const noexcept {
        *dst = getMatrix().getForwardVector();
    }

    //----------------------------------------------------------------------------
    Vector3 Transform::getBackVector() const noexcept {
        Vector3 v;
        getBackVector(&v);
        return v;
    }

    //----------------------------------------------------------------------------
    void Transform::getBackVector(Vector3* dst) const noexcept {
        *dst = getMatrix().getBackVector();
    }

    //----------------------------------------------------------------------------
    Vector3 Transform::getUpVector() const noexcept {
        Vector3 v;
        getUpVector(&v);
        return v;
    }

    //----------------------------------------------------------------------------
    void Transform::getUpVector(Vector3* dst) const noexcept {
        *dst = getMatrix().getUpVector();
    }

    //----------------------------------------------------------------------------
    Vector3 Transform::getDownVector() const noexcept {
        Vector3 v;
        getDownVector(&v);
        return v;
    }

    //----------------------------------------------------------------------------
    void Transform::getDownVector(Vector3* dst) const noexcept {
        *dst = getMatrix().getDownVector();
    }

    //----------------------------------------------------------------------------
    Vector3 Transform::getLeftVector() const noexcept {
        Vector3 v;
        getLeftVector(&v);
        return v;
    }

    //----------------------------------------------------------------------------
    void Transform::getLeftVector(Vector3* dst) const noexcept {
        *dst = getMatrix().getLeftVector();
    }

    //----------------------------------------------------------------------------
    Vector3 Transform::getRightVector() const noexcept {
        Vector3 v;
        getRightVector(&v);
        return v;
    }

    //----------------------------------------------------------------------------
    void Transform::getRightVector(Vector3* dst) const noexcept {
        *dst = getMatrix().getRightVector();
    }

    //----------------------------------------------------------------------------
    void Transform::rotate(float qx, float qy, float qz, float qw) noexcept {
        if (isStatic())
            return;

        Quaternion q(qx, qy, qz, qw);
        _rotation.multiply(q);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::rotate(const Quaternion& rotation) noexcept {
        if (isStatic())
            return;

        _rotation.multiply(rotation);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::rotate(const Vector3& axis, Radians angle) noexcept {
        if (isStatic())
            return;

        Quaternion rotationQuat;
        Quaternion::createFromAxisAngle(axis, angle, &rotationQuat);
        _rotation.multiply(rotationQuat);
        _rotation.normalize();
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::rotate(const Matrix& rotation) noexcept {
        if (isStatic())
            return;

        Quaternion rotationQuat;
        Quaternion::createFromRotationMatrix(rotation, &rotationQuat);
        _rotation.multiply(rotationQuat);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::rotateX(Radians angle) noexcept {
        if (isStatic())
            return;

        Quaternion rotationQuat;
        Quaternion::createFromAxisAngle(Vector3::unitX(), angle, &rotationQuat);
        _rotation.multiply(rotationQuat);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::rotateY(Radians angle) noexcept {
        if (isStatic())
            return;

        Quaternion rotationQuat;
        Quaternion::createFromAxisAngle(Vector3::unitY(), angle, &rotationQuat);
        _rotation.multiply(rotationQuat);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::rotateZ(Radians angle) noexcept {
        if (isStatic())
            return;

        Quaternion rotationQuat;
        Quaternion::createFromAxisAngle(Vector3::unitZ(), angle, &rotationQuat);
        _rotation.multiply(rotationQuat);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::scale(float scale) noexcept {
        if (isStatic())
            return;

        _scale.scale(scale);
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::scale(float sx, float sy, float sz) noexcept {
        if (isStatic())
            return;

        _scale.x *= sx;
        _scale.y *= sy;
        _scale.z *= sz;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::scale(const Vector3& scale) noexcept {
        if (isStatic())
            return;

        _scale.x *= scale.x;
        _scale.y *= scale.y;
        _scale.z *= scale.z;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::scaleX(float sx) noexcept {
        if (isStatic())
            return;

        _scale.x *= sx;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::scaleY(float sy) noexcept {
        if (isStatic())
            return;

        _scale.y *= sy;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::scaleZ(float sz) noexcept {
        if (isStatic())
            return;

        _scale.z *= sz;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::set(const Vector3& scale, const Quaternion& rotation, const Vector3& translation) noexcept {
        if (isStatic())
            return;

        _scale.set(scale);
        _rotation.set(rotation);
        _translation.set(translation);
        dirty(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::set(const Vector3& scale, const Matrix& rotation, const Vector3& translation) noexcept {
        if (isStatic())
            return;

        _scale.set(scale);
        Quaternion rotationQuat;
        Quaternion::createFromRotationMatrix(rotation, &rotationQuat);
        _rotation.set(rotationQuat);
        _translation.set(translation);
        dirty(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::set(const Vector3& scale, const Vector3& axis, Radians angle, const Vector3& translation) noexcept {
        if (isStatic())
            return;

        _scale.set(scale);
        _rotation.set(axis, angle);
        _translation.set(translation);
        dirty(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::set(const Transform& transform) noexcept {
        if (isStatic())
            return;

        _scale.set(transform._scale);
        _rotation.set(transform._rotation);
        _translation.set(transform._translation);
        dirty(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setIdentity() noexcept {
        if (isStatic())
            return;

        _scale.set(1.0f, 1.0f, 1.0f);
        _rotation.setIdentity();
        _translation.set(0.0f, 0.0f, 0.0f);
        dirty(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setScale(float scale) noexcept {
        if (isStatic())
            return;

        _scale.set(scale, scale, scale);
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setScale(float sx, float sy, float sz) noexcept {
        if (isStatic())
            return;

        _scale.set(sx, sy, sz);
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setScale(const Vector3& scale) noexcept {
        _scale.set(scale);
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setScaleX(float sx) noexcept {
        if (isStatic())
            return;

        _scale.x = sx;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setScaleY(float sy) noexcept {
        if (isStatic())
            return;

        _scale.y = sy;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setScaleZ(float sz) noexcept {
        if (isStatic())
            return;

        _scale.z = sz;
        dirty(DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::setRotation(const Quaternion& rotation) noexcept {
        if (isStatic())
            return;

        _rotation.set(rotation);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setRotation(float qx, float qy, float qz, float qw) noexcept {
        if (isStatic())
            return;

        _rotation.set(qx, qy, qz, qw);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setRotation(const Matrix& rotation) noexcept {
        if (isStatic())
            return;

        Quaternion rotationQuat;
        Quaternion::createFromRotationMatrix(rotation, &rotationQuat);
        _rotation.set(rotationQuat);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setRotation(const Vector3& axis, Radians angle) noexcept {
        if (isStatic())
            return;

        _rotation.set(axis, angle);
        dirty(DIRTY_ROTATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setTranslation(const Vector3& translation) noexcept {
        if (isStatic())
            return;

        _translation.set(translation);
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setTranslation(float tx, float ty, float tz) noexcept {
        if (isStatic())
            return;

        _translation.set(tx, ty, tz);
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setTranslationX(float tx) noexcept {
        if (isStatic())
            return;

        _translation.x = tx;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setTranslationY(float ty) noexcept {
        if (isStatic())
            return;

        _translation.y = ty;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::setTranslationZ(float tz) noexcept {
        if (isStatic())
            return;

        _translation.z = tz;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::translate(float tx, float ty, float tz) noexcept {
        if (isStatic())
            return;

        _translation.x += tx;
        _translation.y += ty;
        _translation.z += tz;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::translate(const Vector3& translation) noexcept {
        if (isStatic())
            return;

        _translation.x += translation.x;
        _translation.y += translation.y;
        _translation.z += translation.z;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::translateX(float tx) noexcept {
        if (isStatic())
            return;

        _translation.x += tx;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::translateY(float ty) noexcept {
        if (isStatic())
            return;

        _translation.y += ty;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::translateZ(float tz) noexcept {
        if (isStatic())
            return;

        _translation.z += tz;
        dirty(DIRTY_TRANSLATION);
    }

    //----------------------------------------------------------------------------
    void Transform::translateLeft(float amount) noexcept {
        if (isStatic())
            return;

        // Force the current transform matrix to be updated.
        std::ignore = getMatrix();

        Vector3 left = _matrix.getLeftVector();
        left.normalize();
        left.scale(amount);

        translate(left);
    }

    //----------------------------------------------------------------------------
    void Transform::translateUp(float amount) noexcept {
        if (isStatic())
            return;

        // Force the current transform matrix to be updated.
        std::ignore = getMatrix();

        Vector3 up = _matrix.getUpVector();
        up.normalize();
        up.scale(amount);

        translate(up);
    }

    //----------------------------------------------------------------------------
    void Transform::translateForward(float amount) noexcept {
        if (isStatic())
            return;

        // Force the current transform matrix to be updated.
        std::ignore = getMatrix();

        Vector3 forward = _matrix.getForwardVector();
        forward.normalize();
        forward.scale(amount);

        translate(forward);
    }

    //----------------------------------------------------------------------------
    void Transform::translateSmooth(const Vector3& target, float elapsedTime, float responseTime) noexcept {
        if (isStatic())
            return;

        if (elapsedTime > 0) {
            _translation += (target - _translation) * (elapsedTime / (elapsedTime + responseTime));
            dirty(DIRTY_TRANSLATION);
        }
    }

    //----------------------------------------------------------------------------
    void Transform::transformPoint(Vector3* point) noexcept {
        std::ignore = getMatrix();
        _matrix.transformPoint(point);
    }

    //----------------------------------------------------------------------------
    void Transform::transformPoint(const Vector3& point, Vector3* dst) noexcept {
        std::ignore = getMatrix();
        _matrix.transformPoint(point, dst);
    }

    //----------------------------------------------------------------------------
    void Transform::transformVector(Vector3* normal) noexcept {
        std::ignore = getMatrix();
        _matrix.transformVector(normal);
    }

    //----------------------------------------------------------------------------
    void Transform::transformVector(const Vector3& normal, Vector3* dst) noexcept {
        std::ignore = getMatrix();
        _matrix.transformVector(normal, dst);
    }

    //----------------------------------------------------------------------------
    void Transform::transformVector(float x, float y, float z, float w, Vector3* dst) noexcept {
        std::ignore = getMatrix();
        _matrix.transformVector(x, y, z, w, dst);
    }

    //----------------------------------------------------------------------------
    unsigned int Transform::getAnimationPropertyComponentCount(int propertyId) const noexcept {
        switch (propertyId) {
            case kAnimateScaleUnit:
            case kAnimateScaleX:
            case kAnimateScaleY:
            case kAnimateScaleZ:
            case kAnimateTranslateX:
            case kAnimateTranslateY:
            case kAnimateTranslateZ: return 1;
            case kAnimateScale:
            case kAnimateTranslate: return 3;
            case kAnimateRotate: return 4;
            case kAnimateScaleTranslate: return 6;
            case kAnimateRotateTranslate:
            case kAnimateScaleRotate: return 7;
            case kAnimateScaleRotateTranslate: return 10;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    void Transform::getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept {
        switch (propertyId) {
            case kAnimateScaleUnit: value.setFloat(0, _scale.x); break;
            case kAnimateScale: value.setFloats(0, &_scale.x, 3); break;
            case kAnimateScaleX: value.setFloat(0, _scale.x); break;
            case kAnimateScaleY: value.setFloat(0, _scale.y); break;
            case kAnimateScaleZ: value.setFloat(0, _scale.z); break;
            case kAnimateRotate: value.setFloats(0, &_rotation.x, 4); break;
            case kAnimateTranslate: value.setFloats(0, &_translation.x, 3); break;
            case kAnimateTranslateX: value.setFloat(0, _translation.x); break;
            case kAnimateTranslateY: value.setFloat(0, _translation.y); break;
            case kAnimateTranslateZ: value.setFloat(0, _translation.z); break;
            case kAnimateRotateTranslate:
                value.setFloats(0, &_rotation.x, 4);
                value.setFloats(4, &_translation.x, 3);
                break;
            case kAnimateScaleRotate:
                value.setFloats(0, &_scale.x, 3);
                value.setFloats(3, &_rotation.x, 4);
                break;
            case kAnimateScaleTranslate:
                value.setFloats(0, &_scale.x, 3);
                value.setFloats(3, &_translation.x, 3);
                break;
            case kAnimateScaleRotateTranslate:
                value.setFloats(0, &_scale.x, 3);
                value.setFloats(3, &_rotation.x, 4);
                value.setFloats(7, &_translation.x, 3);
                break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void Transform::setAnimationPropertyValue(int propertyId, AnimationValue& value, float blendWeight) noexcept {
        assert(blendWeight >= 0.0f && blendWeight <= 1.0f);

        switch (propertyId) {
            case kAnimateScaleUnit: {
                float scale = Curve::lerp(blendWeight, _scale.x, value.getFloat(0));
                setScale(scale);
                break;
            }
            case kAnimateScale: {
                setScale(Curve::lerp(blendWeight, _scale.x, value.getFloat(0)),
                         Curve::lerp(blendWeight, _scale.y, value.getFloat(1)),
                         Curve::lerp(blendWeight, _scale.z, value.getFloat(2)));
                break;
            }
            case kAnimateScaleX: {
                setScaleX(Curve::lerp(blendWeight, _scale.x, value.getFloat(0)));
                break;
            }
            case kAnimateScaleY: {
                setScaleY(Curve::lerp(blendWeight, _scale.y, value.getFloat(0)));
                break;
            }
            case kAnimateScaleZ: {
                setScaleZ(Curve::lerp(blendWeight, _scale.z, value.getFloat(0)));
                break;
            }
            case kAnimateRotate: {
                applyAnimationValueRotation(value, 0, blendWeight);
                break;
            }
            case kAnimateTranslate: {
                setTranslation(Curve::lerp(blendWeight, _translation.x, value.getFloat(0)),
                               Curve::lerp(blendWeight, _translation.y, value.getFloat(1)),
                               Curve::lerp(blendWeight, _translation.z, value.getFloat(2)));
                break;
            }
            case kAnimateTranslateX: {
                setTranslationX(Curve::lerp(blendWeight, _translation.x, value.getFloat(0)));
                break;
            }
            case kAnimateTranslateY: {
                setTranslationY(Curve::lerp(blendWeight, _translation.y, value.getFloat(0)));
                break;
            }
            case kAnimateTranslateZ: {
                setTranslationZ(Curve::lerp(blendWeight, _translation.z, value.getFloat(0)));
                break;
            }
            case kAnimateRotateTranslate: {
                applyAnimationValueRotation(value, 0, blendWeight);
                setTranslation(Curve::lerp(blendWeight, _translation.x, value.getFloat(4)),
                               Curve::lerp(blendWeight, _translation.y, value.getFloat(5)),
                               Curve::lerp(blendWeight, _translation.z, value.getFloat(6)));
                break;
            }
            case kAnimateScaleRotate: {
                setScale(Curve::lerp(blendWeight, _scale.x, value.getFloat(0)),
                         Curve::lerp(blendWeight, _scale.y, value.getFloat(1)),
                         Curve::lerp(blendWeight, _scale.z, value.getFloat(2)));
                applyAnimationValueRotation(value, 3, blendWeight);
                break;
            }
            case kAnimateScaleTranslate: {
                setScale(Curve::lerp(blendWeight, _scale.x, value.getFloat(0)),
                         Curve::lerp(blendWeight, _scale.y, value.getFloat(1)),
                         Curve::lerp(blendWeight, _scale.z, value.getFloat(2)));
                setTranslation(Curve::lerp(blendWeight, _translation.x, value.getFloat(3)),
                               Curve::lerp(blendWeight, _translation.y, value.getFloat(4)),
                               Curve::lerp(blendWeight, _translation.z, value.getFloat(5)));
                break;
            }
            case kAnimateScaleRotateTranslate: {
                setScale(Curve::lerp(blendWeight, _scale.x, value.getFloat(0)),
                         Curve::lerp(blendWeight, _scale.y, value.getFloat(1)),
                         Curve::lerp(blendWeight, _scale.z, value.getFloat(2)));
                applyAnimationValueRotation(value, 3, blendWeight);
                setTranslation(Curve::lerp(blendWeight, _translation.x, value.getFloat(7)),
                               Curve::lerp(blendWeight, _translation.y, value.getFloat(8)),
                               Curve::lerp(blendWeight, _translation.z, value.getFloat(9)));
                break;
            }
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void Transform::dirty(MatrixDirtyFlags matrixDirtyBits) noexcept {
        _matrixDirtyBits |= matrixDirtyBits;
        if (isTransformChangedSuspended()) {
            if (!isDirty(DIRTY_NOTIFY)) {
                suspendTransformChange(this);
            }
        } else {
            transformChanged();
        }
    }

    //----------------------------------------------------------------------------
    bool Transform::isDirty(MatrixDirtyFlags matrixDirtyBits) const noexcept {
        return _matrixDirtyBits.has(matrixDirtyBits);
    }

    //----------------------------------------------------------------------------
    void Transform::suspendTransformChange(Transform* transform) noexcept {
        assert(transform);
        transform->_matrixDirtyBits |= DIRTY_NOTIFY;
        _transformsChanged.push_back(transform);
    }

    //----------------------------------------------------------------------------
    void Transform::transformChanged() noexcept {
        onChanged.emit(this);
    }

    //----------------------------------------------------------------------------
    void Transform::cloneInto(Transform* transform, NodeCloneContext& context) const noexcept {
        assert(transform);

        AnimationTarget::cloneInto(transform, context);
        transform->_scale.set(_scale);
        transform->_rotation.set(_rotation);
        transform->_translation.set(_translation);
        transform->dirty(DIRTY_TRANSLATION | DIRTY_ROTATION | DIRTY_SCALE);
    }

    //----------------------------------------------------------------------------
    void Transform::applyAnimationValueRotation(AnimationValue& value, unsigned int index, float blendWeight) noexcept {
        if (isStatic())
            return;
        Quaternion::slerp(_rotation.x, _rotation.y, _rotation.z, _rotation.w, value.getFloat(index),
                          value.getFloat(index + 1), value.getFloat(index + 2), value.getFloat(index + 3), blendWeight,
                          &_rotation.x, &_rotation.y, &_rotation.z, &_rotation.w);
        dirty(DIRTY_ROTATION);
    }

}  // namespace OnePlay::Math

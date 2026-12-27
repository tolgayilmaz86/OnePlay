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

// Purposely not including Base.h here, or any other gameplay dependencies, so it can be reused
// between gameplay and gameplay-encoder.
#include <oneplay/Base.h>
#include <oneplay/math/Curve.h>
#include <oneplay/math/Quaternion.h>

#include <cassert>
#include <cmath>
#include <cstring>
#include <memory>

using namespace OnePlay::Core;

using std::cos;
using std::exp;
using std::fabs;
using std::memcpy;
using std::sin;
using std::sqrt;
using std::strcmp;

//----------------------------------------------------------------------------
static inline float
bezier(float eq0, float eq1, float eq2, float eq3, float from, float out, float to, float in) noexcept {
    return from * eq0 + out * eq1 + in * eq2 + to * eq3;
}

//----------------------------------------------------------------------------
static inline float
bspline(float eq0, float eq1, float eq2, float eq3, float c0, float c1, float c2, float c3) noexcept {
    return c0 * eq0 + c1 * eq1 + c2 * eq2 + c3 * eq3;
}

//----------------------------------------------------------------------------
static inline float
hermite(float h00, float h01, float h10, float h11, float from, float out, float to, float in) noexcept {
    return h00 * from + h01 * to + h10 * out + h11 * in;
}

//----------------------------------------------------------------------------
static inline float
hermiteFlat(float h00, float h01, float from, float to) noexcept {
    return h00 * from + h01 * to;
}

//----------------------------------------------------------------------------
static inline float
hermiteSmooth(float h00, float h01, float h10, float h11, float from, float out, float to, float in) noexcept {
    return h00 * from + h01 * to + h10 * out + h11 * in;
}

//----------------------------------------------------------------------------
static inline float
lerpInl(float s, float from, float to) noexcept {
    return from + (to - from) * s;
}

namespace OnePlay::Math {

    //----------------------------------------------------------------------------
    Curve::Curve(Key /*key*/, unsigned int pointCount, unsigned int componentCount) noexcept
        : _pointCount(pointCount)
        , _componentCount(componentCount)
        , _componentSize(sizeof(float) * componentCount)
        , _values(static_cast<std::size_t>(pointCount) * componentCount * 3)
        , _points(pointCount) {
        const std::size_t components = componentCount;
        float* values = _values.data();
        for (Point& point : _points) {
            point.value = values;
            point.inValue = values + components;
            point.outValue = values + 2 * components;
            values += 3 * components;
        }
        if (!_points.empty())
            _points.back().time = 1.0f;
    }

    //----------------------------------------------------------------------------
    Curve::~Curve() = default;

    //----------------------------------------------------------------------------
    unsigned int Curve::getPointCount() const noexcept {
        return _pointCount;
    }

    //----------------------------------------------------------------------------
    unsigned int Curve::getComponentCount() const noexcept {
        return _componentCount;
    }

    //----------------------------------------------------------------------------
    float Curve::getStartTime() const noexcept {
        return _points[0].time;
    }

    //----------------------------------------------------------------------------
    float Curve::getEndTime() const noexcept {
        return _points[_pointCount - 1].time;
    }

    //----------------------------------------------------------------------------
    float Curve::getPointTime(unsigned int index) const noexcept {
        assert(index < _pointCount);
        return _points[index].time;
    }

    //----------------------------------------------------------------------------
    Curve::InterpolationType Curve::getPointInterpolation(unsigned int index) const noexcept {
        assert(index < _pointCount);
        return _points[index].type;
        ;
    }

    //----------------------------------------------------------------------------
    void Curve::getPointValues(unsigned int index, float* value, float* inValue, float* outValue) const noexcept {
        assert(index < _pointCount);

        if (value)
            memcpy(value, _points[index].value, _componentSize);

        if (inValue)
            memcpy(inValue, _points[index].inValue, _componentSize);

        if (outValue)
            memcpy(outValue, _points[index].outValue, _componentSize);
    }

    //----------------------------------------------------------------------------
    void Curve::setPoint(unsigned int index, float time, const float* value, InterpolationType type) noexcept {
        setPoint(index, time, value, type, nullptr, nullptr);
    }

    //----------------------------------------------------------------------------
    void Curve::setPoint(unsigned int index, float time, const float* value, InterpolationType type,
                         const float* inValue, const float* outValue) noexcept {
        assert(index < _pointCount && time >= 0.0f && time <= 1.0f &&
               !(_pointCount > 1 && index == 0 && time != 0.0f) &&
               !(_pointCount != 1 && index == _pointCount - 1 && time != 1.0f));

        _points[index].time = time;
        _points[index].type = type;

        if (value)
            memcpy(_points[index].value, value, _componentSize);

        if (inValue)
            memcpy(_points[index].inValue, inValue, _componentSize);

        if (outValue)
            memcpy(_points[index].outValue, outValue, _componentSize);
    }

    //----------------------------------------------------------------------------
    void Curve::setTangent(unsigned int index, InterpolationType type, const float* inValue,
                           const float* outValue) noexcept {
        assert(index < _pointCount);

        _points[index].type = type;

        if (inValue)
            memcpy(_points[index].inValue, inValue, _componentSize);

        if (outValue)
            memcpy(_points[index].outValue, outValue, _componentSize);
    }

    //----------------------------------------------------------------------------
    void Curve::evaluate(float time, float* dst) const noexcept {
        assert(dst);

        evaluate(time, 0.0f, 1.0f, 0.0f, dst);
    }

    //----------------------------------------------------------------------------
    /** The bounce of the bouncing easings: t bounced in from 0 to 1. */
    static float bounce(float t) noexcept {
        if (t < 0.36363636363636365f) {
            t = 7.5625f * t * t;
        } else if (t < 0.7272727272727273f) {
            t -= 0.5454545454545454f;
            t = 7.5625f * t * t + 0.75f;
        } else if (t < 0.9090909090909091f) {
            t -= 0.8181818181818182f;
            t = 7.5625f * t * t + 0.9375f;
        } else {
            t -= 0.9545454545454546f;
            t = 7.5625f * t * t + 0.984375f;
        }
        return t;
    }

    //----------------------------------------------------------------------------
    /** Eases t, from 0 to 1, by the powers of t: quadratic, cubic, quartic and quintic. */
    static float easePower(Curve::InterpolationType type, float t) noexcept {
        switch (type) {
            case Curve::QUADRATIC_IN: {
                t *= t;
                break;
            }
            case Curve::QUADRATIC_OUT: {
                t *= -(t - 2.0f);
                break;
            }
            case Curve::QUADRATIC_IN_OUT: {
                float tx2 = t * 2.0f;

                if (tx2 < 1.0f)
                    t = 0.5f * (tx2 * tx2);
                else {
                    float temp = tx2 - 1.0f;
                    t = 0.5f * (-(temp * (temp - 2.0f)) + 1.0f);
                }
                break;
            }
            case Curve::QUADRATIC_OUT_IN: {
                if (t < 0.5f) {
                    t = 2.0f * t * (1.0f - t);
                } else {
                    t = 1.0f + 2.0f * t * (t - 1.0f);
                }
                break;
            }
            case Curve::CUBIC_IN: {
                t *= t * t;
                break;
            }
            case Curve::CUBIC_OUT: {
                t--;
                t = t * t * t + 1;
                break;
            }
            case Curve::CUBIC_IN_OUT: {
                if ((t *= 2.0f) < 1.0f) {
                    t = t * t * t * 0.5f;
                } else {
                    t -= 2.0f;
                    t = (t * t * t + 2.0f) * 0.5f;
                }
                break;
            }
            case Curve::CUBIC_OUT_IN: {
                t = (2.0f * t - 1.0f);
                t = (t * t * t + 1) * 0.5f;
                break;
            }
            case Curve::QUARTIC_IN: {
                t *= t * t * t;
                break;
            }
            case Curve::QUARTIC_OUT: {
                t--;
                t = -(t * t * t * t) + 1.0f;
                break;
            }
            case Curve::QUARTIC_IN_OUT: {
                t *= 2.0f;
                if (t < 1.0f) {
                    t = 0.5f * t * t * t * t;
                } else {
                    t -= 2.0f;
                    t = -0.5f * (t * t * t * t - 2.0f);
                }
                break;
            }
            case Curve::QUARTIC_OUT_IN: {
                t = 2.0f * t - 1.0f;
                if (t < 0.0f) {
                    t = 0.5f * (-(t * t) * t * t + 1.0f);
                } else {
                    t = 0.5f * (t * t * t * t + 1.0f);
                }
                break;
            }
            case Curve::QUINTIC_IN: {
                t *= t * t * t * t;
                break;
            }
            case Curve::QUINTIC_OUT: {
                t--;
                t = t * t * t * t * t + 1.0f;
                break;
            }
            case Curve::QUINTIC_IN_OUT: {
                t *= 2.0f;
                if (t < 1.0f) {
                    t = 0.5f * t * t * t * t * t;
                } else {
                    t -= 2.0f;
                    t = 0.5f * (t * t * t * t * t + 2.0f);
                }
                break;
            }
            case Curve::QUINTIC_OUT_IN: {
                t = 2.0f * t - 1.0f;
                t = 0.5f * (t * t * t * t * t + 1.0f);
                break;
            }
            default: break;
        }
        return t;
    }

    //----------------------------------------------------------------------------
    /** Eases t, from 0 to 1, by a sine or an exponential. */
    static float easeSineExponential(Curve::InterpolationType type, float t) noexcept {
        switch (type) {
            case Curve::SINE_IN: {
                t = -(cos(t * kPiOver2) - 1.0f);
                break;
            }
            case Curve::SINE_OUT: {
                t = sin(t * kPiOver2);
                break;
            }
            case Curve::SINE_IN_OUT: {
                t = -0.5f * (cos(kPi * t) - 1.0f);
                break;
            }
            case Curve::SINE_OUT_IN: {
                if (t < 0.5f) {
                    t = 0.5f * sin(kPi * t);
                } else {
                    t = -0.5f * cos(kPiOver2 * (2.0f * t - 1.0f)) + 1.0f;
                }
                break;
            }
            case Curve::EXPONENTIAL_IN: {
                if (t != 0.0f) {
                    t = exp(10.0f * (t - 1.0f));
                }
                break;
            }
            case Curve::EXPONENTIAL_OUT: {
                if (t != 1.0f) {
                    t = -exp(-10.0f * t) + 1.0f;
                }
                break;
            }
            case Curve::EXPONENTIAL_IN_OUT: {
                if (t != 0.0f && t != 1.0f) {
                    if (t < 0.5f) {
                        t = 0.5f * exp(10.0f * (2.0f * t - 1.0f));
                    } else {
                        t = -0.5f * exp(10.0f * (-2.0f * t + 1.0f)) + 1.0f;
                    }
                }
                break;
            }
            case Curve::EXPONENTIAL_OUT_IN: {
                if (t != 0.0f && t != 1.0f) {
                    if (t < 0.5f) {
                        t = -0.5f * exp(-20.0f * t) + 0.5f;
                    } else {
                        t = 0.5f * exp(20.0f * (t - 1.0f)) + 0.5f;
                    }
                }
                break;
            }
            default: break;
        }
        return t;
    }

    //----------------------------------------------------------------------------
    /** Eases t, from 0 to 1, by a circle or an elastic band. */
    static float easeCircularElastic(Curve::InterpolationType type, float t) noexcept {
        switch (type) {
            case Curve::CIRCULAR_IN: {
                t = -(sqrt(1.0f - t * t) - 1.0f);
                break;
            }
            case Curve::CIRCULAR_OUT: {
                t--;
                t = sqrt(1.0f - t * t);
                break;
            }
            case Curve::CIRCULAR_IN_OUT: {
                t *= 2.0f;
                if (t < 1.0f) {
                    t = 0.5f * (-sqrt((1.0f - t * t)) + 1.0f);
                } else {
                    t -= 2.0f;
                    t = 0.5f * (sqrt((1.0f - t * t)) + 1.0f);
                }
                break;
            }
            case Curve::CIRCULAR_OUT_IN: {
                t = 2.0f * t - 1.0f;
                if (t < 0.0f) {
                    t = 0.5f * sqrt(1.0f - t * t);
                } else {
                    t = 0.5f * (2.0f - sqrt(1.0f - t * t));
                }
                break;
            }
            case Curve::ELASTIC_IN: {
                if (t != 0.0f && t != 1.0f) {
                    t = t - 1.0f;
                    t = -1.0f * (exp(10.0f * t) * sin((t - 0.075f) * kTwoPi / 0.3f));
                }
                break;
            }
            case Curve::ELASTIC_OUT: {
                if (t != 0.0f && t != 1.0f) {
                    t = exp(-10.0f * t) * sin((t - 0.075f) * kTwoPi / 0.3f) + 1.0f;
                }
                break;
            }
            case Curve::ELASTIC_IN_OUT: {
                if (t != 0.0f && t != 1.0f) {
                    t = 2.0f * t - 1.0f;
                    if (t < 0.0f) {
                        t = -0.5f * (exp((10 * t)) * sin(((t - 0.1125f) * kTwoPi / 0.45f)));
                    } else {
                        t = 0.5f * exp((-10 * t)) * sin(((t - 0.1125f) * kTwoPi / 0.45f)) + 1.0f;
                    }
                }
                break;
            }
            case Curve::ELASTIC_OUT_IN: {
                if (t != 0.0f && t != 1.0f) {
                    t *= 2.0f;
                    if (t < 1.0f) {
                        t = 0.5f * (exp((-10 * t)) * sin(((t - 0.1125f) * (kTwoPi) / 0.45f))) + 0.5f;
                    } else {
                        t = 0.5f * (exp((10 * (t - 2))) * sin(((t - 0.1125f) * (kTwoPi) / 0.45f))) + 0.5f;
                    }
                }
                break;
            }
            default: break;
        }
        return t;
    }

    //----------------------------------------------------------------------------
    /** Eases t, from 0 to 1, by overshooting or bouncing. */
    static float easeOvershootBounce(Curve::InterpolationType type, float t) noexcept {
        switch (type) {
            case Curve::OVERSHOOT_IN: {
                t = t * t * (2.70158f * t - 1.70158f);
                break;
            }
            case Curve::OVERSHOOT_OUT: {
                t--;
                t = t * t * (2.70158f * t + 1.70158f) + 1;
                break;
            }
            case Curve::OVERSHOOT_IN_OUT: {
                t *= 2.0f;
                if (t < 1.0f) {
                    t = 0.5f * t * t * (3.5949095f * t - 2.5949095f);
                } else {
                    t -= 2.0f;
                    t = 0.5f * (t * t * (3.5949095f * t + 2.5949095f) + 2.0f);
                }
                break;
            }
            case Curve::OVERSHOOT_OUT_IN: {
                t = 2.0f * t - 1.0f;
                if (t < 0.0f) {
                    t = 0.5f * (t * t * (3.5949095f * t + 2.5949095f) + 1.0f);
                } else {
                    t = 0.5f * (t * t * (3.5949095f * t - 2.5949095f) + 1.0f);
                }
                break;
            }
            case Curve::BOUNCE_OUT_IN: {
                if (t < 0.1818181818f) {
                    t = 15.125f * t * t;
                } else if (t < 0.3636363636f) {
                    t = 1.5f + (-8.250000001f + 15.125f * t) * t;
                } else if (t < 0.4545454546f) {
                    t = 3.0f + (-12.375f + 15.125f * t) * t;
                } else if (t < 0.5f) {
                    t = 3.9375f + (-14.4375f + 15.125f * t) * t;
                } else if (t <= 0.5454545455f) {
                    t = -3.625000004f + (15.81250001f - 15.125f * t) * t;
                } else if (t <= 0.6363636365f) {
                    t = -4.75f + (17.875f - 15.125f * t) * t;
                } else if (t <= 0.8181818180f) {
                    t = -7.374999995f + (21.99999999f - 15.125f * t) * t;
                } else {
                    t = -14.125f + (30.25f - 15.125f * t) * t;
                }
                break;
            }
            case Curve::BOUNCE_IN: {
                t = 1.0f - t;
                t = bounce(t);
                t = 1.0f - t;
                break;
            }
            case Curve::BOUNCE_OUT: {
                t = bounce(t);
                break;
            }
            case Curve::BOUNCE_IN_OUT: {
                if (t < 0.5f) {
                    t = 1.0f - t * 2.0f;
                    t = bounce(t);
                    t = (1.0f - t) * 0.5f;
                } else {
                    t = t * 2.0f - 1.0f;
                    t = bounce(t);
                    t = 0.5f * t + 0.5f;
                }
                break;
            }
            default: break;
        }
        return t;
    }

    //----------------------------------------------------------------------------
    /** Eases t, from 0 to 1, by an interpolation type that eases between two points; linear for another. */
    static float ease(Curve::InterpolationType type, float t) noexcept {
        switch (type) {
            case Curve::QUADRATIC_IN:
            case Curve::QUADRATIC_OUT:
            case Curve::QUADRATIC_IN_OUT:
            case Curve::QUADRATIC_OUT_IN:
            case Curve::CUBIC_IN:
            case Curve::CUBIC_OUT:
            case Curve::CUBIC_IN_OUT:
            case Curve::CUBIC_OUT_IN:
            case Curve::QUARTIC_IN:
            case Curve::QUARTIC_OUT:
            case Curve::QUARTIC_IN_OUT:
            case Curve::QUARTIC_OUT_IN:
            case Curve::QUINTIC_IN:
            case Curve::QUINTIC_OUT:
            case Curve::QUINTIC_IN_OUT:
            case Curve::QUINTIC_OUT_IN: return easePower(type, t);
            case Curve::SINE_IN:
            case Curve::SINE_OUT:
            case Curve::SINE_IN_OUT:
            case Curve::SINE_OUT_IN:
            case Curve::EXPONENTIAL_IN:
            case Curve::EXPONENTIAL_OUT:
            case Curve::EXPONENTIAL_IN_OUT:
            case Curve::EXPONENTIAL_OUT_IN: return easeSineExponential(type, t);
            case Curve::CIRCULAR_IN:
            case Curve::CIRCULAR_OUT:
            case Curve::CIRCULAR_IN_OUT:
            case Curve::CIRCULAR_OUT_IN:
            case Curve::ELASTIC_IN:
            case Curve::ELASTIC_OUT:
            case Curve::ELASTIC_IN_OUT:
            case Curve::ELASTIC_OUT_IN: return easeCircularElastic(type, t);
            case Curve::OVERSHOOT_IN:
            case Curve::OVERSHOOT_OUT:
            case Curve::OVERSHOOT_IN_OUT:
            case Curve::OVERSHOOT_OUT_IN:
            case Curve::BOUNCE_IN:
            case Curve::BOUNCE_OUT:
            case Curve::BOUNCE_IN_OUT:
            case Curve::BOUNCE_OUT_IN: return easeOvershootBounce(type, t);
            default: return t;
        }
    }

    //----------------------------------------------------------------------------
    Curve::Segment Curve::findSegment(float localTime, unsigned int min, unsigned int max,
                                      float loopBlendTime) const noexcept {
        if (localTime > _points[max].time) {
            // Looping forward: calculate the fractional time between the two points.
            return {&_points[max], &_points[min], (localTime - _points[max].time) / loopBlendTime, max};
        }
        if (localTime < _points[min].time) {
            // Looping in reverse: calculate the fractional time between the two points.
            return {&_points[min], &_points[max], (_points[min].time - localTime) / loopBlendTime, min};
        }

        // Locate the points we are interpolating between using a binary search.
        const unsigned int index = determineIndex(localTime, min, max);
        const Point* from = &_points[index];
        const Point* to = &_points[index == max ? index : index + 1];

        // Calculate the fractional time between the two points.
        float scale = (to->time - from->time);
        return {from, to, (localTime - from->time) / scale, index};
    }

    //----------------------------------------------------------------------------
    void Curve::interpolate(const Segment& segment, float* dst) const noexcept {
        const auto& [from, to, t, index] = segment;

        // Calculate the value of the curve discretely if appropriate.
        switch (from->type) {
            case BEZIER: interpolateBezier(t, from, to, dst); return;
            case BSPLINE: {
                const Point* c0 = index == 0 ? from : &_points[index - 1];
                // The point after to, or to at the end: when blending a loop, from is the last point.
                const Point* c1 = index + 2 < _pointCount ? &_points[index + 2] : to;
                interpolateBSpline(t, c0, from, to, c1, dst);
                return;
            }
            case FLAT: interpolateHermiteFlat(t, from, to, dst); return;
            case HERMITE: interpolateHermite(t, from, to, dst); return;
            case SMOOTH: interpolateHermiteSmooth(t, from, to, dst); return;
            case STEP: memcpy(dst, from->value, _componentSize); return;
            default: interpolateLinear(ease(from->type, t), from, to, dst); return;
        }
    }

    //----------------------------------------------------------------------------
    void Curve::evaluate(float time, float startTime, float endTime, float loopBlendTime, float* dst) const noexcept {
        assert(dst && startTime >= 0.0f && startTime <= endTime && endTime <= 1.0f && loopBlendTime >= 0.0f);

        // If there's only one point on the curve, return its value.
        if (_pointCount == 1) {
            memcpy(dst, _points[0].value, _componentSize);
            return;
        }

        unsigned int min = 0;
        unsigned int max = _pointCount - 1;
        float localTime = time;
        if (startTime > 0.0f || endTime < 1.0f) {
            // Evaluating a sub section of the curve
            min = determineIndex(startTime, 0, max);
            max = determineIndex(endTime, min, max);

            // Convert time to fall within the subregion
            localTime = _points[min].time + (_points[max].time - _points[min].time) * time;
        }

        // If no loop blend time is specified, clamp time to end points
        if (loopBlendTime == 0.0f)
            localTime = std::clamp(localTime, _points[min].time, _points[max].time);

        // If an exact endpoint was specified, skip interpolation and return the value directly
        if (localTime == _points[min].time) {
            memcpy(dst, _points[min].value, _componentSize);
            return;
        }
        if (localTime == _points[max].time) {
            memcpy(dst, _points[max].value, _componentSize);
            return;
        }

        interpolate(findSegment(localTime, min, max, loopBlendTime), dst);
    }

    //----------------------------------------------------------------------------
    float Curve::lerp(float t, float from, float to) noexcept {
        return lerpInl(t, from, to);
    }

    //----------------------------------------------------------------------------
    void Curve::setQuaternionOffset(unsigned int offset) noexcept {
        assert(offset <= (_componentCount - 4));

        _quaternionOffset = offset;
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateBezier(float s, const Point* from, const Point* to, float* dst) const noexcept {
        float s_2 = s * s;
        float eq0 = 1 - s;
        float eq0_2 = eq0 * eq0;
        float eq1 = eq0_2 * eq0;
        float eq2 = 3 * s * eq0_2;
        float eq3 = 3 * s_2 * eq0;
        float eq4 = s_2 * s;

        float* fromValue = from->value;
        float* toValue = to->value;
        float* outValue = from->outValue;
        float* inValue = to->inValue;

        if (!_quaternionOffset) {
            for (size_t i = 0; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = bezier(eq1, eq2, eq3, eq4, fromValue[i], outValue[i], toValue[i], inValue[i]);
            }
        } else {
            // Interpolate any values up to the quaternion offset as scalars.
            unsigned int quaternionOffset = *_quaternionOffset;
            unsigned int i = 0;
            for (i = 0; i < quaternionOffset; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = bezier(eq1, eq2, eq3, eq4, fromValue[i], outValue[i], toValue[i], inValue[i]);
            }

            // Handle quaternion component.
            float interpTime = bezier(eq1, eq2, eq3, eq4, from->time, outValue[i], to->time, inValue[i]);
            interpolateQuaternion(interpTime, (fromValue + i), (toValue + i), (dst + i));

            // Handle remaining components (if any) as scalars
            for (i += 4; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = bezier(eq1, eq2, eq3, eq4, fromValue[i], outValue[i], toValue[i], inValue[i]);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateBSpline(float s, const Point* c0, const Point* c1, const Point* c2, const Point* c3,
                                   float* dst) const noexcept {
        float s_2 = s * s;
        float s_3 = s_2 * s;
        float eq0 = (-s_3 + 3 * s_2 - 3 * s + 1) / 6.0f;
        float eq1 = (3 * s_3 - 6 * s_2 + 4) / 6.0f;
        float eq2 = (-3 * s_3 + 3 * s_2 + 3 * s + 1) / 6.0f;
        float eq3 = s_3 / 6.0f;

        float* c0Value = c0->value;
        float* c1Value = c1->value;
        float* c2Value = c2->value;
        float* c3Value = c3->value;

        if (!_quaternionOffset) {
            for (size_t i = 0; i < _componentCount; i++) {
                if (c1Value[i] == c2Value[i])
                    dst[i] = c1Value[i];
                else
                    dst[i] = bspline(eq0, eq1, eq2, eq3, c0Value[i], c1Value[i], c2Value[i], c3Value[i]);
            }
        } else {
            // Interpolate any values up to the quaternion offset as scalars.
            unsigned int quaternionOffset = *_quaternionOffset;
            unsigned int i = 0;
            for (i = 0; i < quaternionOffset; i++) {
                if (c1Value[i] == c2Value[i])
                    dst[i] = c1Value[i];
                else
                    dst[i] = bspline(eq0, eq1, eq2, eq3, c0Value[i], c1Value[i], c2Value[i], c3Value[i]);
            }

            // Handle quaternion component.
            interpolateQuaternion(s, (c1Value + i), (c2Value + i), (dst + i));

            // Handle remaining components (if any) as scalars
            for (i += 4; i < _componentCount; i++) {
                if (c1Value[i] == c2Value[i])
                    dst[i] = c1Value[i];
                else
                    dst[i] = bspline(eq0, eq1, eq2, eq3, c0Value[i], c1Value[i], c2Value[i], c3Value[i]);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateHermite(float s, const Point* from, const Point* to, float* dst) const noexcept {
        // Calculate the hermite basis functions.
        float s_2 = s * s;                  // t^2
        float s_3 = s_2 * s;                // t^3
        float h00 = 2 * s_3 - 3 * s_2 + 1;  // basis function 0
        float h01 = -2 * s_3 + 3 * s_2;     // basis function 1
        float h10 = s_3 - 2 * s_2 + s;      // basis function 2
        float h11 = s_3 - s_2;              // basis function 3

        float* fromValue = from->value;
        float* toValue = to->value;
        float* outValue = from->outValue;
        float* inValue = to->inValue;

        if (!_quaternionOffset) {
            for (size_t i = 0; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = hermite(h00, h01, h10, h11, fromValue[i], outValue[i], toValue[i], inValue[i]);
            }
        } else {
            // Interpolate any values up to the quaternion offset as scalars.
            unsigned int quaternionOffset = *_quaternionOffset;
            unsigned int i = 0;
            for (i = 0; i < quaternionOffset; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = hermite(h00, h01, h10, h11, fromValue[i], outValue[i], toValue[i], inValue[i]);
            }

            // Handle quaternion component.
            float interpTime = hermite(h00, h01, h10, h11, from->time, outValue[i], to->time, inValue[i]);
            interpolateQuaternion(interpTime, (fromValue + i), (toValue + i), (dst + i));

            // Handle remaining components (if any) as scalars
            for (i += 4; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = hermite(h00, h01, h10, h11, fromValue[i], outValue[i], toValue[i], inValue[i]);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateHermiteFlat(float s, const Point* from, const Point* to, float* dst) const noexcept {
        // Calculate the hermite basis functions.
        float s_2 = s * s;                  // t^2
        float s_3 = s_2 * s;                // t^3
        float h00 = 2 * s_3 - 3 * s_2 + 1;  // basis function 0
        float h01 = -2 * s_3 + 3 * s_2;     // basis function 1

        float* fromValue = from->value;
        float* toValue = to->value;

        if (!_quaternionOffset) {
            for (size_t i = 0; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = hermiteFlat(h00, h01, fromValue[i], toValue[i]);
            }
        } else {
            // Interpolate any values up to the quaternion offset as scalars.
            unsigned int quaternionOffset = *_quaternionOffset;
            unsigned int i = 0;
            for (i = 0; i < quaternionOffset; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = hermiteFlat(h00, h01, fromValue[i], toValue[i]);
            }

            // Handle quaternion component.
            float interpTime = hermiteFlat(h00, h01, from->time, to->time);
            interpolateQuaternion(interpTime, (fromValue + i), (toValue + i), (dst + i));

            // Handle remaining components (if any) as scalars
            for (i += 4; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = hermiteFlat(h00, h01, fromValue[i], toValue[i]);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateHermiteSmooth(float s, const Point* from, const Point* to, float* dst) const noexcept {
        // Calculate the hermite basis functions.
        float s_2 = s * s;                  // t^2
        float s_3 = s_2 * s;                // t^3
        float h00 = 2 * s_3 - 3 * s_2 + 1;  // basis function 0
        float h01 = -2 * s_3 + 3 * s_2;     // basis function 1
        float h10 = s_3 - 2 * s_2 + s;      // basis function 2
        float h11 = s_3 - s_2;              // basis function 3

        // The neighbors that shape the tangents: the point before from and the point after to, where
        // there are. (Blending a loop, from may be the last point and to the first.)
        const Point* before = from == &_points.front() ? nullptr : from - 1;
        const Point* after = to == &_points.back() ? nullptr : to + 1;

        float* fromValue = from->value;
        float* toValue = to->value;

        // Interpolates a component as a scalar.
        const auto scalar = [&](size_t i) {
            if (fromValue[i] == toValue[i]) {
                dst[i] = fromValue[i];
                return;
            }
            const float outValue =
                before ? (toValue[i] - before->value[i]) * ((from->time - before->time) / (to->time - before->time))
                       : toValue[i] - fromValue[i];
            const float inValue =
                after ? (after->value[i] - fromValue[i]) * ((to->time - from->time) / (after->time - from->time))
                      : toValue[i] - fromValue[i];
            dst[i] = hermiteSmooth(h00, h01, h10, h11, fromValue[i], outValue, toValue[i], inValue);
        };

        if (!_quaternionOffset) {
            for (size_t i = 0; i < _componentCount; i++)
                scalar(i);
            return;
        }

        // Interpolate any values up to the quaternion offset as scalars.
        const unsigned int quaternionOffset = *_quaternionOffset;
        for (unsigned int i = 0; i < quaternionOffset; i++)
            scalar(i);

        // Handle quaternion component.
        const float outValue =
            before ? (to->time - before->time) * ((from->time - before->time) / (to->time - before->time))
                   : to->time - from->time;
        const float inValue = after
                                  ? (after->time - from->time) * ((to->time - from->time) / (after->time - from->time))
                                  : to->time - from->time;
        float interpTime = hermiteSmooth(h00, h01, h10, h11, from->time, outValue, to->time, inValue);
        interpolateQuaternion(interpTime, (fromValue + quaternionOffset), (toValue + quaternionOffset),
                              (dst + quaternionOffset));

        // Handle remaining components (if any) as scalars
        for (unsigned int i = quaternionOffset + 4; i < _componentCount; i++)
            scalar(i);
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateLinear(float s, const Point* from, const Point* to, float* dst) const noexcept {
        float* fromValue = from->value;
        float* toValue = to->value;

        if (!_quaternionOffset) {
            for (size_t i = 0; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = lerpInl(s, fromValue[i], toValue[i]);
            }
        } else {
            // Interpolate any values up to the quaternion offset as scalars.
            unsigned int quaternionOffset = *_quaternionOffset;
            unsigned int i = 0;
            for (i = 0; i < quaternionOffset; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = lerpInl(s, fromValue[i], toValue[i]);
            }

            // Handle quaternion component.
            interpolateQuaternion(s, (fromValue + i), (toValue + i), (dst + i));

            // handle any remaining components as scalars
            for (i += 4; i < _componentCount; i++) {
                if (fromValue[i] == toValue[i])
                    dst[i] = fromValue[i];
                else
                    dst[i] = lerpInl(s, fromValue[i], toValue[i]);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Curve::interpolateQuaternion(float s, float* from, float* to, float* dst) const noexcept {
        // Evaluate.
        if (s >= 0)
            Quaternion::slerp(from[0], from[1], from[2], from[3], to[0], to[1], to[2], to[3], s, dst, dst + 1, dst + 2,
                              dst + 3);
        else
            Quaternion::slerp(to[0], to[1], to[2], to[3], from[0], from[1], from[2], from[3], s, dst, dst + 1, dst + 2,
                              dst + 3);
    }

    //----------------------------------------------------------------------------
    int Curve::determineIndex(float time, unsigned int min, unsigned int max) const noexcept {
        unsigned int mid;

        // Do a binary search to determine the index.
        do {
            mid = (min + max) >> 1;

            if (time >= _points[mid].time && time < _points[mid + 1].time)
                return mid;
            else if (time < _points[mid].time)
                max = mid - 1;
            else
                min = mid + 1;
        } while (min <= max);

        return max;
    }

    //----------------------------------------------------------------------------
    std::optional<Curve::InterpolationType> Curve::getInterpolationType(std::string_view curveId) noexcept {
        static const std::unordered_map<std::string_view, InterpolationType> interpolationMap = {
            {"BEZIER", BEZIER},
            {"BSPLINE", BSPLINE},
            {"FLAT", FLAT},
            {"HERMITE", HERMITE},
            {"LINEAR", LINEAR},
            {"SMOOTH", SMOOTH},
            {"STEP", STEP},
            {"QUADRATIC_IN", QUADRATIC_IN},
            {"QUADRATIC_OUT", QUADRATIC_OUT},
            {"QUADRATIC_IN_OUT", QUADRATIC_IN_OUT},
            {"QUADRATIC_OUT_IN", QUADRATIC_OUT_IN},
            {"CUBIC_IN", CUBIC_IN},
            {"CUBIC_OUT", CUBIC_OUT},
            {"CUBIC_IN_OUT", CUBIC_IN_OUT},
            {"CUBIC_OUT_IN", CUBIC_OUT_IN},
            {"QUARTIC_IN", QUARTIC_IN},
            {"QUARTIC_OUT", QUARTIC_OUT},
            {"QUARTIC_IN_OUT", QUARTIC_IN_OUT},
            {"QUARTIC_OUT_IN", QUARTIC_OUT_IN},
            {"QUINTIC_IN", QUINTIC_IN},
            {"QUINTIC_OUT", QUINTIC_OUT},
            {"QUINTIC_IN_OUT", QUINTIC_IN_OUT},
            {"QUINTIC_OUT_IN", QUINTIC_OUT_IN},
            {"SINE_IN", SINE_IN},
            {"SINE_OUT", SINE_OUT},
            {"SINE_IN_OUT", SINE_IN_OUT},
            {"SINE_OUT_IN", SINE_OUT_IN},
            {"EXPONENTIAL_IN", EXPONENTIAL_IN},
            {"EXPONENTIAL_OUT", EXPONENTIAL_OUT},
            {"EXPONENTIAL_IN_OUT", EXPONENTIAL_IN_OUT},
            {"EXPONENTIAL_OUT_IN", EXPONENTIAL_OUT_IN},
            {"CIRCULAR_IN", CIRCULAR_IN},
            {"CIRCULAR_OUT", CIRCULAR_OUT},
            {"CIRCULAR_IN_OUT", CIRCULAR_IN_OUT},
            {"CIRCULAR_OUT_IN", CIRCULAR_OUT_IN},
            {"ELASTIC_IN", ELASTIC_IN},
            {"ELASTIC_OUT", ELASTIC_OUT},
            {"ELASTIC_IN_OUT", ELASTIC_IN_OUT},
            {"ELASTIC_OUT_IN", ELASTIC_OUT_IN},
            {"OVERSHOOT_IN", OVERSHOOT_IN},
            {"OVERSHOOT_OUT", OVERSHOOT_OUT},
            {"OVERSHOOT_IN_OUT", OVERSHOOT_IN_OUT},
            {"OVERSHOOT_OUT_IN", OVERSHOOT_OUT_IN},
            {"BOUNCE_IN", BOUNCE_IN},
            {"BOUNCE_OUT", BOUNCE_OUT},
            {"BOUNCE_IN_OUT", BOUNCE_IN_OUT},
            {"BOUNCE_OUT_IN", BOUNCE_OUT_IN}};

        const auto it = interpolationMap.find(curveId);
        if (it == interpolationMap.end())
            return std::nullopt;
        return it->second;
    }

}  // namespace OnePlay::Math

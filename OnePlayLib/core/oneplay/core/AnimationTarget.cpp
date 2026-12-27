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
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/math/Transform.h>
#include <oneplay/renderer/MaterialParameter.h>

using namespace OnePlay::Animations;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Core {

    //----------------------------------------------------------------------------
    AnimationTarget::~AnimationTarget() {
        // Only the animations module adds channels, so it is there to remove them.
        if (_animationChannels && _functions)
            _functions->releaseChannels(*this);
        _animations.clear();
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::cloneInto(AnimationTarget* target, NodeCloneContext& context) const noexcept {
        if (_animationChannels && _functions)
            _functions->cloneChannelsInto(*this, *target, context);
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimation(const std::string& id, int propertyId,
                                                  std::span<const unsigned int> keyTimes,
                                                  std::span<const float> keyValues,
                                                  Curve::InterpolationType type) noexcept {
        return _functions ? _functions->createAnimation(*this, id, propertyId, keyTimes, keyValues, type) : nullptr;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimation(const std::string& id, int propertyId,
                                                  std::span<const unsigned int> keyTimes,
                                                  std::span<const float> keyValues, std::span<const float> keyInValue,
                                                  std::span<const float> keyOutValue,
                                                  Curve::InterpolationType type) noexcept {
        return _functions ? _functions->createAnimationWithTangents(*this, id, propertyId, keyTimes, keyValues,
                                                                    keyInValue, keyOutValue, type)
                          : nullptr;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimation(const std::string& id, const std::string& url) noexcept {
        return _functions ? _functions->createAnimationFromUrl(*this, id, url) : nullptr;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimation(const std::string& id, Properties* animationProperties) noexcept {
        return _functions ? _functions->createAnimationFromProperties(*this, id, animationProperties) : nullptr;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationFromTo(const std::string& id, int propertyId,
                                                        std::span<const float> from, std::span<const float> to,
                                                        Curve::InterpolationType type,
                                                        unsigned long duration) noexcept {
        return _functions ? _functions->createAnimationFromTo(*this, id, propertyId, from, to, type, duration)
                          : nullptr;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationFromBy(const std::string& id, int propertyId,
                                                        std::span<const float> from, std::span<const float> by,
                                                        Curve::InterpolationType type,
                                                        unsigned long duration) noexcept {
        return _functions ? _functions->createAnimationFromBy(*this, id, propertyId, from, by, type, duration)
                          : nullptr;
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::destroyAnimation(const std::string& id) noexcept {
        if (_functions)
            _functions->destroyAnimation(*this, id);
    }

    //----------------------------------------------------------------------------
    Animation* AnimationTarget::getAnimation(std::string_view id) const noexcept {
        return _functions ? _functions->getAnimation(*this, id) : nullptr;
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::addToAnimation(Animation& animation, int propertyId, std::span<const unsigned int> keyTimes,
                                         std::span<const float> keyValues, Curve::InterpolationType type) noexcept {
        if (_functions)
            _functions->addToAnimation(*this, animation, propertyId, keyTimes, keyValues, type);
    }

    //----------------------------------------------------------------------------
    std::optional<int> AnimationTarget::getPropertyId(TargetType type, std::string_view propertyIdStr) noexcept {
        if (type == AnimationTarget::TRANSFORM) {
            if (propertyIdStr == "ANIMATE_SCALE") {
                return Transform::kAnimateScale;
            } else if (propertyIdStr == "ANIMATE_SCALE_X") {
                return Transform::kAnimateScaleX;
            } else if (propertyIdStr == "ANIMATE_SCALE_Y") {
                return Transform::kAnimateScaleY;
            } else if (propertyIdStr == "ANIMATE_SCALE_Z") {
                return Transform::kAnimateScaleZ;
            } else if (propertyIdStr == "ANIMATE_ROTATE") {
                return Transform::kAnimateRotate;
            } else if (propertyIdStr == "ANIMATE_TRANSLATE") {
                return Transform::kAnimateTranslate;
            } else if (propertyIdStr == "ANIMATE_TRANSLATE_X") {
                return Transform::kAnimateTranslateX;
            } else if (propertyIdStr == "ANIMATE_TRANSLATE_Y") {
                return Transform::kAnimateTranslateY;
            } else if (propertyIdStr == "ANIMATE_TRANSLATE_Z") {
                return Transform::kAnimateTranslateZ;
            } else if (propertyIdStr == "ANIMATE_ROTATE_TRANSLATE") {
                return Transform::kAnimateRotateTranslate;
            } else if (propertyIdStr == "ANIMATE_SCALE_ROTATE_TRANSLATE") {
                return Transform::kAnimateScaleRotateTranslate;
            }
        } else {
            if (propertyIdStr == "ANIMATE_UNIFORM") {
                return MaterialParameter::kAnimateUniform;
            }
        }

        return std::nullopt;
    }

}  // namespace OnePlay::Core

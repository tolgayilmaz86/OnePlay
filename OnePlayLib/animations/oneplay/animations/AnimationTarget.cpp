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
#include <oneplay/animations/Animation.h>
#include <oneplay/animations/AnimationClip.h>
#include <oneplay/animations/AnimationController.h>
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/framework/Game.h>
#include <oneplay/renderer/MaterialParameter.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(AnimationTarget);
}

using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

static constexpr auto kAnimationTargetIndefiniteStr = "INDEFINITE";

using namespace OnePlay::Animations;

// The animations module defines the animation functions of the core class AnimationTarget.
namespace OnePlay::Core {

    //----------------------------------------------------------------------------
    void AnimationTarget::releaseChannels() noexcept {
        // Take the list out of the member first. Removing a channel can destroy its Animation,
        // and ~Animation calls removeChannel() on this target; with the member already empty
        // that call does nothing instead of changing the list we are looping over.
        if (auto channels = std::move(_animationChannels)) {
            // Keep every Animation alive until all of our channels are removed, so no Animation
            // is destroyed mid-loop and deletes a channel we have not reached yet.
            std::vector<AnimationPtr> animations;
            animations.reserve(channels->size());
            for (auto* channel : *channels) {
                assert(channel);
                if (auto animation = channel->getAnimation())
                    animations.push_back(std::move(animation));
            }

            // Animation owns each channel, so removeChannel() also deletes it.
            for (auto* channel : *channels) {
                if (auto animation = channel->getAnimation())
                    animation->removeChannel(channel);
            }
        }
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationImpl(const std::string& id, int propertyId,
                                                      std::span<const unsigned int> keyTimes,
                                                      std::span<const float> keyValues,
                                                      Curve::InterpolationType type) noexcept {
        assert(type != Curve::BEZIER && type != Curve::HERMITE);

        auto animation = Animation::create(id);
        animation->createChannel(this, propertyId, keyTimes, keyValues, type);

        // Store the animation to maintain its lifetime
        _animations[id] = animation;

        return animation;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationImpl(
        const std::string& id, int propertyId, std::span<const unsigned int> keyTimes, std::span<const float> keyValues,
        std::span<const float> keyInValue, std::span<const float> keyOutValue, Curve::InterpolationType type) noexcept {
        auto animation = Animation::create(id);
        animation->createChannel(this, propertyId, keyTimes, keyValues, keyInValue, keyOutValue, type);

        // Store the animation to maintain its lifetime
        _animations[id] = animation;

        return animation;
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationImpl(const std::string& id, const std::string& url) noexcept {
        const Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
        if (!loaded)
            return nullptr;
        const std::unique_ptr<Properties>& p = *loaded;

        return createAnimation(id, (p->getNamespace().length() > 0) ? p.get() : p->getNextNamespace());
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationFromToImpl(const std::string& id, int propertyId,
                                                            std::span<const float> from, std::span<const float> to,
                                                            Curve::InterpolationType type,
                                                            unsigned long duration) noexcept {
        [[maybe_unused]] const unsigned int propertyComponentCount = getAnimationPropertyComponentCount(propertyId);
        assert(propertyComponentCount > 0);
        assert(from.size() == propertyComponentCount && to.size() == propertyComponentCount);

        std::vector<float> keyValues(from.begin(), from.end());
        keyValues.insert(keyValues.end(), to.begin(), to.end());
        const unsigned int keyTimes[] = {0, static_cast<unsigned int>(duration)};

        return createAnimation(id, propertyId, keyTimes, keyValues, type);
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationFromByImpl(const std::string& id, int propertyId,
                                                            std::span<const float> from, std::span<const float> by,
                                                            Curve::InterpolationType type,
                                                            unsigned long duration) noexcept {
        [[maybe_unused]] const unsigned int propertyComponentCount = getAnimationPropertyComponentCount(propertyId);
        assert(propertyComponentCount > 0);
        assert(from.size() == propertyComponentCount && by.size() == propertyComponentCount);

        // Copy both inputs, then turn the "by" offsets into absolute end values in the copy,
        // so the caller's buffers stay unchanged.
        std::vector<float> keyValues(from.begin(), from.end());
        keyValues.insert(keyValues.end(), by.begin(), by.end());
        convertByValues(propertyId, propertyComponentCount, keyValues.data(),
                        keyValues.data() + propertyComponentCount);
        const unsigned int keyTimes[] = {0, static_cast<unsigned int>(duration)};

        return createAnimation(id, propertyId, keyTimes, keyValues, type);
    }

    //----------------------------------------------------------------------------
    AnimationPtr AnimationTarget::createAnimationImpl(const std::string& id, Properties* animationProperties) noexcept {
        assert(animationProperties);
        if (animationProperties->getNamespace() != "animation") {
            Log::Error("Invalid animation namespace '{}'.", animationProperties->getNamespace());
            return nullptr;
        }

        const std::string propertyIdStr(animationProperties->getString("property"));
        if (propertyIdStr.empty()) {
            Log::Error("Attribute 'property' must be specified for an animation.");
            return nullptr;
        }

        // Get animation target property id
        const std::optional<int> propertyIdValue = getPropertyId(_targetType, propertyIdStr);
        if (!propertyIdValue) {
            Log::Error("Property ID is invalid.");
            return nullptr;
        }
        const int propertyId = *propertyIdValue;

        unsigned int keyCount = animationProperties->getInt("keyCount");
        if (keyCount == 0) {
            Log::Error("Attribute 'keyCount' must be specified for an animation.");
            return nullptr;
        }

        const std::string keyTimesStr(animationProperties->getString("keyTimes"));
        if (keyTimesStr.empty()) {
            Log::Error("Attribute 'keyTimes' must be specified for an animation.");
            return nullptr;
        }

        const std::string keyValuesStr(animationProperties->getString("keyValues"));
        if (keyValuesStr.empty()) {
            Log::Error("Attribute 'keyValues' must be specified for an animation.");
            return nullptr;
        }

        const std::string curveStr(animationProperties->getString("curve"));
        if (curveStr.empty()) {
            Log::Error("Attribute 'curve' must be specified for an animation.");
            return nullptr;
        }
        const std::optional<Curve::InterpolationType> curve = Curve::getInterpolationType(curveStr);
        if (!curve) {
            Log::Error("Unknown curve type '{}' for an animation.", curveStr);
            return nullptr;
        }

        char delimeter = ' ';
        size_t startOffset = 0;
        size_t endOffset = std::string::npos;

        auto keyTimes = std::make_unique<unsigned int[]>(keyCount);
        for (size_t i = 0; i < keyCount; i++) {
            endOffset = static_cast<std::string>(keyTimesStr).find_first_of(delimeter, startOffset);
            if (endOffset != std::string::npos) {
                keyTimes[i] = std::strtoul(
                    static_cast<std::string>(keyTimesStr).substr(startOffset, endOffset - startOffset).c_str(), nullptr,
                    0);
            } else {
                keyTimes[i] = std::strtoul(static_cast<std::string>(keyTimesStr)
                                               .substr(startOffset, static_cast<std::string>(keyTimesStr).length())
                                               .c_str(),
                                           nullptr, 0);
            }
            startOffset = endOffset + 1;
        }

        startOffset = 0;
        endOffset = std::string::npos;

        int componentCount = getAnimationPropertyComponentCount(propertyId);
        assert(componentCount > 0);

        unsigned int components = keyCount * componentCount;

        auto keyValues = std::make_unique<float[]>(components);
        for (size_t i = 0; i < components; i++) {
            endOffset = static_cast<std::string>(keyValuesStr).find_first_of(delimeter, startOffset);
            if (endOffset != std::string::npos) {
                keyValues[i] = std::atof(
                    static_cast<std::string>(keyValuesStr).substr(startOffset, endOffset - startOffset).c_str());
            } else {
                keyValues[i] = std::atof(static_cast<std::string>(keyValuesStr)
                                             .substr(startOffset, static_cast<std::string>(keyValuesStr).length())
                                             .c_str());
            }
            startOffset = endOffset + 1;
        }

        const std::string keyInStr(animationProperties->getString("keyIn"));
        std::unique_ptr<float[]> keyIn;
        if (!keyInStr.empty()) {
            keyIn = std::make_unique<float[]>(components);
            startOffset = 0;
            endOffset = std::string::npos;
            for (size_t i = 0; i < components; i++) {
                endOffset = static_cast<std::string>(keyInStr).find_first_of(delimeter, startOffset);
                if (endOffset != std::string::npos) {
                    keyIn[i] = std::atof(
                        static_cast<std::string>(keyInStr).substr(startOffset, endOffset - startOffset).c_str());
                } else {
                    keyIn[i] = std::atof(static_cast<std::string>(keyInStr)
                                             .substr(startOffset, static_cast<std::string>(keyInStr).length())
                                             .c_str());
                }
                startOffset = endOffset + 1;
            }
        }

        const std::string keyOutStr(animationProperties->getString("keyOut"));
        std::unique_ptr<float[]> keyOut;
        if (!keyOutStr.empty()) {
            keyOut = std::make_unique<float[]>(components);
            startOffset = 0;
            endOffset = std::string::npos;
            for (size_t i = 0; i < components; i++) {
                endOffset = static_cast<std::string>(keyOutStr).find_first_of(delimeter, startOffset);
                if (endOffset != std::string::npos) {
                    keyOut[i] = std::atof(
                        static_cast<std::string>(keyOutStr).substr(startOffset, endOffset - startOffset).c_str());
                } else {
                    keyOut[i] = std::atof(static_cast<std::string>(keyOutStr)
                                              .substr(startOffset, static_cast<std::string>(keyOutStr).length())
                                              .c_str());
                }
                startOffset = endOffset + 1;
            }
        }

        AnimationPtr animation = nullptr;
        if (keyIn && keyOut) {
            animation = createAnimation(id, propertyId, std::span(keyTimes.get(), keyCount),
                                        std::span(keyValues.get(), components), std::span(keyIn.get(), components),
                                        std::span(keyOut.get(), components), *curve);
        } else {
            animation = createAnimation(id, propertyId, std::span(keyTimes.get(), keyCount),
                                        std::span(keyValues.get(), components), *curve);
        }

        const std::string repeat(animationProperties->getString("repeatCount"));
        if (!repeat.empty() && animation) {
            if (repeat == kAnimationTargetIndefiniteStr) {
                animation->getClip()->setRepeatCount(AnimationClip::kRepeatIndefinite);
            } else {
                float value;
                sscanf(repeat.c_str(), "%f", &value);
                animation->getClip()->setRepeatCount(value);
            }
        }

        Properties* pClip = animationProperties->getNextNamespace();
        if (pClip && pClip->getNamespace() == "clip" && animation) {
            int frameCount = animationProperties->getInt("frameCount");
            if (frameCount <= 0) {
                Log::Error("Frame count must be greater than zero for a clip.");
                return animation;
            }
            animation->createClips(animationProperties, (unsigned int)frameCount);
        }

        return animation;
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::destroyAnimationImpl(const std::string& id) noexcept {
        // Find the animation with the specified ID.
        AnimationChannel* channel = getChannel(id);
        if (channel == nullptr)
            return;

        // Remove this target's channel from animation, and from the target's list of channels.
        auto animation = channel->getAnimation();
        if (animation) {
            // removeChannel from animation will delete the channel via unique_ptr
            animation->removeChannel(channel);
        }
        // Remove from our local list (non-owning)
        removeChannel(channel);

        // Remove from stored animations map
        if (id.empty()) {
            // Remove first animation if id is empty
            if (!_animations.empty()) {
                _animations.erase(_animations.begin());
            }
        } else {
            _animations.erase(id);
        }
    }

    //----------------------------------------------------------------------------
    Animation* AnimationTarget::getAnimationImpl(std::string_view id) const noexcept {
        // First check the stored animations map
        if (!_animations.empty()) {
            if (id.empty()) {
                // Return the first animation if id is empty
                return _animations.begin()->second.get();
            }

            auto it = _animations.find(id);
            if (it != _animations.end()) {
                return it->second.get();
            }
        }

        // Fallback: check animation channels for animations not stored in our map
        // (e.g., animations created externally and added via channels)
        if (_animationChannels) {
            if (id.empty() && !_animationChannels->empty()) {
                auto animation = (*_animationChannels->begin())->getAnimation();
                return animation.get();
            }

            for (auto& channel : *_animationChannels) {
                assert(channel);
                auto animation = channel->getAnimation();
                if (animation && animation->_id.compare(id) == 0) {
                    return animation.get();
                }
            }
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    const AnimationTarget::AnimationFunctions& AnimationTarget::animationsModuleFunctions() noexcept {
        static const AnimationFunctions functions{
            .createAnimation =
                [](AnimationTarget& target, const std::string& id, int propertyId,
                   std::span<const unsigned int> keyTimes, std::span<const float> keyValues,
                   Curve::InterpolationType type) noexcept {
                    return target.createAnimationImpl(id, propertyId, keyTimes, keyValues, type);
                },
            .createAnimationWithTangents =
                [](AnimationTarget& target, const std::string& id, int propertyId,
                   std::span<const unsigned int> keyTimes, std::span<const float> keyValues,
                   std::span<const float> keyIn, std::span<const float> keyOut,
                   Curve::InterpolationType type) noexcept {
                    return target.createAnimationImpl(id, propertyId, keyTimes, keyValues, keyIn, keyOut, type);
                },
            .createAnimationFromUrl =
                [](AnimationTarget& target, const std::string& id, const std::string& url) noexcept {
                    return target.createAnimationImpl(id, url);
                },
            .createAnimationFromProperties =
                [](AnimationTarget& target, const std::string& id, Properties* properties) noexcept {
                    return target.createAnimationImpl(id, properties);
                },
            .createAnimationFromTo =
                [](AnimationTarget& target, const std::string& id, int propertyId, std::span<const float> from,
                   std::span<const float> to, Curve::InterpolationType type, unsigned long duration) noexcept {
                    return target.createAnimationFromToImpl(id, propertyId, from, to, type, duration);
                },
            .createAnimationFromBy =
                [](AnimationTarget& target, const std::string& id, int propertyId, std::span<const float> from,
                   std::span<const float> by, Curve::InterpolationType type, unsigned long duration) noexcept {
                    return target.createAnimationFromByImpl(id, propertyId, from, by, type, duration);
                },
            .destroyAnimation =
                [](AnimationTarget& target, const std::string& id) noexcept {
                    target.destroyAnimationImpl(id);
                },
            .getAnimation =
                [](const AnimationTarget& target, std::string_view id) noexcept {
                    return target.getAnimationImpl(id);
                },
            .addToAnimation =
                [](AnimationTarget& target, Animation& animation, int propertyId,
                   std::span<const unsigned int> keyTimes, std::span<const float> keyValues,
                   Curve::InterpolationType type) noexcept {
                    std::ignore = animation.createChannel(&target, propertyId, keyTimes, keyValues, type);
                },
            .releaseChannels =
                [](AnimationTarget& target) noexcept {
                    target.releaseChannels();
                },
            .cloneChannelsInto =
                [](const AnimationTarget& target, AnimationTarget& clone, NodeCloneContext& context) noexcept {
                    target.cloneChannelsInto(&clone, context);
                },
        };
        return functions;
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::addChannel(AnimationChannel* channel) noexcept {
        if (!_animationChannels)
            _animationChannels = std::make_unique<std::vector<AnimationChannel*>>();

        assert(channel);
        _animationChannels->push_back(channel);
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::removeChannel(AnimationChannel* channel) noexcept {
        if (_animationChannels) {
            auto itr = std::remove_if(_animationChannels->begin(), _animationChannels->end(),
                                      [channel](AnimationChannel* temp) {
                                          return temp == channel;
                                      });

            // Only erase if we found any matching channel
            if (itr != _animationChannels->end()) {
                _animationChannels->erase(itr, _animationChannels->end());

                // Check if the vector is empty before deleting
                if (_animationChannels->empty()) {
                    _animationChannels.reset();
                }
            }
        }
    }

    //----------------------------------------------------------------------------
    AnimationChannel* AnimationTarget::getChannel(const std::string& id) const noexcept {
        if (_animationChannels) {
            if (id.empty()) {
                return _animationChannels->front();  // Return the first element if id is null
            }

            for (const auto& channelPtr : *_animationChannels) {
                assert(channelPtr);
                auto animation = channelPtr->getAnimation();
                if (animation && animation->_id.compare(id) == 0) {
                    // Found!
                    return channelPtr;
                }
            }
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::cloneChannelsInto(AnimationTarget* target, NodeCloneContext& context) const noexcept {
        if (_animationChannels) {
            for (AnimationChannel* channel : *_animationChannels) {
                assert(channel);
                auto srcAnimation = channel->getAnimation();
                if (!srcAnimation)
                    continue;

                AnimationPtr clonedAnimation = context.findClonedAnimation(srcAnimation.get());
                if (clonedAnimation) {
                    clonedAnimation->addChannelCopy(*channel, target);
                } else {
                    // Clone the animation and register it with the context so that it only gets cloned once.
                    clonedAnimation = srcAnimation->clone(channel, target);
                    context.registerClonedAnimation(srcAnimation.get(), clonedAnimation);
                }
            }
        }
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::convertByValues(unsigned int propertyId, unsigned int componentCount, float* from,
                                          float* by) noexcept {
        if (_targetType == AnimationTarget::TRANSFORM) {
            switch (propertyId) {
                case Transform::kAnimateScale:
                case Transform::kAnimateScaleUnit:
                case Transform::kAnimateScaleX:
                case Transform::kAnimateScaleY:
                case Transform::kAnimateScaleZ: {
                    convertScaleByValues(from, by, componentCount);
                    break;
                }
                case Transform::kAnimateTranslate:
                case Transform::kAnimateTranslateX:
                case Transform::kAnimateTranslateY:
                case Transform::kAnimateTranslateZ: {
                    convertByValues(from, by, componentCount);
                    break;
                }
                case Transform::kAnimateRotate: {
                    convertQuaternionByValues(from, by);
                    break;
                }
                case Transform::kAnimateRotateTranslate: {
                    convertQuaternionByValues(from, by);
                    convertByValues(from + 4, by + 4, 3);
                    break;
                }
                case Transform::kAnimateScaleRotateTranslate: {
                    convertScaleByValues(from, by, 3);
                    convertQuaternionByValues(from + 3, by + 3);
                    convertByValues(from + 7, by + 7, 3);
                    break;
                }
            }
        } else {
            convertByValues(from, by, componentCount);
        }
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::convertQuaternionByValues(float* from, float* by) noexcept {
        Quaternion qFrom(from);
        Quaternion qBy(by);
        qBy.multiply(qFrom);
        memcpy(by, (float*)&qBy, sizeof(float) * 4);
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::convertScaleByValues(float* from, float* by, unsigned int componentCount) noexcept {
        for (size_t i = 0; i < componentCount; i++) {
            by[i] *= from[i];
        }
    }

    //----------------------------------------------------------------------------
    void AnimationTarget::convertByValues(float* from, float* by, unsigned int componentCount) noexcept {
        for (size_t i = 0; i < componentCount; i++) {
            by[i] += from[i];
        }
    }

}  // namespace OnePlay::Core

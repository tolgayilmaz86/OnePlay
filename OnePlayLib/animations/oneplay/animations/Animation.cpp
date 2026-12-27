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
#include <oneplay/math/Transform.h>
#include <oneplay/scenes/Properties.h>

namespace {
    LOG_DECLARE_MODULE(Animation);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

static constexpr auto kAnimationIndefiniteStr = "INDEFINITE";
static constexpr auto kAnimationRotateOffset = 0;
static constexpr auto kAnimationSrtOffset = 3;

namespace OnePlay::Animations {

    //----------------------------------------------------------------------------
    AnimationPtr Animation::create(const std::string& id) noexcept {
        return std::make_shared<Animation>(PrivateKey{}, id);
    }

    //----------------------------------------------------------------------------
    Animation::Animation(PrivateKey, const std::string& id) noexcept
        : _controller(Game::getInstance()->getModule<AnimationController>())
        , _id(id) {}

    //----------------------------------------------------------------------------
    Animation::Animation(const std::string& id) noexcept
        : _controller(Game::getInstance()->getModule<AnimationController>())
        , _id(id) {}

    //----------------------------------------------------------------------------
    Animation::~Animation() {
        // Remove channels from their targets before destruction
        for (auto& channel : _channels) {
            if (channel && channel->_target) {
                channel->_target->removeChannel(channel.get());
            }
        }

        // The controller drops a clip without an animation the next time it comes to it. It is not told
        // here, because a clip's listener may be what releases the animation, while the controller
        // walks its clips.
        if (_defaultClip)
            _defaultClip->_animation = nullptr;
        for (auto& [clipId, clipPtr] : _clipsMap) {
            if (clipPtr)
                clipPtr->_animation = nullptr;
        }
        // _channels, _defaultClip, and _clipsMap are automatically cleaned up
    }

    //----------------------------------------------------------------------------
    AnimationChannel::AnimationChannel(Core::FactoryKey<AnimationChannel, Animation> /*key*/,
                                       const std::shared_ptr<Animation>& animation, AnimationTarget* target,
                                       int propertyId, std::shared_ptr<Curve> curve, unsigned long duration) noexcept
        : _animation(animation)
        , _target(target)
        , _propertyId(propertyId)
        , _curve(std::move(curve))
        , _duration(duration) {
        assert(!_animation.expired());
        assert(_target);
        assert(_curve);

        // get property component count, and ensure the property exists on the AnimationTarget by
        // getting the property component count.
        assert(_target->getAnimationPropertyComponentCount(propertyId));
        _target->addChannel(this);
    }

    //----------------------------------------------------------------------------
    AnimationChannel::AnimationChannel(Core::FactoryKey<AnimationChannel, Animation> /*key*/,
                                       const AnimationChannel& copy, const std::shared_ptr<Animation>& animation,
                                       AnimationTarget* target) noexcept
        : _animation(animation)
        , _target(target)
        , _propertyId(copy._propertyId)
        , _curve(copy._curve)
        , _duration(copy._duration) {
        assert(_curve);
        assert(_target);
        assert(!_animation.expired());

        _target->addChannel(this);
    }

    //----------------------------------------------------------------------------
    AnimationChannel::~AnimationChannel() = default;

    //----------------------------------------------------------------------------
    void Animation::createClips(const std::string& url) noexcept {
        const Core::Result<std::unique_ptr<Properties>> properties = Properties::create(url);
        if (!properties) {
            Log::Error("Animation '{}' has no clips: its clip file '{}' cannot be loaded.", _id, url);
            return;
        }

        Properties* pAnimation =
            (*properties)->getNamespace().length() > 0 ? properties->get() : (*properties)->getNextNamespace();
        if (!pAnimation) {
            Log::Error("Animation '{}' has no clips: its clip file '{}' is empty.", _id, url);
            return;
        }

        int frameCount = pAnimation->getInt("frameCount");
        if (frameCount <= 0) {
            Log::Error("The animation's frame count must be greater than 0, in '{}'.", url);
            return;
        }

        createClips(pAnimation, (unsigned int)frameCount);
    }

    //----------------------------------------------------------------------------
    AnimationClip* Animation::createClip(const std::string& id, unsigned long begin, unsigned long end) noexcept {
        auto clip = AnimationClip::create(id, this, begin, end);

        addClip(clip);

        return clip.get();
    }

    //----------------------------------------------------------------------------
    AnimationClip* Animation::getClip(std::string_view id) noexcept {
        // If id is nullptr return the default clip.
        if (id.empty()) {
            if (!_defaultClip)
                createDefaultClip();

            return _defaultClip.get();
        } else {
            return findClip(id);
        }
    }

    //----------------------------------------------------------------------------
    void Animation::play(std::string_view clipId) noexcept {
        // If id is nullptr, play the default clip.
        if (clipId.empty()) {
            if (_defaultClip == nullptr)
                createDefaultClip();

            _defaultClip->play();
        } else {
            // Find animation clip and play.
            AnimationClip* clip = findClip(clipId);
            if (clip != nullptr)
                clip->play();
        }
    }

    //----------------------------------------------------------------------------
    void Animation::stop(std::string_view clipId) noexcept {
        // If id is nullptr, play the default clip.
        if (clipId.empty()) {
            if (_defaultClip)
                _defaultClip->stop();
        } else {
            // Find animation clip and play.
            AnimationClip* clip = findClip(clipId);
            if (clip != nullptr)
                clip->stop();
        }
    }

    //----------------------------------------------------------------------------
    void Animation::pause(std::string_view clipId) noexcept {
        if (clipId.empty()) {
            if (_defaultClip)
                _defaultClip->pause();
        } else {
            AnimationClip* clip = findClip(clipId);
            if (clip != nullptr)
                clip->pause();
        }
    }

    //----------------------------------------------------------------------------
    bool Animation::targets(AnimationTarget* target) const noexcept {
        bool targetExists = std::any_of(_channels.begin(), _channels.end(), [target](const ChannelPtr& channel) {
            assert(channel);  // Ensure channel is not null
            return channel->_target == target;
        });

        return targetExists;
    }

    //----------------------------------------------------------------------------
    void Animation::createDefaultClip() noexcept {
        _defaultClip = AnimationClip::create("default_clip", this, 0.0f, _duration);
    }

    //----------------------------------------------------------------------------
    void Animation::createClips(Properties* animationProperties, unsigned int frameCount) noexcept {
        assert(animationProperties);

        Properties* pClip = animationProperties->getNextNamespace();

        while (pClip != nullptr && pClip->getNamespace() == "clip") {
            int begin = pClip->getInt("begin");
            int end = pClip->getInt("end");

            AnimationClip* clip = createClip(pClip->getId(), ((float)begin / frameCount) * _duration,
                                             ((float)end / frameCount) * _duration);

            const std::string repeat(pClip->getString("repeatCount"));
            if (!repeat.empty()) {
                if (repeat == kAnimationIndefiniteStr) {
                    clip->setRepeatCount(AnimationClip::kRepeatIndefinite);
                } else {
                    float value;
                    sscanf(repeat.c_str(), "%f", &value);
                    clip->setRepeatCount(value);
                }
            }

            const std::string speed(pClip->getString("speed"));
            if (!speed.empty()) {
                float value;
                sscanf(speed.c_str(), "%f", &value);
                clip->setSpeed(value);
            }

            clip->setLoopBlendTime(pClip->getFloat("loopBlendTime"));  // returns zero if not specified

            pClip = animationProperties->getNextNamespace();
        }
    }

    //----------------------------------------------------------------------------
    void Animation::addClip(const AnimationClipPtr& clip) noexcept {
        _clipsMap.insert({clip->getId(), clip});
    }

    //----------------------------------------------------------------------------
    AnimationClip* Animation::findClip(std::string_view id) const noexcept {
        if (auto clip = _clipsMap.find(id); clip != _clipsMap.end())
            return clip->second.get();

        return nullptr;
    }

    //----------------------------------------------------------------------------
    /**
     * Checks the keys of a channel, which may come from a file: there is at least one key, the times
     * rise, the first and last differ if there are keys between them (their times are divided by
     * the difference), and there are componentCount values per key in each of the value spans. Logs
     * what is wrong.
     */
    [[nodiscard]] static bool validKeys(const std::string& animationId, std::span<const unsigned int> keyTimes,
                                        unsigned int componentCount,
                                        std::initializer_list<std::size_t> valueCounts) noexcept {
        if (keyTimes.empty() || componentCount == 0) {
            Log::Error("Animation '{}': a channel needs at least one key and an animatable property.", animationId);
            return false;
        }
        if (!std::ranges::is_sorted(keyTimes) || (keyTimes.size() > 2 && keyTimes.front() == keyTimes.back())) {
            Log::Error("Animation '{}': the key times must rise from the first key to the last.", animationId);
            return false;
        }
        const std::size_t expected = keyTimes.size() * componentCount;
        for (std::size_t count : valueCounts) {
            if (count != expected) {
                Log::Error("Animation '{}': {} keys of {} components need {} values, not {}.", animationId,
                           keyTimes.size(), componentCount, expected, count);
                return false;
            }
        }
        return true;
    }

    //----------------------------------------------------------------------------
    AnimationChannel* Animation::createChannel(AnimationTarget* target, int propertyId,
                                               std::span<const unsigned int> keyTimes, std::span<const float> keyValues,
                                               Curve::InterpolationType type) noexcept {
        assert(target);

        const unsigned int propertyComponentCount = target->getAnimationPropertyComponentCount(propertyId);
        if (!validKeys(_id, keyTimes, propertyComponentCount, {keyValues.size()}))
            return nullptr;
        const auto keyCount = static_cast<unsigned int>(keyTimes.size());

        auto curve = Curve::create(keyCount, propertyComponentCount);
        assert(curve);
        if (target->_targetType == AnimationTarget::TRANSFORM)
            setTransformRotationOffset(curve.get(), propertyId);

        unsigned int lowest = keyTimes[0];
        unsigned long duration = keyTimes[keyCount - 1] - lowest;

        std::vector<float> normalizedKeyTimes(keyCount);

        normalizedKeyTimes[0] = 0.0f;
        curve->setPoint(0, normalizedKeyTimes[0], keyValues.data(), type);

        unsigned int pointOffset = propertyComponentCount;
        unsigned int i = 1;
        for (; i < keyCount - 1; i++) {
            normalizedKeyTimes[i] = (float)(keyTimes[i] - lowest) / (float)duration;
            curve->setPoint(i, normalizedKeyTimes[i], keyValues.data() + pointOffset, type);
            pointOffset += propertyComponentCount;
        }
        if (keyCount > 1) {
            i = keyCount - 1;
            normalizedKeyTimes[i] = 1.0f;
            curve->setPoint(i, normalizedKeyTimes[i], keyValues.data() + pointOffset, type);
        }

        auto channel = std::make_unique<AnimationChannel>(Core::FactoryKey<AnimationChannel, Animation>{},
                                                          shared_from_this(), target, propertyId, curve, duration);
        Channel* rawPtr = channel.get();
        addChannel(std::move(channel));
        return rawPtr;
    }

    //----------------------------------------------------------------------------
    AnimationChannel* Animation::createChannel(AnimationTarget* target, int propertyId,
                                               std::span<const unsigned int> keyTimes, std::span<const float> keyValues,
                                               std::span<const float> keyInValue, std::span<const float> keyOutValue,
                                               Curve::InterpolationType type) noexcept {
        assert(target);

        const unsigned int propertyComponentCount = target->getAnimationPropertyComponentCount(propertyId);
        if (!validKeys(_id, keyTimes, propertyComponentCount,
                       {keyValues.size(), keyInValue.size(), keyOutValue.size()}))
            return nullptr;
        const auto keyCount = static_cast<unsigned int>(keyTimes.size());

        auto curve = Curve::create(keyCount, propertyComponentCount);
        assert(curve);
        if (target->_targetType == AnimationTarget::TRANSFORM)
            setTransformRotationOffset(curve.get(), propertyId);

        unsigned long lowest = keyTimes[0];
        unsigned long duration = keyTimes[keyCount - 1] - lowest;

        auto normalizedKeyTimes = std::make_unique<float[]>(keyCount);

        normalizedKeyTimes[0] = 0.0f;
        curve->setPoint(0, normalizedKeyTimes[0], keyValues.data(), type, keyInValue.data(), keyOutValue.data());

        unsigned int pointOffset = propertyComponentCount;
        unsigned int i = 1;
        for (; i < keyCount - 1; i++) {
            normalizedKeyTimes[i] = (float)(keyTimes[i] - lowest) / (float)duration;
            curve->setPoint(i, normalizedKeyTimes[i], keyValues.data() + pointOffset, type,
                            keyInValue.data() + pointOffset, keyOutValue.data() + pointOffset);
            pointOffset += propertyComponentCount;
        }
        i = keyCount - 1;
        normalizedKeyTimes[i] = 1.0f;
        curve->setPoint(i, normalizedKeyTimes[i], keyValues.data() + pointOffset, type, keyInValue.data() + pointOffset,
                        keyOutValue.data() + pointOffset);

        auto channel = std::make_unique<AnimationChannel>(Core::FactoryKey<AnimationChannel, Animation>{},
                                                          shared_from_this(), target, propertyId, curve, duration);
        Channel* rawPtr = channel.get();
        addChannel(std::move(channel));
        return rawPtr;
    }

    //----------------------------------------------------------------------------
    void Animation::addChannel(ChannelPtr channel) noexcept {
        assert(channel);
        if (channel->_duration > _duration)
            _duration = channel->_duration;
        _channels.push_back(std::move(channel));
    }

    //----------------------------------------------------------------------------
    void Animation::addChannelCopy(const Channel& channel, AnimationTarget* target) noexcept {
        addChannel(std::make_unique<AnimationChannel>(Core::FactoryKey<AnimationChannel, Animation>{}, channel,
                                                      shared_from_this(), target));
    }

    //----------------------------------------------------------------------------
    void Animation::removeChannel(Channel* channel) noexcept {
        auto itr = std::find_if(_channels.begin(), _channels.end(), [channel](const ChannelPtr& ptr) {
            return ptr.get() == channel;
        });

        if (itr != _channels.end()) {
            _channels.erase(itr);
        }
    }

    //----------------------------------------------------------------------------
    void Animation::setTransformRotationOffset(Curve* curve, unsigned int propertyId) noexcept {
        assert(curve);

        switch (propertyId) {
            case Transform::kAnimateRotate:
            case Transform::kAnimateRotateTranslate: curve->setQuaternionOffset(kAnimationRotateOffset); return;
            case Transform::kAnimateScaleRotate:
            case Transform::kAnimateScaleRotateTranslate: curve->setQuaternionOffset(kAnimationSrtOffset); return;
        }

        return;
    }

    //----------------------------------------------------------------------------
    AnimationPtr Animation::clone(Channel* channel, AnimationTarget* target) noexcept {
        assert(channel);

        auto animation = Animation::create(getId());

        animation->addChannelCopy(*channel, target);

        // Clone the clips
        if (_defaultClip)
            animation->_defaultClip = _defaultClip->clone(animation.get());

        for (const auto& [clipId, clipPtr] : _clipsMap)
            animation->addClip(clipPtr->clone(animation.get()));

        return animation;
    }

}  // namespace OnePlay::Animations

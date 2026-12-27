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
#include <oneplay/math/Quaternion.h>

using namespace OnePlay::Framework;

namespace OnePlay::Animations {

    //----------------------------------------------------------------------------
    //----------------------------------------------------------------------------
    AnimationClipPtr AnimationClip::create(const std::string& id, Animation* animation, unsigned long startTime,
                                           unsigned long endTime) noexcept {
        return std::make_shared<AnimationClip>(Core::FactoryKey<AnimationClip>{}, id, animation, startTime, endTime);
    }

    //----------------------------------------------------------------------------
    AnimationClip::AnimationClip(Core::FactoryKey<AnimationClip> /*key*/, const std::string& id, Animation* animation,
                                 unsigned long startTime, unsigned long endTime) noexcept
        : _id(id)
        , _animation(animation)
        , _startTime(startTime)
        , _endTime(endTime)
        , _duration(_endTime - _startTime)
        , _activeDuration(_duration * _repeatCount) {
        assert(_animation);
        assert(startTime <= _animation->_duration && endTime <= _animation->_duration);

        std::ranges::for_each(_animation->_channels, [this](const auto& channel) {
            assert(channel);
            assert(channel->getCurve());
            // Construct AnimationValue and add it to the values vector
            _values.emplace_back(std::make_unique<AnimationValue>(Core::FactoryKey<AnimationValue, AnimationClip>{},
                                                                  channel->getCurve()->getComponentCount()));
        });
    }

    //----------------------------------------------------------------------------
    void AnimationClip::setRepeatCount(float repeatCount) noexcept {
        assert(repeatCount == kRepeatIndefinite || repeatCount > 0.0f);

        _repeatCount = repeatCount;

        if (repeatCount == kRepeatIndefinite) {
            _activeDuration = _duration + _loopBlendTime;
        } else {
            _activeDuration = _duration * _repeatCount;

            if (repeatCount > 1.0f && _loopBlendTime > 0.0f)
                _activeDuration += std::ceil(repeatCount - 1.0f) * _loopBlendTime;
        }
    }

    //----------------------------------------------------------------------------
    void AnimationClip::setActiveDuration(unsigned long duration) noexcept {
        if (duration == kRepeatIndefinite) {
            _activeDuration = _duration + _loopBlendTime;
        } else {
            _activeDuration = duration;
            _repeatCount = (float)_activeDuration / (float)_duration;
        }
    }

    //----------------------------------------------------------------------------
    unsigned long AnimationClip::getActiveDuration() const noexcept {
        if (_repeatCount == kRepeatIndefinite)
            return kRepeatIndefinite;

        return _activeDuration;
    }

    //----------------------------------------------------------------------------
    void AnimationClip::setLoopBlendTime(float loopBlendTime) noexcept {
        if (loopBlendTime < 0.0f) {
            _loopBlendTime = 0;
        } else {
            _loopBlendTime = (unsigned int)loopBlendTime;
        }
    }

    //----------------------------------------------------------------------------
    bool AnimationClip::isPlaying() const noexcept {
        return (isClipStateBitSet(_kClipIsPlayingBit) && !isClipStateBitSet(_kClipIsPausedBit));
    }

    //----------------------------------------------------------------------------
    void AnimationClip::play() noexcept {
        if (isClipStateBitSet(_kClipIsPlayingBit)) {
            // If paused, reset the bit and return.
            if (isClipStateBitSet(_kClipIsPausedBit)) {
                resetClipStateBit(_kClipIsPausedBit);
                return;
            }

            // If the clip is set to be removed, reset the flag.
            if (isClipStateBitSet(_kClipIsMarkedForRemovalBit))
                resetClipStateBit(_kClipIsMarkedForRemovalBit);

            // Set the state bit to restart.
            setClipStateBit(_kClipIsRestartedBit);
        } else {
            setClipStateBit(_kClipIsPlayingBit);
            assert(_animation);
            assert(_animation->_controller);
            _animation->_controller->schedule(this);
        }

        _timeStarted = Game::getGameTime();
    }

    //----------------------------------------------------------------------------
    void AnimationClip::stop() noexcept {
        if (isClipStateBitSet(_kClipIsPlayingBit)) {
            // Reset the restarted and paused bits.
            resetClipStateBit(_kClipIsRestartedBit);
            resetClipStateBit(_kClipIsPausedBit);

            // Mark the clip to removed from the AnimationController.
            setClipStateBit(_kClipIsMarkedForRemovalBit);
        }
    }

    //----------------------------------------------------------------------------
    void AnimationClip::pause() noexcept {
        if (isClipStateBitSet(_kClipIsPlayingBit) && !isClipStateBitSet(_kClipIsMarkedForRemovalBit)) {
            setClipStateBit(_kClipIsPausedBit);
        }
    }

    //----------------------------------------------------------------------------
    void AnimationClip::crossFade(AnimationClip* clip, unsigned long duration) noexcept {
        assert(clip);

        // Check if the given clip is fading into this clip.
        // We should reset the clip from fading out, and this one from fading in
        // in order to start the crossfade back the other way.
        if (clip->isClipStateBitSet(_kClipIsFadingOutBit) && clip->_crossFadeToClip.get() == this) {
            clip->resetClipStateBit(_kClipIsFadingOutBit);
            clip->_crossFadeToClip->resetClipStateBit(_kClipIsFadingInBit);
            clip->_crossFadeToClip.reset();
        }

        // If I already have a clip I'm fading to and it's not the same as the given clip release it.
        // Assign the new clip and increase it's ref count.
        if (_crossFadeToClip) {
            _crossFadeToClip.reset();
        }

        // Set and initialize the crossfade clip
        _crossFadeToClip = clip->shared_from_this();
        _crossFadeToClip->setClipStateBit(_kClipIsFadingInBit);
        _crossFadeToClip->_blendWeight = 0.0f;

        // Set and initialize this clip to fade out
        setClipStateBit(_kClipIsFadingOutStartedBit);
        setClipStateBit(_kClipIsFadingOutBit);
        _crossFadeOutElapsed = 0.0f;
        _crossFadeOutDuration = duration;

        // If this clip is currently not playing, we should start playing it.
        if (!isClipStateBitSet(_kClipIsPlayingBit))
            play();

        // Start playing the cross fade clip.
        _crossFadeToClip->play();
    }

    //----------------------------------------------------------------------------
    bool AnimationClip::update(float elapsedTime) noexcept {
        if (isClipStateBitSet(_kClipIsPausedBit)) {
            return false;
        }

        if (isClipStateBitSet(_kClipIsMarkedForRemovalBit)) {
            // If the marked for removal bit is set, it means stop() was called on the AnimationClip at
            // some point after the last update call. Reset the flag, and return true so the
            // AnimationClip is removed from the running clips on the AnimationController.
            finish();
            return true;
        }

        if (!isClipStateBitSet(_kClipIsStartedBit)) {
            // Clip is just starting
            begin();
        } else {
            // Clip was already running
            _elapsedTime += elapsedTime * _speed;

            if (_repeatCount == kRepeatIndefinite && _elapsedTime <= 0) {
                // Elapsed time is moving backwards, so wrap it back around the end when it falls below zero
                _elapsedTime = _activeDuration + _elapsedTime;

                // TODO: account for _loopBlendTime
            }
        }

        // Current time within a loop of the clip
        float currentTime = 0.0f;

        // Check to see if clip is complete.
        if (_repeatCount != kRepeatIndefinite &&
            ((_speed >= 0.0f && _elapsedTime >= _activeDuration) || (_speed <= 0.0f && _elapsedTime <= 0.0f))) {
            // We finished our active duration (including repeats), so clamp to our end value.
            resetClipStateBit(_kClipIsStartedBit);

            // Ensure we end off at the endpoints of our clip (-speed==0, +speed==_duration)
            currentTime = _speed < 0.0f ? 0.0f : _duration;
        } else {
            // If _duration == 0, we have a "pose". Just set currentTime to 0.
            if (_duration == 0) {
                currentTime = 0.0f;
            } else {
                // Animation is running normally.
                currentTime = fmodf(_elapsedTime, _duration + _loopBlendTime);
            }
        }

        sendTimedEvents();

        // A listener, just now or when the clip began, may have released the animation.
        if (!_animation)
            return true;

        // Add back in start time, and divide by the total animation's duration to get the actual percentage complete

        // Compute percentage complete for the current loop (prevent a divide by zero if _duration==0).
        // Note that we don't use (currentTime/(_duration+_loopBlendTime)). That's because we want a
        // % value that is outside the 0-1 range for loop smoothing/blending purposes.
        float percentComplete = _duration == 0 ? 1 : currentTime / (float)_duration;

        if (_loopBlendTime == 0.0f)
            percentComplete = std::clamp(percentComplete, 0.0f, 1.0f);

        // If we're cross fading, compute blend weights
        if (isClipStateBitSet(_kClipIsFadingOutBit)) {
            assert(_crossFadeToClip);
            assert(_crossFadeOutDuration > 0);

            if (isClipStateBitSet(_kClipIsFadingOutStartedBit))  // Calculate elapsed time since the fade out begin.
            {
                assert(_crossFadeToClip);
                _crossFadeOutElapsed =
                    static_cast<float>(Game::getGameTime() - _crossFadeToClip->_timeStarted) * std::fabs(_speed);
                resetClipStateBit(_kClipIsFadingOutStartedBit);
            } else {
                // continue tracking elapsed time.
                _crossFadeOutElapsed += elapsedTime * fabs(_speed);
            }

            if (_crossFadeOutElapsed < _crossFadeOutDuration) {
                // Calculate this clip's blend weight.
                float tempBlendWeight =
                    ((float)_crossFadeOutDuration - _crossFadeOutElapsed) / (float)_crossFadeOutDuration;

                // If this clip is fading in, adjust the crossfade clip's weight to be a percentage of your current
                // blend weight
                if (isClipStateBitSet(_kClipIsFadingInBit)) {
                    _crossFadeToClip->_blendWeight = (1.0f - tempBlendWeight) * _blendWeight;
                    _blendWeight -= _crossFadeToClip->_blendWeight;
                } else {
                    // Just set the blend weight.
                    _crossFadeToClip->_blendWeight = (1.0f - tempBlendWeight);
                    _blendWeight = tempBlendWeight;
                }
            } else {
                // Fade is done.
                _crossFadeToClip->_blendWeight = 1.0f;
                _blendWeight = 0.0f;
                resetClipStateBit(_kClipIsStartedBit);
                resetClipStateBit(_kClipIsFadingOutBit);
                _crossFadeToClip->resetClipStateBit(_kClipIsFadingInBit);
                _crossFadeToClip.reset();
            }
        }

        // Evaluate this clip.
        Animation::Channel* channel = nullptr;
        AnimationValue* value = nullptr;
        AnimationTarget* target = nullptr;
        size_t channelCount = _animation->_channels.size();
        float percentageStart = (float)_startTime / (float)_animation->_duration;
        float percentageEnd = (float)_endTime / (float)_animation->_duration;
        float percentageBlend = (float)_loopBlendTime / (float)_animation->_duration;
        for (size_t i = 0; i < channelCount; i++) {
            channel = _animation->_channels[i].get();
            assert(channel);
            target = channel->_target;
            assert(target);
            value = _values[i].get();
            assert(value);

            // Evaluate the point on Curve
            assert(channel->getCurve());
            channel->getCurve()->evaluate(percentComplete, percentageStart, percentageEnd, percentageBlend,
                                          value->_value.get());

            // Set the animation value on the target property.
            target->setAnimationPropertyValue(channel->_propertyId, *value, _blendWeight);
        }

        // When ended. Probably should move to it's own method so we can call it when the clip is ended early.
        if (isClipStateBitSet(_kClipIsMarkedForRemovalBit) || !isClipStateBitSet(_kClipIsStartedBit)) {
            finish();
            return true;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    void AnimationClip::begin() noexcept {
        // Keep a shared_ptr to prevent destruction during callbacks
        auto self = shared_from_this();

        // Initialize animation to play. No timed event has been sent yet: playing forward, one at 0
        // is sent; playing backward, one at the end.
        setClipStateBit(_kClipIsStartedBit);
        if (_speed >= 0) {
            _elapsedTime = static_cast<float>(Game::getGameTime() - _timeStarted) * _speed;
            _timedEventsSentTo = -1.0f;
        } else {
            _elapsedTime =
                static_cast<float>(_activeDuration) + static_cast<float>(Game::getGameTime() - _timeStarted) * _speed;
            _timedEventsSentTo = static_cast<float>(_activeDuration) + 1.0f;
        }

        onBegin.emit(this);
    }

    //----------------------------------------------------------------------------
    void AnimationClip::finish() noexcept {
        // Keep a shared_ptr to prevent destruction during callbacks
        auto self = shared_from_this();

        _blendWeight = 1.0f;
        resetClipStateBit(_kClipAllBits);

        onEnd.emit(this);
    }

    //----------------------------------------------------------------------------
    void AnimationClip::sendTimedEvents() noexcept {
        // The events are in time order; send those between where the last update stopped and now.
        using Visit = ClipSignal::Visit;
        const float from = _timedEventsSentTo;
        const float to = _elapsedTime;
        _timedEventsSentTo = to;
        if (_speed >= 0.0f) {
            _timedEvents.emitIf(
                [from, to](std::uint64_t time) noexcept {
                    const auto eventTime = static_cast<float>(time);
                    return eventTime <= from ? Visit::Skip : eventTime <= to ? Visit::Call : Visit::Stop;
                },
                false, false, this);
        } else {
            _timedEvents.emitIf(
                [from, to](std::uint64_t time) noexcept {
                    const auto eventTime = static_cast<float>(time);
                    return eventTime >= from ? Visit::Skip : eventTime >= to ? Visit::Call : Visit::Stop;
                },
                true, false, this);
        }
    }

    //----------------------------------------------------------------------------
    AnimationClipPtr AnimationClip::clone(Animation* animation) const noexcept {
        // Don't clone the elapsed time, listeners or crossfade information.
        auto newClip = AnimationClip::create(getId(), animation, getStartTime(), getEndTime());
        newClip->setSpeed(getSpeed());
        newClip->setRepeatCount(getRepeatCount());
        newClip->setBlendWeight(getBlendWeight());

        size_t size = _values.size();
        newClip->_values.resize(size);
        for (size_t i = 0; i < size; ++i) {
            newClip->_values[i] =
                std::make_unique<AnimationValue>(Core::FactoryKey<AnimationValue, AnimationClip>{}, *_values[i]);
        }
        return newClip;
    }

}  // namespace OnePlay::Animations

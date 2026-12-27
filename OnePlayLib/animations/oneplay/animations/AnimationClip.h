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
#include <oneplay/animations/Animation.h>
#include <oneplay/core/AnimationValue.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Signal.h>
#include <oneplay/math/Curve.h>

#include <memory>
#include <vector>

namespace OnePlay::Animations {

    class Animation;
    class AnimationClip;

    /** Shared pointer type for AnimationClip. */
    using AnimationClipPtr = std::shared_ptr<AnimationClip>;

    /**
     * Defines the runtime session of an Animation to be played.
     */
    class AnimationClip : public std::enable_shared_from_this<AnimationClip> {
        friend class AnimationController;
        friend class Animation;

    public:
        /**
         * Defines a constant for indefinitely repeating an AnimationClip.
         */
        static constexpr unsigned int kRepeatIndefinite = 0;

        /**
         * Creates an AnimationClip.
         *
         * @param id The ID of the clip.
         * @param animation The animation this clip belongs to.
         * @param startTime The start time in milliseconds.
         * @param endTime The end time in milliseconds.
         * @return The newly created AnimationClip.
         */
        [[nodiscard]] static AnimationClipPtr create(const std::string& id, Animation* animation,
                                                     unsigned long startTime, unsigned long endTime) noexcept;

        /**
         * Constructor.
         *
         * @param key Only AnimationClip's own factories can make it.
         */
        AnimationClip(Core::FactoryKey<AnimationClip> key, const std::string& id, Animation* animation,
                      unsigned long startTime, unsigned long endTime) noexcept;

        /**
         * Destructor.
         */
        ~AnimationClip() = default;

        /** The type of a clip's signals: each passes the clip. */
        using ClipSignal = Core::Signal<AnimationClip, AnimationClip*>;

        /** Sent when the clip begins to play. */
        ClipSignal onBegin;

        /** Sent when the clip ends: it played to its end, or was stopped. */
        ClipSignal onEnd;

        /**
         * Gets the AnimationClip's ID.
         *
         * @return The AnimationClip's ID.
         */
        const std::string& getId() const noexcept {
            return _id;
        };

        /**
         * Gets the Animation that this AnimationClip was created from.
         *
         * @return The Animation that this clip was created from; nullptr once it was released.
         */
        Animation* getAnimation() const noexcept {
            return _animation;
        }

        /**
         * Gets the AnimationClip's start time.
         *
         * @return The time (in milliseconds) that the AnimationClip starts playing from.
         */
        unsigned long getStartTime() const noexcept {
            return _startTime;
        }

        /**
         * Gets the AnimationClip's end time.
         *
         * @return The time (in milliseconds) that the AnimationClip will end.
         */
        unsigned long getEndTime() const noexcept {
            return _endTime;
        }

        /**
         * Gets the AnimationClip's elapsed time.
         *
         * @return The elapsed time of the AnimationClip (in milliseconds).
         */
        float getElapsedTime() const noexcept {
            return _elapsedTime;
        }

        /**
         * Sets the AnimationClip's repeat count. Overrides repeat duration.
         *
         * Use kRepeatIndefinite to play the AnimationClip indefinitely.
         *
         * @param repeatCount The repeat count to set on the AnimationClip.
         */
        void setRepeatCount(float repeatCount) noexcept;

        /**
         * Gets the AnimationClip's repeat count.
         *
         * @return The repeat count that is set on the AnimationClip.
         */
        float getRepeatCount() const noexcept {
            return _repeatCount;
        }

        /**
         * Sets the AnimationClip's active duration. Overrides repeat count.
         *
         * Use kRepeatIndefinite to play the AnimationClip indefinitely.
         *
         * @param duration The active duration that is set on the AnimationClip, in milliseconds.
         */
        void setActiveDuration(unsigned long duration) noexcept;

        /**
         * Gets the AnimationClip's active duration.
         *
         * @return the AnimationClip's active duration.
         */
        unsigned long getActiveDuration() const noexcept;

        /**
         * Gets the AnimationClip's duration.
         *
         * @return the AnimationClip's duration, in milliseconds.
         */
        unsigned long getDuration() const noexcept {
            return _duration;
        }

        /**
         * Set the AnimationClip's running speed.
         *
         * @param speed The clips running speed.
         */
        void setSpeed(float speed) noexcept {
            _speed = speed;
        }

        /**
         * Gets the AninimationClip's running speed.
         *
         * @return The AninimationClip's running speed.
         */
        float getSpeed() const noexcept {
            return _speed;
        }

        /**
         * Sets the blend weight of the AnimationClip.
         *
         * @param blendWeight The blend weight to apply to the clip.
         */
        void setBlendWeight(float blendWeight) noexcept {
            _blendWeight = blendWeight;
        }

        /**
         * Gets the blend weight of the AnimationClip.
         *
         * @return The blendweight of the AnimationClip.
         */
        float getBlendWeight() const noexcept {
            return _blendWeight;
        }

        /**
         * Sets the time (in milliseconds) to append to the clip's active duration
         * to use for blending the end points of the clip when looping.
         *
         * @param loopBlendTime Time spent blending end points of clip when looping.
         */
        void setLoopBlendTime(float loopBlendTime) noexcept;

        /**
         * Returns the amount of time (in milliseconds) spent blending the clip's
         * end points when looping.
         *
         * @return Time spent blending end points of the clip when looping.
         */
        float getLoopBlendTime() const noexcept {
            return _loopBlendTime;
        }

        /**
         * Checks if the AnimationClip is playing.
         *
         * @return true if the AnimationClip is playing; false if the AnimationClip is not playing.
         */
        [[nodiscard]] bool isPlaying() const noexcept;

        /**
         * Plays the AnimationClip.
         */
        void play() noexcept;

        /**
         * Stops the AnimationClip.
         */
        void stop() noexcept;

        /**
         * Pauses the AnimationClip.
         */
        void pause() noexcept;

        /**
         * Fades this clip out, and the specified clip in over the given duration.
         *
         * @param clip The clip to fade into.
         * @param duration The duration of the fade.
         */
        void crossFade(AnimationClip* clip, unsigned long duration) noexcept;

        /**
         * Calls a member function of an object when playback reaches a time, for as long as the
         * returned connection lives. Events at the same time are called in the order they were
         * connected; playing backward, in the reverse order. Each is called once per play.
         *
         *     _kickLanded = kickClip->connectAt<&Game::kickLanded>(416, *this);  // void kickLanded(AnimationClip*)
         *
         * @tparam Method The member function, which takes the clip.
         * @param eventTime The time, from 0 to the clip's duration, in milliseconds.
         * @param object The object to call the function on.
         * @return The connection.
         */
        template <auto Method, typename T>
        [[nodiscard]] Core::ScopedConnection connectAt(unsigned long eventTime, T& object) noexcept {
            assert(eventTime < _activeDuration);
            return _timedEvents.connectSorted(eventTime, ClipSignal::delegate<Method>(object));
        }

        /**
         * Calls a function without captures, with an object and the clip, when playback reaches a
         * time, for as long as the returned connection lives. See the other connectAt.
         *
         * @param eventTime The time, from 0 to the clip's duration, in milliseconds.
         * @param object The object to pass to the function.
         * @param function A lambda without captures, taking the object and the clip.
         * @return The connection.
         */
        template <typename T, typename F>
        [[nodiscard]] Core::ScopedConnection connectAt(unsigned long eventTime, T& object, F function) noexcept {
            assert(eventTime < _activeDuration);
            return _timedEvents.connectSorted(eventTime, ClipSignal::delegate(object, function));
        }

    private:
        static constexpr unsigned char _kClipIsPlayingBit =
            0x01;  // Bit representing whether AnimationClip is a running clip in AnimationController
        static constexpr unsigned char _kClipIsStartedBit =
            0x02;  // Bit representing whether the AnimationClip has actually been started (ie: received first call to
                   // update())
        static constexpr unsigned char _kClipIsFadingOutStartedBit =
            0x04;                                                    // Bit representing that a cross fade has started.
        static constexpr unsigned char _kClipIsFadingOutBit = 0x08;  // Bit representing whether the clip is fading out.
        static constexpr unsigned char _kClipIsFadingInBit = 0x10;   // Bit representing whether the clip is fading out.
        static constexpr unsigned char _kClipIsMarkedForRemovalBit =
            0x20;  // Bit representing whether the clip has ended and should be removed from the AnimationController.
        static constexpr unsigned char _kClipIsRestartedBit =
            0x40;  // Bit representing if the clip should be restarted by the AnimationController.
        static constexpr unsigned char _kClipIsPausedBit = 0x80;  // Bit representing if the clip is currently paused.
        static constexpr unsigned char _kClipAllBits = 0xFF;      // Bit mask for all the state bits.

        /**
         * Constructor.
         */
        AnimationClip(const AnimationClip& copy) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        AnimationClip& operator=(const AnimationClip&) = delete;

        /**
         * Updates the animation with the elapsed time.
         */
        [[nodiscard]] bool update(float elapsedTime) noexcept;

        /**
         * Starts the clip, and sends onBegin.
         */
        void begin() noexcept;

        /**
         * Finishes the clip, and sends onEnd.
         */
        void finish() noexcept;

        /** Sends the timed events that playback reached since the last update. */
        void sendTimedEvents() noexcept;

        /**
         * Determines whether the given bit is set in the AnimationClip's state.
         */
        [[nodiscard]] bool isClipStateBitSet(unsigned char bit) const noexcept {
            return (_stateBits & bit) == bit;
        }

        /**
         * Sets the given bit in the AnimationClip's state.
         */
        void setClipStateBit(unsigned char bit) noexcept {
            _stateBits |= bit;
        }

        /**
         * Resets the given bit in the AnimationClip's state.
         */
        void resetClipStateBit(unsigned char bit) noexcept {
            _stateBits &= ~bit;
        }

        /**
         * Clones the animation clip.
         *
         * @param animation The animation that the new clip belongs to.
         *
         * @return The newly created animation clip.
         */
        [[nodiscard]] AnimationClipPtr clone(Animation* animation) const noexcept;

        std::string _id{};               // AnimationClip ID.
        Animation* _animation{nullptr};  // The Animation this clip is created from; ~Animation resets it.
        unsigned long _startTime{0};     // Start time of the clip.
        unsigned long _endTime{0};       // End time of the clip.
        unsigned long _duration{0};      // The total duration.
        unsigned char _stateBits{0x00};  // Bit flag used to keep track of the clip's current state.
        float _repeatCount{1.0f};        // The clip's repeat count.
        unsigned int _loopBlendTime{
            0};  // Time spent blending the last frame of animation with the first frame, when looping.
        unsigned long _activeDuration{0};  // The active duration of the clip.
        float _speed{1.0f};        // The speed that the clip is playing. Default is 1.0. Negative goes in reverse.
        double _timeStarted{0.0};  // The game time when this clip was actually started.
        float _elapsedTime{0.0f};  // Time elapsed while the clip is running.
        AnimationClipPtr _crossFadeToClip;       // The clip to cross fade to.
        float _crossFadeOutElapsed{0.0f};        // The amount of time that has elapsed for the crossfade.
        unsigned long _crossFadeOutDuration{0};  // The duration of the cross fade.
        float _blendWeight{1.0f};                // The clip's blendweight.
        std::vector<std::unique_ptr<AnimationValue>> _values{};  // AnimationValue holder.
        ClipSignal _timedEvents;  // Each connection's tag is its time; they are kept in time order.
        /**
         * The elapsed time up to which the timed events were sent: past it playing forward, before
         * it playing backward. An event connected for an earlier time is sent from the next play.
         */
        float _timedEventsSentTo{0.0f};
    };

}  // namespace OnePlay::Animations

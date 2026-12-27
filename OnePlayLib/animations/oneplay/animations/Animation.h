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
#include <oneplay/core/AnimationTarget.h>
#include <oneplay/core/AnimationValue.h>
#include <oneplay/core/Factory.h>
#include <oneplay/math/Curve.h>
#include <oneplay/scenes/Properties.h>

#include <memory>
#include <span>

namespace OnePlay::Scenes {
    class Bundle;
}  // namespace OnePlay::Scenes

namespace OnePlay::Animations {

    // The animation module animates the core's animation targets.
    using Core::AnimationTarget;
    using Core::AnimationValue;

    class AnimationController;
    class AnimationClip;
    class Animation;
    class AnimationChannel;

    /** Shared pointer type for AnimationClip. */
    using AnimationClipPtr = std::shared_ptr<AnimationClip>;

    /** Shared pointer type for Animation. */
    using AnimationPtr = std::shared_ptr<Animation>;

    /** Weak pointer type for Animation. */
    using AnimationWeakPtr = std::weak_ptr<Animation>;

    /**
     * Defines a channel which holds the target, target property, curve values, and duration.
     *
     * An animation can have 1 or more channels. All typical simple property animations
     * will have 1 channel. Skeletal animation will have 1 channel per joint to be animated.
     */
    class AnimationChannel {
        friend class AnimationClip;
        friend class Animation;
        friend class Core::AnimationTarget;

    public:
        /**
         * Creates a channel and adds it to its target.
         *
         * @param key Only Animation can make it.
         * @param animation The animation the channel belongs to.
         * @param target The animated object.
         * @param propertyId The animated property.
         * @param curve The key values.
         * @param duration The channel's duration, in milliseconds.
         */
        AnimationChannel(Core::FactoryKey<AnimationChannel, Animation> key, const AnimationPtr& animation,
                         AnimationTarget* target, int propertyId, std::shared_ptr<Math::Curve> curve,
                         unsigned long duration) noexcept;

        /**
         * Copies a channel into another animation and target, and adds it to that target.
         *
         * @param key Only Animation can make it.
         * @param copy The channel to copy.
         * @param animation The animation the copy belongs to.
         * @param target The object the copy animates.
         */
        AnimationChannel(Core::FactoryKey<AnimationChannel, Animation> key, const AnimationChannel& copy,
                         const AnimationPtr& animation, AnimationTarget* target) noexcept;

        /**
         * Destroys the channel and releases its curve.
         */
        ~AnimationChannel();

    private:
        AnimationChannel(const AnimationChannel&) noexcept;  // Hidden copy constructor.
        AnimationChannel& operator=(const AnimationChannel&) = delete;

        [[nodiscard]] Math::Curve* getCurve() const noexcept {
            return _curve.get();
        }

        /**
         * Gets the animation that owns this channel.
         * @return Shared pointer to Animation, or nullptr if animation was destroyed.
         */
        [[nodiscard]] AnimationPtr getAnimation() const noexcept {
            return _animation.lock();
        }

        AnimationWeakPtr _animation;          // Weak reference to the animation this channel belongs to.
        AnimationTarget* _target;             // The target of this channel.
        int _propertyId;                      // The target property this channel targets.
        std::shared_ptr<Math::Curve> _curve;  // The curve used to represent the animation data.
        unsigned long _duration;              // The length of the animation (in milliseconds).
    };

    /**
     * Defines a generic property animation.
     *
     * To run an animation you must play an AnimationClip.
     * Every Animation has the default clip which will run from begin-end time.
     * You can create additional clips to run only parts of an animation and control
     * various runtime characteristics, such as repeat count, etc.
     *
     * @note Animation uses std::shared_ptr for lifetime management. Use AnimationPtr
     * (std::shared_ptr<Animation>) for ownership and raw pointers for non-owning references.
     */
    class Animation : public std::enable_shared_from_this<Animation> {
        friend class AnimationClip;
        friend class Core::AnimationTarget;
        friend class Scenes::Bundle;

    public:
        /**
         * Creates a new Animation with the specified ID.
         *
         * @param id The ID for the animation.
         * @return A shared pointer to the new Animation.
         */
        [[nodiscard]] static AnimationPtr create(const std::string& id) noexcept;

        /**
         * Destructor.
         */
        ~Animation();

        /**
         * Gets the Animation's ID.
         *
         * @return The Animation's ID.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Gets the Animation's duration.
         *
         * @return The Animation's duration (in milliseconds).
         */
        unsigned long getDuration() const noexcept {
            return _duration;
        }

        /**
         * Creates an AnimationClip from the Properties object defined at the specified URL,
         * where the URL is of the format "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>"
         * (and "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param url The URL pointing to the Properties object containing the clip definitions.
         */
        void createClips(const std::string& url) noexcept;

        /**
         * Creates an AnimationClip from the Animation.
         *
         * @param id The ID to the give the AnimationClip.
         * @param begin The begin time (in milliseconds) or keyframe(for keyframe animations).
         * @param end The end time (in milliseconds) or keyframe (for keyframe animations).
         *
         * @return The newly created AnimationClip; nullptr if an AnimationClip already exists with the same ID.
         */
        AnimationClip* createClip(const std::string& id, unsigned long begin, unsigned long end) noexcept;

        /**
         * Finds the AnimationClip with the specified name. If nullptr, gets the default clip.
         *
         * @param clipId The ID of the AnimationClip to get.
         *
         * @return The AnimationClip with the specified ID; nullptr if an AnimationClip with the given
         * ID is not found.
         */
        [[nodiscard]] AnimationClip* getClip(std::string_view clipId = {}) noexcept;

        /**
         * Returns the number of animation clips in this animation.
         */
        size_t getClipCount() const noexcept {
            return _clipsMap.size();
        }

        /**
         * Plays the AnimationClip with the specified name.
         *
         * @param clipId The ID of the AnimationClip to play. If nullptr, plays the default clip.
         */
        void play(std::string_view clipId = {}) noexcept;

        /**
         * Stops the AnimationClip with the specified name.
         *
         * @param clipId The ID of the AnimationClip to stop. If nullptr, stops the default clip.
         */
        void stop(std::string_view clipId = {}) noexcept;

        /**
         * Pauses the AnimationClip with the specified name.
         *
         * @param clipId The ID of the AnimationClip to pause. If nullptr, pauses the default clip.
         */
        void pause(std::string_view clipId = {}) noexcept;

        /**
         * Returns true if this animation targets the given AnimationTarget.
         */
        [[nodiscard]] bool targets(AnimationTarget* target) const noexcept;

    private:
        /** A channel of this animation. */
        using Channel = AnimationChannel;

        /** Unique pointer type for Channel. */
        using ChannelPtr = std::unique_ptr<AnimationChannel>;

        /**
         * Hidden copy constructor.
         */
        Animation(const Animation& copy) noexcept;

        /**
         * Constructor.
         */
        explicit Animation(const std::string& id) noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Animation& operator=(const Animation&) = delete;

        /**
         * Creates the default clip.
         */
        void createDefaultClip() noexcept;

        /**
         * Creates AnimationClip's for this Animation from the specified Property object.
         */
        void createClips(Scenes::Properties* animationProperties, unsigned int frameCount) noexcept;

        /**
         * Adds a clip to this Animation.
         */
        void addClip(const AnimationClipPtr& clip) noexcept;

        /**
         * Finds the clip with the given ID.
         */
        [[nodiscard]] AnimationClip* findClip(std::string_view id) const noexcept;

        /**
         * Creates a channel within this animation.
         */
        Channel* createChannel(AnimationTarget* target, int propertyId, std::span<const unsigned int> keyTimes,
                               std::span<const float> keyValues, Math::Curve::InterpolationType type) noexcept;

        /**
         * Creates a channel within this animation.
         */
        Channel* createChannel(AnimationTarget* target, int propertyId, std::span<const unsigned int> keyTimes,
                               std::span<const float> keyValues, std::span<const float> keyInValue,
                               std::span<const float> keyOutValue, Math::Curve::InterpolationType type) noexcept;

        /**
         * Adds a channel to the animation.
         */
        void addChannel(ChannelPtr channel) noexcept;

        /**
         * Adds a copy of a channel, which animates the given target, to this animation.
         */
        void addChannelCopy(const Channel& channel, AnimationTarget* target) noexcept;

        /**
         * Removes a channel from the animation.
         */
        void removeChannel(Channel* channel) noexcept;

        /**
         * Sets the rotation offset in a Curve representing a Transform's animation data.
         */
        void setTransformRotationOffset(Math::Curve* curve, unsigned int propertyId) noexcept;

        /**
         * Clones this animation.
         *
         * @param channel The channel to clone and add to the animation.
         * @param target The target of the animation.
         *
         * @return The newly created animation.
         */
        [[nodiscard]] AnimationPtr clone(Channel* channel, AnimationTarget* target) noexcept;

        /**
         * Private struct for passkey idiom to allow std::make_shared to access private constructor.
         */
        struct PrivateKey {
            explicit PrivateKey() = default;
        };

    public:
        /**
         * Constructor (public for make_shared, but requires PrivateKey).
         * Use Animation::create() instead.
         */
        Animation(PrivateKey, const std::string& id) noexcept;

    private:
        AnimationController* _controller{nullptr};  // The AnimationController that this Animation will run on.
        std::string _id;                            // The Animation's ID.
        unsigned long _duration{0L};                // the length of the animation (in milliseconds).
        std::vector<ChannelPtr> _channels;          // The channels within this Animation.
        AnimationClipPtr _defaultClip;              // The Animation's default clip.
        std::unordered_map<std::string, AnimationClipPtr, Utils::StringHash, std::equal_to<>>
            _clipsMap;  // All the clips created from this Animation.
    };

}  // namespace OnePlay::Animations

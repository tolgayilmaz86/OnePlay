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
#include <oneplay/math/Curve.h>
#include <oneplay/utils/StringUtil.h>

#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace OnePlay::Scenes {
    class NodeCloneContext;
    class Properties;
}  // namespace OnePlay::Scenes

namespace OnePlay::Animations {
    class Animation;
    class AnimationChannel;
    class AnimationClip;
    using AnimationPtr = std::shared_ptr<Animation>;
}  // namespace OnePlay::Animations

namespace OnePlay::Core {

    class AnimationValue;

    /**
     * Defines an interface allowing animation to target
     * an object for changing its animation properties.
     */
    class AnimationTarget {
        friend class Animations::Animation;
        friend class Animations::AnimationClip;
        friend class Animations::AnimationChannel;

    public:
        /**
         * Creates an animation on this target from a set of key value and key time pairs.
         * Cannot use Curve::BEZIER or CURVE::HERMITE as the interpolation type since they require
         * tangents/control points.
         *
         * @param id The ID of the animation.
         * @param propertyId The property on this target to animate.
         * @param keyTimes One key time per keyframe (in milliseconds); must not be empty.
         * @param keyValues The key values: keyTimes.size() times the property's component count.
         * @param type The curve interpolation type.
         *
         * @return The newly created animation.
         */
        Animations::AnimationPtr createAnimation(const std::string& id, int propertyId,
                                                 std::span<const unsigned int> keyTimes,
                                                 std::span<const float> keyValues,
                                                 Math::Curve::InterpolationType type) noexcept;

        /**
         * Creates an animation on this target from a set of key value and key time pairs.
         *
         * @param id The ID of the animation.
         * @param propertyId The property on this target to animate.
         * @param keyTimes One key time per keyframe (in milliseconds); must not be empty.
         * @param keyValues The key values: keyTimes.size() times the property's component count.
         * @param keyInValue The key in values; the same size as keyValues.
         * @param keyOutValue The key out values; the same size as keyValues.
         * @param type The curve interpolation type.
         *
         * @return The newly created animation.
         */
        Animations::AnimationPtr createAnimation(const std::string& id, int propertyId,
                                                 std::span<const unsigned int> keyTimes,
                                                 std::span<const float> keyValues, std::span<const float> keyInValue,
                                                 std::span<const float> keyOutValue,
                                                 Math::Curve::InterpolationType type) noexcept;

        /**
         * Creates an animation on this target using the data from the Properties object defined at the
         * specified URL, where the URL is of the format
         * "<file-path>.<extension>#<namespace-id>/<namespace-id>/.../<namespace-id>" (and
         * "#<namespace-id>/<namespace-id>/.../<namespace-id>" is optional).
         *
         * @param id The ID of the animation.
         * @param url The URL pointing to the Properties object defining the animation data.
         *
         * @return The newly created animation.
         */
        Animations::AnimationPtr createAnimation(const std::string& id, const std::string& url) noexcept;

        /**
         * Creates an animation on this target using the data from the given properties object.
         *
         * @param id The ID of the animation.
         * @param animationProperties The properties object defining the animation data.
         *
         * @return The newly created animation.
         */
        Animations::AnimationPtr createAnimation(const std::string& id,
                                                 Scenes::Properties* animationProperties) noexcept;

        /**
         * Creates a simple two keyframe from-to animation.
         * Cannot use Curve::BEZIER or CURVE::HERMITE as the interpolation type since they require
         * tangents/control points.
         *
         * @param id The ID of the animation.
         * @param propertyId The property on this target to animate.
         * @param from The values to animate from; one per property component.
         * @param to The values to animate to; one per property component.
         * @param type The curve interpolation type.
         * @param duration The duration of the animation (in milliseconds).
         *
         * @return The newly created animation.
         */
        [[nodiscard]] Animations::AnimationPtr createAnimationFromTo(const std::string& id, int propertyId,
                                                                     std::span<const float> from,
                                                                     std::span<const float> to,
                                                                     Math::Curve::InterpolationType type,
                                                                     unsigned long duration) noexcept;

        /**
         * Creates a simple two keyframe from-by animation.
         * Cannot use Curve::BEZIER or CURVE::HERMITE as the interpolation type since they require
         * tangents/control points.
         *
         * @param id The ID of the animation.
         * @param propertyId The property on this target to animate.
         * @param from The values to animate from; one per property component.
         * @param by The values to animate by; one per property component.
         * @param type The curve interpolation type.
         * @param duration The duration of the animation (in milliseconds).
         *
         * @return The newly created animation.
         */
        [[nodiscard]] Animations::AnimationPtr createAnimationFromBy(const std::string& id, int propertyId,
                                                                     std::span<const float> from,
                                                                     std::span<const float> by,
                                                                     Math::Curve::InterpolationType type,
                                                                     unsigned long duration) noexcept;

        /**
         * Destroys the animation with the specified ID. Destroys the first animation if ID is nullptr.
         *
         * @param id The ID of the animation to destroy.
         */
        void destroyAnimation(const std::string& id = kEmptyString) noexcept;

        /**
         * Abstract method to return the property component count of the given property ID on the AnimationTarget.
         *
         * @param propertyId The ID of the property on the AnimationTarget to obtain the component count for.
         *
         * @return The property component count of the given property.
         */
        [[nodiscard]] virtual unsigned int getAnimationPropertyComponentCount(int propertyId) const noexcept = 0;

        /**
         * Abstract method for getting the animation property value for the given property ID on the AnimationTarget.
         *
         * @param propertyId The ID of the property on the AnimationTarget to get the animation property value for.
         * @param value The container to get the animation property value in.
         */
        virtual void getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept = 0;

        /**
         * Abstract method for setting the animation property value for the given property ID on the AnimationTarget.
         *
         * @param propertyId The ID of the property on the AnimationTarget to set the animation property value on.
         * @param value The container to set the animation property value in.
         * @param blendWeight The blend weight.
         */
        virtual void setAnimationPropertyValue(int propertyId, AnimationValue& value,
                                               float blendWeight = 1.0f) noexcept = 0;

        /**
         * Gets the animation with the specified ID. If the ID is nullptr, this function will return the
         * first animation it finds.
         *
         * @param id The name of the animation to get.
         * @return Raw pointer to Animation (non-owning). Returns nullptr if not found.
         */
        [[nodiscard]] Animations::Animation* getAnimation(std::string_view id = {}) const noexcept;

        /**
         * Adds a channel for this target to an animation that another target's channel created,
         * as a .gpb file's multi-target animations do. Does nothing without the animations module.
         */
        void addToAnimation(Animations::Animation& animation, int propertyId, std::span<const unsigned int> keyTimes,
                            std::span<const float> keyValues, Math::Curve::InterpolationType type) noexcept;

        /**
         * The animations module's implementation of the functions above that create, find and
         * destroy animations. The core only forwards to it, so without the module (ONEPLAY_ANIMATION
         * off) these functions create nothing and find nothing, and the core does not link any
         * animation code.
         */
        struct AnimationFunctions {
            Animations::AnimationPtr (*createAnimation)(AnimationTarget&, const std::string&, int,
                                                        std::span<const unsigned int>, std::span<const float>,
                                                        Math::Curve::InterpolationType) noexcept;
            Animations::AnimationPtr (*createAnimationWithTangents)(AnimationTarget&, const std::string&, int,
                                                                    std::span<const unsigned int>,
                                                                    std::span<const float>, std::span<const float>,
                                                                    std::span<const float>,
                                                                    Math::Curve::InterpolationType) noexcept;
            Animations::AnimationPtr (*createAnimationFromUrl)(AnimationTarget&, const std::string&,
                                                               const std::string&) noexcept;
            Animations::AnimationPtr (*createAnimationFromProperties)(AnimationTarget&, const std::string&,
                                                                      Scenes::Properties*) noexcept;
            Animations::AnimationPtr (*createAnimationFromTo)(AnimationTarget&, const std::string&, int,
                                                              std::span<const float>, std::span<const float>,
                                                              Math::Curve::InterpolationType, unsigned long) noexcept;
            Animations::AnimationPtr (*createAnimationFromBy)(AnimationTarget&, const std::string&, int,
                                                              std::span<const float>, std::span<const float>,
                                                              Math::Curve::InterpolationType, unsigned long) noexcept;
            void (*destroyAnimation)(AnimationTarget&, const std::string&) noexcept;
            Animations::Animation* (*getAnimation)(const AnimationTarget&, std::string_view) noexcept;
            void (*addToAnimation)(AnimationTarget&, Animations::Animation&, int, std::span<const unsigned int>,
                                   std::span<const float>, Math::Curve::InterpolationType) noexcept;
            void (*releaseChannels)(AnimationTarget&) noexcept;
            void (*cloneChannelsInto)(const AnimationTarget&, AnimationTarget&, Scenes::NodeCloneContext&) noexcept;
        };

        /** Installs the animations module's functions; the module's registerModule does. */
        static void setAnimationFunctions(const AnimationFunctions* functions) noexcept {
            _functions = functions;
        }

        /** Returns the animations module's functions. The animations module defines it. */
        [[nodiscard]] static const AnimationFunctions& animationsModuleFunctions() noexcept;

    protected:
        /**
         * The type of animation target.
         */
        enum class TargetType : std::uint8_t { SCALAR, TRANSFORM };
        using enum TargetType;

        /**
         * Constructor.
         */
        AnimationTarget() = default;

        /**
         * Destructor.
         */
        virtual ~AnimationTarget();

        /**
         * Gets the TargetType's property ID value for the specified property ID string.
         *
         * @param type The TargetType of the AnimationTarget.
         * @param propertyIdStr The property ID string.
         * @return The property ID value for the property ID string, or no value if the propertyIdStr
         * does not exist for the TargetType.
         */
        [[nodiscard]] virtual std::optional<int> getPropertyId(TargetType type,
                                                               std::string_view propertyIdStr) noexcept;

        /**
         * Adds the given animation channel to this animation target.
         *
         * @param channel The animation channel to add.
         */
        void addChannel(Animations::AnimationChannel* channel) noexcept;

        /**
         * Removes the given animation channel from this animation target.
         *
         * @param channel The animation channel to delete.
         */
        void removeChannel(Animations::AnimationChannel* channel) noexcept;

        /**
         * Gets the Animation::Channel that belongs to the Animation with the specified ID.
         *
         * @param id The ID of the Animation the Channel belongs to.
         */
        [[nodiscard]] Animations::AnimationChannel* getChannel(const std::string& id) const noexcept;

        /**
         * Copies data from this animation target into the given target for the purpose of cloning.
         *
         * @param target The target to copy into.
         * @param context The clone context.
         */
        void cloneInto(AnimationTarget* target, Scenes::NodeCloneContext& context) const noexcept;

        /**
         * The target's type.
         *
         * @see TargetType::SCALAR
         * @see TargetType::TRANSFORM
         */
        TargetType _targetType{SCALAR};

    private:
        /**
         * Constructor.
         */
        AnimationTarget(const AnimationTarget& copy) noexcept;

        // The animations module's implementations (see AnimationFunctions).
        Animations::AnimationPtr createAnimationImpl(const std::string& id, int propertyId,
                                                     std::span<const unsigned int> keyTimes,
                                                     std::span<const float> keyValues,
                                                     Math::Curve::InterpolationType type) noexcept;
        Animations::AnimationPtr createAnimationImpl(const std::string& id, int propertyId,
                                                     std::span<const unsigned int> keyTimes,
                                                     std::span<const float> keyValues,
                                                     std::span<const float> keyInValue,
                                                     std::span<const float> keyOutValue,
                                                     Math::Curve::InterpolationType type) noexcept;
        Animations::AnimationPtr createAnimationImpl(const std::string& id, const std::string& url) noexcept;
        Animations::AnimationPtr createAnimationImpl(const std::string& id,
                                                     Scenes::Properties* animationProperties) noexcept;
        Animations::AnimationPtr createAnimationFromToImpl(const std::string& id, int propertyId,
                                                           std::span<const float> from, std::span<const float> to,
                                                           Math::Curve::InterpolationType type,
                                                           unsigned long duration) noexcept;
        Animations::AnimationPtr createAnimationFromByImpl(const std::string& id, int propertyId,
                                                           std::span<const float> from, std::span<const float> by,
                                                           Math::Curve::InterpolationType type,
                                                           unsigned long duration) noexcept;
        void destroyAnimationImpl(const std::string& id) noexcept;
        [[nodiscard]] Animations::Animation* getAnimationImpl(std::string_view id) const noexcept;
        void releaseChannels() noexcept;
        void cloneChannelsInto(AnimationTarget* target, Scenes::NodeCloneContext& context) const noexcept;

        static inline const AnimationFunctions* _functions = nullptr;

        /**
         * Converts by-value animations to to-value animations.
         */
        void convertByValues(unsigned int propertyId, unsigned int componentCount, float* from, float* by) noexcept;

        /**
         * Converts a Quaternion by-value into a to-value.
         */
        void convertQuaternionByValues(float* from, float* by) noexcept;

        /**
         * Converts a Scale by-value into a to-value.
         */
        void convertScaleByValues(float* from, float* by, unsigned int componentCount) noexcept;

        /**
         * Converts a by-value into a to-value.
         */
        void convertByValues(float* from, float* by, unsigned int componentCount) noexcept;

        /**
         * Storage for animations owned by this target.
         * This ensures Animations::AnimationPtr lifetime is maintained while channels reference the animation.
         */
        std::unordered_map<std::string, Animations::AnimationPtr, Utils::StringHash, std::equal_to<>> _animations;

        std::unique_ptr<std::vector<Animations::AnimationChannel*>>
            _animationChannels;  // Collection of all animation channels that target the AnimationTarget
    };
}  // namespace OnePlay::Core

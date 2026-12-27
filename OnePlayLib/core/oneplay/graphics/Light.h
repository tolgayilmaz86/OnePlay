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
#include <oneplay/core/Factory.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/scenes/Properties.h>

#include <memory>
#include <variant>

namespace OnePlay::Scenes {
    class Node;
    class NodeCloneContext;
}  // namespace OnePlay::Scenes

namespace OnePlay::Graphics {

    class Light;

    /** Shared pointer type for Light. */
    using LightPtr = std::shared_ptr<Light>;

    /**
     * Defines a light.
     *
     * There are 3 types of lights that can be created
     * directional, point and spot lights.
     */
    class Light {
        friend class Scenes::Node;

    public:
        /**
         * Defines the supported light types.
         */
        enum class Type : std::uint8_t { DIRECTIONAL = 1, POINT = 2, SPOT = 3 };
        using enum Type;

        /**
         * Creates a directional light.
         *
         * @param color Color of the light.
         *
         * @return The new directional light.
         */
        [[nodiscard]] static LightPtr createDirectional(const Math::Vector3& color) noexcept;

        /**
         * Creates a directional light.
         *
         * @param red The red channel.
         * @param green The green channel.
         * @param blue The blue channel.
         *
         * @return The new directional light.
         */
        [[nodiscard]] static LightPtr createDirectional(float red, float green, float blue) noexcept;

        /**
         * Creates a point light.
         *
         * @param color The light's color.
         * @param range The light's range.
         *
         * @return The new point light.
         */
        [[nodiscard]] static LightPtr createPoint(const Math::Vector3& color, float range) noexcept;

        /**
         * Creates a point light.
         *
         * @param red The red channel.
         * @param green The green channel.
         * @param blue The blue channel.
         * @param range The light's range.
         *
         * @return The new point light.
         */
        [[nodiscard]] static LightPtr createPoint(float red, float green, float blue, float range) noexcept;

        /**
         * Creates a spot light.
         *
         * @param color The light's color.
         * @param range The light's range.
         * @param innerAngle The light's inner angle.
         * @param outerAngle The light's outer angle.
         *
         * @return The new spot light.
         */
        [[nodiscard]] static LightPtr createSpot(const Math::Vector3& color, float range, Math::Radians innerAngle,
                                                 Math::Radians outerAngle) noexcept;

        /**
         * Creates a spot light.
         *
         * @param red The red channel.
         * @param green The green channel.
         * @param blue The blue channel.
         * @param range The light's range.
         * @param innerAngle The light's inner angle.
         * @param outerAngle The light's outer angle.
         *
         * @return The new spot light.
         */
        [[nodiscard]] static LightPtr createSpot(float red, float green, float blue, float range,
                                                 Math::Radians innerAngle, Math::Radians outerAngle) noexcept;

        /**
         * Creates a light from a properties definition.
         *
         * The properties object must contain a "type" parameter, specifying one of the
         * supported Light::Type values. In addition, values must be supplied for all
         * parameters of the corresponding light-specific creation method.
         *
         * @param properties The properties definition of the Light.
         *
         * @return The new Light.
         */
        [[nodiscard]] static LightPtr create(Scenes::Properties* properties) noexcept;

        /**
         * Constructor for the directional light.
         *
         * @param key Only Light's own factories can make it.
         */
        Light(Core::FactoryKey<Light> key, const Math::Vector3& color) noexcept;

        /**
         * Constructor for point light.
         *
         * @param key Only Light's own factories can make it.
         */
        Light(Core::FactoryKey<Light> key, const Math::Vector3& color, float range) noexcept;

        /**
         * Constructor for spot light.
         *
         * @param key Only Light's own factories can make it.
         */
        Light(Core::FactoryKey<Light> key, const Math::Vector3& color, float range, Math::Radians innerAngle,
              Math::Radians outerAngle) noexcept;

        /**
         * Destructor.
         */
        virtual ~Light() = default;

        /**
         * Hidden copy assignment operator.
         */
        Light& operator=(const Light&) = delete;

        /**
         * Returns the light type.
         *
         * @return The light type.
         */
        [[nodiscard]] Type getLightType() const noexcept {
            // The variant alternatives are declared in Type order (see the static_asserts in Light.cpp).
            return static_cast<Type>(_lightData.index() + static_cast<std::size_t>(DIRECTIONAL));
        }

        /**
         * Gets the light color.
         *
         * @return The light color.
         */
        [[nodiscard]] const Math::Vector3& getColor() const noexcept;

        /**
         * Sets the light color.
         *
         * @param color The light color to set.
         */
        void setColor(const Math::Vector3& color) noexcept;

        /**
         * Sets the light color.
         *
         * @param red The red channel.
         * @param green The green channel.
         * @param blue The blue channel.
         */
        void setColor(float red, float green, float blue) noexcept;

        /**
         * Returns the node associated with this light.
         *
         * @return The node associated with this light.
         */
        [[nodiscard]] Scenes::Node* getNode() const noexcept {
            return _node;
        }

        /**
         * Returns the Range of the point or spot light.
         *
         * @return The range of the point or spot light.
         */
        [[nodiscard]] float getRange() const noexcept;

        /**
         * Sets the range of point or spot light.
         *
         * @param range The range of point or spot light.
         */
        void setRange(float range) noexcept;

        /**
         * Returns the inverse of the range of point or spot light.
         *
         * @return The range of the point or spot light.
         */
        [[nodiscard]] float getRangeInverse() const noexcept;

        /**
         * Returns the inner angle the spot light.
         *
         * @return The inner angle of the spot light.
         */
        [[nodiscard]] Math::Radians getInnerAngle() const noexcept;

        /**
         * Sets the inner angle of a spot light.
         *
         * @param innerAngle The angle of spot light.
         */
        void setInnerAngle(Math::Radians innerAngle) noexcept;

        /**
         * Returns the outer angle of the spot light.
         *
         * @return The outer angle of the spot light.
         */
        [[nodiscard]] Math::Radians getOuterAngle() const noexcept;

        /**
         * Sets the outer angle of a spot light.
         *
         * @param outerAngle The angle of spot light.
         */
        void setOuterAngle(Math::Radians outerAngle) noexcept;

        /**
         * Returns the cosine of the inner angle of spot light.
         *
         * @return The cosine of the inner angle of spot light.
         */
        [[nodiscard]] float getInnerAngleCos() const noexcept;

        /**
         * Returns the cosine of the outer angle of spot light.
         *
         * @return The cosine of the outer angle of spot light.
         */
        [[nodiscard]] float getOuterAngleCos() const noexcept;

    private:
        /**
         * Directional light data.
         */
        struct Directional {
            Math::Vector3 color;

            explicit Directional(const Math::Vector3& color) noexcept;
        };

        /**
         * Point light data.
         */
        struct Point {
            Math::Vector3 color;
            float range;
            float rangeInverse;

            Point(const Math::Vector3& color, float range) noexcept;
        };

        /**
         * Spot light data.
         */
        struct Spot {
            Math::Vector3 color;
            float range;
            float rangeInverse;
            Math::Radians innerAngle;
            float innerAngleCos;
            Math::Radians outerAngle;
            float outerAngleCos;

            Spot(const Math::Vector3& color, float range, Math::Radians innerAngle, Math::Radians outerAngle) noexcept;
        };

        /**
         * Sets the node associated with this light.
         *
         * @param node The node to be associated with this light.
         */
        void setNode(Scenes::Node* node) noexcept {
            _node = node;
        }

        /**
         * Clones the light and returns a new light.
         *
         * @param context The clone context.
         * @return The newly created light.
         */
        [[nodiscard]] LightPtr clone(Scenes::NodeCloneContext& context) noexcept;

        std::variant<Directional, Point, Spot> _lightData;

        Scenes::Node* _node{nullptr};
    };

}  // namespace OnePlay::Graphics

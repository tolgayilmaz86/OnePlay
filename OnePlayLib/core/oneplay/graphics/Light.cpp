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
#include <oneplay/graphics/Light.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/utils/VariantUtils.h>

namespace {
    LOG_DECLARE_MODULE(Light);
}

using namespace OnePlay::Math;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

namespace OnePlay::Graphics {

    //----------------------------------------------------------------------------
    Light::Light(Core::FactoryKey<Light> /*key*/, const Vector3& color) noexcept
        : _lightData(Directional(color))
        , _node(nullptr) {
        // getLightType() relies on the variant alternatives being declared in Type order.
        using LightData = decltype(_lightData);
        static_assert(static_cast<Type>(variant_index_v<Directional, LightData> + 1) == DIRECTIONAL);
        static_assert(static_cast<Type>(variant_index_v<Point, LightData> + 1) == POINT);
        static_assert(static_cast<Type>(variant_index_v<Spot, LightData> + 1) == SPOT);
    }

    //----------------------------------------------------------------------------
    Light::Light(Core::FactoryKey<Light> /*key*/, const Vector3& color, float range) noexcept
        : _lightData(Point(color, range))
        , _node(nullptr) {}

    //----------------------------------------------------------------------------
    Light::Light(Core::FactoryKey<Light> /*key*/, const Vector3& color, float range, Radians innerAngle,
                 Radians outerAngle) noexcept
        : _lightData(Spot(color, range, innerAngle, outerAngle))
        , _node(nullptr) {}

    //----------------------------------------------------------------------------
    LightPtr Light::createDirectional(const Vector3& color) noexcept {
        return std::make_shared<Light>(Core::FactoryKey<Light>{}, color);
    }

    //----------------------------------------------------------------------------
    LightPtr Light::createDirectional(float red, float green, float blue) noexcept {
        return std::make_shared<Light>(Core::FactoryKey<Light>{}, Vector3(red, green, blue));
    }

    //----------------------------------------------------------------------------
    LightPtr Light::createPoint(const Vector3& color, float range) noexcept {
        return std::make_shared<Light>(Core::FactoryKey<Light>{}, color, range);
    }

    //----------------------------------------------------------------------------
    LightPtr Light::createPoint(float red, float green, float blue, float range) noexcept {
        return std::make_shared<Light>(Core::FactoryKey<Light>{}, Vector3(red, green, blue), range);
    }

    //----------------------------------------------------------------------------
    LightPtr Light::createSpot(const Vector3& color, float range, Radians innerAngle, Radians outerAngle) noexcept {
        return std::make_shared<Light>(Core::FactoryKey<Light>{}, color, range, innerAngle, outerAngle);
    }

    //----------------------------------------------------------------------------
    LightPtr Light::createSpot(float red, float green, float blue, float range, Radians innerAngle,
                               Radians outerAngle) noexcept {
        return std::make_shared<Light>(Core::FactoryKey<Light>{}, Vector3(red, green, blue), range, innerAngle,
                                       outerAngle);
    }

    //----------------------------------------------------------------------------
    LightPtr Light::create(Properties* properties) noexcept {
        if (!properties) {
            Log::Error("A light needs its properties.");
            return nullptr;
        }

        // Read light type
        std::string typeStr;
        if (properties->exists("type"))
            typeStr = properties->getString("type");
        Light::Type type;
        if (typeStr == "DIRECTIONAL") {
            type = Light::DIRECTIONAL;
        } else if (typeStr == "POINT") {
            type = Light::POINT;
        } else if (typeStr == "SPOT") {
            type = Light::SPOT;
        } else {
            Log::Error("Invalid 'type' parameter for light definition.");
            return nullptr;
        }

        // Read common parameters
        const std::optional<Vector3> color = properties->get<Vector3>("color");
        if (!color) {
            Log::Error("Missing valid 'color' parameter for light definition.");
            return nullptr;
        }

        // Read light-specific parameters
        LightPtr light = nullptr;
        switch (type) {
            case DIRECTIONAL: light = createDirectional(*color); break;
            case POINT: {
                float range = properties->getFloat("range");
                if (range == 0.0f) {
                    Log::Error("Missing valid 'range' parameter for point light definition.");
                    return nullptr;
                }
                light = createPoint(*color, range);
            } break;
            case SPOT:
                float range = properties->getFloat("range");
                if (range == 0.0f) {
                    Log::Error("Missing valid 'range' parameter for spot light definition.");
                    return nullptr;
                }
                float innerAngle = properties->getFloat("innerAngle");
                if (innerAngle == 0.0f) {
                    Log::Error("Missing valid 'innerAngle' parameter for spot light definition.");
                    return nullptr;
                }
                float outerAngle = properties->getFloat("outerAngle");
                if (outerAngle == 0.0f) {
                    Log::Error("Missing valid 'outerAngle' parameter for spot light definition.");
                    return nullptr;
                }
                // In radians in scene files.
                light = createSpot(*color, range, Radians(innerAngle), Radians(outerAngle));
                break;
        }

        return light;
    }

    //----------------------------------------------------------------------------
    const Vector3& Light::getColor() const noexcept {
        return std::visit(
            [](const auto& data) -> const Vector3& {
                return data.color;
            },
            _lightData);
    }

    //----------------------------------------------------------------------------
    void Light::setColor(const Vector3& color) noexcept {
        std::visit(
            [&color](auto& data) {
                data.color = color;
            },
            _lightData);
    }

    //----------------------------------------------------------------------------
    void Light::setColor(float red, float green, float blue) noexcept {
        setColor(Vector3(red, green, blue));
    }

    //----------------------------------------------------------------------------
    float Light::getRange() const noexcept {
        assert(getLightType() != DIRECTIONAL);

        return std::visit(overloaded{[](const Directional&) -> float {
                                         Log::Error("Directional lights don't have range.");
                                         return 0.0f;
                                     },
                                     [](const Point& p) {
                                         return p.range;
                                     },
                                     [](const Spot& s) {
                                         return s.range;
                                     }},
                          _lightData);
    }

    //----------------------------------------------------------------------------
    void Light::setRange(float range) noexcept {
        assert(getLightType() != DIRECTIONAL);

        std::visit(overloaded{[](Directional&) {
                                  Log::Error("Directional lights don't have range.");
                              },
                              [range](Point& p) {
                                  p.range = range;
                                  p.rangeInverse = 1.0f / range;
                              },
                              [range](Spot& s) {
                                  s.range = range;
                                  s.rangeInverse = 1.0f / range;
                              }},
                   _lightData);

        if (_node)
            _node->setBoundsDirty();
    }

    //----------------------------------------------------------------------------
    float Light::getRangeInverse() const noexcept {
        assert(getLightType() != DIRECTIONAL);

        return std::visit(overloaded{[](const Directional&) -> float {
                                         Log::Error("Directional lights don't have range.");
                                         return 0.0f;
                                     },
                                     [](const Point& p) {
                                         return p.rangeInverse;
                                     },
                                     [](const Spot& s) {
                                         return s.rangeInverse;
                                     }},
                          _lightData);
    }

    //----------------------------------------------------------------------------
    Radians Light::getInnerAngle() const noexcept {
        assert(getLightType() == SPOT);

        return std::get<Spot>(_lightData).innerAngle;
    }

    //----------------------------------------------------------------------------
    void Light::setInnerAngle(Radians innerAngle) noexcept {
        assert(getLightType() == SPOT);

        auto& spot = std::get<Spot>(_lightData);
        spot.innerAngle = innerAngle;
        spot.innerAngleCos = cos(innerAngle.value());
    }

    //----------------------------------------------------------------------------
    Radians Light::getOuterAngle() const noexcept {
        assert(getLightType() == SPOT);

        return std::get<Spot>(_lightData).outerAngle;
    }

    //----------------------------------------------------------------------------
    void Light::setOuterAngle(Radians outerAngle) noexcept {
        assert(getLightType() == SPOT);

        auto& spot = std::get<Spot>(_lightData);
        spot.outerAngle = outerAngle;
        spot.outerAngleCos = cos(outerAngle.value());

        if (_node)
            _node->setBoundsDirty();
    }

    //----------------------------------------------------------------------------
    float Light::getInnerAngleCos() const noexcept {
        assert(getLightType() == SPOT);

        return std::get<Spot>(_lightData).innerAngleCos;
    }

    //----------------------------------------------------------------------------
    float Light::getOuterAngleCos() const noexcept {
        assert(getLightType() == SPOT);

        return std::get<Spot>(_lightData).outerAngleCos;
    }

    //----------------------------------------------------------------------------
    LightPtr Light::clone(NodeCloneContext& context) noexcept {
        LightPtr lightClone = nullptr;
        switch (getLightType()) {
            case DIRECTIONAL: lightClone = createDirectional(getColor()); break;
            case POINT: lightClone = createPoint(getColor(), getRange()); break;
            case SPOT: lightClone = createSpot(getColor(), getRange(), getInnerAngle(), getOuterAngle()); break;
            default: Log::Error("Unsupported light type ({}).", static_cast<int>(getLightType())); return nullptr;
        }
        assert(lightClone);

        if (NodePtr node = context.findClonedNode(getNode())) {
            lightClone->setNode(node.get());
        }
        return lightClone;
    }

    //----------------------------------------------------------------------------
    Light::Directional::Directional(const Vector3& color) noexcept : color(color) {}

    //----------------------------------------------------------------------------
    Light::Point::Point(const Vector3& color, float range) noexcept : color(color), range(range) {
        rangeInverse = 1.0f / range;
    }

    //----------------------------------------------------------------------------
    Light::Spot::Spot(const Vector3& color, float range, Radians innerAngle, Radians outerAngle) noexcept
        : color(color)
        , range(range)
        , innerAngle(innerAngle)
        , outerAngle(outerAngle) {
        rangeInverse = 1.0f / range;
        innerAngleCos = cos(innerAngle.value());
        outerAngleCos = cos(outerAngle.value());
    }

}  // namespace OnePlay::Graphics

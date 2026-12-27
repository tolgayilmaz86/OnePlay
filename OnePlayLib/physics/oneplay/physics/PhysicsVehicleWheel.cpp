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
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/NodePhysics.h>
#include <oneplay/physics/PhysicsVehicle.h>
#include <oneplay/physics/PhysicsVehicleWheel.h>
#include <oneplay/scenes/Node.h>

namespace {
    LOG_DECLARE_MODULE(PhysicsVehicleWheel);
}

using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    PhysicsVehicleWheel::PhysicsVehicleWheel(Core::FactoryKey<PhysicsVehicleWheel, CollisionObjectFactory> /*key*/,
                                             PhysicsController& controller, Node* node) noexcept
        : PhysicsCollisionObject(controller, node)
        , _host(nullptr)
        , _indexInHost(0) {
        findAncestorAndBind();
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<PhysicsVehicleWheel> PhysicsVehicleWheel::create(PhysicsController& controller, Node* node,
                                                                     Properties* properties) noexcept {
        auto wheel = std::make_shared<PhysicsVehicleWheel>(
            Core::FactoryKey<PhysicsVehicleWheel, CollisionObjectFactory>{}, controller, node);

        // Load the defined wheel parameters.
        properties->rewind();
        while (auto property = properties->getNextProperty()) {
            const auto& name = property->name;

            if (name == "steerable") {
                wheel->setSteerable(properties->getBool(name));
            } else if (name == "wheelDirection") {
                if (const std::optional<Vector3> direction = properties->get<Vector3>(name))
                    wheel->setWheelDirection(*direction);
            } else if (name == "wheelAxle") {
                if (const std::optional<Vector3> axle = properties->get<Vector3>(name))
                    wheel->setWheelAxle(*axle);
            } else if (name == "strutConnectionOffset") {
                if (const std::optional<Vector3> offset = properties->get<Vector3>(name))
                    wheel->setStrutConnectionOffset(*offset);
            } else if (name == "strutRestLength") {
                wheel->setStrutRestLength(properties->getFloat(name));
            } else if (name == "strutTravelMax") {
                wheel->setStrutTravelMax(properties->getFloat(name));
            } else if (name == "strutStiffness") {
                wheel->setStrutStiffness(properties->getFloat(name));
            } else if (name == "strutDampingCompression") {
                wheel->setStrutDampingCompression(properties->getFloat(name));
            } else if (name == "strutDampingRelaxation") {
                wheel->setStrutDampingRelaxation(properties->getFloat(name));
            } else if (name == "strutForceMax") {
                wheel->setStrutForceMax(properties->getFloat(name));
            } else if (name == "frictionBreakout") {
                wheel->setFrictionBreakout(properties->getFloat(name));
            } else if (name == "wheelRadius") {
                wheel->setWheelRadius(properties->getFloat(name));
            } else if (name == "rollInfluence") {
                wheel->setRollInfluence(properties->getFloat(name));
            } else {
                // Ignore this case (we've already parsed the rigid body parameters).
            }
        }

        return wheel;
    }

    //----------------------------------------------------------------------------
    PhysicsVehicleWheel::~PhysicsVehicleWheel() {}

    //----------------------------------------------------------------------------
    btCollisionObject* PhysicsVehicleWheel::getCollisionObject() const noexcept {
        assert(_host);

        return _host->getCollisionObject();
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setEnabled(bool enable) noexcept {
        Log::Error(
            "Operation not supported (PhysicsVehicleWheel::setEnabled(bool)). Use host vehicle "
            "instead.");
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::findAncestorAndBind() noexcept {
        assert(getNode());

        // Search for the first PhysicsVehicle that shares a common ancestor, and
        // bind with it. The following code performs a naive search; nothing more
        // sophisticated is deemed necessary because:
        // (a) The root of the scene is NOT a node
        // (b) Scene graphs tend to be relatively flat.
        //
        // The search ends when a vehicle is found or n is null:
        // 1: Let n = this node
        // 2: Visit each sibling of n and perform a breadth-first search of its descendants
        // 3: Let n = the parent of n
        // 4: Go to 2.
        PhysicsVehicle* host = nullptr;
        Node* m;
        for (Node* n = getNode(); n && !host; n = n->getParent()) {
            // Visit previous siblings starting with n
            for (m = n; m && !host; m = m->getPreviousSibling()) {
                host = findVehicle(m);
            }

            // Visit siblings after n
            for (m = n->getNextSibling(); m && !host; m = m->getNextSibling()) {
                host = findVehicle(m);
            }
        }

        // Note: Currently this method is silent on failure to find a host.
        if (host) {
            host->addWheel(this);
            _initialOffset = _node->getTranslation() - host->_node->getTranslation();
        }
    }

    //----------------------------------------------------------------------------
    PhysicsVehicle* PhysicsVehicleWheel::findVehicle(Node* node) noexcept {
        if (auto* vehicle = Physics::getCollisionObject<PhysicsVehicle>(*node))
            return vehicle;

        PhysicsVehicle* result = nullptr;
        for (Node* p = node->getFirstChild(); p && !result; p = p->getNextSibling()) {
            result = findVehicle(p);
        }
        return result;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setHost(PhysicsVehicle* host, unsigned int indexInHost) noexcept {
        _host = host;
        _indexInHost = indexInHost;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::addToVehicle(btRaycastVehicle* vehicle) noexcept {
        assert(_host);
        assert(_host->getWheelCount() == static_cast<unsigned int>(vehicle->getNumWheels() + 1));

        // Use safe defaults for now. Properties are assigned elsewhere.
        btRaycastVehicle::btVehicleTuning tuning;
        vehicle->addWheel(btVector3(0, 0, 0), btVector3(0, -1, 0), btVector3(-1, 0, 0), 0.6f, 0.5f, tuning, false);
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::transform(Node* node) const noexcept {
        assert(_host);
        assert(_host->_node);

        node->setRotation(_orientation);

        // Use only the component parallel to the defined strut line
        Vector3 strutLine;
        getWheelDirection(&strutLine);
        _host->_node->getMatrix().transformVector(&strutLine);
        Vector3 wheelPos;
        getWheelPos(&wheelPos);
        node->setTranslation(wheelPos + strutLine * (strutLine.dot(_positionDelta) / strutLine.lengthSquared()));
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::update(float elapsedTime) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        const btTransform& trans = _host->_vehicle->getWheelInfo(_indexInHost).m_worldTransform;
        const btQuaternion& rot = trans.getRotation();
        const btVector3& pos = trans.getOrigin();
        _orientation.set(rot.x(), rot.y(), rot.z(), rot.w());

        Vector3 commandedPosition(pos.x(), pos.y(), pos.z());
        Vector3 wheelPos;
        getWheelPos(&wheelPos);
        commandedPosition -= wheelPos;

        // Filter out noise from Bullet
        Vector3 delta(_positionDelta, commandedPosition);
        float threshold = getStrutRestLength() * 2.0f;
        float responseTime = (delta.lengthSquared() > threshold * threshold) ? 0 : 60;
        _positionDelta.smooth(commandedPosition, elapsedTime, responseTime);
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::getConnectionDefault(Vector3* result) const noexcept {
        // projected strut length
        getWheelDirection(result);
        result->normalize();
        float length = 0.58f * getStrutRestLength();
        *result *= -length;

        // nudge wheel contact point to outer edge of tire for stability
        Vector3 nudge;
        getWheelAxle(&nudge);
        nudge *= nudge.dot(_initialOffset);
        nudge.normalize();
        *result += nudge * 0.068f * getWheelRadius();  // rough-in for tire width

        // offset at bind time
        *result += _initialOffset;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::getWheelPos(Vector3* result) const noexcept {
        assert(_host);
        assert(_host->_node);

        *result = _initialOffset;
        _host->_node->getMatrix().transformPoint(result);
    }

    //----------------------------------------------------------------------------
    bool PhysicsVehicleWheel::isSteerable() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_bIsFrontWheel;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setSteerable(bool steerable) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_bIsFrontWheel = steerable;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::getWheelDirection(Vector3* wheelDirection) const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        const btVector3& v = _host->_vehicle->getWheelInfo(_indexInHost).m_wheelDirectionCS;
        wheelDirection->set(v.x(), v.y(), v.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setWheelDirection(const Vector3& wheelDirection) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost)
            .m_wheelDirectionCS.setValue(wheelDirection.x, wheelDirection.y, wheelDirection.z);
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::getWheelAxle(Vector3* wheelAxle) const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        const btVector3& v = _host->_vehicle->getWheelInfo(_indexInHost).m_wheelAxleCS;
        wheelAxle->set(v.x(), v.y(), v.z());
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setWheelAxle(const Vector3& wheelAxle) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_wheelAxleCS.setValue(wheelAxle.x, wheelAxle.y, wheelAxle.z);
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::getStrutConnectionOffset(Vector3* strutConnectionOffset) const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        const btVector3& v = _host->_vehicle->getWheelInfo(_indexInHost).m_chassisConnectionPointCS;
        strutConnectionOffset->set(v.x(), v.y(), v.z());
        Vector3 strutConnectionDefault;
        getConnectionDefault(&strutConnectionDefault);
        *strutConnectionOffset -= strutConnectionDefault;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutConnectionOffset(const Vector3& strutConnectionOffset) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        Vector3 strutConnectionPoint;
        getConnectionDefault(&strutConnectionPoint);
        strutConnectionPoint += strutConnectionOffset;
        _host->_vehicle->getWheelInfo(_indexInHost)
            .m_chassisConnectionPointCS.setValue(strutConnectionPoint.x, strutConnectionPoint.y,
                                                 strutConnectionPoint.z);
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getStrutRestLength() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_suspensionRestLength1;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutRestLength(float strutRestLength) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_suspensionRestLength1 = strutRestLength;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getStrutTravelMax() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_maxSuspensionTravelCm / 100.0f;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutTravelMax(float strutTravelMax) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_maxSuspensionTravelCm = strutTravelMax * 100.0f;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getStrutStiffness() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_suspensionStiffness;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutStiffness(float strutStiffness) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_suspensionStiffness = strutStiffness;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getStrutDampingCompression() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_wheelsDampingCompression;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutDampingCompression(float strutDampingCompression) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_wheelsDampingCompression = strutDampingCompression;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getStrutDampingRelaxation() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_wheelsDampingRelaxation;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutDampingRelaxation(float strutDampingRelaxation) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_wheelsDampingRelaxation = strutDampingRelaxation;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getStrutForceMax() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_maxSuspensionForce;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setStrutForceMax(float strutForceMax) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_maxSuspensionForce = strutForceMax;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getFrictionBreakout() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_frictionSlip;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setFrictionBreakout(float frictionBreakout) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_frictionSlip = frictionBreakout;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getWheelRadius() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_wheelsRadius;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setWheelRadius(float wheelRadius) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_wheelsRadius = wheelRadius;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicleWheel::getRollInfluence() const noexcept {
        assert(_host);
        assert(_host->_vehicle);

        return _host->_vehicle->getWheelInfo(_indexInHost).m_rollInfluence;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicleWheel::setRollInfluence(float rollInfluence) noexcept {
        assert(_host);
        assert(_host->_vehicle);

        _host->_vehicle->getWheelInfo(_indexInHost).m_rollInfluence = rollInfluence;
    }

}  // namespace OnePlay::Physics

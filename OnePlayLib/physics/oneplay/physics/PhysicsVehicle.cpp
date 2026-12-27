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
#include <oneplay/math/MathUtil.h>
#include <oneplay/physics/Bullet.h>
#include <oneplay/physics/PhysicsController.h>
#include <oneplay/physics/PhysicsVehicle.h>
#include <oneplay/physics/PhysicsVehicleWheel.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

static constexpr auto kAirDensity = (1.2f);
static constexpr auto kKphToMps = (1.0f / 3.6f);

namespace OnePlay::Physics {

    //----------------------------------------------------------------------------
    /**
     * The default vehicle raycaster in Bullet currently does not filter out the vehicle's own
     * rigid body from the ray test which can result in unexpected behavior. These implementations
     * are intended to fix that.
     *
     */
    class ClosestNotMeRayResultCallback : public btCollisionWorld::ClosestRayResultCallback {
    public:
        ClosestNotMeRayResultCallback(const btVector3& from, const btVector3& to, btCollisionObject* me) noexcept
            : btCollisionWorld::ClosestRayResultCallback(from, to)
            , _me(me) {}

        btScalar addSingleResult(btCollisionWorld::LocalRayResult& rayResult,
                                 bool normalInWorldSpace) noexcept override {
            if (rayResult.m_collisionObject == static_cast<const btCollisionObject*>(_me))
                return 1.0f;

            return ClosestRayResultCallback::addSingleResult(rayResult, normalInWorldSpace);
        }

    private:
        btCollisionObject* _me;
    };

    //----------------------------------------------------------------------------
    class VehicleNotMeRaycaster : public btVehicleRaycaster {
    public:
        VehicleNotMeRaycaster(btDynamicsWorld* world, btCollisionObject* me) noexcept
            : _dynamicsWorld(world)
            , _me(me) {}

        void* castRay(const btVector3& from, const btVector3& to, btVehicleRaycasterResult& result) noexcept override {
            ClosestNotMeRayResultCallback rayCallback(from, to, _me);
            _dynamicsWorld->rayTest(from, to, rayCallback);

            if (rayCallback.hasHit()) {
                const btRigidBody* body = btRigidBody::upcast(rayCallback.m_collisionObject);
                if (body && body->hasContactResponse()) {
                    result.m_hitPointInWorld = rayCallback.m_hitPointWorld;
                    result.m_hitNormalInWorld = rayCallback.m_hitNormalWorld;
                    result.m_hitNormalInWorld.normalize();
                    result.m_distFraction = rayCallback.m_closestHitFraction;
                    return (void*)body;
                }
            }
            return 0;
        }

    private:
        btDynamicsWorld* _dynamicsWorld;
        btCollisionObject* _me;
    };

    //----------------------------------------------------------------------------
    PhysicsVehicle::PhysicsVehicle(Core::FactoryKey<PhysicsVehicle, CollisionObjectFactory> /*key*/,
                                   PhysicsController& controller, Node* node,
                                   std::shared_ptr<PhysicsRigidBody> rigidBody) noexcept
        : PhysicsCollisionObject(controller, node)
        , _speedSmoothed(0)
        , _rigidBody(std::move(rigidBody)) {
        assert(_rigidBody);
        initialize();
    }

    //----------------------------------------------------------------------------
    std::shared_ptr<PhysicsVehicle> PhysicsVehicle::create(PhysicsController& controller, Node* node,
                                                           Properties* properties) noexcept {
        // Note that the constructor for PhysicsRigidBody calls addCollisionObject and so
        // that is where the rigid body gets added to the dynamics world.
        std::shared_ptr<PhysicsRigidBody> rigidBody = PhysicsRigidBody::create(controller, node, properties, "VEHICLE");
        if (!rigidBody)
            return nullptr;  // PhysicsRigidBody::create logged why
        auto vehicle = std::make_shared<PhysicsVehicle>(Core::FactoryKey<PhysicsVehicle, CollisionObjectFactory>{},
                                                        controller, node, std::move(rigidBody));

        // Load the defined vehicle parameters.
        properties->rewind();

        while (auto property = properties->getNextProperty()) {
            const auto& name = property->name;

            if (name == "steeringGain") {
                vehicle->setSteeringGain(properties->getFloat());
            } else if (name == "brakingForce") {
                vehicle->setBrakingForce(properties->getFloat());
            } else if (name == "drivingForce") {
                vehicle->setDrivingForce(properties->getFloat());
            } else if (name == "steerdownSpeed") {
                vehicle->_steerdownSpeed = properties->getFloat();
            } else if (name == "steerdownGain") {
                vehicle->_steerdownGain = properties->getFloat();
            } else if (name == "brakedownStart") {
                vehicle->_brakedownStart = properties->getFloat();
            } else if (name == "brakedownFull") {
                vehicle->_brakedownFull = properties->getFloat();
            } else if (name == "drivedownStart") {
                vehicle->_drivedownStart = properties->getFloat();
            } else if (name == "drivedownFull") {
                vehicle->_drivedownFull = properties->getFloat();
            } else if (name == "boostSpeed") {
                vehicle->_boostSpeed = properties->getFloat();
            } else if (name == "boostGain") {
                vehicle->_boostGain = properties->getFloat();
            } else if (name == "downforce") {
                vehicle->_downforce = properties->getFloat();
            } else {
                // Ignore this case (we've already parsed the rigid body parameters).
            }
        }

        return vehicle;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicle::initialize() noexcept {
        assert(getNode());

        // Safe default values
        setSteeringGain(0.5f);
        setBrakingForce(350.0f);
        setDrivingForce(2000.0f);
        setSteerdown(0, 1);
        setBrakedown(1000, 0);
        setDrivedown(1000, 0);
        setBoost(0, 1);
        setDownforce(0);

        // Create the vehicle and add it to world
        btRigidBody* body = static_cast<btRigidBody*>(_rigidBody->getCollisionObject());
        btDynamicsWorld* dynamicsWorld = getWorld();
        _vehicleRaycaster = std::make_unique<VehicleNotMeRaycaster>(dynamicsWorld, body);
        const btRaycastVehicle::btVehicleTuning tuning;  // btRaycastVehicle reads none of it
        _vehicle = std::make_unique<btRaycastVehicle>(tuning, body, _vehicleRaycaster.get());
        body->setActivationState(DISABLE_DEACTIVATION);
        dynamicsWorld->addVehicle(_vehicle.get());
        _vehicle->setCoordinateSystem(0, 1, 2);
    }

    //----------------------------------------------------------------------------
    PhysicsVehicle::~PhysicsVehicle() {
        // The vehicle is an action of the dynamics world: take it out before it goes, or the world
        // updates freed memory. The destructor of PhysicsRigidBody calls removeCollisionObject,
        // which takes the rigid body out.
        if (btDynamicsWorld* world = getWorld())
            world->removeVehicle(_vehicle.get());
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicle::addWheel(PhysicsVehicleWheel* wheel) noexcept {
        unsigned i = (unsigned int)_wheels.size();
        _wheels.push_back(wheel);
        wheel->setHost(this, i);
        wheel->addToVehicle(_vehicle.get());
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicle::update(float elapsedTime, float steering, float braking, float driving) noexcept {
        float v = getSpeedKph();
        MathUtil::smooth(&_speedSmoothed, v, elapsedTime, 0.0f, 1200.0f);
        if (elapsedTime > 0) {
            // Avoid accumulation of downforce while paused (zero elapsedTime)
            applyDownforce();
        }

        // Adjust control inputs based on vehicle speed.
        steering = getSteering(v, steering);
        driving = getDriving(v, driving, braking);
        braking = getBraking(v, braking);

        // Allow braking to take precedence over driving.
        if (driving > 0 && braking > 0) {
            driving = 0;
        }

        PhysicsVehicleWheel* wheel;
        for (int i = 0; i < _vehicle->getNumWheels(); i++) {
            wheel = getWheel(i);

            if (wheel->isSteerable()) {
                _vehicle->setSteeringValue(steering * _steeringGain, i);
            } else {
                _vehicle->applyEngineForce(driving * _drivingForce, i);
                _vehicle->setBrake(braking * _brakingForce, i);
            }

            wheel->update(elapsedTime);
            wheel->transform(wheel->getNode());
        }
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicle::reset() noexcept {
        _rigidBody->setLinearVelocity(Vector3::zero());
        _rigidBody->setAngularVelocity(Vector3::zero());
        _speedSmoothed = 0;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicle::getSteering(float v, float rawSteering) const noexcept {
        float gain = 1;
        if (_steerdownSpeed > kFloatSmall) {
            gain = max(_steerdownGain, 1 - (1 - _steerdownGain) * fabs(v) / _steerdownSpeed);
        }

        return rawSteering * gain;
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicle::getBraking(float v, float rawBraking) const noexcept {
        float reduc = 0;
        float delta = _brakedownFull - _brakedownStart;
        if (delta > kFloatSmall) {
            reduc = max(0.0f, (v - _brakedownStart) / delta);
            reduc *= reduc;
        }

        return max(0.0f, rawBraking - reduc);
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicle::getDriving(float v, float rawDriving, float rawBraking) const noexcept {
        float reduc = 0;
        float delta = _drivedownFull - _drivedownStart;
        if (rawBraking == 0 && delta > kFloatSmall) {
            reduc = max(0.0f, (v - _drivedownStart) / delta);
            reduc *= reduc;
        }

        float gain = 1;
        if (_boostSpeed > kFloatSmall) {
            gain = max(1.0f, _boostGain - (_boostGain - 1) * fabs(v) / _boostSpeed);
        }

        return gain * rawDriving - reduc;
    }

    //----------------------------------------------------------------------------
    void PhysicsVehicle::applyDownforce() noexcept {
        float v = _speedSmoothed * kKphToMps;

        // dynamic pressure
        float q = 0.5f * kAirDensity * v * v;

        // _downforce is the product of reference area and the aerodynamic coefficient
        _rigidBody->applyForce(Vector3(0, -_downforce * q, 0));
    }

    //----------------------------------------------------------------------------
    float PhysicsVehicle::getSpeedKph() const noexcept {
        return _vehicle->getCurrentSpeedKmHour();
    }

}  // namespace OnePlay::Physics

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
#include <oneplay/physics/BulletFwd.h>
#include <oneplay/physics/PhysicsCollisionObject.h>
#include <oneplay/physics/PhysicsRigidBody.h>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {

    class PhysicsVehicleWheel;

    /**
     * Defines a class for vehicle physics.
     *
     * In addition to its own properties defined below, a vehicle has available
     * to it all of the properties of a rigid body such as shape, mass, friction,
     * etc which correspond to the vehicle body:
     */
    class PhysicsVehicle final : public PhysicsCollisionObject {
        friend struct CollisionObjectFactory;
        friend class PhysicsVehicleWheel;

    public:
        /**
         * @see PhysicsCollisionObject#getType
         */
        /** The collision object type of this class: getType() returns it, and setCollisionObject<T> creates it. */
        static constexpr PhysicsCollisionObject::Type kType = PhysicsCollisionObject::VEHICLE;

        /** @copydoc PhysicsCollisionObject::getType */
        [[nodiscard]] PhysicsCollisionObject::Type getType() const noexcept override {
            return kType;
        }

        /** @copydoc PhysicsCollisionObject::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<PhysicsVehicle>() || PhysicsCollisionObject::isKindOf(type);
        }

        /**
         * Returns the rigid body associated with this vehicle.
         */
        [[nodiscard]] PhysicsRigidBody* getRigidBody() const noexcept {
            return _rigidBody.get();
        }

        /**
         * Sets whether the associated rigid body is enabled or disabled
         * in the physics world.
         *
         * @param enable true enables the collision object, false disables it.
         */
        void setEnabled(bool enable) const noexcept {
            getRigidBody()->setEnabled(enable);
        }

        /**
         * Gets the number of wheels on this vehicle.
         *
         * @return the number of wheels on this vehicle.
         */
        [[nodiscard]] unsigned int getWheelCount() const noexcept {
            return (unsigned int)_wheels.size();
        };

        /**
         * Gets the wheel at the specified index.
         *
         * @param i index of wheel.
         * @return the wheel at the specified index.
         */
        [[nodiscard]] PhysicsVehicleWheel* getWheel(unsigned int i) noexcept {
            return _wheels.at(i);
        }

        /**
         * Permanently adds a wheel to this vehicle.
         *
         * @param wheel the wheel to add.
         */
        void addWheel(PhysicsVehicleWheel* wheel) noexcept;

        /**
         * Gets an indication of vehicle speed in kilometers per hour.
         */
        [[nodiscard]] float getSpeedKph() const noexcept;

        /**
         * Gets a lagged version of vehicle speed in kilometers per hour,
         * for example that might be used to control engine sounds.
         */
        [[nodiscard]] float getSpeedSmoothKph() const noexcept {
            return _speedSmoothed;
        };

        /**
         * Updates the vehicle state using the specified normalized command
         * inputs, and updates the transform on the visual node for each wheel.
         *
         * @param elapsedTime The elapsed game time.
         * @param steering steering command (-1 to 1).
         * @param braking braking command (0 to 1).
         * @param driving net drivetrain command (0 to 1).
         */
        void update(float elapsedTime, float steering, float braking, float driving) noexcept;

        /**
         * Resets the vehicle's state, for example in preparation for a reposition.
         */
        void reset() noexcept;

        /**
         * Gets steering gain at full deflection.
         *
         * @return steering gain at full deflection.
         */
        [[nodiscard]] float getSteeringGain() const noexcept {
            return _steeringGain;
        }

        /**
         * Sets steering gain at full deflection.
         *
         * @param steeringGain steering gain at full deflection.
         */
        void setSteeringGain(float steeringGain) noexcept {
            _steeringGain = steeringGain;
        }

        /**
         * Gets braking force at full braking.
         *
         * @return braking force at full braking.
         */
        [[nodiscard]] float getBrakingForce() const noexcept {
            return _brakingForce;
        }

        /**
         * Sets braking force at full braking.
         *
         * @param brakingForce braking force at full braking.
         */
        void setBrakingForce(float brakingForce) noexcept {
            _brakingForce = brakingForce;
        }

        /**
         * Gets driving force at full throttle.
         *
         * @return driving force at full throttle.
         */
        [[nodiscard]] float getDrivingForce() const noexcept {
            return _drivingForce;
        }

        /**
         * Sets driving force at full throttle.
         *
         * @param drivingForce driving force at full throttle.
         */
        void setDrivingForce(float drivingForce) noexcept {
            _drivingForce = drivingForce;
        }

        /**
         * Returns speed at the point of reduced steering, in km/h.
         * A point of reduced steering is defined by speed and gain.
         * Steering authority will reduce linearly with speed up to
         * this point, and remain constant above that.
         *
         * @return speed at the point of reduced steering, in km/h.
         */
        [[nodiscard]] float getSteerdownSpeed() const noexcept {
            return _steerdownSpeed;
        }

        /**
         * Returns gain at the point of reduced steering, typically
         * less than 1.
         * A point of reduced steering is defined by speed and gain.
         * Steering authority will reduce linearly with speed up to
         * this point, and remain constant above that.
         *
         * @return gain at the point of reduced steering.
         */
        [[nodiscard]] float getSteerdownGain() const noexcept {
            return _steerdownGain;
        }

        /**
         * Sets the point of reduced steering, defined by speed and
         * gain. Typically the gain value is less than 1.
         * Steering authority will reduce linearly with speed up to
         * this point, and remain constant above that.
         *
         * @param steerdownSpeed speed at the point of reduced steering,
         *     in km/h.
         * @param steerdownGain gain at the point of reduced steering.
         *     A gain of 1 will effectively disable the feature.
         */
        void setSteerdown(float steerdownSpeed, float steerdownGain) noexcept {
            _steerdownSpeed = steerdownSpeed;
            _steerdownGain = steerdownGain;
        }

        /**
         * Returns speed where braking starts to fade, in km/h.
         *
         * @return speed where braking starts to fade, in km/h.
         */
        [[nodiscard]] float getBrakedownStart() const noexcept {
            return _brakedownStart;
        }

        /**
         * Returns speed where braking is fully faded, in km/h.
         * This speed is typically greater than the brakedownStart
         * speed.
         *
         * @return speed where braking is fully faded, in km/h.
         */
        [[nodiscard]] float getBrakedownFull() const noexcept {
            return _brakedownFull;
        }

        /**
         * Sets points that control fade of brake force with speed,
         * in km/h.
         *
         * @param brakedownStart braking fades above this speed.
         *     A very large value will effectively disable the feature.
         * @param brakedownFull braking is fully faded at this speed.
         *     This speed is typically greater than the brakedownStart
         *     speed.
         */
        void setBrakedown(float brakedownStart, float brakedownFull) noexcept {
            _brakedownStart = brakedownStart;
            _brakedownFull = brakedownFull;
        }

        /**
         * Returns speed where driving force starts to fade, in km/h.
         *
         * @return speed where driving force starts to fade, in km/h.
         */
        [[nodiscard]] float getDrivedownStart() const noexcept {
            return _drivedownStart;
        }

        /**
         * Returns speed where driving force is fully faded, in km/h.
         * This speed is typically greater than the drivedownStart
         * speed.
         *
         * @return speed where driving force is fully faded, in km/h.
         */
        [[nodiscard]] float getDrivedownFull() const noexcept {
            return _drivedownFull;
        }

        /**
         * Sets points that control fade of driving force with speed,
         * in km/h.
         *
         * @param drivedownStart driving force fades above this speed.
         *     A very large value will effectively disable the feature.
         * @param drivedownFull driving force is fully faded at this speed.
         *     This speed is typically greater than the drivedownStart
         *     speed.
         */
        void setDrivedown(float drivedownStart, float drivedownFull) noexcept {
            _drivedownStart = drivedownStart;
            _drivedownFull = drivedownFull;
        }

        /**
         * Returns upper limit of low-speed boost effect, in km/h.
         * Driving force is boosted by a specified factor at zero speed,
         * and that factor fades linearly with speed reaching 1 at
         * this speed.
         *
         * @return upper limit of low-speed boost effect, in km/h.
         */
        [[nodiscard]] float getBoostSpeed() const noexcept {
            return _boostSpeed;
        }

        /**
         * Returns boost gain at zero speed, typically greater than 1.
         * Driving force is boosted by this factor at zero speed, and
         * that factor fades linearly with speed reaching 1 at a
         * specified speed.
         *
         * @return boost gain at zero speed.
         */
        [[nodiscard]] float getBoostGain() const noexcept {
            return _boostGain;
        }

        /**
         * Sets parameters that define low-speed boost of the driving force.
         * Driving force is boosted by the specified factor at zero speed,
         * and that factor fades linearly with speed reaching 1 at the
         * specified speed.
         *
         * @param boostSpeed upper limit of low-speed boost effect, in km/h.
         * @param boostGain boost gain at zero speed, typically greater than 1.
         *     A gain of 1 will effectively disable the feature.
         */
        void setBoost(float boostSpeed, float boostGain) noexcept {
            _boostSpeed = boostSpeed;
            _boostGain = boostGain;
        }

        /**
         * Returns the lumped constant that controls aerodynamic downforce.
         * Technically speaking, this constant lumps together the reference
         * area and the down-force coefficient, and is in world-units squared.
         * The actual aerodynamic down-force is calculated as a function of
         * current speed, and is proportional to this constant.
         *
         * @return the lumped constant that controls aerodynamic downforce.
         */
        [[nodiscard]] float getDownforce() const noexcept {
            return _downforce;
        }

        /**
         * Sets the lumped constant that controls aerodynamic downforce.
         * Technically speaking, this constant lumps together the reference
         * area and the down-force coefficient, and is in world-units squared.
         * The actual aerodynamic down-force is calculated as a function of
         * current speed, and is proportional to this constant.
         *
         * @param downforce the lumped constant that controls aerodynamic downforce.
         *     A value of 0 will effectively disable this feature.
         */
        void setDownforce(float downforce) noexcept {
            _downforce = downforce;
        }

        /**
         * Creates a vehicle based on the given rigid body and some 'safe' defaults.
         *
         * @param key Only the vehicle's own factories and setCollisionObject can make it.
         * @param node The node to create a rigid body for; note that the node must have
         *      a model attached to it prior to creating a rigid body for it.
         * @param rigidBody The rigid body, which the vehicle owns from then on.
         */
        PhysicsVehicle(Core::FactoryKey<PhysicsVehicle, CollisionObjectFactory> key, PhysicsController& controller,
                       Scenes::Node* node, std::shared_ptr<PhysicsRigidBody> rigidBody) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsVehicle() override;

    protected:
        /**
         * @see PhysicsCollisionObject::getCollisionObject
         */
        [[nodiscard]] btCollisionObject* getCollisionObject() const noexcept override {
            return _rigidBody->getCollisionObject();
        };

    private:
        /**
         * Private copy constructor to prevent copying.
         */
        PhysicsVehicle(const PhysicsVehicle& src) noexcept;

        /**
         * Private copy assignment operator.
         */
        PhysicsVehicle& operator=(const PhysicsVehicle&) = delete;

        /**
         * Creates a vehicle physics object from the specified properties object.
         *
         * @param node The node to create a vehicle for; note that the node must have
         *      a model attached to it prior to creating a vehicle for it.
         * @param properties The properties object defining the vehicle (must have type equal to 'VEHICLE').
         * @return The newly created vehicle, or <code>nullptr</code> if the vehicle failed to load.
         */
        [[nodiscard]] static std::shared_ptr<PhysicsVehicle> create(PhysicsController& controller, Scenes::Node* node,
                                                                    Scenes::Properties* properties) noexcept;

        /**
         * Initializes this vehicle and advertises itself among its ancestor nodes.
         */
        void initialize() noexcept;

        /**
         * Returns adjusted steering value.
         *
         * @param v vehicle speed.
         * @param rawSteering raw steering command.
         */
        [[nodiscard]] float getSteering(float v, float rawSteering) const noexcept;

        /**
         * Returns adjusted braking force value.
         *
         * @param v vehicle speed.
         * @param rawBraking raw braking force command.
         */
        [[nodiscard]] float getBraking(float v, float rawBraking) const noexcept;

        /**
         * Returns adjusted driving force value.
         *
         * @param v vehicle speed.
         * @param rawDriving raw driving force command.
         * @param rawBraking raw braking force command.
         */
        [[nodiscard]] float getDriving(float v, float rawDriving, float rawBraking) const noexcept;

        /**
         * Applies effect of aerodynamic downforce.
         */
        void applyDownforce() noexcept;

        float _steeringGain;
        float _brakingForce;
        float _drivingForce;
        float _steerdownSpeed;
        float _steerdownGain;
        float _brakedownStart;
        float _brakedownFull;
        float _drivedownStart;
        float _drivedownFull;
        float _boostSpeed;
        float _boostGain;
        float _downforce;
        float _speedSmoothed;
        std::shared_ptr<PhysicsRigidBody> _rigidBody;  // The vehicle's own; no node holds it.
        std::unique_ptr<btVehicleRaycaster> _vehicleRaycaster;
        std::unique_ptr<btRaycastVehicle> _vehicle;
        std::vector<PhysicsVehicleWheel*> _wheels;
    };

}  // namespace OnePlay::Physics

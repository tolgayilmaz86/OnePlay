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
#include <oneplay/scenes/Node.h>

namespace OnePlay::Scenes {
    class Node;
}  // namespace OnePlay::Scenes

namespace OnePlay::Physics {

    class PhysicsVehicle;

    /**
     * Defines a class for vehicle wheel physics which represents the individual wheel
     * itself as well as the tire and suspension.
     */

    class PhysicsVehicleWheel final : public PhysicsCollisionObject {
        friend struct CollisionObjectFactory;
        friend class PhysicsVehicle;

    public:
        /**
         * @see PhysicsCollisionObject#getType
         */
        /** The collision object type of this class: getType() returns it, and setCollisionObject<T> creates it. */
        static constexpr PhysicsCollisionObject::Type kType = PhysicsCollisionObject::VEHICLE_WHEEL;

        /** @copydoc PhysicsCollisionObject::getType */
        [[nodiscard]] PhysicsCollisionObject::Type getType() const noexcept override {
            return kType;
        }

        /** @copydoc PhysicsCollisionObject::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<PhysicsVehicleWheel>() || PhysicsCollisionObject::isKindOf(type);
        }

        /**
         * Operation not supported. Use host vehicle's setEnabled() instead.
         */
        void setEnabled(bool enable) noexcept;

        /**
         * Apply this wheel's world transform to the specified node.
         * Useful for updating the specified visual node with the current
         * transform.
         *
         * @param node the node to be transformed; (typically a visual
         * representation of this wheel).
         */
        void transform(Scenes::Node* node) const noexcept;

        /**
         * Returns true if this wheel is steerable, false otherwise.
         *
         * @return true if this wheel is steerable, false otherwise.
         */
        [[nodiscard]] bool isSteerable() const noexcept;

        /**
         * Sets whether this wheel is steerable.
         *
         * @param steerable true if this wheel is steerable, false otherwise.
         */
        void setSteerable(bool steerable) noexcept;

        /**
         * Gets direction of strut extension, in chassis space.
         *
         * @param wheelDirection address of where to store the result.
         */
        void getWheelDirection(Math::Vector3* wheelDirection) const noexcept;

        /**
         * Sets direction of strut extension, in chassis space.
         *
         * @param wheelDirection direction of strut extension.
         */
        void setWheelDirection(const Math::Vector3& wheelDirection) noexcept;

        /**
         * Gets direction of axle (the spin axis), in chassis space.
         *
         * @param wheelAxle address of where to store the result.
         */
        void getWheelAxle(Math::Vector3* wheelAxle) const noexcept;

        /**
         * Sets direction of axle (the spin axis), in chassis space.
         *
         * @param wheelAxle direction of axle (the spin axis).
         */
        void setWheelAxle(const Math::Vector3& wheelAxle) noexcept;

        /**
         * Gets offset from the default strut connection point.
         * The default strut connection point is determined from the position
         * of the wheel node relative to the chassis node, and uses the
         * specified value for strut rest length to locate the connection
         * point above it (i.e., in the specified direction of strut
         * compression).
         * Any non-zero strut connection offset acts as a delta from the
         * computed default.
         *
         * @param strutConnectionOffset address of where to store the result.
         */
        void getStrutConnectionOffset(Math::Vector3* strutConnectionOffset) const noexcept;

        /**
         * Sets offset from the default strut connection point.
         * The default strut connection point is determined from the position
         * of the wheel node relative to the chassis node, and uses the
         * specified value for strut rest length to locate the connection
         * point above it (i.e., in the specified direction of strut
         * compression).
         * Any non-zero strutConnectionOffset acts as a delta from the
         * computed default.
         *
         * @param strutConnectionOffset offset from the default strut connection
         *     point.
         */
        void setStrutConnectionOffset(const Math::Vector3& strutConnectionOffset) noexcept;

        /**
         * Gets the strut rest length.
         *
         * @return the strut rest length.
         */
        [[nodiscard]] float getStrutRestLength() const noexcept;

        /**
         * Sets the strut rest length.
         *
         * @param strutRestLength the strut rest length.
         */
        void setStrutRestLength(float strutRestLength) noexcept;

        /**
         * Gets the maximum strut travel.
         *
         * @return the maximum strut travel.
         */
        [[nodiscard]] float getStrutTravelMax() const noexcept;

        /**
         * Sets the maximum strut travel.
         *
         * @param strutTravelMax the maximum strut travel.
         */
        void setStrutTravelMax(float strutTravelMax) noexcept;

        /**
         * Gets the strut stiffness, normalized to chassis mass.
         *
         * @return the strut stiffness, normalized to chassis mass.
         */
        [[nodiscard]] float getStrutStiffness() const noexcept;

        /**
         * Sets the strut stiffness, normalized to chassis mass.
         *
         * @param strutStiffness the strut stiffness, normalized to chassis mass.
         */
        void setStrutStiffness(float strutStiffness) noexcept;

        /**
         * Gets strut damping under compression, normalized to chassis mass.
         *
         * @return strut damping under compression, normalized to chassis mass.
         */
        [[nodiscard]] float getStrutDampingCompression() const noexcept;

        /**
         * Sets strut damping under compression, normalized to chassis mass.
         *
         * @param strutDampingCompression strut damping under compression, normalized to chassis mass.
         */
        void setStrutDampingCompression(float strutDampingCompression) noexcept;

        /**
         * Gets strut damping under relaxation, normalized to chassis mass.
         *
         * @return strut damping under relaxation, normalized to chassis mass.
         */
        [[nodiscard]] float getStrutDampingRelaxation() const noexcept;

        /**
         * Sets strut damping under relaxation, normalized to chassis mass.
         *
         * @param strutDampingRelaxation strut damping under relaxation, normalized to chassis mass.
         */
        void setStrutDampingRelaxation(float strutDampingRelaxation) noexcept;

        /**
         * Gets the maximum strut force.
         *
         * @return the maximum strut force.
         */
        [[nodiscard]] float getStrutForceMax() const noexcept;

        /**
         * Sets the maximum strut force.
         *
         * @param strutForceMax the maximum strut force.
         */
        void setStrutForceMax(float strutForceMax) noexcept;

        /**
         * Gets the breakout friction.
         *
         * @return the breakout friction.
         */
        [[nodiscard]] float getFrictionBreakout() const noexcept;

        /**
         * Sets the breakout friction.
         *
         * @param frictionBreakout the breakout friction.
         */
        void setFrictionBreakout(float frictionBreakout) noexcept;

        /**
         * Gets the wheel radius.
         *
         * @return the wheel radius.
         */
        [[nodiscard]] float getWheelRadius() const noexcept;

        /**
         * Sets the wheel radius.
         *
         * @param wheelRadius the wheel radius.
         */
        void setWheelRadius(float wheelRadius) noexcept;

        /**
         * Gets roll influence which determines how side friction affects chassis roll.
         *
         * @return roll influence, normalized factor.
         */
        [[nodiscard]] float getRollInfluence() const noexcept;

        /**
         * Sets roll influence which determines how side friction affects chassis roll.
         *
         * @param rollInfluence roll influence, normalized factor.
         */
        void setRollInfluence(float rollInfluence) noexcept;

        /**
         * Creates a vehicle wheel based on some 'safe' defaults.
         * Also, traverse up the scene graph until we find the first common ancestor with another node
         * of collision type VEHICLE and add ourself as a wheel onto that vehicle. This assumes that the
         * VEHICLE comes before the VEHICLE_WHEEL in the ".scene" (properties) file.
         *
         * @param key Only the wheel's own factories and setCollisionObject can make it.
         * @param node The node to create a vehicle wheel for.
         */
        PhysicsVehicleWheel(Core::FactoryKey<PhysicsVehicleWheel, CollisionObjectFactory> key,
                            PhysicsController& controller, Scenes::Node* node) noexcept;

        /**
         * Destructor.
         */
        ~PhysicsVehicleWheel() override;

    protected:
        /**
         * @see PhysicsCollisionObject::getCollisionObject
         */
        [[nodiscard]] btCollisionObject* getCollisionObject() const noexcept override;

    private:
        /**
         * Private copy constructor to prevent copying.
         */
        PhysicsVehicleWheel(const PhysicsVehicleWheel& src) noexcept;

        /**
         * Private copy assignment operator.
         */
        PhysicsVehicleWheel& operator=(const PhysicsVehicleWheel&) = delete;

        /**
         * Creates a vehicle wheel physics object from the specified properties object.
         * Also, traverse up the scene graph until we find the first common ancestor with another node
         * of collision type VEHICLE and add ourself as a wheel onto that vehicle. This assumes that the
         * VEHICLE comes before the VEHICLE_WHEEL in the ".scene" (properties) file.
         *
         * @param node The node to create a wheel for; note that the node must have
         *      a model attached to it prior to creating a vehicle wheel for it.
         * @param properties The properties object defining the vehicle wheel (must have type equal to
         * 'VEHICLE_WHEEL').
         * @return The newly created wheel, or <code>nullptr</code> if the vehicle wheel failed to load.
         */
        [[nodiscard]] static std::shared_ptr<PhysicsVehicleWheel> create(PhysicsController& controller,
                                                                         Scenes::Node* node,
                                                                         Scenes::Properties* properties) noexcept;

        /**
         * Traverse up the visual scene graph. Upon finding the first ancestor node with an
         * advertised descendant of collision type VEHICLE, add this wheel onto the vehicle.
         */
        // Note: Currently this method is silent on failure to find a host.
        void findAncestorAndBind() noexcept;

        /**
         * Depth-first search for the first vehicle starting from the specified node.
         *
         * @param node the starting node for the recursive search.
         */
        [[nodiscard]] PhysicsVehicle* findVehicle(Scenes::Node* node) noexcept;

        /**
         * Sets the host vehicle for this wheel.
         *
         * @param host the host vehicle.
         * @param indexInHost the index of this wheel within the host vehicle.
         */
        void setHost(PhysicsVehicle* host, unsigned int indexInHost) noexcept;

        /**
         * Adds this wheel to the specified Bullet vehicle.
         *
         * @param vehicle Bullet vehicle to add self to.
         */
        void addToVehicle(btRaycastVehicle* vehicle) noexcept;

        /**
         * Update state of this wheel, per frame.
         *
         * @param elapsedTime The elapsed game time.
         */
        void update(float elapsedTime) noexcept;

        /**
         * Computes the default strut connection point for
         * this wheel.
         * The default strut connection point is determined from the position
         * of the wheel node relative to the chassis node, and uses the
         * specified value for maximum strut travel to locate the connection
         * point above it (i.e., in the specified direction of strut
         * compression).
         *
         * @param result where to store the result.
         */
        void getConnectionDefault(Math::Vector3* result) const noexcept;

        /**
         * Get wheel position at bind time relative to chassis.
         *
         * @param result where to store the result.
         */
        void getWheelPos(Math::Vector3* result) const noexcept;

        PhysicsVehicle* _host;
        unsigned int _indexInHost;
        Math::Vector3 _initialOffset;
        Math::Vector3 _positionDelta;
        Math::Quaternion _orientation;
    };

}  // namespace OnePlay::Physics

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
#include <oneplay/core/Flags.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/math/Vector4.h>

namespace OnePlay::Graphics {

    /** What a particle emitter turns with its node's rotation; see IParticlePhysics::setOrbit. */
    enum class Orbit : std::uint8_t {
        POSITION = 1,      ///< New particles' positions.
        VELOCITY = 2,      ///< New particles' velocities.
        ACCELERATION = 4,  ///< New particles' accelerations.
    };

    /** A set of Orbit flags: Orbit::POSITION | Orbit::VELOCITY. */
    using Orbits = Core::Flags<Orbit>;

    //----------------------------------------------------------------------------
    [[nodiscard]] constexpr Orbits operator|(Orbit a, Orbit b) noexcept {
        return Orbits(a) | b;
    }

    /**
     * Interface for particle physics/motion properties.
     *
     * This interface follows the Interface Segregation Principle by separating
     * physics/motion configuration from emission control and rendering concerns.
     *
     * Clients that need to configure particle physics (velocity, acceleration, rotation)
     * can depend on this interface without coupling to full ParticleEmitter functionality.
     */
    class IParticlePhysics {
    public:
        /**
         * Destroys the interface.
         */
        virtual ~IParticlePhysics() = default;

        // Position properties

        /**
         * Sets the initial position and position variance of new particles.
         *
         * @param position The initial position of new particles.
         * @param positionVariance The amount of variance allowed in the initial position.
         */
        virtual void setPosition(const Math::Vector3& position, const Math::Vector3& positionVariance) noexcept = 0;

        /**
         * Gets the position of new particles, relative to the emitter's transform.
         *
         * @return The position of new particles.
         */
        [[nodiscard]] virtual const Math::Vector3& getPosition() const noexcept = 0;

        /**
         * Gets the position variance of new particles.
         *
         * @return The position variance of new particles.
         */
        [[nodiscard]] virtual const Math::Vector3& getPositionVariance() const noexcept = 0;

        /**
         * Sets whether positions are generated within an ellipsoidal domain.
         *
         * @param ellipsoid Whether to use ellipsoidal domain for initial positions.
         */
        virtual void setEllipsoid(bool ellipsoid) noexcept = 0;

        /**
         * Determines whether positions are generated within an ellipsoidal domain.
         *
         * @return true if ellipsoid mode is enabled, false otherwise.
         */
        [[nodiscard]] virtual bool isEllipsoid() const noexcept = 0;

        // Velocity properties

        /**
         * Sets the base velocity of new particles and its variance.
         *
         * @param velocity The initial velocity of new particles.
         * @param velocityVariance The amount of variance allowed in the initial velocity.
         */
        virtual void setVelocity(const Math::Vector3& velocity, const Math::Vector3& velocityVariance) noexcept = 0;

        /**
         * Gets the initial velocity of new particles.
         *
         * @return The initial velocity of new particles.
         */
        [[nodiscard]] virtual const Math::Vector3& getVelocity() const noexcept = 0;

        /**
         * Gets the initial velocity variance of new particles.
         *
         * @return The initial velocity variance of new particles.
         */
        [[nodiscard]] virtual const Math::Vector3& getVelocityVariance() const noexcept = 0;

        // Acceleration properties

        /**
         * Sets the base acceleration vector and its allowed variance.
         *
         * @param acceleration The base acceleration vector of emitted particles.
         * @param accelerationVariance The variance allowed in the acceleration.
         */
        virtual void setAcceleration(const Math::Vector3& acceleration,
                                     const Math::Vector3& accelerationVariance) noexcept = 0;

        /**
         * Gets the base acceleration vector of particles.
         *
         * @return The base acceleration vector of particles.
         */
        [[nodiscard]] virtual const Math::Vector3& getAcceleration() const noexcept = 0;

        /**
         * Gets the variance of acceleration of particles.
         *
         * @return The variance of acceleration of particles.
         */
        [[nodiscard]] virtual const Math::Vector3& getAccelerationVariance() const noexcept = 0;

        // Rotation properties

        /**
         * Sets the per-particle rotation speed range.
         *
         * @param speedMin The minimum rotation speed (per particle).
         * @param speedMax The maximum rotation speed (per particle).
         */
        virtual void setRotationPerParticle(float speedMin, float speedMax) noexcept = 0;

        /**
         * Gets the minimum rotation speed of each emitted particle.
         *
         * @return The minimum rotation speed of each emitted particle.
         */
        [[nodiscard]] virtual float getRotationPerParticleSpeedMin() const noexcept = 0;

        /**
         * Gets the maximum rotation speed of each emitted particle.
         *
         * @return The maximum rotation speed of each emitted particle.
         */
        [[nodiscard]] virtual float getRotationPerParticleSpeedMax() const noexcept = 0;

        /**
         * Sets the rotation axis in world space around which all particles will spin.
         *
         * @param speedMin The minimum rotation speed of emitted particles.
         * @param speedMax The maximum rotation speed of emitted particles.
         * @param axis The base rotation axis of emitted particles.
         * @param axisVariance The variance of the rotation axis.
         */
        virtual void setRotation(float speedMin, float speedMax, const Math::Vector3& axis,
                                 const Math::Vector3& axisVariance) noexcept = 0;

        /**
         * Gets the minimum rotation speed of emitted particles.
         *
         * @return The minimum rotation speed.
         */
        [[nodiscard]] virtual float getRotationSpeedMin() const noexcept = 0;

        /**
         * Gets the maximum rotation speed of emitted particles.
         *
         * @return The maximum rotation speed.
         */
        [[nodiscard]] virtual float getRotationSpeedMax() const noexcept = 0;

        /**
         * Gets the base rotation axis of emitted particles.
         *
         * @return The base rotation axis.
         */
        [[nodiscard]] virtual const Math::Vector3& getRotationAxis() const noexcept = 0;

        /**
         * Gets the variance of the rotation axis.
         *
         * @return The variance of the rotation axis.
         */
        [[nodiscard]] virtual const Math::Vector3& getRotationAxisVariance() const noexcept = 0;

        // Orbit properties

        /**
         * Sets which vector properties are rotated by the node's rotation matrix:
         * setOrbit(Orbit::POSITION | Orbit::VELOCITY).
         *
         * @param orbit The properties to rotate; none by default.
         */
        virtual void setOrbit(Orbits orbit) noexcept = 0;

        /**
         * Whether new particle positions are rotated by the node's rotation matrix.
         *
         * @return True if orbiting positions, false otherwise.
         */
        [[nodiscard]] virtual bool getOrbitPosition() const noexcept = 0;

        /**
         * Whether new particle velocities are rotated by the node's rotation matrix.
         *
         * @return True if orbiting velocities, false otherwise.
         */
        [[nodiscard]] virtual bool getOrbitVelocity() const noexcept = 0;

        /**
         * Whether new particle accelerations are rotated by the node's rotation matrix.
         *
         * @return True if orbiting accelerations, false otherwise.
         */
        [[nodiscard]] virtual bool getOrbitAcceleration() const noexcept = 0;
    };

}  // namespace OnePlay::Graphics

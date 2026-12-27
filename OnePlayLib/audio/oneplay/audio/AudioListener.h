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
#include <oneplay/math/Transform.h>
#include <oneplay/math/Vector3.h>
#include <oneplay/renderer/Camera.h>

#include <span>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Audio {

    /**
     * Defines an audio listener in 3D space.
     *
     * The audio listener represents where you are listening from.
     * In a 3D scene this is usually the active camera.
     *
     * @see Scene::bindAudioListenerToCamera
     */
    class AudioListener {
        friend class AudioController;
        friend class Framework::Game;

    public:
        /**
         * Gets the single instance of the audio listener.
         *
         * @return The single instance of the audio listener.
         */
        [[nodiscard]] static AudioListener* getInstance() noexcept;

        /**
         * Gets the current position of the audio listener.
         *
         * @return The position of the audio listener
         */
        [[nodiscard]] const Math::Vector3& getPosition() const noexcept {
            return _position;
        }

        /**
         * Sets the position of the audio source.
         *
         * @param position The position to set the listener to.
         */
        void setPosition(const Math::Vector3& position) noexcept {
            _position = position;
        };

        /**
         * Sets the position of the audio source.
         *
         * @param x The x coordinate of the position.
         * @param y The y coordinate of the position.
         * @param z The z coordinate of the position.
         */
        void setPosition(float x, float y, float z) noexcept {
            _position.set(x, y, z);
        }

        /**
         * Returns the gain of the audio listener.
         *
         * @return The gain of the audio listener.
         */
        [[nodiscard]] float getGain() const noexcept {
            return _gain;
        }

        /**
         * Sets the gain/volume of the audio listener.
         *
         * @param gain The gain/volume of the listener.
         */
        void setGain(float gain) noexcept {
            _gain = gain;
        }

        /**
         * Gets the velocity of the audio source.
         *
         * @return The velocity as a vector.
         */
        [[nodiscard]] const Math::Vector3& getVelocity() const noexcept {
            return _velocity;
        }

        /**
         * Sets the velocity of the audio source
         *
         * @param velocity A vector representing the velocity.
         */
        void setVelocity(const Math::Vector3& velocity) noexcept {
            _velocity = velocity;
        }

        /**
         * Sets the velocity of the audio source
         *
         * @param x The x coordinate of the velocity.
         * @param y The y coordinate of the velocity.
         * @param z The z coordinate of the velocity.
         */
        void setVelocity(float x, float y, float z) noexcept {
            _velocity.set(x, y, z);
        }

        /**
         * Gets the orientation of the audio listener as 6 floats:
         * forward.x, forward.y, forward.z, up.x, up.y, up.z.
         *
         * @return The 6 orientation float values.
         */
        [[nodiscard]] std::span<const float, 6> getOrientation() const noexcept {
            return std::span<const float, 6>(_orientation[0].data(), 6);
        }

        /**
         * Gets the forward orientation vector of the audio listener.
         *
         * @return The forward vector.
         */
        [[nodiscard]] const Math::Vector3& getOrientationForward() const noexcept {
            return _orientation[0];
        }

        /**
         * Gets the up orientation vector of the audio listener.
         *
         * @return The up vector.
         */
        [[nodiscard]] const Math::Vector3& getOrientationUp() const noexcept {
            return _orientation[1];
        }

        /**
         * Sets the orientation of the audio listener.
         *
         * @param forward The forward vector.
         * @param up The up vector.
         */
        void setOrientation(const Math::Vector3& forward, const Math::Vector3& up) noexcept;

        /**
         * Sets the orientation of the audio listener.
         *
         * @param forwardX The x coordinate of the forward vector.
         * @param forwardY The y coordinate of the forward vector.
         * @param forwardZ The z coordinate of the forward vector.
         * @param upX The x coordinate of the up vector.
         * @param upY The y coordinate of the up vector.
         * @param upZ The z coordinate of the up vector.
         */
        void setOrientation(float forwardX, float forwardY, float forwardZ, float upX, float upY, float upZ) noexcept;

        /**
         * Gets the camera currently associated with the audio listener.
         *
         * @return camera The camera currently associated with the audio listener.
         */
        [[nodiscard]] Renderer::Camera* getCamera() const noexcept {
            return _camera.get();
        }

        /**
         * Sets the camera that is associated with the audio listener. This should usually be the current camera.
         *
         * @param camera The camera that is associated with the audio listener, or nullptr. The listener
         * shares it, and takes the position of its node, if it has one.
         */
        void setCamera(const Renderer::CameraPtr& camera) noexcept;

        /**
         * Constructor.
         */
        AudioListener() = default;

        /**
         * Destructor.
         */
        ~AudioListener();

    private:
        /** Called when the camera it follows changes. */
        void cameraChanged(Renderer::Camera* camera) noexcept;

        float _gain{1.0f};
        Math::Vector3 _position;
        Math::Vector3 _velocity;
        Math::Vector3 _orientation[2];
        Renderer::CameraPtr _camera;

        Core::ScopedConnection _cameraChanged;  // To the camera's onChanged.
    };

}  // namespace OnePlay::Audio

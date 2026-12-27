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
#include <oneplay/audio/AudioController.h>
#include <oneplay/audio/AudioListener.h>
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Node.h>

using namespace OnePlay::Framework;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Audio {

    //----------------------------------------------------------------------------
    AudioListener::~AudioListener() {
        // Call setCamera() to release camera and cause transform listener
        // to be removed.
        setCamera(nullptr);
    }

    //----------------------------------------------------------------------------
    AudioListener* AudioListener::getInstance() noexcept {
        // Scenes change cameras without a game too, in tools and tests.
        if (!Game::hasInstance())
            return nullptr;
        AudioController* controller = Game::getInstance()->getModule<AudioController>();
        return controller ? controller->getListener() : nullptr;
    }

    //----------------------------------------------------------------------------
    void AudioListener::setOrientation(const Vector3& forward, const Vector3& up) noexcept {
        _orientation[0].x = forward.x;
        _orientation[0].y = forward.y;
        _orientation[0].z = forward.z;

        _orientation[1].x = up.x;
        _orientation[1].y = up.y;
        _orientation[1].z = up.z;
    }

    //----------------------------------------------------------------------------
    void AudioListener::setOrientation(float forwardX, float forwardY, float forwardZ, float upX, float upY,
                                       float upZ) noexcept {
        _orientation[0].set(forwardX, forwardY, forwardZ);
        _orientation[1].set(upX, upY, upZ);
    }

    //----------------------------------------------------------------------------
    void AudioListener::setCamera(const CameraPtr& camera) noexcept {
        if (_camera == camera)
            return;

        _camera = camera;
        _cameraChanged.disconnect();
        if (!_camera)
            return;

        _cameraChanged = _camera->onChanged.connect<&AudioListener::cameraChanged>(*this);
        // Take the camera's position now, rather than at its next change.
        cameraChanged(_camera.get());
    }

    //----------------------------------------------------------------------------
    void AudioListener::cameraChanged(Camera* camera) noexcept {
        // Only the listener's own camera is connected.
        assert(camera == _camera.get());

        Node* node = camera->getNode();
        if (node) {
            setPosition(node->getTranslationWorld());
            Vector3 up = node->getWorldMatrix().getUpVector();
            setOrientation(node->getForwardVectorWorld(), up);
        } else {
            setPosition(Vector3::zero());
            setOrientation(Vector3::unitY(), -Vector3::unitZ());
        }
    }

}  // namespace OnePlay::Audio

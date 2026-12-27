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
#include <oneplay/audio/AudioModule.h>
#include <oneplay/audio/AudioSource.h>
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/Scene.h>
#include <oneplay/scenes/SceneLoader.h>

using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::Audio {

    //----------------------------------------------------------------------------
    /** Keeps the audio listener on the active camera of a scene that binds it (the default). */
    static void followActiveCamera(Scene& scene, Camera* previous, const CameraPtr& current) noexcept {
        AudioListener* listener = AudioListener::getInstance();
        if (!listener)
            return;
        if (previous && listener->getCamera() == previous)
            listener->setCamera(nullptr);
        if (current && scene.isAudioListenerBoundToCamera())
            listener->setCamera(current);
    }

    //----------------------------------------------------------------------------
    void registerModule(Framework::Game& game) noexcept {
        game.addModule(std::make_unique<AudioController>());
        Scene::addActiveCameraObserver(&followActiveCamera);
        SceneLoader::addNodePropertyLoader(
            {.name = "audio",
             .load = [](Node& node, Properties& definition, const SceneLoader::NodePropertyContext&) noexcept {
                 // A sound that does not load (the error is logged) leaves the node silent.
                 if (Core::Result<AudioSourcePtr> source = AudioSource::create(&definition))
                     node.addComponent(*std::move(source));
             }});
    }

}  // namespace OnePlay::Audio

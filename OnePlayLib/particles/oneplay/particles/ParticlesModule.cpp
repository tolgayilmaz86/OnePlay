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
#include <oneplay/particles/ParticleEmitter.h>
#include <oneplay/particles/ParticlesModule.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/SceneLoader.h>

using namespace OnePlay::Scenes;

namespace OnePlay::Particles {

    //----------------------------------------------------------------------------
    void registerModule(Framework::Game& game) noexcept {
        SceneLoader::addNodePropertyLoader(
            {.name = "particle",
             .load = [](Node& node, Properties& definition, const SceneLoader::NodePropertyContext&) noexcept {
                 node.setDrawable(ParticleEmitter::create(&definition));
             }});
    }

}  // namespace OnePlay::Particles

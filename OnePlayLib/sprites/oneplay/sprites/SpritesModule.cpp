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
#include <oneplay/scenes/Node.h>
#include <oneplay/scenes/SceneLoader.h>
#include <oneplay/sprites/Sprite.h>
#include <oneplay/sprites/SpritesModule.h>
#include <oneplay/sprites/TileSet.h>

using namespace OnePlay::Scenes;

namespace OnePlay::Sprites {

    //----------------------------------------------------------------------------
    void registerModule(Framework::Game& game) noexcept {
        SceneLoader::addNodePropertyLoader(
            {.name = "sprite",
             .load = [](Node& node, Properties& definition, const SceneLoader::NodePropertyContext&) noexcept {
                 node.setDrawable(Sprite::create(&definition));
             }});
        SceneLoader::addNodePropertyLoader(
            {.name = "tileset",
             .load = [](Node& node, Properties& definition, const SceneLoader::NodePropertyContext&) noexcept {
                 node.setDrawable(TileSet::create(&definition));
             }});
    }

}  // namespace OnePlay::Sprites

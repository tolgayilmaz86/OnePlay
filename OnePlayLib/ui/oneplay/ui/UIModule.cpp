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
#include <oneplay/framework/Game.h>
#include <oneplay/scenes/SceneLoader.h>
#include <oneplay/ui/Text.h>
#include <oneplay/ui/UIController.h>
#include <oneplay/ui/UIModule.h>

using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    void registerModule(Framework::Game& game) noexcept {
        game.addModule(std::make_unique<UIController>());

        SceneLoader::addNodePropertyLoader(
            {.name = "text",
             .load = [](Node& node, Properties& definition, const SceneLoader::NodePropertyContext&) noexcept {
                 node.setDrawable(Text::create(&definition));
             }});
    }

}  // namespace OnePlay::UI

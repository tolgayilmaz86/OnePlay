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

// Every engine header, and every module's names without their namespace. The samples use this to
// stay short; a game would include and name only what it uses.
#include <oneplay/OnePlay.h>

// The optional modules' namespaces, declared so the using-directives below also compile in a build
// that leaves a module out.
namespace OnePlay::AI {}

namespace OnePlay::Animations {}

namespace OnePlay::Audio {}

namespace OnePlay::Gamepads {}

namespace OnePlay::Particles {}

namespace OnePlay::Physics {}

namespace OnePlay::Sprites {}

namespace OnePlay::Terrains {}

namespace OnePlay::UI {}

using namespace OnePlay;
using namespace OnePlay::AI;
using namespace OnePlay::Animations;
using namespace OnePlay::Audio;
using namespace OnePlay::Core;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Particles;
using namespace OnePlay::Physics;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;
using namespace OnePlay::Sprites;
using namespace OnePlay::Terrains;
using namespace OnePlay::UI;
using namespace OnePlay::Utils;
using namespace OnePlay::Literals;

namespace SampleSupport {
    LOG_DECLARE_MODULE(Samples);
}  // namespace SampleSupport

/**
 * Returns the value of a Result that a sample cannot run without, such as its scene, or ends the
 * program if
 * there is none. What happened was logged already, where it failed.
 *
 * The engine returns errors and never decides
 * to end the program over a missing or broken file; a
 * game decides which of its files it can do without. The samples
 * need all of theirs.
 *
 *     _scene = required(Scene::load("res/common/box.gpb"), "the box scene");
 *
 * @param
 * result The Result to take the value from.
 * @param what What the value is, for the message.
 */
template <typename T>
[[nodiscard]] T
required(OnePlay::Core::Result<T> result, std::string_view what) noexcept {
    if (!result)
        SampleSupport::Log::Fatal("The sample cannot run without {} ({}).", what, result.error());
    return *std::move(result);
}

#if __has_include(<oneplay/ui/Control.h>)
/**
 * Returns the signal a control sends an event on. The value and text events are on the control
 * types that send them, so asking a plain Control, or a Button, for ValueChanged does not compile.
 */
template <Control::Event kEvent, typename T>
[[nodiscard]] auto&
signalOf(T& control) noexcept {
    using enum Control::Event;
    if constexpr (kEvent == Press)
        return control.onPress;
    else if constexpr (kEvent == Release)
        return control.onRelease;
    else if constexpr (kEvent == Click)
        return control.onClick;
    else if constexpr (kEvent == ValueChanged)
        return control.onValueChanged;
    else if constexpr (kEvent == TextChanged)
        return control.onTextChanged;
    else if constexpr (kEvent == Activated)
        return control.onActivated;
    else if constexpr (kEvent == FocusGained)
        return control.onFocusGained;
    else
        return control.onFocusLost;
}

/**
 * Calls handler.controlEvent(control, event) when the control sends the event, for as long as the
 * returned connection lives.
 *
 * The samples handle the events of all their controls in one function. A game would rather connect
 * each signal to its own function: _playClicked = playButton->onClick.connect<&Menu::play>(*this).
 *
 * @tparam kEvent The event to listen to.
 * @param control The control, as its own type for ValueChanged, TextChanged and Activated.
 * @param handler The object with controlEvent(Control*, Control::Event).
 */
template <Control::Event kEvent, typename T, typename Handler>
[[nodiscard]] ScopedConnection
listen(T& control, Handler& handler) noexcept {
    return signalOf<kEvent>(control).connect(handler, [](Handler& target, auto* sender) noexcept {
        target.controlEvent(sender, kEvent);
    });
}
#endif

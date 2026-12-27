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

// Each control type has the signals it sends: a button has no value, so it has no onValueChanged,
// and listening for one does not compile. A plain Control has none either; get the control as its
// type with Container::getControl<T>.
// expect-error: C2039|has no member|no member named

#include <oneplay/Base.h>
#include <oneplay/ui/Button.h>
#include <oneplay/ui/Slider.h>

using OnePlay::Core::ScopedConnection;
using OnePlay::UI::Button;
using OnePlay::UI::Slider;

struct Mixer {
    void changed(Slider*) noexcept {}

    void clicked(OnePlay::UI::Control*) noexcept {}

    ScopedConnection connection;
};

//----------------------------------------------------------------------------
void
listen(Button& button, Slider& slider, Mixer& mixer) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    mixer.connection = button.onValueChanged.connect<&Mixer::changed>(mixer);
#else
    mixer.connection = slider.onValueChanged.connect<&Mixer::changed>(mixer);
    mixer.connection = button.onClick.connect<&Mixer::clicked>(mixer);
#endif
}

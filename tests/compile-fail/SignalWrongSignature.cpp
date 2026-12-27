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

// A function whose parameters do not match what the signal passes cannot be connected to it.
// expect-error: C2672|C7602|C2783|no matching|constraints not satisfied

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

using OnePlay::Core::ScopedConnection;
using OnePlay::Core::Signal;

struct Slider {
    Signal<Slider, float> onValueChanged;
};

struct Menu {
    void volumeChanged(float) noexcept {}

    void nameChanged(const char*) noexcept {}

    ScopedConnection connection;
};

//----------------------------------------------------------------------------
void
listen(Slider& slider, Menu& menu) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    menu.connection = slider.onValueChanged.connect<&Menu::nameChanged>(menu);
#else
    menu.connection = slider.onValueChanged.connect<&Menu::volumeChanged>(menu);
#endif
}

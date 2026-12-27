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

// A connection that is not kept would be destroyed at once and never called, so ignoring the
// connection that connect returns does not compile.
// expect-error: C4834|unused-result|nodiscard

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

using OnePlay::Core::ScopedConnection;
using OnePlay::Core::Signal;

struct Button {
    Signal<Button, int> onClick;
};

struct Menu {
    void clicked(int) noexcept {}

    ScopedConnection connection;
};

//----------------------------------------------------------------------------
void
listen(Button& button, Menu& menu) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    button.onClick.connect<&Menu::clicked>(menu);
#else
    menu.connection = button.onClick.connect<&Menu::clicked>(menu);
#endif
}

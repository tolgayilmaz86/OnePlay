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

// Only the class that owns a signal may emit it; anyone may connect to it.
// expect-error: C2248|private|inaccessible

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

using OnePlay::Core::Signal;

class Button {
public:
    Signal<Button, int> onClick;

    void click() noexcept {
        onClick.emit(1);
    }
};

//----------------------------------------------------------------------------
void
fakeClick(Button& button) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    button.onClick.emit(1);
#else
    button.click();
#endif
}

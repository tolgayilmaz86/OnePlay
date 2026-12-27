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

// Draws text with the package's font and shaders for a few frames, then exits: with 0 if
// everything it needs is there, and with 1 if not.

#include <oneplay/OnePlay.h>

using namespace OnePlay;

class PackageTest final : public Framework::Game {
    void initialize() noexcept override {
        _font = UI::Font::create("res/ui/roboto.gpb").value_or(nullptr);
        const bool hasModules = getModule<Physics::PhysicsController>() && getModule<Audio::AudioController>() &&
                                getModule<UI::UIController>();
        if (!_font || !hasModules)
            exit(1);
    }

    void finalize() noexcept override {
        _font.reset();
    }

    void update(float elapsedTime) noexcept override {
        if (++_frames == 10)
            exit(0);
    }

    void render(float elapsedTime) noexcept override {
        clear(CLEAR_COLOR_DEPTH, Math::Vector4(0.1f, 0.1f, 0.1f, 1.0f), 1.0f, 0);
        if (!_font)
            return;
        _font->start();
        _font->drawText(kVersion, 20, 20, Math::Vector4::one(), 40);
        _font->finish();
    }

    std::shared_ptr<UI::Font> _font;
    int _frames{0};
};

PackageTest game;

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
#include "BasketMasterGame.h"

#include "CourtScreen.h"
#include "MenuScreen.h"

// The engine runs the one Game object there is.
BasketMasterGame game;

static constexpr const char* kSplashImage = "res/png/splash.png";
static constexpr unsigned long kSplashMilliseconds = 1000L;

//----------------------------------------------------------------------------
BasketMasterGame::BasketMasterGame() noexcept = default;

//----------------------------------------------------------------------------
BasketMasterGame::~BasketMasterGame() = default;

//----------------------------------------------------------------------------
void
BasketMasterGame::showScreen(Screen screen) noexcept {
    _nextScreen = screen;
}

//----------------------------------------------------------------------------
Gamepad*
BasketMasterGame::getVirtualGamepad() const noexcept {
    // The engine lists on-screen gamepads before physical ones.
    Gamepad* gamepad = getGamepad(0, false);
    return (gamepad && gamepad->isVirtual()) ? gamepad : nullptr;
}

//----------------------------------------------------------------------------
bool
BasketMasterGame::isGamepadButtonDown(Gamepad::ButtonMapping button) const noexcept {
    for (unsigned int i = 0; i < getGamepadCount(); ++i) {
        const Gamepad* gamepad = getGamepad(i, false);
        if (gamepad && gamepad->isButtonDown(button))
            return true;
    }
    return false;
}

//----------------------------------------------------------------------------
Vector2
BasketMasterGame::getJoystickPosition() const noexcept {
    for (unsigned int i = 0; i < getGamepadCount(); ++i) {
        const Gamepad* gamepad = getGamepad(i, false);
        if (!gamepad || gamepad->getJoystickCount() == 0)
            continue;

        Vector2 position;
        gamepad->getJoystickValues(0, &position);
        if (!position.isZero())
            return position;
    }
    return Vector2::zero();
}

//----------------------------------------------------------------------------
void
BasketMasterGame::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    if (_court)
        _court->keyEvent(evt, key);
    else if (_menu)
        _menu->keyEvent(evt, key);
}

//----------------------------------------------------------------------------
void
BasketMasterGame::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
    if (_court)
        _court->touchEvent(evt, x, y);
}

//----------------------------------------------------------------------------
bool
BasketMasterGame::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
    if (_court)
        return _court->mouseEvent(evt, x, y);
    return false;
}

//----------------------------------------------------------------------------
void
BasketMasterGame::initialize() noexcept {
    ScreenDisplayer splash;
    splash.run(
        [this]() noexcept {
            drawSplash();
        },
        std::chrono::milliseconds(kSplashMilliseconds));

    setVsync(true);
    _menu = std::make_unique<MenuScreen>(*this);
    _menu->show();
    updateVirtualGamepad();
}

//----------------------------------------------------------------------------
void
BasketMasterGame::finalize() noexcept {
    // The screens hold sounds, which must go before the engine shuts its audio system down.
    _court.reset();
    _menu.reset();
}

//----------------------------------------------------------------------------
void
BasketMasterGame::update(float elapsedTime) noexcept {
    if (_nextScreen != _screen)
        switchScreen();

    if (_court)
        _court->update(elapsedTime);
}

//----------------------------------------------------------------------------
void
BasketMasterGame::render(float elapsedTime) noexcept {
    if (_court)
        _court->render();
    else if (_menu)
        _menu->render();
}

//----------------------------------------------------------------------------
void
BasketMasterGame::switchScreen() noexcept {
    _screen = _nextScreen;
    if (_screen == Screen::COURT) {
        _menu->hide();
        _court = std::make_unique<CourtScreen>(*this);
    } else {
        // Destroying the court screen also resets the score and removes its physics objects.
        _court.reset();
        _menu->show();
    }
    updateVirtualGamepad();
}

//----------------------------------------------------------------------------
void
BasketMasterGame::updateVirtualGamepad() noexcept {
    Gamepad* gamepad = getVirtualGamepad();
    if (!gamepad)
        return;

    Form* form = VirtualGamepad::getForm(gamepad);
    if (form)
        form->setEnabled(_court && _virtualGamepadOn);
}

//----------------------------------------------------------------------------
void
BasketMasterGame::drawSplash() noexcept {
    clear(CLEAR_COLOR_DEPTH, Vector4(0, 0, 0, 1), 1.0f, 0);
    const auto batch = SpriteBatch::create(kSplashImage);
    batch->start();
    batch->draw(getWidth() * 0.5f, getHeight() * 0.5f, 0.0f, static_cast<float>(getWidth()),
                static_cast<float>(getHeight()), 0.0f, 1.0f, 1.0f, 0.0f, Vector4::one(), true);
    batch->finish();
}

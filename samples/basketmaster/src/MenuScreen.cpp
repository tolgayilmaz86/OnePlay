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
#include "MenuScreen.h"

#include "BasketMasterGame.h"

static constexpr const char* kTitle = "BASKET MASTER";
static constexpr unsigned int kTitleSize = 96;
static constexpr int kTitleTop = 20;
static constexpr const char* kTitleFont = "res/common/baveuse3.gpb";
static constexpr const char* kMusic = "res/common/menu_background_track.ogg";
static constexpr float kMusicGain = 0.3f;
static constexpr const char* kBackgroundImage = "res/png/background.png";

static constexpr float kButtonSize = 140.0f;
static constexpr float kSoundButtonLeft = 200.0f;
static constexpr const char* kPlayImage = "res/png/btn_play_normal.png";
static constexpr const char* kPlayPressedImage = "res/png/btn_play_pressed.png";
static constexpr const char* kExitImage = "res/png/btn_exit_normal.png";
static constexpr const char* kExitPressedImage = "res/png/btn_exit_pressed.png";
static constexpr const char* kSoundOnImage = "res/png/btn_sound_on.png";
static constexpr const char* kSoundOffImage = "res/png/btn_sound_off.png";
static constexpr const char* kGamepadOnImage = "res/png/btn_gamepad_on.png";
static constexpr const char* kGamepadOffImage = "res/png/btn_gamepad_off.png";

//----------------------------------------------------------------------------
MenuScreen::MenuScreen(BasketMasterGame& game) noexcept : _game(game) {
    _titleFont = required(Font::create(kTitleFont), "its font");
    // The menu plays without its music when the music does not load.
    _music = AudioSource::create(kMusic, true).value_or(nullptr);
    if (_music) {
        _music->setLooped(true);
        _music->setGain(kMusicGain);
    }
    _background = SpriteBatch::create(kBackgroundImage);

    const float width = static_cast<float>(_game.getWidth());
    const float height = static_cast<float>(_game.getHeight());
    _form = Form::create("MainMenu", Theme::getDefault()->getEmptyStyle(), Layout::LAYOUT_ABSOLUTE);
    _form->setSize(width, height);
    _form->setPosition(0, 0);
    _form->setScroll(Container::SCROLL_NONE);
    _form->setConsumeInputEvents(true);

    _playButton = addButton("PLAY", kPlayImage);
    _exitButton = addButton("EXIT", kExitImage);
    _soundOnButton = addButton("SOUND_ON", kSoundOnImage);
    _soundOffButton = addButton("SOUND_OFF", kSoundOffImage);
    _gamepadOnButton = addButton("GAMEPAD_ON", kGamepadOnImage);
    _gamepadOffButton = addButton("GAMEPAD_OFF", kGamepadOffImage);

    const float bottomRow = height - kButtonSize;
    _playButton->setPosition((width - kButtonSize) / 2, (height - kButtonSize) / 2);
    _exitButton->setPosition(width - kButtonSize, bottomRow);
    _soundOnButton->setPosition(kSoundButtonLeft, bottomRow);
    _soundOffButton->setPosition(kSoundButtonLeft, bottomRow);
    _gamepadOnButton->setPosition(width / 2 - kButtonSize, bottomRow);
    _gamepadOffButton->setPosition(width / 2 - kButtonSize, bottomRow);
}

//----------------------------------------------------------------------------
MenuScreen::~MenuScreen() = default;

//----------------------------------------------------------------------------
void
MenuScreen::show() noexcept {
    _form->setEnabled(true);
    showToggleButtons();
    if (_music && _game.isSoundOn())
        _music->play();
}

//----------------------------------------------------------------------------
void
MenuScreen::hide() noexcept {
    _form->setEnabled(false);
    if (_music)
        _music->stop();
}

//----------------------------------------------------------------------------
void
MenuScreen::render() noexcept {
    _game.clear(Game::CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);

    const float width = static_cast<float>(_game.getWidth());
    const float height = static_cast<float>(_game.getHeight());
    _background->start();
    _background->draw(0.0f, 0.0f, 0.0f, width, height, 0.0f, 1.0f, 1.0f, 0.0f, Vector4::one());
    _background->finish();

    _form->draw();

    unsigned int titleWidth = 0;
    unsigned int titleHeight = 0;
    _titleFont->measureText(kTitle, kTitleSize, &titleWidth, &titleHeight);
    _titleFont->start();
    _titleFont->drawText(kTitle, static_cast<int>((width - titleWidth) / 2), kTitleTop, Vector4(1.0f, 1.0f, 0.0f, 1.0f),
                         kTitleSize);
    _titleFont->finish();
}

//----------------------------------------------------------------------------
void
MenuScreen::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    if (evt == Keyboard::KEY_PRESS && key == Keyboard::KEY_ESCAPE)
        _game.exit();
}

//----------------------------------------------------------------------------
void
MenuScreen::controlEvent(Control* control, Control::Event evt) noexcept {
    const std::string& id = control->getId();
    if (id == _playButton->getId()) {
        _playButton->setImage(evt == Control::Event::Press ? kPlayPressedImage : kPlayImage);
        if (evt == Control::Event::Release)
            _game.showScreen(BasketMasterGame::Screen::COURT);
    } else if (id == _exitButton->getId()) {
        _exitButton->setImage(evt == Control::Event::Press ? kExitPressedImage : kExitImage);
        if (evt == Control::Event::Release)
            _game.exit();
    } else if (evt != Control::Event::Press) {
        return;
    } else if (id == _soundOnButton->getId() || id == _soundOffButton->getId()) {
        setSoundOn(!_game.isSoundOn());
    } else if (id == _gamepadOnButton->getId() || id == _gamepadOffButton->getId()) {
        _game.setVirtualGamepadOn(!_game.isVirtualGamepadOn());
        showToggleButtons();
    }
}

//----------------------------------------------------------------------------
ImageControl*
MenuScreen::addButton(const char* id, const char* imagePath) noexcept {
    ImageControlPtr button = ImageControl::create(id, Theme::getDefault()->getEmptyStyle());
    button->setImage(imagePath);
    button->setSize(kButtonSize, kButtonSize);
    _connections.push_back(listen<Control::Event::Press>(*button, *this));
    _connections.push_back(listen<Control::Event::Release>(*button, *this));
    _form->addControl(button);
    return button.get();
}

//----------------------------------------------------------------------------
void
MenuScreen::showToggleButtons() noexcept {
    const bool soundOn = _game.isSoundOn();
    _soundOnButton->setVisible(soundOn);
    _soundOffButton->setVisible(!soundOn);

    const bool gamepadOn = _game.isVirtualGamepadOn();
    _gamepadOnButton->setVisible(gamepadOn);
    _gamepadOffButton->setVisible(!gamepadOn);
}

//----------------------------------------------------------------------------
void
MenuScreen::setSoundOn(bool on) noexcept {
    _game.setSoundOn(on);
    showToggleButtons();
    if (!_music)
        return;

    if (on)
        _music->play();
    else
        _music->stop();
}

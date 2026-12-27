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
#include <oneplay/ui/TextBox.h>

namespace {
    LOG_DECLARE_MODULE(TextBox);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    TextBoxPtr TextBox::create(const std::string& id, Theme::Style* style) noexcept {
        auto textBox = std::make_shared<TextBox>();
        textBox->_id = id;
        textBox->initialize("TextBox", style, nullptr);
        return textBox;
    }

    //----------------------------------------------------------------------------
    ControlPtr TextBox::create(Theme::Style* style, Properties* properties) noexcept {
        auto textBox = std::make_shared<TextBox>();
        textBox->initialize("TextBox", style, properties);
        return textBox;
    }

    //----------------------------------------------------------------------------
    void TextBox::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Label::initialize(typeName, style, properties);

        if (properties) {
            _inputMode = getInputMode(properties->getString("inputMode"));
        }
    }

    //----------------------------------------------------------------------------
    void TextBox::setCaretLocation(unsigned int index) noexcept {
        _caretLocation = index;
        if (_caretLocation > _text.length())
            _caretLocation = (unsigned int)_text.length();
    }

    //----------------------------------------------------------------------------
    bool TextBox::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        if (getState() == ACTIVE && (evt == Touch::TOUCH_PRESS || evt == Touch::TOUCH_MOVE))
            setCaretLocation(x, y);

        return Label::touchEvent(evt, x, y, contactIndex);
    }

    //----------------------------------------------------------------------------
    static bool isWhitespace(char c) noexcept {
        switch (c) {
            case ' ':
            case '\t':
            case '\r':
            case '\n': return true;

            default: return false;
        }
    }

    //----------------------------------------------------------------------------
    static unsigned int findNextWord(const std::string& text, unsigned int from, bool backwards) noexcept {
        int pos = (int)from;
        if (backwards) {
            if (pos > 0) {
                // Moving backwards: skip all consecutive whitespace characters
                while (pos > 0 && isWhitespace(text.at(pos - 1)))
                    --pos;
                // Now search back to the first whitespace character
                while (pos > 0 && !isWhitespace(text.at(pos - 1)))
                    --pos;
            }
        } else {
            const int len = static_cast<int>(text.length());
            if (pos < len) {
                // Moving forward: skip all consecutive non-whitespace characters
                ++pos;
                while (pos < len && !isWhitespace(text.at(pos)))
                    ++pos;
                // Now search for the first non-whitespace character
                while (pos < len && isWhitespace(text.at(pos)))
                    ++pos;
            }
        }

        return (unsigned int)pos;
    }

    //----------------------------------------------------------------------------
    bool TextBox::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        switch (evt) {
            case Keyboard::KEY_PRESS:
                if (!pressKey(key))
                    return false;
                break;
            case Keyboard::KEY_CHAR:
                if (!typeCharacter(key))
                    return false;
                break;
            case Keyboard::KEY_RELEASE: releaseKey(key); break;
        }

        _lastKeypress = key;

        return Label::keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    bool TextBox::pressKey(Keyboard::Key key) noexcept {
        switch (key) {
            case Keyboard::KEY_SHIFT: _shiftPressed = true; break;
            case Keyboard::KEY_CTRL: _ctrlPressed = true; break;
            case Keyboard::KEY_HOME: _caretLocation = 0; break;
            case Keyboard::KEY_END: _caretLocation = _text.length(); break;
            case Keyboard::KEY_TAB: return false;  // Allow tab to move the focus forward.
            case Keyboard::KEY_LEFT_ARROW:
                if (_caretLocation > 0)
                    _caretLocation =
                        _ctrlPressed ? findNextWord(getDisplayedText(), _caretLocation, true) : _caretLocation - 1;
                break;
            case Keyboard::KEY_RIGHT_ARROW:
                if (_caretLocation < _text.length())
                    _caretLocation =
                        _ctrlPressed ? findNextWord(getDisplayedText(), _caretLocation, false) : _caretLocation + 1;
                break;
            case Keyboard::KEY_DELETE:
                if (_caretLocation < _text.length()) {
                    const unsigned int end =
                        _ctrlPressed ? findNextWord(getDisplayedText(), _caretLocation, false) : _caretLocation + 1;
                    _text.erase(_caretLocation, end - _caretLocation);
                    textChanged();
                }
                break;
            case Keyboard::KEY_BACKSPACE:
                if (_caretLocation > 0) {
                    const unsigned int start =
                        _ctrlPressed ? findNextWord(getDisplayedText(), _caretLocation, true) : _caretLocation - 1;
                    _text.erase(start, _caretLocation - start);
                    _caretLocation = start;
                    textChanged();
                }
                break;
            default: break;  // TODO: Support multiline (the up and down arrows)
        }
        return true;
    }

    //----------------------------------------------------------------------------
    bool TextBox::typeCharacter(Keyboard::Key key) noexcept {
        switch (key) {
            case Keyboard::KEY_RETURN:
                // TODO: Support multi-line
                activated();
                return true;
            case Keyboard::KEY_ESCAPE:
            case Keyboard::KEY_BACKSPACE: return true;
            case Keyboard::KEY_TAB: return false;  // Allow tab to move the focus forward.
            default: break;
        }

        // islower and toupper are undefined past 255, and a character can be any code point.
        char32_t character = Keyboard::getCharacter(key);
        if (_shiftPressed && character >= U'a' && character <= U'z')
            character = character - U'a' + U'A';

        // Insert character into string, only if our font supports this character
        if (!_font || !_font->isCharacterSupported(static_cast<int>(character)))
            return true;
        if (_caretLocation <= _text.length()) {
            _text.insert(_caretLocation, 1, static_cast<char>(character));
            ++_caretLocation;
        }
        textChanged();
        return true;
    }

    //----------------------------------------------------------------------------
    void TextBox::releaseKey(Keyboard::Key key) noexcept {
        if (key == Keyboard::KEY_SHIFT)
            _shiftPressed = false;
        else if (key == Keyboard::KEY_CTRL)
            _ctrlPressed = false;
    }

    //----------------------------------------------------------------------------
    void TextBox::controlEvent(Control::Event evt) noexcept {
        Label::controlEvent(evt);

        switch (evt) {
            case Control::Event::FocusGained: Game::getInstance()->displayKeyboard(true); break;

            case Control::Event::FocusLost: Game::getInstance()->displayKeyboard(false); break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void TextBox::updateState(State state) noexcept {
        Label::updateState(state);

        _fontSize = getFontSize(state);
        _caretImage = getImage("textCaret", state);
    }

    //----------------------------------------------------------------------------
    unsigned int TextBox::drawImages(Form* form, const Rectangle& clip) noexcept {
        Control::State state = getState();

        if (_caretImage && (state == ACTIVE || hasFocus())) {
            // Draw the cursor at its current location.
            const Rectangle& region = _caretImage->getRegion();
            if (!region.isEmpty()) {
                const Theme::UVs& uvs = _caretImage->getUVs();
                Vector4 color = _caretImage->getColor();
                color.w *= _opacity;

                float caretWidth = region.width * _fontSize / region.height;

                [[maybe_unused]] Font* font = getFont(state);
                unsigned int fontSize = getFontSize(state);
                Vector2 point;
                font->getLocationAtIndex(getDisplayedText(), _textBounds, fontSize, &point, _caretLocation,
                                         getTextAlignment(state), true, getTextRightToLeft(state));

                SpriteBatch* batch = _style->getTheme()->getSpriteBatch();
                startBatch(form, batch);
                batch->draw(point.x - caretWidth * 0.5f, point.y, caretWidth, fontSize, uvs.u1, uvs.v1, uvs.u2, uvs.v2,
                            color, _viewportClipBounds);
                finishBatch(form, batch);

                return 1;
            }
        }

        return 0;
    }

    //----------------------------------------------------------------------------
    unsigned int TextBox::drawText(Form* form, const Rectangle& clip) noexcept {
        if (_text.size() <= 0)
            return 0;

        // Draw the text.
        if (_font) {
            Control::State state = getState();
            const std::string& displayedText = getDisplayedText();
            unsigned int fontSize = getFontSize(state);

            SpriteBatch* batch = _font->getSpriteBatch(fontSize);
            startBatch(form, batch);
            _font->drawText(displayedText, _textBounds, _textColor, fontSize,
                            {.justify = getTextAlignment(state),
                             .rightToLeft = getTextRightToLeft(state),
                             .clip = _viewportClipBounds});
            finishBatch(form, batch);

            return 1;
        }

        return 0;
    }

    //----------------------------------------------------------------------------
    void TextBox::setText(const std::string& text) noexcept {
        Label::setText(text);
        if (_caretLocation > _text.length()) {
            _caretLocation = _text.length();
        }
        textChanged();
    }

    //----------------------------------------------------------------------------
    void TextBox::setCaretLocation(int x, int y) noexcept {
        Control::State state = getState();

        Vector2 point(x + _absoluteBounds.x, y + _absoluteBounds.y);

        // Get index into string and cursor location from the latest touch location.
        Font* font = getFont(state);
        unsigned int fontSize = getFontSize(state);
        Font::Justify textAlignment = getTextAlignment(state);
        bool rightToLeft = getTextRightToLeft(state);
        const std::string& displayedText = getDisplayedText();

        int index = font->getIndexAtLocation(displayedText, _textBounds, fontSize, point, &point, textAlignment, true,
                                             rightToLeft);

        if (index == -1) {
            // Attempt to find the nearest valid caret location.
            Rectangle textBounds;
            font->measureText(displayedText, _textBounds, fontSize, &textBounds,
                              {.justify = textAlignment, .ignoreClip = true});

            if (point.x > textBounds.x + textBounds.width && point.y > textBounds.y + textBounds.height) {
                font->getLocationAtIndex(displayedText, _textBounds, fontSize, &point, (unsigned int)_text.length(),
                                         textAlignment, true, rightToLeft);
                return;
            }

            if (point.x < textBounds.x) {
                point.x = textBounds.x;
            } else if (point.x > textBounds.x + textBounds.width) {
                point.x = textBounds.x + textBounds.width;
            }

            if (point.y < textBounds.y) {
                point.y = textBounds.y;
            } else if (point.y > textBounds.y + textBounds.height) {
                point.y = textBounds.y + textBounds.height - fontSize;
            }

            index = font->getIndexAtLocation(displayedText, _textBounds, fontSize, point, &point, textAlignment, true,
                                             rightToLeft);
        }

        if (index != -1) {
            _caretLocation = index;
        } else {
            _caretLocation = _text.length();
        }
    }

    //----------------------------------------------------------------------------
    void TextBox::getCaretLocation(Vector2* p) noexcept {
        assert(p);

        State state = getState();
        getFont(state)->getLocationAtIndex(getDisplayedText(), _textBounds, getFontSize(state), p, _caretLocation,
                                           getTextAlignment(state), true, getTextRightToLeft(state));
    }

    //----------------------------------------------------------------------------
    TextBox::InputMode TextBox::getInputMode(std::string_view inputMode) noexcept {
        if (inputMode.empty()) {
            return TextBox::TEXT;
        }

        if (inputMode == "TEXT")
            return TextBox::TEXT;
        if (inputMode == "PASSWORD")
            return TextBox::PASSWORD;

        Log::Error("Failed to get corresponding textbox inputmode for unsupported value '{}'.", inputMode);
        return TextBox::TEXT;
    }

    //----------------------------------------------------------------------------
    const std::string& TextBox::getDisplayedText() const noexcept {
        if (_inputMode != PASSWORD)
            return _text;

        _passwordText.assign(_text.length(), _passwordChar);
        return _passwordText;
    }

    //----------------------------------------------------------------------------
    void TextBox::textChanged() noexcept {
        // Game code may release this control, say by closing its form: keep it until this returns.
        auto self = shared_from_this();
        notify(Control::Event::TextChanged);
        onTextChanged.emit(this);
    }

    //----------------------------------------------------------------------------
    void TextBox::activated() noexcept {
        auto self = shared_from_this();
        notify(Control::Event::Activated);
        onActivated.emit(this);
    }

}  // namespace OnePlay::UI

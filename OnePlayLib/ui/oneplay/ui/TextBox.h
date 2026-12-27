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

#include <oneplay/Base.h>
#include <oneplay/ui/Label.h>

#include <string>

namespace OnePlay::UI {

    /**
     * Defines a text control.
     *
     * Connect to onTextChanged to hear each change, and query the text box
     * for the last keypress it received.
     * On mobile device you can tap or click within the text box to
     * bring up the virtual keyboard.
     */
    class TextBox;

    /** Shared pointer type for TextBox. */
    using TextBoxPtr = std::shared_ptr<TextBox>;

    /**
     * Defines a text control.
     *
     * Connect to onTextChanged to hear each change, and query the text box
     * for the last keypress it received.
     * On mobile device you can tap or click within the text box to
     * bring up the virtual keyboard.
     */
    class TextBox : public Label {
        friend class Container;
        friend class ControlFactory;

    public:
        /**
         * Input modes. Default is Text.
         */
        enum class InputMode : std::uint8_t {
            /**
             * Text: Text is displayed directly.
             */
            TEXT = 0x01,

            /**
             * Password: Text is replaced by _passwordChar, which is '*' by default.
             */
            PASSWORD = 0x02
        };
        using enum InputMode;

        /**
         * Creates a new TextBox.
         *
         * @param id The textbox ID.
         * @param style The textbox style (optional).
         *
         * @return The new textbox.
         */
        [[nodiscard]] static TextBoxPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "TextBox"
         */
        std::string_view getTypeName() const noexcept override {
            return "TextBox";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<TextBox>() || Label::isKindOf(type);
        }

        /** The type of the text box's signals: each passes the text box that sent the event. */
        using TextBoxSignal = Core::Signal<TextBox, TextBox*>;

        /** Sent when the text changes. Keep the connection for as long as you listen. */
        TextBoxSignal onTextChanged;

        /** Sent when the text is confirmed with Enter. */
        TextBoxSignal onActivated;

        /**
         * Returns the current location of the caret with the text of this TextBox.
         *
         * @return The current caret location.
         */
        unsigned int getCaretLocation() const noexcept {
            return _caretLocation;
        }

        /**
         * Sets the location of the caret within this text box.
         *
         * @param index The new location of the caret within the text of this TextBox.
         */
        void setCaretLocation(unsigned int index) noexcept;

        /**
         * Get the last key pressed within this text box.
         *
         * @return The last key pressed within this text box.
         */
        [[nodiscard]] Input::Keyboard::Key getLastKeypress() const noexcept {
            return _lastKeypress;
        }

        /**
         * Set the character displayed in password mode.
         *
         * @param character Character to display in password mode.
         */
        void setPasswordChar(char character) noexcept {
            _passwordChar = character;
        }

        /**
         * Get the character displayed in password mode.
         *
         * @return The character displayed in password mode.
         */
        char getPasswordChar() const noexcept {
            return _passwordChar;
        }

        /**
         * Set the input mode.
         *
         * @param inputMode Input mode to set.
         */
        void setInputMode(InputMode inputMode) noexcept {
            _inputMode = inputMode;
        }

        /**
         * Get the input mode.
         *
         * @return The input mode.
         */
        InputMode getInputMode() const noexcept {
            return _inputMode;
        }

        /**
         * Update the text being edited.
         */
        void setText(const std::string& text) noexcept override;

        /**
         * Constructor.
         */
        TextBox() = default;

        /**
         * Destructor.
         */
        ~TextBox() override = default;

    protected:
        /**
         * Create a text box with a given style and properties.
         *
         * @param style The style to apply to this text box.
         * @param properties A properties object containing a definition of the text box (optional).
         *
         * @return The new text box as a shared_ptr.
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties = nullptr) noexcept;

        /**
         * @see Control::initialize
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * Touch callback on touch events.  Controls return true if they consume the touch event.
         *
         * @param evt The touch event that occurred.
         * @param x The x position of the touch in pixels. Left edge is zero.
         * @param y The y position of the touch in pixels. Top edge is zero.
         * @param contactIndex The order of occurrence for multiple touch contacts starting at zero.
         *
         * @return Whether the touch event was consumed by the control.
         *
         * @see Touch::TouchEvent
         */
        [[nodiscard]] bool touchEvent(Input::Touch::TouchEvent evt, int x, int y,
                                      unsigned int contactIndex) noexcept override;

        /**
         * Keyboard callback on key events.
         *
         * @param evt The key event that occurred.
         * @param key If evt is KEY_PRESS or KEY_RELEASE then key is the key code from Keyboard::Key.
         *            If evt is KEY_CHAR then key is the unicode value of the character.
         *
         * @see Keyboard::KeyEvent
         * @see Keyboard::Key
         */
        [[nodiscard]] bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept override;

        // A key pressed, a character typed and a key released; the first two return false for a key
        // the form handles instead (tab moves the focus).
        [[nodiscard]] bool pressKey(Input::Keyboard::Key key) noexcept;
        [[nodiscard]] bool typeCharacter(Input::Keyboard::Key key) noexcept;
        void releaseKey(Input::Keyboard::Key key) noexcept;

        /**
         * @see Control#controlEvent
         */
        void controlEvent(Control::Event evt) noexcept override;

        /**
         * @see Control::updateState
         */
        void updateState(State state) noexcept override;

        /**
         * @see Control::drawImages
         */
        [[nodiscard]] unsigned int drawImages(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * @see Control::drawText
         */
        [[nodiscard]] unsigned int drawText(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * Gets an InputMode by string.
         *
         * @param inputMode The string representation of the InputMode type.
         * @return The InputMode enum value corresponding to the given string.
         */
        [[nodiscard]] static InputMode getInputMode(std::string_view inputMode) noexcept;

        /**
         * Get the text which should be displayed, depending on
         * _inputMode.
         *
         * @return The text to be displayed. It stays valid until the text or input mode changes.
         */
        [[nodiscard]] const std::string& getDisplayedText() const noexcept;

        /**
         * The current location of the TextBox's caret.
         */
        unsigned int _caretLocation;

        /**
         * The previous position of the TextBox's caret.
         */
        Math::Vector2 _prevCaretLocation;

        /**
         * The last character that was entered into the TextBox.
         */
        Input::Keyboard::Key _lastKeypress{Input::Keyboard::KEY_NONE};

        /**
         * The font size to be used in the TextBox.
         */
        unsigned int _fontSize;

        /**
         * The Theme::Image for the TextBox's caret.
         */
        Theme::ThemeImage* _caretImage;

        /**
         * The character displayed in password mode.
         */
        char _passwordChar{'*'};

        // The masked text in password mode, rebuilt in place so drawing does not allocate.
        mutable std::string _passwordText;

        /**
         * The mode used to display the typed text.
         */
        InputMode _inputMode;

        /**
         * Indicate if the CTRL key is currently pressed.
         */
        bool _ctrlPressed;

        /**
         * Indicate if the SHIFT key is currently pressed.
         */
        bool _shiftPressed = false;

    private:
        /** Sends TextChanged: the hook, then onTextChanged. */
        void textChanged() noexcept;

        /** Sends Activated: the hook, then onActivated. */
        void activated() noexcept;

        /**
         * Constructor.
         */
        TextBox(const TextBox& copy) noexcept;

        void setCaretLocation(int x, int y) noexcept;

        void getCaretLocation(Math::Vector2* p) noexcept;
    };

}  // namespace OnePlay::UI

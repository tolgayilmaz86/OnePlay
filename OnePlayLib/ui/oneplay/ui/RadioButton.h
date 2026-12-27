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
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/Button.h>
#include <oneplay/ui/Theme.h>

namespace OnePlay::UI {

    class RadioButton;

    /** Shared pointer type for RadioButton. */
    using RadioButtonPtr = std::shared_ptr<RadioButton>;

    /**
     * Defines a radio button control.
     *
     * Radio buttons can be toggled between two states.
     * A radio button can belong to a group, and only one radio button
     * from a group can be selected at one time.
     */
    class RadioButton : public Button {
        friend class Container;
        friend class ControlFactory;

    public:
        /**
         * Creates a new RadioButton.
         *
         * @param id The radio button ID.
         * @param style The radio button style (optional).
         *
         * @return The new radio button.
         */
        [[nodiscard]] static RadioButtonPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "RadioButton"
         */
        std::string_view getTypeName() const noexcept override {
            return "RadioButton";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<RadioButton>() || Button::isKindOf(type);
        }

        /** The type of the radiobutton's signals: each passes the control that sent the event. */
        using RadioButtonSignal = Core::Signal<RadioButton, RadioButton*>;

        /** Sent when the radio button is selected or deselected. Keep the connection for as long as you listen. */
        RadioButtonSignal onValueChanged;

        /**
         * Get whether this radio button is currently selected.
         *
         * @return Whether this radio button is currently selected.
         */
        [[nodiscard]] bool isSelected() const noexcept {
            return _selected;
        }

        /**
         * Sets whether this radio button is currently selected.
         */
        void setSelected(bool selected) noexcept;

        /**
         *
         * @param groupId
         */
        void setGroupId(const std::string& groupId) noexcept {
            _groupId = groupId;
        }

        /**
         * Gets the RadioButton's group ID.
         *
         * @return the RadioButton's group ID.
         */
        const std::string& getGroupId() const noexcept {
            return _groupId;
        }

        /**
         * Constructor.
         */
        RadioButton() = default;

        /**
         * Destructor.
         */
        ~RadioButton() override;

    protected:
        /**
         * Create a radio button with a given style and properties.
         *
         * @param style The style to apply to this radio button.
         * @param properties A properties object containing a definition of the radio button (optional).
         *
         * @return The new radio button as a shared_ptr.
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties = nullptr) noexcept;

        /**
         * @see Control::initialize
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * Keyboard callback on key events.
         *
         * @see Keyboard::KeyEvent
         * @see Keyboard::Key
         */
        [[nodiscard]] bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept override;

        /**
         * @see Control#controlEvent
         */
        void controlEvent(Control::Event evt) noexcept override;

        /**
         * @see Control::updateState
         */
        void updateState(State state) noexcept override;

        /**
         * @see Control::updateBounds
         */
        void updateBounds() noexcept override;

        /**
         * @see Control::updateAbsoluteBounds
         */
        void updateAbsoluteBounds(const Math::Vector2& offset) noexcept override;

        /**
         * @see Control::drawImages
         */
        [[nodiscard]] unsigned int drawImages(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * Clear the _selected flag of all radio buttons in the given group.
         *
         * @param groupId The group to clear.
         */
        static void clearSelected(const std::string& groupId) noexcept;

        /**
         * The RadioButton's group ID.
         */
        std::string _groupId{};

        /**
         * Whether the RadioButton is currently selected.
         */
        bool _selected{false};

        /**
         * The theme image for the radio button.
         */
        Theme::ThemeImage* _image{nullptr};

    private:
        /** Sends ValueChanged: the hook, then onValueChanged. */
        void valueChanged() noexcept;

        RadioButton(const RadioButton& copy) noexcept;
    };

}  // namespace OnePlay::UI

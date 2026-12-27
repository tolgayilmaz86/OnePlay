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
#include <oneplay/input/Touch.h>
#include <oneplay/scenes/Properties.h>
#include <oneplay/ui/Button.h>
#include <oneplay/ui/Theme.h>

namespace OnePlay::UI {

    class CheckBox;

    /** Shared pointer type for CheckBox. */
    using CheckBoxPtr = std::shared_ptr<CheckBox>;

    /**
     * Defines a checkbox control.
     *
     * This is a button that can be enabled or disabled.
     */
    class CheckBox : public Button {
        friend class Container;
        friend class ControlFactory;

    public:
        /**
         * Creates a new CheckBox.
         *
         * @param id The checkbox ID.
         * @param style The checkbox style (optional).
         *
         * @return The new checkbox.
         */
        [[nodiscard]] static CheckBoxPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "CheckBox"
         */
        std::string_view getTypeName() const noexcept override {
            return "CheckBox";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<CheckBox>() || Button::isKindOf(type);
        }

        /** The type of the checkbox's signals: each passes the control that sent the event. */
        using CheckBoxSignal = Core::Signal<CheckBox, CheckBox*>;

        /** Sent when the check box is checked or unchecked. Keep the connection for as long as you listen. */
        CheckBoxSignal onValueChanged;

        /**
         * Gets whether this checkbox is checked.
         *
         * @return Whether this checkbox is checked.
         */
        [[nodiscard]] bool isChecked() const noexcept {
            return _checked;
        }

        /**
         * Sets whether the checkbox is checked.
         *
         * @param checked TRUE if the checkbox is checked; FALSE if the checkbox is not checked.
         */
        void setChecked(bool checked) noexcept;

        /**
         * Constructor.
         */
        CheckBox() = default;

        /**
         * Destructor.
         */
        ~CheckBox() override = default;

    protected:
        /**
         * Create a checkbox with a given style and properties.
         *
         * @param style The style to apply to this checkbox.
         * @param properties A properties object containing a definition of the checkbox (optional).
         *
         * @return The new checkbox as a shared_ptr.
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
         * Whether this checkbox is currently checked.
         */
        bool _checked{false};

        /**
         * The Theme::ThemeImage to display for the checkbox.
         */
        Theme::ThemeImage* _image{nullptr};

    private:
        /** Sends ValueChanged: the hook, then onValueChanged. */
        void valueChanged() noexcept;

        /*
         * Constructor.
         */
        CheckBox(const CheckBox& copy) noexcept;
    };

}  // namespace OnePlay::UI

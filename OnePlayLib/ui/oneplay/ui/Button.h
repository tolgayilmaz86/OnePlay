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
#include <oneplay/ui/Container.h>
#include <oneplay/ui/Label.h>
#include <oneplay/ui/Theme.h>

namespace OnePlay::Input {
    class Gamepad;
}  // namespace OnePlay::Input

namespace OnePlay::UI {

    class Button;

    /** Shared pointer type for Button. */
    using ButtonPtr = std::shared_ptr<Button>;

    /**
     * Defines a button control.
     */
    class Button : public Label {
        friend class Container;
        friend class VirtualGamepad;
        friend class ControlFactory;

    public:
        /**
         * Creates a new Button.
         *
         * @param id The button ID.
         * @param style The button style (optional).
         *
         * @return The new button.
         */
        [[nodiscard]] static ButtonPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Constructor.
         */
        Button() = default;

        /**
         * Destructor.
         */
        ~Button() override = default;

    protected:
        /**
         * Create a button with a given style and properties.
         *
         * @param style The style to apply to this button.
         * @param properties A properties object containing a definition of the button (optional).
         *
         * @return The new button as a shared_ptr.
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties = nullptr) noexcept;

        /**
         * @see Control::initialize
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "Button"
         */
        std::string_view getTypeName() const noexcept override {
            return "Button";
        }

    public:
        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<Button>() || Label::isKindOf(type);
        }

    protected:
        /**
         * Gets the data binding index for this control.
         *
         * @return The data binding index for control.
         */
        unsigned int getDataBinding() const noexcept {
            return _dataBinding;
        }

        /**
         * Sets the data binding provider for this control.
         *
         * @param dataBinding The data binding index for control.
         */
        void setDataBinding(unsigned int dataBinding) noexcept {
            _dataBinding = dataBinding;
        }

    private:
        /**
         * Constructor.
         */
        Button(const Button& copy) noexcept;

        unsigned int _dataBinding{0};
    };

}  // namespace OnePlay::UI

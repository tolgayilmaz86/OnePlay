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
#include <oneplay/ui/Control.h>
#include <oneplay/ui/Theme.h>

namespace OnePlay::UI {

    class Label;

    /** Shared pointer type for Label. */
    using LabelPtr = std::shared_ptr<Label>;

    /**
     * Defines a label control.
     *
     * This is capable of rendering text within its border.
     */
    class Label : public Control {
        friend class Container;
        friend class ControlFactory;

    public:
        /**
         * Creates a new label.
         *
         * @param id The label id.
         * @param style The label style (optional).
         *
         * @return The new label.
         */
        [[nodiscard]] static LabelPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "Label"
         */
        std::string_view getTypeName() const noexcept override {
            return "Label";
        }

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<Label>() || Control::isKindOf(type);
        }

        /**
         * Set the text for this label to display.
         *
         * @param text The text to display.
         */
        virtual void setText(const std::string& text) noexcept;

        /**
         * Get the text displayed by this label.
         *
         * @return The text displayed by this label.
         */
        const std::string& getText() const noexcept {
            return _text;
        }

        /**
         * Constructor.
         */
        Label() = default;

        /**
         * Destructor.
         */
        ~Label() override = default;

    protected:
        /**
         * Create a new label control.
         *
         * @param style The control's custom style.
         * @param properties A properties object containing a definition of the label (optional).
         *
         * @return The new label as a shared_ptr.
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties) noexcept;

        /**
         * @see Control::initialize
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * @see Control::update
         */
        void update(float elapsedTime) noexcept override;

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
         * @see Control::drawText
         */
        [[nodiscard]] unsigned int drawText(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * The text displayed by this label.
         */
        std::string _text{};

        /**
         * The font being used to display the label.
         */
        Font* _font{nullptr};

        /**
         * The text color being used to display the label.
         */
        Math::Vector4 _textColor{1.0f, 1.0f, 1.0f, 1.0f};

        /**
         * The position and size of this control's text area, before clipping.  Used for text alignment.
         */
        Graphics::Rectangle _textBounds{};

    private:
        /**
         * Constructor.
         */
        Label(const Label& copy) noexcept;
    };

}  // namespace OnePlay::UI

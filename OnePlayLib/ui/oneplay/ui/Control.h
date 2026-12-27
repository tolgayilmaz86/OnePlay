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
#include <oneplay/core/Flags.h>
#include <oneplay/core/Signal.h>
#include <oneplay/core/TypeId.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/input/Gamepad.h>
#include <oneplay/input/Keyboard.h>
#include <oneplay/input/Mouse.h>
#include <oneplay/input/Touch.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/ui/ControlStyle.h>
#include <oneplay/ui/Theme.h>
#include <oneplay/ui/ThemeStyle.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace OnePlay::UI {

    class Container;
    class Form;
    class Control;

    /** Shared pointer type for Control. */
    using ControlPtr = std::shared_ptr<Control>;

    /** Weak pointer type for Control. */
    using ControlWeakPtr = std::weak_ptr<Control>;

    /**
     * Defines the base class for all controls.
     */
    class Control
        : public std::enable_shared_from_this<Control>
        , public Core::AnimationTarget {
        friend class Form;
        friend class FormManager;
        friend class Container;

    public:
        /**
         * The possible states a control can be in.
         */
        enum class State : std::uint8_t {
            /**
             * State of an enabled but inactive control.
             */
            NORMAL = 0x01,

            /**
             * State of a control when it is currently in focus.
             */
            FOCUS = 0x02,

            /**
             * State of a control that is currently being acted on,
             * e.g. through touch or mouse-click events.
             */
            ACTIVE = 0x04,

            /**
             * State of a control that has been disabled.
             */
            DISABLED = 0x08,

            /**
             * When a mouse is in use, the state of a control the cursor is over.
             */
            HOVER = 0x10,
        };
        using enum State;

        /** A set of control states. */
        using States = Core::Flags<State>;

        [[nodiscard]] friend constexpr States operator|(State a, State b) noexcept {
            return States(a) | b;
        }

        /**
         * Defines the set of alignments for positioning controls and justifying text.
         */
        enum class Alignment : std::uint8_t {
            // Specify horizontal alignment, use default vertical alignment (ALIGN_TOP).
            ALIGN_LEFT = 0x01,
            ALIGN_HCENTER = 0x02,
            ALIGN_RIGHT = 0x04,

            // Specify vertical alignment, use default horizontal alignment (ALIGN_LEFT).
            ALIGN_TOP = 0x10,
            ALIGN_VCENTER = 0x20,
            ALIGN_BOTTOM = 0x40,

            // Specify both vertical and horizontal alignment.
            ALIGN_TOP_LEFT = ALIGN_TOP | ALIGN_LEFT,
            ALIGN_VCENTER_LEFT = ALIGN_VCENTER | ALIGN_LEFT,
            ALIGN_BOTTOM_LEFT = ALIGN_BOTTOM | ALIGN_LEFT,
            ALIGN_TOP_HCENTER = ALIGN_TOP | ALIGN_HCENTER,
            ALIGN_VCENTER_HCENTER = ALIGN_VCENTER | ALIGN_HCENTER,
            ALIGN_BOTTOM_HCENTER = ALIGN_BOTTOM | ALIGN_HCENTER,
            ALIGN_TOP_RIGHT = ALIGN_TOP | ALIGN_RIGHT,
            ALIGN_VCENTER_RIGHT = ALIGN_VCENTER | ALIGN_RIGHT,
            ALIGN_BOTTOM_RIGHT = ALIGN_BOTTOM | ALIGN_RIGHT
        };
        using enum Alignment;

        /** A set of alignment bits. */
        using Alignments = Core::Flags<Alignment>;

        [[nodiscard]] friend constexpr Alignments operator|(Alignment a, Alignment b) noexcept {
            return Alignments(a) | b;
        }

        /**
         * Defines supported auto sizing modes for controls.
         */
        enum class AutoSize : std::uint8_t {
            /**
             * No auto sizing is applied.
             */
            AUTO_SIZE_NONE = 0x00,

            /**
             * The control's width is set to tightly fit its contents.
             */
            AUTO_SIZE_WIDTH = 0x01,

            /**
             * The control's height is set to tightly fit its contents.
             */
            AUTO_SIZE_HEIGHT = 0x02,

            /**
             * The control's width and height are set to tightly fit its contents.
             */
            AUTO_SIZE_BOTH = (AUTO_SIZE_WIDTH | AUTO_SIZE_HEIGHT)
        };
        using enum AutoSize;

        /**
         * The events a control sends, each on a signal: onPress, onRelease, onClick, onFocusGained
         * and onFocusLost on every control; onValueChanged on Slider, CheckBox, RadioButton and
         * JoystickControl; onTextChanged and onActivated on TextBox. Get the control as its type,
         * with Container::getControl<T>, to reach the last ones.
         */
        enum class Event : std::uint8_t {
            Press,         ///< Mouse-down or touch-press on the control.
            Release,       ///< Mouse-up or touch-release after a press on the control.
            Click,         ///< A press and a release, both within the control.
            ValueChanged,  ///< The value of a slider, check box, radio button or joystick changed.
            TextChanged,   ///< The text of a text box changed.
            Activated,     ///< A text box was confirmed, with Enter.
            FocusGained,   ///< The control gained the input focus.
            FocusLost,     ///< The control lost the input focus.
        };

        /** The type of a control's signals: each passes the control that sent the event. */
        using ControlSignal = Core::Signal<Control, Control*>;

        /**
         * A constant used for setting themed attributes on all control states simultaneously.
         */
        static constexpr States kStateAll = States(NORMAL) | ACTIVE | FOCUS | DISABLED | HOVER;

        /**
         * Position animation property. Data = x, y
         */
        static constexpr int kAnimatePosition = 1;

        /**
         * Position x animation property. Data = x
         */
        static constexpr int kAnimatePositionX = 2;

        /**
         * Position y animation property. Data = y
         */
        static constexpr int kAnimatePositionY = 3;

        /**
         * Size animation property.  Data = width, height
         */
        static constexpr int kAnimateSize = 4;

        /**
         * Size width animation property.  Data = width
         */
        static constexpr int kAnimateSizeWidth = 5;

        /**
         * Size height animation property.  Data = height
         */
        static constexpr int kAnimateSizeHeight = 6;

        /**
         * Opacity property.  Data = opacity
         */
        static constexpr int kAnimateOpacity = 7;

        /**
         * Virtual destructor.
         */
        ~Control() override;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "Control"
         */
        [[nodiscard]] virtual std::string_view getTypeName() const noexcept {
            return "Control";
        }

        /**
         * Get this control's ID string.
         *
         * @return This control's ID.
         */
        const std::string& getId() const noexcept {
            return _id;
        }

        /**
         * Sets this control's ID string.
         *
         * @param id The new control ID.
         */
        void setId(const std::string& id) noexcept {
            _id = id;
        }

        /**
         * Get the x coordinate of this control.
         *
         * @return The x coordinate of this control.
         */
        float getX() const noexcept {
            return _bounds.x;
        }

        /**
         * Sets the X coordinate for the control.
         *
         * If the value is passed as a percentage of its parent container's clip region, it is
         * interpreted as a value between 0-1, where 1 equals the full size of it's parent.
         *
         * @param x The new X coordinate.
         * @param percentage True if the value should be interpreted as a percentage (0-1), false if it
         * is regular number.
         */
        void setX(float x, bool percentage = false) noexcept;

        /**
         * Determines if the X coordinate of this control computed as a percentage of its parent container.
         *
         * @return True if the X value is computed as a percentage of its parent container.
         */
        [[nodiscard]] bool isXPercentage() const noexcept;

        /**
         * Get the y coordinate of this control.
         *
         * @return The y coordinate of this control.
         */
        float getY() const noexcept {
            return _bounds.y;
        }

        /**
         * Sets the Y coordinate for the control.
         *
         * If the value is passed as a percentage of its parent container's clip region, it is
         * interpreted as a value between 0-1, where 1 equals the full size of it's parent.
         *
         * @param y The new Y coordinate.
         * @param percentage True if the value should be interpreted as a percentage (0-1), false if it
         * is regular number.
         */
        void setY(float y, bool percentage = false) noexcept;

        /**
         * Determines if the Y coordinate of this control is computed as a percentage of its parent container.
         *
         * @return True if the Y value is computed as a percentage of its parent container.
         */
        [[nodiscard]] bool isYPercentage() const noexcept;

        /**
         * Get the width of this control.
         *
         * @return The width of this control.
         */
        float getWidth() const noexcept {
            return _bounds.width;
        }

        /**
         * Set the desired width of the control, including it's border and padding, before clipping.
         *
         * If the value is passed as a percentage of its parent container's clip region, it is
         * interpreted as a value between 0-1, where 1 equals the full size of it's parent.
         *
         * Explicitly setting the width of a control clears the AUTO_SIZE_WIDTH bit, if set.
         *
         * @param width The new width.
         * @param percentage True if the value should be interpreted as a percentage (0-1), false if it
         * is regular number.
         */
        void setWidth(float width, bool percentage = false) noexcept;

        /**
         * Determines if the width of this control is computed as a percentage of its parent container.
         *
         * @return True if the width is computed as a percentage of its parent container.
         */
        [[nodiscard]] bool isWidthPercentage() const noexcept;

        /**
         * Get the height of this control.
         *
         * @return The height of this control.
         */
        float getHeight() const noexcept {
            return _bounds.height;
        }

        /**
         * Set the desired height of the control, including it's border and padding, before clipping.
         *
         * If the value is passed as a percentage of its parent container's clip region, it is
         * interpreted as a value between 0-1, where 1 equals the full size of it's parent.
         *
         * Explicitly setting the height of a control clears the AUTO_SIZE_HEIGHT bit, if set.
         *
         * @param height The new height.
         * @param percentage True if the value should be interpreted as a percentage (0-1), false if it
         * is regular number.
         */
        void setHeight(float height, bool percentage = false) noexcept;

        /**
         * Determines if the height of this control is computed as a percentage of its parent container.
         *
         * @return True if the height is computed as a percentage of its parent container.
         */
        [[nodiscard]] bool isHeightPercentage() const noexcept;

        /**
         * Set the position of this control relative to its parent container.
         *
         * This method sets the local position of the control, relative to its container.
         * Setting percetage values is not supported with this method, use setX
         * and setY instead.
         *
         * @param x The x coordinate.
         * @param y The y coordinate.
         */
        void setPosition(float x, float y) noexcept;

        /**
         * Set the desired size of this control, including its border and padding, before clipping.
         *
         * This method sets the size of the control, relative to its container.
         * Setting percetage values is not supported with this method, use setWidth
         * and setHeight instead.
         *
         * Explicitly setting the size of a control clears the AutoSize bits, if set.
         *
         * @param width The new width.
         * @param height The new height.
         */
        void setSize(float width, float height) noexcept;

        /**
         * Get the bounds of this control, relative to its parent container and including its
         * border and padding, before clipping.
         *
         * @return The bounds of this control.
         */
        const Graphics::Rectangle& getBounds() const noexcept {
            return _bounds;
        }

        /**
         * Set the bounds of this control, relative to its parent container and including its
         * border and padding, before clipping.
         *
         * This method sets the local bounds of the control, relative to its container.
         * Setting percetage values is not supported with this method, use setX,
         * setY, setWidth and setHeight instead.
         *
         * Explicitly setting the bounds of a control clears the AutoSize bits, if set.
         *
         * @param bounds The new bounds to set.
         */
        void setBounds(const Graphics::Rectangle& bounds) noexcept;

        /**
         * Get the absolute bounds of this control, in pixels, including border and padding,
         * before clipping.
         *
         * The absolute bounds of a control represents its final computed bounds after all
         * alignment, auto sizing, relative position and sizing has been computed. The
         * returned bounds is in absolute coordinates, relative to the control's top-most
         * parent container (usually its form).
         *
         * @return The absolute bounds of this control.
         */
        const Graphics::Rectangle& getAbsoluteBounds() const noexcept {
            return _absoluteBounds;
        }

        /**
         * Get the bounds of this control, relative to its parent container, after clipping.
         *
         * @return The bounds of this control.
         */
        const Graphics::Rectangle& getClipBounds() const noexcept {
            return _clipBounds;
        }

        /**
         * Get the content area of this control, in screen coordinates, after clipping.
         *
         * @return The clipping area of this control.
         */
        const Graphics::Rectangle& getClip() const noexcept {
            return _viewportClipBounds;
        }

        /**
         * Returns the auto sizing mode for this control.
         *
         * @return The auto size mode for this control.
         */
        AutoSize getAutoSize() const noexcept {
            return _autoSize;
        }

        /**
         * Sets the auto size mode for this control.
         *
         * @param mode The new auto size mode for this control.
         */
        void setAutoSize(AutoSize mode) noexcept;

        /**
         * Set the alignment of this control within its parent container.
         *
         * @param alignment This control's alignment.
         */
        void setAlignment(Alignment alignment) noexcept;

        /**
         * Get the alignment of this control within its parent container.
         *
         * @return The alignment of this control within its parent container.
         */
        Alignment getAlignment() const noexcept {
            return _alignment;
        }

        /**
         * Set the size of this control's border.
         *
         * @param top The height of the border's top side.
         * @param bottom The height of the border's bottom side.
         * @param left The width of the border's left side.
         * @param right The width of the border's right side.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setBorder(float top, float bottom, float left, float right, States states = kStateAll) noexcept;

        /**
         * Get the measurements of this control's border for a given state.
         *
         * @return This control's border.
         */
        [[nodiscard]] const Theme::Border& getBorder(State state = NORMAL) const noexcept;

        /**
         * Set the texture region of this control's skin.
         *
         * @param region The texture region, in pixels.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setSkinRegion(const Graphics::Rectangle& region, States states = kStateAll) noexcept;

        /**
         * Get the texture region of this control's skin for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return The texture region of this control's skin.
         */
        [[nodiscard]] const Graphics::Rectangle& getSkinRegion(State state = NORMAL) const noexcept;

        /**
         * Set the blend color of this control's skin.
         *
         * @param color The new blend color.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setSkinColor(const Math::Vector4& color, States states = kStateAll) noexcept;

        /**
         * Get the blend color of this control's skin for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return The blend color of this control's skin.
         */
        [[nodiscard]] const Math::Vector4& getSkinColor(State state = NORMAL) const noexcept;

        /**
         * Set this control's margin.
         *
         * @param top Height of top margin.
         * @param bottom Height of bottom margin.
         * @param left Width of left margin.
         * @param right Width of right margin.
         */
        void setMargin(float top, float bottom, float left, float right) noexcept;

        /**
         * Get this control's margin.
         *
         * @return This control's margin.
         */
        [[nodiscard]] const Theme::Margin& getMargin() const noexcept;

        /**
         * Set this control's padding.
         *
         * @param top Height of top padding.
         * @param bottom Height of bottom padding.
         * @param left Width of left padding.
         * @param right Width of right padding.
         */
        void setPadding(float top, float bottom, float left, float right) noexcept;

        /**
         * Get this control's padding.
         *
         * @return This control's padding.
         */
        [[nodiscard]] const Theme::Padding& getPadding() const noexcept;

        /**
         * Set the texture region of an image used by this control.
         *
         * @param id The ID of the image to modify.
         * @param region The new texture region of the image.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setImageRegion(const std::string& id, const Graphics::Rectangle& region,
                            States states = kStateAll) noexcept;

        /**
         * Get the texture region of an image used by this control for a given state.
         *
         * @param id The ID of the image.
         * @param state The state to get this property from.
         *
         * @return The texture region of the specified image.
         */
        [[nodiscard]] const Graphics::Rectangle& getImageRegion(std::string_view id, State state) const noexcept;

        /**
         * Set the blend color of an image used by this control.
         *
         * @param id The ID of the image to modify.
         * @param color The new blend color of the image.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setImageColor(const std::string& id, const Math::Vector4& color, States states = kStateAll) noexcept;

        /**
         * Get the blend color of an image used by this control for a given state.
         *
         * @param id The ID of the image.
         * @param state The state to get this property from.
         *
         * @return The blend color of the specified image.
         */
        [[nodiscard]] const Math::Vector4& getImageColor(std::string_view id, State state) const noexcept;

        /**
         * Get the texture coordinates of an image used by this control for a given state.
         *
         * @param id The ID of the image.
         * @param state The state to get this property from.
         *
         * @return The texture coordinates of the specified image.
         */
        [[nodiscard]] const Theme::UVs& getImageUVs(std::string_view id, State state) const noexcept;

        /**
         * Set the texture region of this control's cursor.
         *
         * @param region The cursor region.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setCursorRegion(const Graphics::Rectangle& region, States states) noexcept;

        /**
         * Get the texture region of this control's cursor for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return The texture region of this control's cursor.
         */
        [[nodiscard]] const Graphics::Rectangle& getCursorRegion(State state) const noexcept;

        /**
         * Set the blend color of this control's cursor.
         *
         * @param color The new blend color.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setCursorColor(const Math::Vector4& color, States states) noexcept;

        /**
         * Get the blend color of this control's cursor for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return The blend color of this control's cursor.
         */
        [[nodiscard]] const Math::Vector4& getCursorColor(State state) noexcept;

        /**
         * Get the texture coordinates of this control's cursor for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return The texture coordinates of this control's cursor.
         */
        [[nodiscard]] const Theme::UVs& getCursorUVs(State state) noexcept;

        /**
         * Set the font used by this control.
         *
         * @param font The new font to use.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setFont(Font* font, States states = kStateAll) noexcept;

        /**
         * Get the font used by this control for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return the font used by this control.
         */
        [[nodiscard]] Font* getFont(State state = NORMAL) const noexcept;

        /**
         * Set this control's font size.
         *
         * @param size The new font size.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setFontSize(unsigned int size, States states = kStateAll) noexcept;

        /**
         * Get this control's font size for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return This control's font size.
         */
        [[nodiscard]] unsigned int getFontSize(State state = NORMAL) const noexcept;

        /**
         * Set this control's text color.
         *
         * @param color The new text color.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setTextColor(const Math::Vector4& color, States states = kStateAll) noexcept;

        /**
         * Get this control's text color for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return This control's text color.
         */
        [[nodiscard]] const Math::Vector4& getTextColor(State state = NORMAL) const noexcept;

        /**
         * Set this control's text alignment.
         *
         * @param alignment The new text alignment.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setTextAlignment(Font::Justify alignment, States states = kStateAll) noexcept;

        /**
         * Get this control's text alignment for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return This control's text alignment for the given state.
         */
        [[nodiscard]] Font::Justify getTextAlignment(State state = NORMAL) const noexcept;

        /**
         * Set whether text is drawn from right to left within this control.
         *
         * @param rightToLeft Whether text is drawn from right to left within this control.
         * @param states The states to set this property on.
         *               One or more members of the Control::State enum, ORed together.
         */
        void setTextRightToLeft(bool rightToLeft, States states = kStateAll) noexcept;

        /**
         * Get whether text is drawn from right to left within this control, for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return Whether text is drawn from right to left within this control, for the given state.
         */
        [[nodiscard]] bool getTextRightToLeft(State state = NORMAL) const noexcept;

        /**
         * Sets the visibility of a control.
         *
         * This is a quick way to hide a control without having to remove it from a form.
         *
         * @param visible true if the control is visible and enabled; false if not-visible and disabled.
         */
        void setVisible(bool visible) noexcept;

        /**
         * Get the visibility of a control.
         *
         * @return true if the control is visible; false if not visible.
         */
        [[nodiscard]] bool isVisible() const noexcept {
            return _visible;
        }

        /**
         * Determines if this control is visible in its hierarchy.
         *
         * A control is visible in its hierarchy if it is visible and all of its parents
         * are also visible.
         */
        [[nodiscard]] bool isVisibleInHierarchy() const noexcept;

        /**
         * Set the opacity of this control.
         *
         * @param opacity The new opacity.
         * @param states The states to set this property on. One or more members of the Control::State
         * enum, OR'ed together.
         */
        void setOpacity(float opacity, States states = kStateAll) noexcept;

        /**
         * Returns how the control draws in a state: its text's font, size, color, alignment and
         * direction, and its opacity.
         *
         * @param state The state.
         * @return The style, a value: change it and give it to setStyle.
         */
        [[nodiscard]] ControlStyle getStyle(State state = NORMAL) const noexcept;

        /**
         * Sets how the control draws in the given states, all at once.
         *
         * @param style The style.
         * @param states The states it is for.
         */
        void setStyle(const ControlStyle& style, States states = kStateAll) noexcept;

        /**
         * Get the opacity of this control for a given state.
         *
         * @param state The state to get this property from.
         *
         * @return The opacity of this control for a given state.
         */
        [[nodiscard]] float getOpacity(State state = NORMAL) const noexcept;

        /**
         * Enables/Disables a control.
         *
         * @param enabled true if the control is enabled; false if disabled.
         */
        virtual void setEnabled(bool enabled) noexcept;

        /**
         * Get whether this control is currently enabled.
         *
         * @return Whether this control is currently enabled.
         */
        [[nodiscard]] bool isEnabled() const noexcept {
            return (_state != DISABLED);
        }

        /**
         * Determines if this control is enabled in its hierarchy.
         *
         * A control is enabled in its hierarchy if it is enabled and all of its parents
         * are also enabled.
         */
        [[nodiscard]] bool isEnabledInHierarchy() const noexcept;

        /**
         * Get this control's current state.
         *
         * @return This control's current state.
         */
        State getState() const noexcept;

        /**
         * Set whether this control consumes input events,
         * preventing them from being passed to the game.
         *
         * @param consume Whether this control consumes input events.
         */
        void setConsumeInputEvents(bool consume) noexcept {
            _consumeInputEvents = consume;
        }

        /**
         * Get whether this control consumes touch events.
         *
         * @return Whether this control consumes touch events.
         */
        [[nodiscard]] bool getConsumeInputEvents() const noexcept {
            return _consumeInputEvents;
        }

        /**
         * Get this control's style.
         *
         * @return This control's style.
         */
        [[nodiscard]] Theme::Style* getStyle() const noexcept {
            return _style;
        }

        /**
         * Set the style this control will use when rendering.
         *
         * @param style The style this control will use when rendering.
         */
        void setStyle(Theme::Style* style) noexcept;

        /**
         * Returns the theme for this control.
         */
        [[nodiscard]] Theme* getTheme() const noexcept {
            return _style ? _style->getTheme() : nullptr;
        }

        /**
         * Get this control's z-index.
         *
         * @return This control's z-index.
         */
        int getZIndex() const noexcept {
            return _zIndex;
        }

        /**
         * Set this control's z-index.
         *
         * @param zIndex The new z-index.
         */
        void setZIndex(int zIndex) noexcept;

        /**
         * Determines if this control accepts focus.
         *
         * @return True if this control accepts focus, false if it does not.
         */
        [[nodiscard]] bool canFocus() const noexcept {
            return _canFocus;
        }

        /**
         * Sets whether or not the control accepts input focus.
         *
         * @param acceptsFocus True if the control should accept input focus, false otherwise.
         */
        void setCanFocus(bool acceptsFocus) noexcept {
            _canFocus = acceptsFocus;
        }

        /**
         * Determines if this control is currently in focus.
         *
         * @return True if the control is currently in focus.
         */
        [[nodiscard]] bool hasFocus() const noexcept;

        /**
         * Sets input focus to this control.
         *
         * If this control accepts focus (the hasFocus method returns true), input focus
         * is set to this control. If this control is a container, the first focusable
         * control within it gains focus.
         *
         * @return True if this control or one of its children successfully gained focus,
         *      false otherwise.
         */
        virtual bool setFocus() noexcept;

        /**
         * Get this control's focus index.
         *
         * @return This control's focus index.
         */
        int getFocusIndex() const noexcept {
            return _focusIndex;
        }

        /**
         * Set this control's focus index.
         *
         * Focus indexes control the order in which input focus changes between controls
         * when using the focus change controls such as the TAB key.
         *
         * Valid focus indexes should be zero or greater, with a negative number indicating
         * an unset focus index.
         *
         * @param focusIndex The new focus index.
         */
        void setFocusIndex(int focusIndex) noexcept {
            _focusIndex = focusIndex;
        }

        /**
         * Returns whether this Control object is a Container or not.
         *
         * @return true if this object is of class Container, false otherwise.
         */
        [[nodiscard]] virtual bool isContainer() const noexcept {
            return false;
        }

        /**
         * Returns this control's parent, or nullptr if this control does not have a parent.
         *
         * @return This control's parent.
         */
        Control* getParent() const noexcept {
            return reinterpret_cast<Control*>(_parent);
        }

        /**
         * Determines if this control is a child (at any level of hierarchy) of the
         * specified control.
         *
         * @param control The control to check.
         * @return True if this control is a direct or indirect child of the specified control.
         */
        [[nodiscard]] bool isChild(Control* control) const noexcept;

        /**
         * Returns this control's top level form, or nullptr if this control does not belong to a form.
         *
         * @return this control's form.
         */
        [[nodiscard]] Form* getTopLevelForm() const noexcept;

        /**
         * Returns true if this control is a T, or derives from it: control->is<Slider>().
         */
        template <typename T>
        [[nodiscard]] bool is() const noexcept {
            return isKindOf(Core::typeId<T>());
        }

        /**
         * Returns true if this control is of the given class, or derives from it. Each control class
         * overrides it; Core::checkedCast and Container::getControl<T> use it.
         *
         * @param type The class, as Core::typeId<T>().
         */
        [[nodiscard]] virtual bool isKindOf(Core::TypeId type) const noexcept {
            return type == Core::typeId<Control>();
        }

        /**
         * Sent when the control is pressed with the mouse or a touch. Connect to it, and keep the
         * connection for as long as you listen:
         *
         *     _startPressed = start->onPress.connect<&Menu::startPressed>(*this);  // void startPressed(Control*)
         */
        ControlSignal onPress;

        /** Sent when the mouse or touch is released after pressing the control. */
        ControlSignal onRelease;

        /** Sent after a press and a release that are both within the control. */
        ControlSignal onClick;

        /** Sent when the control gains the input focus. */
        ControlSignal onFocusGained;

        /** Sent when the control loses the input focus. */
        ControlSignal onFocusLost;

        /**
         * @see AnimationTarget::getAnimationPropertyComponentCount
         */
        unsigned int getAnimationPropertyComponentCount(int propertyId) const noexcept override;

        /**
         * @see AnimationTarget::getAnimationProperty
         */
        void getAnimationPropertyValue(int propertyId, Core::AnimationValue& value) noexcept override;

        /**
         * @see AnimationTarget::setAnimationProperty
         */
        void setAnimationPropertyValue(int propertyId, Core::AnimationValue& value,
                                       float blendWeight = 1.0f) noexcept override;

    protected:
        /**
         *  Constant value representing an unset or invalid contact index.
         */
        static constexpr int _kInvalidContactIndex = -1;

        /**
         * Indicates that the bounds of the control are dirty.
         */
        static constexpr int _kDirtyBounds = 1;

        /**
         * Indicates that the state of the control is dirty.
         */
        static constexpr int _kDirtyState = 2;

        /**
         * Indicates that the x position of the control is a percentage.
         */
        static constexpr int _kBoundsXPercentageBit = 1;

        /**
         * Indicates that the y position of the control is a percentage.
         */
        static constexpr int _kBoundsYPercentageBit = 2;

        /**
         * Indicates that the width of the control is a percentage.
         */
        static constexpr int _kBoundsWidthPercentageBit = 4;

        /**
         * Indicates that the height of the control is a percentage.
         */
        static constexpr int _kBoundsHeightPercentageBit = 8;

        /**
         * Indicates that the radius of the control is a percentage.
         */
        static constexpr int _kBoundsRadiusPercentageBit = 16;

        /**
         * Constructor.
         */
        Control() noexcept;

        /**
         * Hidden copy assignment operator.
         */
        Control& operator=(const Control&) = delete;

        /**
         * Internal method for setting the X position of the control.
         *
         * This method is meant for internal use by the Control or descendent classes
         * who need to modify the position of the control during bounds computation.
         *
         * @see setX(float, bool)
         */
        void setXInternal(float x, bool percentage = false) noexcept;

        /**
         * Internal method for setting the Y position of the control.
         *
         * This method is meant for internal use by the Control or descendent classes
         * who need to modify the position of the control during bounds computation.
         *
         * @see setY(float, bool)
         */
        void setYInternal(float x, bool percentage = false) noexcept;

        /**
         * Internal method for setting the width of the control.
         *
         * The width of the control is set without modifying the existing AutoSize
         * rules for the control.
         *
         * This method is meant for internal use by the Control or descendent classes
         * who need to modify the size of the control during bounds computation.
         *
         * @see setWidth(float, bool)
         */
        void setWidthInternal(float width, bool percentage = false) noexcept;

        /**
         * Internal method for setting the height of the control.
         *
         * The height of the control is set without modifying the existing AutoSize
         * rules for the control.
         *
         * This method is meant for internal use by the Control or descendent classes
         * who need to modify the size of the control during bounds computation.
         *
         * @see setHeight(float, bool)
         */
        void setHeightInternal(float height, bool percentage = false) noexcept;

        /**
         * Get the overlay type corresponding to this control's current state.
         *
         * @return The overlay type corresponding to this control's current state.
         */
        Theme::Style::OverlayType getOverlayType() const noexcept;

        /**
         * Touch callback on touch events.  Controls return true if they consume the touch event.
         *
         * @param evt The touch event that occurred.
         * @param x The x position of the touch in pixels. Left edge is zero.
         * @param y The y position of the touch in pixels. Top edge is zero.
         * @param contactIndex The order of occurrence for multiple touch contacts starting at zero.
         *
         * @return Whether the touch event was consumed by this control.
         *
         * @see Touch::TouchEvent
         */
        [[nodiscard]] virtual bool touchEvent(Input::Touch::TouchEvent evt, int x, int y,
                                              unsigned int contactIndex) noexcept;

        /**
         * Keyboard callback on key events.
         *
         * @param evt The key event that occurred.
         * @param key If evt is KEY_PRESS or KEY_RELEASE then key is the key code from Keyboard::Key.
         *            If evt is KEY_CHAR then key is the unicode value of the character.
         *
         * @return Whether the key event was consumed by this control.
         *
         * @see Keyboard::KeyEvent
         * @see Keyboard::Key
         */
        [[nodiscard]] virtual bool keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept {
            return false;
        }

        /**
         * Mouse callback on mouse events.
         *
         * @param evt The mouse event that occurred.
         * @param x The x position of the mouse in pixels. Left edge is zero.
         * @param y The y position of the mouse in pixels. Top edge is zero.
         * @param wheelDelta The number of mouse wheel ticks. Positive is up (forward), negative is down (backward).
         *
         * @return True if the mouse event is consumed or false if it is not consumed.
         *
         * @see Mouse::MouseEvent
         */
        [[nodiscard]] virtual bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

        /**
         * Gamepad callback on gamepad button changes.
         *
         * @param gamepad The gamepad whose one or more buttons have changed.
         */
        [[nodiscard]] virtual bool gamepadButtonEvent(Input::Gamepad* gamepad) noexcept {
            return false;
        }

        /**
         * Gamepad callback on gamepad trigger changes.
         *
         * @param gamepad The gamepad whose one or more buttons have changed.
         * @param index The index of the trigger that changed.
         */
        [[nodiscard]] virtual bool gamepadTriggerEvent(Input::Gamepad* gamepad, unsigned int index) noexcept {
            return false;
        }

        /**
         * Gamepad callback on gamepad analog joystick changes.
         *
         * @param gamepad The gamepad whose one or more buttons have changed.
         * @param index The index of the joystick that changed.
         */
        [[nodiscard]] virtual bool gamepadJoystickEvent(Input::Gamepad* gamepad, unsigned int index) noexcept {
            return false;
        }

        /**
         * Called each frame to update this control and its children.
         *
         * Any logic that must be performed every frame should be implemented here,
         * such as custom animation or interpolation that depends on time.
         * Layout logic should not be implemented here, but in updateBounds instead.
         *
         * @param elapsedTime Time since last frame.
         */
        virtual void update(float elapsedTime) noexcept;

        /**
         * Called when the state of the control has been updated.
         *
         * When the state of a control is updated (for example, a control becomes active, focused,
         * hovered, disabled, etc), this method is called to allow implementations to update
         * internal data related to control state.
         *
         * @param state The new control state.
         */
        virtual void updateState(State state) noexcept;

        /**
         * Updates the local bounds for this control and its children.
         *
         * Child controls that need to customize their bounds calculation should override this method.
         */
        virtual void updateBounds() noexcept;

        /**
         * Updates the absolute bounds for this control and its children.
         *
         * @param offset Offset to add to the control's position (most often used for scrolling).
         */
        virtual void updateAbsoluteBounds(const Math::Vector2& offset) noexcept;

        /**
         * Indicates that a control will begin drawing into the specified batch.
         *
         * When drawing is finshed (before any other batch can be drawn into), the
         * finishBatch method should be called.
         *
         * @param form The form beign drawn.
         * @param batch The sprite batch to be drawn into.
         */
        void startBatch(Form* form, Graphics::SpriteBatch* batch) noexcept;

        /**
         * Called after a batch has been drawn into and before any other batch is used.
         *
         * @param form The form being drawn.
         * @param batch The batch that was previously started (via Control::startBatch).
         */
        void finishBatch(Form* form, Graphics::SpriteBatch* batch) noexcept;

        /**
         * Draws the control.
         *
         * Implementations of Control are expected to perform all drawing into a SpriteBatch.
         * Batches should not be explicitly started or finished, but instead should be passed
         * to Control::prepare(Form*, SpriteBatch*). This will handle automatically starting
         * and finishing the batch when neccessary.
         *
         * @param form The top level form being drawn.
         * @param clip The clipping rectangle.
         *
         * @return The number of draw calls issued.
         */
        virtual unsigned int draw(Form* form, const Graphics::Rectangle& clip) noexcept;

        /**
         * Draws the themed border and background of a control.
         *
         * Implementations of Control are expected to perform all drawing into a SpriteBatch.
         * Batches should not be explicitly started or finished, but instead should be passed
         * to Control::prepare(Form*, SpriteBatch*). This will handle automatically starting
         * and finishing the batch when neccessary.
         *
         * @param form The top level form being drawn.
         * @param clip The clipping rectangle of this control's parent container.
         *
         * @return The number of draw calls issued.
         */
        [[nodiscard]] virtual unsigned int drawBorder(Form* form, const Graphics::Rectangle& clip) noexcept;

        /**
         * Draw the images associated with this control.
         *
         * Implementations of Control are expected to perform all drawing into a SpriteBatch.
         * Batches should not be explicitly started or finished, but instead should be passed
         * to Control::prepare(Form*, SpriteBatch*). This will handle automatically starting
         * and finishing the batch when neccessary.
         *
         * @param form The top level form being drawn.
         * @param clip The clipping rectangle of this control's parent container.
         *
         * @return The number of draw calls issued.
         */
        [[nodiscard]] virtual unsigned int drawImages(Form* form, const Graphics::Rectangle& position) noexcept {
            return 0;
        }

        /**
         * Draw this control's text.
         *
         * Implementations of Control are expected to perform all drawing into a SpriteBatch.
         * Batches should not be explicitly started or finished, but instead should be passed
         * to Control::prepare(Form*, SpriteBatch*). This will handle automatically starting
         * and finishing the batch when neccessary.
         *
         * @param form The top level form being drawn.
         * @param clip The clipping rectangle of this control's parent container.
         *
         * @return The number of draw calls issued.
         */
        [[nodiscard]] virtual unsigned int drawText(Form* form, const Graphics::Rectangle& position) noexcept {
            return 0;
        }

        /**
         * Initializes the control.
         *
         * @param typeName The type name of the control being initalized.
         * @param style The style to apply to this control (optional).
         * @param properties The properties to set on this control (optional).
         */
        virtual void initialize(const std::string& typeName, Theme::Style* style,
                                Scenes::Properties* properties) noexcept;

        /**
         * Get a Control::State enum from a matching string.
         *
         * @param state The string to match.
         *
         * @return The Control::State enum that matches the given string.
         */
        [[nodiscard]] static State getState(const std::string& state) noexcept;

        /**
         * Get a Theme::ThemeImage from its ID, for a given state.
         *
         * @param id The ID of the image to retrieve.
         * @param state The state to get this image from.
         *
         * @return The requested Theme::ThemeImage, or an empty image from the controls theme if none was found.
         */
        [[nodiscard]] Theme::ThemeImage* getImage(std::string_view id, State state) noexcept;

        /**
         * Sends an event: calls controlEvent, then emits the event's signal if it is one of
         * Control's. A control type that sends ValueChanged, TextChanged or Activated emits its own
         * signal after this.
         *
         * @param event The event to send.
         */
        void notify(Event event) noexcept;

        /**
         * Returns Control's signal for an event, or nullptr for an event that a control type sends
         * on a signal of its own.
         *
         * @param event The event.
         */
        [[nodiscard]] ControlSignal* getSignal(Event event) noexcept;

        /**
         * Called when this control sends an event, before the event's signal is emitted, so a
         * control type can react to its own events (a check box toggles on Click).
         *
         * @param event The event.
         */
        virtual void controlEvent(Event event) noexcept {}

        /**
         * Sets dirty bits for the control.
         *
         * Valid bits are any of the "DIRTY_xxx" constants from the Control class.
         *
         * @param bits Dirty bits to set.
         */
        void setDirty(int bits) noexcept {
            _dirtyBits |= bits;
        }

        /**
         * Determines if the specified bit is dirty.
         *
         * @param bit The bit to check.
         */
        [[nodiscard]] bool isDirty(int bit) const noexcept {
            return (_dirtyBits & bit) == bit;
        }

        /**
         * Gets the Alignment by string.
         *
         * @param alignment The string representation of the Alignment type.
         * @return The Alignment enum value corresponding to the given string.
         */
        [[nodiscard]] static Alignment getAlignment(std::string_view alignment) noexcept;

        /**
         * Converts a string in the format of either 'N' or 'N%' (where N is a number)
         * into its value and sets a flag to indicate if it should be treated as a percentage.
         *
         * @param s A string in the format of either 'N' or 'N%' (where N is a number)
         * @param isPercentage Set to true if the returned value should be treated as a percentage
         * @return The number contained within the string
         */
        [[nodiscard]] static float parseCoord(std::string_view s, bool* isPercentage) noexcept;

        /**
         * Converts a string in the format of either 'N, N' or 'N%, N%' (where N is a number)
         * into its values and sets flags to indicate which numbers should be treated as percentages
         *
         * @param s A string in the format of either 'N, N' or 'N%, N%' (where N is a number)
         * @param v1 Set to the value of the first number in the string
         * @param v2 Set to the value of the second number in the string
         * @param v1Percentage Set to true if the first number should be treated as a percentage
         * @param v2Percentage Set to true if the second number should be treated as a percentage
         * @return true if the string was parsed
         */
        [[nodiscard]] static bool parseCoordPair(std::string_view, float* v1, float* v2, bool* v1Percentage,
                                                 bool* v2Percentage) noexcept;

        /**
         * The Control's ID.
         */
        std::string _id{};

        /**
         * Bits indicating whether bounds values are absolute values or percentages.
         */
        int _boundsBits{0};

        /**
         * Local bounds, relative to parent container's clipping window, possibly stored as percentages
         * (see _boundsBits).
         */
        Graphics::Rectangle _relativeBounds{};

        /**
         * Local bounds, relative to parent container's clipping window, and desired size.
         */
        Graphics::Rectangle _bounds{};

        /**
         * Local bounds, relative to parent container's clipping window, including border and padding, after clipping.
         */
        Graphics::Rectangle _clipBounds{};

        /**
         * Absolute bounds, including border and padding, before clipping.
         */
        Graphics::Rectangle _absoluteBounds{};

        /**
         * Absolute bounds, including border and padding, after clipping.
         */
        Graphics::Rectangle _absoluteClipBounds{};

        /**
         * Absolute bounds of content area (i.e. without border and padding), before clipping.
         */
        Graphics::Rectangle _viewportBounds{};

        /**
         * Absolute bounds of content area (i.e. without border and padding), after clipping.
         */
        Graphics::Rectangle _viewportClipBounds{};

        /**
         * Control dirty bits.
         */
        int _dirtyBits{_kDirtyBounds | _kDirtyState};

        /**
         * Flag for whether the Control consumes input events.
         */
        bool _consumeInputEvents{true};

        /**
         * The Control's Alignment
         */
        Alignment _alignment{ALIGN_TOP_LEFT};

        /**
         * The Control's auto size mode.
         */
        AutoSize _autoSize{AUTO_SIZE_BOTH};

        /**
         * The Control's Theme::Style.
         */
        Theme::Style* _style{nullptr};

        /**
         * The control is not visible and _state become DISABLED if false.
         */
        bool _visible{true};

        /**
         * The current opacity of the control.
         */
        float _opacity{0.0f};

        /**
         * The z-order of the control.
         */
        int _zIndex{-1};

        /**
         * The contact index assigned to this control.
         */
        int _contactIndex{_kInvalidContactIndex};

        /**
         * The focus order of the control.
         */
        int _focusIndex{-1};

        /**
         * Whether or not the control accepts input focus.
         */
        bool _canFocus{false};

        /**
         * This control's current state.
         */
        State _state{NORMAL};

        /**
         * The control's parent container.
         */
        Container* _parent{nullptr};

    private:
        /*
         * Constructor.
         */
        Control(const Control& copy) noexcept;

        [[nodiscard]] bool updateBoundsInternal(const Math::Vector2& offset) noexcept;

        [[nodiscard]] AutoSize parseAutoSize(std::string_view str) noexcept;

        // Calls f with the overlay of each of the given states (Control.cpp).
        template <typename F>
        void forEachOverlay(States states, F&& f) noexcept;

        Theme::Style::Overlay* getOverlay(Control::State state) const noexcept;

        void overrideStyle() noexcept;

        void overrideThemedProperties(Scenes::Properties* properties, States states) noexcept;

        void setImageList(Theme::ImageList* imageList, States states = kStateAll) noexcept;

        void setCursor(Theme::ThemeImage* cursor, States states = kStateAll) noexcept;

        void setSkin(Theme::Skin* skin, States states = kStateAll) noexcept;

        [[nodiscard]] Theme::Skin* getSkin(State state) noexcept;

        /** Holds the theme of _style (see _theme); call it whenever _style changes. */
        void holdTheme() noexcept;

        /**
         * The control's own copy of its style, made by overrideStyle(), or null while _style is a
         * style of the theme. _style points at this copy while there is one.
         */
        std::unique_ptr<Theme::Style> _ownedStyle;

        /**
         * The theme of _style, which owns the style (and its images and fonts): held so that the
         * theme lives as long as a control uses it.
         */
        std::shared_ptr<Theme> _theme;
        Theme::Skin* _skin{nullptr};
    };

}  // namespace OnePlay::UI

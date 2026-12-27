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

#include <optional>

namespace OnePlay::Input {
    class Gamepad;
}  // namespace OnePlay::Input

namespace OnePlay::UI {

    /**
     * Whether a width and a height are in pixels or percentages of the control's size:
     * setInnerRegionSize(size, {.heightPercentage = true}).
     */
    struct SizeUnits {
        bool widthPercentage{false};   ///< The width is a percentage of the control's width.
        bool heightPercentage{false};  ///< The height is a percentage of the control's height.
    };

    /**
     * JoystickControl forward declaration.
     */
    class JoystickControl;

    /** Shared pointer type for JoystickControl. */
    using JoystickControlPtr = std::shared_ptr<JoystickControl>;

    /**
     * Defines a control representing a joystick (axis).
     *
     * This is used in virtual Gamepad instances.
     */
    class JoystickControl : public Control {
        friend class Container;
        friend class VirtualGamepad;
        friend class ControlFactory;

    public:
        /**
         * Creates a new Joystick control.
         *
         * @param id The joystick ID.
         * @param style The joystick style.
         *
         * @return The new joystick.
         */
        [[nodiscard]] static JoystickControlPtr create(const std::string& id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "JoystickControl"
         */
        std::string_view getTypeName() const noexcept override {
            return "JoystickControl";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<JoystickControl>() || Control::isKindOf(type);
        }

        /** The type of the joystick's signals: each passes the control that sent the event. */
        using JoystickControlSignal = Core::Signal<JoystickControl, JoystickControl*>;

        /** Sent when the joystick moves. Keep the connection for as long as you listen. */
        JoystickControlSignal onValueChanged;

        /**
         * Gets the value (2-dimensional direction) of the joystick.
         *
         * @return The value of the joystick.
         */
        const Math::Vector2& getValue() const noexcept {
            return _value;
        }

        /**
         * Sets the image size of the inner region of the joystick. Does not do anything if there is no
         * inner image region defined.
         *
         * @param size The size of the inner region of the joystick. (x, y) == (width, height)
         * @param units Whether the width and the height are percentages of this control's size.
         */
        void setInnerRegionSize(const Math::Vector2& size, SizeUnits units = {}) noexcept;

        /**
         * Gets the image size of the inner region of the joystick. Returns (0,0) if there is no inner
         * image region defined.
         *
         * @param units Set to whether the width and the height are percentages of this control's size.
 of the joystick. (x, y) == (width, height)
         */
        const Math::Vector2& getInnerRegionSize(SizeUnits* units = nullptr) const noexcept;

        /**
         * Sets the image size of the outer region of the joystick. Does not do anything if there is no
         * outer image region defined.
         *
         * @param size The size of the outer region of the joystick. (x, y) == (width, height)
         * @param units Whether the width and the height are percentages of this control's size.
         */
        void setOuterRegionSize(const Math::Vector2& size, SizeUnits units = {}) noexcept;

        /**
         * Gets the image size of the outer region of the joystick. Returns (0,0) if there is no outer
         * image region defined.
         *
         * @param units Set to whether the width and the height are percentages of this control's size.
 of the joystick. (x, y) == (width, height)
         */
        const Math::Vector2& getOuterRegionSize(SizeUnits* units = nullptr) const noexcept;

        /**
         * Sets whether relative positioning is enabled or not.
         *
         * Note: The default behavior is absolute positioning, and not relative.
         *
         * @param relative Whether relative positioning should be enabled or not.
         */
        void setRelative(bool relative) noexcept {
            _relative = relative;
        }

        /**
         * Gets whether absolute positioning is enabled or not.
         *
         * Note: The default behavior is absolute positioning, and not relative.
         *
         * @return <code>true</code> if relative positioning is enabled; <code>false</code> otherwise.
         */
        [[nodiscard]] bool isRelative() const noexcept {
            return _relative;
        }

        /**
         * Gets the index of this joystick across all joysticks on a form.
         *
         * @return The index of this joystick on a form.
         */
        unsigned int getIndex() const noexcept {
            return _index;
        }

        /**
         * Sets the radius of joystick motion
         *
         * @param radius The radius to be set.
         * @param isPercentage If the radius value is a percentage value of the relative size of this control
         */
        void setRadius(float radius, bool isPercentage = false) noexcept;

        /**
         * Gets the radius of joystick motion
         *
         * @return The radius of joystick motion
         */
        float getRadius() const noexcept {
            return _radiusCoord;
        }

        /**
         * Determines if the radius of joystick motion is a percentage value of the relative size of this control
         *
         * @return True if the radius of joystick motion is a percentage value of the relative size of this control
         */
        [[nodiscard]] bool isRadiusPercentage() const noexcept {
            return _boundsBits & _kBoundsRadiusPercentageBit;
        }

        /**
         * Default Constructor.
         */
        JoystickControl() = default;

        /**
         * Destructor.
         */
        ~JoystickControl() override;

    protected:
        /**
         * Create a joystick control with a given style and properties.
         *
         * @param style The style to apply to this joystick.
         * @param properties A properties object containing a definition of the joystick.
         *
         * @return The new joystick as a shared_ptr.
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
         * @see Control::updateAbsoluteBounds
         */
        void updateAbsoluteBounds(const Math::Vector2& offset) noexcept override;

        /**
         * @see Control::drawImages
         */
        [[nodiscard]] unsigned int drawImages(Form* form, const Graphics::Rectangle& clip) noexcept override;

    private:
        /** Sends ValueChanged: the hook, then onValueChanged. */
        void valueChanged() noexcept;

        JoystickControl(const JoystickControl& copy) noexcept;

        void setRegion(const Math::Vector2& regionSizeIn, Math::Vector2& regionSizeOut, int& regionBoundsBitsOut,
                       SizeUnits units) noexcept;

        void getRegion(Math::Vector2& regionOut, int& regionBoundsBitsOut,
                       const std::string& regionPropertyId) noexcept;

        [[nodiscard]] Math::Vector2 getPixelSize(const Math::Vector2& region,
                                                 const int regionBoundsBits) const noexcept;

        [[nodiscard]] Math::Vector2 getPixelSize(const Theme::ThemeImage* image) const noexcept;

        [[nodiscard]] Theme::ThemeImage* getNonEmptyImage(std::string_view id, Control::State state) noexcept;

        void updateAbsoluteSizes() noexcept;

        void setBoundsBit(bool set, int& bitSetOut, int bit) const noexcept {
            set ? bitSetOut |= bit : bitSetOut &= ~bit;
        }

        float _radiusCoord{1.0f};
        std::optional<Math::Vector2> _innerRegionCoord;
        std::optional<Math::Vector2> _outerRegionCoord;
        int _innerRegionCoordBoundsBits{0};
        int _outerRegionCoordBoundsBits{0};
        float _radiusPixels{1.0f};
        std::optional<Math::Vector2> _innerSizePixels;
        std::optional<Math::Vector2> _outerSizePixels;
        Graphics::Rectangle _screenRegionPixels{};
        bool _relative{true};
        Math::Vector2 _value{Math::Vector2::zero()};
        Math::Vector2 _displacement{Math::Vector2::zero()};
        unsigned int _index{0};
    };

}  // namespace OnePlay::UI

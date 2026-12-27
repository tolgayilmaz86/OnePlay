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
#include <oneplay/ui/Control.h>
#include <oneplay/ui/Layout.h>

namespace OnePlay::UI {

    /**
     * Defines a container that contains zero or more controls.
     */
    class Container;

    /** Shared pointer type for Container. */
    using ContainerPtr = std::shared_ptr<Container>;

    class Container : public Control {
        friend class Form;
        friend class FormManager;
        friend class Control;
        friend class ControlFactory;

    public:
        /**
         * Constant used to auto-hide scrollbars.
         */
        static constexpr int kAnimateScrollbarOpacity = 8;

        /**
         * The definition for container scrolling.
         */
        enum class Scroll : std::uint8_t {
            SCROLL_NONE = 0,
            SCROLL_HORIZONTAL = 0x01,
            SCROLL_VERTICAL = 0x02,
            SCROLL_BOTH = SCROLL_HORIZONTAL | SCROLL_VERTICAL
        };
        using enum Scroll;

        /** A set of scroll directions. */
        using ScrollDirections = Core::Flags<Scroll>;

        [[nodiscard]] friend constexpr ScrollDirections operator|(Scroll a, Scroll b) noexcept {
            return ScrollDirections(a) | b;
        }

        /**
         * Defines supported focus chagne directions.
         */
        enum class Direction : std::uint8_t {
            UP = 0x01,
            DOWN = 0x02,
            LEFT = 0x04,
            RIGHT = 0x08,
            NEXT = 0x10,
            PREVIOUS = 0x20
        };
        using enum Direction;

        /** A set of focus directions. */
        using Directions = Core::Flags<Direction>;

        [[nodiscard]] friend constexpr Directions operator|(Direction a, Direction b) noexcept {
            return Directions(a) | b;
        }

        /**
         * Creates a new container.
         *
         * @param id The container ID.
         * @param style The container style (optional).
         * @param layout The container layout (optional).
         *
         * @return The new container.
         */
        [[nodiscard]] static ContainerPtr create(const std::string& id, Theme::Style* style = nullptr,
                                                 Layout::Type layout = Layout::LAYOUT_ABSOLUTE) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "Container"
         */
        std::string_view getTypeName() const noexcept override {
            return "Container";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<Container>() || Control::isKindOf(type);
        }

        /**
         * Get this container's layout.
         *
         * @return This container's layout object.
         */
        Layout* getLayout() const noexcept {
            return _layout.get();
        }

        /**
         * Sets the layout type for this container.
         *
         * @param type The new layout type for the container.
         */
        void setLayout(Layout::Type type) noexcept;

        /**
         * Adds a new control to this container.
         *
         * @param control The control to add (as shared_ptr).
         *
         * @return The index assigned to the new Control.
         */
        unsigned int addControl(const ControlPtr& control) noexcept;

        /**
         * Inserts a control at a specific index; past the end, it is added at the end.
         *
         * @param control The control to insert.
         * @param index The index at which to insert the control.
         */
        void insertControl(const ControlPtr& control, unsigned int index) noexcept;

        /**
         * Remove a control at a specific index.
         *
         * @param index The index from which to remove the control.
         */
        void removeControl(unsigned int index) noexcept;

        /**
         * Remove a control with the given ID.
         *
         * @param id The ID of the control to remove.
         */
        void removeControl(const std::string& id) noexcept;

        /**
         * Remove a specific control.
         *
         * @param control The control to remove.
         */
        void removeControl(Control* control) noexcept;

        /**
         * Get the Control at a specific index.
         *
         * @param index The index at which to retrieve the Control.
         *
         * @return The Control at the given index.
         */
        [[nodiscard]] Control* getControl(unsigned int index) const noexcept;

        /**
         * Returns the control with the given ID, searching child containers too, or nullptr. Prefer
         * getControl<T>, which also checks the control's type.
         *
         * @param id The ID of the Control to search for.
         */
        [[nodiscard]] Control* getControl(std::string_view id) const noexcept;

        /**
         * Returns the control with the given ID as a T, searching child containers too:
         *
         *     Slider* volume = form->getControl<Slider>("volume");
         *
         * @tparam T The control's class, or a class it derives from.
         * @param id The ID of the control.
         * @return The control, or nullptr if there is none with that ID. A control with that ID that
         * is not a T also gives nullptr, and a warning in the log.
         */
        template <Core::DeclaresKind T>
            requires std::derived_from<T, Control>
        [[nodiscard]] T* getControl(std::string_view id) const noexcept {
            Control* control = getControl(id);
            if (!control)
                return nullptr;
            T* typed = Core::checkedCast<T>(control);
            if (!typed)
                warnWrongType(id, control->getTypeName());
            return typed;
        }

        /**
         * Returns the number of child controls for this container.
         *
         * @return The number of child controls.
         */
        unsigned int getControlCount() const noexcept {
            return (unsigned int)_controls.size();
        }

        /**
         * Get the vector of controls within this container.
         *
         * @return The vector of the controls within this container.
         */
        const std::vector<ControlPtr>& getControls() const noexcept {
            return _controls;
        }

        /**
         * Determines if this container is a top level form.
         *
         * @return True if the container is a top level form, false otherwise.
         */
        [[nodiscard]] virtual bool isForm() const noexcept {
            return false;
        }

        /**
         * Sets the allowed scroll directions for this container.
         *
         * @param scroll The allowed scroll directions for this container.
         */
        void setScroll(Scroll scroll) noexcept;

        /**
         * Gets the allowed scroll directions for this container.
         *
         * @return The allowed scroll directions for this container.
         */
        Scroll getScroll() const noexcept {
            return _scroll;
        }

        /**
         * Set whether scrollbars auto hidden when they become static.
         *
         * @param autoHide true to auto hide the scrollbars when they become static.
         */
        void setScrollBarsAutoHide(bool autoHide) noexcept;

        /**
         * Whether scrollbars are always visible, or only visible while scrolling.
         *
         * @return Whether scrollbars are always visible.
         */
        [[nodiscard]] bool isScrollBarsAutoHide() const noexcept {
            return _scrollBarsAutoHide;
        }

        /**
         * Whether this container is currently being scrolled.
         *
         * @return Whether this container is currently being scrolled.
         */
        [[nodiscard]] bool isScrolling() const noexcept;

        /**
         * Stops this container from scrolling if it is currently being scrolled.
         */
        void stopScrolling() noexcept;

        /**
         * Get the friction applied to scrolling velocity for this container.
         */
        float getScrollingFriction() const noexcept {
            return _scrollingFriction;
        }

        /**
         * Get the friction applied to scrolling velocity for this container.
         * A higher value will bring the viewport to a stop sooner.
         */
        void setScrollingFriction(float friction) noexcept {
            _scrollingFriction = friction;
        }

        /**
         * Get the speed added to scrolling velocity on a scroll-wheel event.
         */
        float getScrollWheelSpeed() const noexcept {
            return _scrollWheelSpeed;
        }

        /**
         * Set the speed added to scrolling velocity on a scroll-wheel event.
         */
        void setScrollWheelSpeed(float speed) noexcept {
            _scrollWheelSpeed = speed;
        }

        /**
         * Get an offset of how far this layout has been scrolled in each direction.
         */
        const Math::Vector2& getScrollPosition() const noexcept {
            return _scrollPosition;
        }

        /**
         * Set an offset of how far this layout has been scrolled in each direction.
         */
        void setScrollPosition(const Math::Vector2& scrollPosition) noexcept;

        /**
         * @see AnimationTarget::getAnimation
         */
        [[nodiscard]] Animations::Animation* getAnimation(std::string_view id = {}) const noexcept;

        /**
         * @see Control::isContainer
         */
        [[nodiscard]] bool isContainer() const noexcept override {
            return true;
        }

        /**
         * Get whether this container requires focus in order to handle scroll-wheel events.
         */
        [[nodiscard]] bool getScrollWheelRequiresFocus() const noexcept {
            return _scrollWheelRequiresFocus;
        }

        /**
         * Set whether this container requires focus in order to handle scroll-wheel events.
         * If this property is set to true, scroll-wheel events will only be handled when the container has focus.
         * If this property is set tofalse, scroll-wheel events will only be handled
         * when the container is in the HOVER state.
         *
         * @param required Whether focus is required in order to handle scroll-wheel events.
         */
        void setScrollWheelRequiresFocus(bool required) noexcept {
            _scrollWheelRequiresFocus = required;
        }

        /**
         * @see Control::setFocus
         */
        bool setFocus() noexcept override;

        /**
         * Attempts to switch focus to a child of this container in the specified direction.
         *
         * @param direction The direction for focus change.
         *
         * @return True on success, false if there are no controls to focus on.
         */
        [[nodiscard]] bool moveFocus(Direction direction) noexcept;

        /**
         * Returns the currently active control for this container.
         *
         * @return This container's active control.
         */
        [[nodiscard]] Control* getActiveControl() const noexcept {
            return _activeControl.lock().get();
        }

        /**
         * Sets the active control for this container.
         *
         * A container's active control is the control that will receive focus
         * when the container receives focus.
         *
         * @param control The container's new active control (must be a child of this container).
         */
        void setActiveControl(Control* control) noexcept;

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

        /**
         * Constructor.
         */
        Container() noexcept;

        /**
         * Destructor.
         */
        ~Container() override;

    protected:
        /**
         * Create a container with a given style and properties, including a list of controls.
         *
         * @param style The style to apply to this container.
         * @param properties A properties object containing a definition of the container and its nested
         * controls (optional).
         *
         * @return The new container as a shared_ptr.
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties = nullptr) noexcept;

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

        // The width and the height the visible children reach, for sizing to them.
        [[nodiscard]] float childrenWidth() const noexcept;
        [[nodiscard]] float childrenHeight() const noexcept;

        /**
         * @see Control::updateAbsoluteBounds
         */
        void updateAbsoluteBounds(const Math::Vector2& offset) noexcept override;

        /**
         * Updates the bounds for this container's child controls.
         */
        [[nodiscard]] bool updateChildBounds() noexcept;

        /**
         * Sets the specified dirty bits for all children within this container.
         *
         * @param bits The bits to set.
         * @param recursive If true, set the bits recursively on all children and their children.
         */
        void setChildrenDirty(int bits, bool recursive) noexcept;

        /**
         * Gets a Layout::Type enum from a matching string.
         *
         * @param layoutString The layout string to parse
         * @return The parsed layout type.
         */
        [[nodiscard]] static Layout::Type getLayoutType(std::string_view layoutString) noexcept;

        /**
         * Creates a layout for the specified layout type.
         *
         * @param type The type of layout to create.
         * @return The new Layout.
         */
        [[nodiscard]] static LayoutPtr createLayout(Layout::Type type) noexcept;

        /**
         * Adds controls nested within a properties object to this container.
         *
         * @param properties The properties to use.
         */
        void addControls(Scenes::Properties* properties) noexcept;

        /**
         * @see Control::draw
         */
        unsigned int draw(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * Update scroll position and velocity.
         */
        void updateScroll() noexcept;

        /**
         * Sorts controls by Z-Order (for absolute layouts only).
         * This method is used by controls to notify their parent container when
         * their Z-Index changes.
         */
        void sortControls() noexcept;

        /**
         * Applies touch events to scroll state.
         *
         * @param evt The touch event that occurred.
         * @param x The x position of the touch in pixels. Left edge is zero.
         * @param y The y position of the touch in pixels. Top edge is zero.
         * @param contactIndex The order of occurrence for multiple touch contacts starting at zero.
         *
         * @return Whether the touch event was consumed by scrolling within this container.
         *
         * @see Touch::TouchEvent
         */
        [[nodiscard]] bool touchEventScroll(Input::Touch::TouchEvent evt, int x, int y,
                                            unsigned int contactIndex) noexcept;

        // Starts, continues and ends scrolling with a touch.
        void scrollPress(int x, int y, unsigned int contactIndex) noexcept;
        void scrollMove(int x, int y, unsigned int contactIndex) noexcept;
        void scrollRelease(unsigned int contactIndex) noexcept;

        /**
         * Mouse scroll event callback.
         *
         * @param evt The mouse scroll event that occurred.
         * @param x The x position of the scroll in pixels. Left edge is zero.
         * @param y The y position of the scroll in pixels. Top edge is zero.
         * @param wheelDelta The value change of the mouse's scroll wheel.
         *
         * @return Whether the scroll event was consumed by scrolling within this container.
         *
         * @see Mouse::MouseEvent
         */
        [[nodiscard]] bool mouseEventScroll(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

        /**
         * Get a Scroll enum from a matching string.
         *
         * @param scroll A string representing a Scroll enum.
         *
         * @return The Scroll enum value that matches the given string.
         */
        [[nodiscard]] static Scroll getScroll(std::string_view scroll) noexcept;

        /**
         * The container's layout.
         */
        LayoutPtr _layout{nullptr};
        /**
         * List of controls within the container.
         */
        std::vector<ControlPtr> _controls;
        /**
         * The active control for the container.
         */
        std::weak_ptr<Control> _activeControl;  // One of _controls; weak, so it never dangles.
        /**
         * Scrollbar top cap image.
         */
        Theme::ThemeImage* _scrollBarTopCap{nullptr};
        /**
         * Scrollbar vertical track image.
         */
        Theme::ThemeImage* _scrollBarVertical{nullptr};
        /**
         * Scrollbar bottom cap image.
         */
        Theme::ThemeImage* _scrollBarBottomCap{nullptr};
        /**
         * Scrollbar left cap image.
         */
        Theme::ThemeImage* _scrollBarLeftCap{nullptr};
        /**
         * Scrollbar horizontal track image.
         */
        Theme::ThemeImage* _scrollBarHorizontal{nullptr};
        /**
         * Scrollbar horizontal image.
         */
        Theme::ThemeImage* _scrollBarRightCap{nullptr};
        /**
         * Flag representing whether scrolling is enabled, and in which directions.
         */
        Scroll _scroll{SCROLL_NONE};
        /**
         * Scroll bar bounds.
         */
        Graphics::Rectangle _scrollBarBounds{Graphics::Rectangle::empty()};
        /**
         * How far this layout has been scrolled in each direction.
         */
        Math::Vector2 _scrollPosition{Math::Vector2::zero()};
        /**
         * Whether the scrollbars should auto-hide. Default is false.
         */
        bool _scrollBarsAutoHide{false};
        /**
         * Used to animate scrollbars fading out.
         */
        float _scrollBarOpacity{1.0f};
        /**
         * Whether the user is currently touching / holding the mouse down within this layout's container.
         */
        bool _scrolling{false};
        /**
         * First scrolling touch x position.
         */
        int _scrollingVeryFirstX{0};
        /**
         * First scrolling touch y position.
         */
        int _scrollingVeryFirstY{0};
        /**
         * First scrolling touch x position since last change in direction.
         */
        int _scrollingFirstX{0};
        /**
         * First scrolling touch y position since last change in direction.
         */
        int _scrollingFirstY{0};
        /**
         * The last y position when scrolling.
         */
        int _scrollingLastX{0};
        /**
         * The last x position when scrolling.
         */
        int _scrollingLastY{0};
        /**
         * Time we started scrolling horizontally.
         */
        double _scrollingStartTimeX{0.0};
        /**
         * Time we started scrolling vertically.
         */
        double _scrollingStartTimeY{0.0};
        /**
         * The last time we were scrolling.
         */
        double _scrollingLastTime{0.0};
        /**
         * Speed to continue scrolling at after touch release or a scroll-wheel event.
         */
        Math::Vector2 _scrollingVelocity{Math::Vector2::zero()};
        /**
         * Friction dampens velocity.
         */
        float _scrollingFriction{1.0};
        /**
         * Amount to add to scrolling velocity on a scroll-wheel event;
         */
        float _scrollWheelSpeed{400.0f};
        /**
         * Are we scrolling to the right?
         */
        bool _scrollingRight{false};
        /**
         * Are we scrolling down?
         */
        bool _scrollingDown{false};
        /**
         * Locked to scrolling vertically by grabbing the scrollbar with the mouse.
         */
        bool _scrollingMouseVertically{false};
        /**
         * Locked to scrolling horizontally by grabbing the scrollbar with the mouse.
         */
        bool _scrollingMouseHorizontally{false};

    private:
        /** Logs that the control with the given ID is not of the type asked for. */
        static void warnWrongType(std::string_view id, std::string_view actualType) noexcept;

        /**
         * Constructor.
         */
        Container(const Container& copy) noexcept;

        static constexpr int _kMaxContactIndices = 10;

        [[nodiscard]] bool moveFocusNextPrevious(Direction direction) noexcept;

        // Returns our child that has the focus, or holds the control that has it; or nullptr.
        [[nodiscard]] Control* focusedChild() noexcept;

        // Returns the focusable child next (or previous) after the given one by focus index, or the
        // first (or last) without one; counts the focusable children if asked to.
        [[nodiscard]] Control* findFocusTarget(Direction direction, const Control* after, int* focusableCount) noexcept;
        [[nodiscard]] bool moveFocusDirectional(Direction direction) noexcept;

        // Starts scrolling at the given horizontal and vertical speeds.
        void startScrolling(float x, float y, bool resetTime = true) noexcept;

        void clearContacts() noexcept;

        // Stops the scrollbars fading out and shows them fully.
        void showScrollBars() noexcept;

        // Moves the scrollbar fade-out on to the current game time.
        void updateScrollBarFade() noexcept;
        [[nodiscard]] bool inContact() const noexcept;

        // Game time the scrollbars started fading out, or a negative value while they are not fading.
        double _scrollBarFadeStart{-1.0};
        int _zIndexDefault{0};
        bool _selectButtonDown{false};
        double _lastFrameTime{0.0};

        float _totalWidth{0.0f};
        float _totalHeight{0.0f};
        bool _contactIndices[_kMaxContactIndices]{false};
        bool _initializedWithScroll{false};
        bool _scrollWheelRequiresFocus{false};
    };

}  // namespace OnePlay::UI

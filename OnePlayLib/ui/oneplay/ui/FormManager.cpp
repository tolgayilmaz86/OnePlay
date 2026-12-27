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
#include <oneplay/ui/Container.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/FormManager.h>
#include <oneplay/ui/UIController.h>

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;

// Scroll speed when using a joystick.
static constexpr auto kGamepadScrollSpeed = 600.0f;
// Distance a joystick must be pushed in order to trigger focus-change and/or scrolling.
static constexpr auto kJoystickThreshold = 0.75f;
// If the DPad or joystick is held down, this is the initial delay in milliseconds between focus changes.
static constexpr double kGamepadFocusRepeatDelay = 300.0;  // milliseconds, compared with game time

namespace OnePlay::UI {

    using enum Control::State;
    using enum Container::Scroll;
    using enum Container::Direction;

    //----------------------------------------------------------------------------
    FormManager::~FormManager() {
        // The forms that outlive the UI module forget it.
        _forms.forEach([](Form* form) {
            form->_manager = nullptr;
        });
    }

    //----------------------------------------------------------------------------
    FormManager* FormManager::find() noexcept {
        if (!Game::hasInstance())
            return nullptr;
        UIController* controller = Game::getInstance()->getModule<UIController>();
        return controller ? &controller->getFormManager() : nullptr;
    }

    //----------------------------------------------------------------------------
    ControlPtr FormManager::hold(Control* control) noexcept {
        return control ? control->weak_from_this().lock() : nullptr;
    }

    //----------------------------------------------------------------------------
    void FormManager::add(Form& form) noexcept {
        _forms.add(&form);
        form._manager = this;
    }

    //----------------------------------------------------------------------------
    void FormManager::remove(Form& form) noexcept {
        _forms.remove(&form);
        form._manager = nullptr;
    }

    //----------------------------------------------------------------------------
    Form* FormManager::getForm(std::string_view id) noexcept {
        Form* found = nullptr;
        _forms.forEachWhile([&id, &found](Form* form) {
            if (id == form->getId())
                found = form;
            return found == nullptr;
        });
        return found;
    }

    //----------------------------------------------------------------------------
    Control* FormManager::getFocusControl() const noexcept {
        return _focusControl.lock().get();
    }

    //----------------------------------------------------------------------------
    Control* FormManager::getActiveControl(unsigned int touchPoint) const noexcept {
        if (touchPoint >= Touch::kMaxTouchPoints)
            return nullptr;
        return _activeControl[touchPoint].lock().get();
    }

    //----------------------------------------------------------------------------
    Control* FormManager::activeControl(std::size_t touchPoint) const noexcept {
        return _activeControl[touchPoint].lock().get();
    }

    //----------------------------------------------------------------------------
    void FormManager::update(float elapsedTime) noexcept {
        pollGamepads();

        _forms.forEach([elapsedTime](Form* form) {
            if (form->isEnabled() && form->isVisible())
                form->update(elapsedTime);
        });
    }

    //----------------------------------------------------------------------------
    bool FormManager::screenToForm(Control* ctrl, int* x, int* y) noexcept {
        Form* form = ctrl->getTopLevelForm();
        if (!form)
            return false;

        if (!form->_node)
            return true;

        // Form is attached to a scene node, so project the screen space point into the
        // form's coordinate space (which may be transformed by the node).
        Vector3 point;
        if (!form->projectPoint(*x, *y, &point))
            return false;

        *x = (int)point.x;
        *y = form->_absoluteBounds.height - (int)point.y;

        return true;
    }

    //----------------------------------------------------------------------------
    Control* FormManager::findInputControl(int* x, int* y, bool focus, unsigned int contactIndex) noexcept {
        // The newest form first: forms created later are drawn over the earlier ones.
        Control* found = nullptr;
        _forms.forEachWhile(
            [&](Form* form) {
                if (!form->isEnabled() || !form->isVisible())
                    return true;

                // Convert to local form coordinates
                int formX = *x;
                int formY = *y;
                if (!screenToForm(form, &formX, &formY))
                    return true;

                // Search for an input control within this form
                if (Control* ctrl = findInputControl(form, formX, formY, focus, contactIndex)) {
                    *x = formX;
                    *y = formY;
                    found = ctrl;
                    return false;
                }

                // If the form consumes input events and the point intersects the form,
                // don't traverse other forms below it.
                return !(form->_consumeInputEvents && form->_absoluteClipBounds.contains(formX, formY));
            },
            Utils::ReentrantList<Form*>::Order::Backward);
        return found;
    }

    //----------------------------------------------------------------------------
    Control* FormManager::findInputControl(Control* control, int x, int y, bool focus,
                                           unsigned int contactIndex) noexcept {
        if (!(control->_visible && control->isEnabled()))
            return nullptr;

        Control* result = nullptr;

        // Does the passed in control's bounds intersect the specified coordinates - and
        // does the control support the specified input state?
        if (control->_consumeInputEvents && (!focus || control->canFocus())) {
            if (control->_absoluteClipBounds.contains(x, y))
                result = control;
        }

        // If the control has children, search for an input control inside it that also
        // supports the above conditions.
        if (control->isContainer()) {
            Container* container = static_cast<Container*>(control);
            // The last control first: later controls are drawn over the earlier ones.
            for (unsigned int i = container->getControlCount(); i > 0; --i) {
                if (Control* ctrl = findInputControl(container->getControl(i - 1), x, y, focus, contactIndex))
                    return ctrl;
            }
        }

        return result;
    }

    //----------------------------------------------------------------------------
    ControlPtr FormManager::handlePointerPressRelease(int* x, int* y, bool pressed,
                                                      unsigned int contactIndex) noexcept {
        if (contactIndex >= Touch::kMaxTouchPoints)
            return nullptr;

        // Held, here and by the caller: the handlers of the events may release the control.
        ControlPtr ctrl;

        int newX = *x;
        int newY = *y;

        if (pressed) {
            // Update active state changes
            ctrl = hold(findInputControl(&newX, &newY, false, contactIndex));
            if (ctrl != nullptr) {
                setActiveControl(contactIndex, *ctrl, ACTIVE);
                ctrl->notify(Control::Event::Press);
            }
        } else  // !pressed
        {
            const ControlPtr active = _activeControl[contactIndex].lock();

            if (active && active->_state == ACTIVE) {
                // Release happened for an active control (that was pressed)
                ctrl = active;

                // Transform point to form-space
                std::ignore = screenToForm(ctrl.get(), &newX, &newY);

                // No longer any active control
                active->setDirty(Control::_kDirtyState);
                active->_state = NORMAL;
                _activeControl[contactIndex].reset();

                // Fire release event for the previously active control
                active->notify(Control::Event::Release);

                // If the release event was received on the same control that was
                // originally pressed, fire a click event
                if (active->_absoluteClipBounds.contains(newX, newY)) {
                    if (!active->_parent || !active->_parent->isScrolling()) {
                        active->notify(Control::Event::Click);
                    }
                }
            } else {
                // Update active and hover control state on release
                ctrl = hold(findInputControl(&newX, &newY, false, contactIndex));
                if (ctrl) {
                    setActiveControl(contactIndex, *ctrl, HOVER);
                } else {
                    // Control no longer active
                    clearActiveControl(contactIndex);
                }
            }
        }

        *x = newX;
        *y = newY;

        return ctrl;
    }

    //----------------------------------------------------------------------------
    ControlPtr FormManager::handlePointerMove(int* x, int* y, unsigned int contactIndex) noexcept {
        if (contactIndex >= Touch::kMaxTouchPoints)
            return nullptr;

        ControlPtr ctrl;

        // Handle hover control changes on move, only if there is no currently active control
        // (i.e. when the mouse or a finger is not down).
        const ControlPtr active = _activeControl[contactIndex].lock();
        if (active && active->_state == ACTIVE) {
            // Active controls always continue receiving pointer events, even when the pointer
            // is not on top of the control.
            ctrl = active;
            std::ignore = screenToForm(ctrl.get(), x, y);
        } else {
            ctrl = hold(findInputControl(x, y, false, contactIndex));
            if (ctrl)
                setActiveControl(contactIndex, *ctrl, HOVER);  // Update hover control
            else
                clearActiveControl(contactIndex);  // No active/hover control
        }

        return ctrl;
    }

    //----------------------------------------------------------------------------
    void FormManager::setActiveControl(unsigned int contactIndex, Control& control, Control::State state) noexcept {
        Control* previous = activeControl(contactIndex);
        if (previous == &control && control._state == state)
            return;

        if (previous) {
            previous->_state = NORMAL;
            previous->setDirty(Control::_kDirtyState);
        }
        _activeControl[contactIndex] = control.weak_from_this();
        control._state = state;
        control.setDirty(Control::_kDirtyState);
    }

    //----------------------------------------------------------------------------
    void FormManager::clearActiveControl(unsigned int contactIndex) noexcept {
        if (Control* previous = activeControl(contactIndex)) {
            previous->setDirty(Control::_kDirtyState);
            previous->_state = NORMAL;
        }
        _activeControl[contactIndex].reset();
    }

    //----------------------------------------------------------------------------
    void FormManager::controlRemoved(Control* control) noexcept {
        if (getFocusControl() == control) {
            _focusControl.reset();
        }

        if (control->_state == ACTIVE || control->_state == HOVER) {
            for (size_t i = 0; i < Touch::kMaxTouchPoints; ++i) {
                if (activeControl(i) == control) {
                    _activeControl[i].reset();
                }
            }
            control->_state = NORMAL;
        }
    }

    //----------------------------------------------------------------------------
    /**
     * Sends a pointer event to a control: a mouse event goes to its mouse handler, and the left
     * button and moves go on to its touch handler when the mouse handler leaves them.
     */
    bool FormManager::sendToControl(Control& ctrl, const Form::PointerEvent& evt, int x, int y, int param,
                                    unsigned int contactIndex) noexcept {
        if (const Touch::TouchEvent* touchEvent = std::get_if<Touch::TouchEvent>(&evt))
            return ctrl.touchEvent(*touchEvent, x, y, contactIndex);

        const Mouse::MouseEvent mouseEvent = std::get<Mouse::MouseEvent>(evt);
        if (ctrl.mouseEvent(mouseEvent, x, y, param))
            return true;
        switch (mouseEvent) {
            case Mouse::MOUSE_PRESS_LEFT_BUTTON: return ctrl.touchEvent(Touch::TOUCH_PRESS, x, y, 0);
            case Mouse::MOUSE_RELEASE_LEFT_BUTTON: return ctrl.touchEvent(Touch::TOUCH_RELEASE, x, y, 0);
            case Mouse::MOUSE_MOVE: return ctrl.touchEvent(Touch::TOUCH_MOVE, x, y, 0);
            default: return false;
        }
    }

    //----------------------------------------------------------------------------
    /** Sends a pointer event to the nearest scrolling container at or above a control; returns whether it took it. */
    bool FormManager::scrollNearestContainer(Control* ctrl, const Form::PointerEvent& evt, int formX, int formY,
                                             int param) noexcept {
        for (Control* tmp = ctrl; tmp != nullptr; tmp = tmp->_parent) {
            if (!tmp->isContainer())
                continue;
            Container* container = static_cast<Container*>(tmp);
            if (container->_scroll == SCROLL_NONE)
                continue;

            const int x = formX - tmp->_absoluteBounds.x;
            const int y = formY - tmp->_absoluteBounds.y;
            if (const Mouse::MouseEvent* mouseEvent = std::get_if<Mouse::MouseEvent>(&evt))
                return container->mouseEventScroll(*mouseEvent, x, y, param);
            return container->touchEventScroll(std::get<Touch::TouchEvent>(evt), x, y, param);
        }
        return false;
    }

    //----------------------------------------------------------------------------
    void FormManager::focusOnPress(Control* ctrl) noexcept {
        // The pressed control takes the focus, or the nearest parent that can.
        Control* focused = ctrl;
        while (focused && !focused->setFocus())
            focused = focused->_parent;

        // Nothing got focus on this press, so remove current focused control
        if (focused == nullptr)
            setFocusControl(nullptr);
    }

    //----------------------------------------------------------------------------
    // Generic pointer event handler that both touch and mouse events map to.
    //   evt - the mouse or touch event; the left mouse button acts as a touch
    //   x, y - Point of event
    //   param - wheelData for mouse events, contactIndex for touch events
    bool FormManager::pointerEvent(Form::PointerEvent evt, int x, int y, int param) noexcept {
        const Mouse::MouseEvent* mouseEvent = std::get_if<Mouse::MouseEvent>(&evt);
        const Touch::TouchEvent* touchEvent = std::get_if<Touch::TouchEvent>(&evt);
        const bool mouse = mouseEvent != nullptr;

        // Do not process mouse input when mouse is captured
        if (mouse && Game::getInstance()->isMouseCaptured())
            return false;

        const bool press = mouse ? *mouseEvent == Mouse::MOUSE_PRESS_LEFT_BUTTON : *touchEvent == Touch::TOUCH_PRESS;
        const bool release =
            mouse ? *mouseEvent == Mouse::MOUSE_RELEASE_LEFT_BUTTON : *touchEvent == Touch::TOUCH_RELEASE;
        const bool move = mouse ? *mouseEvent == Mouse::MOUSE_MOVE : *touchEvent == Touch::TOUCH_MOVE;

        // Any button press takes the focus.
        const bool pressEvent = press || (mouse && (*mouseEvent == Mouse::MOUSE_PRESS_MIDDLE_BUTTON ||
                                                    *mouseEvent == Mouse::MOUSE_PRESS_RIGHT_BUTTON));

        ControlPtr ctrl;  // held, because the event handlers may release it
        int formX = x;
        int formY = y;
        const unsigned int contactIndex = mouse ? 0 : static_cast<unsigned int>(param);

        if (press || release)
            ctrl = handlePointerPressRelease(&formX, &formY, press, contactIndex);
        else if (move)
            ctrl = handlePointerMove(&formX, &formY, contactIndex);

        // Dispatch input events to all controls that intersect this point
        if (ctrl == nullptr) {
            formX = x;
            formY = y;
            ctrl = hold(findInputControl(&formX, &formY, false, contactIndex));
        }

        if (ctrl == nullptr) {
            // If this was a press event, remove all focus
            if (pressEvent)
                setFocusControl(nullptr);
            return false;
        }

        if (pressEvent)
            focusOnPress(ctrl.get());

        // Dispatch the event from the bottom upwards, until a control intersecting the point consumes the event
        for (; ctrl != nullptr; ctrl = hold(ctrl->getParent())) {
            if (sendToControl(*ctrl, evt, formX - ctrl->_absoluteBounds.x, formY - ctrl->_absoluteBounds.y, param,
                              contactIndex))
                return true;
            if (scrollNearestContainer(ctrl.get(), evt, formX, formY, param))
                return true;

            // Consume all input events anyways?
            if (ctrl->getConsumeInputEvents())
                return true;
        }
        return false;
    }

    //----------------------------------------------------------------------------
    bool FormManager::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        return pointerEvent(evt, x, y, static_cast<int>(contactIndex));
    }

    //----------------------------------------------------------------------------
    bool FormManager::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        return pointerEvent(evt, x, y, wheelDelta);
    }

    //----------------------------------------------------------------------------
    bool FormManager::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        switch (key) {
            case Keyboard::KEY_ESCAPE: return false;  // ignore escape key presses

            case Keyboard::KEY_SHIFT:
                if (evt == Keyboard::KEY_PRESS)
                    _shiftKeyDown = true;
                else if (evt == Keyboard::KEY_RELEASE)
                    _shiftKeyDown = false;
                break;
            default: break;
        }

        // Handle focus changing
        const ControlPtr focus = _focusControl.lock();
        if (focus) {
            switch (evt) {
                case Keyboard::KEY_CHAR:
                    switch (key) {
                        case Keyboard::KEY_TAB:
                            if (focus->_parent) {
                                if (focus->_parent->moveFocus(_shiftKeyDown ? Container::PREVIOUS : Container::NEXT))
                                    return true;
                            }
                            break;
                        default: break;
                    }
                    break;
                default: break;
            }
        }

        // Dispatch key events
        ControlPtr ctrl = focus;
        while (ctrl) {
            if (ctrl->isEnabled() && ctrl->isVisible()) {
                if (ctrl->keyEvent(evt, key))
                    return true;
            }

            ctrl = hold(ctrl->getParent());
        }

        return false;
    }

    //----------------------------------------------------------------------------
    void FormManager::pollGamepads() noexcept {
        Game* game = Game::getInstance();

        // If no gamepads are connected, return immediately
        unsigned int gamepadCount = game->getGamepadCount();
        if (gamepadCount == 0)
            return;

        // For now, always use gamepad zero for controlling the UI.
        // Possibly allow the developer to set the active gamepad for UI later.
        Gamepad* gamepad = game->getGamepad(0, true);
        if (!gamepad)
            return;

        std::ignore = pollGamepad(gamepad);
    }

    //----------------------------------------------------------------------------
    bool FormManager::moveFocusWithGamepad(const Gamepad& gamepad, Container& parent, double now) noexcept {
        // The Dpad and left analog stick (i.e. first analog stick when there are two joysticks) controls focus
        Vector2 joystick;
        const unsigned int joystickCount = gamepad.getJoystickCount();
        gamepad.getJoystickValues(0, &joystick);
        const bool stick = joystickCount > 1;

        const std::pair<bool, Container::Direction> pushes[] = {
            {gamepad.isButtonDown(Gamepad::BUTTON_UP) || (stick && joystick.y > kJoystickThreshold), UP},
            {gamepad.isButtonDown(Gamepad::BUTTON_DOWN) || (stick && joystick.y < -kJoystickThreshold), DOWN},
            {gamepad.isButtonDown(Gamepad::BUTTON_LEFT) || (stick && joystick.x < -kJoystickThreshold), LEFT},
            {gamepad.isButtonDown(Gamepad::BUTTON_RIGHT) || (stick && joystick.x > kJoystickThreshold), RIGHT},
        };

        const double sinceFocusChange = now - _lastFocusChangeTime;
        bool pushed = false;
        for (const auto& [down, direction] : pushes) {
            if (!down)
                continue;
            pushed = true;
            if (sinceFocusChange > kGamepadFocusRepeatDelay && parent.moveFocus(direction))
                _lastFocusChangeTime = now;
        }
        return pushed;
    }

    //----------------------------------------------------------------------------
    bool FormManager::scrollWithGamepad(const Gamepad& gamepad, Container& container) noexcept {
        // The RIGHT analog stick (i.e. second), or ONLY analog stick (when only 1 joystick), is used to scroll.
        const unsigned int joystickCount = gamepad.getJoystickCount();
        if (joystickCount == 0)
            return false;

        Vector2 joystick;
        gamepad.getJoystickValues(joystickCount > 1 ? 1 : 0, &joystick);
        if (std::fabs(joystick.x) <= kJoystickThreshold && std::fabs(joystick.y) <= kJoystickThreshold)
            return false;

        container.startScrolling(kGamepadScrollSpeed * joystick.x, kGamepadScrollSpeed * joystick.y,
                                 !_gamepadScrolling);
        _gamepadScrolling = true;
        return true;
    }

    //----------------------------------------------------------------------------
    bool FormManager::pollGamepad(Gamepad* gamepad) noexcept {
        // Get the currently focused control's container for focus management and scrolling
        const ControlPtr focus = _focusControl.lock();
        if (!focus)
            return false;

        Container* parentContainer = focus->_parent;

        // The container to scroll: the focused control, if it scrolls, or else its parent.
        Container* scrollContainer = nullptr;
        if (focus->isContainer() && static_cast<Container*>(focus.get())->_scroll != SCROLL_NONE)
            scrollContainer = static_cast<Container*>(focus.get());
        else if (parentContainer && parentContainer->_scroll != SCROLL_NONE)
            scrollContainer = parentContainer;

        bool focusPressed = false;
        bool stillScrolling = false;

        // Is a selection button down (i.e. buttons used for UI clicking/interactions)?
        const bool selectButtonDown =
            gamepad->isButtonDown(Gamepad::BUTTON_A) || gamepad->isButtonDown(Gamepad::BUTTON_X);
        if (!selectButtonDown) {
            if (parentContainer)
                focusPressed = moveFocusWithGamepad(*gamepad, *parentContainer, Game::getAbsoluteTime());
            if (scrollContainer)
                stillScrolling = scrollWithGamepad(*gamepad, *scrollContainer);
        }

        if (!focusPressed) {
            // Reset focus repeat
            _lastFocusChangeTime = 0;
        }

        if (_gamepadScrolling && !stillScrolling) {
            _gamepadScrolling = false;
            if (scrollContainer)
                scrollContainer->stopScrolling();
        }

        return focusPressed || _gamepadScrolling;
    }

    //----------------------------------------------------------------------------
    bool FormManager::gamepadButtonEvent(Gamepad* gamepad) noexcept {
        const ControlPtr focus = _focusControl.lock();
        if (!focus)
            return false;

        bool selectButtonPressed = gamepad->isButtonDown(Gamepad::BUTTON_A) || gamepad->isButtonDown(Gamepad::BUTTON_X);

        // Fire press, release and click events to focused controls
        if (selectButtonPressed && focus->_state != ACTIVE) {
            if (activeControl(0))
                activeControl(0)->setDirty(Control::_kDirtyState);

            _activeControl[0] = _focusControl;
            focus->_state = ACTIVE;
            focus->notify(Control::Event::Press);
            return true;
        }
        if (!selectButtonPressed && focus->_state == ACTIVE) {
            if (activeControl(0))
                activeControl(0)->setDirty(Control::_kDirtyState);

            for (size_t i = 0; i < Touch::kMaxTouchPoints; ++i) {
                if (activeControl(i) == focus.get()) {
                    _activeControl[i].reset();
                }
            }

            focus->_state = NORMAL;
            focus->notify(Control::Event::Release);
            focus->notify(Control::Event::Click);
            return true;
        }

        // Dispatch gamepad button events to focused controls (or their parents)
        ControlPtr ctrl = focus;
        while (ctrl) {
            if (ctrl->isEnabled() && ctrl->isVisible()) {
                if (ctrl->gamepadButtonEvent(gamepad))
                    return true;
            }

            ctrl = hold(ctrl->getParent());
        }
        return false;
    }

    //----------------------------------------------------------------------------
    bool FormManager::gamepadTriggerEvent(Gamepad* gamepad, unsigned int index) noexcept {
        // Dispatch gamepad trigger events to focused controls (or their parents)
        ControlPtr ctrl = _focusControl.lock();
        while (ctrl) {
            if (ctrl->isEnabled() && ctrl->isVisible()) {
                if (ctrl->gamepadTriggerEvent(gamepad, index))
                    return true;
            }

            ctrl = hold(ctrl->getParent());
        }
        return false;
    }

    //----------------------------------------------------------------------------
    bool FormManager::gamepadJoystickEvent(Gamepad* gamepad, unsigned int index) noexcept {
        // Dispatch gamepad joystick events to focused controls (or their parents)
        ControlPtr ctrl = _focusControl.lock();
        while (ctrl) {
            if (ctrl->isEnabled() && ctrl->isVisible()) {
                if (ctrl->gamepadJoystickEvent(gamepad, index))
                    return true;
            }

            ctrl = hold(ctrl->getParent());
        }
        return false;
    }

    //----------------------------------------------------------------------------
    void FormManager::resizeEvent(unsigned int width, unsigned int height) noexcept {
        _forms.forEach([](Form* form) {
            form->setDirty(Control::_kDirtyBounds | Control::_kDirtyState);
        });
    }

    //----------------------------------------------------------------------------
    void FormManager::controlDisabled(Control* control) noexcept {
        const Control* focus = getFocusControl();
        if (focus && (focus == control || focus->isChild(control))) {
            setFocusControl(nullptr);
        }

        if (control->_state == ACTIVE || control->_state == HOVER) {
            for (size_t i = 0; i < Touch::kMaxTouchPoints; ++i) {
                if (activeControl(i) == control) {
                    _activeControl[i].reset();
                }
            }
        }
    }

    //----------------------------------------------------------------------------
    void FormManager::setFocusControl(Control* control) noexcept {
        // Keep both alive while they hear of the change.
        const ControlPtr oldFocus = _focusControl.lock();
        _focusControl = control ? control->weak_from_this() : std::weak_ptr<Control>();
        const ControlPtr focus = _focusControl.lock();

        // Deactivate the old focus control
        if (oldFocus) {
            oldFocus->setDirty(Control::_kDirtyState);
            oldFocus->notify(Control::Event::FocusLost);
        }

        // Activate the new focus control
        if (focus) {
            focus->setDirty(Control::_kDirtyState);
            focus->notify(Control::Event::FocusGained);

            // Set the activeControl property of the control's parent container
            Container* parent = nullptr;
            if (focus->_parent) {
                parent = focus->_parent;
                parent->_activeControl = focus;
            }

            // If this control is inside a scrollable container and is not fully visible,
            // scroll the container so that it is.
            if (parent && parent->_scroll != SCROLL_NONE && !parent->_viewportBounds.isEmpty()) {
                const Rectangle& bounds = focus->getBounds();
                if (bounds.x < parent->_scrollPosition.x) {
                    // Control is to the left of the scrolled viewport.
                    parent->_scrollPosition.x = -bounds.x;
                } else if (bounds.x + bounds.width > parent->_scrollPosition.x + parent->_viewportBounds.width) {
                    // Control is off to the right.
                    parent->_scrollPosition.x = -(bounds.x + bounds.width - parent->_viewportBounds.width);
                }

                if (bounds.y < parent->_viewportBounds.y - parent->_scrollPosition.y) {
                    // Control is above the viewport.
                    parent->_scrollPosition.y = -bounds.y;
                } else if (bounds.y + bounds.height > parent->_viewportBounds.height - parent->_scrollPosition.y) {
                    // Control is below the viewport.
                    parent->_scrollPosition.y = -(bounds.y + bounds.height - parent->_viewportBounds.height);
                }
            }
        }
    }

}  // namespace OnePlay::UI

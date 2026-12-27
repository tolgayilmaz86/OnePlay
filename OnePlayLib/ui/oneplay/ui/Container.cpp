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
#include <oneplay/core/AnimationValue.h>
#include <oneplay/framework/Game.h>
#include <oneplay/ui/AbsoluteLayout.h>
#include <oneplay/ui/Button.h>
#include <oneplay/ui/CheckBox.h>
#include <oneplay/ui/Container.h>
#include <oneplay/ui/ControlFactory.h>
#include <oneplay/ui/FlowLayout.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/FormManager.h>
#include <oneplay/ui/ImageControl.h>
#include <oneplay/ui/JoystickControl.h>
#include <oneplay/ui/Label.h>
#include <oneplay/ui/Layout.h>
#include <oneplay/ui/RadioButton.h>
#include <oneplay/ui/Slider.h>
#include <oneplay/ui/TextBox.h>
#include <oneplay/ui/VerticalLayout.h>

#include <algorithm>
#include <ranges>

namespace {
    LOG_DECLARE_MODULE(Container);
}

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    // If the user stops scrolling for this amount of time (in millis) before touch/click release, don't apply inertia.
    static constexpr long kScrollInertiaDelay = 100L;
    // Factor to multiply friction by before applying to velocity.
    static constexpr float kScrollFrictionFactor = 5.0f;
    // Distance that must be scrolled before isScrolling() will return true, used e.g. to cancel button-click events.
    static constexpr float kScrollThreshold = 10.0f;
    // Number of milliseconds to fade auto-hide scrollbars out for
    static constexpr long kScrollbarFadeTime = 1500L;

    // If the DPad or joystick is held down, this is the initial delay in milliseconds between focus change events.

    //----------------------------------------------------------------------------
    /**
     * Sort function for use with _controls.sort(), based on Z-Order.
     *
     * @param c1 The first control
     * @param c2 The second control
     * return true if the first controls z index is less than the second.
     */
    static bool sortControlsByZOrder(const ControlPtr& c1, const ControlPtr& c2) noexcept {
        if (c1->getZIndex() < c2->getZIndex())
            return true;

        return false;
    }

    //----------------------------------------------------------------------------
    void Container::clearContacts() noexcept {
        for (size_t i = 0; i < _kMaxContactIndices; ++i)
            _contactIndices[i] = false;
    }

    //----------------------------------------------------------------------------
    Container::Container() noexcept {
        clearContacts();
    }

    //----------------------------------------------------------------------------
    Container::~Container() {
        for (auto& control : _controls) {
            if (control) {
                control->_parent = nullptr;
            }
        }
        _controls.clear();
    }

    //----------------------------------------------------------------------------
    ContainerPtr Container::create(const std::string& id, Theme::Style* style, Layout::Type layout) noexcept {
        auto container = std::make_shared<Container>();
        container->_id = id;
        container->_layout = createLayout(layout);
        container->initialize("Container", style, nullptr);
        return container;
    }

    //----------------------------------------------------------------------------
    ControlPtr Container::create(Theme::Style* style, Properties* properties) noexcept {
        auto container = std::make_shared<Container>();
        container->initialize("Container", style, properties);
        return container;
    }

    //----------------------------------------------------------------------------
    void Container::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Control::initialize(typeName, style, properties);

        if (properties) {
            // Parse layout
            Properties* layoutNS = properties->getNamespace("layout", {.byName = true, .recursive = false});
            if (layoutNS) {
                _layout = createLayout(getLayoutType(layoutNS->getString("type")));
                switch (_layout->getType()) {
                    case Layout::LAYOUT_FLOW:
                        static_cast<FlowLayout*>(_layout.get())
                            ->setSpacing(layoutNS->getInt("horizontalSpacing"), layoutNS->getInt("verticalSpacing"));
                        break;
                    case Layout::LAYOUT_VERTICAL:
                        static_cast<VerticalLayout*>(_layout.get())->setSpacing(layoutNS->getInt("spacing"));
                        break;
                    default: break;
                }
            } else {
                _layout = createLayout(getLayoutType(properties->getString("layout")));
            }

            setScroll(getScroll(properties->getString("scroll")));
            _scrollBarsAutoHide = properties->getBool("scrollBarsAutoHide");
            if (_scrollBarsAutoHide) {
                _scrollBarOpacity = 0.0f;
            }

            _scrollWheelRequiresFocus = properties->getBool("scrollWheelRequiresFocus");
            if (properties->exists("scrollingFriction"))
                _scrollingFriction = properties->getFloat("scrollingFriction");
            if (properties->exists("scrollWheelSpeed"))
                _scrollWheelSpeed = properties->getFloat("scrollWheelSpeed");

            addControls(properties);

            auto activeControl = properties->getString("activeControl");
            if (!activeControl.empty()) {
                for (size_t i = 0, count = _controls.size(); i < count; ++i) {
                    if (_controls[i]->_id == activeControl) {
                        _activeControl = _controls[i];
                        break;
                    }
                }
            }
        }

        // Create a default layout if one does not yet exist
        if (_layout == nullptr)
            _layout = createLayout(Layout::LAYOUT_ABSOLUTE);
    }

    //----------------------------------------------------------------------------
    void Container::addControls(Properties* properties) noexcept {
        assert(properties);

        // Add all the controls to this container.
        Properties* controlSpace = properties->getNextNamespace();
        while (controlSpace != nullptr) {
            auto controlName = controlSpace->getNamespace();

            // Pass our own style into the creation of the child control.
            // The child control's style will be looked up using the passed in style's theme.
            ControlPtr control = ControlFactory::getInstance()->createControl(controlName, _style, controlSpace);

            // Add the new control to the form.
            if (control) {
                addControl(control);
            }

            // Get the next control.
            controlSpace = properties->getNextNamespace();
        }

        // Sort controls by Z-Order.
        sortControls();
    }

    //----------------------------------------------------------------------------
    void Container::setLayout(Layout::Type type) noexcept {
        if (_layout == nullptr || _layout->getType() != type) {
            _layout = createLayout(type);
            setDirty(Control::_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    unsigned int Container::addControl(const ControlPtr& controlPtr) noexcept {
        assert(controlPtr);
        Control* control = controlPtr.get();

        if (control->_parent == this) {
            auto it = std::ranges::find_if(_controls, [control](const ControlPtr& c) {
                return c.get() == control;
            });
            if (it != _controls.end()) {
                return static_cast<unsigned int>(std::distance(_controls.begin(), it));
            }

            // Should never reach this.
            assert(false);
            return 0;
        }

        if (control->getZIndex() == -1) {
            control->setZIndex(_zIndexDefault++);
        }

        if (control->getFocusIndex() == -1) {
            int maxFocusIndex = 0;
            if (!_controls.empty())
                maxFocusIndex = std::ranges::max(_controls | std::views::transform([](const ControlPtr& c) {
                                                     return c->getFocusIndex();
                                                 }));

            control->setFocusIndex(maxFocusIndex + 1);
        }

        _controls.push_back(controlPtr);

        // Remove the control from its current parent
        if (control->_parent) {
            control->_parent->removeControl(control);
        }

        control->_parent = this;

        sortControls();
        setDirty(Control::_kDirtyBounds);

        return (unsigned int)(_controls.size() - 1);
    }

    //----------------------------------------------------------------------------
    void Container::insertControl(const ControlPtr& control, unsigned int index) noexcept {
        assert(control);
        if (!control || control->_parent == this)
            return;

        if (control->_parent)
            control->_parent->removeControl(control.get());

        _controls.insert(_controls.begin() + std::min<std::size_t>(index, _controls.size()), control);
        control->_parent = this;
        setDirty(Control::_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    void Container::removeControl(unsigned int index) noexcept {
        assert(index < _controls.size());

        auto it = _controls.begin() + index;
        const ControlPtr controlPtr = std::move(*it);  // keeps the control alive past the erase
        Control* control = controlPtr.get();
        _controls.erase(it);
        control->_parent = nullptr;
        setDirty(Control::_kDirtyBounds);

        if (_activeControl.lock().get() == control)
            _activeControl.reset();

        if (FormManager* forms = FormManager::find())
            forms->controlRemoved(control);
        // shared_ptr automatically handles cleanup when controlPtr goes out of scope
    }

    //----------------------------------------------------------------------------
    void Container::removeControl(const std::string& id) noexcept {
        for (size_t i = 0, size = _controls.size(); i < size; ++i) {
            Control* c = _controls[i].get();
            if (id == c->getId()) {
                removeControl((unsigned int)i);
                return;
            }
        }
    }

    //----------------------------------------------------------------------------
    void Container::removeControl(Control* control) noexcept {
        assert(control);

        for (size_t i = 0, size = _controls.size(); i < size; ++i) {
            Control* c = _controls[i].get();
            if (c == control) {
                removeControl((unsigned int)i);
                return;
            }
        }
    }

    //----------------------------------------------------------------------------
    Control* Container::getControl(unsigned int index) const noexcept {
        assert(index < _controls.size());
        return _controls[index].get();
    }

    //----------------------------------------------------------------------------
    Control* Container::getControl(std::string_view targetId) const noexcept {
        for (const ControlPtr& control : _controls) {
            assert(control);

            if (control->getId() == targetId) {
                return control.get();
            }

            if (control->isContainer()) {
                if (auto* container = control->isContainer() ? static_cast<Container*>(control.get()) : nullptr) {
                    if (Control* foundControl = container->getControl(targetId); foundControl) {
                        return foundControl;
                    }
                }
            }
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    void Container::setScroll(Scroll scroll) noexcept {
        if (scroll != _scroll) {
            _scroll = scroll;

            if (_scroll == SCROLL_NONE) {
                _scrollPosition.set(0, 0);
            } else {
                // Scrollable containers can be focused (to allow scrolling)
                _canFocus = true;
            }

            setDirty(_kDirtyBounds | _kDirtyState);
        }
    }

    //----------------------------------------------------------------------------
    void Container::setScrollBarsAutoHide(bool autoHide) noexcept {
        if (autoHide != _scrollBarsAutoHide) {
            _scrollBarsAutoHide = autoHide;
            setDirty(_kDirtyBounds | _kDirtyState);
        }
    }

    //----------------------------------------------------------------------------
    bool Container::isScrolling() const noexcept {
        if (_scrolling && (abs(_scrollingLastX - _scrollingVeryFirstX) > kScrollThreshold ||
                           abs(_scrollingLastY - _scrollingVeryFirstY) > kScrollThreshold)) {
            return true;
        }

        if (_parent && _parent->isScrolling())
            return true;

        return false;
    }

    //----------------------------------------------------------------------------
    void Container::setScrollPosition(const Vector2& scrollPosition) noexcept {
        _scrollPosition = scrollPosition;
        setDirty(_kDirtyBounds);
        setChildrenDirty(_kDirtyBounds, true);
    }

    //----------------------------------------------------------------------------
    Animation* Container::getAnimation(std::string_view id) const noexcept {
        for (const auto& controlPtr : _controls) {
            Control* control = controlPtr.get();
            assert(control);
            Animation* animation = control->getAnimation(id);
            if (animation)
                return animation;

            if (control->isContainer()) {
                animation = Core::checkedCast<Container>(control)->getAnimation(id);
                if (animation)
                    return animation;
            }
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool Container::setFocus() noexcept {
        // If this container (or one of its children) already has focus, do nothing
        if (Form::getFocusControl() && (Form::getFocusControl() == this || Form::getFocusControl()->isChild(this)))
            return true;

        // First try to set focus to our active control
        if (const ControlPtr active = _activeControl.lock()) {
            if (active->setFocus())
                return true;
        }

        // Try to set focus to one of our children
        for (size_t i = 0, count = _controls.size(); i < count; ++i) {
            if (_controls[i]->setFocus())
                return true;
        }

        // Lastly, try to set focus to ourself if none of our children will accept it
        return Control::setFocus();
    }

    //----------------------------------------------------------------------------
    void Container::setActiveControl(Control* control) noexcept {
        auto it = std::ranges::find_if(_controls, [control](const ControlPtr& c) {
            return c.get() == control;
        });
        if (it != _controls.end()) {
            _activeControl = *it;

            // If a control within this container currently has focus, switch focus to the new active control
            if (Form::getFocusControl() && Form::getFocusControl() != control && Form::getFocusControl()->isChild(this))
                if (FormManager* forms = FormManager::find())
                    forms->setFocusControl(control);
        }
    }

    //----------------------------------------------------------------------------
    void Container::setChildrenDirty(int bits, bool recursive) noexcept {
        for (size_t i = 0, count = _controls.size(); i < count; ++i) {
            Control* ctrl = _controls[i].get();
            ctrl->setDirty(bits);
            if (recursive && ctrl->isContainer())
                static_cast<Container*>(ctrl)->setChildrenDirty(bits, true);
        }
    }

    //----------------------------------------------------------------------------
    void Container::update(float elapsedTime) noexcept {
        Control::update(elapsedTime);
        updateScrollBarFade();

        for (size_t i = 0, count = _controls.size(); i < count; ++i)
            _controls[i]->update(elapsedTime);
    }

    //----------------------------------------------------------------------------
    void Container::updateState(State state) noexcept {
        Control::updateState(state);

        // Get scrollbar images and diminish clipping bounds to make room for scrollbars.
        if (Core::hasFlag(_scroll, SCROLL_HORIZONTAL)) {
            _scrollBarLeftCap = getImage("scrollBarLeftCap", state);
            _scrollBarHorizontal = getImage("horizontalScrollBar", state);
            _scrollBarRightCap = getImage("scrollBarRightCap", state);
        }

        if (Core::hasFlag(_scroll, SCROLL_VERTICAL)) {
            _scrollBarTopCap = getImage("scrollBarTopCap", state);
            _scrollBarVertical = getImage("verticalScrollBar", state);
            _scrollBarBottomCap = getImage("scrollBarBottomCap", state);
        }
    }

    //----------------------------------------------------------------------------
    float Container::childrenWidth() const noexcept {
        float width = 0;
        for (const ControlPtr& control : _controls) {
            if (!control->isVisible() || control->isWidthPercentage())
                continue;
            float right = control->getWidth() + control->getMargin().right;
            if (!control->isXPercentage())
                right += control->getX();
            width = std::max(width, right);
        }
        return width;
    }

    //----------------------------------------------------------------------------
    float Container::childrenHeight() const noexcept {
        float height = 0;
        for (const ControlPtr& control : _controls) {
            if (!control->isVisible() || control->isHeightPercentage())
                continue;
            float bottom = control->getHeight() + control->getMargin().bottom;
            if (!control->isYPercentage())
                bottom += control->getY();
            height = std::max(height, bottom);
        }
        return height;
    }

    //----------------------------------------------------------------------------
    void Container::updateBounds() noexcept {
        // Size ourself to tightly fit our children.
        const Theme::Border& border = getBorder(NORMAL);
        const Theme::Padding& padding = getPadding();
        if (Core::hasFlag(_autoSize, AUTO_SIZE_WIDTH))
            setWidthInternal(childrenWidth() + border.left + border.right + padding.left + padding.right);
        if (Core::hasFlag(_autoSize, AUTO_SIZE_HEIGHT))
            setHeightInternal(childrenHeight() + border.top + border.bottom + padding.top + padding.bottom);

        // Compute total bounds of container
        Control::updateBounds();

        // Update layout to position children correctly within us
        assert(_layout);
        _layout->update(this);
    }

    //----------------------------------------------------------------------------
    void Container::updateAbsoluteBounds(const Vector2& offset) noexcept {
        Control::updateAbsoluteBounds(offset);

        // Get scrollbar images and diminish clipping bounds to make room for scrollbars.
        if (Core::hasFlag(_scroll, SCROLL_HORIZONTAL)) {
            assert(_scrollBarLeftCap && _scrollBarHorizontal && _scrollBarRightCap);
            _viewportBounds.height -= _scrollBarHorizontal->getRegion().height;
            _viewportClipBounds.height -= _scrollBarHorizontal->getRegion().height;
        }

        if (Core::hasFlag(_scroll, SCROLL_VERTICAL)) {
            assert(_scrollBarTopCap && _scrollBarVertical && _scrollBarBottomCap);
            _viewportBounds.width -= _scrollBarVertical->getRegion().width;
            _viewportClipBounds.width -= _scrollBarVertical->getRegion().width;
        }

        // Update scroll position and scrollbars after updating absolute bounds since
        // computation relies on up-to-date absolute bounds information.
        updateScroll();
    }

    //----------------------------------------------------------------------------
    bool Container::updateChildBounds() noexcept {
        bool result = false;

        for (size_t i = 0, count = _controls.size(); i < count; ++i) {
            Control* ctrl = _controls[i].get();
            assert(ctrl);

            if (ctrl->isVisible()) {
                bool changed = ctrl->updateBoundsInternal(_scrollPosition);

                // If the child bounds have changed, dirty our bounds and all of our
                // parent bounds so that our layout and/or bounds are recomputed.
                if (changed) {
                    Control* parent = this;
                    while (parent &&
                           (parent->_autoSize != AUTO_SIZE_NONE ||
                            static_cast<Container*>(parent)->getLayout()->getType() != Layout::LAYOUT_ABSOLUTE)) {
                        parent->setDirty(_kDirtyBounds);
                        parent = parent->_parent;
                    }
                }

                result = result || changed;
            }
        }

        return result;
    }

    //----------------------------------------------------------------------------
    unsigned int Container::draw(Form* form, const Rectangle& clip) noexcept {
        if (!_visible)
            return 0;

        // Draw container skin
        unsigned int drawCalls = Control::draw(form, clip);

        // Draw child controls
        for (size_t i = 0, count = _controls.size(); i < count; ++i) {
            Control* control = _controls[i].get();
            if (control && control->_absoluteClipBounds.intersects(_absoluteClipBounds)) {
                drawCalls += control->draw(form, _viewportClipBounds);
            }
        }

        // Draw scrollbars
        if (_scroll != SCROLL_NONE && (_scrollBarOpacity > 0.0f)) {
            // Draw scroll bars.
            Rectangle clipRegion(_absoluteClipBounds);

            SpriteBatch* batch = _style->getTheme()->getSpriteBatch();
            startBatch(form, batch);

            if (_scrollBarBounds.height > 0 && (Core::hasFlag(_scroll, SCROLL_VERTICAL))) {
                const Rectangle& topRegion = _scrollBarTopCap->getRegion();
                const Theme::UVs& topUVs = _scrollBarTopCap->getUVs();
                Vector4 topColor = _scrollBarTopCap->getColor();
                topColor.w *= _scrollBarOpacity * _opacity;

                const Rectangle& verticalRegion = _scrollBarVertical->getRegion();
                const Theme::UVs& verticalUVs = _scrollBarVertical->getUVs();
                Vector4 verticalColor = _scrollBarVertical->getColor();
                verticalColor.w *= _scrollBarOpacity * _opacity;

                const Rectangle& bottomRegion = _scrollBarBottomCap->getRegion();
                const Theme::UVs& bottomUVs = _scrollBarBottomCap->getUVs();
                Vector4 bottomColor = _scrollBarBottomCap->getColor();
                bottomColor.w *= _scrollBarOpacity * _opacity;

                clipRegion.width += verticalRegion.width;

                Rectangle bounds(_viewportBounds.right() + (_absoluteBounds.right() - _viewportBounds.right()) * 0.5f -
                                     topRegion.width * 0.5f,
                                 _viewportBounds.y + _scrollBarBounds.y, topRegion.width, topRegion.height);
                batch->draw(bounds.x, bounds.y, bounds.width, bounds.height, topUVs.u1, topUVs.v1, topUVs.u2, topUVs.v2,
                            topColor, clipRegion);

                bounds.y += topRegion.height;
                bounds.height = _scrollBarBounds.height - topRegion.height - bottomRegion.height;
                batch->draw(bounds.x, bounds.y, bounds.width, bounds.height, verticalUVs.u1, verticalUVs.v1,
                            verticalUVs.u2, verticalUVs.v2, verticalColor, clipRegion);

                bounds.y += bounds.height;
                bounds.height = bottomRegion.height;
                batch->draw(bounds.x, bounds.y, bounds.width, bounds.height, bottomUVs.u1, bottomUVs.v1, bottomUVs.u2,
                            bottomUVs.v2, bottomColor, clipRegion);

                drawCalls += 3;
            }

            if (_scrollBarBounds.width > 0 && (Core::hasFlag(_scroll, SCROLL_HORIZONTAL))) {
                const Rectangle& leftRegion = _scrollBarLeftCap->getRegion();
                const Theme::UVs& leftUVs = _scrollBarLeftCap->getUVs();
                Vector4 leftColor = _scrollBarLeftCap->getColor();
                leftColor.w *= _scrollBarOpacity * _opacity;

                const Rectangle& horizontalRegion = _scrollBarHorizontal->getRegion();
                const Theme::UVs& horizontalUVs = _scrollBarHorizontal->getUVs();
                Vector4 horizontalColor = _scrollBarHorizontal->getColor();
                horizontalColor.w *= _scrollBarOpacity * _opacity;

                const Rectangle& rightRegion = _scrollBarRightCap->getRegion();
                const Theme::UVs& rightUVs = _scrollBarRightCap->getUVs();
                Vector4 rightColor = _scrollBarRightCap->getColor();
                rightColor.w *= _scrollBarOpacity * _opacity;

                clipRegion.height += horizontalRegion.height;

                Rectangle bounds(_viewportBounds.x + _scrollBarBounds.x,
                                 _viewportBounds.bottom() +
                                     (_absoluteBounds.bottom() - _viewportBounds.bottom()) * 0.5f -
                                     leftRegion.height * 0.5f,
                                 leftRegion.width, leftRegion.height);
                batch->draw(bounds.x, bounds.y, bounds.width, bounds.height, leftUVs.u1, leftUVs.v1, leftUVs.u2,
                            leftUVs.v2, leftColor, clipRegion);

                bounds.x += leftRegion.width;
                bounds.width = _scrollBarBounds.width - leftRegion.width - rightRegion.width;
                batch->draw(bounds.x, bounds.y, bounds.width, bounds.height, horizontalUVs.u1, horizontalUVs.v1,
                            horizontalUVs.u2, horizontalUVs.v2, horizontalColor, clipRegion);

                bounds.x += bounds.width;
                bounds.width = rightRegion.width;
                batch->draw(bounds.x, bounds.y, bounds.width, bounds.height, rightUVs.u1, rightUVs.v1, rightUVs.u2,
                            rightUVs.v2, rightColor, clipRegion);

                drawCalls += 3;
            }

            finishBatch(form, batch);
        }

        return drawCalls;
    }

    //----------------------------------------------------------------------------
    static bool canReceiveFocus(Control* control) noexcept {
        if (control->getFocusIndex() < 0 || !(control->isEnabled() && control->isVisible()))
            return false;

        if (control->canFocus())
            return true;

        if (control->isContainer()) {
            Container* container = static_cast<Container*>(control);
            for (size_t i = 0, count = (unsigned int)container->getControlCount(); i < count; ++i) {
                if (canReceiveFocus(container->getControl(i)))
                    return true;
            }
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Container::moveFocus(Direction direction) noexcept {
        switch (direction) {
            case NEXT:
            case PREVIOUS: return moveFocusNextPrevious(direction);

            case UP:
            case DOWN:
            case LEFT:
            case RIGHT: return moveFocusDirectional(direction);

            default: return false;
        }
    }

    //----------------------------------------------------------------------------
    /** Gives the focus to a control, or to a control in it when it is a container; returns whether one took it. */
    static bool focusInto(Control* control, Container::Direction direction) noexcept {
        if (!control)
            return false;
        if (control->isContainer() && static_cast<Container*>(control)->moveFocus(direction))
            return true;
        return control->setFocus();
    }

    //----------------------------------------------------------------------------
    Control* Container::focusedChild() noexcept {
        Control* focus = Form::getFocusControl();
        if (!focus || !focus->isChild(this))
            return nullptr;

        // The focused control is a direct child of us, or a child of one of our child containers.
        if (focus->_parent == this)
            return focus;
        for (const ControlPtr& control : _controls) {
            if (focus->isChild(control.get()))
                return control.get();
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    Control* Container::findFocusTarget(Direction direction, const Control* after, int* focusableCount) noexcept {
        // The focusable child with the next (or previous) focus index after the given child's; the
        // first (or last) one without a child.
        const bool forward = direction == NEXT;
        const int from = after ? after->_focusIndex : (forward ? INT_MIN : INT_MAX);
        int best = forward ? INT_MAX : INT_MIN;
        Control* found = nullptr;
        for (const ControlPtr& control : _controls) {
            if (!canReceiveFocus(control.get()))
                continue;
            if (focusableCount)
                ++*focusableCount;

            const int index = control->_focusIndex;
            if (forward ? (index > from && index < best) : (index < from && index > best)) {
                found = control.get();
                best = index;
            }
        }
        return found;
    }

    //----------------------------------------------------------------------------
    bool Container::moveFocusNextPrevious(Direction direction) noexcept {
        // The control inside us that has the focus, directly or through a child container.
        if (const Control* current = focusedChild()) {
            int focusableCount = 0;
            if (focusInto(findFocusTarget(direction, current, &focusableCount), direction))
                return true;

            // Search up into our parent container for a focus move
            if (_parent && _parent->moveFocus(direction))
                return true;

            // We didn't find a control to move to, so we must be the first or last focusable control in
            // our parent. Wrap focus to the other side of the container, if there is another control.
            if (focusableCount <= 1)
                return false;
        }

        return focusInto(findFocusTarget(direction, nullptr, nullptr), direction);
    }

    //----------------------------------------------------------------------------
    bool Container::moveFocusDirectional(Direction direction) noexcept {
        Control* startControl = Form::getFocusControl();
        if (startControl == nullptr)
            return false;

        const Rectangle& startBounds = startControl->_absoluteBounds;

        Control* next = nullptr;
        Vector2 vStart, vNext;
        float distance = FLT_MAX;

        switch (direction) {
            case UP: vStart.set(startBounds.x + startBounds.width * 0.5f, startBounds.y); break;
            case DOWN: vStart.set(startBounds.x + startBounds.width * 0.5f, startBounds.bottom()); break;
            case LEFT: vStart.set(startBounds.x, startBounds.y + startBounds.height * 0.5f); break;
            case RIGHT: vStart.set(startBounds.right(), startBounds.y + startBounds.height * 0.5f); break;
            default: break;
        }

        for (size_t i = 0, count = _controls.size(); i < count; ++i) {
            Control* ctrl = _controls[i].get();
            if (!canReceiveFocus(ctrl))
                continue;

            const Rectangle& nextBounds = ctrl->getAbsoluteBounds();
            switch (direction) {
                case UP:
                    vNext.set(nextBounds.x + nextBounds.width * 0.5f, nextBounds.bottom());
                    if (vNext.y > vStart.y)
                        continue;
                    break;
                case DOWN:
                    vNext.set(nextBounds.x + nextBounds.width * 0.5f, nextBounds.y);
                    if (vNext.y < vStart.y)
                        continue;
                    break;
                case LEFT:
                    vNext.set(nextBounds.right(), nextBounds.y + nextBounds.height * 0.5f);
                    if (vNext.x > vStart.x)
                        continue;
                    break;
                case RIGHT:
                    vNext.set(nextBounds.x, nextBounds.y + nextBounds.height * 0.5f);
                    if (vNext.x < vStart.x)
                        continue;
                    break;
                default: break;
            }

            float nextDistance = vStart.distance(vNext);
            if (std::fabs(nextDistance) < distance) {
                distance = nextDistance;
                next = ctrl;
            }
        }

        if (next) {
            // If this control is a container, try to move focus to the first control within it
            if (next->isContainer()) {
                if (static_cast<Container*>(next)->moveFocusDirectional(direction))
                    return true;
            }

            if (next->setFocus())
                return true;
        } else {
            // If no control was found, try searching in our parent container
            if (_parent && _parent->moveFocusDirectional(direction))
                return true;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    void Container::startScrolling(float x, float y, bool resetTime) noexcept {
        _scrollingVelocity.set(-x, y);
        _scrolling = true;
        showScrollBars();
        setDirty(_kDirtyBounds);

        if (resetTime) {
            _lastFrameTime = Game::getAbsoluteTime();
        }
    }

    //----------------------------------------------------------------------------
    void Container::stopScrolling() noexcept {
        _scrollingVelocity.set(0, 0);
        _scrolling = false;
        setDirty(_kDirtyBounds);

        if (_parent)
            _parent->stopScrolling();
    }

    //----------------------------------------------------------------------------
    Layout::Type Container::getLayoutType(std::string_view layoutString) noexcept {
        if (layoutString.empty()) {
            return Layout::LAYOUT_ABSOLUTE;
        }

        std::string layoutName(layoutString);
        std::transform(layoutName.begin(), layoutName.end(), layoutName.begin(), (int (*)(int))toupper);
        if (layoutName == "LAYOUT_VERTICAL")
            return Layout::LAYOUT_VERTICAL;
        if (layoutName == "LAYOUT_FLOW")
            return Layout::LAYOUT_FLOW;
        // LAYOUT_ABSOLUTE, and the default.
        return Layout::LAYOUT_ABSOLUTE;
    }

    //----------------------------------------------------------------------------
    LayoutPtr Container::createLayout(Layout::Type type) noexcept {
        switch (type) {
            case Layout::LAYOUT_ABSOLUTE: return AbsoluteLayout::create();
            case Layout::LAYOUT_FLOW: return FlowLayout::create();
            case Layout::LAYOUT_VERTICAL: return VerticalLayout::create();
            default: return AbsoluteLayout::create();
        }
    }

    //----------------------------------------------------------------------------
    void Container::updateScroll() noexcept {
        if (_scroll == SCROLL_NONE)
            return;

        Control::State state = getState();

        // Update time.
        if (!_lastFrameTime) {
            _lastFrameTime = Game::getAbsoluteTime();
        }
        double frameTime = Game::getAbsoluteTime();
        float elapsedTime = (float)(frameTime - _lastFrameTime);
        _lastFrameTime = frameTime;

        const Theme::Border& containerBorder = getBorder(state);
        const Theme::Padding& containerPadding = getPadding();

        // Calculate total width and height.
        _totalWidth = _totalHeight = 0.0f;
        const std::vector<ControlPtr>& controls = getControls();
        for (size_t i = 0, count = controls.size(); i < count; ++i) {
            Control* control = _controls[i].get();

            if (!control->isVisible())
                continue;

            const Rectangle& bounds = control->getBounds();
            const Theme::Margin& margin = control->getMargin();

            float newWidth = bounds.x + bounds.width + margin.right;
            if (newWidth > _totalWidth) {
                _totalWidth = newWidth;
            }

            float newHeight = bounds.y + bounds.height + margin.bottom;
            if (newHeight > _totalHeight) {
                _totalHeight = newHeight;
            }
        }

        float vWidth = getImageRegion("verticalScrollBar", state).width;
        float hHeight = getImageRegion("horizontalScrollBar", state).height;
        float clipWidth = _absoluteBounds.width - containerBorder.left - containerBorder.right - containerPadding.left -
                          containerPadding.right - vWidth;
        float clipHeight = _absoluteBounds.height - containerBorder.top - containerBorder.bottom -
                           containerPadding.top - containerPadding.bottom - hHeight;

        bool dirty = false;

        // Apply and dampen inertia.
        if (!_scrollingVelocity.isZero()) {
            // Calculate the time passed since last update.
            float elapsedSecs = (float)elapsedTime * 0.001f;

            _scrollPosition.x += _scrollingVelocity.x * elapsedSecs;
            _scrollPosition.y += _scrollingVelocity.y * elapsedSecs;

            if (!_scrolling) {
                float dampening = 1.0f - _scrollingFriction * kScrollFrictionFactor * elapsedSecs;
                _scrollingVelocity.x *= dampening;
                _scrollingVelocity.y *= dampening;

                if (fabs(_scrollingVelocity.x) < 100.0f)
                    _scrollingVelocity.x = 0.0f;
                if (fabs(_scrollingVelocity.y) < 100.0f)
                    _scrollingVelocity.y = 0.0f;
            }

            dirty = true;
        }

        // Stop scrolling when the far edge is reached.
        Vector2 lastScrollPosition(_scrollPosition);

        if (-_scrollPosition.x > _totalWidth - clipWidth) {
            _scrollPosition.x = -(_totalWidth - clipWidth);
            _scrollingVelocity.x = 0;
        }

        if (-_scrollPosition.y > _totalHeight - clipHeight) {
            _scrollPosition.y = -(_totalHeight - clipHeight);
            _scrollingVelocity.y = 0;
        }

        if (_scrollPosition.x > 0) {
            _scrollPosition.x = 0;
            _scrollingVelocity.x = 0;
        }

        if (_scrollPosition.y > 0) {
            _scrollPosition.y = 0;
            _scrollingVelocity.y = 0;
        }

        if (_scrollPosition != lastScrollPosition)
            dirty = true;

        float scrollWidth = 0;
        if (clipWidth < _totalWidth)
            scrollWidth = (clipWidth / _totalWidth) * clipWidth;

        float scrollHeight = 0;
        if (clipHeight < _totalHeight)
            scrollHeight = (clipHeight / _totalHeight) * clipHeight;

        _scrollBarBounds.set(((-_scrollPosition.x) / _totalWidth) * clipWidth,
                             ((-_scrollPosition.y) / _totalHeight) * clipHeight, scrollWidth, scrollHeight);

        // If scroll velocity is 0 and scrollbars are not always visible, trigger fade-out animation.
        if (!_scrolling && _scrollingVelocity.isZero() && _scrollBarsAutoHide && _scrollBarOpacity == 1.0f) {
            _scrollBarOpacity = 0.99f;
            // Absolute time, so the scroll bars of a pause menu fade while the game is paused.
            _scrollBarFadeStart = Game::getAbsoluteTime();
        }

        // When scroll position is updated, we need to recompute bounds since children
        // absolute bounds offset will need to be updated.
        if (dirty) {
            setDirty(_kDirtyBounds);
            setChildrenDirty(_kDirtyBounds, true);
        }
    }

    //----------------------------------------------------------------------------
    void Container::showScrollBars() noexcept {
        _scrollBarFadeStart = -1.0;
        _scrollBarOpacity = 1.0f;
    }

    //----------------------------------------------------------------------------
    void Container::updateScrollBarFade() noexcept {
        if (_scrollBarFadeStart < 0.0)
            return;

        // Quadratic ease in and out, from 0.99 to 0 over kScrollbarFadeTime.
        const float t =
            std::min(1.0f, static_cast<float>((Game::getAbsoluteTime() - _scrollBarFadeStart) / kScrollbarFadeTime));
        const float eased = t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
        _scrollBarOpacity = 0.99f * (1.0f - eased);
        if (t >= 1.0f)
            _scrollBarFadeStart = -1.0;
    }

    //----------------------------------------------------------------------------
    void Container::sortControls() noexcept {
        if (_layout->getType() == Layout::LAYOUT_ABSOLUTE) {
            std::sort(_controls.begin(), _controls.end(), &sortControlsByZOrder);
        }
    }

    //----------------------------------------------------------------------------
    bool Container::touchEventScroll(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        switch (evt) {
            case Touch::TOUCH_PRESS: scrollPress(x, y, contactIndex); break;
            case Touch::TOUCH_MOVE: scrollMove(x, y, contactIndex); break;
            case Touch::TOUCH_RELEASE: scrollRelease(contactIndex); break;
        }
        // The touch goes on to the controls.
        return false;
    }

    //----------------------------------------------------------------------------
    void Container::scrollPress(int x, int y, unsigned int contactIndex) noexcept {
        if (_contactIndex != _kInvalidContactIndex)
            return;

        bool dirty = !_scrollingVelocity.isZero();
        _contactIndex = (int)contactIndex;
        _scrollingLastX = _scrollingFirstX = _scrollingVeryFirstX = x;
        _scrollingLastY = _scrollingFirstY = _scrollingVeryFirstY = y;
        _scrollingVelocity.set(0, 0);
        _scrolling = true;
        _scrollingStartTimeX = _scrollingStartTimeY = 0;

        showScrollBars();
        if (dirty)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    void Container::scrollMove(int x, int y, unsigned int contactIndex) noexcept {
        if (!_scrolling || _contactIndex != (int)contactIndex)
            return;

        double gameTime = Game::getAbsoluteTime();

        // Calculate the latest movement delta for the next update to use.
        int vx = x - _scrollingLastX;
        int vy = y - _scrollingLastY;
        if (_scrollingMouseVertically) {
            float yRatio = _totalHeight / _absoluteBounds.height;
            vy *= yRatio;

            _scrollingVelocity.set(0, -vy);
            _scrollPosition.y -= vy;
        } else if (_scrollingMouseHorizontally) {
            float xRatio = _totalWidth / _absoluteBounds.width;
            vx *= xRatio;

            _scrollingVelocity.set(-vx, 0);
            _scrollPosition.x -= vx;
        } else {
            _scrollingVelocity.set(vx, vy);
            _scrollPosition.x += vx;
            _scrollPosition.y += vy;
        }

        _scrollingLastX = x;
        _scrollingLastY = y;

        // If the user changes direction, reset the start time and position.
        bool goingRight = (vx > 0);
        if (goingRight != _scrollingRight) {
            _scrollingFirstX = x;
            _scrollingRight = goingRight;
            _scrollingStartTimeX = gameTime;
        }

        bool goingDown = (vy > 0);
        if (goingDown != _scrollingDown) {
            _scrollingFirstY = y;
            _scrollingDown = goingDown;
            _scrollingStartTimeY = gameTime;
        }

        if (!_scrollingStartTimeX)
            _scrollingStartTimeX = gameTime;

        if (!_scrollingStartTimeY)
            _scrollingStartTimeY = gameTime;

        _scrollingLastTime = gameTime;
        setDirty(_kDirtyBounds);
        setChildrenDirty(_kDirtyBounds, true);
        updateScroll();
    }

    //----------------------------------------------------------------------------
    void Container::scrollRelease(unsigned int contactIndex) noexcept {
        if (_contactIndex != (int)contactIndex)
            return;

        _contactIndex = _kInvalidContactIndex;
        _scrolling = false;
        double gameTime = Game::getAbsoluteTime();
        float timeSinceLastMove = (float)(gameTime - _scrollingLastTime);
        if (timeSinceLastMove > kScrollInertiaDelay) {
            _scrollingVelocity.set(0, 0);
            _scrollingMouseVertically = _scrollingMouseHorizontally = false;
            return;
        }

        int dx = _scrollingLastX - _scrollingFirstX;
        int dy = _scrollingLastY - _scrollingFirstY;

        float timeTakenX = (float)(gameTime - _scrollingStartTimeX);
        float elapsedSecsX = timeTakenX * 0.001f;
        float timeTakenY = (float)(gameTime - _scrollingStartTimeY);
        float elapsedSecsY = timeTakenY * 0.001f;

        float vx = dx;
        float vy = dy;
        if (elapsedSecsX > 0)
            vx = (float)dx / elapsedSecsX;
        if (elapsedSecsY > 0)
            vy = (float)dy / elapsedSecsY;

        if (_scrollingMouseVertically) {
            float yRatio = _totalHeight / _absoluteBounds.height;
            vy *= yRatio;
            _scrollingVelocity.set(0, -vy);
        } else if (_scrollingMouseHorizontally) {
            float xRatio = _totalWidth / _absoluteBounds.width;
            vx *= xRatio;
            _scrollingVelocity.set(-vx, 0);
        } else {
            _scrollingVelocity.set(vx, vy);
        }

        _scrollingMouseVertically = _scrollingMouseHorizontally = false;
        setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    bool Container::mouseEventScroll(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        switch (evt) {
            case Mouse::MOUSE_PRESS_LEFT_BUTTON: {
                bool dirty = false;
                if (_scrollBarVertical) {
                    float vWidth = _scrollBarVertical->getRegion().width;
                    float rightPadding = _absoluteBounds.right() - _viewportBounds.right();
                    float topPadding = _viewportBounds.y - _absoluteBounds.y;
                    float localVpRight = _bounds.width - rightPadding;
                    Rectangle vBounds(localVpRight + rightPadding * 0.5f - vWidth * 0.5f,
                                      topPadding + _scrollBarBounds.y, vWidth, _scrollBarBounds.height);

                    if (x >= vBounds.x && x <= vBounds.right()) {
                        // Then we're within the horizontal bounds of the vertical scrollbar.
                        // We want to either jump up or down, or drag the scrollbar itself.
                        if (y < vBounds.y) {
                            _scrollPosition.y += _totalHeight / 5.0f;
                            dirty = true;
                        } else if (y > vBounds.bottom()) {
                            _scrollPosition.y -= _totalHeight / 5.0f;
                            dirty = true;
                        } else {
                            _scrollingMouseVertically = true;
                        }
                    }
                }

                if (_scrollBarHorizontal) {
                    float hHeight = _scrollBarHorizontal->getRegion().height;
                    float bottomPadding = _absoluteBounds.bottom() - _viewportBounds.bottom();
                    float leftPadding = _viewportBounds.x - _absoluteBounds.x;
                    float localVpBottom = _bounds.height - bottomPadding;
                    Rectangle hBounds(leftPadding + _scrollBarBounds.x,
                                      localVpBottom + bottomPadding * 0.5f - hHeight * 0.5f, _scrollBarBounds.width,
                                      hHeight);

                    if (y >= hBounds.y && y <= hBounds.bottom()) {
                        // We're within the vertical bounds of the horizontal scrollbar.
                        if (x < hBounds.x) {
                            _scrollPosition.x += _totalWidth / 5.0f;
                            dirty = true;
                        } else if (x > hBounds.x + hBounds.width) {
                            _scrollPosition.x -= _totalWidth / 5.0f;
                            dirty = true;
                        } else {
                            _scrollingMouseHorizontally = true;
                        }
                    }
                }

                if (dirty) {
                    setDirty(_kDirtyBounds);
                    setChildrenDirty(_kDirtyBounds, true);
                }

                return touchEventScroll(Touch::TOUCH_PRESS, x, y, 0);
            }

            case Mouse::MOUSE_MOVE: return touchEventScroll(Touch::TOUCH_MOVE, x, y, 0);

            case Mouse::MOUSE_RELEASE_LEFT_BUTTON: return touchEventScroll(Touch::TOUCH_RELEASE, x, y, 0);

            case Mouse::MOUSE_WHEEL: {
                if (_scrollingVelocity.isZero()) {
                    _lastFrameTime = Game::getAbsoluteTime();
                }
                _scrolling = _scrollingMouseVertically = _scrollingMouseHorizontally = false;

                _scrollingVelocity.y += _scrollWheelSpeed * wheelDelta;

                showScrollBars();
                setDirty(_kDirtyBounds);
                return false;
            }
            default: break;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    bool Container::inContact() const noexcept {
        return std::ranges::any_of(_contactIndices, [](bool contact) {
            return contact;
        });
    }

    //----------------------------------------------------------------------------
    Container::Scroll Container::getScroll(std::string_view scroll) noexcept {
        if (scroll.empty())
            return Container::SCROLL_NONE;

        if (scroll == "SCROLL_NONE")
            return Container::SCROLL_NONE;
        if (scroll == "SCROLL_HORIZONTAL")
            return Container::SCROLL_HORIZONTAL;
        if (scroll == "SCROLL_VERTICAL")
            return Container::SCROLL_VERTICAL;
        if (scroll == "SCROLL_BOTH")
            return Container::SCROLL_BOTH;

        Log::Error("Failed to get corresponding scroll state for unsupported value '{}'.", scroll);
        return Container::SCROLL_NONE;
    }

    //----------------------------------------------------------------------------
    unsigned int Container::getAnimationPropertyComponentCount(int propertyId) const noexcept {
        switch (propertyId) {
            case kAnimateScrollbarOpacity: return 1;
            default: return Control::getAnimationPropertyComponentCount(propertyId);
        }
    }

    //----------------------------------------------------------------------------
    void Container::getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept {
        switch (propertyId) {
            case kAnimateScrollbarOpacity: value.setFloat(0, _scrollBarOpacity); break;
            default: Control::getAnimationPropertyValue(propertyId, value); break;
        }
    }

    //----------------------------------------------------------------------------
    void Container::setAnimationPropertyValue(int propertyId, AnimationValue& value, float blendWeight) noexcept {
        switch (propertyId) {
            case kAnimateScrollbarOpacity:
                _scrollBarOpacity = Curve::lerp(blendWeight, _opacity, value.getFloat(0));
                break;
            default: Control::setAnimationPropertyValue(propertyId, value, blendWeight); break;
        }
    }

    //----------------------------------------------------------------------------
    void Container::warnWrongType(std::string_view id, std::string_view actualType) noexcept {
        Log::Warning("Control '{}' is a {}, not the type asked for.", id, actualType);
    }

}  // namespace OnePlay::UI

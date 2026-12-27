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
#include <oneplay/ui/Control.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/FormManager.h>
#include <oneplay/ui/Theme.h>

namespace {
    LOG_DECLARE_MODULE(Control);
}

using namespace OnePlay::Core;
using namespace OnePlay::Animations;
using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    Control::Control() noexcept {}

    //----------------------------------------------------------------------------
    Control::~Control() {
        if (FormManager* forms = FormManager::find())
            forms->controlRemoved(this);
    }

    //----------------------------------------------------------------------------
    Control::AutoSize Control::parseAutoSize(std::string_view str) noexcept {
        if (str.empty())
            return _autoSize;

        // Convert to uppercase for comparison
        std::string upperStr(str);
        std::transform(upperStr.begin(), upperStr.end(), upperStr.begin(), [](unsigned char c) {
            return std::toupper(c);
        });

        if (upperStr == "AUTO_SIZE_WIDTH")
            return AUTO_SIZE_WIDTH;
        if (upperStr == "AUTO_SIZE_HEIGHT")
            return AUTO_SIZE_HEIGHT;
        if (upperStr == "AUTO_SIZE_BOTH")
            return AUTO_SIZE_BOTH;

        return _autoSize;
    }

    //----------------------------------------------------------------------------
    void Control::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        // Load our theme style
        if (properties) {
            // The style passed is in our parent control's style.
            // Attempt to load our own style from our parent style's theme.
            const std::string styleName(properties->getString("style", typeName));
            if (style) {
                // The passed in style is our parent control's style : attempt to load our style from it.
                _style = style->getTheme()->getStyle(styleName);
            }
            if (!_style && style) {
                // Use an empty style from our parent's theme
                _style = style->getTheme()->getEmptyStyle();
            }
        } else {
            // No properties passed in - the style passed in was explicity for us.
            _style = style;
        }

        if (!_style) {
            // Search for a style from the default theme that matches this control's name
            _style = Theme::getDefault()->getStyle(typeName);
            if (!_style) {
                // No style was found, use an empty style
                _style = style ? style->getTheme()->getEmptyStyle() : Theme::getDefault()->getEmptyStyle();
            }
        }
        holdTheme();

        if (properties) {
            const auto& id = properties->getId();
            if (!id.empty())
                _id = id;

            // Properties not defined by the style.
            const std::string alignmentString(properties->getString("alignment"));
            _alignment = getAlignment(alignmentString);
            _consumeInputEvents = properties->getBool("consumeInputEvents", true);
            _visible = properties->getBool("visible", true);

            if (properties->exists("zIndex")) {
                _zIndex = properties->getInt("zIndex");
            } else {
                _zIndex = -1;
            }
            if (properties->exists("canFocus"))
                _canFocus = properties->getBool("canFocus", false);
            if (properties->exists("focusIndex")) {
                _focusIndex = properties->getInt("focusIndex");
            } else {
                _focusIndex = -1;
            }
            float bounds[2];
            bool boundsBits[2];
            const std::string position(properties->getString("position"));
            if (!position.empty() && parseCoordPair(position, &bounds[0], &bounds[1], &boundsBits[0], &boundsBits[1])) {
                setX(bounds[0], boundsBits[0]);
                setY(bounds[1], boundsBits[1]);
            } else {
                if (properties->exists("x")) {
                    bounds[0] = parseCoord(properties->getString("x", "0"), &boundsBits[0]);
                    setX(bounds[0], boundsBits[0]);
                }
                if (properties->exists("y")) {
                    bounds[1] = parseCoord(properties->getString("y", "0"), &boundsBits[1]);
                    setY(bounds[1], boundsBits[1]);
                }
            }
            // If there is an explicitly specified size, width or height, unset the corresponding autoSize bit
            const std::string size(properties->getString("size"));
            if (!size.empty() && parseCoordPair(size, &bounds[0], &bounds[1], &boundsBits[0], &boundsBits[1])) {
                setWidth(bounds[0], boundsBits[0]);
                setHeight(bounds[1], boundsBits[1]);
            } else {
                const std::string width(properties->getString("width"));
                if (!width.empty()) {
                    bounds[0] = parseCoord(width, &boundsBits[0]);
                    setWidth(bounds[0], boundsBits[0]);
                }
                const std::string height(properties->getString("height"));
                if (!height.empty()) {
                    bounds[1] = parseCoord(height, &boundsBits[1]);
                    setHeight(bounds[1], boundsBits[1]);
                }
            }
            // Backwards Compatibility: Support deprecated autoWidth and autoHeight properties,
            // which resolve to width=100% and height=100%.
            if (properties->getBool("autoWidth"))
                setWidth(1.0f, true);
            if (properties->getBool("autoHeight"))
                setHeight(1.0f, true);

            // Parse the auto-size mode for the control (this overrides explicit sizes and legacy autoWidth/autoHeight)
            _autoSize = parseAutoSize(properties->getString("autoSize"));

            // If there is are simple padding or margin variables, parse them
            if (properties->exists("padding")) {
                float pad = properties->getFloat("padding");
                setPadding(pad, pad, pad, pad);
            }
            if (properties->exists("margin")) {
                float margin = properties->getFloat("margin");
                setPadding(margin, margin, margin, margin);
            }

            if (properties->exists("enabled")) {
                setEnabled(properties->getBool("enabled"));
            }

            // Potentially override themed properties for all states.
            overrideThemedProperties(properties, kStateAll);

            // Override themed properties on specific states.
            Properties* innerSpace = properties->getNextNamespace();
            while (innerSpace != nullptr) {
                std::string spaceName(innerSpace->getNamespace());
                std::transform(spaceName.begin(), spaceName.end(), spaceName.begin(), (int (*)(int))toupper);
                if (spaceName == "STATENORMAL") {
                    overrideThemedProperties(innerSpace, NORMAL);
                } else if (spaceName == "STATEFOCUS") {
                    overrideThemedProperties(innerSpace, FOCUS);
                } else if (spaceName == "STATEACTIVE") {
                    overrideThemedProperties(innerSpace, ACTIVE);
                } else if (spaceName == "STATEDISABLED") {
                    overrideThemedProperties(innerSpace, DISABLED);
                } else if (spaceName == "STATEHOVER") {
                    overrideThemedProperties(innerSpace, HOVER);
                } else if (spaceName == "MARGIN") {
                    setMargin(innerSpace->getFloat("top"), innerSpace->getFloat("bottom"), innerSpace->getFloat("left"),
                              innerSpace->getFloat("right"));
                } else if (spaceName == "PADDING") {
                    setPadding(innerSpace->getFloat("top"), innerSpace->getFloat("bottom"),
                               innerSpace->getFloat("left"), innerSpace->getFloat("right"));
                }
                innerSpace = properties->getNextNamespace();
            }
        }
    }

    //----------------------------------------------------------------------------
    void Control::setX(float x, bool percentage) noexcept {
        if (_relativeBounds.x != x || percentage != ((_boundsBits & _kBoundsXPercentageBit) != 0)) {
            setXInternal(x, percentage);
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setXInternal(float x, bool percentage) noexcept {
        _relativeBounds.x = x;
        if (percentage) {
            _boundsBits |= _kBoundsXPercentageBit;
        } else {
            _boundsBits &= ~_kBoundsXPercentageBit;
            _bounds.x = x;
        }
    }

    //----------------------------------------------------------------------------
    bool Control::isXPercentage() const noexcept {
        return (_boundsBits & _kBoundsXPercentageBit) != 0;
    }

    //----------------------------------------------------------------------------
    void Control::setY(float y, bool percentage) noexcept {
        if (_relativeBounds.y != y || percentage != ((_boundsBits & _kBoundsYPercentageBit) != 0)) {
            setYInternal(y, percentage);
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setYInternal(float y, bool percentage) noexcept {
        _relativeBounds.y = y;
        if (percentage) {
            _boundsBits |= _kBoundsYPercentageBit;
        } else {
            _boundsBits &= ~_kBoundsYPercentageBit;
            _bounds.y = y;
        }
    }

    //----------------------------------------------------------------------------
    bool Control::isYPercentage() const noexcept {
        return (_boundsBits & _kBoundsYPercentageBit) != 0;
    }

    //----------------------------------------------------------------------------
    void Control::setWidth(float width, bool percentage) noexcept {
        _autoSize = Core::withoutFlag(_autoSize, AUTO_SIZE_WIDTH);

        if (_relativeBounds.width != width || percentage != ((_boundsBits & _kBoundsWidthPercentageBit) != 0)) {
            setWidthInternal(width, percentage);
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setWidthInternal(float width, bool percentage) noexcept {
        _relativeBounds.width = width;
        if (percentage) {
            _boundsBits |= _kBoundsWidthPercentageBit;
        } else {
            _boundsBits &= ~_kBoundsWidthPercentageBit;
            _bounds.width = width;
        }
    }

    //----------------------------------------------------------------------------
    bool Control::isWidthPercentage() const noexcept {
        return (_boundsBits & _kBoundsWidthPercentageBit) != 0;
    }

    //----------------------------------------------------------------------------
    void Control::setHeight(float height, bool percentage) noexcept {
        _autoSize = Core::withoutFlag(_autoSize, AUTO_SIZE_HEIGHT);

        if (_relativeBounds.height != height || percentage != ((_boundsBits & _kBoundsHeightPercentageBit) != 0)) {
            setHeightInternal(height, percentage);
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setHeightInternal(float height, bool percentage) noexcept {
        _relativeBounds.height = height;
        if (percentage) {
            _boundsBits |= _kBoundsHeightPercentageBit;
        } else {
            _boundsBits &= ~_kBoundsHeightPercentageBit;
            _bounds.height = height;
        }
    }

    //----------------------------------------------------------------------------
    bool Control::isHeightPercentage() const noexcept {
        return (_boundsBits & _kBoundsHeightPercentageBit) != 0;
    }

    //----------------------------------------------------------------------------
    void Control::setPosition(float x, float y) noexcept {
        setX(x);
        setY(y);
    }

    //----------------------------------------------------------------------------
    void Control::setSize(float width, float height) noexcept {
        setWidth(width);
        setHeight(height);
    }

    //----------------------------------------------------------------------------
    void Control::setBounds(const Rectangle& bounds) noexcept {
        setX(bounds.x);
        setY(bounds.y);
        setWidth(bounds.width);
        setHeight(bounds.height);
    }

    //----------------------------------------------------------------------------
    void Control::setAlignment(Alignment alignment) noexcept {
        if (_alignment != alignment) {
            _alignment = alignment;
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setAutoSize(AutoSize mode) noexcept {
        if (_autoSize != mode) {
            _autoSize = mode;
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setVisible(bool visible) noexcept {
        if (_visible != visible) {
            _visible = visible;

            if (!_visible)
                if (FormManager* forms = FormManager::find())
                    forms->controlDisabled(this);

            setDirty(_kDirtyBounds);

            // force to update parent boundaries when child is hidden
            Control* parent = _parent;
            while (parent && (parent->_autoSize != AUTO_SIZE_NONE ||
                              static_cast<Container*>(parent)->getLayout()->getType() != Layout::LAYOUT_ABSOLUTE)) {
                parent->setDirty(_kDirtyBounds);
                parent = parent->_parent;
            }
        }
    }

    //----------------------------------------------------------------------------
    bool Control::isVisibleInHierarchy() const noexcept {
        if (!_visible)
            return false;

        if (_parent)
            return _parent->isVisibleInHierarchy();

        return true;
    }

    //----------------------------------------------------------------------------
    bool Control::hasFocus() const noexcept {
        return (Form::getFocusControl() == this);
    }

    //----------------------------------------------------------------------------
    bool Control::setFocus() noexcept {
        if (Form::getFocusControl() != this && canFocus()) {
            if (FormManager* forms = FormManager::find())
                forms->setFocusControl(this);
            return true;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    template <typename F>
    void Control::forEachOverlay(States states, F&& f) noexcept {
        assert(_style);
        static constexpr std::pair<State, Theme::Style::OverlayType> kOverlays[] = {
            {NORMAL, Theme::Style::OVERLAY_NORMAL},
            {FOCUS, Theme::Style::OVERLAY_FOCUS},
            {ACTIVE, Theme::Style::OVERLAY_ACTIVE},
            {DISABLED, Theme::Style::OVERLAY_DISABLED},
            {HOVER, Theme::Style::OVERLAY_HOVER}};
        for (const auto& [state, type] : kOverlays) {
            if (states.has(state)) {
                if (Theme::Style::Overlay* overlay = _style->getOverlay(type))
                    f(*overlay);
            }
        }
    }

    //----------------------------------------------------------------------------
    void Control::setOpacity(float opacity, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setOpacity(opacity);
        });
    }

    //----------------------------------------------------------------------------
    ControlStyle Control::getStyle(State state) const noexcept {
        const Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getStyle();
    }

    //----------------------------------------------------------------------------
    void Control::setStyle(const ControlStyle& style, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setStyle(style);
        });
        if (_autoSize != AUTO_SIZE_NONE)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    float Control::getOpacity(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getOpacity();
    }

    //----------------------------------------------------------------------------
    void Control::setEnabled(bool enabled) noexcept {
        if (enabled != isEnabled()) {
            if (!enabled) {
                if (FormManager* forms = FormManager::find())
                    forms->controlDisabled(this);
            }
            _state = enabled ? NORMAL : DISABLED;
            setDirty(_kDirtyState);
        }
    }

    //----------------------------------------------------------------------------
    bool Control::isEnabledInHierarchy() const noexcept {
        if (!isEnabled())
            return false;
        if (_parent)
            return _parent->isEnabledInHierarchy();

        return true;
    }

    //----------------------------------------------------------------------------
    void Control::setBorder(float top, float bottom, float left, float right, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setBorder(top, bottom, left, right);
        });
        setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    const Theme::Border& Control::getBorder(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getBorder();
    }

    //----------------------------------------------------------------------------
    void Control::setSkinRegion(const Rectangle& region, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setSkinRegion(region, _style->_tw, _style->_th);
        });
    }

    //----------------------------------------------------------------------------
    const Rectangle& Control::getSkinRegion(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getSkinRegion();
    }

    //----------------------------------------------------------------------------
    void Control::setSkinColor(const Vector4& color, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setSkinColor(color);
        });
    }

    //----------------------------------------------------------------------------
    const Vector4& Control::getSkinColor(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getSkinColor();
    }

    //----------------------------------------------------------------------------
    void Control::setMargin(float top, float bottom, float left, float right) noexcept {
        assert(_style);
        overrideStyle();
        _style->setMargin(top, bottom, left, right);
        setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    const Theme::Margin& Control::getMargin() const noexcept {
        assert(_style);
        return _style->getMargin();
    }

    //----------------------------------------------------------------------------
    void Control::setPadding(float top, float bottom, float left, float right) noexcept {
        assert(_style);
        overrideStyle();
        _style->setPadding(top, bottom, left, right);
        setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    const Theme::Padding& Control::getPadding() const noexcept {
        assert(_style);
        return _style->getPadding();
    }

    //----------------------------------------------------------------------------
    void Control::setImageRegion(const std::string& id, const Rectangle& region, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setImageRegion(id, region, _style->_tw, _style->_th);
        });
    }

    //----------------------------------------------------------------------------
    const Rectangle& Control::getImageRegion(std::string_view id, State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getImageRegion(id);
    }

    //----------------------------------------------------------------------------
    void Control::setImageColor(const std::string& id, const Vector4& color, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setImageColor(id, color);
        });
    }

    //----------------------------------------------------------------------------
    const Vector4& Control::getImageColor(std::string_view id, State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getImageColor(id);
    }

    //----------------------------------------------------------------------------
    const Theme::UVs& Control::getImageUVs(std::string_view id, State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getImageUVs(id);
    }

    //----------------------------------------------------------------------------
    void Control::setCursorRegion(const Rectangle& region, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setCursorRegion(region, _style->_tw, _style->_th);
        });
    }

    //----------------------------------------------------------------------------
    const Rectangle& Control::getCursorRegion(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getCursorRegion();
    }

    //----------------------------------------------------------------------------
    void Control::setCursorColor(const Vector4& color, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setCursorColor(color);
        });
    }

    //----------------------------------------------------------------------------
    const Vector4& Control::getCursorColor(State state) noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getCursorColor();
    }

    //----------------------------------------------------------------------------
    const Theme::UVs& Control::getCursorUVs(State state) noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getCursorUVs();
    }

    //----------------------------------------------------------------------------
    void Control::setFont(Font* font, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setFont(font);
        });

        if (_autoSize != AUTO_SIZE_NONE)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    Font* Control::getFont(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getFont();
    }

    //----------------------------------------------------------------------------
    void Control::setFontSize(unsigned int fontSize, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setFontSize(fontSize);
        });

        if (_autoSize != AUTO_SIZE_NONE)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    unsigned int Control::getFontSize(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getFontSize();
    }

    //----------------------------------------------------------------------------
    void Control::setTextColor(const Vector4& color, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setTextColor(color);
        });
    }

    //----------------------------------------------------------------------------
    const Vector4& Control::getTextColor(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getTextColor();
    }

    //----------------------------------------------------------------------------
    void Control::setTextAlignment(Font::Justify alignment, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setTextAlignment(alignment);
        });
    }

    //----------------------------------------------------------------------------
    Font::Justify Control::getTextAlignment(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getTextAlignment();
    }

    //----------------------------------------------------------------------------
    void Control::setTextRightToLeft(bool rightToLeft, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setTextRightToLeft(rightToLeft);
        });
    }

    //----------------------------------------------------------------------------
    bool Control::getTextRightToLeft(State state) const noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getTextRightToLeft();
    }

    //----------------------------------------------------------------------------
    void Control::setStyle(Theme::Style* style) noexcept {
        if (style != _style) {
            // A new style replaces the control's own copy, if it had one.
            _style = style;
            _ownedStyle.reset();
            holdTheme();
            setDirty(_kDirtyBounds);
        }
    }

    //----------------------------------------------------------------------------
    void Control::holdTheme() noexcept {
        Theme* theme = _style ? _style->getTheme() : nullptr;
        _theme = theme ? theme->shared_from_this() : nullptr;
    }

    //----------------------------------------------------------------------------
    Control::State Control::getState() const noexcept {
        if (Form::getFocusControl() == this) {
            // Active is the only state that overrides focus state
            return _state == ACTIVE ? ACTIVE : FOCUS;
        }

        return _state;
    }

    //----------------------------------------------------------------------------
    Theme::Style::OverlayType Control::getOverlayType() const noexcept {
        switch (getState()) {
            case Control::NORMAL: return Theme::Style::OVERLAY_NORMAL;
            case Control::FOCUS: return Theme::Style::OVERLAY_FOCUS;
            case Control::ACTIVE: return Theme::Style::OVERLAY_ACTIVE;
            case Control::DISABLED: return Theme::Style::OVERLAY_DISABLED;
            case Control::HOVER: return Theme::Style::OVERLAY_HOVER;
            default: return Theme::Style::OVERLAY_NORMAL;
        }
    }

    //----------------------------------------------------------------------------
    void Control::setZIndex(int zIndex) noexcept {
        if (zIndex != _zIndex) {
            _zIndex = zIndex;

            if (_parent) {
                _parent->sortControls();
            }
        }
    }

    //----------------------------------------------------------------------------
    Control::ControlSignal* Control::getSignal(Event event) noexcept {
        switch (event) {
            case Event::Press: return &onPress;
            case Event::Release: return &onRelease;
            case Event::Click: return &onClick;
            case Event::FocusGained: return &onFocusGained;
            case Event::FocusLost: return &onFocusLost;
            // The control types that send these have their own, typed signals.
            case Event::ValueChanged:
            case Event::TextChanged:
            case Event::Activated: return nullptr;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool Control::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        return false;
    }

    //----------------------------------------------------------------------------
    bool Control::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        // Return false instead of _consumeInputEvents to allow handling to be
        // routed to touchEvent before consuming.
        return false;
    }

    //----------------------------------------------------------------------------
    void Control::notify(Event event) noexcept {
        // The signal runs game code, which may release this control, say by closing its form. Keep
        // the control alive until this returns; the signal itself copes with that too.
        auto self = shared_from_this();

        controlEvent(event);
        if (ControlSignal* signal = getSignal(event))
            signal->emit(this);
    }

    //----------------------------------------------------------------------------
    void Control::update(float elapsedTime) noexcept {
        State state = getState();

        // Update visual state if it's dirty
        if (_dirtyBits & _kDirtyState)
            updateState(getState());

        // Since opacity is pre-multiplied, we compute it every frame so that we don't need to
        // dirty the entire hierarchy any time a state changes (which could affect opacity).
        _opacity = getOpacity(state);
        if (_parent)
            _opacity *= _parent->_opacity;
    }

    //----------------------------------------------------------------------------
    void Control::updateState(State state) noexcept {
        // Clear dirty state bit
        _dirtyBits &= ~_kDirtyState;

        // Cache themed attributes for performance.
        _skin = getSkin(state);
    }

    //----------------------------------------------------------------------------
    bool Control::updateBoundsInternal(const Vector2& offset) noexcept {
        // If our state is currently dirty, update it here so that any rendering state objects needed
        // for bounds computation are accessible.
        State state = getState();
        if (_dirtyBits & _kDirtyState) {
            updateState(state);
            _dirtyBits &= ~_kDirtyState;
        }

        // If we are a container, always update child bounds first
        bool changed = false;
        if (isContainer())
            changed = static_cast<Container*>(this)->updateChildBounds();

        // Clear our dirty bounds bit
        bool dirtyBounds = (_dirtyBits & _kDirtyBounds) != 0;
        _dirtyBits &= ~_kDirtyBounds;

        if (dirtyBounds) {
            // Store old bounds so we can determine if they change
            Rectangle oldAbsoluteBounds(_absoluteBounds);
            Rectangle oldAbsoluteClipBounds(_absoluteClipBounds);
            Rectangle oldViewportBounds(_viewportBounds);
            Rectangle oldViewportClipBounds(_viewportClipBounds);

            updateBounds();
            updateAbsoluteBounds(offset);

            if (_absoluteBounds != oldAbsoluteBounds || _absoluteClipBounds != oldAbsoluteClipBounds ||
                _viewportBounds != oldViewportBounds || _viewportClipBounds != oldViewportClipBounds) {
                if (isContainer())
                    static_cast<Container*>(this)->setChildrenDirty(_kDirtyBounds, true);
                changed = true;
            }
        }

        return changed;
    }

    //----------------------------------------------------------------------------
    void Control::updateBounds() noexcept {
        Game* game = Game::getInstance();

        const Rectangle parentAbsoluteBounds =
            _parent ? _parent->_viewportBounds : Rectangle(0, 0, game->getViewport().width, game->getViewport().height);

        const Theme::Margin& margin = _style->getMargin();

        // Calculate local unclipped bounds.
        _bounds.set(_relativeBounds);
        if (isXPercentage())
            _bounds.x = _bounds.x * parentAbsoluteBounds.width + margin.left;
        if (isYPercentage())
            _bounds.y = _bounds.y * parentAbsoluteBounds.height + margin.top;
        if (isWidthPercentage())
            _bounds.width *= parentAbsoluteBounds.width;
        if (isHeightPercentage())
            _bounds.height *= parentAbsoluteBounds.height;

        // Apply control alignment
        if (_alignment != Control::ALIGN_TOP_LEFT) {
            const Rectangle& parentBounds =
                _parent ? _parent->getBounds() : Rectangle(0, 0, game->getViewport().width, game->getViewport().height);
            const Theme::Border& parentBorder =
                _parent ? _parent->getBorder(_parent->getState()) : Theme::Border::empty();
            const Theme::Padding& parentPadding = _parent ? _parent->getPadding() : Theme::Padding::empty();

            float clipWidth, clipHeight;
            if (_parent && (_parent->getScroll() != Container::SCROLL_NONE)) {
                const Rectangle& verticalScrollBarBounds =
                    _parent->getImageRegion("verticalScrollBar", _parent->getState());
                const Rectangle& horizontalScrollBarBounds =
                    _parent->getImageRegion("horizontalScrollBar", _parent->getState());
                clipWidth = parentBounds.width - parentBorder.left - parentBorder.right - parentPadding.left -
                            parentPadding.right - verticalScrollBarBounds.width;
                clipHeight = parentBounds.height - parentBorder.top - parentBorder.bottom - parentPadding.top -
                             parentPadding.bottom - horizontalScrollBarBounds.height;
            } else {
                clipWidth = parentBounds.width - parentBorder.left - parentBorder.right - parentPadding.left -
                            parentPadding.right;
                clipHeight = parentBounds.height - parentBorder.top - parentBorder.bottom - parentPadding.top -
                             parentPadding.bottom;
            }

            // Vertical alignment
            if (Core::hasFlag(_alignment, Control::ALIGN_BOTTOM)) {
                _bounds.y = clipHeight - _bounds.height - margin.bottom;
            } else if (Core::hasFlag(_alignment, Control::ALIGN_VCENTER)) {
                _bounds.y = clipHeight * 0.5f - _bounds.height * 0.5f + (margin.top - margin.bottom) * 0.5f;
            } else if (Core::hasFlag(_alignment, Control::ALIGN_TOP)) {
                _bounds.y = margin.top;
            }

            // Horizontal alignment
            if (Core::hasFlag(_alignment, Control::ALIGN_RIGHT)) {
                _bounds.x = clipWidth - _bounds.width - margin.right;
            } else if (Core::hasFlag(_alignment, Control::ALIGN_HCENTER)) {
                _bounds.x = clipWidth * 0.5f - _bounds.width * 0.5f + (margin.left - margin.right) * 0.5f;
            } else if (Core::hasFlag(_alignment, Control::ALIGN_LEFT)) {
                _bounds.x = margin.left;
            }
        }
    }

    //----------------------------------------------------------------------------
    void Control::updateAbsoluteBounds(const Vector2& offset) noexcept {
        Game* game = Game::getInstance();

        const Rectangle parentAbsoluteBounds =
            _parent ? _parent->_viewportBounds : Rectangle(0, 0, game->getViewport().width, game->getViewport().height);
        const Rectangle parentAbsoluteClip = _parent ? _parent->_viewportClipBounds : parentAbsoluteBounds;

        // Compute content area padding values
        const Theme::Border& border = getBorder(NORMAL);
        const Theme::Padding& padding = getPadding();
        float lpadding = border.left + padding.left;
        float rpadding = border.right + padding.right;
        float tpadding = border.top + padding.top;
        float bpadding = border.bottom + padding.bottom;
        float hpadding = lpadding + rpadding;
        float vpadding = tpadding + bpadding;

        // Calculate absolute unclipped bounds
        _absoluteBounds.set(parentAbsoluteBounds.x + offset.x + _bounds.x,
                            parentAbsoluteBounds.y + offset.y + _bounds.y, _bounds.width, _bounds.height);

        // Calculate absolute clipped bounds
        std::ignore = Rectangle::intersect(_absoluteBounds, parentAbsoluteClip, &_absoluteClipBounds);

        // Calculate the local clipped bounds
        _clipBounds.set(max(_absoluteClipBounds.x - _absoluteBounds.x, 0.0f),
                        max(_absoluteClipBounds.y - _absoluteBounds.y, 0.0f), _absoluteClipBounds.width,
                        _absoluteClipBounds.height);

        // Calculate the absolute unclipped viewport bounds (content area, which does not include border and padding)
        _viewportBounds.set(_absoluteBounds.x + lpadding, _absoluteBounds.y + tpadding,
                            _absoluteBounds.width - hpadding, _absoluteBounds.height - vpadding);

        // Calculate the absolute clipped viewport bounds
        std::ignore = Rectangle::intersect(_viewportBounds, parentAbsoluteClip, &_viewportClipBounds);
    }

    //----------------------------------------------------------------------------
    void Control::startBatch(Form* form, SpriteBatch* batch) noexcept {
        form->startBatch(batch);
    }

    //----------------------------------------------------------------------------
    void Control::finishBatch(Form* form, SpriteBatch* batch) noexcept {
        form->finishBatch(batch);
    }

    //----------------------------------------------------------------------------
    unsigned int Control::draw(Form* form, const Rectangle& clip) noexcept {
        if (!_visible)
            return 0;

        unsigned int drawCalls = drawBorder(form, clip);
        drawCalls += drawImages(form, clip);
        drawCalls += drawText(form, clip);
        return drawCalls;
    }

    //----------------------------------------------------------------------------
    unsigned int Control::drawBorder(Form* form, const Rectangle& clip) noexcept {
        if (!form || !_skin || _absoluteBounds.width <= 0 || _absoluteBounds.height <= 0)
            return 0;

        unsigned int drawCalls = 0;

        SpriteBatch* batch = _style->getTheme()->getSpriteBatch();
        startBatch(form, batch);

        // Get the border and background images for this control's current state.
        const Theme::UVs& topLeft = _skin->getUVs(Theme::Skin::TOP_LEFT);
        const Theme::UVs& top = _skin->getUVs(Theme::Skin::TOP);
        const Theme::UVs& topRight = _skin->getUVs(Theme::Skin::TOP_RIGHT);
        const Theme::UVs& left = _skin->getUVs(Theme::Skin::LEFT);
        const Theme::UVs& center = _skin->getUVs(Theme::Skin::CENTER);
        const Theme::UVs& right = _skin->getUVs(Theme::Skin::RIGHT);
        const Theme::UVs& bottomLeft = _skin->getUVs(Theme::Skin::BOTTOM_LEFT);
        const Theme::UVs& bottom = _skin->getUVs(Theme::Skin::BOTTOM);
        const Theme::UVs& bottomRight = _skin->getUVs(Theme::Skin::BOTTOM_RIGHT);

        // Calculate screen-space positions.
        const Theme::Border& border = getBorder(getState());
        Vector4 skinColor = _skin->getColor();
        skinColor.w *= _opacity;

        float midWidth = _absoluteBounds.width - border.left - border.right;
        float midHeight = _absoluteBounds.height - border.top - border.bottom;
        float midX = _absoluteBounds.x + border.left;
        float midY = _absoluteBounds.y + border.top;
        float rightX = _absoluteBounds.x + _absoluteBounds.width - border.right;
        float bottomY = _absoluteBounds.y + _absoluteBounds.height - border.bottom;

        // Draw themed border sprites.
        if (!border.left && !border.right && !border.top && !border.bottom) {
            // No border, just draw the image.
            batch->draw(_absoluteBounds.x, _absoluteBounds.y, _absoluteBounds.width, _absoluteBounds.height, center.u1,
                        center.v1, center.u2, center.v2, skinColor, clip);
            ++drawCalls;
        } else {
            if (border.left && border.top) {
                batch->draw(_absoluteBounds.x, _absoluteBounds.y, border.left, border.top, topLeft.u1, topLeft.v1,
                            topLeft.u2, topLeft.v2, skinColor, clip);
                ++drawCalls;
            }
            if (border.top) {
                batch->draw(_absoluteBounds.x + border.left, _absoluteBounds.y, midWidth, border.top, top.u1, top.v1,
                            top.u2, top.v2, skinColor, clip);
                ++drawCalls;
            }
            if (border.right && border.top) {
                batch->draw(rightX, _absoluteBounds.y, border.right, border.top, topRight.u1, topRight.v1, topRight.u2,
                            topRight.v2, skinColor, clip);
                ++drawCalls;
            }
            if (border.left) {
                batch->draw(_absoluteBounds.x, midY, border.left, midHeight, left.u1, left.v1, left.u2, left.v2,
                            skinColor, clip);
                ++drawCalls;
            }

            // Always draw the background.
            batch->draw(_absoluteBounds.x + border.left, _absoluteBounds.y + border.top,
                        _absoluteBounds.width - border.left - border.right,
                        _absoluteBounds.height - border.top - border.bottom, center.u1, center.v1, center.u2, center.v2,
                        skinColor, clip);
            ++drawCalls;

            if (border.right) {
                batch->draw(rightX, midY, border.right, midHeight, right.u1, right.v1, right.u2, right.v2, skinColor,
                            clip);
                ++drawCalls;
            }
            if (border.bottom && border.left) {
                batch->draw(_absoluteBounds.x, bottomY, border.left, border.bottom, bottomLeft.u1, bottomLeft.v1,
                            bottomLeft.u2, bottomLeft.v2, skinColor, clip);
                ++drawCalls;
            }
            if (border.bottom) {
                batch->draw(midX, bottomY, midWidth, border.bottom, bottom.u1, bottom.v1, bottom.u2, bottom.v2,
                            skinColor, clip);
                ++drawCalls;
            }
            if (border.bottom && border.right) {
                batch->draw(rightX, bottomY, border.right, border.bottom, bottomRight.u1, bottomRight.v1,
                            bottomRight.u2, bottomRight.v2, skinColor, clip);
                ++drawCalls;
            }
        }

        finishBatch(form, batch);

        return drawCalls;
    }

    //----------------------------------------------------------------------------
    Control::State Control::getState(const std::string& state) noexcept {
        if (state.empty()) {
            return NORMAL;
        }

        if (state.compare("NORMAL") == 0) {
            return NORMAL;
        } else if (state.compare("ACTIVE") == 0) {
            return ACTIVE;
        } else if (state.compare("FOCUS") == 0) {
            return FOCUS;
        } else if (state.compare("DISABLED") == 0) {
            return DISABLED;
        } else if (state.compare("HOVER") == 0) {
            return HOVER;
        }

        return NORMAL;
    }

    //----------------------------------------------------------------------------
    Theme::ThemeImage* Control::getImage(std::string_view id, State state) noexcept {
        Theme::ThemeImage* image = nullptr;

        Theme::Style::Overlay* overlay = getOverlay(state);
        if (overlay) {
            Theme::ImageList* imageList = overlay->getImageList();
            if (imageList)
                image = imageList->getImage(id);
        }

        return image ? image : _style->getTheme()->_emptyImage.get();
    }

    //----------------------------------------------------------------------------
    bool Control::isChild(Control* control) const noexcept {
        if (!control)
            return false;

        Control* parent = _parent;
        while (parent) {
            if (parent == control)
                return true;
            parent = parent->_parent;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    Form* Control::getTopLevelForm() const noexcept {
        if (_parent)
            return _parent->getTopLevelForm();

        if (isContainer()) {
            Container* container = static_cast<Container*>(const_cast<Control*>(this));
            if (container->isForm())
                return static_cast<Form*>(container);
        }

        return nullptr;
    }

    //----------------------------------------------------------------------------
    // Implementation of AnimationHandler
    //----------------------------------------------------------------------------
    unsigned int Control::getAnimationPropertyComponentCount(int propertyId) const noexcept {
        switch (propertyId) {
            case kAnimatePosition:
            case kAnimateSize: return 2;

            case kAnimatePositionX:
            case kAnimatePositionY:
            case kAnimateSizeWidth:
            case kAnimateSizeHeight:
            case kAnimateOpacity: return 1;

            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    void Control::getAnimationPropertyValue(int propertyId, AnimationValue& value) noexcept {
        switch (propertyId) {
            case kAnimatePosition:
                value.setFloat(0, _bounds.x);
                value.setFloat(1, _bounds.y);
                break;
            case kAnimateSize:
                value.setFloat(0, _bounds.width);
                value.setFloat(1, _bounds.height);
                break;
            case kAnimatePositionX: value.setFloat(0, _bounds.x); break;
            case kAnimatePositionY: value.setFloat(0, _bounds.y); break;
            case kAnimateSizeWidth: value.setFloat(0, _bounds.width); break;
            case kAnimateSizeHeight: value.setFloat(0, _bounds.height); break;
            case kAnimateOpacity: value.setFloat(0, _opacity); break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void Control::setAnimationPropertyValue(int propertyId, AnimationValue& value, float blendWeight) noexcept {
        switch (propertyId) {
            case kAnimatePosition:
                setX(Curve::lerp(blendWeight, _bounds.x, value.getFloat(0)), isXPercentage());
                setY(Curve::lerp(blendWeight, _bounds.y, value.getFloat(1)), isYPercentage());
                break;
            case kAnimatePositionX:
                setX(Curve::lerp(blendWeight, _bounds.x, value.getFloat(0)), isXPercentage());
                break;
            case kAnimatePositionY:
                setY(Curve::lerp(blendWeight, _bounds.y, value.getFloat(0)), isYPercentage());
                break;
            case kAnimateSize:
                setWidth(Curve::lerp(blendWeight, _bounds.width, value.getFloat(0)), isWidthPercentage());
                setHeight(Curve::lerp(blendWeight, _bounds.height, value.getFloat(1)), isHeightPercentage());
                break;
            case kAnimateSizeWidth:
                setWidth(Curve::lerp(blendWeight, _bounds.width, value.getFloat(0)), isWidthPercentage());
                break;
            case kAnimateSizeHeight:
                setHeight(Curve::lerp(blendWeight, _bounds.height, value.getFloat(0)), isHeightPercentage());
                break;
            case kAnimateOpacity: setOpacity(Curve::lerp(blendWeight, _opacity, value.getFloat(0))); break;
        }
    }

    //----------------------------------------------------------------------------
    Theme::Style::Overlay* Control::getOverlay(State state) const noexcept {
        assert(_style);

        Theme::Style::Overlay* overlay = nullptr;

        switch (state) {
            case Control::NORMAL: return _style->getOverlay(Theme::Style::OVERLAY_NORMAL);

            case Control::FOCUS: overlay = _style->getOverlay(Theme::Style::OVERLAY_FOCUS); break;

            case Control::ACTIVE:
                overlay = _style->getOverlay(Theme::Style::OVERLAY_ACTIVE);
                if (!overlay && hasFocus())
                    overlay = _style->getOverlay(Theme::Style::OVERLAY_FOCUS);
                break;

            case Control::DISABLED: overlay = _style->getOverlay(Theme::Style::OVERLAY_DISABLED); break;

            case Control::HOVER:
                overlay = _style->getOverlay(Theme::Style::OVERLAY_HOVER);
                if (!overlay && hasFocus())
                    overlay = _style->getOverlay(Theme::Style::OVERLAY_FOCUS);
                break;
        }

        // Fall back to normal overlay if more specific state overlay not found
        if (!overlay)
            overlay = _style->getOverlay(Theme::Style::OVERLAY_NORMAL);

        return overlay;
    }

    //----------------------------------------------------------------------------
    void Control::overrideStyle() noexcept {
        if (_ownedStyle)
            return;

        // Copy the style, so that changing it does not change every control that shares it.
        assert(_style);
        _ownedStyle = _style->clone();
        _style = _ownedStyle.get();
    }

    //----------------------------------------------------------------------------
    void Control::overrideThemedProperties(Properties* properties, States states) noexcept {
        assert(properties);
        assert(_style);
        assert(_style->_theme);

        Theme::ImageList* imageList = nullptr;
        Theme::ThemeImage* cursor = nullptr;
        Theme::Skin* skin = nullptr;
        _style->_theme->lookUpSprites(properties, &imageList, &cursor, &skin);

        if (imageList) {
            setImageList(imageList, states);
        }

        if (cursor) {
            setCursor(cursor, states);
        }

        if (skin) {
            setSkin(skin, states);
        }

        if (properties->exists("font")) {
            // A font that does not load (the error is logged) leaves the style's font in place.
            if (const Core::Result<FontPtr> font = Font::create(std::string(properties->getString("font"))))
                setFont(font->get(), states);
        }

        if (properties->exists("fontSize")) {
            setFontSize(properties->getInt("fontSize"), states);
        }

        if (properties->exists("textColor")) {
            if (const std::optional<Vector4> textColor = properties->get<Color>("textColor"))
                setTextColor(*textColor, states);
        }

        if (properties->exists("textAlignment")) {
            setTextAlignment(Font::getJustify(properties->getString("textAlignment")), states);
        }

        if (properties->exists("rightToLeft")) {
            setTextRightToLeft(properties->getBool("rightToLeft"), states);
        }
        if (properties->exists("opacity")) {
            setOpacity(properties->getFloat("opacity"), states);
        }
    }

    //----------------------------------------------------------------------------
    void Control::setImageList(Theme::ImageList* imageList, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setImageList(imageList);
        });
        if (_autoSize != AUTO_SIZE_NONE)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    void Control::setCursor(Theme::ThemeImage* cursor, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setCursor(cursor);
        });
    }

    //----------------------------------------------------------------------------
    void Control::setSkin(Theme::Skin* skin, States states) noexcept {
        overrideStyle();
        forEachOverlay(states, [&](Theme::Style::Overlay& overlay) {
            overlay.setSkin(skin);
        });
        if (_autoSize != AUTO_SIZE_NONE)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    Theme::Skin* Control::getSkin(State state) noexcept {
        Theme::Style::Overlay* overlay = getOverlay(state);
        assert(overlay);
        return overlay->getSkin();
    }

    //----------------------------------------------------------------------------
    Control::Alignment Control::getAlignment(std::string_view alignment) noexcept {
        if (alignment.empty()) {
            return Control::ALIGN_TOP_LEFT;
        }

        if (alignment == "ALIGN_LEFT") {
            return Control::ALIGN_LEFT;
        } else if (alignment == "ALIGN_HCENTER") {
            return Control::ALIGN_HCENTER;
        } else if (alignment == "ALIGN_RIGHT") {
            return Control::ALIGN_RIGHT;
        } else if (alignment == "ALIGN_TOP") {
            return Control::ALIGN_TOP;
        } else if (alignment == "ALIGN_VCENTER") {
            return Control::ALIGN_VCENTER;
        } else if (alignment == "ALIGN_BOTTOM") {
            return Control::ALIGN_BOTTOM;
        } else if (alignment == "ALIGN_TOP_LEFT") {
            return Control::ALIGN_TOP_LEFT;
        } else if (alignment == "ALIGN_VCENTER_LEFT") {
            return Control::ALIGN_VCENTER_LEFT;
        } else if (alignment == "ALIGN_BOTTOM_LEFT") {
            return Control::ALIGN_BOTTOM_LEFT;
        } else if (alignment == "ALIGN_TOP_HCENTER") {
            return Control::ALIGN_TOP_HCENTER;
        } else if (alignment == "ALIGN_VCENTER_HCENTER") {
            return Control::ALIGN_VCENTER_HCENTER;
        } else if (alignment == "ALIGN_BOTTOM_HCENTER") {
            return Control::ALIGN_BOTTOM_HCENTER;
        } else if (alignment == "ALIGN_TOP_RIGHT") {
            return Control::ALIGN_TOP_RIGHT;
        } else if (alignment == "ALIGN_VCENTER_RIGHT") {
            return Control::ALIGN_VCENTER_RIGHT;
        } else if (alignment == "ALIGN_BOTTOM_RIGHT") {
            return Control::ALIGN_BOTTOM_RIGHT;
        } else {
            Log::Error("Failed to get corresponding control alignment for unsupported value '{}'.", alignment);
        }
        return Control::ALIGN_TOP_LEFT;
    }

    //----------------------------------------------------------------------------
    float Control::parseCoord(std::string_view s, bool* isPercentage) noexcept {
        // strtof gives 0 for text that is not a number, where std::stof would throw.
        if (auto pos = s.find('%'); pos != std::string::npos) {
            *isPercentage = true;
            return std::strtof(std::string(s.substr(0, pos)).c_str(), nullptr) * 0.01f;
        }
        *isPercentage = false;
        return std::strtof(std::string(s).c_str(), nullptr);
    }

    //----------------------------------------------------------------------------
    bool Control::parseCoordPair(std::string_view s, float* v1, float* v2, bool* v1Percentage,
                                 bool* v2Percentage) noexcept {
        auto delimiterPos = s.find(',');
        if (delimiterPos == std::string::npos)
            return false;

        const std::string_view v1Str = s.substr(0, delimiterPos);
        const std::string_view v2Str = s.substr(delimiterPos + 1);

        *v1 = parseCoord(v1Str, v1Percentage);
        *v2 = parseCoord(v2Str, v2Percentage);

        return true;
    }
}  // namespace OnePlay::UI

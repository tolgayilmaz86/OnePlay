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
#include <oneplay/ui/JoystickControl.h>

namespace {
    LOG_DECLARE_MODULE(JoystickControl);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    JoystickControl::~JoystickControl() = default;

    //----------------------------------------------------------------------------
    JoystickControlPtr JoystickControl::create(const std::string& id, Theme::Style* style) noexcept {
        auto joystickControl = std::make_shared<JoystickControl>();
        joystickControl->_id = id;
        joystickControl->initialize("Joystick", style, nullptr);
        return joystickControl;
    }

    //----------------------------------------------------------------------------
    ControlPtr JoystickControl::create(Theme::Style* style, Properties* properties) noexcept {
        auto joystickControl = std::make_shared<JoystickControl>();
        joystickControl->initialize("Joystick", style, properties);
        return joystickControl;
    }

    //----------------------------------------------------------------------------
    void JoystickControl::setInnerRegionSize(const Vector2& size, SizeUnits units) noexcept {
        if (_innerSizePixels) {
            if (!_innerRegionCoord)
                _innerRegionCoord.emplace();

            setRegion(size, *_innerRegionCoord, _innerRegionCoordBoundsBits, units);
            updateAbsoluteSizes();
        }
    }

    //----------------------------------------------------------------------------
    const Vector2& JoystickControl::getInnerRegionSize(SizeUnits* units) const noexcept {
        if (units) {
            units->widthPercentage =
                _innerSizePixels &&
                ((_innerRegionCoord && (_innerRegionCoordBoundsBits & _kBoundsWidthPercentageBit)) ||
                 Control::isXPercentage());
            units->heightPercentage =
                _innerSizePixels &&
                ((_innerRegionCoord && (_innerRegionCoordBoundsBits & _kBoundsHeightPercentageBit)) ||
                 Control::isYPercentage());
        }

        if (_innerSizePixels)
            return *_innerSizePixels;
        else
            return Vector2::zero();
    }

    //----------------------------------------------------------------------------
    void JoystickControl::setOuterRegionSize(const Vector2& size, SizeUnits units) noexcept {
        if (_outerSizePixels) {
            if (!_outerRegionCoord) {
                _outerRegionCoord.emplace();
            }

            setRegion(size, *_outerRegionCoord, _outerRegionCoordBoundsBits, units);
            updateAbsoluteSizes();
        }
    }

    //----------------------------------------------------------------------------
    const Vector2& JoystickControl::getOuterRegionSize(SizeUnits* units) const noexcept {
        if (units) {
            units->widthPercentage =
                _outerSizePixels &&
                ((_outerRegionCoord && (_outerRegionCoordBoundsBits & _kBoundsWidthPercentageBit)) ||
                 Control::isXPercentage());
            units->heightPercentage =
                _outerSizePixels &&
                ((_outerRegionCoord && (_outerRegionCoordBoundsBits & _kBoundsHeightPercentageBit)) ||
                 Control::isYPercentage());
        }

        if (_outerSizePixels)
            return *_outerSizePixels;
        else
            return Vector2::zero();
    }

    //----------------------------------------------------------------------------
    void JoystickControl::setRadius(float radius, bool isPercentage) noexcept {
        _radiusCoord = radius;
        setBoundsBit(isPercentage, _boundsBits, _kBoundsRadiusPercentageBit);
        updateAbsoluteSizes();
    }

    //----------------------------------------------------------------------------
    void JoystickControl::initialize(const std::string& typeName, Theme::Style* style,
                                     Properties* properties) noexcept {
        Control::initialize(typeName, style, properties);

        if (!properties) {
            Log::Warning("JoystickControl creation without properties object is unsupported.");
            return;
        }

        const std::string radiusId{"radius"};
        if (!properties->exists(radiusId)) {
            Log::Warning("JoystickControl: required attribute 'radius' is missing.");
        } else {
            const std::string radiusStr(properties->getString(radiusId));
            bool isPercentage = false;
            _radiusCoord = parseCoord(radiusStr, &isPercentage);
            setBoundsBit(isPercentage, _boundsBits, _kBoundsRadiusPercentageBit);
        }

        const std::string relativeId{"relative"};
        if (properties->exists(relativeId)) {
            setRelative(properties->getBool(relativeId));
        } else {
            setRelative(false);
        }

        const std::string innerRegionId{"innerRegion"};
        if (properties->exists(innerRegionId)) {
            _innerRegionCoord.emplace();
            getRegion(*_innerRegionCoord, _innerRegionCoordBoundsBits,
                      std::string(properties->getString(innerRegionId)));
        }

        const std::string outerRegionId{"outerRegion"};
        if (properties->exists(outerRegionId)) {
            _outerRegionCoord.emplace();
            getRegion(*_outerRegionCoord, _outerRegionCoordBoundsBits,
                      std::string(properties->getString(outerRegionId)));
        }

        _index = properties->getInt("index");
    }

    //----------------------------------------------------------------------------
    void JoystickControl::updateAbsoluteBounds(const Vector2& offset) noexcept {
        Control::updateAbsoluteBounds(offset);
        updateAbsoluteSizes();
    }

    //----------------------------------------------------------------------------
    void JoystickControl::setRegion(const Vector2& regionSizeIn, Vector2& regionSizeOut, int& regionBoundsBitsOut,
                                    SizeUnits units) noexcept {
        regionSizeOut = regionSizeIn;
        setBoundsBit(units.widthPercentage, regionBoundsBitsOut, _kBoundsWidthPercentageBit);
        setBoundsBit(units.heightPercentage, regionBoundsBitsOut, _kBoundsHeightPercentageBit);
    }

    //----------------------------------------------------------------------------
    void JoystickControl::getRegion(Vector2& regionOut, int& regionBoundsBitsOut,
                                    const std::string& regionPropertyId) noexcept {
        bool isWidthPercent = false;
        bool isHeightPercent = false;
        std::ignore = parseCoordPair(regionPropertyId, &regionOut.x, &regionOut.y, &isWidthPercent, &isHeightPercent);
        setBoundsBit(isWidthPercent, regionBoundsBitsOut, _kBoundsWidthPercentageBit);
        setBoundsBit(isHeightPercent, regionBoundsBitsOut, _kBoundsHeightPercentageBit);
    }

    //----------------------------------------------------------------------------
    Vector2 JoystickControl::getPixelSize(const Vector2& region, const int regionBoundsBits) const noexcept {
        Vector2 size;
        size.x = regionBoundsBits & _kBoundsWidthPercentageBit ? _absoluteBounds.width * region.x : region.x;
        size.y = regionBoundsBits & _kBoundsHeightPercentageBit ? _absoluteBounds.height * region.y : region.y;
        return size;
    }

    //----------------------------------------------------------------------------
    Vector2 JoystickControl::getPixelSize(const Theme::ThemeImage* image) const noexcept {
        Rectangle rect = image->getRegion();
        rect.width = isWidthPercentage() ? (_absoluteBounds.width / rect.width) * rect.width : rect.width;
        rect.height = isHeightPercentage() ? (_absoluteBounds.height / rect.height) * rect.height : rect.height;
        return Vector2(rect.width, rect.height);
    }

    //----------------------------------------------------------------------------
    Theme::ThemeImage* JoystickControl::getNonEmptyImage(std::string_view id, Control::State state) noexcept {
        Theme::ThemeImage* image = getImage(id, state);
        return image->getId() == id ? image : nullptr;
    }

    //----------------------------------------------------------------------------
    void JoystickControl::updateAbsoluteSizes() noexcept {
        const Control::State state = getState();

        Theme::ThemeImage* innerImage = getNonEmptyImage("inner", state);
        const bool innerRegionDefined = _innerRegionCoord || innerImage;

        if (innerRegionDefined) {
            if (!_innerSizePixels) {
                _innerSizePixels.emplace();
            }

            *_innerSizePixels = _innerRegionCoord ? getPixelSize(*_innerRegionCoord, _innerRegionCoordBoundsBits)
                                                  : getPixelSize(innerImage);
            _screenRegionPixels.width = _innerSizePixels->x;
            _screenRegionPixels.height = _innerSizePixels->y;
        }

        Theme::ThemeImage* outerImage = getNonEmptyImage("outer", state);
        const bool outerRegionDefined = _outerRegionCoord || outerImage;

        if (outerRegionDefined) {
            if (!_outerSizePixels) {
                _outerSizePixels.emplace();
            }

            *_outerSizePixels = _outerRegionCoord ? getPixelSize(*_outerRegionCoord, _outerRegionCoordBoundsBits)
                                                  : getPixelSize(outerImage);
            _screenRegionPixels.width =
                _outerSizePixels->x > _screenRegionPixels.width ? _outerSizePixels->x : _screenRegionPixels.width;
            _screenRegionPixels.height =
                _outerSizePixels->y > _screenRegionPixels.height ? _outerSizePixels->y : _screenRegionPixels.height;
        }

        _radiusPixels =
            std::max(1.0f, _boundsBits & _kBoundsRadiusPercentageBit
                               ? std::min(_screenRegionPixels.width, _screenRegionPixels.height) * _radiusCoord
                               : _radiusCoord);

        if (!innerRegionDefined && !outerRegionDefined) {
            _screenRegionPixels.width = _radiusPixels * 2.0f;
            _screenRegionPixels.height = _screenRegionPixels.width;
        }
    }

    //----------------------------------------------------------------------------
    bool JoystickControl::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        switch (evt) {
            case Touch::TOUCH_PRESS: {
                if (_contactIndex == _kInvalidContactIndex) {
                    float dx = 0.0f;
                    float dy = 0.0f;

                    _contactIndex = (int)contactIndex;

                    // Get the displacement of the touch from the centre.
                    if (!_relative) {
                        dx = x - _screenRegionPixels.width * 0.5f;
                        dy = _screenRegionPixels.height * 0.5f - y;
                    } else {
                        _screenRegionPixels.x = x + _bounds.x - _screenRegionPixels.width * 0.5f;
                        _screenRegionPixels.y = y + _bounds.y - _screenRegionPixels.height * 0.5f;
                    }

                    _displacement.set(dx, dy);

                    // If the displacement is greater than the radius, then cap the displacement to the
                    // radius.

                    Vector2 value;
                    if ((fabs(_displacement.x) > _radiusPixels) || (fabs(_displacement.y) > _radiusPixels)) {
                        _displacement.normalize();
                        value.set(_displacement);
                        _displacement.scale(_radiusPixels);
                    } else {
                        value.set(_displacement);
                        assert(_radiusPixels);
                        value.scale(1.0f / _radiusPixels);
                    }

                    // Check if the value has changed. Won't this always be the case?
                    if (_value != value) {
                        _value.set(value);
                        valueChanged();
                    }

                    return true;
                }
                break;
            }

            case Touch::TOUCH_MOVE: {
                if (_contactIndex == (int)contactIndex) {
                    float dx =
                        x - ((_relative) ? _screenRegionPixels.x - _bounds.x : 0.0f) - _screenRegionPixels.width * 0.5f;
                    float dy = -(y - ((_relative) ? _screenRegionPixels.y - _bounds.y : 0.0f) -
                                 _screenRegionPixels.height * 0.5f);

                    _displacement.set(dx, dy);

                    Vector2 value;
                    if ((fabs(_displacement.x) > _radiusPixels) || (fabs(_displacement.y) > _radiusPixels)) {
                        _displacement.normalize();
                        value.set(_displacement);
                        _displacement.scale(_radiusPixels);
                    } else {
                        value.set(_displacement);
                        assert(_radiusPixels);
                        value.scale(1.0f / _radiusPixels);
                    }

                    if (_value != value) {
                        _value.set(value);
                        valueChanged();
                    }

                    return true;
                }
                break;
            }

            case Touch::TOUCH_RELEASE: {
                if (_contactIndex == (int)contactIndex) {
                    _contactIndex = _kInvalidContactIndex;

                    // Reset displacement and direction vectors.
                    _displacement.set(0.0f, 0.0f);
                    Vector2 value(_displacement);
                    if (_value != value) {
                        _value.set(value);
                        valueChanged();
                    }

                    return true;
                }
                break;
            }
        }

        return Control::touchEvent(evt, x, y, contactIndex);
    }

    //----------------------------------------------------------------------------
    unsigned int JoystickControl::drawImages(Form* form, const Rectangle& clip) noexcept {
        const Control::State state = getState();

        unsigned int drawCalls = 0;

        // If the JoystickControl is not absolute, then only draw if it is active.
        if (((_outerSizePixels || _innerSizePixels) && !_relative) || (_relative && state == ACTIVE)) {
            if (!_relative) {
                _screenRegionPixels.x =
                    _viewportClipBounds.x + (_viewportClipBounds.width - _screenRegionPixels.width) / 2.0f;
                _screenRegionPixels.y =
                    _viewportClipBounds.y + (_viewportClipBounds.height - _screenRegionPixels.height) / 2.0f;
            }

            SpriteBatch* batch = _style->getTheme()->getSpriteBatch();
            startBatch(form, batch);

            // Draw the outer image.
            if (_outerSizePixels) {
                Theme::ThemeImage* outer = getImage("outer", state);
                const Theme::UVs& uvs = outer->getUVs();
                const Vector4& color = outer->getColor();

                Vector2 position(_screenRegionPixels.x, _screenRegionPixels.y);

                if (_outerRegionCoord) {
                    position.x += (_screenRegionPixels.width / 2) - (_outerSizePixels->x / 2);
                    position.y += (_screenRegionPixels.height / 2) - (_outerSizePixels->y / 2);
                }

                if (_relative)
                    batch->draw(position.x, position.y, _outerSizePixels->x, _outerSizePixels->y, uvs.u1, uvs.v1,
                                uvs.u2, uvs.v2, color);
                else
                    batch->draw(position.x, position.y, _outerSizePixels->x, _outerSizePixels->y, uvs.u1, uvs.v1,
                                uvs.u2, uvs.v2, color, _viewportClipBounds);
                ++drawCalls;
            }

            // Draw the inner image.
            if (_innerSizePixels) {
                Theme::ThemeImage* inner = getImage("inner", state);
                Vector2 position(_screenRegionPixels.x, _screenRegionPixels.y);

                // Adjust position to reflect displacement.
                position.x += _displacement.x;
                position.y += -_displacement.y;

                if (_innerRegionCoord) {
                    position.x += (_screenRegionPixels.width / 2) - (_innerSizePixels->x / 2);
                    position.y += (_screenRegionPixels.height / 2) - (_innerSizePixels->y / 2);
                }

                // Get the uvs and color and draw.
                const Theme::UVs& uvs = inner->getUVs();
                const Vector4& color = inner->getColor();
                if (_relative)
                    batch->draw(position.x, position.y, _innerSizePixels->x, _innerSizePixels->y, uvs.u1, uvs.v1,
                                uvs.u2, uvs.v2, color);
                else
                    batch->draw(position.x, position.y, _innerSizePixels->x, _innerSizePixels->y, uvs.u1, uvs.v1,
                                uvs.u2, uvs.v2, color, _viewportClipBounds);
                ++drawCalls;
            }

            finishBatch(form, batch);
        }

        return drawCalls;
    }

    //----------------------------------------------------------------------------
    void JoystickControl::valueChanged() noexcept {
        // Game code may release this control, say by closing its form: keep it until this returns.
        auto self = shared_from_this();
        notify(Control::Event::ValueChanged);
        onValueChanged.emit(this);
    }

}  // namespace OnePlay::UI

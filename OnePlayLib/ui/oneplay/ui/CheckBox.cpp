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
#include <oneplay/ui/CheckBox.h>

namespace {
    LOG_DECLARE_MODULE(CheckBox);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    CheckBoxPtr CheckBox::create(const std::string& id, Theme::Style* style) noexcept {
        auto cb = std::make_shared<CheckBox>();
        cb->_id = id;
        cb->initialize("CheckBox", style, nullptr);
        return cb;
    }

    //----------------------------------------------------------------------------
    ControlPtr CheckBox::create(Theme::Style* style, Properties* properties) noexcept {
        auto cb = std::make_shared<CheckBox>();
        cb->initialize("CheckBox", style, properties);
        return cb;
    }

    //----------------------------------------------------------------------------
    void CheckBox::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Button::initialize(typeName, style, properties);

        if (properties) {
            _checked = properties->getBool("checked");
        }
    }

    //----------------------------------------------------------------------------
    void CheckBox::setChecked(bool checked) noexcept {
        if (_checked != checked) {
            _checked = checked;
            setDirty(_kDirtyState);
            valueChanged();
        }
    }

    //----------------------------------------------------------------------------
    bool CheckBox::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        if (getState() == ACTIVE && evt == Keyboard::KEY_RELEASE && key == Keyboard::KEY_RETURN) {
            setChecked(!_checked);
        }

        return Button::keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    void CheckBox::controlEvent(Control::Event evt) noexcept {
        Button::controlEvent(evt);

        switch (evt) {
            case Control::Event::Click: setChecked(!_checked); break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void CheckBox::updateState(State state) noexcept {
        Label::updateState(state);

        _image = getImage(_checked ? "checked" : "unchecked", state);
    }

    //----------------------------------------------------------------------------
    void CheckBox::updateBounds() noexcept {
        Label::updateBounds();

        Vector2 size;
        if (_checked) {
            const Rectangle& selectedRegion = getImageRegion("checked", NORMAL);
            size.set(selectedRegion.width, selectedRegion.height);
        } else {
            const Rectangle& unselectedRegion = getImageRegion("unchecked", NORMAL);
            size.set(unselectedRegion.width, unselectedRegion.height);
        }

        if (Core::hasFlag(_autoSize, AUTO_SIZE_HEIGHT)) {
            // Text-only width was already measured in Label::update - append image
            const Theme::Border& border = getBorder(NORMAL);
            const Theme::Border& padding = getPadding();
            setHeightInternal(
                std::max(_bounds.height, size.y + border.top + border.bottom + padding.top + padding.bottom));
        }

        if (Core::hasFlag(_autoSize, AUTO_SIZE_WIDTH)) {
            // Text-only width was already measured in Label::update - append image
            setWidthInternal(_bounds.height + 5 + _bounds.width);
        }
    }

    //----------------------------------------------------------------------------
    void CheckBox::updateAbsoluteBounds(const Vector2& offset) noexcept {
        Label::updateAbsoluteBounds(offset);

        _textBounds.x += _bounds.height + 5;
    }

    //----------------------------------------------------------------------------
    unsigned int CheckBox::drawImages(Form* form, const Rectangle& clip) noexcept {
        if (!_image)
            return 0;

        // Left, v-center.
        // TODO: Set an alignment for icons.

        const Theme::UVs& uvs = _image->getUVs();
        Vector4 color = _image->getColor();
        color.w *= _opacity;

        Vector2 pos(_viewportBounds.x, _viewportBounds.y);

        SpriteBatch* batch = _style->getTheme()->getSpriteBatch();
        startBatch(form, batch);
        batch->draw(pos.x, pos.y, _viewportBounds.height, _viewportBounds.height, uvs.u1, uvs.v1, uvs.u2, uvs.v2, color,
                    _viewportClipBounds);
        finishBatch(form, batch);

        return 1;
    }

    //----------------------------------------------------------------------------
    void CheckBox::valueChanged() noexcept {
        // Game code may release this control, say by closing its form: keep it until this returns.
        auto self = shared_from_this();
        notify(Control::Event::ValueChanged);
        onValueChanged.emit(this);
    }

}  // namespace OnePlay::UI

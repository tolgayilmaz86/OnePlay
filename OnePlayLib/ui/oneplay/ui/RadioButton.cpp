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
#include <oneplay/ui/RadioButton.h>

namespace {
    LOG_DECLARE_MODULE(RadioButton);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {
    static std::vector<RadioButton*> g_radioButtons;

    //----------------------------------------------------------------------------
    RadioButton::~RadioButton() {
        // Remove this RadioButton from the global list.
        std::vector<RadioButton*>::iterator it = std::find(g_radioButtons.begin(), g_radioButtons.end(), this);
        if (it != g_radioButtons.end()) {
            g_radioButtons.erase(it);
        }
    }

    //----------------------------------------------------------------------------
    RadioButtonPtr RadioButton::create(const std::string& id, Theme::Style* style) noexcept {
        auto rb = std::make_shared<RadioButton>();
        g_radioButtons.push_back(rb.get());
        rb->_id = id;
        rb->initialize("RadioButton", style, nullptr);

        return rb;
    }

    //----------------------------------------------------------------------------
    ControlPtr RadioButton::create(Theme::Style* style, Properties* properties) noexcept {
        auto rb = std::make_shared<RadioButton>();
        g_radioButtons.push_back(rb.get());
        rb->initialize("RadioButton", style, properties);

        return rb;
    }

    //----------------------------------------------------------------------------
    void RadioButton::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Button::initialize(typeName, style, properties);

        if (properties) {
            if (properties->getBool("selected")) {
                RadioButton::clearSelected(_groupId);
                _selected = true;
            }

            _groupId = properties->getString("group");
        }
    }

    //----------------------------------------------------------------------------
    void RadioButton::setSelected(bool selected) noexcept {
        if (selected)
            RadioButton::clearSelected(_groupId);

        if (selected != _selected) {
            _selected = selected;
            setDirty(_kDirtyState);
            valueChanged();
        }
    }

    //----------------------------------------------------------------------------
    void RadioButton::clearSelected(const std::string& groupId) noexcept {
        for (auto radioButton : g_radioButtons) {
            if (radioButton && radioButton->_groupId == groupId) {
                radioButton->setSelected(false);
            }
        }
    }

    //----------------------------------------------------------------------------
    bool RadioButton::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        if (getState() == ACTIVE && evt == Keyboard::KEY_RELEASE && key == Keyboard::KEY_RETURN && !_selected)
            setSelected(true);

        return Button::keyEvent(evt, key);
    }

    //----------------------------------------------------------------------------
    void RadioButton::controlEvent(Control::Event evt) noexcept {
        Button::controlEvent(evt);

        switch (evt) {
            case Control::Event::Click:
                if (!_selected)
                    setSelected(true);
                break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void RadioButton::updateState(State state) noexcept {
        Label::updateState(state);

        _image = getImage(_selected ? "selected" : "unselected", state);
    }

    //----------------------------------------------------------------------------
    void RadioButton::updateBounds() noexcept {
        Label::updateBounds();

        Vector2 size;
        if (_selected) {
            const Rectangle& selectedRegion = getImageRegion("selected", NORMAL);
            size.set(selectedRegion.width, selectedRegion.height);
        } else {
            const Rectangle& unselectedRegion = getImageRegion("unselected", NORMAL);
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
    void RadioButton::updateAbsoluteBounds(const Vector2& offset) noexcept {
        Label::updateAbsoluteBounds(offset);

        _textBounds.x += _bounds.height + 5;
    }

    //----------------------------------------------------------------------------
    unsigned int RadioButton::drawImages(Form* form, const Rectangle& clip) noexcept {
        if (!_image)
            return 0;

        // Left, v-center.
        // TODO: Set an alignment for radio button images.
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
    void RadioButton::valueChanged() noexcept {
        // Game code may release this control, say by closing its form: keep it until this returns.
        auto self = shared_from_this();
        notify(Control::Event::ValueChanged);
        onValueChanged.emit(this);
    }

}  // namespace OnePlay::UI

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
#include <oneplay/input/Gamepad.h>
#include <oneplay/ui/Button.h>

namespace {
    LOG_DECLARE_MODULE(Button);
}

using namespace OnePlay::Input;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    ButtonPtr Button::create(const std::string& id, Theme::Style* style) noexcept {
        auto button = std::make_shared<Button>();
        button->_id = id;
        button->initialize("Button", style, nullptr);
        return button;
    }

    //----------------------------------------------------------------------------
    ControlPtr Button::create(Theme::Style* style, Properties* properties) noexcept {
        auto button = std::make_shared<Button>();
        button->initialize("Button", style, properties);
        return button;
    }

    //----------------------------------------------------------------------------
    void Button::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Label::initialize(typeName, style, properties);

        if (properties) {
            // Different types of data bindings can be named differently in a button namespace.
            // Gamepad button mappings have the name "mapping" and correspond to Gamepad::ButtonMapping enums.
            const std::string mapping(properties->getString("mapping"));
            if (!mapping.empty()) {
                if (const auto buttonMapping = Gamepad::getButtonMappingFromString(mapping))
                    _dataBinding = toUnderlying(*buttonMapping);
                else
                    Log::Warning("Unknown gamepad button mapping '{}'.", mapping);
            }
        }
    }

}  // namespace OnePlay::UI

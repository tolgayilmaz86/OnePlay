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
#include <oneplay/ui/Button.h>
#include <oneplay/ui/CheckBox.h>
#include <oneplay/ui/Container.h>
#include <oneplay/ui/ControlFactory.h>
#include <oneplay/ui/ImageControl.h>
#include <oneplay/ui/JoystickControl.h>
#include <oneplay/ui/Label.h>
#include <oneplay/ui/RadioButton.h>
#include <oneplay/ui/Slider.h>
#include <oneplay/ui/TextBox.h>

using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    ControlFactory::ControlFactory() noexcept {
        registerStandardControls();
    }

    //----------------------------------------------------------------------------
    void ControlFactory::finalize() noexcept {
        // Forget the custom controls, so a game started again begins with the standard ones only.
        ControlFactory* factory = getInstance();
        factory->_registeredControls.clear();
        factory->registerStandardControls();
    }

    //----------------------------------------------------------------------------
    ControlFactory* ControlFactory::getInstance() noexcept {
        static ControlFactory factory;
        return &factory;
    }

    //----------------------------------------------------------------------------
    bool ControlFactory::registerCustomControl(const std::string& typeName, ControlActivator activator) noexcept {
        std::string upper(typeName);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);

        if (_registeredControls.find(upper) != _registeredControls.end())
            return false;

        _registeredControls[upper] = activator;
        return true;
    }

    //----------------------------------------------------------------------------
    void ControlFactory::unregisterCustomControl(const std::string& typeName) noexcept {
        std::string upper(typeName);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);

        std::map<std::string, ControlActivator>::iterator it;
        if ((it = _registeredControls.find(upper)) != _registeredControls.end()) {
            _registeredControls.erase(it);
        }
    }

    //----------------------------------------------------------------------------
    ControlPtr ControlFactory::createControl(const std::string& typeName, Theme::Style* style,
                                             Properties* properties) noexcept {
        std::string upper(typeName);
        std::transform(upper.begin(), upper.end(), upper.begin(), (int (*)(int))toupper);

        std::map<std::string, ControlActivator>::iterator it = _registeredControls.find(upper);
        if (it == _registeredControls.end())
            return nullptr;

        return (*it->second)(style, properties);
    }

    //----------------------------------------------------------------------------
    void ControlFactory::registerStandardControls() noexcept {
        std::ignore = registerCustomControl("LABEL", &Label::create);
        std::ignore = registerCustomControl("BUTTON", &Button::create);
        std::ignore = registerCustomControl("CHECKBOX", &CheckBox::create);
        std::ignore = registerCustomControl("RADIOBUTTON", &RadioButton::create);
        std::ignore = registerCustomControl("CONTAINER", &Container::create);
        std::ignore = registerCustomControl("SLIDER", &Slider::create);
        std::ignore = registerCustomControl("TEXTBOX", &TextBox::create);
        std::ignore = registerCustomControl("JOYSTICK", &JoystickControl::create);  // convenience alias
        std::ignore = registerCustomControl("JOYSTICKCONTROL", &JoystickControl::create);
        std::ignore = registerCustomControl("IMAGE", &ImageControl::create);  // convenience alias
        std::ignore = registerCustomControl("IMAGECONTROL", &ImageControl::create);
    }

}  // namespace OnePlay::UI

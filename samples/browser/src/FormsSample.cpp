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
#include "FormsSample.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Forms", FormsSample, 8);
#endif

namespace {
    LOG_DECLARE_MODULE(FormsSample);
}

// Input bit-flags
static constexpr int kKeyBack = 1;

const static unsigned int kFormsCount = 5;

//----------------------------------------------------------------------------
FormsSample::FormsSample() {
    const std::string formFiles[] = {
        "res/common/forms/formBasicControls.form.yaml", "res/common/forms/formScrolling.form.yaml",
        "res/common/forms/formFlowLayout.form.yaml",    "res/common/forms/formVerticalLayout.form.yaml",
        "res/common/forms/formZOrder.form.yaml",
    };

    _formFiles.assign(formFiles, formFiles + kFormsCount);
}

//----------------------------------------------------------------------------
void
FormsSample::finalize() {
    _scene.reset();
    _formNode.reset();
    _formNodeParent.reset();
    _formSelect.reset();
    _forms.clear();
}

//----------------------------------------------------------------------------
// A debugging aid: prints a properties tree. Nothing calls it by default.
[[maybe_unused]] static void
printProperties(Properties* properties, unsigned int tabCount) {
    // Print the name and ID of the current namespace.
    const auto& spacename = properties->getNamespace();
    const auto& id = properties->getId();
    std::string tabs;
    for (size_t i = 0; i < tabCount; i++) {
        tabs.append("\t");
    }
    Log::Warning("\n{}{} {}\n{}{{", tabs, spacename, id, tabs);

    // Print all properties in this namespace.
    std::string value;
    while (auto property = properties->getNextProperty()) {
        value = properties->getString(property->name);
        Log::Warning("{}\t{} = {}", tabs, property->name, value);
    }

    // Print the properties of every namespace within this one.
    Properties* space = properties->getNextNamespace();
    while (space != nullptr) {
        printProperties(space, tabCount + 1);
        space = properties->getNextNamespace();
    }

    Log::Warning("{}}}", tabs);
}

//----------------------------------------------------------------------------
void
FormsSample::initialize() {
    setMultiTouch(true);
    setVsync(false);

    _formSelect = required(Form::create("res/common/forms/formSelect.form.yaml"), "its form");
    _formSelect->setFocus();

    RadioButton* form0Button = _formSelect->getControl<RadioButton>("form0");
    _connections.push_back(listen<Control::Event::Click>(*form0Button, *this));

    RadioButton* form1Button = _formSelect->getControl<RadioButton>("form1");
    _connections.push_back(listen<Control::Event::Click>(*form1Button, *this));

    RadioButton* form2Button = _formSelect->getControl<RadioButton>("form2");
    _connections.push_back(listen<Control::Event::Click>(*form2Button, *this));

    RadioButton* form3Button = _formSelect->getControl<RadioButton>("form3");
    _connections.push_back(listen<Control::Event::Click>(*form3Button, *this));

    RadioButton* form4Button = _formSelect->getControl<RadioButton>("form4");
    _connections.push_back(listen<Control::Event::Click>(*form4Button, *this));

    RadioButton* form5Button = _formSelect->getControl<RadioButton>("form5");
    _connections.push_back(listen<Control::Event::Click>(*form5Button, *this));

    for (size_t i = 0; i < _formFiles.size(); i++) {
        FormPtr form = required(Form::create(_formFiles[i]), "its form");
        form->setEnabled(false);
        _forms.push_back(form);
    }
    _formIndex = 0;

    // Create a form programmatically.
    createSampleForm();

    Button* button = _forms[0]->getControl<Button>("testButton");
    button->setFocus();

    // Create a scene with a camera node.
    auto camera = Camera::createPerspective(45_deg, (float)getWidth() / (float)getHeight(), 0.25f, 100.0f);
    _scene = Scene::create();
    NodePtr cameraNode = _scene->addNode("Camera");
    cameraNode->setCamera(camera);
    _scene->setActiveCamera(camera);
    _formNodeParent = _scene->addNode("FormParent");
    _formNode = Node::create("Form");
    _formNodeParent->addChild(_formNode);

    formChanged();

    _gamepad = getGamepad(0);
    // This is needed because the virtual gamepad is shared between all samples.
    // SamplesGame always ensures the virtual gamepad is disabled when a sample is exited.
    if (_gamepad && _gamepad->isVirtual())
        VirtualGamepad::getForm(_gamepad)->setEnabled(true);
}

//----------------------------------------------------------------------------
void
FormsSample::formChanged() {
    if (_activeForm)
        _activeForm->setEnabled(false);
    _activeForm = _forms[_formIndex].get();
    _activeForm->setEnabled(true);
    _activeForm->setFocus();

    // Add the form to a node to allow it to be placed in 3D space.
    const Rectangle& bounds = _activeForm->getBounds();
    float scale;
    bounds.width >= bounds.height ? (scale = 1.0f / bounds.width) : (scale = 1.0f / bounds.height);

    _formNode->setScale(scale, scale, 1.0f);
    _formNodeParent->setTranslation(0, 0, -1.5f);
    _formNode->setTranslation(-0.5f, -0.5f, 0);
    // Use shared_ptr overload to properly track ownership and avoid double-free
    _formNode->setDrawable(_forms[_formIndex]);
}

//----------------------------------------------------------------------------
void
FormsSample::createSampleForm() {
    FormPtr form = Form::create("testForm", nullptr);
    form->setSize(600, 600);

    auto label = Label::create("testLabel");
    label->setPosition(50, 50);
    label->setSize(200, 50);
    label->setText("Label:");
    form->addControl(label);

    auto button = Button::create("opacityButton");
    button->setPosition(45, 100);
    button->setSize(200, 100);
    button->setText("This is a button.  Click to change its opacity.");
    _connections.push_back(listen<Control::Event::Click>(*button, *this));
    form->addControl(button);

    form->setEnabled(false);
    _forms.push_back(form);
}

//----------------------------------------------------------------------------
void
FormsSample::update(float elapsedTime) {
    float speedFactor = 0.001f * elapsedTime;

    _gamepad->getJoystickValues(0, &_joysticks[0]);
    _gamepad->getJoystickValues(1, &_joysticks[1]);

    // We'll use a physical gamepad's MENU1 button as the "back" button.
    // Toggle focus between the active form, the selection form and no focus.
    if (_gamepad->isButtonDown(Gamepad::BUTTON_MENU1)) {
        if (!(_keyFlags & kKeyBack)) {
            _keyFlags |= kKeyBack;
            if (Form::getFocusControl()) {
                if (Form::getFocusControl() == _activeForm || Form::getFocusControl()->isChild(_activeForm))
                    _formSelect->setFocus();
                else
                    Form::clearFocus();
            } else {
                if (!(_activeForm && _activeForm->setFocus()))
                    _formSelect->setFocus();
            }
        }
    } else {
        _keyFlags &= ~kKeyBack;
    }

    // If no controls are in focus, then we poll the gamepad for movement input.
    if (Form::getFocusControl() == nullptr) {
        // TODO: form not moving with joysticks
        if (!_joysticks[0].isZero()) {
            _formNodeParent->translate(0.5f * speedFactor * _joysticks[0].x, 0.5f * speedFactor * _joysticks[0].y, 0);
        }

        if (!_joysticks[1].isZero()) {
            Matrix m;
            _formNodeParent->getWorldMatrix().transpose(&m);
            Vector3 yaw = m.getUpVector();
            _formNodeParent->rotate(yaw, Radians(speedFactor * _joysticks[1].x * 2.0f));
            _formNodeParent->rotateX(Radians(-speedFactor * _joysticks[1].y * 2.0f));
        }
    }

    if (_gamepad->isButtonDown(Gamepad::BUTTON_A))
        _formNodeParent->setTranslation(0, 0, -1.5f);

    if (_gamepad->isButtonDown(Gamepad::BUTTON_B))
        _formNodeParent->setRotation(0, 0, 0, 1);
}

//----------------------------------------------------------------------------
void
FormsSample::render(float elapsedTime) {
    // Clear the screen.
    clear(CLEAR_COLOR_DEPTH, Vector4(0, 0, 0, 1), 1.0f, 0);

    // Draw the forms.
    if (_formSelect)
        _formSelect->draw();

    if (_activeForm)
        _activeForm->draw();

    _gamepad->draw();
}

//----------------------------------------------------------------------------
void
FormsSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    if (_formNode) {
        switch (evt) {
            case Touch::TOUCH_PRESS: {
                _touched = true;
                _touchX = x;
            } break;
            case Touch::TOUCH_RELEASE: {
                _touched = false;
                _touchX = 0;
            } break;
            case Touch::TOUCH_MOVE: {
                int deltaX = x - _touchX;
                _touchX = x;
                // Yaw in world frame
                Matrix m;
                _formNodeParent->getWorldMatrix().transpose(&m);
                Vector3 yaw = m.getUpVector();
                _formNodeParent->rotate(yaw, Degrees(deltaX * 0.5f));
            } break;
            default: break;
        };
    }
}

//----------------------------------------------------------------------------
void
FormsSample::controlEvent(Control* control, Control::Event evt) noexcept {
    if (evt == Control::Event::Click) {
        if (control->getId() == "form0") {
            _formIndex = 0;
            formChanged();
        } else if (control->getId() == "form1") {
            _formIndex = 1;
            formChanged();
        } else if (control->getId() == "form2") {
            _formIndex = 2;
            formChanged();
        } else if (control->getId() == "form3") {
            _formIndex = 3;
            formChanged();
        } else if (control->getId() == "form4") {
            _formIndex = 4;
            formChanged();
        } else if (control->getId() == "form5") {
            _formIndex = 5;
            formChanged();
        } else if (control->getId() == "opacityButton") {
            float from[] = {1.0f};
            float to[] = {0.5f};
            control->createAnimationFromTo("opacityButton", Form::kAnimateOpacity, from, to, Curve::LINEAR, 1000)
                ->getClip()
                ->play();
        }
    }
}

//----------------------------------------------------------------------------
void
FormsSample::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) {
    switch (evt) {
        case Gamepad::CONNECTED_EVENT:
        case Gamepad::DISCONNECTED_EVENT:
            _gamepad = getGamepad(0);
            // This is needed because the virtual gamepad is shared between all samples.
            // SamplesGame always ensures the virtual gamepad is disabled when a sample is exited.
            if (_gamepad && _gamepad->isVirtual())
                VirtualGamepad::getForm(_gamepad)->setEnabled(true);
            break;
    }
}

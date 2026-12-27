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
#include "AudioSample.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Media", "Audio Player", AudioSample, 2);
#endif

//----------------------------------------------------------------------------
AudioSample::AudioSample()
    : _formBackground(nullptr)
    , _formEngine(nullptr)
    , _formBraking(nullptr)
    , _audioBackground(nullptr)
    , _audioEngine(nullptr)
    , _audioBraking(nullptr) {}

//----------------------------------------------------------------------------
void
AudioSample::initialize() {
    _formBackground = required(Form::create("res/common/audio/background.form.yaml"), "its form");

    const char* buttons[] = {"playButton", "pauseButton", "resumeButton", "rewindButton", "stopButton"};
    for (size_t i = 0; i < sizeof(buttons) / sizeof(uintptr_t); i++) {
        Button* button = _formBackground->getControl<Button>(buttons[i]);
        _connections.push_back(listen<Control::Event::Release>(*button, *this));
    }

    // Create the audio source here, and feed the values into the UI controls.
    _audioBackground =
        required(AudioSource::create("res/common/audio/sample.audio.yaml#backgroundTrack"), "its background track");
    _audioBackground->play();

    CheckBox* checkBox = _formBackground->getControl<CheckBox>("loopCheckBox");
    checkBox->setChecked(_audioBackground->isLooped());
    _connections.push_back(listen<Control::Event::ValueChanged>(*checkBox, *this));

    Slider* slider = _formBackground->getControl<Slider>("gainSlider");
    _audioBackground->setGain(slider->getValue());
    _connections.push_back(listen<Control::Event::ValueChanged>(*slider, *this));

    slider = _formBackground->getControl<Slider>("pitchSlider");
    slider->setValue(_audioBackground->getPitch());
    _connections.push_back(listen<Control::Event::ValueChanged>(*slider, *this));

    _formBraking = required(Form::create("res/common/audio/braking.form.yaml"), "its form");

    Button* button = _formBraking->getControl<Button>("playBrakingButton");
    _connections.push_back(listen<Control::Event::Release>(*button, *this));

    button = _formBraking->getControl<Button>("stopBrakingButton");
    _connections.push_back(listen<Control::Event::Release>(*button, *this));

    _formEngine = required(Form::create("res/common/audio/engine.form.yaml"), "its form");

    button = _formEngine->getControl<Button>("playEngineButton");
    _connections.push_back(listen<Control::Event::Release>(*button, *this));

    button = _formEngine->getControl<Button>("stopEngineButton");
    _connections.push_back(listen<Control::Event::Release>(*button, *this));

    _audioEngine = required(AudioSource::create("res/common/audio/sample.audio.yaml#engine"), "its engine sound");

    checkBox = _formEngine->getControl<CheckBox>("loopEngineCheckBox");
    checkBox->setChecked(_audioEngine->isLooped());
    _connections.push_back(listen<Control::Event::ValueChanged>(*checkBox, *this));

    slider = _formEngine->getControl<Slider>("gainEngineSlider");
    slider->setValue(_audioEngine->getGain());
    _connections.push_back(listen<Control::Event::ValueChanged>(*slider, *this));

    slider = _formEngine->getControl<Slider>("pitchEngineSlider");
    slider->setValue(_audioEngine->getPitch());
    _connections.push_back(listen<Control::Event::ValueChanged>(*slider, *this));

    _audioBraking = required(AudioSource::create("res/common/audio/sample.audio.yaml#braking"), "its braking sound");

    checkBox = _formBraking->getControl<CheckBox>("loopBrakingCheckBox");
    checkBox->setChecked(_audioBraking->isLooped());
    _connections.push_back(listen<Control::Event::ValueChanged>(*checkBox, *this));

    slider = _formBraking->getControl<Slider>("gainBrakingSlider");
    slider->setValue(_audioBraking->getGain());
    _connections.push_back(listen<Control::Event::ValueChanged>(*slider, *this));

    slider = _formBraking->getControl<Slider>("pitchBrakingSlider");
    slider->setValue(_audioBraking->getPitch());
    _connections.push_back(listen<Control::Event::ValueChanged>(*slider, *this));
}

//----------------------------------------------------------------------------
void
AudioSample::finalize() {
    _audioBraking.reset();
    _audioEngine.reset();
    _audioBackground.reset();
}

//----------------------------------------------------------------------------
void
AudioSample::update(float elapsedTime) {
    if (_formBackground)
        _formBackground->update(elapsedTime);
    if (_formEngine)
        _formEngine->update(elapsedTime);
    if (_formBraking)
        _formBraking->update(elapsedTime);
}

//----------------------------------------------------------------------------
void
AudioSample::render(float elapsedTime) {
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);

    // Draw all the forms
    _formBackground->draw();
    _formEngine->draw();
    _formBraking->draw();
}

//----------------------------------------------------------------------------
void
AudioSample::controlEvent(Control* control, Control::Event eventType) noexcept {
    switch (eventType) {
        case Control::Event::Release: {
            std::string controlId = control->getId();
            if (controlId == "playButton") {
                _audioBackground->play();
            } else if (controlId == "pauseButton") {
                _audioBackground->pause();
            } else if (controlId == "resumeButton") {
                _audioBackground->resume();
            } else if (controlId == "rewindButton") {
                _audioBackground->rewind();
            } else if (controlId == "stopButton") {
                _audioBackground->stop();
            } else if (controlId == "playEngineButton") {
                _audioEngine->play();
            } else if (controlId == "stopEngineButton") {
                _audioEngine->stop();
            } else if (controlId == "playBrakingButton") {
                _audioBraking->play();
            } else if (controlId == "stopBrakingButton") {
                _audioBraking->stop();
            }
        } break;
        case Control::Event::ValueChanged: {
            std::string controlId = control->getId();
            if (controlId == "loopCheckBox") {
                CheckBox* loopCheckBox = checkedCast<CheckBox>(control);
                _audioBackground->setLooped(loopCheckBox->isChecked());
            } else if (controlId == "gainSlider") {
                Slider* gainSlider = checkedCast<Slider>(control);
                _audioBackground->setGain(float(gainSlider->getValue()));
            } else if (controlId == "pitchSlider") {
                Slider* pitchSlider = checkedCast<Slider>(control);
                float pitchValue = (float)pitchSlider->getValue();
                if (pitchValue != 0.0f) {
                    _audioBackground->setPitch(pitchValue);
                }
            } else if (controlId == "loopEngineCheckBox") {
                CheckBox* loopCheckBox = checkedCast<CheckBox>(control);
                _audioEngine->setLooped(loopCheckBox->isChecked());
            } else if (controlId == "gainEngineSlider") {
                Slider* gainSlider = checkedCast<Slider>(control);
                _audioEngine->setGain(float(gainSlider->getValue()));
            } else if (controlId == "pitchEngineSlider") {
                Slider* pitchSlider = checkedCast<Slider>(control);
                float pitchValue = (float)pitchSlider->getValue();
                if (pitchValue != 0.0f) {
                    _audioEngine->setPitch(pitchValue);
                }
            } else if (controlId == "loopBrakingCheckBox") {
                CheckBox* loopCheckBox = checkedCast<CheckBox>(control);
                _audioBraking->setLooped(loopCheckBox->isChecked());
            } else if (controlId == "gainBrakingSlider") {
                Slider* gainSlider = checkedCast<Slider>(control);
                _audioBraking->setGain(float(gainSlider->getValue()));
            } else if (controlId == "pitchBrakingSlider") {
                Slider* pitchSlider = checkedCast<Slider>(control);
                float pitchValue = (float)pitchSlider->getValue();
                if (pitchValue != 0.0f) {
                    _audioBraking->setPitch(pitchValue);
                }
            }
        } break;
        default: break;
    }
}

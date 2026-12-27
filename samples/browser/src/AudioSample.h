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
#pragma once

#include "SamplesGame.h"

class AudioSample : public Sample {
public:
    AudioSample();

    /** Handles the events of the controls it listens to. */
    void controlEvent(Control* control, Control::Event evt) noexcept;

protected:
    void initialize();

    void finalize();

    void update(float elapsedTime);

    void render(float elapsedTime);

private:
    FormPtr _formBackground;
    FormPtr _formEngine;
    FormPtr _formBraking;
    AudioSourcePtr _audioBackground;
    AudioSourcePtr _audioEngine;
    AudioSourcePtr _audioBraking;

    /** The connections to the controls' signals, which end with this object. */
    std::vector<ScopedConnection> _connections;
};

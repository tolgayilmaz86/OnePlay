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
#include "ParticlesSample.h"

#include <filesystem>

#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Particles", ParticlesSample, 9);
#endif

static constexpr auto kDefaultParticleEmitter = "res/common/particles/fire.particle.yaml";

static constexpr float kInputSensitivity = 0.05f;
static constexpr float kPanningSensitivity = 0.01f;
static constexpr float kRotateSensitivity = 0.25f;
const Vector4 BACKGROUND_COLOR = Vector4::zero();
static constexpr float kZoomDefault = 4.0f;

//----------------------------------------------------------------------------
void
ParticlesSample::addGrid(unsigned int lineCount) {
    float z = -1;

    // There needs to be an odd number of lines
    lineCount |= 1;
    const unsigned int pointCount = lineCount * 4;
    const unsigned int verticesSize = pointCount * (3 + 3);  // (3 (position(xyz) + 3 color(rgb))

    std::vector<float> vertices;
    vertices.resize(verticesSize);

    const float gridLength = (float)(lineCount / 2);
    float value = -gridLength;
    for (size_t i = 0; i < verticesSize; ++i) {
        // Default line color is dark grey
        Vector4 color(0.3f, 0.3f, 0.3f, 1.0f);

        // Every 10th line is brighter grey
        if (((int)value) % 10 == 0) {
            color.set(0.45f, 0.45f, 0.45f, 1.0f);
        }

        // The Z axis is blue
        if (value == 0.0f) {
            color.set(0.15f, 0.15f, 0.7f, 1.0f);
        }

        // Build the lines
        vertices[i] = value;
        vertices[++i] = -gridLength;
        vertices[++i] = z;
        vertices[++i] = color.x;
        vertices[++i] = color.y;
        vertices[++i] = color.z;

        vertices[++i] = value;
        vertices[++i] = gridLength;
        vertices[++i] = z;
        vertices[++i] = color.x;
        vertices[++i] = color.y;
        vertices[++i] = color.z;

        // The X axis is red
        if (value == 0.0f) {
            color.set(0.7f, 0.15f, 0.15f, 1.0f);
        }
        vertices[++i] = -gridLength;
        vertices[++i] = value;
        vertices[++i] = z;
        vertices[++i] = color.x;
        vertices[++i] = color.y;
        vertices[++i] = color.z;

        vertices[++i] = gridLength;
        vertices[++i] = value;
        vertices[++i] = z;
        vertices[++i] = color.x;
        vertices[++i] = color.y;
        vertices[++i] = color.z;

        value += 1.0f;
    }
    VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::POSITION, 3),
                                        VertexFormat::Element(VertexFormat::COLOR, 3)};

    auto mesh = Mesh::createMesh(VertexFormat(elements), pointCount, false);
    if (mesh == nullptr)
        return;

    mesh->setPrimitiveType(Mesh::LINES);
    mesh->setVertexData(vertices);

    ModelPtr model = Model::create(mesh);
    model->setMaterial("res/common/particles/grid.material.yaml");

    _scene->addNode("grid")->setDrawable(model);
}

//----------------------------------------------------------------------------
void
ParticlesSample::initialize() {
    // Display the gameplay splash screen
    setMultiTouch(true);

    // Set keyboard state.
    _wDown = _aDown = _sDown = _dDown = false;
    _touched = false;
    _prevX = _prevY = 0;

    // Create a scene with a camera node.
    // The camera node is a child of a node at the same location as the particle emitter.
    // The camera node is offset from its parent, looking straight at it.
    // That way, when we rotate the parent node, the camera stays aimed at the particle emitter.
    _scene = Scene::create();
    NodePtr cameraNode = _scene->addNode("Camera");
    _cameraParent = _scene->addNode("CameraParent");
    _cameraParent->addChild(cameraNode);
    auto camera = Camera::createPerspective(45_deg, (float)getWidth() / (float)getHeight(), 0.25f, 1000.0f);
    cameraNode->setCamera(camera);
    cameraNode->setTranslation(0.0f, 0.0f, kZoomDefault);
    _scene->setActiveCamera(camera);

    addGrid(61);

    // Create a font for drawing the framerate.
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    // Load the form for editing ParticleEmitters.
    _form = required(Form::create("res/common/particles/editor.form.yaml"), "its form");
    _form->setConsumeInputEvents(false);
    //_form->setState(Control::FOCUS);

    // Store pointers to UI controls we care about.
    _startRed = _form->getControl<Slider>("startRed");
    _startGreen = _form->getControl<Slider>("startGreen");
    _startBlue = _form->getControl<Slider>("startBlue");
    _startAlpha = _form->getControl<Slider>("startAlpha");
    _endRed = _form->getControl<Slider>("endRed");
    _endGreen = _form->getControl<Slider>("endGreen");
    _endBlue = _form->getControl<Slider>("endBlue");
    _endAlpha = _form->getControl<Slider>("endAlpha");
    _particleProperties = _form->getControl<Container>("particleProperties");
    _startMin = _form->getControl<Slider>("startMin");
    _startMax = _form->getControl<Slider>("startMax");
    _endMin = _form->getControl<Slider>("endMin");
    _endMax = _form->getControl<Slider>("endMax");
    _energyMin = _form->getControl<Slider>("energyMin");
    _energyMax = _form->getControl<Slider>("energyMax");
    _emissionRate = _form->getControl<Slider>("emissionRate");
    _started = _form->getControl<CheckBox>("started");
    _reset = _form->getControl<Button>("reset");
    _emit = _form->getControl<Button>("emit");
    _zoomIn = _form->getControl<Button>("zoomIn");
    _zoomOut = _form->getControl<Button>("zoomOut");
    _save = _form->getControl<Button>("save");
    _load = _form->getControl<Button>("load");
    _burstSize = _form->getControl<Slider>("burstSize");
    _posVarX = _form->getControl<Slider>("posVarX");
    _posVarY = _form->getControl<Slider>("posVarY");
    _posVarZ = _form->getControl<Slider>("posVarZ");
    _velX = _form->getControl<Slider>("velocityX");
    _velY = _form->getControl<Slider>("velocityY");
    _velZ = _form->getControl<Slider>("velocityZ");
    _velVarX = _form->getControl<Slider>("velocityVarX");
    _velVarY = _form->getControl<Slider>("velocityVarY");
    _velVarZ = _form->getControl<Slider>("velocityVarZ");
    _accelX = _form->getControl<Slider>("accelX");
    _accelY = _form->getControl<Slider>("accelY");
    _accelZ = _form->getControl<Slider>("accelZ");
    _accelVarX = _form->getControl<Slider>("accelVarX");
    _accelVarY = _form->getControl<Slider>("accelVarY");
    _accelVarZ = _form->getControl<Slider>("accelVarZ");
    _spinSpeedMin = _form->getControl<Slider>("spinSpeedMin");
    _spinSpeedMax = _form->getControl<Slider>("spinSpeedMax");
    _axisX = _form->getControl<Slider>("axisX");
    _axisY = _form->getControl<Slider>("axisY");
    _axisZ = _form->getControl<Slider>("axisZ");
    _axisVarX = _form->getControl<Slider>("axisVarX");
    _axisVarY = _form->getControl<Slider>("axisVarY");
    _axisVarZ = _form->getControl<Slider>("axisVarZ");
    _rotationSpeedMin = _form->getControl<Slider>("rotationSpeedMin");
    _rotationSpeedMax = _form->getControl<Slider>("rotationSpeedMax");

    // Listen for UI events.
    _connections.push_back(listen<Control::Event::ValueChanged>(*_startRed, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_startGreen, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_startBlue, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_startAlpha, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_endRed, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_endGreen, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_endBlue, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_endAlpha, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_startMin, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_startMax, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_endMin, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_endMax, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_energyMin, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_energyMax, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_emissionRate, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_started, *this));
    _connections.push_back(listen<Control::Event::Click>(*_reset, *this));
    _connections.push_back(listen<Control::Event::Click>(*_emit, *this));
    _connections.push_back(listen<Control::Event::Press>(*_zoomIn, *this));
    _connections.push_back(listen<Control::Event::Release>(*_zoomIn, *this));
    _connections.push_back(listen<Control::Event::Press>(*_zoomOut, *this));
    _connections.push_back(listen<Control::Event::Release>(*_zoomOut, *this));
    _connections.push_back(listen<Control::Event::Release>(*_save, *this));
    _connections.push_back(listen<Control::Event::Release>(*_load, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_burstSize, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<Slider>("posX"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<Slider>("posY"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<Slider>("posZ"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_posVarX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_posVarY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_posVarZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_velX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_velY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_velZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_velVarX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_velVarY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_velVarZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_accelX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_accelY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_accelZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_accelVarX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_accelVarY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_accelVarZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_spinSpeedMin, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_spinSpeedMax, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_axisX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_axisY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_axisZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_axisVarX, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_axisVarY, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_axisVarZ, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_rotationSpeedMin, *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_rotationSpeedMax, *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("sprite"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<RadioButton>("additive"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<RadioButton>("transparent"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<RadioButton>("multiply"), *this));
    _connections.push_back(listen<Control::Event::ValueChanged>(*_form->getControl<RadioButton>("opaque"), *this));
    _connections.push_back(listen<Control::Event::Click>(*_form->getControl("updateFrames"), *this));

    // Load preset emitters.
    loadEmitters();

    updateImageControl();
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(bool b) {
    return b ? "true" : "false";
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(int i) {
    char buf[1024];
    sprintf(buf, "%d", i);
    return buf;
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(unsigned int i) {
    char buf[1024];
    sprintf(buf, "%d", i);
    return buf;
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(const Vector3& v) {
    std::ostringstream s;
    s << v.x << ", " << v.y << ", " << v.z;
    return s.str();
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(const Vector4& v) {
    std::ostringstream s;
    s << v.x << ", " << v.y << ", " << v.z << ", " << v.w;
    return s.str();
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(const Quaternion& q) {
    std::ostringstream s;
    s << q.x << ", " << q.y << ", " << q.z << ", " << q.w;
    return s.str();
}

//----------------------------------------------------------------------------
std::string
ParticlesSample::toString(BlendMode blendMode) {
    switch (blendMode) {
        case BlendMode::NONE: return std::string("NONE");
        case BlendMode::ALPHA: return std::string("ALPHA");
        case BlendMode::ADDITIVE: return std::string("ADDITIVE");
        case BlendMode::MULTIPLIED: return std::string("MULTIPLIED");
        default: return std::string("ALPHA");
    }
}

//----------------------------------------------------------------------------
void
ParticlesSample::saveFile() {
    std::string filename;
    filename =
        FileSystem::displayFileDialog(FileSystem::SAVE, "Save Particle File", "Particle Files", "particle.yaml", "res");

    if (filename.length() == 0)
        return;

    ParticleEmitter* e = _particleEmitterNode->getDrawableAs<ParticleEmitter>();

    // The particle's id is the file name without its folder and without ".particle.yaml".
    constexpr std::string_view kParticleSuffix = ".particle.yaml";
    std::string dir = FileSystem::getDirectoryName(filename);
    std::string name = filename.substr(dir.length());
    if (name.ends_with(kParticleSuffix))
        name.resize(name.size() - kParticleSuffix.size());

    // Write the texture path relative to the folder the particle file is saved in, which is
    // where the loader looks for it. Writing only the texture's file name, as this did before,
    // broke loading whenever the particle was saved to a different folder than its texture.
    std::error_code error;
    const std::filesystem::path particleFolder =
        std::filesystem::absolute(std::filesystem::path(filename).parent_path(), error);
    const std::filesystem::path textureFile = std::filesystem::absolute(e->getTexture()->getPath(), error);
    std::string texturePath = std::filesystem::relative(textureFile, particleFolder, error).generic_string();
    if (error || texturePath.empty())
        texturePath = e->getTexture()->getPath();

    // Get camera rotation as axis-angle
    Vector3 cameraAxis;
    float cameraAngle = Degrees(_cameraParent->getRotation().toAxisAngle(&cameraAxis)).value();

    // Write a YAML file that Properties::create reads back, in the layout of fire.particle.yaml.
    std::ostringstream s;
    s << "particle:\n"
      << "  id: " << name << "\n"
      << "  sprite:\n"
      << "    path: " << texturePath << "\n"
      << "    width: " << e->getSpriteWidth() << "\n"
      << "    height: " << e->getSpriteHeight() << "\n"
      << "    blendMode: " << toString(e->getBlendMode()) << "\n"
      << "    animated: " << toString(e->isSpriteAnimated()) << "\n"
      << "    looped: " << toString(e->isSpriteLooped()) << "\n"
      << "    frameCount: " << e->getSpriteFrameCount() << "\n"
      << "    frameRandomOffset: " << e->getSpriteFrameRandomOffset() << "\n"
      << "    frameDuration: " << e->getSpriteFrameDuration() << "\n"
      << "  particleCountMax: " << e->getParticleCountMax() << "\n"
      << "  emissionRate: " << e->getEmissionRate() << "\n"
      << "  ellipsoid: " << toString(e->isEllipsoid()) << "\n"
      << "  orbitPosition: " << toString(e->getOrbitPosition()) << "\n"
      << "  orbitVelocity: " << toString(e->getOrbitVelocity()) << "\n"
      << "  orbitAcceleration: " << toString(e->getOrbitAcceleration()) << "\n"
      << "  sizeStartMin: " << e->getSizeStartMin() << "\n"
      << "  sizeStartMax: " << e->getSizeStartMax() << "\n"
      << "  sizeEndMin: " << e->getSizeEndMin() << "\n"
      << "  sizeEndMax: " << e->getSizeEndMax() << "\n"
      << "  energyMin: " << e->getEnergyMin() << "\n"
      << "  energyMax: " << e->getEnergyMax() << "\n"
      << "  colorStart: [" << toString(e->getColorStart()) << "]\n"
      << "  colorStartVar: [" << toString(e->getColorStartVariance()) << "]\n"
      << "  colorEnd: [" << toString(e->getColorEnd()) << "]\n"
      << "  colorEndVar: [" << toString(e->getColorEndVariance()) << "]\n"
      << "  position: [" << toString(e->getPosition()) << "]\n"
      << "  positionVar: [" << toString(e->getPositionVariance()) << "]\n"
      << "  velocity: [" << toString(e->getVelocity()) << "]\n"
      << "  velocityVar: [" << toString(e->getVelocityVariance()) << "]\n"
      << "  acceleration: [" << toString(e->getAcceleration()) << "]\n"
      << "  accelerationVar: [" << toString(e->getAccelerationVariance()) << "]\n"
      << "  rotationPerParticleSpeedMin: " << e->getRotationPerParticleSpeedMin() << "\n"
      << "  rotationPerParticleSpeedMax: " << e->getRotationPerParticleSpeedMax() << "\n"
      << "  editor:\n"
      << "    cameraTranslation: [" << toString(_cameraParent->getTranslation()) << "]\n"
      << "    cameraZoom: [" << toString(_scene->getActiveCamera()->getNode()->getTranslation()) << "]\n"
      << "    cameraRotation: [" << toString(cameraAxis) << ", " << cameraAngle << "]\n"
      << "    sizeMax: " << _startMax->getMax() << "\n"
      << "    energyMax: " << _energyMax->getMax() << "\n";

    std::string text = s.str();
    auto stream = FileSystem::open(filename, FileSystem::WRITE);
    std::ignore = stream->write(text.c_str(), 1, text.length());
    stream->close();
}

//----------------------------------------------------------------------------
void
ParticlesSample::controlEvent(Control* control, Control::Event evt) noexcept {
    std::string id = control->getId();

    // Handle UI events.
    ParticleEmitter* emitter = _particleEmitterNode->getDrawableAs<ParticleEmitter>();
    switch (evt) {
        case Control::Event::ValueChanged:
            if (control == _startRed) {
                Vector4 startColor = emitter->getColorStart();
                startColor.x = _startRed->getValue();
                emitter->setColor(startColor, emitter->getColorStartVariance(), emitter->getColorEnd(),
                                  emitter->getColorEndVariance());
            } else if (control == _startGreen) {
                Vector4 startColor = emitter->getColorStart();
                startColor.y = _startGreen->getValue();
                emitter->setColor(startColor, emitter->getColorStartVariance(), emitter->getColorEnd(),
                                  emitter->getColorEndVariance());
            } else if (control == _startBlue) {
                Vector4 startColor = emitter->getColorStart();
                startColor.z = _startBlue->getValue();
                emitter->setColor(startColor, emitter->getColorStartVariance(), emitter->getColorEnd(),
                                  emitter->getColorEndVariance());
            } else if (control == _startAlpha) {
                Vector4 startColor = emitter->getColorStart();
                startColor.w = _startAlpha->getValue();
                emitter->setColor(startColor, emitter->getColorStartVariance(), emitter->getColorEnd(),
                                  emitter->getColorEndVariance());
            } else if (control == _endRed) {
                Vector4 endColor = emitter->getColorEnd();
                endColor.x = _endRed->getValue();
                emitter->setColor(emitter->getColorStart(), emitter->getColorStartVariance(), endColor,
                                  emitter->getColorEndVariance());
            } else if (control == _endGreen) {
                Vector4 endColor = emitter->getColorEnd();
                endColor.y = _endGreen->getValue();
                emitter->setColor(emitter->getColorStart(), emitter->getColorStartVariance(), endColor,
                                  emitter->getColorEndVariance());
            } else if (control == _endBlue) {
                Vector4 endColor = emitter->getColorEnd();
                endColor.z = _endBlue->getValue();
                emitter->setColor(emitter->getColorStart(), emitter->getColorStartVariance(), endColor,
                                  emitter->getColorEndVariance());
            } else if (control == _endAlpha) {
                Vector4 endColor = emitter->getColorEnd();
                endColor.w = _endAlpha->getValue();
                emitter->setColor(emitter->getColorStart(), emitter->getColorStartVariance(), endColor,
                                  emitter->getColorEndVariance());
            } else if (control == _startMin) {
                emitter->setSize(_startMin->getValue(), emitter->getSizeStartMax(), emitter->getSizeEndMin(),
                                 emitter->getSizeEndMax());
            } else if (control == _startMax) {
                emitter->setSize(emitter->getSizeStartMin(), _startMax->getValue(), emitter->getSizeEndMin(),
                                 emitter->getSizeEndMax());
            } else if (control == _endMin) {
                emitter->setSize(emitter->getSizeStartMin(), emitter->getSizeStartMax(), _endMin->getValue(),
                                 emitter->getSizeEndMax());
            } else if (control == _endMax) {
                emitter->setSize(emitter->getSizeStartMin(), emitter->getSizeStartMax(), emitter->getSizeEndMin(),
                                 _endMax->getValue());
            } else if (control == _energyMin) {
                emitter->setEnergy(_energyMin->getValue(), emitter->getEnergyMax());
            } else if (control == _energyMax) {
                emitter->setEnergy(emitter->getEnergyMin(), _energyMax->getValue());
            } else if (control == _emissionRate) {
                emitter->setEmissionRate(_emissionRate->getValue());
            } else if (id == "posX") {
                Vector3 pos(emitter->getPosition());
                pos.x = checkedCast<Slider>(control)->getValue();
                emitter->setPosition(pos, emitter->getPositionVariance());
            } else if (id == "posY") {
                Vector3 pos(emitter->getPosition());
                pos.y = checkedCast<Slider>(control)->getValue();
                emitter->setPosition(pos, emitter->getPositionVariance());
            } else if (id == "posZ") {
                Vector3 pos(emitter->getPosition());
                pos.z = checkedCast<Slider>(control)->getValue();
                emitter->setPosition(pos, emitter->getPositionVariance());
            } else if (control == _posVarX) {
                Vector3 posVar = emitter->getPositionVariance();
                posVar.x = _posVarX->getValue();
                emitter->setPosition(emitter->getPosition(), posVar);
            } else if (control == _posVarY) {
                Vector3 posVar = emitter->getPositionVariance();
                posVar.y = _posVarY->getValue();
                emitter->setPosition(emitter->getPosition(), posVar);
            } else if (control == _posVarZ) {
                Vector3 posVar = emitter->getPositionVariance();
                posVar.z = _posVarZ->getValue();
                emitter->setPosition(emitter->getPosition(), posVar);
            } else if (control == _velX) {
                Vector3 vel = emitter->getVelocity();
                vel.x = _velX->getValue();
                emitter->setVelocity(vel, emitter->getVelocityVariance());
            } else if (control == _velY) {
                Vector3 vel = emitter->getVelocity();
                vel.y = _velY->getValue();
                emitter->setVelocity(vel, emitter->getVelocityVariance());
            } else if (control == _velZ) {
                Vector3 vel = emitter->getVelocity();
                vel.z = _velZ->getValue();
                emitter->setVelocity(vel, emitter->getVelocityVariance());
            } else if (control == _velVarX) {
                Vector3 velVar = emitter->getVelocityVariance();
                velVar.x = _velVarX->getValue();
                emitter->setVelocity(emitter->getVelocity(), velVar);
            } else if (control == _velVarY) {
                Vector3 velVar = emitter->getVelocityVariance();
                velVar.y = _velVarY->getValue();
                emitter->setVelocity(emitter->getVelocity(), velVar);
            } else if (control == _velVarZ) {
                Vector3 velVar = emitter->getVelocityVariance();
                velVar.z = _velVarZ->getValue();
                emitter->setVelocity(emitter->getVelocity(), velVar);
            } else if (control == _accelX) {
                Vector3 accel = emitter->getAcceleration();
                accel.x = _accelX->getValue();
                emitter->setAcceleration(accel, emitter->getAccelerationVariance());
            } else if (control == _accelY) {
                Vector3 accel = emitter->getAcceleration();
                accel.y = _accelY->getValue();
                emitter->setAcceleration(accel, emitter->getAccelerationVariance());
            } else if (control == _accelZ) {
                Vector3 accel = emitter->getAcceleration();
                accel.z = _accelZ->getValue();
                emitter->setAcceleration(accel, emitter->getAccelerationVariance());
            } else if (control == _accelVarX) {
                Vector3 accelVar = emitter->getAccelerationVariance();
                accelVar.x = _accelVarX->getValue();
                emitter->setAcceleration(emitter->getAcceleration(), accelVar);
            } else if (control == _accelVarY) {
                Vector3 accelVar = emitter->getAccelerationVariance();
                accelVar.y = _accelVarY->getValue();
                emitter->setAcceleration(emitter->getAcceleration(), accelVar);
            } else if (control == _accelVarZ) {
                Vector3 accelVar = emitter->getAccelerationVariance();
                accelVar.z = _accelVarZ->getValue();
                emitter->setAcceleration(emitter->getAcceleration(), accelVar);
            } else if (control == _spinSpeedMin) {
                emitter->setRotationPerParticle(_spinSpeedMin->getValue(), emitter->getRotationPerParticleSpeedMax());
            } else if (control == _spinSpeedMax) {
                emitter->setRotationPerParticle(emitter->getRotationPerParticleSpeedMin(), _spinSpeedMax->getValue());
            } else if (control == _axisX) {
                Vector3 axis = emitter->getRotationAxis();
                axis.x = _axisX->getValue();
                emitter->setRotation(emitter->getRotationSpeedMin(), emitter->getRotationSpeedMax(), axis,
                                     emitter->getRotationAxisVariance());
            } else if (control == _axisY) {
                Vector3 axis = emitter->getRotationAxis();
                axis.y = _axisY->getValue();
                emitter->setRotation(emitter->getRotationSpeedMin(), emitter->getRotationSpeedMax(), axis,
                                     emitter->getRotationAxisVariance());
            } else if (control == _axisZ) {
                Vector3 axis = emitter->getRotationAxis();
                axis.z = _axisZ->getValue();
                emitter->setRotation(emitter->getRotationSpeedMin(), emitter->getRotationSpeedMax(), axis,
                                     emitter->getRotationAxisVariance());
            } else if (control == _axisVarX) {
                Vector3 axisVar = emitter->getRotationAxisVariance();
                axisVar.x = _axisVarX->getValue();
                emitter->setRotation(emitter->getRotationSpeedMin(), emitter->getRotationSpeedMax(),
                                     emitter->getRotationAxis(), axisVar);
            } else if (control == _axisVarY) {
                Vector3 axisVar = emitter->getRotationAxisVariance();
                axisVar.y = _axisVarY->getValue();
                emitter->setRotation(emitter->getRotationSpeedMin(), emitter->getRotationSpeedMax(),
                                     emitter->getRotationAxis(), axisVar);
            } else if (control == _axisVarZ) {
                Vector3 axisVar = emitter->getRotationAxisVariance();
                axisVar.z = _axisVarZ->getValue();
                emitter->setRotation(emitter->getRotationSpeedMin(), emitter->getRotationSpeedMax(),
                                     emitter->getRotationAxis(), axisVar);
            } else if (control == _rotationSpeedMin) {
                emitter->setRotation(_rotationSpeedMin->getValue(), emitter->getRotationSpeedMax(),
                                     emitter->getRotationAxis(), emitter->getRotationAxisVariance());
            } else if (control == _rotationSpeedMax) {
                emitter->setRotation(emitter->getRotationSpeedMin(), _rotationSpeedMax->getValue(),
                                     emitter->getRotationAxis(), emitter->getRotationAxisVariance());
            } else if (control == _started) {
                if (_started->isChecked()) {
                    emitter->start();
                } else {
                    emitter->stop();
                }
            } else if (id == "additive") {
                if (checkedCast<RadioButton>(control)->isSelected())
                    emitter->setBlendMode(BlendMode::ADDITIVE);
            } else if (id == "alpha") {
                if (checkedCast<RadioButton>(control)->isSelected())
                    emitter->setBlendMode(BlendMode::ALPHA);
            } else if (id == "multiply") {
                if (checkedCast<RadioButton>(control)->isSelected())
                    emitter->setBlendMode(BlendMode::MULTIPLIED);
            } else if (id == "none") {
                if (checkedCast<RadioButton>(control)->isSelected())
                    emitter->setBlendMode(BlendMode::NONE);
            }
            break;
        case Control::Event::Click:
            if (control == _reset) {
                // Re-load the current emitter and reset the view
                _particleEmitter = ParticleEmitter::create(_url);
                emitterChanged();
            } else if (control == _emit) {
                // Emit a burst of particles.
                unsigned int burstSize = (unsigned int)_burstSize->getValue();
                emitter->emitOnce(burstSize);
            } else if (id == "sprite") {
                updateTexture();
            } else if (id == "updateFrames") {
                updateFrames();
            }
            break;
        case Control::Event::Press:
            if (control == _zoomIn) {
                _wDown = true;
            } else if (control == _zoomOut) {
                _sDown = true;
            }
            break;
        case Control::Event::Release:
            if (control == _zoomIn) {
                _wDown = false;
            } else if (control == _zoomOut) {
                _sDown = false;
            } else if (control == _save) {
                const Game::PauseToken paused = Game::getInstance()->pause();
                saveFile();
            } else if (control == _load) {
                const Game::PauseToken paused = Game::getInstance()->pause();
                std::string filename = FileSystem::displayFileDialog(FileSystem::OPEN, "Select Particle File",
                                                                     "Particle Files", "particle.yaml", "res");
                if (filename.length() > 0) {
                    // Keep the current emitter if the file does not load; the reason is logged.
                    auto loaded = ParticleEmitter::create(filename);
                    if (loaded) {
                        _url = filename;
                        _particleEmitter = std::move(loaded);
                        emitterChanged();
                    }
                }
            }
            break;
        default: break;
    }
}

//----------------------------------------------------------------------------
void
ParticlesSample::updateFrames() {
    ParticleEmitter* emitter = _particleEmitterNode->getDrawableAs<ParticleEmitter>();
    Texture* texture = emitter->getTexture();
    TextBox* cBox = _form->getControl<TextBox>("frameCount");
    TextBox* wBox = _form->getControl<TextBox>("frameWidth");
    TextBox* hBox = _form->getControl<TextBox>("frameHeight");
    unsigned int fc = (unsigned int)atoi(cBox->getText().c_str());
    unsigned int w = (unsigned int)atoi(wBox->getText().c_str());
    unsigned int h = (unsigned int)atoi(hBox->getText().c_str());
    if (fc > 0 && fc < 256 && fc < 1000 && w > 0 && h > 0 && w < 4096 && h < 4096) {
        if (w > emitter->getTexture()->getWidth()) {
            wBox->setText(toString(texture->getWidth()));
        }
        if (h > texture->getHeight()) {
            hBox->setText(toString(texture->getHeight()));
        }

        emitter->setSpriteFrameCoords(fc, w, h);
    }
}

//----------------------------------------------------------------------------
void
ParticlesSample::finalize() {
    _font.reset();
    _form.reset();
    _scene.reset();
}

//----------------------------------------------------------------------------
void
ParticlesSample::update(float elapsedTime) {
    // Update camera movement
    if (_wDown) {
        Vector3 v = _scene->getActiveCamera()->getNode()->getForwardVector();
        v.normalize();
        v.scale(kInputSensitivity * elapsedTime);
        _scene->getActiveCamera()->getNode()->translate(v);
    }
    if (_aDown) {
        Vector3 v = _scene->getActiveCamera()->getNode()->getLeftVector();
        v.normalize();
        v.scale(kInputSensitivity * elapsedTime);
        _scene->getActiveCamera()->getNode()->translate(v);
    }
    if (_sDown) {
        Vector3 v = _scene->getActiveCamera()->getNode()->getBackVector();
        v.normalize();
        v.scale(kInputSensitivity * elapsedTime);
        _scene->getActiveCamera()->getNode()->translate(v);
    }
    if (_dDown) {
        Vector3 v = _scene->getActiveCamera()->getNode()->getRightVector();
        v.normalize();
        v.scale(kInputSensitivity * elapsedTime);
        _scene->getActiveCamera()->getNode()->translate(v);
    }

    // Update particles.
    // TODO: Change this so update is called pre-render so this is not needed.
    ParticleEmitter* emitter = _particleEmitterNode->getDrawableAs<ParticleEmitter>();
    if (emitter)
        emitter->update(elapsedTime);
}

//----------------------------------------------------------------------------
void
ParticlesSample::render(float elapsedTime) {
    // Clear the color and depth buffers.
    clear(CLEAR_COLOR_DEPTH, BACKGROUND_COLOR, 1.0f, 0);

    // Visit all the nodes in the scene for drawing.
    _scene->visit(this, &ParticlesSample::drawScene, (void*)0);

    // Draw the UI.
    _form->draw();

    // Draw the framerate and number of live particles.
    drawFrameRate(_font, Vector4(1, 1, 1, 1), 205, 40, getFrameRate());
}

//----------------------------------------------------------------------------
bool
ParticlesSample::drawScene(Node* node, void* cookie) {
    Drawable* drawable = node->getDrawable();
    if (drawable)
        drawable->draw();
    return true;
}

//----------------------------------------------------------------------------
bool
ParticlesSample::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) {
    switch (evt) {
        case Mouse::MOUSE_PRESS_MIDDLE_BUTTON:
            Game::getInstance()->setMouseCaptured(true);
            _panning = true;
            return false;
        case Mouse::MOUSE_RELEASE_MIDDLE_BUTTON:
            Game::getInstance()->setMouseCaptured(false);
            _panning = false;
            return false;
        case Mouse::MOUSE_PRESS_LEFT_BUTTON:
            Game::getInstance()->setMouseCaptured(true);
            _rotating = true;
            return false;
        case Mouse::MOUSE_RELEASE_LEFT_BUTTON:
            Game::getInstance()->setMouseCaptured(false);
            _rotating = false;
            return false;
        case Mouse::MOUSE_PRESS_RIGHT_BUTTON:
            Game::getInstance()->setMouseCaptured(true);
            _zooming = true;
            return false;
        case Mouse::MOUSE_RELEASE_RIGHT_BUTTON:
            Game::getInstance()->setMouseCaptured(false);
            _zooming = false;
            return false;
        case Mouse::MOUSE_MOVE:
            if (_panning) {
                Vector3 n(-(float)x * kPanningSensitivity, (float)y * kPanningSensitivity, 0);
                _cameraParent->getMatrix().transformVector(&n);
                _cameraParent->translate(n);
                return true;
            } else if (_rotating) {
                _cameraParent->rotateY(-Degrees((float)x * kRotateSensitivity));
                _cameraParent->rotateX(-Degrees((float)y * kRotateSensitivity));
                return true;
            } else if (_zooming) {
                Vector3 v = _scene->getActiveCamera()->getNode()->getForwardVector();
                v.normalize();
                v.scale((float)(x - y) * kInputSensitivity);
                _scene->getActiveCamera()->getNode()->translate(v);
                return true;
            }
            break;

        case Mouse::MOUSE_WHEEL:
            if (wheelDelta != 0) {
                Vector3 v = _scene->getActiveCamera()->getNode()->getForwardVector();
                v.normalize();
                v.scale((float)(wheelDelta));
                _scene->getActiveCamera()->getNode()->translate(v);
                return true;
            }
            break;
    }

    return true;
}

//----------------------------------------------------------------------------
void
ParticlesSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    // Touch events that don't hit the UI
    // allow the camera to rotate around the particle emitter.
    switch (evt) {
        case Touch::TOUCH_PRESS:
            _touched = true;
            _prevX = x;
            _prevY = y;
            break;

        case Touch::TOUCH_RELEASE: _touched = false; break;

        case Touch::TOUCH_MOVE: {
            if (_touched) {
                int deltaX = x - _prevX;
                int deltaY = y - _prevY;
                _prevX = x;
                _prevY = y;

                _cameraParent->rotateY(Degrees(deltaX * -0.5f));
                _cameraParent->rotateX(Degrees(deltaY * -0.5f));
            }
        } break;
        default: break;
    };
}

//----------------------------------------------------------------------------
void
ParticlesSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    switch (evt) {
        case Keyboard::KEY_PRESS:
            switch (key) {
                case Keyboard::KEY_ESCAPE: exit(); break;
                case Keyboard::KEY_B: {
                    ParticleEmitter* emitter = _particleEmitterNode->getDrawableAs<ParticleEmitter>();
                    emitter->setBlendMode(BlendMode::NONE);
                    break;
                }
                case Keyboard::KEY_W: _wDown = true; break;
                case Keyboard::KEY_A: _aDown = true; break;
                case Keyboard::KEY_S: _sDown = true; break;
                case Keyboard::KEY_D: _dDown = true; break;
                default: break;
            }
            break;

        case Keyboard::KEY_RELEASE:
            switch (key) {
                case Keyboard::KEY_W: _wDown = false; break;
                case Keyboard::KEY_A: _aDown = false; break;
                case Keyboard::KEY_S: _sDown = false; break;
                case Keyboard::KEY_D: _dDown = false; break;
                default: break;
            }
            break;
        default: break;
    }
}

//----------------------------------------------------------------------------
void
ParticlesSample::loadEmitters() {
    // Load the default particle emitter
    _url = kDefaultParticleEmitter;
    _particleEmitter = ParticleEmitter::create(_url);

    _particleEmitterNode = _scene->addNode("Particle Emitter");
    _particleEmitterNode->setTranslation(0.0f, 0.0f, 0.0f);

    emitterChanged();
}

//----------------------------------------------------------------------------
void
ParticlesSample::emitterChanged() {
    ParticleEmitter* emitter = _particleEmitter.get();

    // Set the new emitter on the node.
    _particleEmitterNode->setDrawable(std::move(_particleEmitter));

    // Reset camera view and zoom.
    _scene->getActiveCamera()->getNode()->setTranslation(0.0f, 0.0f, 40.0f);
    _cameraParent->setIdentity();
    _particleEmitterNode->setIdentity();

    // Parse editor section of particle properties
    const Result<std::unique_ptr<Properties>> p = Properties::create(_url);
    Properties* ns = p ? (*p)->getNamespace("editor", {.byName = true}) : nullptr;
    if (ns) {
        if (const std::optional<Vector3> translation = ns->get<Vector3>("cameraTranslation"))
            _cameraParent->setTranslation(*translation);
        if (const std::optional<Vector3> zoom = ns->get<Vector3>("cameraZoom"))
            _scene->getActiveCamera()->getNode()->setTranslation(*zoom);
        if (const std::optional<Quaternion> rotation = ns->get<AxisAngle>("cameraRotation"))
            _cameraParent->setRotation(*rotation);
        float f;
        if ((f = ns->getFloat("sizeMax")) != 0.0f) {
            _startMin->setMax(f);
            _startMax->setMax(f);
            _endMin->setMax(f);
            _endMax->setMax(f);
        }
        if ((f = ns->getFloat("energyMax")) != 0.0f) {
            _energyMin->setMax(f);
            _energyMax->setMax(f);
        }
    }

    // Set the values of UI controls to display the new emitter's settings.
    _startRed->setValue(emitter->getColorStart().x);
    _startGreen->setValue(emitter->getColorStart().y);
    _startBlue->setValue(emitter->getColorStart().z);
    _startAlpha->setValue(emitter->getColorStart().w);

    _endRed->setValue(emitter->getColorEnd().x);
    _endGreen->setValue(emitter->getColorEnd().y);
    _endBlue->setValue(emitter->getColorEnd().z);
    _endAlpha->setValue(emitter->getColorEnd().w);

    _startMin->setValue(emitter->getSizeStartMin());
    _startMax->setValue(emitter->getSizeStartMax());
    _endMin->setValue(emitter->getSizeEndMin());
    _endMax->setValue(emitter->getSizeEndMax());

    _energyMin->setValue(emitter->getEnergyMin());
    _energyMax->setValue(emitter->getEnergyMax());

    _emissionRate->setValue(emitter->getEmissionRate());

    const Vector3& posVar = emitter->getPositionVariance();
    _posVarX->setValue(posVar.x);
    _posVarY->setValue(posVar.y);
    _posVarZ->setValue(posVar.z);

    const Vector3& vel = emitter->getVelocity();
    _velX->setValue(vel.x);
    _velY->setValue(vel.y);
    _velZ->setValue(vel.z);

    const Vector3& velVar = emitter->getVelocityVariance();
    _velVarX->setValue(velVar.x);
    _velVarY->setValue(velVar.y);
    _velVarZ->setValue(velVar.z);

    const Vector3& accel = emitter->getAcceleration();
    _accelX->setValue(accel.x);
    _accelY->setValue(accel.y);
    _accelZ->setValue(accel.z);

    const Vector3& accelVar = emitter->getAccelerationVariance();
    _accelVarX->setValue(accelVar.x);
    _accelVarY->setValue(accelVar.y);
    _accelVarZ->setValue(accelVar.z);

    _spinSpeedMin->setValue(emitter->getRotationPerParticleSpeedMin());
    _spinSpeedMax->setValue(emitter->getRotationPerParticleSpeedMax());

    const Vector3& axis = emitter->getRotationAxis();
    _axisX->setValue(axis.x);
    _axisY->setValue(axis.y);
    _axisZ->setValue(axis.z);

    const Vector3& axisVar = emitter->getRotationAxisVariance();
    _axisVarX->setValue(axisVar.x);
    _axisVarY->setValue(axisVar.y);
    _axisVarZ->setValue(axisVar.z);

    _rotationSpeedMin->setValue(emitter->getRotationSpeedMin());
    _rotationSpeedMax->setValue(emitter->getRotationSpeedMax());

    // Update our image control
    updateImageControl();

    // Start the emitter
    emitter->start();
}

//----------------------------------------------------------------------------
void
ParticlesSample::drawFrameRate(const FontPtr& font, const Vector4& color, unsigned int x, unsigned int y,
                               unsigned int fps) {
    char buffer[30];
    sprintf(buffer, "%u / %u", fps, _particleEmitter->getParticlesCount());
    font->start();
    font->drawText(buffer, x, y, color, 18);
    font->finish();
}

//----------------------------------------------------------------------------
void
ParticlesSample::resizeEvent(unsigned int width, unsigned int height) {
    setViewport(OnePlay::Graphics::Rectangle(width, height));
    _form->setSize(width, height);
    _scene->getActiveCamera()->setAspectRatio(getAspectRatio());
}

//----------------------------------------------------------------------------
void
ParticlesSample::updateTexture() {
    std::string file = FileSystem::displayFileDialog(FileSystem::OPEN, "Select Texture", "Texture Files", "png", "res");
    if (file.length() > 0) {
        ParticleEmitter* emitter = _particleEmitterNode->getDrawableAs<ParticleEmitter>();
        // Set new sprite on our emitter
        emitter->setTexture(file, emitter->getBlendMode());

        // Update the UI to display the new sprite
        updateImageControl();
    }
}

//----------------------------------------------------------------------------
void
ParticlesSample::updateImageControl() {
    ParticleEmitter* emitter = _particleEmitterNode->getDrawableAs<ParticleEmitter>();
    ImageControl* img = _form->getControl<ImageControl>("sprite");
    img->setImage(emitter->getTexture()->getPath());

    // Resize the image control so keep it to scale
    int w = emitter->getTexture()->getWidth();
    int h = emitter->getTexture()->getHeight();
    int max = w > h ? w : h;
    if (max > 120) {
        float ratio = 120.0f / max;
        w *= ratio;
        h *= ratio;
    }
    img->setSize(w, h);
    _form->getControl("image")->setHeight(h + _form->getControl("imageSettings")->getHeight() + 50);

    _form->getControl<TextBox>("frameCount")->setText(toString(emitter->getSpriteFrameCount()));
    _form->getControl<TextBox>("frameWidth")->setText(toString(emitter->getSpriteWidth()));
    _form->getControl<TextBox>("frameHeight")->setText(toString(emitter->getSpriteHeight()));

    switch (emitter->getBlendMode()) {
        // The ids of the form's radio buttons. ("none" and "alpha", which the form has not, crashed.)
        case BlendMode::ADDITIVE: _form->getControl<RadioButton>("additive")->setSelected(true); break;
        case BlendMode::MULTIPLIED: _form->getControl<RadioButton>("multiply")->setSelected(true); break;
        case BlendMode::NONE: _form->getControl<RadioButton>("opaque")->setSelected(true); break;
        case BlendMode::ALPHA: _form->getControl<RadioButton>("transparent")->setSelected(true); break;
    }
}

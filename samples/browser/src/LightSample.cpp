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
#include "LightSample.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Light", LightSample, 10);
#endif

//----------------------------------------------------------------------------
void
LightSample::initialize() {
    // Create the font for drawing the framerate.
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    // Load the scene
    _scene = required(Scene::load("res/common/lightBrickWall.gpb"), "its scene");
    _scene->getActiveCamera()->setAspectRatio(getAspectRatio());

    // Get the wall model node
    _modelNode = _scene->findNode("wall");
    _model = _modelNode->getDrawableAs<Model>();

    // Create a directional light and a reference icon for the light
    auto directionalLight = Light::createDirectional(Vector3::one());
    NodePtr directionalLightNode = Node::create("directionalLight");
    directionalLightNode->setLight(directionalLight);
    _directionalLightNode = directionalLightNode.get();

    auto directionalLightQuadMesh = Mesh::createQuad(-0.3f, -0.3f, 0.6f, 0.6f);
    _directionalLightQuadModel = Model::create(directionalLightQuadMesh);

    setUnlitMaterialTexture(_directionalLightQuadModel.get(), "res/png/light-directional.png");
    _directionalLightNode->setDrawable(_directionalLightQuadModel);
    _directionalLightNode->setTranslation(0.0f, 0.0f, 7.0f);
    _scene->addNode(directionalLightNode);

    // Create a spotlight and create a reference icon for the light
    auto spotLight = Light::createSpot(Vector3::one(), 100.0f, Degrees(30.0f), Degrees(40.0f));
    NodePtr spotLightNode = Node::create("spotLight");
    spotLightNode->setLight(spotLight);
    _spotLightNode = spotLightNode.get();

    auto spotLightQuadMesh = Mesh::createQuad(-0.3f, -0.3f, 0.6f, 0.6f);
    _spotLightQuadModel = Model::create(spotLightQuadMesh);

    setUnlitMaterialTexture(_spotLightQuadModel.get(), "res/png/light-spot.png");
    _spotLightNode->setDrawable(_spotLightQuadModel);
    _spotLightNode->setTranslation(0.0f, 0.0f, 8.0f);
    _scene->addNode(spotLightNode);

    // Create a point light and create a reference icon for the light
    auto pointLight = Light::createPoint(Vector3::one(), 16.0f);
    NodePtr pointLightNode = Node::create("pointLight");
    pointLightNode->setLight(pointLight);
    _pointLightNode = pointLightNode.get();

    auto pointLightQuadMesh = Mesh::createQuad(-0.3f, -0.3f, 0.6f, 0.6f);
    _pointLightQuadModel = Model::create(pointLightQuadMesh);

    setUnlitMaterialTexture(_pointLightQuadModel.get(), "res/png/light-point.png");
    _pointLightNode->setDrawable(_pointLightQuadModel);
    _pointLightNode->setTranslation(0.0f, 0.0f, 8.0f);
    _scene->addNode(pointLightNode);

    // Create and initialize lights and materials for lights
    _lighting = required(Material::create("res/common/light.material.yaml"), "its lighting material");
    const unsigned int meshPartCount = _model->getMeshPartCount();
    if (meshPartCount > 0) {
        for (unsigned int i = 0; i < meshPartCount; ++i) {
            _model->setMaterial(_lighting, i);
        }
    } else {
        _model->setMaterial(_lighting);
    }

    // Create and initialize ui form
    _form = required(Form::create("res/common/light.form.yaml"), "its form");
    _properties = _form->getControl<Container>("lightProperties");
    _redSlider = _form->getControl<Slider>("redSlider");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_redSlider, *this));
    _greenSlider = _form->getControl<Slider>("greenSlider");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_greenSlider, *this));
    _blueSlider = _form->getControl<Slider>("blueSlider");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_blueSlider, *this));
    _specularSlider = _form->getControl<Slider>("specularSlider");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_specularSlider, *this));
    _noLight = _form->getControl<RadioButton>("noLighting");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_noLight, *this));
    _directional = _form->getControl<RadioButton>("directional");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_directional, *this));
    _spot = _form->getControl<RadioButton>("spot");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_spot, *this));
    _point = _form->getControl<RadioButton>("point");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_point, *this));
    _addSpecular = _form->getControl<CheckBox>("specularCheckBox");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_addSpecular, *this));
    _addBumped = _form->getControl<CheckBox>("bumpedCheckBox");
    _connections.push_back(listen<Control::Event::ValueChanged>(*_addBumped, *this));

    initializeDirectionalTechnique("directional");
    initializeDirectionalTechnique("directionalSpecular");
    initializeDirectionalTechnique("directionalBumped");
    initializeDirectionalTechnique("directionalSpecularBumped");
    initializeSpotTechnique("spot");
    initializeSpotTechnique("spotSpecular");
    initializeSpotTechnique("spotBumped");
    initializeSpotTechnique("spotSpecularBumped");
    initializePointTechnique("point");
    initializePointTechnique("pointSpecular");
    initializePointTechnique("pointBumped");
    initializePointTechnique("pointSpecularBumped");

    _properties->setEnabled(false);
    _noLight->setSelected(true);
    _form->setConsumeInputEvents(false);
    _form->setFocus();

    setSpecularValue(_specularSlider->getValue());
}

//----------------------------------------------------------------------------
void
LightSample::finalize() {
    // Nodes are now owned by scene, just clear pointers
    _directionalLightNode = nullptr;
    _spotLightNode = nullptr;
    _pointLightNode = nullptr;
    _lighting.reset();
    _font.reset();
    _scene.reset();
    _form.reset();
}

//----------------------------------------------------------------------------
void
LightSample::update(float elapsedTime) {}

//----------------------------------------------------------------------------
void
LightSample::render(float elapsedTime) {
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0);

    _model->draw();

    if (_directional->isSelected()) {
        _directionalLightQuadModel->draw();
    } else if (_spot->isSelected()) {
        _spotLightQuadModel->draw();
    } else if (_point->isSelected()) {
        _pointLightQuadModel->draw();
    }

    _form->draw();

    drawFrameRate(_font, Vector4(0, 0.5f, 1, 1), 235, 2, getFrameRate());
}

//----------------------------------------------------------------------------
void
LightSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    switch (evt) {
        case Touch::TOUCH_PRESS: {
            _touched = true;
            _touchX = x;
            _touchY = y;

            Ray pickRay;
            _scene->getActiveCamera()->pickRay(getViewport(), _touchX, _touchY, &pickRay);

            if (_directional->isSelected() &&
                pickRay.intersects(_directionalLightQuadModel->getMesh()->getBoundingBox())) {
                _usedForMoving = _directionalLightNode;
            } else if (_spot->isSelected() && pickRay.intersects(_spotLightQuadModel->getMesh()->getBoundingBox())) {
                _usedForMoving = _spotLightNode;
            } else if (_point->isSelected() && pickRay.intersects(_pointLightQuadModel->getMesh()->getBoundingBox())) {
                _usedForMoving = _pointLightNode;
            } else {
                _usedForMoving = nullptr;
            }
        } break;

        case Touch::TOUCH_RELEASE: {
            _touched = false;
            _touchX = 0;
            _touchY = 0;
            _usedForMoving = nullptr;
        } break;

        case Touch::TOUCH_MOVE: {
            int deltaX = x - _touchX;
            _touchX = x;

            int deltaY = y - _touchY;
            _touchY = y;

            Matrix m;
            _modelNode->getWorldMatrix().transpose(&m);

            // Yaw in world frame
            Vector3 yaw = m.getUpVector();
            _modelNode->rotate(yaw, Degrees(deltaX * 0.5f));

            // Roll in world frame
            Vector3 pitch = m.getRightVector();
            _modelNode->rotate(pitch, Degrees(deltaY * 0.5f));
        } break;

        default: break;
    };
}

//----------------------------------------------------------------------------
bool
LightSample::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) {
    if (evt == Mouse::MOUSE_WHEEL && wheelDelta != 0) {
        _modelNode->translate(0, 0, wheelDelta);
        return true;
    }
    return false;
}

//----------------------------------------------------------------------------
void
LightSample::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) {
    switch (evt) {
        case Keyboard::KEY_PRESS:
            switch (key) {
                case Keyboard::KEY_ESCAPE: exit(); break;
                default: break;
            }
            break;
        case Keyboard::KEY_RELEASE: break;
        default: break;
    }
}

//----------------------------------------------------------------------------
void
LightSample::controlEvent(Control* control, Control::Event evt) noexcept {
    bool changeTechnique = false;

    switch (evt) {
        case Control::Event::ValueChanged:
            if ((control == _redSlider) || (control == _greenSlider) || (control == _blueSlider)) {
                Vector3 color(_redSlider->getValue(), _greenSlider->getValue(), _blueSlider->getValue());
                setColorValue(color);
            } else if (control == _specularSlider) {
                setSpecularValue(_specularSlider->getValue());
            } else if (control == _noLight) {
                changeTechnique = true;
                if (_noLight->isSelected()) {
                    _properties->setEnabled(false);
                }
            } else if ((control == _directional) || (control == _spot) || (control == _point)) {
                changeTechnique = true;
                if (!_noLight->isSelected()) {
                    _properties->setEnabled(true);
                }
            } else if ((control == _addSpecular) || (control == _addBumped)) {
                changeTechnique = true;
            }
            break;
        default: break;
    }

    if (_lighting && changeTechnique) {
        if (_noLight->isSelected()) {
            _lighting->setTechnique("unlit");
        } else if (_directional->isSelected() && !_addSpecular->isChecked() && !_addBumped->isChecked()) {
            _lighting->setTechnique("directional");
        } else if (_directional->isSelected() && _addSpecular->isChecked() && !_addBumped->isChecked()) {
            _lighting->setTechnique("directionalSpecular");
        } else if (_directional->isSelected() && !_addSpecular->isChecked() && _addBumped->isChecked()) {
            _lighting->setTechnique("directionalBumped");
        } else if (_directional->isSelected() && _addSpecular->isChecked() && _addBumped->isChecked()) {
            _lighting->setTechnique("directionalSpecularBumped");
        } else if (_spot->isSelected() && !_addSpecular->isChecked() && !_addBumped->isChecked()) {
            _lighting->setTechnique("spot");
        } else if (_spot->isSelected() && _addSpecular->isChecked() && !_addBumped->isChecked()) {
            _lighting->setTechnique("spotSpecular");
        } else if (_spot->isSelected() && !_addSpecular->isChecked() && _addBumped->isChecked()) {
            _lighting->setTechnique("spotBumped");
        } else if (_spot->isSelected() && _addSpecular->isChecked() && _addBumped->isChecked()) {
            _lighting->setTechnique("spotSpecularBumped");
        } else if (_point->isSelected() && !_addSpecular->isChecked() && !_addBumped->isChecked()) {
            _lighting->setTechnique("point");
        } else if (_point->isSelected() && _addSpecular->isChecked() && !_addBumped->isChecked()) {
            _lighting->setTechnique("pointSpecular");
        } else if (_point->isSelected() && !_addSpecular->isChecked() && _addBumped->isChecked()) {
            _lighting->setTechnique("pointBumped");
        } else if (_point->isSelected() && _addSpecular->isChecked() && _addBumped->isChecked()) {
            _lighting->setTechnique("pointSpecularBumped");
        }
    }
}

//----------------------------------------------------------------------------
void
LightSample::initializeDirectionalTechnique(const std::string& technique) {
    _lighting->getTechnique(technique)->getParameter("u_ambientColor")->setValue(Vector3(0.0f, 0.0f, 0.0f));
    _lighting->getTechnique(technique)
        ->getParameter("u_directionalLightColor[0]")
        ->setValue(Vector3(_redSlider->getValue(), _greenSlider->getValue(), _blueSlider->getValue()));
    _lighting->getTechnique(technique)
        ->getParameter("u_directionalLightDirection[0]")
        ->bindValue(_directionalLightNode, &Node::getForwardVectorView);
}

//----------------------------------------------------------------------------
void
LightSample::initializeSpotTechnique(const std::string& technique) {
    _lighting->getTechnique(technique)->getParameter("u_ambientColor")->setValue(Vector3(0.0f, 0.0f, 0.0f));
    _lighting->getTechnique(technique)
        ->getParameter("u_spotLightColor[0]")
        ->setValue(Vector3(_redSlider->getValue(), _greenSlider->getValue(), _blueSlider->getValue()));
    _lighting->getTechnique(technique)
        ->getParameter("u_spotLightInnerAngleCos[0]")
        ->setValue(_spotLightNode->getLight()->getInnerAngleCos());
    _lighting->getTechnique(technique)
        ->getParameter("u_spotLightOuterAngleCos[0]")
        ->setValue(_spotLightNode->getLight()->getOuterAngleCos());
    _lighting->getTechnique(technique)
        ->getParameter("u_spotLightRangeInverse[0]")
        ->setValue(_spotLightNode->getLight()->getRangeInverse());
    _lighting->getTechnique(technique)
        ->getParameter("u_spotLightDirection[0]")
        ->bindValue(_spotLightNode, &Node::getForwardVectorView);
    _lighting->getTechnique(technique)
        ->getParameter("u_spotLightPosition[0]")
        ->bindValue(_spotLightNode, &Node::getTranslationView);
}

//----------------------------------------------------------------------------
void
LightSample::initializePointTechnique(const std::string& technique) {
    _lighting->getTechnique(technique)->getParameter("u_ambientColor")->setValue(Vector3(0.0f, 0.0f, 0.0f));
    _lighting->getTechnique(technique)
        ->getParameter("u_pointLightColor[0]")
        ->setValue(Vector3(_redSlider->getValue(), _greenSlider->getValue(), _blueSlider->getValue()));
    _lighting->getTechnique(technique)
        ->getParameter("u_pointLightPosition[0]")
        ->bindValue(_pointLightNode, &Node::getTranslationView);
    _lighting->getTechnique(technique)
        ->getParameter("u_pointLightRangeInverse[0]")
        ->setValue(_pointLightNode->getLight()->getRangeInverse());
}

//----------------------------------------------------------------------------
void
LightSample::setUnlitMaterialTexture(Model* model, const std::string& texturePath, bool mipmap) {
    Material* material = model->setMaterial("res/shaders/textured.vert", "res/shaders/textured.frag");
    material->setParameterAutoBinding("u_worldViewProjectionMatrix", "WORLD_VIEW_PROJECTION_MATRIX");

    // Load the texture from file.
    Texture::Sampler* sampler = material->getParameter("u_diffuseTexture")->setValue(texturePath, mipmap);
    if (mipmap) {
        sampler->setFilterMode(Texture::LINEAR_MIPMAP_LINEAR, Texture::LINEAR);
    } else {
        sampler->setFilterMode(Texture::LINEAR, Texture::LINEAR);
    }
    sampler->setWrapMode(Texture::CLAMP, Texture::CLAMP);
    material->getStateBlock()->setCullFace(true);
    material->getStateBlock()->setDepthTest(true);
    material->getStateBlock()->setDepthWrite(true);
    material->getStateBlock()->setBlend(true);
    material->getStateBlock()->setBlendSrc(RenderState::BLEND_SRC_ALPHA);
    material->getStateBlock()->setBlendDst(RenderState::BLEND_ONE_MINUS_SRC_ALPHA);
}

//----------------------------------------------------------------------------
void
LightSample::setColorValue(const Vector3& value) {
    _lighting->getTechnique(("directional"))->getParameter("u_directionalLightColor[0]")->setValue(value);
    _lighting->getTechnique(("directionalSpecular"))->getParameter("u_directionalLightColor[0]")->setValue(value);
    _lighting->getTechnique(("directionalBumped"))->getParameter("u_directionalLightColor[0]")->setValue(value);
    _lighting->getTechnique(("directionalSpecularBumped"))->getParameter("u_directionalLightColor[0]")->setValue(value);

    _lighting->getTechnique(("spot"))->getParameter("u_spotLightColor[0]")->setValue(value);
    _lighting->getTechnique(("spotSpecular"))->getParameter("u_spotLightColor[0]")->setValue(value);
    _lighting->getTechnique(("spotBumped"))->getParameter("u_spotLightColor[0]")->setValue(value);
    _lighting->getTechnique(("spotSpecularBumped"))->getParameter("u_spotLightColor[0]")->setValue(value);

    _lighting->getTechnique(("point"))->getParameter("u_pointLightColor[0]")->setValue(value);
    _lighting->getTechnique(("pointSpecular"))->getParameter("u_pointLightColor[0]")->setValue(value);
    _lighting->getTechnique(("pointBumped"))->getParameter("u_pointLightColor[0]")->setValue(value);
    _lighting->getTechnique(("pointSpecularBumped"))->getParameter("u_pointLightColor[0]")->setValue(value);
}

//----------------------------------------------------------------------------
void
LightSample::setSpecularValue(float value) {
    _lighting->getTechnique("directionalSpecular")->getParameter("u_specularExponent")->setValue(value);
    _lighting->getTechnique("directionalSpecularBumped")->getParameter("u_specularExponent")->setValue(value);
    _lighting->getTechnique("spotSpecular")->getParameter("u_specularExponent")->setValue(value);
    _lighting->getTechnique("spotSpecularBumped")->getParameter("u_specularExponent")->setValue(value);
    _lighting->getTechnique("pointSpecular")->getParameter("u_specularExponent")->setValue(value);
    _lighting->getTechnique("pointSpecularBumped")->getParameter("u_specularExponent")->setValue(value);
}

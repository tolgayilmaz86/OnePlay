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
#include "PostProcessSample.h"

#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "Post Process", PostProcessSample, 14);
#endif
#include <oneplay/renderer/DepthStencilTarget.h>

static constexpr unsigned int kFrameBufferWidth = 1024;
static constexpr unsigned int kFrameBufferHeight = 1024;

std::shared_ptr<Mesh> PostProcessSample::_quadMesh = nullptr;

//----------------------------------------------------------------------------
std::unique_ptr<PostProcessSample::Compositor>
PostProcessSample::Compositor::create(FrameBufferPtr srcBuffer, FrameBufferPtr dstBuffer,
                                      const std::string& materialPath, const std::string& techniqueId) {
    assert(srcBuffer);

    auto material = required(Material::create(materialPath), "its post-process material");
    SamplerPtr sampler = Texture::Sampler::create(srcBuffer->getRenderTarget()->getTexturePtr());
    material->getParameter("u_texture")->setValue(sampler.get());
    if (_quadMesh == nullptr) {
        _quadMesh = Mesh::createQuadFullscreen();
    }

    return std::make_unique<Compositor>(srcBuffer, dstBuffer, material, techniqueId);
}

//----------------------------------------------------------------------------
PostProcessSample::Compositor::Compositor(FrameBufferPtr srcBuffer, FrameBufferPtr dstBuffer, MaterialPtr material,
                                          const std::string& techniqueId)
    : _srcBuffer(srcBuffer)
    , _dstBuffer(dstBuffer)
    , _material(material)
    , _quadModel(Model::create(_quadMesh))
    , _techniqueId(techniqueId) {
    _quadModel->setMaterial(_material);
}

//----------------------------------------------------------------------------
PostProcessSample::Compositor::~Compositor() {
    _quadModel.reset();
    _material.reset();
}

//----------------------------------------------------------------------------
FrameBufferPtr
PostProcessSample::Compositor::getSrcFrameBuffer() const {
    return _srcBuffer;
}

//----------------------------------------------------------------------------
FrameBufferPtr
PostProcessSample::Compositor::getDstFrameBuffer() const {
    return _dstBuffer;
}

//----------------------------------------------------------------------------
const std::string&
PostProcessSample::Compositor::getTechniqueId() const {
    return _techniqueId;
}

//----------------------------------------------------------------------------
Material*
PostProcessSample::Compositor::getMaterial() const {
    return _material.get();
}

//----------------------------------------------------------------------------
void
PostProcessSample::Compositor::blit(const Rectangle& dst) {
    _material->setTechnique(_techniqueId);

    _quadModel->draw();
}

//----------------------------------------------------------------------------
void
PostProcessSample::initialize() {
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    // Load game scene from file
    _scene = required(Scene::load("res/common/duck.gpb"), "its scene");
    _scene->getActiveCamera()->setAspectRatio(getAspectRatio());

    // Initialize box model
    _modelNode = _scene->findNode("duck");
    Model* model = _modelNode->getDrawableAs<Model>();
    Material* material = model->setMaterial("res/common/duck.material.yaml");
    // Get light node
    Node* lightNode = _scene->findNode("directionalLight1");
    Light* light = lightNode->getLight();
    material->getParameter("u_directionalLightColor[0]")->setValue(light->getColor());
    material->getParameter("u_directionalLightDirection[0]")->setValue(lightNode->getForwardVectorView());

    // Create one frame buffer for the full screen compositerss.
    _frameBuffer = FrameBuffer::create("PostProcessSample", kFrameBufferWidth, kFrameBufferHeight);
    auto dst = DepthStencilTarget::create("PostProcessSample", DepthStencilTarget::DEPTH_STENCIL, kFrameBufferWidth,
                                          kFrameBufferHeight);
    _frameBuffer->setDepthStencilTarget(dst);

    // Create our compositors that all output to the default framebuffer.
    static constexpr const char* kMaterial = "res/common/postprocess/postprocess.material.yaml";
    const auto add = [this](const std::string& techniqueId) {
        return _compositors.emplace_back(Compositor::create(_frameBuffer, nullptr, kMaterial, techniqueId)).get();
    };

    add("Passthrough");
    add("Grayscale");
    add("Sepia");
    add("Pixelate");

    Compositor* compositor = add("Sobel Edge");
    compositor->getMaterial()->getParameter("u_width")->setValue((float)kFrameBufferWidth / 2.0f);
    compositor->getMaterial()->getParameter("u_height")->setValue((float)kFrameBufferHeight / 2.0f);

    compositor = add("Gaussian Blur");
    compositor->getMaterial()->getParameter("u_length")->setValue(1.0f / ((float)kFrameBufferWidth / 2.0f));

    compositor = add("Old Film");
    compositor->getMaterial()->getParameter("u_sepiaValue")->setValue(0.8f);
    compositor->getMaterial()->getParameter("u_noiseValue")->setValue(0.4f);
    compositor->getMaterial()->getParameter("u_scratchValue")->setValue(0.4f);
    compositor->getMaterial()->getParameter("u_innerVignetting")->setValue(0.9f);
    compositor->getMaterial()->getParameter("u_outerVignetting")->setValue(0.9f);
}

//----------------------------------------------------------------------------
void
PostProcessSample::finalize() {
    _font.reset();
    _scene.reset();
    _compositors.clear();
    _quadMesh.reset();
    _frameBuffer.reset();
}

//----------------------------------------------------------------------------
void
PostProcessSample::update(float elapsedTime) {
    _modelNode->rotateY(elapsedTime * Degrees(0.25f));

    // Only the last sample will check live updating of material parameters
    if (_compositorIndex == _compositors.size() - 1) {
        Compositor* compositor = _compositors[_compositorIndex].get();
        MaterialParameter* elapsedParam = compositor->getMaterial()->getParameter("u_elapsedTime");
        if (elapsedParam)
            elapsedParam->setValue(elapsedTime);
        MaterialParameter* randomParam = compositor->getMaterial()->getParameter("u_random");
        if (randomParam)
            randomParam->setValue(random0To1());
    }
}

//----------------------------------------------------------------------------
void
PostProcessSample::render(float elapsedTime) {
    Rectangle defaultViewport = Game::getInstance()->getViewport();

    // Draw into the framebuffer
    Game::getInstance()->setViewport(Rectangle(kFrameBufferWidth, kFrameBufferHeight));
    FrameBufferPtr previousFrameBuffer = _frameBuffer->bind();
    clear(CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);
    _scene->visit(this, &PostProcessSample::drawScene);

    // Bind the current compositor
    Game::getInstance()->setViewport(defaultViewport);
    Compositor* compositor = _compositors[_compositorIndex].get();

    FrameBufferPtr compositorDstFrameBuffer = compositor->getDstFrameBuffer();
    FrameBufferPtr prevToCompositeFrameBuffer;
    if (compositorDstFrameBuffer) {
        prevToCompositeFrameBuffer = compositorDstFrameBuffer->bind();
    } else {
        prevToCompositeFrameBuffer = previousFrameBuffer->bind();
    }

    Game::getInstance()->clear(CLEAR_COLOR, Vector4(0, 0, 0, 1), 1.0f, 0);
    compositor->blit(defaultViewport);
    drawFrameRate(_font, Vector4(0, 0.5f, 1, 1), 5, 1, getFrameRate());
    drawTechniqueId(compositor->getTechniqueId());

    previousFrameBuffer->bind();

    // Draw the pass through compositor at index 0 at quarter of the size and bottom right. dont
    // clear the dest just draw last on top
    float quarterWidth = getWidth() / 4;
    float quarterHeight = getHeight() / 4;
    Rectangle offsetViewport = Rectangle(getWidth() - quarterWidth, 0, quarterWidth, quarterHeight);
    Game::getInstance()->setViewport(offsetViewport);
    compositor = _compositors[0].get();
    compositor->blit(offsetViewport);
    Game::getInstance()->setViewport(defaultViewport);
}

//----------------------------------------------------------------------------
bool
PostProcessSample::drawScene(Node* node) {
    Drawable* drawable = node->getDrawable();
    if (drawable)
        drawable->draw();
    return true;
}

//----------------------------------------------------------------------------
void
PostProcessSample::drawTechniqueId(const std::string& techniqueId) {
    char buffer[128];
    sprintf(buffer, "%s", techniqueId.c_str());
    _font->start();
    _font->drawText(buffer, Rectangle(0, 10, getWidth(), getHeight()), Vector4::one(), 18,
                    {.justify = Font::ALIGN_TOP_HCENTER});
    _font->finish();
}

//----------------------------------------------------------------------------
void
PostProcessSample::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) {
    switch (evt) {
        case Touch::TOUCH_PRESS: {
            _compositorIndex++;
            if (_compositorIndex == _compositors.size())
                _compositorIndex = 0;
        } break;

        default: break;
    };
}

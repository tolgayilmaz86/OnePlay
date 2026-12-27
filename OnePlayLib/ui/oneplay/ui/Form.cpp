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
#include <oneplay/scenes/Scene.h>
#include <oneplay/ui/AbsoluteLayout.h>
#include <oneplay/ui/Button.h>
#include <oneplay/ui/CheckBox.h>
#include <oneplay/ui/FlowLayout.h>
#include <oneplay/ui/Form.h>
#include <oneplay/ui/FormManager.h>
#include <oneplay/ui/Label.h>
#include <oneplay/ui/Theme.h>
#include <oneplay/ui/VerticalLayout.h>
#include <oneplay/utils/AllocationStats.h>
#include <oneplay/utils/StringUtil.h>

#include <ranges>

namespace {
    LOG_DECLARE_MODULE(Form);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    Form::~Form() {
        if (_manager)
            _manager->remove(*this);
    }

    //----------------------------------------------------------------------------
    Core::Result<FormPtr> Form::create(const std::string& url) noexcept {
        const Utils::LoadingScope loading;  // expected allocations, even in a frame
        // Load Form from .form file.
        const Core::Result<std::unique_ptr<Properties>> loaded = Properties::create(url);
        if (!loaded) {
            Log::Warning("Failed to load properties file for Form.");
            return Core::fail(loaded.error());
        }
        const std::unique_ptr<Properties>& properties = *loaded;
        // Check if the Properties is valid and has a valid namespace.
        Properties* formProperties =
            properties->getNamespace().length() > 0 ? properties.get() : properties->getNextNamespace();
        if (!formProperties || !compareNoCase(formProperties->getNamespace(), "form")) {
            Log::Warning("Invalid properties file for form: {}", url);
            return Core::fail(Core::ErrorCode::InvalidData);
        }

        auto form = std::make_shared<Form>(Core::FactoryKey<Form>{});

        // Load the form's theme style.
        ThemePtr theme = nullptr;
        Theme::Style* style = nullptr;
        if (formProperties->exists("theme")) {
            // A theme that does not load (the error is logged) leaves the form with the default one.
            if (const std::optional<std::string> themeFile = formProperties->get<FilePath>("theme"))
                theme = Theme::create(*themeFile).value_or(nullptr);
        }

        if (!theme)
            theme = Theme::getDefault();

        if (theme) {
            // Load the form's style
            const auto& styleName = formProperties->getString("style", "Form");
            style = theme->getStyle(styleName);
            if (!style)
                style = theme->getEmptyStyle();
        }

        form->_batched = formProperties->getBool("batchingEnabled", true);

        // Initialize the form and all of its child controls
        form->initialize("Form", style, formProperties);

        return form;
    }

    //----------------------------------------------------------------------------
    FormPtr Form::create(const std::string& id, Theme::Style* style, Layout::Type layoutType) noexcept {
        auto form = std::make_shared<Form>(Core::FactoryKey<Form>{});
        form->_id = id;
        form->_layout = createLayout(layoutType);
        form->initialize("Form", style, nullptr);
        return form;
    }

    //----------------------------------------------------------------------------
    void Form::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Container::initialize(typeName, style, properties);

        if (FormManager* manager = FormManager::find())
            manager->add(*this);

        // After creation, update our bounds once so code that runs immediately after form
        // creation has access to up-to-date bounds.
        if (updateBoundsInternal(Vector2::zero()))
            std::ignore = updateBoundsInternal(Vector2::zero());
    }

    //----------------------------------------------------------------------------
    Form* Form::getForm(const std::string& id) noexcept {
        FormManager* manager = FormManager::find();
        return manager ? manager->getForm(id) : nullptr;
    }

    //----------------------------------------------------------------------------
    Control* Form::getActiveControl(unsigned int touchPoint) noexcept {
        const FormManager* manager = FormManager::find();
        return manager ? manager->getActiveControl(touchPoint) : nullptr;
    }

    //----------------------------------------------------------------------------
    Control* Form::getFocusControl() noexcept {
        const FormManager* manager = FormManager::find();
        return manager ? manager->getFocusControl() : nullptr;
    }

    //----------------------------------------------------------------------------
    void Form::clearFocus() noexcept {
        if (FormManager* manager = FormManager::find())
            manager->setFocusControl(nullptr);
    }

    //----------------------------------------------------------------------------
    void Form::update(float elapsedTime) noexcept {
        Container::update(elapsedTime);

        // Do a two-pass bounds update:
        //  1. First pass updates leaf controls
        //  2. Second pass updates parent controls that depend on child sizes
        if (updateBoundsInternal(Vector2::zero()))
            std::ignore = updateBoundsInternal(Vector2::zero());
    }

    //----------------------------------------------------------------------------
    void Form::startBatch(SpriteBatch* batch) noexcept {
        // TODO (note: might want to pass a level number/depth here so that batch draw calls can be
        // sorted correctly, such as all text on top)
        if (!batch->isStarted()) {
            batch->setProjectionMatrix(_projectionMatrix);
            batch->start();

            if (_batched)
                _batches.push_back(batch);
        }
    }

    //----------------------------------------------------------------------------
    void Form::finishBatch(SpriteBatch* batch) const noexcept {
        if (!_batched)
            batch->finish();
    }

    //----------------------------------------------------------------------------
    unsigned int Form::draw(bool wireframe) noexcept {
        if (!_visible || _absoluteClipBounds.width == 0 || _absoluteClipBounds.height == 0)
            return 0;

        Game* game = Game::getInstance();

        // If we're drawing in 2D (i.e. not attached to a node), we need to clear the depth buffer
        if (_node) {
            // Drawing in 3D.
            // Setup a projection matrix for drawing the form via the node's world transform.
            Matrix world(_node->getWorldMatrix());
            world.scale(1, -1, 1);
            world.translate(0, -_absoluteClipBounds.height, 0);
            Matrix::multiply(_node->getViewProjectionMatrix(), world, &_projectionMatrix);
        } else {
            // Drawing in 2D, so we need to clear the depth buffer
            game->clear(Game::CLEAR_DEPTH, Vector4::zero(), 1, 0);

            // Setup an ortho matrix that maps to the current viewport
            const Rectangle& viewport = game->getViewport();
            _projectionMatrix = Matrix::createOrthographicOffCenter(0, viewport.width, viewport.height, 0, 0, 1);
        }

        // Draw the form
        unsigned int drawCalls = Container::draw(this, _absoluteClipBounds);

        // Flush all batches that were queued during drawing and then empty the batch list
        if (_batched) {
            unsigned int batchCount = _batches.size();
            for (size_t i = 0; i < batchCount; ++i)
                _batches[i]->finish();
            _batches.clear();
            drawCalls = batchCount;
        }
        return drawCalls;
    }

    //----------------------------------------------------------------------------
    DrawablePtr Form::cloneDrawable(NodeCloneContext& context) const noexcept {
        // A form is a tree of controls with listeners and focus state; cloning one is not supported.
        // The cloned node gets no drawable, and saying so beats a form that silently disappears.
        Log::Warning("Form '{}' is not cloned: forms cannot be cloned; create another form instead.", _id);
        return nullptr;
    }

    //----------------------------------------------------------------------------
    bool Form::projectPoint(int x, int y, Vector3* point) noexcept {
        if (!_node)
            return false;

        Scene* scene = _node->getScene();
        Camera* camera;

        if (scene && (camera = scene->getActiveCamera())) {
            // Get info about the form's position.
            Matrix m = _node->getWorldMatrix();
            Vector3 pointOnPlane(0, 0, 0);
            m.transformPoint(&pointOnPlane);

            // Unproject point into world space.
            Ray ray;
            camera->pickRay(Game::getInstance()->getViewport(), x, y, &ray);

            // Find the quad's plane.  We know its normal is the quad's forward vector.
            Vector3 normal = _node->getForwardVectorWorld().normalize();

            // To get the plane's distance from the origin, we project a point on the
            // plane onto the plane's normal vector.
            const float distance = Vector3::dot(pointOnPlane, normal);
            Plane plane(normal, -distance);

            // Check for collision with plane.
            if (const std::optional<float> collisionDistance = ray.intersects(plane)) {
                // Multiply the ray's direction vector by collision distance and add that to the ray's origin.
                point->set(ray.getOrigin() + *collisionDistance * ray.getDirection());

                // Project this point into the plane.
                std::ignore = m.invert();
                m.transformPoint(point);

                return true;
            }
        }
        return false;
    }

}  // namespace OnePlay::UI

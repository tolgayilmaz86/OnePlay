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

#include <oneplay/Base.h>
#include <oneplay/core/Factory.h>
#include <oneplay/core/Result.h>
#include <oneplay/graphics/Drawable.h>
#include <oneplay/graphics/Mesh.h>
#include <oneplay/input/Keyboard.h>
#include <oneplay/input/Mouse.h>
#include <oneplay/input/Touch.h>
#include <oneplay/scenes/Node.h>
#include <oneplay/ui/Container.h>

#include <memory>
#include <variant>

namespace OnePlay::Framework {
    class Game;
    class Platform;
}  // namespace OnePlay::Framework

namespace OnePlay::Input {
    class Gamepad;
}  // namespace OnePlay::Input

namespace OnePlay::UI {

    class FormManager;

    class Theme;
    class Form;

    /** Shared pointer type for Form. */
    using FormPtr = std::shared_ptr<Form>;

    /**
     * Defines a form that is a root container that contains zero or more controls.
     *
     * This can also be attached on a scene Node to support 3D forms.
     */
    class Form final
        : public Graphics::Drawable
        , public Container {
        friend class FormManager;
        friend class UIController;
        friend class VirtualGamepad;
        friend class Control;
        friend class Container;

    public:
        /** This drawable's type: getType() returns it, and drawableCast checks it. */
        static constexpr Type kType = Type::FORM;

        /**
         * Returns the type of this drawable.
         */
        Type getType() const noexcept override {
            return kType;
        }

        /**
         * @see Drawable::findAnimation
         */
        [[nodiscard]] Animations::Animation* findAnimation(std::string_view id) const noexcept override {
            return getAnimation(id);
        }

        /**
         * Creates a form from a .form properties file.
         *
         * @param url The URL pointing to the Properties object defining the form.
         *
         * @return The form; or an error of Properties::create, or InvalidData if the file holds no
         *         'form' namespace. The details are logged. A theme or font the form names that
         *         does not load is logged, and the form uses the default instead.
         */
        [[nodiscard]] static Core::Result<FormPtr> create(const std::string& url) noexcept;

        /**
         * Create a new Form.
         *
         * The specified style defines the visual style for the form. If nullptr is passed
         * for the style, the default UI theme is used. All controls attached to this
         * form will inherit the theme that contains the form's style.
         *
         * @param id The Form's ID.
         * @param style The Form's custom style (optional - may be nullptr).
         * @param layoutType The form's layout type (optional).
         *
         * @return The new Form.
         */
        [[nodiscard]] static FormPtr create(const std::string& id, Theme::Style* style,
                                            Layout::Type layoutType = Layout::LAYOUT_ABSOLUTE) noexcept;

        /**
         * Get a form from its ID.
         *
         * @param id The ID of the form to search for.
         *
         * @return A form with the given ID, or null if one was not found.
         */
        static Form* getForm(const std::string& id) noexcept;

        /**
         * Returns the currently active control within the UI system.
         *
         * An active control is a control that is currently pressed or hovered over. On a multi-touch
         * system, it is possible for several controls to be active at once (one for each touch point).
         * However, only a single control can have focus at once.
         *
         * @param touchIndex Optional touch point index to retrieve the active control for.
         *
         * @return The currently active control, or nullptr if no controls are currently active.
         */
        [[nodiscard]] static Control* getActiveControl(unsigned int touchIndex = 0) noexcept;

        /**
         * Returns the current control that is in focus.
         *
         * @return The current control in focus, or nullptr if no controls are in focus.
         */
        static Control* getFocusControl() noexcept;

        /**
         * Removes focus from any currently focused UI control.
         */
        static void clearFocus() noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "Form"
         */
        std::string_view getTypeName() const noexcept override {
            return "Form";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<Form>() || Container::isKindOf(type);
        }

        /**
         * @see Container#isForm()
         */
        [[nodiscard]] bool isForm() const noexcept override {
            return true;
        }

        /**
         * @see Control::update
         */
        void update(float elapsedTime) noexcept override;

        /**
         * Draws this form.
         *
         * @return The nubmer of draw calls issued to draw the form.
         */
        unsigned int draw(bool wireframe = false) noexcept override;

        /**
         * Determines whether batching is enabled for this form.
         *
         * @return True if batching is enabled for this form, false otherwise.
         */
        [[nodiscard]] bool isBatchingEnabled() const noexcept {
            return _batched;
        }

        /**
         * Turns batching on or off for this form.
         *
         * By default, forms enable batching as a way to optimize performance. However, on certain
         * complex forms that contain multiple layers of overlapping text and transparent controls,
         * batching may cause some visual artifacts due alpha blending issues. In these cases,
         * turning batching off usually fixes the issue at a slight performance cost.
         *
         * @param enabled True to enable batching (default), false otherwise.
         */
        void setBatchingEnabled(bool enabled) noexcept {
            _batched = enabled;
        }

        /**
         * Constructor.
         *
         * @param key Only Form's own factories can make it.
         */
        explicit Form(Core::FactoryKey<Form> /*key*/) noexcept {
            // A form draws with a few batches (theme, fonts); room for them up front keeps its first
            // frames from allocating.
            _batches.reserve(_kBatchCapacity);
        }

        /**
         * Destructor.
         */
        ~Form() override;

    private:
        // Container's draw(Form*, const Rectangle&) stays reachable inside Form;
        // draw(bool) above would otherwise hide it.
        using Container::draw;

        /**
         * Default constructor.
         */
        Form() = default;

        /**
         * Copy constructor.
         */
        Form(const Form& copy) noexcept;

        /**
         * Forms cannot be cloned: logs a warning and returns nullptr, so a cloned node has no form.
         *
         * @see Drawable::clone
         */
        [[nodiscard]] Graphics::DrawablePtr cloneDrawable(Scenes::NodeCloneContext& context) const noexcept override;

        /**
         * @see Control::initialize
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * Initialize a quad for this form in order to draw it in 3D.
         *
         * @param mesh The mesh to create a model from.
         */
        void initializeQuad(Graphics::Mesh* mesh) noexcept;

        /**
         * Called during drawing to prepare a sprite batch for being drawn into for this form.
         */
        void startBatch(Graphics::SpriteBatch* batch) noexcept;

        /**
         * Called during drawing to signal completion of drawing into a batch.
         */
        void finishBatch(Graphics::SpriteBatch* batch) const noexcept;

        /**
         * Unproject a point (from a mouse or touch event) into the scene and then project it onto the form.
         *
         * @param x The x coordinate of the mouse/touch point.
         * @param y The y coordinate of the mouse/touch point.
         * @param point A destination vector to populate with the projected point, in the form's plane.
         *
         * @return True if the projected point lies within the form's plane, false otherwise.
         */
        [[nodiscard]] bool projectPoint(int x, int y, Math::Vector3* point) noexcept;

        const Math::Matrix& getProjectionMatrix() const noexcept {
            return _projectionMatrix;
        }

        /** A mouse event or a touch event, which the form handles alike. */
        using PointerEvent = std::variant<Input::Mouse::MouseEvent, Input::Touch::TouchEvent>;

        Math::Matrix _projectionMatrix;  // Projection matrix to be set on SpriteBatch objects when rendering the form
        static constexpr std::size_t _kBatchCapacity = 8;
        std::vector<Graphics::SpriteBatch*> _batches{};
        bool _batched{true};
        FormManager* _manager{nullptr};  // The manager the form is in, while there is one.
    };

}  // namespace OnePlay::UI

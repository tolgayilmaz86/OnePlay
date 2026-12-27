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

#include <oneplay/framework/Game.h>
#include <oneplay/graphics/Model.h>
#include <oneplay/scenes/Scene.h>

/**
 * A scene viewer that needs no optional engine module: it builds with every ONEPLAY_<MODULE>
 * option off.
 *
 * - Left button or finger: pick a block, then drag it on a plane that faces the camera.
 * - Right button: turn the picked block, or orbit the camera when nothing is picked.
 * - Wheel: turn the picked block about the vertical axis, or zoom when nothing is picked.
 * - R resets the scene; Escape quits.
 */
class ViewerGame final : public OnePlay::Framework::Game {
public:
    ViewerGame() noexcept = default;

protected:
    void initialize() noexcept override;
    void finalize() noexcept override;
    void update(float elapsedTime) noexcept override;
    void render(float elapsedTime) noexcept override;

    void keyEvent(OnePlay::Input::Keyboard::KeyEvent evt, OnePlay::Input::Keyboard::Key key) noexcept override;
    void touchEvent(OnePlay::Input::Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept override;
    [[nodiscard]] bool mouseEvent(OnePlay::Input::Mouse::MouseEvent evt, int x, int y,
                                  int wheelDelta) noexcept override;
    void resizeEvent(unsigned int width, unsigned int height) noexcept override;

private:
    /** A block the user can pick, move and turn. */
    struct Block {
        OnePlay::Scenes::NodePtr node;
        OnePlay::Math::Vector4 color;
        OnePlay::Math::Vector3 startPosition;
    };

    /** Adds a block of the given size, color and position. */
    void addBlock(const std::string& id, const OnePlay::Math::Vector3& size, const OnePlay::Math::Vector4& color,
                  const OnePlay::Math::Vector3& position) noexcept;

    /** Creates a model of a unit cube with a lit, single-color material. */
    [[nodiscard]] OnePlay::Graphics::ModelPtr createBlockModel(const OnePlay::Math::Vector4& color) noexcept;

    /** Moves the camera to its orbit position: _yaw, _pitch and _distance around the origin. */
    void updateCamera() noexcept;

    /** Makes a ray from the camera through a point in the window. */
    [[nodiscard]] OnePlay::Graphics::Ray pickRay(int x, int y) const noexcept;

    /** Selects the block under a point in the window, if any, and starts dragging it. */
    void pick(int x, int y) noexcept;

    /** Moves the dragged block to follow a point in the window. */
    void drag(int x, int y) noexcept;

    /** Shows a block as picked or not. */
    void highlight(Block* block, bool on) noexcept;

    /** Turns the picked block about a world-space axis. */
    void turnSelected(const OnePlay::Math::Vector3& axis, OnePlay::Math::Radians angle) noexcept;

    /** Puts every block back where it started. */
    void reset() noexcept;

    [[nodiscard]] bool drawNode(OnePlay::Scenes::Node* node) noexcept;

    OnePlay::Scenes::ScenePtr _scene;
    OnePlay::Scenes::NodePtr _cameraNode;
    OnePlay::Scenes::NodePtr _lightNode;
    std::shared_ptr<OnePlay::Graphics::Mesh> _cubeMesh;
    std::vector<Block> _blocks;

    Block* _selected{nullptr};
    bool _dragging{false};
    OnePlay::Math::Vector3 _dragPlanePoint;   // A point on the drag plane, in world space.
    OnePlay::Math::Vector3 _dragPlaneNormal;  // The drag plane's normal: towards the camera.
    OnePlay::Math::Vector3 _dragOffset;       // From the point under the pointer to the block's center.

    bool _turning{false};
    int _lastX{0};
    int _lastY{0};

    float _yaw{0.0f};
    float _pitch{-0.45f};
    float _distance{14.0f};
};

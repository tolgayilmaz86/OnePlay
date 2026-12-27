#pragma once

#include <vector>

#include "FreeCamera.h"
#include "OnePlayAll.h"

/**
 * Main game class.
 */
class RacerGame : public Game {
public:
    /**
     * Constructor.
     */
    RacerGame() = default;

    /**
     * @see Game::keyEvent
     */
    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept;

    /**
     * @see Game::touchEvent
     */
    void touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept;

    /**
     * @see Game::mouseEvent
     */
    bool mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

    /**
     * @see Game::gamepadEvent
     */
    void gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) noexcept;

    /**
     * @see Game::menuEvent
     */
    void menuEvent();

    /**
     * @see Control::controlEvent
     */
    void controlEvent(Control* control, Control::Event evt) noexcept;

protected:
    /**
     * @see Game::initialize
     */
    void initialize() noexcept;

    /**
     * @see Game::finalize
     */
    void finalize() noexcept;

    /**
     * @see Game::update
     */
    void update(float elapsedTime) noexcept;

    /**
     * @see Game::render
     */
    void render(float elapsedTime) noexcept;

private:
    /**
     * Initializes the scene.
     */
    bool initializeScene(Node* node);

    /**
     * Visits the scene to build render queues for a single frame.
     */
    bool buildRenderQueues(Node* node);

    /**
     * Draws the scene.
     */
    void drawScene();

    /**
     * Draws the splash screen.
     */
    void drawSplash();

    /**
     * Reset vehicle to its initial state.
     */
    void resetToStart();

    /**
     * Upright vehicle at its current location.
     */
    void resetInPlace();

    /**
     * Generic helper function for resets.
     *
     * @param pos desired position.
     * @param rot desired rotation.
     */
    void reset(const Vector3& pos, const Quaternion& rot);

    /**
     * Indicates that the vehicle may be over-turned.
     */
    bool isUpset() const;

    ScenePtr _scene;
    FontPtr _font{nullptr};
    FormPtr _menu{nullptr};
    FormPtr _overlay{nullptr};
    PauseToken _menuPause;  // Holds the game paused while the menu shows.
    std::vector<Node*> _renderQueues[2];
    unsigned int _keyFlags{0};
    float _steering{0.0f};
    Gamepad* _gamepad{nullptr};
    Gamepad* _physicalGamepad{nullptr};
    Gamepad* _virtualGamepad{nullptr};
    AnimationClip* _virtualGamepadClip{nullptr};
    PhysicsVehicle* _carVehicle{nullptr};
    float _upsetTimer{0.0f};
    FreeCamera _freeCamera;

    // Music and Sounds
    AudioSourcePtr _backgroundMusic;
    AudioSourcePtr _engineSound;
    AudioSourcePtr _brakingSound;

    /** The connections to the controls' signals, which end with this object. */
    std::vector<ScopedConnection> _connections;
};

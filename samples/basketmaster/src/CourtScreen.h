#pragma once

#include <vector>

#include "OnePlayAll.h"

class BasketMasterGame;

/**
 * The court, where the player shoots the ball at the hoop.
 *
 * Hold gamepad button A (or Space) to charge the shot's power, and release it to shoot. Hold
 * button B (or the B key) to move the aim up or down. The farther from the hoop, the more career
 * points a basket earns, and a basket sets the hoop on fire.
 *
 * Move around the court with the joystick, by dragging the mouse, or with the keys W, A, S, D, Z
 * and X; the arrow keys turn the camera. Escape pauses the game, F1 shows the ball and camera
 * positions, and the button at the top left goes back to the menu.
 *
 * The game creates a court screen when the player presses Play and destroys it on the way back to
 * the menu, so every visit starts a new game.
 */
class CourtScreen {
public:
    /**
     * Loads the court, its music, the head-up display and the pause menu, and starts the music if
     * it is on.
     *
     * @param game The game that shows this screen.
     */
    explicit CourtScreen(BasketMasterGame& game) noexcept;

    /**
     * Stops the music and resumes the game if the pause menu paused it.
     */
    ~CourtScreen();

    /**
     * Charges and fires shots, moves the camera with the joystick and burns the fire after a basket.
     *
     * @param elapsedTime The time since the last frame, in milliseconds.
     */
    void update(float elapsedTime) noexcept;

    /**
     * Draws the court, the score, the power and aim bars, the gamepad and the menus.
     */
    void render() noexcept;

    /**
     * Handles the keys the class comment lists.
     *
     * @param evt The key event.
     * @param key The key.
     */
    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept;

    /**
     * Moves the camera while a finger drags across the screen.
     *
     * @param evt The touch event.
     * @param x The x position of the touch, in pixels.
     * @param y The y position of the touch, in pixels.
     */
    void touchEvent(Touch::TouchEvent evt, int x, int y) noexcept;

    /**
     * Moves the camera while the left mouse button drags across the screen.
     *
     * @param evt The mouse event.
     * @param x The x position of the mouse, in pixels.
     * @param y The y position of the mouse, in pixels.
     * @return true, so that the engine does not also send the event as a touch.
     */
    [[nodiscard]] bool mouseEvent(Mouse::MouseEvent evt, int x, int y) noexcept;

    /** Handles the events of the controls it listens to. */
    void controlEvent(Control* control, Control::Event evt) noexcept;

    /** Scores a shot when the ball touches the score plane on its way down. */
    void collisionEvent(PhysicsCollisionObject::CollisionEvent event,
                        const PhysicsCollisionObject::CollisionPair& collisionPair, const Vector3& contactPointA,
                        const Vector3& contactPointB) noexcept;

private:
    /**
     * Shoots the ball from the camera, through a point on the screen that the aim decides, with
     * the power charged so far.
     */
    void shoot() noexcept;

    /**
     * Puts the ball back in front of the camera. A shot that did not score costs a career point.
     */
    void resetBall() noexcept;

    /**
     * Starts the fire over the hoop after a basket. It burns longer for a longer shot.
     */
    void startFire() noexcept;

    /**
     * Puts the fire out.
     */
    void stopFire() noexcept;

    /**
     * Opens or closes the pause menu, and pauses or resumes the game with it.
     */
    void togglePause() noexcept;

    /**
     * Resets the score, the career points and the ball, and closes the pause menu.
     */
    void startNewGame() noexcept;

    /**
     * Moves or turns the camera for one of the camera keys.
     *
     * @param key The key.
     * @return true if key is a camera key.
     */
    [[nodiscard]] bool moveCameraForKey(Keyboard::Key key) noexcept;

    /**
     * Moves the camera sideways as far as a drag has gone from where it started.
     *
     * @param y The y position of the mouse or finger, in pixels.
     */
    void dragCamera(int y) noexcept;

    /**
     * Turns the camera to look at a node.
     *
     * @param target The node to look at.
     */
    void lookAt(const Node& target) noexcept;

    /**
     * Keeps the camera inside the court's bounds.
     */
    void keepCameraOnCourt() noexcept;

    /**
     * Draws a node of the court. The fire is drawn only while it burns.
     *
     * @param node The node to draw.
     * @return true, to visit all the nodes.
     */
    bool drawNode(Node* node) noexcept;

    /**
     * Draws the score, the distance to the hoop and the career points.
     */
    void drawScore() noexcept;

    /**
     * Draws the power bar and the power in per cent next to its end.
     */
    void drawPowerBar() noexcept;

    /**
     * Draws the aim bar and its marker.
     */
    void drawAimBar() noexcept;

    /**
     * Draws the ball and camera positions and the aim.
     */
    void drawPositions() noexcept;

    BasketMasterGame& _game;
    ScenePtr _scene;
    FontPtr _font;
    AudioSourcePtr _music;
    FormPtr _hud;
    FormPtr _pauseMenu;
    ImageControl* _backButton{nullptr};
    std::unique_ptr<SpriteBatch> _powerBar;
    std::unique_ptr<SpriteBatch> _aimBar;
    std::unique_ptr<SpriteBatch> _aimMarker;

    Camera* _camera{nullptr};
    Node* _ball{nullptr};
    Node* _pot{nullptr};
    Node* _scorePlane{nullptr};
    Node* _fireNode{nullptr};
    ParticleEmitter* _fire{nullptr};

    unsigned int _score{0};
    int _careerPoints{0};
    float _power{0.0f};
    float _aim{0.0f};
    float _distance{0.0f};
    float _fireTimeLeft{0.0f};
    Vector2 _dragStart;

    bool _chargingShot{false};
    bool _shotInFlight{false};
    bool _fireBurning{false};
    bool _paused{false};
    Game::PauseToken _pause;  // Holds the game paused while the pause menu shows.
    bool _dragging{false};
    bool _spaceDown{false};
    bool _bKeyDown{false};
    bool _showPositions{false};

    /** The connections to the controls' signals, which end with this object. */
    std::vector<ScopedConnection> _connections;
    /** To the score plane's collisions. */
    ScopedConnection _scorePlaneTouched;
};

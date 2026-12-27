#pragma once

#include "OnePlayAll.h"

/**
 * Spaceship game.
 */
class SpaceshipGame : public Game {
public:
    /**
     * Constructor.
     */
    SpaceshipGame();

    /**
     * Destructor.
     */
    virtual ~SpaceshipGame();

    /**
     * @see Game::keyEvent
     */
    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept;

    /**
     * @see Game::touchEvent
     */
    void touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept;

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
     * Initializes the spaceship.
     */
    void initializeSpaceship();

    /**
     * Initializes the environment including ground, roof and background.
     */
    void initializeEnvironment();

    /**
     * Initializes the material with common parameter bindings.
     *
     * @param lighting true if the material should receive lighting parameters.
     * @param specular true if the material should receive specular lighting parameters.
     */
    void initializeMaterial(Material* material, bool lighting, bool specular);

    /**
     * Handles foe collisions with the ground and roof.
     */
    void handleCollisions(float t);

    /**
     * Updates the camera based on the ships position.
     */
    void updateCamera();

    /**
     * Resets the games
     */
    void resetGame();

    /**
     * Draws the default "gameplay powered" splash screen.
     */
    void drawSplash();

    /**
     * Draws the scene
     */
    bool drawScene(Node* node, void* cookie);

    /**
     * Draws the text.
     */
    void drawText();

    // Scene variables
    ScenePtr _scene;
    Node* _cameraNode;
    Node* _shipGroupNode;
    Node* _shipNode;
    Node* _propulsionNode;
    Node* _glowNode;
    RenderState::StateBlock::Ptr _stateBlock;
    Vector3 _initialShipPos;
    Quaternion _initialShipRot;
    Vector3 _initialCameraPos;

    // Font for text rendering
    FontPtr _font;

    // Ship physics variables
    Vector2 _velocity;
    Vector2 _acceleration;
    Vector2 _force;
    float _throttle;
    float _shipTilt;

    // State variables
    bool _finished;
    double _finishedTime;
    bool _pushing;
    Vector2 _pushPoint;

    // Game time in seconds
    float _time;

    // Frequently updated material parameters
    MaterialParameter* _glowDiffuseParameter;
    MaterialParameter* _shipSpecularParameter;

    // Sounds
    AudioSourcePtr _backgroundMusic;
    AudioSourcePtr _spaceshipSound;

    bool _hitSomething;
};

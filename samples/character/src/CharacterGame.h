#pragma once

#include "OnePlayAll.h"

/**
 * This is a mesh demo game for rendering Mesh.
 */
class CharacterGame : public OnePlay::Framework::Game {
public:
    /**
     * Constructor.
     */
    CharacterGame() = default;

    /**
     * @see Game::keyEvent
     */
    void keyEvent(OnePlay::Input::Keyboard::KeyEvent evt, OnePlay::Input::Keyboard::Key key) noexcept;

    /**
     * @see Game::touchEvent
     */
    void touchEvent(OnePlay::Input::Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept;

    /**
     * @see Game::mouseEvent
     */
    bool mouseEvent(OnePlay::Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

    /**
     * @see Game::gamepadEvent
     */
    void gamepadEvent(OnePlay::Input::Gamepad::GamepadEvent evt, OnePlay::Input::Gamepad* gamepad) noexcept;

    /**
     * Called at the timed events of the jump and kick clips: kicks the ball, then cross fades back.
     */
    void animationEvent(OnePlay::Animations::AnimationClip* clip) noexcept;

    /**
     * Notes when the character touches the basketball.
     */
    void collisionEvent(OnePlay::Physics::PhysicsCollisionObject::CollisionEvent event,
                        const OnePlay::Physics::PhysicsCollisionObject::CollisionPair& collisionPair,
                        const OnePlay::Math::Vector3& contactPointA,
                        const OnePlay::Math::Vector3& contactPointB) noexcept;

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
    bool initializeScene(OnePlay::Scenes::Node* node);
    void initializeMaterial(OnePlay::Scenes::Scene* scene, OnePlay::Scenes::Node* node,
                            OnePlay::Renderer::Material* material);
    void initializeCharacter();
    void drawSplash();
    bool drawScene(OnePlay::Scenes::Node* node, bool transparent);
    void play(const char* id, bool repeat, float speed = 1.0f);
    void jump();
    void kick();
    void adjustCamera(float elapsedTime);
    bool isOnFloor() const;
    void clone();
    void grabBall();
    void releaseBall();

private:
    int _rotateX{0};
    unsigned int _keyFlags{0};
    bool _physicsDebug{false};
    bool _wireframe{false};
    bool _hasBall{false};
    bool _applyKick{false};
    bool _kicking{false};
    bool _button1Pressed{true};
    bool _button2Pressed{true};
    float _floorLevel{0.0f};

    OnePlay::UI::FontPtr _font{nullptr};
    OnePlay::Scenes::ScenePtr _scene;
    OnePlay::Physics::PhysicsCharacter* _character{nullptr};
    OnePlay::Scenes::Node* _characterNode{nullptr};
    OnePlay::Scenes::Node* _characterMeshNode{nullptr};
    OnePlay::Scenes::Node* _characterShadowNode{nullptr};
    OnePlay::Scenes::Node* _basketballNode{nullptr};
    OnePlay::Animations::Animation* _animation{nullptr};
    OnePlay::Animations::AnimationClip* _currentClip{nullptr};
    OnePlay::Animations::AnimationClip* _jumpClip{nullptr};
    OnePlay::Animations::AnimationClip* _kickClip{nullptr};
    OnePlay::Input::Gamepad* _gamepad{nullptr};
    OnePlay::Renderer::MaterialParameter* _materialParameterAlpha{nullptr};
    OnePlay::Math::Vector2 _currentDirection{OnePlay::Math::Vector2::zero()};
    OnePlay::Math::Vector3 _oldBallPosition{OnePlay::Math::Vector3::zero()};

    /** The timed events of the jump and kick clips. */
    OnePlay::Core::ScopedConnection _jumpCrossFade;
    OnePlay::Core::ScopedConnection _kickCrossFade;
    OnePlay::Core::ScopedConnection _kickStart;

    /** To the basketball's collisions. */
    OnePlay::Core::ScopedConnection _ballTouched;
};

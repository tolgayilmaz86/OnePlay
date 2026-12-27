#pragma once

#include "OnePlayAll.h"

class CourtScreen;
class MenuScreen;

/**
 * Basket Master: shoot a basketball into the hoop from anywhere on the court.
 *
 * The game has two screens, the main menu and the court. This class owns them, passes the
 * engine's events to the screen on show and keeps the settings both screens use.
 */
class BasketMasterGame : public Game {
public:
    /** The screens the game can show. */
    enum class Screen {
        MENU,
        COURT,
    };

    /**
     * Constructor.
     */
    BasketMasterGame() noexcept;

    /**
     * Destructor.
     */
    ~BasketMasterGame() override;

    /**
     * Shows a screen from the next frame on.
     *
     * The switch waits for the next frame so that a screen can ask for it from its own event
     * handler: leaving the court destroys the court screen.
     *
     * @param screen The screen to show.
     */
    void showScreen(Screen screen) noexcept;

    /**
     * Returns true if music plays.
     */
    [[nodiscard]] bool isSoundOn() const noexcept {
        return _soundOn;
    }

    /**
     * Turns the music on or off. The screen on show starts or stops its music itself.
     *
     * @param on true to play music.
     */
    void setSoundOn(bool on) noexcept {
        _soundOn = on;
    }

    /**
     * Returns true if the court shows the on-screen gamepad.
     */
    [[nodiscard]] bool isVirtualGamepadOn() const noexcept {
        return _virtualGamepadOn;
    }

    /**
     * Shows or hides the on-screen gamepad on the court.
     *
     * @param on true to show it.
     */
    void setVirtualGamepadOn(bool on) noexcept {
        _virtualGamepadOn = on;
    }

    /**
     * Returns the on-screen gamepad that game.config.yaml declares, or nullptr if it declares none.
     */
    [[nodiscard]] Gamepad* getVirtualGamepad() const noexcept;

    /**
     * Returns true if any gamepad, on-screen or physical, holds the button down.
     *
     * @param button The button to check.
     */
    [[nodiscard]] bool isGamepadButtonDown(Gamepad::ButtonMapping button) const noexcept;

    /**
     * Returns the position of the first joystick, on any gamepad, that is off centre, or zero if
     * every joystick is centred.
     */
    [[nodiscard]] Vector2 getJoystickPosition() const noexcept;

    /** @copydoc Game::keyEvent */
    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept override;

    /** @copydoc Game::touchEvent */
    void touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept override;

    /** @copydoc Game::mouseEvent */
    [[nodiscard]] bool mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept override;

protected:
    /** @copydoc Game::initialize */
    void initialize() noexcept override;

    /** @copydoc Game::finalize */
    void finalize() noexcept override;

    /** @copydoc Game::update */
    void update(float elapsedTime) noexcept override;

    /** @copydoc Game::render */
    void render(float elapsedTime) noexcept override;

private:
    /**
     * Leaves the screen on show and enters the one showScreen() asked for.
     */
    void switchScreen() noexcept;

    /**
     * Enables the on-screen gamepad's form on the court when the setting is on, and disables it
     * everywhere else, so that it takes no clicks meant for the menu.
     */
    void updateVirtualGamepad() noexcept;

    /**
     * Draws the splash screen while the game loads.
     */
    void drawSplash() noexcept;

    std::unique_ptr<MenuScreen> _menu;
    std::unique_ptr<CourtScreen> _court;
    Screen _screen{Screen::MENU};
    Screen _nextScreen{Screen::MENU};
    bool _soundOn{true};
    bool _virtualGamepadOn{true};
};

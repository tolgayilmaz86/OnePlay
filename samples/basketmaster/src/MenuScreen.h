#pragma once

#include <vector>

#include "OnePlayAll.h"

class BasketMasterGame;

/**
 * The main menu: the game's title over a background picture, and image buttons to play, to exit,
 * to turn the music on or off and to show or hide the on-screen gamepad.
 *
 * The menu lives as long as the game. hide() and show() stop and start its music.
 */
class MenuScreen {
public:
    /**
     * Loads the menu's font, music, background and buttons.
     *
     * @param game The game that shows this menu.
     */
    explicit MenuScreen(BasketMasterGame& game) noexcept;

    /**
     * Destructor.
     */
    ~MenuScreen();

    /**
     * Enables the buttons, shows the toggle buttons that match the settings and starts the music
     * if it is on.
     */
    void show() noexcept;

    /**
     * Disables the buttons and stops the music.
     */
    void hide() noexcept;

    /**
     * Draws the background, the buttons and the title.
     */
    void render() noexcept;

    /**
     * Exits the game on Escape.
     *
     * @param evt The key event.
     * @param key The key.
     */
    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept;

    /** Handles the events of the controls it listens to. */
    void controlEvent(Control* control, Control::Event evt) noexcept;

private:
    /**
     * Adds an image button to the menu's form.
     *
     * @param id The button's control ID.
     * @param imagePath The picture the button shows.
     * @return The button. The form owns it.
     */
    [[nodiscard]] ImageControl* addButton(const char* id, const char* imagePath) noexcept;

    /**
     * Shows the one button of each on/off pair that matches the settings.
     */
    void showToggleButtons() noexcept;

    /**
     * Turns the music on or off, in the settings and here.
     *
     * @param on true to play music.
     */
    void setSoundOn(bool on) noexcept;

    BasketMasterGame& _game;
    FontPtr _titleFont;
    AudioSourcePtr _music;
    std::unique_ptr<SpriteBatch> _background;
    FormPtr _form;
    ImageControl* _playButton{nullptr};
    ImageControl* _exitButton{nullptr};
    ImageControl* _soundOnButton{nullptr};
    ImageControl* _soundOffButton{nullptr};
    ImageControl* _gamepadOnButton{nullptr};
    ImageControl* _gamepadOffButton{nullptr};

    /** The connections to the controls' signals, which end with this object. */
    std::vector<ScopedConnection> _connections;
};

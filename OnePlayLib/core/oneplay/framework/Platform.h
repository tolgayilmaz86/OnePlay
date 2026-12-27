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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/input/Gesture.h>
#include <oneplay/input/Keyboard.h>
#include <oneplay/input/Mouse.h>
#include <oneplay/input/Touch.h>
#include <oneplay/math/Vector2.h>

namespace OnePlay::Framework {

    class Game;

    /** Whether the window waits for vertical sync by default. */
    inline constexpr bool kWindowVsync = true;

    /**
     * Defines a platform abstraction.
     *
     * This class has only a few public methods for creating a platform
     */
    class Platform {
    public:
        friend class Game;
        friend class Display;
        friend class ScreenDisplayer;
        friend class FileSystem;

        /**
         * Constructor.
         *
         * @param key Only Platform's own factories can make it.
         */
        Platform(Core::FactoryKey<Platform> key, Game* game) noexcept;

        /**
         * Destructor.
         */
        ~Platform();

        /**
         * Creates a platform for the specified game which it will interact with.
         *
         * @param game The game to create a platform for.
         *
         * @return The created platform interface.
         */
        [[nodiscard]] static std::unique_ptr<Platform> create(Game* game) noexcept;

        /**
         * Begins processing the platform messages.
         *
         * This method handles all OS window messages and drives the game loop.
         * It normally does not return until the application is closed.
         *
         * If a attachToWindow is passed to Platform::create the message pump will instead attach
         * to or allow the attachToWindow to drive the game loop on the platform.
         *
         * @return The platform message pump return code.
         */
        [[nodiscard]] int enterMessagePump() noexcept;

        /**
         * Swaps the frame buffer on the device.
         */
        static void swapBuffers() noexcept;

    private:
        /**
         * This method informs the platform that the game is shutting down
         * and anything platform specific should be shutdown as well or halted
         * This function is called automatically when the game shutdown function is called
         */
        static void signalShutdown() noexcept;

        /**
         * Indicates whether a programmatic exit is allowed on this platform.
         * Some platforms (eg. iOS) do not allow apps to exit programmatically.
         *
         * @return whether a programmatic exit is allowed on this platform.
         */
        [[nodiscard]] static bool canExit() noexcept;

        /**
         * Gets the display width.
         *
         * @return The display width.
         */
        [[nodiscard]] static unsigned int getDisplayWidth() noexcept;

        /**
         * Gets the display height.
         *
         * @return The display height.
         */
        [[nodiscard]] static unsigned int getDisplayHeight() noexcept;

        /**
         * Gets the absolute platform time starting from when the message pump was started.
         *
         * @return The absolute platform time. (in milliseconds)
         */
        [[nodiscard]] static double getAbsoluteTime() noexcept;

        /**
         * Sets the absolute platform time since the start of the message pump.
         *
         * @param time The time to set (in milliseconds).
         */
        static void setAbsoluteTime(double time) noexcept;

        /**
         * Gets whether vertical sync is enabled for the game display.
         *
         * @return true if vsync is enabled; false if not.
         */
        [[nodiscard]] static bool isVsync() noexcept;

        /**
         * Sets whether vertical sync is enable for the game display.
         *
         * @param enable true if vsync is enabled; false if not.
         */
        static void setVsync(bool enable) noexcept;

        /**
         * Sleeps synchronously for the given amount of time (in milliseconds).
         *
         * @param ms How long to sleep (in milliseconds).
         */
        static void sleep(long ms) noexcept;

        /**
         * Set if multi-sampling is enabled on the platform.
         *
         * @param enabled true sets multi-sampling to be enabled, false to be disabled.
         */
        static void setMultiSampling(bool enabled) noexcept;

        /**
         * Is multi-sampling mode enabled.
         */
        [[nodiscard]] static bool isMultiSampling() noexcept;

        /**
         * Set if multi-touch is enabled on the platform.
         *
         * Note that this method does nothing on platforms that do not
         * support multi-touch.
         */
        static void setMultiTouch(bool enabled) noexcept;

        /**
         * Is multi-touch mode enabled.
         */
        [[nodiscard]] static bool isMultiTouch() noexcept;

        /**
         * Whether the platform has mouse support.
         */
        [[nodiscard]] static bool hasMouse() noexcept;

        /**
         * Enables or disabled mouse capture.
         *
         * When mouse capture is enabled, the platform cursor is hidden
         * and mouse event points are delivered as position deltas instead
         * of absolute positions.
         *
         * This is useful for games that wish to provide uninhibited mouse
         * movement, such as when implementing free/mouse look in an FPS
         * game.
         *
         * Disabling mouse capture moves the mouse back to the center of the
         * screen and shows the platform cursor.
         *
         * Note that this method does nothing on platforms that do not
         * support a mouse.
         *
         * @param captured True to enable mouse capture, false to disable it.
         */
        static void setMouseCaptured(bool captured) noexcept;

        /**
         * Determines if mouse capture is currently enabled.
         */
        [[nodiscard]] static bool isMouseCaptured() noexcept;

        /**
         * Sets the visibility of the platform cursor.
         *
         * On platforms that support a visible cursor, this method
         * toggles the visibility of the cursor.
         *
         * @param visible true to show the platform cursor, false to hide it.
         */
        static void setCursorVisible(bool visible) noexcept;

        /**
         * Determines whether the platform cursor is currently visible.
         *
         * @return true if the platform cursor is visible, false otherwise.
         */
        [[nodiscard]] static bool isCursorVisible() noexcept;

        /**
         * Whether the platform has accelerometer support.
         */
        [[nodiscard]] static bool hasAccelerometer() noexcept;

        /**
         * Gets the platform accelerometer values for use as an indication of device
         * orientation. Despite its name, implementations are at liberty to combine
         * accelerometer data with data from other sensors as well, such as the gyros.
         * This method is best used to obtain an indication of device orientation; it
         * does not necessarily distinguish between acceleration and rotation rate.
         *
         * @param pitch The accelerometer pitch. Zero if hasAccelerometer() returns false.
         * @param roll The accelerometer roll. Zero if hasAccelerometer() returns false.
         */
        static void getAccelerometerValues(float* pitch, float* roll) noexcept;

        /**
         * Gets sensor values (raw), if equipped, allowing a distinction between device acceleration
         * and rotation rate. Returns zeros on platforms with no corresponding support. See also
         * hasAccelerometer() and getAccelerometerValues().
         *
         * @param accelX The x-coordinate of the raw accelerometer data.
         * @param accelY The y-coordinate of the raw accelerometer data.
         * @param accelZ The z-coordinate of the raw accelerometer data.
         * @param gyroX The x-coordinate of the raw gyroscope data.
         * @param gyroY The y-coordinate of the raw gyroscope data.
         * @param gyroZ The z-coordinate of the raw gyroscope data.
         */
        static void getSensorValues(float* accelX, float* accelY, float* accelZ, float* gyroX, float* gyroY,
                                    float* gyroZ) noexcept;

        /**
         * Gets the command line arguments.
         *
         * @param argc The number of command line arguments.
         * @param argv The array of command line arguments.
         */
        static void getArguments(int* argc, char*** argv) noexcept;

        /**
         * Shows or hides the virtual keyboard (if supported).
         *
         * @param display true when virtual keyboard needs to be displayed and false otherwise.
         */
        static void displayKeyboard(bool display) noexcept;

        /**
         * Tests if the specified gesture is supported on the platform.
         *
         * @return true if it is supported; false if not supported.
         */
        [[nodiscard]] static bool isGestureSupported(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Registers the platform for gesture recognition for the specified gesture event.
         *
         * @param evt The gesture event to register to start recognizing events for.
         */
        static void registerGesture(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Registers the platform for gesture recognition for the specified gesture event.
         *
         * @param evt The gesture event to register to start recognizing events for.
         */
        static void unregisterGesture(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Tests if the specified gesture is registered for gesture recognition for the specified gesture event
         *
         * @param evt The gesture event to register to start recognizing events for.
         */
        [[nodiscard]] static bool isGestureRegistered(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Opens an URL in an external browser, if available.
         *
         * @param url URL to be opened.
         *
         * @return True if URL was opened successfully, false otherwise.
         */
        [[nodiscard]] static bool launchURL(const std::string& url) noexcept;

        /**
         * Constructor.
         */
        Platform(const Platform& copy) noexcept;

    public:
        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void touchEventInternal(Input::Touch::TouchEvent evt, int x, int y, unsigned int contactIndex,
                                       bool actuallyMouse = false) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void keyEventInternal(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        [[nodiscard]] static bool mouseEventInternal(Input::Mouse::MouseEvent evt, int x, int y,
                                                     int wheelDelta) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void gestureSwipeEventInternal(int x, int y, int direction) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void gesturePinchEventInternal(int x, int y, float scale) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void gestureTapEventInternal(int x, int y) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void gestureLongTapEventInternal(int x, int y, float duration) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void gestureDragEventInternal(int x, int y) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void gestureDropEventInternal(int x, int y) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void resizeEventInternal(unsigned int width, unsigned int height) noexcept;

        /**
         * Displays an open or save dialog using the native platform dialog system.
         *
         * @param mode The mode of the dialog. (Ex. OPEN or SAVE)
         * @param title The title of the dialog. (Ex. Select File or Save File)
         * @param filterDescription The file filter description. (Ex. Image Files)
         * @param filterExtensions The semi-colon delimited list of filtered file extensions. (Ex. png;jpg;bmp)
         * @param initialDirectory The initial directory to open or save files from. (Ex. "res") If nullptr
         * this will use the executable directory.
         * @return The file that is opened or saved, or an empty string if canceled.
         *
         */
        [[nodiscard]] static std::string displayFileDialog(FileSystem::DialogMode mode, const std::string& title,
                                                           const std::string& filterDescription,
                                                           const std::string& filterExtensions,
                                                           const std::string& initialDirectory) noexcept;

        /**
         * Internal method used only from static code in various platform implementation.
         *
         */
        static void shutdownInternal() noexcept;

    private:
        Game* _game;  // The game this platform is interfacing with.
    };

}  // namespace OnePlay::Framework

#include <oneplay/framework/Game.h>

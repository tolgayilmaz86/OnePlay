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
#include <oneplay/core/Flags.h>
#include <oneplay/core/Signal.h>
#include <oneplay/framework/Display.h>
#include <oneplay/framework/InputDispatcher.h>
#include <oneplay/framework/Module.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/framework/Scheduler.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/input/Gamepad.h>
#include <oneplay/input/Gesture.h>
#include <oneplay/input/Keyboard.h>
#include <oneplay/input/Mouse.h>
#include <oneplay/input/Touch.h>
#include <oneplay/math/Vector4.h>
#include <oneplay/utils/AllocationStats.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace OnePlay::Framework {

    /**
     * Defines the base class your game will extend for game initialization, logic and platform delegates.
     *
     * This represents a running cross-platform game application and provides an abstraction
     * to most typical platform functionality and events.
     */
    class Game {
        friend class Platform;
        friend class InputDispatcher;

    public:
        /**
         * The game states.
         */
        enum class State : std::uint8_t {
            UNINITIALIZED = 0,
            RUNNING = 1,
            PAUSED = 2,
        };
        using enum State;

        /** The frame buffer targets to clear (see Display::ClearFlag). */
        using ClearFlag = Display::ClearFlag;
        using enum ClearFlag;

        /** A set of frame buffer targets to clear. */
        using ClearFlags = Display::ClearFlags;

        /**
         * Constructor.
         */
        Game() noexcept;

        /**
         * Destructor.
         */
        virtual ~Game();

        /**
         * Gets the single instance of the game.
         *
         * @return The single instance of the game.
         */
        [[nodiscard]] static Game* getInstance() noexcept;

        /**
         * Returns true if a game exists, for code that also runs without one, such as tools and tests.
         */
        [[nodiscard]] static bool hasInstance() noexcept;

        /**
         * Gets whether vertical sync is enabled for the game display.
         *
         * @return true if vsync is enabled; false if not.
         */
        [[nodiscard]] static bool isVsync() noexcept;

        /**
         * Sets whether vertical sync is enabled for the game display.
         *
         * @param enable true if vsync is enabled; false if not.
         */
        static void setVsync(bool enable) noexcept;

        /**
         * Gets the total absolute running time (in milliseconds) since Game::run().
         *
         * @return The total absolute running time (in milliseconds).
         */
        [[nodiscard]] static double getAbsoluteTime() noexcept;

        /**
         * Gets the total game time (in milliseconds). This is the total accumulated game time (unpaused).
         *
         * You would typically use things in your game that you want to stop when the game is paused.
         * This includes things such as game physics and animation.
         *
         * @return The total game time (in milliseconds).
         */
        [[nodiscard]] static double getGameTime() noexcept;

        /**
         * Gets the game state.
         *
         * @return The current game state.
         */
        [[nodiscard]] constexpr Game::State getState() const noexcept {
            return _state;
        }

        /**
         * Determines if the game has been initialized.
         *
         * @return true if the game initialization has completed, false otherwise.
         */
        [[nodiscard]] constexpr bool isInitialized() const noexcept {
            return _initialized;
        }

        /**
         * Returns the game configuration object.
         *
         * This method returns a Properties object containing the contents
         * of the game.config.yaml file.
         *
         * @return The game configuration Properties object.
         */
        [[nodiscard]] Scenes::Properties* getConfig() const noexcept;

        /**
         * Called to initialize the game, and begin running the game.
         *
         * @return Zero for normal termination, or non-zero if an error occurred.
         */
        [[nodiscard]] int run() noexcept;

        /**
         * Holds the game paused for as long as it lives; see pause(). Keep it as a member of the
         * object that paused the game, such as a pause menu. Destroying it, or assigning it an empty
         * token, resumes the game once every token is gone.
         */
        class [[nodiscard]] PauseToken {
        public:
            /** A token that holds no pause. */
            PauseToken() noexcept = default;

            PauseToken(PauseToken&& other) noexcept : _game(std::exchange(other._game, nullptr)) {}

            PauseToken& operator=(PauseToken&& other) noexcept {
                if (this != &other) {
                    release();
                    _game = std::exchange(other._game, nullptr);
                }
                return *this;
            }

            PauseToken(const PauseToken&) = delete;
            PauseToken& operator=(const PauseToken&) = delete;

            /** Resumes the game, unless another token still holds it paused. */
            ~PauseToken() {
                release();
            }

            /** Returns true if this token holds the game paused. */
            [[nodiscard]] explicit operator bool() const noexcept {
                return _game != nullptr;
            }

            /** Lets go of the pause now, as the destructor would. */
            void release() noexcept;

        private:
            friend class Game;

            explicit PauseToken(Game& game) noexcept : _game(&game) {}

            Game* _game{nullptr};
        };

        /**
         * Pauses the game, which stays paused until the returned token, and every other one, is
         * destroyed:
         *
         *     _pause = game->pause();  // a member of the pause menu
         *     ...
         *     _pause = {};             // resume
         *
         * A token that is not kept would resume the game at once, so ignoring it does not compile.
         * Before the game runs there is nothing to pause, and the token holds nothing.
         *
         * @return The token that holds the game paused.
         */
        [[nodiscard]] PauseToken pause() noexcept;

        /**
         * Exits the game.
         *
         * @param exitCode What the program returns, such as 1 when a test run found a problem.
         */
        void exit(int exitCode = 0) noexcept;

        /**
         * Returns what the program returns once the game has exited: the code given to exit().
         */
        [[nodiscard]] int getExitCode() const noexcept {
            return _exitCode;
        }

        /**
         * Sets what an allocation does in a frame of the running game: the frames after the first
         * few are a Utils::NoAllocationScope, and a heap allocation in one is a mistake, found with
         * the allocation statistics of debug builds (ONEPLAY_ALLOCATION_STATS). Warn by default.
         *
         * Wrap work that must allocate in a frame, such as loading a level, in a
         * Utils::AllowAllocationScope, and call restartAllocationWarmup() after it.
         *
         * @param policy Ignore, Warn (log how many, at most once a second) or Break (stop in the
         *      debugger at the allocation).
         */
        void setFrameAllocationPolicy(Utils::AllocationPolicy policy) noexcept;

        /**
         * Lets the rest of this frame and the next few frames allocate: after a level is loaded, for
         * example, the first frames that draw it allocate as they make GPU objects and caches.
         */
        void restartAllocationWarmup() noexcept;

        /**
         * Forgets the cached assets that no one holds any more: textures, effects, frame buffers,
         * and whatever the modules cache, such as fonts, themes and sounds.
         *
         * The caches hold their assets weakly, so an asset goes when its last user does, but its
         * entry, and the memory make_shared gave the asset and its reference counts together, stay
         * until the cache is walked again. Call this after unloading a scene or a level.
         */
        void purgeUnused() noexcept;

        /**
         * Platform frame delegate.
         *
         * This is called every frame from the platform.
         * This in turn calls back on the user implemented game methods: update() then render()
         */
        void frame() noexcept;

        /**
         * Gets the current frame rate.
         *
         * @return The current frame rate.
         */
        [[nodiscard]] constexpr unsigned int getFrameRate() const noexcept {
            return _frameRate;
        }

        /**
         * Gets the game window width.
         *
         * @return The game window width.
         */
        [[nodiscard]] constexpr unsigned int getWidth() const noexcept {
            return _display.getWidth();
        }

        /**
         * Gets the game window height.
         *
         * @return The game window height.
         */
        [[nodiscard]] constexpr unsigned int getHeight() const noexcept {
            return _display.getHeight();
        }

        /**
         * Gets the aspect ratio of the window. (width / height)
         *
         * @return The aspect ratio of the window, or 1 before the window has a size.
         */
        [[nodiscard]] constexpr float getAspectRatio() const noexcept {
            return _display.getAspectRatio();
        }

        /**
         * Gets the game current viewport.
         *
         * The default viewport is Rectangle(0, 0, Game::getWidth(), Game::getHeight()).
         */
        [[nodiscard]] constexpr const Graphics::Rectangle& getViewport() const noexcept {
            return _display.getViewport();
        }

        /**
         * Sets the game current viewport.
         *
         * The x, y, width and height of the viewport must all be positive.
         *
         * viewport The custom viewport to be set on the game.
         */
        void setViewport(const Graphics::Rectangle& viewport) noexcept {
            _display.setViewport(viewport);
        }

        /**
         * Clears the specified resource buffers to the specified clear values.
         *
         * @param flags The flags indicating which buffers to be cleared.
         * @param clearColor The color value to clear to when the flags includes the color buffer.
         * @param clearDepth The depth value to clear to when the flags includes the color buffer.
         * @param clearStencil The stencil value to clear to when the flags includes the color buffer.
         */
        void clear(ClearFlags flags, const Math::Vector4& clearColor, float clearDepth, int clearStencil) noexcept {
            _display.clear(flags, clearColor, clearDepth, clearStencil);
        }

        /**
         * Clears the specified resource buffers to the specified clear values.
         *
         * @param flags The flags indicating which buffers to be cleared.
         * @param red The red channel.
         * @param green The green channel.
         * @param blue The blue channel.
         * @param alpha The alpha channel.
         * @param clearDepth The depth value to clear to when the flags includes the color buffer.
         * @param clearStencil The stencil value to clear to when the flags includes the color buffer.
         */
        void clear(ClearFlags flags, float red, float green, float blue, float alpha, float clearDepth,
                   int clearStencil) noexcept;

        /**
         * Adds a module for the game to run: to initialize, update and finalize, and to offer input
         * to. The optional engine modules add theirs as they are registered (registerEngineModules).
         * Add modules before the game starts.
         */
        void addModule(std::unique_ptr<Module> module) noexcept;

        /**
         * Returns the game's module of type T, such as Physics::PhysicsController, or nullptr if the
         * build or the game has none.
         */
        template <typename T>
        [[nodiscard]] T* getModule() const noexcept {
            return static_cast<T*>(findModule(Core::typeId<T>()));
        }

        /** Returns the module with the given type identifier, or nullptr. */
        [[nodiscard]] Module* findModule(Core::TypeId typeId) const noexcept;

        /**
         * Shows or hides the virtual keyboard (if supported).
         *
         * @param display true when virtual keyboard needs to be displayed; false otherwise.
         */
        inline void displayKeyboard(bool display) noexcept {
            Platform::displayKeyboard(display);
        }

        /**
         * Keyboard callback on keyPress events.
         *
         * @param evt The key event that occurred.
         * @param key If evt is KEY_PRESS or KEY_RELEASE then key is the key code from Keyboard::Key.
         *            If evt is KEY_CHAR then key is the unicode value of the character.
         *
         * @see Keyboard::KeyEvent
         * @see Keyboard::Key
         */
        virtual void keyEvent(Input::Keyboard::KeyEvent evt, Input::Keyboard::Key key) noexcept;

        /**
         * Touch callback on touch events.
         *
         * @param evt The touch event that occurred.
         * @param x The x position of the touch in pixels. Left edge is zero.
         * @param y The y position of the touch in pixels. Top edge is zero.
         * @param contactIndex The order of occurrence for multiple touch contacts starting at zero.
         *
         * @see Touch::TouchEvent
         */
        virtual void touchEvent(Input::Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept;

        /**
         * Mouse callback on mouse events. If the game does not consume the mouse move event or left
         * mouse click event then it is interpreted as a touch event instead.
         *
         * @param evt The mouse event that occurred.
         * @param x The x position of the mouse in pixels. Left edge is zero.
         * @param y The y position of the mouse in pixels. Top edge is zero.
         * @param wheelDelta The number of mouse wheel ticks. Positive is up (forward), negative is down
         * (backward).
         *
         * @return True if the mouse event is consumed or false if it is not consumed.
         *
         * @see Mouse::MouseEvent
         */
        [[nodiscard]] virtual bool mouseEvent(Input::Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept;

        /**
         * Called when the game window has been resized.
         *
         * This method is called once the game window is created with its initial size
         * and then again any time the game window changes size.
         *
         * @param width The new game window width.
         * @param height The new game window height.
         */
        virtual void resizeEvent(unsigned int width, unsigned int height) noexcept;

        /**
         * Gets whether the current platform supports mouse input.
         *
         * @return true if a mouse is supported, false otherwise.
         */
        [[nodiscard]] inline bool hasMouse() noexcept {
            return Platform::hasMouse();
        }

        /**
         * Gets whether mouse input is currently captured.
         *
         * @return is the mouse captured.
         */
        [[nodiscard]] inline bool isMouseCaptured() noexcept {
            return Platform::isMouseCaptured();
        }

        /**
         * Enables or disables mouse capture.
         *
         * On platforms that support a mouse, when mouse capture is enabled,
         * the platform cursor will be hidden and the mouse will be warped
         * to the center of the screen. While mouse capture is enabled,
         * all mouse move events will then be delivered as deltas instead
         * of absolute positions.
         *
         * @param captured true to enable mouse capture mode, false to disable it.
         */
        inline void setMouseCaptured(bool captured) noexcept {
            Platform::setMouseCaptured(captured);
        }

        /**
         * Sets the visibility of the platform cursor.
         *
         * @param visible true to show the platform cursor, false to hide it.
         */
        inline void setCursorVisible(bool visible) noexcept {
            Display::setCursorVisible(visible);
        }

        /**
         * Determines whether the platform cursor is currently visible.
         *
         * @return true if the platform cursor is visible, false otherwise.
         */
        [[nodiscard]] inline bool isCursorVisible() noexcept {
            return Display::isCursorVisible();
        }

        /**
         * Determines whether a specified gesture event is supported.
         *
         * Use Gesture::GESTURE_ANY_SUPPORTED to test if one or more gesture events are supported.
         *
         * @param evt The gesture event to test and see if it is supported.
         * @return true if the gesture tested is supported; false if not supported.
         */
        [[nodiscard]] bool isGestureSupported(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Requests the game to register and start recognizing the specified gesture event.
         *
         * Call with Gesture::GESTURE_ANY_SUPPORTED to recognize all supported gestures.
         * Once a gesture is recognized the specific gesture event methods will
         * begin to be called.
         *
         * Registering for:
         *
         * Gesture::GESTURE_SWIPE calls gestureSwipeEvent(..)
         * Gesture::GESTURE_PINCH calls gesturePinchEvent(..)
         * Gesture::GESTURE_TAP calls gestureTapEvent(..)
         *
         * @param evt The gesture event to start recognizing for
         */
        void registerGesture(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Requests the game to unregister for and stop recognizing the specified gesture event.
         *
         * Call with Gesture::GESTURE_ANY_SUPPORTED to unregister events from all supported gestures.
         *
         * @param evt The gesture event to start recognizing for
         */
        void unregisterGesture(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Determines whether a specified gesture event is registered to receive event callbacks.
         *
         * @return true if the specified gesture event is registered; false of not registered.
         */
        [[nodiscard]] bool isGestureRegistered(Input::Gesture::GestureEvent evt) noexcept;

        /**
         * Gesture callback on Gesture::SWIPE events.
         *
         * @param x The x-coordinate of the start of the swipe.
         * @param y The y-coordinate of the start of the swipe.
         * @param direction The direction of the swipe
         *
         * @see Gesture::kSwipeDirectionUp
         * @see Gesture::kSwipeDirectionDown
         * @see Gesture::kSwipeDirectionLeft
         * @see Gesture::kSwipeDirectionRight
         */
        virtual void gestureSwipeEvent(int x, int y, int direction) noexcept;

        /**
         * Gesture callback on Gesture::PINCH events.
         *
         * @param x The centroid x-coordinate of the pinch.
         * @param y The centroid y-coordinate of the pinch.
         * @param scale The scale of the pinch.
         */
        virtual void gesturePinchEvent(int x, int y, float scale) noexcept;

        /**
         * Gesture callback on Gesture::LONG_TAP events.
         *
         * @param x The x-coordinate of the long tap.
         * @param y The y-coordinate of the long tap.
         * @param duration The duration of the long tap in ms.
         */
        virtual void gestureLongTapEvent(int x, int y, float duration) noexcept;

        /**
         * Gesture callback on Gesture::TAP events.
         *
         * @param x The x-coordinate of the tap.
         * @param y The y-coordinate of the tap.
         */
        virtual void gestureTapEvent(int x, int y) noexcept;

        /**
         * Gesture callback on Gesture::DRAG events.
         *
         * @param x The x-coordinate of the start of the drag event.
         * @param y The y-coordinate of the start of the drag event.
         */
        virtual void gestureDragEvent(int x, int y) noexcept;

        /**
         * Gesture callback on Gesture::DROP events.
         *
         * @param x The x-coordinate of the drop event.
         * @param y The y-coordinate of the drop event.
         */
        virtual void gestureDropEvent(int x, int y) noexcept;

        /**
         * Gamepad callback on gamepad events.  Override to receive Gamepad::CONNECTED_EVENT
         * and Gamepad::DISCONNECTED_EVENT, and store the Gamepad* in order to poll it from update().
         *
         * @param evt The gamepad event that occurred.
         * @param gamepad The gamepad that generated the event.
         */
        virtual void gamepadEvent(Input::Gamepad::GamepadEvent evt, Input::Gamepad* gamepad) noexcept;

        /**
         * Gets the current number of gamepads currently connected to the system.
         *
         * @return The number of gamepads currently connected to the system.
         */
        [[nodiscard]] inline unsigned int getGamepadCount() const noexcept {
            return Input::Gamepad::getGamepadCount();
        }

        /**
         * Gets the gamepad at the specified index.
         *
         * The gamepad index can change when connected and disconnected so you
         * cannot rely on this other than iterating through them all to display
         * them or poll them.
         *
         * The preferPhysical will bump over virtual gamepads if physical gamepads are
         * connected and return the request index of the first or second physcial and then
         * return back to the first virtual after.
         *
         * @param index The index of the gamepad to retrieve.
         * @param preferPhysical true if you prefer return a physical if exist; false if only virtual.
         * @return The gamepad at the specified index.
         */
        [[nodiscard]] inline Input::Gamepad* getGamepad(unsigned int index, bool preferPhysical = true) const noexcept {
            return Input::Gamepad::getGamepad(index, preferPhysical);
        }

        /**
         * Sets whether multi-sampling is to be enabled/disabled. Default is disabled.
         *
         * @param enabled true sets multi-sampling to be enabled, false to be disabled.
         */
        inline void setMultiSampling(bool enabled) noexcept {
            Display::setMultiSampling(enabled);
        }

        /**
         * Is multi-sampling enabled.
         *
         * @return true if multi-sampling is enabled.
         */
        [[nodiscard]] inline bool isMultiSampling() const noexcept {
            return Display::isMultiSampling();
        }

        /**
         * Sets multi-touch is to be enabled/disabled. Default is disabled.
         *
         * @param enabled true sets multi-touch is enabled, false to be disabled.
         */
        inline void setMultiTouch(bool enabled) noexcept {
            Platform::setMultiTouch(enabled);
        }

        /**
         * Is multi-touch mode enabled.
         *
         * @return true if multi-touch is enabled.
         */
        [[nodiscard]] inline bool isMultiTouch() const noexcept {
            return Platform::isMultiTouch();
        }

        /**
         * Whether this game is allowed to exit programmatically.
         *
         * @return true if a programmatic exit is allowed.
         */
        [[nodiscard]] inline bool canExit() const noexcept {
            return Platform::canExit();
        }

        /**
         * Whether this game has accelerometer support.
         */
        [[nodiscard]] inline bool hasAccelerometer() const noexcept {
            return Platform::hasAccelerometer();
        }

        /**
         * Gets the current accelerometer values for use as an indication of device
         * orientation. Despite its name, implementations are at liberty to combine
         * accelerometer data with data from other sensors as well, such as the gyros.
         * This method is best used to obtain an indication of device orientation; it
         * does not necessarily distinguish between acceleration and rotation rate.
         *
         * @param pitch The pitch angle returned (in degrees). Zero if hasAccelerometer() returns false.
         * @param roll The roll angle returned (in degrees). Zero if hasAccelerometer() returns false.
         */
        inline void getAccelerometerValues(float* pitch, float* roll) noexcept {
            Platform::getAccelerometerValues(pitch, roll);
        }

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
        inline void getSensorValues(float* accelX, float* accelY, float* accelZ, float* gyroX, float* gyroY,
                                    float* gyroZ) noexcept {
            return Platform::getSensorValues(accelX, accelY, accelZ, gyroX, gyroY, gyroZ);
        }

        /**
         * Gets the command line arguments.
         *
         * @param argc The number of command line arguments.
         * @param argv The array of command line arguments.
         */
        void getArguments(int* argc, char*** argv) const noexcept;

        /** The type of the game's timers (see Scheduler::TimerSignal). */
        using TimerSignal = Scheduler::TimerSignal;

        /**
         * Calls a member function of an object once, a number of game milliseconds from now, if the
         * returned connection still lives then. Game time stops while the game is paused; an offset
         * of zero calls it in the next frame. Destroying the connection cancels the timer.
         *
         *     _hideMessage = game->schedule<&Hud::hideMessage>(3000.0f, *this);  // void hideMessage(double)
         *
         * @tparam Method The member function, which takes the game time.
         * @param timeOffset The number of game milliseconds from now.
         * @param object The object to call it on.
         * @return The connection; it reports connected() until the timer fires.
         */
        template <auto Method, typename T>
        [[nodiscard]] Core::ScopedConnection schedule(float timeOffset, T& object) noexcept {
            return _scheduler.schedule<Method>(timeOffset, object);
        }

        /**
         * Calls a function without captures, with an object and the game time, once, a number of
         * game milliseconds from now. See the other schedule.
         *
         * @param timeOffset The number of game milliseconds from now.
         * @param object The object to pass to the function.
         * @param function A lambda without captures, taking the object and the game time.
         * @return The connection; destroying it cancels the timer.
         */
        template <typename T, typename F>
        [[nodiscard]] Core::ScopedConnection schedule(float timeOffset, T& object, F function) noexcept {
            return _scheduler.schedule(timeOffset, object, function);
        }

        /**
         * Cancels every scheduled timer; their connections report connected() false.
         */
        void clearSchedule() noexcept {
            _scheduler.clear();
        }

        /**
         * Returns the game's timers, which schedule() adds to.
         */
        [[nodiscard]] Scheduler& getScheduler() noexcept {
            return _scheduler;
        }

        /**
         * Returns the game's display: the window's size, the viewport, clearing, vsync.
         */
        [[nodiscard]] Display& getDisplay() noexcept {
            return _display;
        }

        /**
         * Returns what delivers input to the game and its modules. The platform sends its input
         * there; a test can too.
         */
        [[nodiscard]] InputDispatcher& getInputDispatcher() noexcept {
            return _input;
        }

        /**
         * Opens an URL in an external browser, if available.
         *
         * @param url URL to be opened.
         *
         * @return True if URL was opened successfully, false otherwise.
         */
        [[nodiscard]] inline bool launchURL(const std::string& url) const noexcept {
            return Platform::launchURL(url);
        }

    protected:
        /**
         * Initialize callback that is called just before the first frame when the game starts.
         */
        virtual void initialize() noexcept;

        /**
         * Finalize callback that is called when the game on exits.
         */
        virtual void finalize() noexcept;

        /**
         * Update callback for handling update routines.
         *
         * Called just before render, once per frame when game is running.
         * Ideal for non-render code and game logic such as input and animation.
         *
         * @param elapsedTime The elapsed game time.
         */
        virtual void update(float elapsedTime) noexcept;

        /**
         * Render callback for handling rendering routines.
         *
         * Called just after update, once per frame when game is running.
         * Ideal for all rendering code.
         *
         * @param elapsedTime The elapsed game time.
         */
        virtual void render(float elapsedTime) noexcept;

        /**
         * Renders a single frame with the given function and then swaps it to the display; useful
         * for splash screens:
         *
         *     game->renderOnce([this]() noexcept { drawSplash(); });
         *
         * @param draw The function that draws the frame.
         */
        template <std::invocable F>
        void renderOnce(F&& draw) noexcept {
            std::invoke(std::forward<F>(draw));
            Platform::swapBuffers();
        }

        /**
         * Updates the game's internal systems (audio, animation, physics) once.
         *
         * Note: This does not call the user-defined Game::update() function.
         *
         * This is useful for rendering animated splash screens.
         */
        void updateOnce() noexcept;

    private:
        /** Resumes the game once the last PauseToken is gone. */
        void resume() noexcept;

        /**
         * Constructor.
         *
         * @param copy The game to copy.
         */
        Game(const Game& copy) noexcept;

        /**
         * Starts the game.
         */
        [[nodiscard]] bool startup() noexcept;

        /**
         * Shuts down the game.
         */
        void shutdown() noexcept;

        /** Runs the timers, the updates and the rendering of a frame; frame() calls it. */
        void runFrame(double frameTime) noexcept;

        /** Logs the allocations made in frames that should make none, at most once a second. */
        void reportUnexpectedAllocations() noexcept;

        /** How many frames may allocate after the game starts or restartAllocationWarmup(). */
        static constexpr unsigned int _kAllocationWarmupFrames = 30;

        /**
         * Loads the game configuration.
         */
        void loadConfig() noexcept;

        /**
         * Keeps drawing a screen instead of the game until the given absolute time (used by
         * ScreenDisplayer). Not game time: a game paused while it loads would hold the screen for ever.
         *
         * @param draw Draws the screen. The platform swaps it to the display after each frame.
         * @param untilAbsoluteTime The absolute time, in milliseconds, at which the game takes over again.
         */
        void holdScreen(std::function<void()> draw, double untilAbsoluteTime) noexcept;

        bool _initialized{false};                   // If game has initialized yet.
        std::function<void()> _heldScreen;          // Screen drawn instead of the game, see holdScreen().
        double _heldScreenUntil{0.0};               // Absolute time at which _heldScreen stops.
        State _state{State::UNINITIALIZED};         // The game state.
        unsigned int _pausedCount{0};               // Number of times pause() has been called.
        static double _pausedTimeLast;              // The last time paused.
        static double _pausedTimeTotal;             // The total time paused.
        double _frameLastFPS{0.0};                  // The last time the frame count was updated.
        std::optional<double> _lastFrameTime;       // The game time of the last running frame, once there was one.
        std::optional<double> _lastUpdateOnceTime;  // The game time of the last updateOnce(), once there was one.
        unsigned int _frameCount{0};                // The current frame count.
        unsigned int _frameRate{0};                 // The current frame rate.
        Display _display;                           // The window's size, the viewport and clearing.
        InputDispatcher _input{*this};              // Delivers the platform's input.
        std::unique_ptr<Scenes::Properties> _properties;  // Game configuration properties object.
        std::vector<std::unique_ptr<Module>> _modules;    // The modules the game runs, in the order they update.
        Scheduler _scheduler;                             // The scheduled timers.
        Core::ScopedConnection _shutdownTimer;            // Shuts the game down in the frame after exit().
        int _exitCode{0};                                 // What the program returns; see exit().
        unsigned int _allocationWarmupFrames{0};  // Frames left that may allocate; see restartAllocationWarmup().
        std::optional<Utils::NoAllocationScope> _frameNoAllocation;  // The running frame's, after the warm-up.
        std::uint64_t _unexpectedAllocationsSeen{0};                 // AllocationStats::unexpected when last reported.
        double _unexpectedAllocationsReported{0.0};                  // The game time they were last reported.

        // Note: Do not add STL object member variables on the stack; this will cause false memory leaks to be reported.

        friend class ScreenDisplayer;
    };

}  // namespace OnePlay::Framework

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
#include <oneplay/Base.h>
#include <oneplay/GL.h>

// The web platform layer: the game runs as WebAssembly in a browser page and draws with WebGL 2
// on the page's <canvas>. The browser owns the loop: it calls one frame per display refresh.
//
// The canvas is Module.canvas, which the page passes in when it creates the module. Keyboard
// events come from the canvas, so it must be able to take focus (tabindex="0"); the page's other
// input fields keep their keys.

#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/scenes/Properties.h>

#include <emscripten.h>
#include <emscripten/heap.h>
#include <emscripten/html5.h>

namespace {
    LOG_DECLARE_MODULE(PlatformWeb);
}

using namespace OnePlay::Input;
using namespace OnePlay::Scenes;

// JavaScript helpers. Module is the running module; Module.canvas is the page's canvas.
EM_JS(void, onePlayFocusCanvas, (), { Module['canvas'].focus(); });
EM_JS(void, onePlayBlockContextMenu, (),
      { Module['canvas'].addEventListener('contextmenu', function(event) { event.preventDefault(); }); });
EM_JS(void, onePlaySetCursorVisible, (int visible), { Module['canvas'].style.cursor = visible ? 'default' : 'none'; });
EM_JS(void, onePlayOpenUrl, (const char* url), { window.open(UTF8ToString(url), '_blank'); });

namespace {
    // Emscripten resolves this target to Module.canvas.
    static constexpr auto kCanvas = "#canvas";

    static constexpr std::size_t kMaxTouchContacts = OnePlay::Input::Touch::kMaxTouchPoints;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE g_glContext = 0;
    double g_timeStart = 0.0;
    double g_timeAbsolute = 0.0;
    bool g_vsync = true;
    bool g_mouseCaptured = false;
    bool g_cursorVisible = true;
    bool g_multiSampling = false;
    bool g_multiTouch = false;
    int g_argc = 0;
    char** g_argv = nullptr;
    int g_width = 0;
    int g_height = 0;

    // The browser touch identifier held by each touch contact index; -1 means the slot is free.
    std::array<long, kMaxTouchContacts> g_touchContacts = [] {
        std::array<long, kMaxTouchContacts> contacts{};
        contacts.fill(-1);
        return contacts;
    }();

    //----------------------------------------------------------------------------
    /**
     * Sizes the canvas's drawing buffer to its size on the page, in device pixels.
     *
     * @return true if the size changed.
     */
    bool updateCanvasSize() noexcept {
        double cssWidth = 0.0;
        double cssHeight = 0.0;
        emscripten_get_element_css_size(kCanvas, &cssWidth, &cssHeight);
        const double ratio = emscripten_get_device_pixel_ratio();
        const int width = std::max(1, static_cast<int>(cssWidth * ratio + 0.5));
        const int height = std::max(1, static_cast<int>(cssHeight * ratio + 0.5));
        if (width == g_width && height == g_height)
            return false;

        emscripten_set_canvas_element_size(kCanvas, width, height);
        g_width = width;
        g_height = height;
        return true;
    }

    //----------------------------------------------------------------------------
    /** Converts a position in CSS pixels on the canvas to drawing-buffer pixels. */
    void toCanvasPixels(long cssX, long cssY, int& x, int& y) noexcept {
        double cssWidth = 1.0;
        double cssHeight = 1.0;
        emscripten_get_element_css_size(kCanvas, &cssWidth, &cssHeight);
        x = static_cast<int>(cssX * (g_width / std::max(1.0, cssWidth)));
        y = static_cast<int>(cssY * (g_height / std::max(1.0, cssHeight)));
    }

    //----------------------------------------------------------------------------
    /** Maps a browser key name (KeyboardEvent.key) that is not a single character to the engine's key. */
    OnePlay::Input::Keyboard::Key getNamedKey(const char* key, const char* code) noexcept {
        using OnePlay::Input::Keyboard;

        // Keypad keys share names with other keys, so they are told apart by KeyboardEvent.code.
        static const std::unordered_map<std::string_view, Keyboard::Key> codeMap = {
            {"NumpadAdd", Keyboard::KEY_KP_PLUS},          {"NumpadSubtract", Keyboard::KEY_KP_MINUS},
            {"NumpadMultiply", Keyboard::KEY_KP_MULTIPLY}, {"NumpadDivide", Keyboard::KEY_KP_DIVIDE},
            {"NumpadEnter", Keyboard::KEY_KP_ENTER},
        };
        if (auto it = codeMap.find(code); it != codeMap.end())
            return it->second;

        static const std::unordered_map<std::string_view, Keyboard::Key> keyMap = {
            {"Pause", Keyboard::KEY_PAUSE},
            {"ScrollLock", Keyboard::KEY_SCROLL_LOCK},
            {"PrintScreen", Keyboard::KEY_PRINT},
            {"Escape", Keyboard::KEY_ESCAPE},
            {"Backspace", Keyboard::KEY_BACKSPACE},
            {"Tab", Keyboard::KEY_TAB},
            {"Enter", Keyboard::KEY_RETURN},
            {"CapsLock", Keyboard::KEY_CAPS_LOCK},
            {"Shift", Keyboard::KEY_SHIFT},
            {"Control", Keyboard::KEY_CTRL},
            {"Alt", Keyboard::KEY_ALT},
            {"Meta", Keyboard::KEY_HYPER},
            {"ContextMenu", Keyboard::KEY_MENU},
            {"Insert", Keyboard::KEY_INSERT},
            {"Home", Keyboard::KEY_HOME},
            {"PageUp", Keyboard::KEY_PG_UP},
            {"Delete", Keyboard::KEY_DELETE},
            {"End", Keyboard::KEY_END},
            {"PageDown", Keyboard::KEY_PG_DOWN},
            {"ArrowLeft", Keyboard::KEY_LEFT_ARROW},
            {"ArrowRight", Keyboard::KEY_RIGHT_ARROW},
            {"ArrowUp", Keyboard::KEY_UP_ARROW},
            {"ArrowDown", Keyboard::KEY_DOWN_ARROW},
            {"NumLock", Keyboard::KEY_NUM_LOCK},
            {"F1", Keyboard::KEY_F1},
            {"F2", Keyboard::KEY_F2},
            {"F3", Keyboard::KEY_F3},
            {"F4", Keyboard::KEY_F4},
            {"F5", Keyboard::KEY_F5},
            {"F6", Keyboard::KEY_F6},
            {"F7", Keyboard::KEY_F7},
            {"F8", Keyboard::KEY_F8},
            {"F9", Keyboard::KEY_F9},
            {"F10", Keyboard::KEY_F10},
            {"F11", Keyboard::KEY_F11},
            {"F12", Keyboard::KEY_F12},
        };
        if (auto it = keyMap.find(key); it != keyMap.end())
            return it->second;
        return Keyboard::KEY_NONE;
    }

    //----------------------------------------------------------------------------
    /** Returns the control character that Windows' WM_CHAR sends for a key, or 0 for other keys. */
    int getControlCharacter(OnePlay::Input::Keyboard::Key key) noexcept {
        using OnePlay::Input::Keyboard;
        switch (key) {
            case Keyboard::KEY_BACKSPACE: return 0x08;
            case Keyboard::KEY_TAB: return 0x09;
            case Keyboard::KEY_RETURN:
            case Keyboard::KEY_KP_ENTER: return 0x0D;
            case Keyboard::KEY_ESCAPE: return 0x1B;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    /** Decodes one UTF-8 character. Returns 0 if text does not hold exactly one character. */
    int decodeSingleCharacter(const char* text) noexcept {
        const auto* bytes = reinterpret_cast<const unsigned char*>(text);
        int codepoint = 0;
        int length = 0;
        if (bytes[0] < 0x80) {
            codepoint = bytes[0];
            length = 1;
        } else if ((bytes[0] & 0xE0) == 0xC0) {
            codepoint = bytes[0] & 0x1F;
            length = 2;
        } else if ((bytes[0] & 0xF0) == 0xE0) {
            codepoint = bytes[0] & 0x0F;
            length = 3;
        } else if ((bytes[0] & 0xF8) == 0xF0) {
            codepoint = bytes[0] & 0x07;
            length = 4;
        } else {
            return 0;
        }

        for (int i = 1; i < length; ++i) {
            if ((bytes[i] & 0xC0) != 0x80)
                return 0;
            codepoint = (codepoint << 6) | (bytes[i] & 0x3F);
        }
        return bytes[length] == 0 ? codepoint : 0;
    }

    //----------------------------------------------------------------------------
    EM_BOOL onKey(int eventType, const EmscriptenKeyboardEvent* event, void*) noexcept {
        using OnePlay::Framework::Platform;
        using OnePlay::Input::Keyboard;

        if (!OnePlay::Framework::Game::getInstance()->isInitialized())
            return EM_FALSE;

        // A single character: KeyboardEvent.key is the character typed, already shifted.
        const int character = decodeSingleCharacter(event->key);
        const Keyboard::Key key = character >= 0x20 && character < 0x7F ? static_cast<Keyboard::Key>(character)
                                                                        : getNamedKey(event->key, event->code);

        const bool pressed = eventType == EMSCRIPTEN_EVENT_KEYDOWN;
        if (key != Keyboard::KEY_NONE)
            Platform::keyEventInternal(pressed ? Keyboard::KEY_PRESS : Keyboard::KEY_RELEASE, key);

        if (pressed && !event->ctrlKey && !event->metaKey) {
            // Text input, as Windows' WM_CHAR delivers it: the typed character, or a control character.
            if (character >= 0x20)
                Platform::keyEventInternal(Keyboard::KEY_CHAR,
                                           Keyboard::fromCharacter(static_cast<char32_t>(character)));
            else if (const int control = getControlCharacter(key))
                Platform::keyEventInternal(Keyboard::KEY_CHAR, Keyboard::fromCharacter(static_cast<char32_t>(control)));
        }

        // Keep keys the game uses from also scrolling the page or moving the focus.
        return key != Keyboard::KEY_NONE || character != 0;
    }

    //----------------------------------------------------------------------------
    EM_BOOL onMouseButton(int eventType, const EmscriptenMouseEvent* event, void*) noexcept {
        using OnePlay::Framework::Platform;
        using OnePlay::Input::Mouse;

        if (!OnePlay::Framework::Game::getInstance()->isInitialized())
            return EM_FALSE;

        int x = 0;
        int y = 0;
        toCanvasPixels(event->targetX, event->targetY, x, y);
        const bool pressed = eventType == EMSCRIPTEN_EVENT_MOUSEDOWN;

        switch (event->button) {
            case 0:
                // As on Windows: a left click the game does not consume becomes a touch.
                if (!Platform::mouseEventInternal(
                        pressed ? Mouse::MOUSE_PRESS_LEFT_BUTTON : Mouse::MOUSE_RELEASE_LEFT_BUTTON, x, y, 0)) {
                    Platform::touchEventInternal(
                        pressed ? OnePlay::Input::Touch::TOUCH_PRESS : OnePlay::Input::Touch::TOUCH_RELEASE, x, y, 0,
                        true);
                }
                break;
            case 1:
                std::ignore = Platform::mouseEventInternal(
                    pressed ? Mouse::MOUSE_PRESS_MIDDLE_BUTTON : Mouse::MOUSE_RELEASE_MIDDLE_BUTTON, x, y, 0);
                break;
            case 2:
                std::ignore = Platform::mouseEventInternal(
                    pressed ? Mouse::MOUSE_PRESS_RIGHT_BUTTON : Mouse::MOUSE_RELEASE_RIGHT_BUTTON, x, y, 0);
                break;
            default: break;
        }

        // Focus the canvas on a click, so it receives the keyboard.
        if (pressed)
            onePlayFocusCanvas();
        return EM_TRUE;
    }

    //----------------------------------------------------------------------------
    EM_BOOL onMouseMove(int, const EmscriptenMouseEvent* event, void*) noexcept {
        using OnePlay::Framework::Platform;

        if (!OnePlay::Framework::Game::getInstance()->isInitialized())
            return EM_FALSE;

        int x = 0;
        int y = 0;
        if (g_mouseCaptured) {
            // Pointer lock reports how far the mouse moved, as a captured mouse does on Windows.
            x = static_cast<int>(event->movementX);
            y = static_cast<int>(event->movementY);
        } else {
            toCanvasPixels(event->targetX, event->targetY, x, y);
        }

        if (!Platform::mouseEventInternal(OnePlay::Input::Mouse::MOUSE_MOVE, x, y, 0) && (event->buttons & 1)) {
            // Moving with the left button held is a touch move, unless the game consumed the move.
            Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_MOVE, x, y, 0, true);
        }
        return EM_TRUE;
    }

    //----------------------------------------------------------------------------
    EM_BOOL onWheel(int, const EmscriptenWheelEvent* event, void*) noexcept {
        if (!OnePlay::Framework::Game::getInstance()->isInitialized())
            return EM_FALSE;

        int x = 0;
        int y = 0;
        toCanvasPixels(event->mouse.targetX, event->mouse.targetY, x, y);

        // One notch up is +1, as on Windows; the browser reports scrolling down as positive.
        const int notches = event->deltaY < 0 ? 1 : (event->deltaY > 0 ? -1 : 0);
        std::ignore =
            OnePlay::Framework::Platform::mouseEventInternal(OnePlay::Input::Mouse::MOUSE_WHEEL, x, y, notches);
        return EM_TRUE;
    }

    //----------------------------------------------------------------------------
    /** Returns the contact index for a touch, taking a free one for a new touch. -1 if all are in use. */
    int getTouchContact(long identifier, bool allocate) noexcept {
        for (std::size_t i = 0; i < g_touchContacts.size(); ++i)
            if (g_touchContacts[i] == identifier)
                return static_cast<int>(i);

        if (!allocate)
            return -1;

        for (std::size_t i = 0; i < g_touchContacts.size(); ++i) {
            if (g_touchContacts[i] == -1) {
                g_touchContacts[i] = identifier;
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    //----------------------------------------------------------------------------
    EM_BOOL onTouch(int eventType, const EmscriptenTouchEvent* event, void*) noexcept {
        using OnePlay::Input::Touch;

        if (!OnePlay::Framework::Game::getInstance()->isInitialized())
            return EM_FALSE;

        for (int i = 0; i < event->numTouches; ++i) {
            const EmscriptenTouchPoint& point = event->touches[i];
            if (!point.isChanged)
                continue;

            int x = 0;
            int y = 0;
            toCanvasPixels(point.targetX, point.targetY, x, y);

            const bool starts = eventType == EMSCRIPTEN_EVENT_TOUCHSTART;
            const int contact = getTouchContact(point.identifier, starts);

            // Without multi-touch, only the first finger counts.
            if (contact < 0 || (!g_multiTouch && contact > 0))
                continue;

            switch (eventType) {
                case EMSCRIPTEN_EVENT_TOUCHSTART:
                    OnePlay::Framework::Platform::touchEventInternal(Touch::TOUCH_PRESS, x, y, contact);
                    break;
                case EMSCRIPTEN_EVENT_TOUCHMOVE:
                    OnePlay::Framework::Platform::touchEventInternal(Touch::TOUCH_MOVE, x, y, contact);
                    break;
                default:  // touchend, touchcancel
                    OnePlay::Framework::Platform::touchEventInternal(Touch::TOUCH_RELEASE, x, y, contact);
                    g_touchContacts[static_cast<std::size_t>(contact)] = -1;
                    break;
            }
        }

        // Handled: stops the browser from also sending emulated mouse events for the touch.
        return EM_TRUE;
    }

    //----------------------------------------------------------------------------
    /** Runs one frame; the browser calls it once per display refresh. */
    void frame(void*) noexcept {
        OnePlay::Framework::Game* game = OnePlay::Framework::Game::getInstance();
        if (game->getState() == OnePlay::Framework::Game::State::UNINITIALIZED) {
            // The game has shut down (Game::exit): stop the loop.
            emscripten_cancel_main_loop();
            return;
        }

        if (updateCanvasSize() && game->isInitialized())
            OnePlay::Framework::Platform::resizeEventInternal(static_cast<unsigned int>(g_width),
                                                              static_cast<unsigned int>(g_height));

        game->frame();
        // No swap: the browser shows the canvas when this callback returns.

        // Report when the WebAssembly memory grows. It never shrinks, so the last report is the
        // high-water mark to size MAXIMUM_MEMORY from (see OnePlayLib/CMakeLists.txt).
        static std::size_t reportedHeapSize = emscripten_get_heap_size();
        if (const std::size_t heapSize = emscripten_get_heap_size(); heapSize > reportedHeapSize) {
            OnePlay::print("WebAssembly memory grew to %zu MB\n", heapSize / (1024 * 1024));
            reportedHeapSize = heapSize;
        }
    }

}  // namespace

namespace OnePlay {

    //----------------------------------------------------------------------------
    void print(const char* format, ...) noexcept {
        // stdout goes to the browser console.
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        fflush(stdout);
    }

    //----------------------------------------------------------------------------
    void printText(const char* text) noexcept {
        // stdout goes to the browser console.
        fputs(text, stdout);
        fflush(stdout);
    }

    //----------------------------------------------------------------------------
    void debugBreak() noexcept {
#ifndef NDEBUG
        // Stops in the browser's debugger when its developer tools are open.
        emscripten_debugger();
#endif
    }

}  // namespace OnePlay

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    /** Stores main()'s arguments for Platform::getArguments (see oneplay-main-web.cpp). */
    void setPlatformArguments(int argc, char** argv) noexcept {
        g_argc = argc;
        g_argv = argv;
    }

    //----------------------------------------------------------------------------
    // Platform class
    //----------------------------------------------------------------------------
    Platform::Platform(Core::FactoryKey<Platform> /*key*/, Game* game) noexcept : _game(game) {}

    //----------------------------------------------------------------------------
    Platform::~Platform() {
        if (g_glContext) {
            emscripten_webgl_destroy_context(g_glContext);
            g_glContext = 0;
        }
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Platform> Platform::create(Game* game) noexcept {
        assert(game);

        // The page preloads the game's files into the root of the virtual file system.
        FileSystem::setResourcePath("./");

        updateCanvasSize();

        int samples = 0;
        if (game->getConfig()) {
            if (Properties* config = game->getConfig()->getNamespace("window", {.byName = true}))
                samples = config->getInt("samples");
        }

        EmscriptenWebGLContextAttributes attributes;
        emscripten_webgl_init_context_attributes(&attributes);
        attributes.majorVersion = 2;
        attributes.minorVersion = 0;
        attributes.alpha = EM_FALSE;
        attributes.depth = EM_TRUE;
        attributes.stencil = EM_TRUE;
        attributes.antialias = samples > 0 ? EM_TRUE : EM_FALSE;
        attributes.premultipliedAlpha = EM_FALSE;

        g_glContext = emscripten_webgl_create_context(kCanvas, &attributes);
        if (g_glContext <= 0) {
            Log::Error("Failed to create a WebGL 2 context (error {}).", static_cast<int>(g_glContext));
            return nullptr;
        }
        emscripten_webgl_make_context_current(g_glContext);
        g_multiSampling = attributes.antialias;

        print("WebGL: %s (%s)\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
              reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

        emscripten_set_keydown_callback(kCanvas, nullptr, EM_TRUE, onKey);
        emscripten_set_keyup_callback(kCanvas, nullptr, EM_TRUE, onKey);
        emscripten_set_mousedown_callback(kCanvas, nullptr, EM_TRUE, onMouseButton);
        emscripten_set_mouseup_callback(kCanvas, nullptr, EM_TRUE, onMouseButton);
        emscripten_set_mousemove_callback(kCanvas, nullptr, EM_TRUE, onMouseMove);
        emscripten_set_wheel_callback(kCanvas, nullptr, EM_TRUE, onWheel);
        emscripten_set_touchstart_callback(kCanvas, nullptr, EM_TRUE, onTouch);
        emscripten_set_touchmove_callback(kCanvas, nullptr, EM_TRUE, onTouch);
        emscripten_set_touchend_callback(kCanvas, nullptr, EM_TRUE, onTouch);
        emscripten_set_touchcancel_callback(kCanvas, nullptr, EM_TRUE, onTouch);

        // The right button opens the page's context menu otherwise.
        onePlayBlockContextMenu();

        return std::make_unique<Platform>(Core::FactoryKey<Platform>{}, game);
    }

    //----------------------------------------------------------------------------
    int Platform::enterMessagePump() noexcept {
        assert(_game);

        g_timeStart = emscripten_get_now();

        if (_game->getState() != Game::State::RUNNING)
            std::ignore = _game->run();

        // Hand the loop to the browser: frame() runs once per display refresh. "Simulate an infinite
        // loop" makes this call not return, so main()'s objects, including this platform, stay alive.
        emscripten_set_main_loop_arg(frame, nullptr, 0, EM_TRUE);
        return 0;
    }

    //----------------------------------------------------------------------------
    void Platform::signalShutdown() noexcept {
        // Nothing to do: frame() stops the loop once the game is uninitialized.
    }

    //----------------------------------------------------------------------------
    bool Platform::canExit() noexcept {
        return true;
    }

    //----------------------------------------------------------------------------
    unsigned int Platform::getDisplayWidth() noexcept {
        return static_cast<unsigned int>(g_width);
    }

    //----------------------------------------------------------------------------
    unsigned int Platform::getDisplayHeight() noexcept {
        return static_cast<unsigned int>(g_height);
    }

    //----------------------------------------------------------------------------
    double Platform::getAbsoluteTime() noexcept {
        g_timeAbsolute = emscripten_get_now() - g_timeStart;
        return g_timeAbsolute;
    }

    //----------------------------------------------------------------------------
    void Platform::setAbsoluteTime(double time) noexcept {
        g_timeAbsolute = time;
    }

    //----------------------------------------------------------------------------
    bool Platform::isVsync() noexcept {
        return g_vsync;
    }

    //----------------------------------------------------------------------------
    void Platform::setVsync(bool enable) noexcept {
        // The browser always draws in step with the display refresh.
    }

    //----------------------------------------------------------------------------
    void Platform::swapBuffers() noexcept {
        // The browser shows the canvas when the frame callback returns; there is nothing to swap.
    }

    //----------------------------------------------------------------------------
    void Platform::sleep(long ms) noexcept {
        // A browser page cannot sleep without freezing; the engine does not call this on the web.
    }

    //----------------------------------------------------------------------------
    void Platform::setMultiSampling(bool enabled) noexcept {
        // WebGL fixes antialiasing when the context is created ("samples" in game.config.yaml).
    }

    //----------------------------------------------------------------------------
    bool Platform::isMultiSampling() noexcept {
        return g_multiSampling;
    }

    //----------------------------------------------------------------------------
    void Platform::setMultiTouch(bool enabled) noexcept {
        g_multiTouch = enabled;
    }

    //----------------------------------------------------------------------------
    bool Platform::isMultiTouch() noexcept {
        return g_multiTouch;
    }

    //----------------------------------------------------------------------------
    bool Platform::hasAccelerometer() noexcept {
        return false;
    }

    //----------------------------------------------------------------------------
    void Platform::getAccelerometerValues(float* pitch, float* roll) noexcept {
        assert(pitch);
        assert(roll);

        *pitch = 0;
        *roll = 0;
    }

    //----------------------------------------------------------------------------
    void Platform::getSensorValues(float* accelX, float* accelY, float* accelZ, float* gyroX, float* gyroY,
                                   float* gyroZ) noexcept {
        if (accelX)
            *accelX = 0;
        if (accelY)
            *accelY = 0;
        if (accelZ)
            *accelZ = 0;
        if (gyroX)
            *gyroX = 0;
        if (gyroY)
            *gyroY = 0;
        if (gyroZ)
            *gyroZ = 0;
    }

    //----------------------------------------------------------------------------
    void Platform::getArguments(int* argc, char*** argv) noexcept {
        if (argc)
            *argc = g_argc;
        if (argv)
            *argv = g_argv;
    }

    //----------------------------------------------------------------------------
    bool Platform::hasMouse() noexcept {
        return true;
    }

    //----------------------------------------------------------------------------
    void Platform::setMouseCaptured(bool captured) noexcept {
        if (captured == g_mouseCaptured)
            return;

        // Browsers only grant pointer lock during a user action, such as a click. Deferring the
        // request lets Emscripten make it from the next such action.
        const EMSCRIPTEN_RESULT result =
            captured ? emscripten_request_pointerlock(kCanvas, EM_TRUE) : emscripten_exit_pointerlock();
        if (result == EMSCRIPTEN_RESULT_SUCCESS || result == EMSCRIPTEN_RESULT_DEFERRED)
            g_mouseCaptured = captured;
    }

    //----------------------------------------------------------------------------
    bool Platform::isMouseCaptured() noexcept {
        return g_mouseCaptured;
    }

    //----------------------------------------------------------------------------
    void Platform::setCursorVisible(bool visible) noexcept {
        if (visible == g_cursorVisible)
            return;

        onePlaySetCursorVisible(visible);
        g_cursorVisible = visible;
    }

    //----------------------------------------------------------------------------
    bool Platform::isCursorVisible() noexcept {
        return g_cursorVisible;
    }

    //----------------------------------------------------------------------------
    void Platform::displayKeyboard(bool display) noexcept {
        // The page decides about on-screen keyboards.
    }

    //----------------------------------------------------------------------------
    bool Platform::isGestureSupported(Gesture::GestureEvent evt) noexcept {
        return false;
    }

    //----------------------------------------------------------------------------
    void Platform::registerGesture(Gesture::GestureEvent evt) noexcept {}

    //----------------------------------------------------------------------------
    void Platform::unregisterGesture(Gesture::GestureEvent evt) noexcept {}

    //----------------------------------------------------------------------------
    bool Platform::isGestureRegistered(Gesture::GestureEvent evt) noexcept {
        return false;
    }

    //----------------------------------------------------------------------------
    void Platform::shutdownInternal() noexcept {
        Game::getInstance()->shutdown();
    }

    //----------------------------------------------------------------------------
    bool Platform::launchURL(const std::string& url) noexcept {
        if (url.empty())
            return false;
        onePlayOpenUrl(url.c_str());
        return true;
    }

    //----------------------------------------------------------------------------
    std::string Platform::displayFileDialog(FileSystem::DialogMode mode, const std::string& title,
                                            const std::string& filterDescription, const std::string& filterExtensions,
                                            const std::string& initialDirectory) noexcept {
        // A web page cannot show a file dialog and wait for the answer.
        Log::Warning("File dialogs are not available on this platform.");
        return {};
    }

}  // namespace OnePlay::Framework

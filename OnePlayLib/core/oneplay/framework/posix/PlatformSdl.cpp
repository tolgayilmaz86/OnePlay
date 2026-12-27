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

// The POSIX platform layer: SDL3 provides the window, the OpenGL context and all input.
// SDL picks X11, Wayland or KMSDRM (no desktop, as on a Raspberry Pi) when the program starts.

#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/scenes/Properties.h>

#include <csignal>
#include <fstream>

#include <SDL3/SDL.h>

namespace {
    LOG_DECLARE_MODULE(PlatformSdl);
}

using namespace OnePlay::Input;

namespace {
    // Window defaults, the same as on Windows.
    static constexpr int kDefaultResolutionX = 1024;
    static constexpr int kDefaultResolutionY = 768;
    static constexpr int kDefaultColorChannelSize = 8;
    static constexpr int kDefaultDepthBufferSize = 24;
    static constexpr int kDefaultStencilBufferSize = 8;

    // The most touch points tracked at once. Touch contact indexes run from 0 to this minus one.
    static constexpr std::size_t kMaxTouchContacts = OnePlay::Input::Touch::kMaxTouchPoints;

    SDL_Window* g_window = nullptr;
    SDL_GLContext g_glContext = nullptr;
    Uint64 g_timeStartNs = 0;
    double g_timeAbsolute = 0.0;
    bool g_vsync = OnePlay::Framework::kWindowVsync;
    bool g_mouseCaptured = false;
    bool g_cursorVisible = true;
    bool g_multiSampling = false;
    bool g_multiTouch = false;
    int g_argc = 0;
    char** g_argv = nullptr;

    // The SDL finger ID held by each touch contact index; 0 means the slot is free.
    std::array<SDL_FingerID, kMaxTouchContacts> g_touchContacts{};

    //----------------------------------------------------------------------------
    /** Settings read from the "window" section of game.config. */
    struct WindowSettings {
        std::string title;
        int x{0};
        int y{0};
        int width{0};
        int height{0};
        bool fullscreen{false};
        bool resizable{false};
        int samples{0};
    };

    //----------------------------------------------------------------------------
    WindowSettings loadWindowSettings(const OnePlay::Framework::Game* game) noexcept {
        WindowSettings settings;

        OnePlay::Scenes::Properties* config =
            game->getConfig() ? game->getConfig()->getNamespace("window", {.byName = true}) : nullptr;
        if (config) {
            settings.title = config->getString("title");
            settings.fullscreen = config->getBool("fullscreen");
            settings.resizable = config->getBool("resizable");
            settings.samples = config->getInt("samples");
            settings.x = config->getInt("x");
            settings.y = config->getInt("y");
            settings.width = config->getInt("width");
            settings.height = config->getInt("height");
        }

        // A full-screen window without a size takes the size of the display.
        if (settings.fullscreen && settings.width == 0 && settings.height == 0) {
            if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())) {
                settings.width = mode->w;
                settings.height = mode->h;
            }
        }

        if (settings.width == 0)
            settings.width = kDefaultResolutionX;
        if (settings.height == 0)
            settings.height = kDefaultResolutionY;
        return settings;
    }

    //----------------------------------------------------------------------------
    /** Sets the OpenGL attributes that SDL uses when it creates the window and context. */
    void setGLAttributes(int samples) noexcept {
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, kDefaultColorChannelSize);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, kDefaultColorChannelSize);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, kDefaultColorChannelSize);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, kDefaultColorChannelSize);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, kDefaultDepthBufferSize);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, kDefaultStencilBufferSize);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

#ifdef OPENGL_ES
        // OpenGL ES 3.0: the same feature set as WebGL 2, so this build shows what the browser will do.
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
        // The shaders are GLSL 1.x without a #version line, so they need a compatibility context.
        // With no version requested, the driver returns the newest compatibility context it has.
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
#endif

        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 0 ? 1 : 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);
    }

    //----------------------------------------------------------------------------
    /** Creates the window and its OpenGL context. Falls back to fewer samples if the driver refuses. */
    [[nodiscard]] bool createWindowAndContext(const WindowSettings& settings) noexcept {
        SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN;
        if (settings.fullscreen)
            flags |= SDL_WINDOW_FULLSCREEN;
        if (settings.resizable)
            flags |= SDL_WINDOW_RESIZABLE;

        for (int samples = settings.samples; samples >= 0; samples = samples > 1 ? samples / 2 : -1) {
            setGLAttributes(samples);
            g_window = SDL_CreateWindow(settings.title.c_str(), settings.width, settings.height, flags);
            if (g_window) {
                g_glContext = SDL_GL_CreateContext(g_window);
                if (g_glContext) {
                    g_multiSampling = samples > 0;
                    break;
                }
                SDL_DestroyWindow(g_window);
                g_window = nullptr;
            }
            if (samples == 0)
                break;
        }

        if (!g_window || !g_glContext) {
            Log::Error("Failed to create an OpenGL window: {}", SDL_GetError());
            return false;
        }

        if (settings.x != 0 || settings.y != 0)
            SDL_SetWindowPosition(g_window, settings.x, settings.y);
        else
            SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

        SDL_ShowWindow(g_window);
        return true;
    }

    //----------------------------------------------------------------------------
    /** Loads the OpenGL entry points with GLEW. OpenGL ES needs no loader: libGLESv2 exports them. */
    [[nodiscard]] bool initializeGL() noexcept {
#ifndef OPENGL_ES
        const GLenum result = glewInit();

        // glewInit loads the OpenGL functions first and checks GLX afterwards. Under Wayland (EGL)
        // there is no GLX display, but the OpenGL functions are loaded and usable.
        if (result != GLEW_OK && result != GLEW_ERROR_NO_GLX_DISPLAY) {
            Log::Error("Failed to initialize GLEW: {}", reinterpret_cast<const char*>(glewGetErrorString(result)));
            return false;
        }
#endif

        OnePlay::print("OpenGL %s (%s)\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                       reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
        return true;
    }

    //----------------------------------------------------------------------------
    /**
     * Maps an SDL key to the engine's key.
     *
     * @param key The SDL key code. For printable keys it is the unshifted character of the layout.
     * @param shifted Whether to return the shifted variant, such as '!' for '1' or 'A' for 'a'.
     */
    OnePlay::Input::Keyboard::Key getKey(SDL_Keycode key, bool shifted) noexcept {
        using OnePlay::Input::Keyboard;

        struct KeyMapping {
            Keyboard::Key unshifted;
            Keyboard::Key shifted;
        };

        static const std::unordered_map<SDL_Keycode, KeyMapping> keyMap = {
            // Control keys
            {SDLK_PAUSE, {Keyboard::KEY_PAUSE, Keyboard::KEY_PAUSE}},
            {SDLK_SCROLLLOCK, {Keyboard::KEY_SCROLL_LOCK, Keyboard::KEY_SCROLL_LOCK}},
            {SDLK_PRINTSCREEN, {Keyboard::KEY_PRINT, Keyboard::KEY_PRINT}},
            {SDLK_SYSREQ, {Keyboard::KEY_SYSREQ, Keyboard::KEY_SYSREQ}},
            {SDLK_ESCAPE, {Keyboard::KEY_ESCAPE, Keyboard::KEY_ESCAPE}},
            {SDLK_BACKSPACE, {Keyboard::KEY_BACKSPACE, Keyboard::KEY_BACKSPACE}},
            {SDLK_TAB, {Keyboard::KEY_TAB, Keyboard::KEY_BACK_TAB}},
            {SDLK_RETURN, {Keyboard::KEY_RETURN, Keyboard::KEY_RETURN}},
            {SDLK_CAPSLOCK, {Keyboard::KEY_CAPS_LOCK, Keyboard::KEY_CAPS_LOCK}},
            {SDLK_LSHIFT, {Keyboard::KEY_SHIFT, Keyboard::KEY_SHIFT}},
            {SDLK_RSHIFT, {Keyboard::KEY_SHIFT, Keyboard::KEY_SHIFT}},
            {SDLK_LCTRL, {Keyboard::KEY_CTRL, Keyboard::KEY_CTRL}},
            {SDLK_RCTRL, {Keyboard::KEY_CTRL, Keyboard::KEY_CTRL}},
            {SDLK_LALT, {Keyboard::KEY_ALT, Keyboard::KEY_ALT}},
            {SDLK_RALT, {Keyboard::KEY_ALT, Keyboard::KEY_ALT}},
            {SDLK_LGUI, {Keyboard::KEY_HYPER, Keyboard::KEY_HYPER}},
            {SDLK_RGUI, {Keyboard::KEY_HYPER, Keyboard::KEY_HYPER}},
            {SDLK_APPLICATION, {Keyboard::KEY_MENU, Keyboard::KEY_MENU}},
            {SDLK_AC_SEARCH, {Keyboard::KEY_SEARCH, Keyboard::KEY_SEARCH}},

            // Navigation keys
            {SDLK_INSERT, {Keyboard::KEY_INSERT, Keyboard::KEY_INSERT}},
            {SDLK_HOME, {Keyboard::KEY_HOME, Keyboard::KEY_HOME}},
            {SDLK_PAGEUP, {Keyboard::KEY_PG_UP, Keyboard::KEY_PG_UP}},
            {SDLK_DELETE, {Keyboard::KEY_DELETE, Keyboard::KEY_DELETE}},
            {SDLK_END, {Keyboard::KEY_END, Keyboard::KEY_END}},
            {SDLK_PAGEDOWN, {Keyboard::KEY_PG_DOWN, Keyboard::KEY_PG_DOWN}},
            {SDLK_LEFT, {Keyboard::KEY_LEFT_ARROW, Keyboard::KEY_LEFT_ARROW}},
            {SDLK_RIGHT, {Keyboard::KEY_RIGHT_ARROW, Keyboard::KEY_RIGHT_ARROW}},
            {SDLK_UP, {Keyboard::KEY_UP_ARROW, Keyboard::KEY_UP_ARROW}},
            {SDLK_DOWN, {Keyboard::KEY_DOWN_ARROW, Keyboard::KEY_DOWN_ARROW}},

            // Numeric keypad
            {SDLK_NUMLOCKCLEAR, {Keyboard::KEY_NUM_LOCK, Keyboard::KEY_NUM_LOCK}},
            {SDLK_KP_PLUS, {Keyboard::KEY_KP_PLUS, Keyboard::KEY_KP_PLUS}},
            {SDLK_KP_MINUS, {Keyboard::KEY_KP_MINUS, Keyboard::KEY_KP_MINUS}},
            {SDLK_KP_MULTIPLY, {Keyboard::KEY_KP_MULTIPLY, Keyboard::KEY_KP_MULTIPLY}},
            {SDLK_KP_DIVIDE, {Keyboard::KEY_KP_DIVIDE, Keyboard::KEY_KP_DIVIDE}},
            {SDLK_KP_ENTER, {Keyboard::KEY_KP_ENTER, Keyboard::KEY_KP_ENTER}},
            {SDLK_KP_7, {Keyboard::KEY_KP_HOME, Keyboard::KEY_KP_HOME}},
            {SDLK_KP_8, {Keyboard::KEY_KP_UP, Keyboard::KEY_KP_UP}},
            {SDLK_KP_9, {Keyboard::KEY_KP_PG_UP, Keyboard::KEY_KP_PG_UP}},
            {SDLK_KP_4, {Keyboard::KEY_KP_LEFT, Keyboard::KEY_KP_LEFT}},
            {SDLK_KP_5, {Keyboard::KEY_KP_FIVE, Keyboard::KEY_KP_FIVE}},
            {SDLK_KP_6, {Keyboard::KEY_KP_RIGHT, Keyboard::KEY_KP_RIGHT}},
            {SDLK_KP_1, {Keyboard::KEY_KP_END, Keyboard::KEY_KP_END}},
            {SDLK_KP_2, {Keyboard::KEY_KP_DOWN, Keyboard::KEY_KP_DOWN}},
            {SDLK_KP_3, {Keyboard::KEY_KP_PG_DOWN, Keyboard::KEY_KP_PG_DOWN}},
            {SDLK_KP_0, {Keyboard::KEY_KP_INSERT, Keyboard::KEY_KP_INSERT}},
            {SDLK_KP_PERIOD, {Keyboard::KEY_KP_DELETE, Keyboard::KEY_KP_DELETE}},

            // Function keys
            {SDLK_F1, {Keyboard::KEY_F1, Keyboard::KEY_F1}},
            {SDLK_F2, {Keyboard::KEY_F2, Keyboard::KEY_F2}},
            {SDLK_F3, {Keyboard::KEY_F3, Keyboard::KEY_F3}},
            {SDLK_F4, {Keyboard::KEY_F4, Keyboard::KEY_F4}},
            {SDLK_F5, {Keyboard::KEY_F5, Keyboard::KEY_F5}},
            {SDLK_F6, {Keyboard::KEY_F6, Keyboard::KEY_F6}},
            {SDLK_F7, {Keyboard::KEY_F7, Keyboard::KEY_F7}},
            {SDLK_F8, {Keyboard::KEY_F8, Keyboard::KEY_F8}},
            {SDLK_F9, {Keyboard::KEY_F9, Keyboard::KEY_F9}},
            {SDLK_F10, {Keyboard::KEY_F10, Keyboard::KEY_F10}},
            {SDLK_F11, {Keyboard::KEY_F11, Keyboard::KEY_F11}},
            {SDLK_F12, {Keyboard::KEY_F12, Keyboard::KEY_F12}},

            {SDLK_SPACE, {Keyboard::KEY_SPACE, Keyboard::KEY_SPACE}},

            // Number row, with the US layout's shifted symbols
            {SDLK_0, {Keyboard::KEY_ZERO, Keyboard::KEY_RIGHT_PARENTHESIS}},
            {SDLK_1, {Keyboard::KEY_ONE, Keyboard::KEY_EXCLAM}},
            {SDLK_2, {Keyboard::KEY_TWO, Keyboard::KEY_AT}},
            {SDLK_3, {Keyboard::KEY_THREE, Keyboard::KEY_NUMBER}},
            {SDLK_4, {Keyboard::KEY_FOUR, Keyboard::KEY_DOLLAR}},
            {SDLK_5, {Keyboard::KEY_FIVE, Keyboard::KEY_PERCENT}},
            {SDLK_6, {Keyboard::KEY_SIX, Keyboard::KEY_CIRCUMFLEX}},
            {SDLK_7, {Keyboard::KEY_SEVEN, Keyboard::KEY_AMPERSAND}},
            {SDLK_8, {Keyboard::KEY_EIGHT, Keyboard::KEY_ASTERISK}},
            {SDLK_9, {Keyboard::KEY_NINE, Keyboard::KEY_LEFT_PARENTHESIS}},

            // Punctuation, with the US layout's shifted symbols
            {SDLK_EQUALS, {Keyboard::KEY_EQUAL, Keyboard::KEY_PLUS}},
            {SDLK_COMMA, {Keyboard::KEY_COMMA, Keyboard::KEY_LESS_THAN}},
            {SDLK_MINUS, {Keyboard::KEY_MINUS, Keyboard::KEY_UNDERSCORE}},
            {SDLK_PERIOD, {Keyboard::KEY_PERIOD, Keyboard::KEY_GREATER_THAN}},
            {SDLK_SEMICOLON, {Keyboard::KEY_SEMICOLON, Keyboard::KEY_COLON}},
            {SDLK_SLASH, {Keyboard::KEY_SLASH, Keyboard::KEY_QUESTION}},
            {SDLK_GRAVE, {Keyboard::KEY_GRAVE, Keyboard::KEY_TILDE}},
            {SDLK_LEFTBRACKET, {Keyboard::KEY_LEFT_BRACKET, Keyboard::KEY_LEFT_BRACE}},
            {SDLK_BACKSLASH, {Keyboard::KEY_BACK_SLASH, Keyboard::KEY_BAR}},
            {SDLK_RIGHTBRACKET, {Keyboard::KEY_RIGHT_BRACKET, Keyboard::KEY_RIGHT_BRACE}},
            {SDLK_APOSTROPHE, {Keyboard::KEY_APOSTROPHE, Keyboard::KEY_QUOTE}},
        };

        // Letters: SDL reports them lower case, from SDLK_A ('a') to SDLK_Z ('z').
        if (key >= SDLK_A && key <= SDLK_Z) {
            const int offset = static_cast<int>(key - SDLK_A);
            return static_cast<Keyboard::Key>(
                OnePlay::toUnderlying(shifted ? Keyboard::KEY_CAPITAL_A : Keyboard::KEY_A) + offset);
        }

        if (auto it = keyMap.find(key); it != keyMap.end())
            return shifted ? it->second.shifted : it->second.unshifted;

        return Keyboard::KEY_NONE;
    }

    //----------------------------------------------------------------------------
    /**
     * Returns the control character that Windows' WM_CHAR sends for a key, or 0 for other keys.
     * SDL's text input has no control characters, but TextBox relies on them.
     */
    int getControlCharacter(SDL_Keycode key) noexcept {
        switch (key) {
            case SDLK_BACKSPACE: return 0x08;
            case SDLK_TAB: return 0x09;
            case SDLK_RETURN:
            case SDLK_KP_ENTER: return 0x0D;
            case SDLK_ESCAPE: return 0x1B;
            default: return 0;
        }
    }

    //----------------------------------------------------------------------------
    /** Sends one KEY_CHAR event per Unicode character in UTF-8 text. */
    void sendTextInput(const char* text) noexcept {
        const char* next = text;
        while (*next != '\0') {
            const Uint32 codepoint = SDL_StepUTF8(&next, nullptr);
            if (codepoint == 0)
                break;
            OnePlay::Framework::Platform::keyEventInternal(OnePlay::Input::Keyboard::KEY_CHAR,
                                                           OnePlay::Input::Keyboard::fromCharacter(codepoint));
        }
    }

    //----------------------------------------------------------------------------
    /** Returns the contact index for a finger, taking a free one for a new finger. -1 if all are in use. */
    int getTouchContact(SDL_FingerID finger, bool allocate) noexcept {
        for (std::size_t i = 0; i < g_touchContacts.size(); ++i)
            if (g_touchContacts[i] == finger)
                return static_cast<int>(i);

        if (!allocate)
            return -1;

        for (std::size_t i = 0; i < g_touchContacts.size(); ++i) {
            if (g_touchContacts[i] == 0) {
                g_touchContacts[i] = finger;
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    //----------------------------------------------------------------------------
    void handleTouchEvent(const SDL_TouchFingerEvent& finger, Uint32 type) noexcept {
        int width = 0;
        int height = 0;
        SDL_GetWindowSizeInPixels(g_window, &width, &height);
        const int x = static_cast<int>(finger.x * width);
        const int y = static_cast<int>(finger.y * height);

        switch (type) {
            case SDL_EVENT_FINGER_DOWN: {
                const int contact = getTouchContact(finger.fingerID, true);
                if (contact >= 0)
                    OnePlay::Framework::Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_PRESS, x, y, contact);
                break;
            }
            case SDL_EVENT_FINGER_MOTION: {
                const int contact = getTouchContact(finger.fingerID, false);
                if (contact >= 0)
                    OnePlay::Framework::Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_MOVE, x, y, contact);
                break;
            }
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED: {
                const int contact = getTouchContact(finger.fingerID, false);
                if (contact >= 0) {
                    OnePlay::Framework::Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_RELEASE, x, y,
                                                                     contact);
                    g_touchContacts[static_cast<std::size_t>(contact)] = 0;
                }
                break;
            }
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void handleMouseButton(const SDL_MouseButtonEvent& button, bool pressed) noexcept {
        using OnePlay::Framework::Platform;
        using OnePlay::Input::Mouse;

        const int x = static_cast<int>(button.x);
        const int y = static_cast<int>(button.y);

        switch (button.button) {
            case SDL_BUTTON_LEFT:
                // As on Windows: a left click the game does not consume becomes a touch.
                if (!Platform::mouseEventInternal(
                        pressed ? Mouse::MOUSE_PRESS_LEFT_BUTTON : Mouse::MOUSE_RELEASE_LEFT_BUTTON, x, y, 0)) {
                    Platform::touchEventInternal(
                        pressed ? OnePlay::Input::Touch::TOUCH_PRESS : OnePlay::Input::Touch::TOUCH_RELEASE, x, y, 0,
                        true);
                }
                break;
            case SDL_BUTTON_RIGHT:
                std::ignore = Platform::mouseEventInternal(
                    pressed ? Mouse::MOUSE_PRESS_RIGHT_BUTTON : Mouse::MOUSE_RELEASE_RIGHT_BUTTON, x, y, 0);
                break;
            case SDL_BUTTON_MIDDLE:
                std::ignore = Platform::mouseEventInternal(
                    pressed ? Mouse::MOUSE_PRESS_MIDDLE_BUTTON : Mouse::MOUSE_RELEASE_MIDDLE_BUTTON, x, y, 0);
                break;
            default: break;
        }
    }

    //----------------------------------------------------------------------------
    void handleMouseMotion(const SDL_MouseMotionEvent& motion) noexcept {
        using OnePlay::Framework::Platform;

        // A captured mouse reports how far it moved, as on Windows.
        const int x = static_cast<int>(g_mouseCaptured ? motion.xrel : motion.x);
        const int y = static_cast<int>(g_mouseCaptured ? motion.yrel : motion.y);

        if (!Platform::mouseEventInternal(OnePlay::Input::Mouse::MOUSE_MOVE, x, y, 0) &&
            (motion.state & SDL_BUTTON_LMASK)) {
            // Moving with the left button held is a touch move, unless the game consumed the move.
            Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_MOVE, x, y, 0, true);
        }
    }

    //----------------------------------------------------------------------------
    /**
     * Handles one SDL event.
     *
     * @return false once the user has asked to quit.
     */
    bool handleEvent(const SDL_Event& event) noexcept {
        using OnePlay::Framework::Platform;
        using OnePlay::Input::Keyboard;

        // Like Windows, ignore input until the game has initialized.
        const bool initialized = OnePlay::Framework::Game::getInstance()->isInitialized();

        switch (event.type) {
            case SDL_EVENT_QUIT:
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED: Platform::shutdownInternal(); return false;

            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                if (initialized)
                    Platform::resizeEventInternal(static_cast<unsigned int>(event.window.data1),
                                                  static_cast<unsigned int>(event.window.data2));
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                // With multi-touch on, fingers arrive as touch events; skip the mouse copies SDL makes.
                if (initialized && !(g_multiTouch && event.button.which == SDL_TOUCH_MOUSEID))
                    handleMouseButton(event.button, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
                break;

            case SDL_EVENT_MOUSE_MOTION:
                if (initialized && !(g_multiTouch && event.motion.which == SDL_TOUCH_MOUSEID))
                    handleMouseMotion(event.motion);
                break;

            case SDL_EVENT_MOUSE_WHEEL:
                if (initialized)
                    std::ignore = Platform::mouseEventInternal(
                        OnePlay::Input::Mouse::MOUSE_WHEEL, static_cast<int>(event.wheel.mouse_x),
                        static_cast<int>(event.wheel.mouse_y), event.wheel.integer_y);
                break;

            case SDL_EVENT_FINGER_DOWN:
            case SDL_EVENT_FINGER_MOTION:
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                if (initialized && g_multiTouch)
                    handleTouchEvent(event.tfinger, event.type);
                break;

            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP: {
                if (!initialized)
                    break;

                const bool pressed = event.type == SDL_EVENT_KEY_DOWN;
                const bool shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;
                const bool caps = (event.key.mod & SDL_KMOD_CAPS) != 0;
                const bool letter = event.key.key >= SDLK_A && event.key.key <= SDLK_Z;

                Platform::keyEventInternal(pressed ? Keyboard::KEY_PRESS : Keyboard::KEY_RELEASE,
                                           getKey(event.key.key, letter ? shift != caps : shift));

                if (pressed)
                    if (const int control = getControlCharacter(event.key.key))
                        Platform::keyEventInternal(Keyboard::KEY_CHAR,
                                                   Keyboard::fromCharacter(static_cast<char32_t>(control)));
                break;
            }

            case SDL_EVENT_TEXT_INPUT:
                if (initialized)
                    sendTextInput(event.text.text);
                break;

            default: break;
        }
        return true;
    }

    //----------------------------------------------------------------------------
    /** Returns true if a debugger such as gdb is attached to this process. */
    [[maybe_unused]] bool isDebuggerAttached() noexcept {
        std::ifstream status("/proc/self/status");
        std::string line;
        while (std::getline(status, line)) {
            if (line.rfind("TracerPid:", 0) == 0)
                return std::atoi(line.c_str() + 10) != 0;
        }
        return false;
    }

}  // namespace

namespace OnePlay {

    //----------------------------------------------------------------------------
    void print(const char* format, ...) noexcept {
        va_list args;
        va_start(args, format);
        vfprintf(stderr, format, args);
        va_end(args);
    }

    //----------------------------------------------------------------------------
    void printText(const char* text) noexcept {
        fputs(text, stderr);
    }

    //----------------------------------------------------------------------------
    void debugBreak() noexcept {
#ifndef NDEBUG
        // Without a debugger, SIGTRAP would end the process before Log::Fatal's assert reports.
        if (isDebuggerAttached())
            std::raise(SIGTRAP);
#endif
    }

}  // namespace OnePlay

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    /** Stores main()'s arguments for Platform::getArguments (see oneplay-main-posix.cpp). */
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
            SDL_GL_DestroyContext(g_glContext);
            g_glContext = nullptr;
        }
        if (g_window) {
            SDL_DestroyWindow(g_window);
            g_window = nullptr;
        }
        SDL_Quit();
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Platform> Platform::create(Game* game) noexcept {
        assert(game);

        FileSystem::setResourcePath("./");

        if (!SDL_Init(SDL_INIT_VIDEO)) {
            Log::Error("Failed to initialize SDL: {}", SDL_GetError());
            return nullptr;
        }

        // On any failure below, the platform is deleted (which shuts SDL down) and nullptr goes back
        // to the caller, which ends the program with an error code.
        auto platform = std::make_unique<Platform>(Core::FactoryKey<Platform>{}, game);

        if (!createWindowAndContext(loadWindowSettings(game)))
            return nullptr;
        if (!initializeGL())
            return nullptr;

        setVsync(g_vsync);
        SDL_StartTextInput(g_window);

        return platform;
    }

    //----------------------------------------------------------------------------
    int Platform::enterMessagePump() noexcept {
        assert(_game);

        g_timeStartNs = SDL_GetTicksNS();

        // Show a cleared window straight away.
        swapBuffers();

        // Start the game if not already running.
        if (_game->getState() != Game::State::RUNNING)
            std::ignore = _game->run();

        while (_game->getState() != Game::State::UNINITIALIZED) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (!handleEvent(event))
                    return 0;
            }

            _game->frame();
            swapBuffers();
        }

        return _game->getExitCode();
    }

    //----------------------------------------------------------------------------
    void Platform::signalShutdown() noexcept {
        // Nothing to do: the message pump stops once the game is uninitialized.
    }

    //----------------------------------------------------------------------------
    bool Platform::canExit() noexcept {
        return true;
    }

    //----------------------------------------------------------------------------
    unsigned int Platform::getDisplayWidth() noexcept {
        int width = 0;
        SDL_GetWindowSizeInPixels(g_window, &width, nullptr);
        return static_cast<unsigned int>(width);
    }

    //----------------------------------------------------------------------------
    unsigned int Platform::getDisplayHeight() noexcept {
        int height = 0;
        SDL_GetWindowSizeInPixels(g_window, nullptr, &height);
        return static_cast<unsigned int>(height);
    }

    //----------------------------------------------------------------------------
    double Platform::getAbsoluteTime() noexcept {
        g_timeAbsolute = static_cast<double>(SDL_GetTicksNS() - g_timeStartNs) / SDL_NS_PER_MS;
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
        g_vsync = SDL_GL_SetSwapInterval(enable ? 1 : 0) && enable;
    }

    //----------------------------------------------------------------------------
    void Platform::swapBuffers() noexcept {
        if (g_window)
            SDL_GL_SwapWindow(g_window);
    }

    //----------------------------------------------------------------------------
    void Platform::sleep(long ms) noexcept {
        SDL_Delay(static_cast<Uint32>(ms));
    }

    //----------------------------------------------------------------------------
    void Platform::setMultiSampling(bool enabled) noexcept {
        if (enabled == g_multiSampling)
            return;

#ifdef OPENGL_ES
        // OpenGL ES cannot switch multisampling: a surface with samples always uses them.
        return;
#else
        if (enabled)
            glEnable(GL_MULTISAMPLE);
        else
            glDisable(GL_MULTISAMPLE);

        g_multiSampling = enabled;
#endif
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

        // Relative mode hides the cursor and reports movement instead of positions.
        if (SDL_SetWindowRelativeMouseMode(g_window, captured))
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

        if (visible)
            SDL_ShowCursor();
        else
            SDL_HideCursor();
        g_cursorVisible = visible;
    }

    //----------------------------------------------------------------------------
    bool Platform::isCursorVisible() noexcept {
        return g_cursorVisible;
    }

    //----------------------------------------------------------------------------
    void Platform::displayKeyboard(bool display) noexcept {
        // Text input stays on for the whole run; SDL shows an on-screen keyboard where one exists.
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
        return !url.empty() && SDL_OpenURL(url.c_str());
    }

    //----------------------------------------------------------------------------
    std::string Platform::displayFileDialog(FileSystem::DialogMode mode, const std::string& title,
                                            const std::string& filterDescription, const std::string& filterExtensions,
                                            const std::string& initialDirectory) noexcept {
        // SDL3 only has asynchronous file dialogs, and this call must return the chosen file.
        Log::Warning("File dialogs are not available on this platform.");
        return {};
    }

}  // namespace OnePlay::Framework

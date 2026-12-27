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
#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/math/Vector2.h>
#include <oneplay/scenes/Properties.h>

#include <Windows.h>
#include <Commdlg.h>
#include <GL/wglew.h>
#include <shellapi.h>
#include <windowsx.h>

namespace {
    LOG_DECLARE_MODULE(PlatformWindows);
}

using namespace OnePlay::Framework;
using namespace OnePlay::Input;

// Window defaults
static constexpr auto kDefaultResolutionX = 1024;
static constexpr auto kDefaultResolutionY = 768;
static constexpr auto kDefaultColorBufferSize = 32;
static constexpr auto kDefaultDepthBufferSize = 24;
static constexpr auto kDefaultStencilBufferSize = 8;

static double g_timeTicksPerMillis;
static double g_timeStart;
static double g_timeAbsolute;
static bool g_vsync = OnePlay::Framework::kWindowVsync;
static HINSTANCE g_hinstance = 0;
static HWND g_hwnd = 0;
static HDC g_hdc = 0;
static HGLRC g_hrc = 0;
static bool g_mouseCaptured = false;
static POINT g_mouseCapturePoint = {0, 0};
static bool g_multiSampling = false;
static bool g_cursorVisible = true;

namespace {
    static constexpr int kShellExecuteSuccessThreshold = 32;
    static constexpr int kMouseWheelDeltaDivisor = 120;
    static constexpr int kOpenGLMajorVersion = 3;
    static constexpr int kOpenGLMinorVersion = 1;
    // Resource ID of the application icon; res/icon.rc embeds res/icon.ico under this ID.
    static constexpr WORD kAppIconId = 1;

    struct WindowCreationParams {
        RECT rect;
        std::wstring windowName;
        bool fullscreen;
        bool resizable;
        int samples;
    };

    //----------------------------------------------------------------------------
    /**
     * @brief Creates a native Windows window using the provided creation parameters, obtains its device
     * context, and centers the window on the screen.
     * @param params Pointer to a WindowCreationParams structure with optional settings (windowName,
     * rect, fullscreen, resizable). If null, default values are used.
     * @param hwnd Output pointer that receives the created window handle (HWND). On failure the value
     * may be nullptr.
     * @param hdc Output pointer that receives the window's device context (HDC). On failure the value
     * may be nullptr.
     * @return True if the window was created and its device context obtained successfully; false if
     * creation or device context acquisition failed.
     */
    [[nodiscard]] bool createWindow(WindowCreationParams* params, HWND* hwnd, HDC* hdc) noexcept {
        bool fullscreen = false;
        bool resizable = false;
        RECT rect = {CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT};
        std::wstring windowName;
        if (params) {
            windowName = params->windowName;
            memcpy(&rect, &params->rect, sizeof(RECT));
            fullscreen = params->fullscreen;
            resizable = params->resizable;
        }

        // Set the window style.
        DWORD style, styleEx;
        if (fullscreen) {
            style = WS_POPUP;
            styleEx = WS_EX_APPWINDOW;
        } else {
            if (resizable)
                style = WS_OVERLAPPEDWINDOW;
            else
                style = WS_POPUP | WS_BORDER | WS_CAPTION | WS_SYSMENU;
            styleEx = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE;
        }
        style |= WS_CLIPCHILDREN | WS_CLIPSIBLINGS;

        // Adjust the window rectangle so the client size is the requested size.
        AdjustWindowRectEx(&rect, style, FALSE, styleEx);

        // Create the native Windows window.
        *hwnd = CreateWindowEx(styleEx, L"OnePlay", windowName.c_str(), style, 0, 0, rect.right - rect.left,
                               rect.bottom - rect.top, nullptr, nullptr, g_hinstance, nullptr);
        if (*hwnd == nullptr) {
            Log::Error("Failed to create window.");
            return false;
        }

        // Get the drawing context.
        *hdc = GetDC(*hwnd);
        if (*hdc == nullptr) {
            Log::Error("Failed to get device context.");
            return false;
        }

        // Center the window
        GetWindowRect(*hwnd, &rect);
        const int screenX = (GetSystemMetrics(SM_CXSCREEN) - rect.right) / 2;
        const int screenY = (GetSystemMetrics(SM_CYSCREEN) - rect.bottom) / 2;
        SetWindowPos(*hwnd, *hwnd, screenX, screenY, -1, -1, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

        return true;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Initializes OpenGL for the application by creating a temporary window/context to initialize GLEW,
              selecting a suitable pixel format (optionally with multisampling), creating the final OpenGL context
              (attempting a modern context via WGL extensions and falling back to the temporary context), enabling
              vertical sync if available, and patching framebuffer functions when only EXT variants are present.
     * @param params Optional pointer to WindowCreationParams. If non-null, this function will use the provided
    parameters (e.g., sample count) and create windows/contexts according to them. If null, the function uses existing
    global window/DC handles (g_hwnd, g_hdc).
     * @return true if OpenGL was successfully initialized and a usable context/window was created or configured;
               false on failure (errors are logged and temporary resources are cleaned up).

    //----------------------------------------------------------------------------
     */
    [[nodiscard]] bool initializeGL(WindowCreationParams* params) noexcept {
        // Create a temporary window and context to we can initialize GLEW and get access
        // to additional OpenGL extension functions. This is a neccessary evil since the
        // function for querying GL extensions is a GL extension itself.
        HWND hwnd = nullptr;
        HDC hdc = nullptr;

        if (params) {
            if (!createWindow(params, &hwnd, &hdc))
                return false;
        } else {
            hwnd = g_hwnd;
            hdc = g_hdc;
        }

        PIXELFORMATDESCRIPTOR pfd;
        memset(&pfd, 0, sizeof(PIXELFORMATDESCRIPTOR));
        pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DOUBLEBUFFER | PFD_SUPPORT_OPENGL | PFD_DRAW_TO_WINDOW;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = kDefaultColorBufferSize;
        pfd.cDepthBits = kDefaultDepthBufferSize;
        pfd.cStencilBits = kDefaultStencilBufferSize;
        pfd.iLayerType = PFD_MAIN_PLANE;

        int pixelFormat = ChoosePixelFormat(hdc, &pfd);
        if (pixelFormat == 0) {
            DestroyWindow(hwnd);
            Log::Error("Failed to choose a pixel format.");
            return false;
        }

        if (!SetPixelFormat(hdc, pixelFormat, &pfd)) {
            DestroyWindow(hwnd);
            Log::Error("Failed to set the pixel format.");
            return false;
        }

        HGLRC tempContext = wglCreateContext(hdc);
        if (!tempContext) {
            DestroyWindow(hwnd);
            Log::Error("Failed to create temporary context for initialization.");
            return false;
        }
        wglMakeCurrent(hdc, tempContext);

        // Initialize GLEW
        if (GLEW_OK != glewInit()) {
            wglDeleteContext(tempContext);
            DestroyWindow(hwnd);
            Log::Error("Failed to initialize GLEW.");
            return false;
        }

        if (wglChoosePixelFormatARB && wglCreateContextAttribsARB) {
            // Choose pixel format using wglChoosePixelFormatARB, which allows us to specify
            // additional attributes such as multisampling.
            //
            // Note: Keep multisampling attributes at the start of the attribute lists since code below
            // assumes they are array elements 0 through 3.
            int attribList[] = {WGL_SAMPLES_ARB,
                                params ? params->samples : 0,
                                WGL_SAMPLE_BUFFERS_ARB,
                                params ? (params->samples > 0 ? 1 : 0) : 0,
                                WGL_DRAW_TO_WINDOW_ARB,
                                GL_TRUE,
                                WGL_SUPPORT_OPENGL_ARB,
                                GL_TRUE,
                                WGL_DOUBLE_BUFFER_ARB,
                                GL_TRUE,
                                WGL_PIXEL_TYPE_ARB,
                                WGL_TYPE_RGBA_ARB,
                                WGL_COLOR_BITS_ARB,
                                kDefaultColorBufferSize,
                                WGL_DEPTH_BITS_ARB,
                                kDefaultDepthBufferSize,
                                WGL_STENCIL_BITS_ARB,
                                kDefaultStencilBufferSize,
                                0};
            g_multiSampling = params && params->samples > 0;

            UINT numFormats;
            if (!wglChoosePixelFormatARB(hdc, attribList, nullptr, 1, &pixelFormat, &numFormats) || numFormats == 0) {
                bool valid = false;
                if (params && params->samples > 0) {
                    Log::Warning(
                        "Failed to choose pixel format with WGL_SAMPLES_ARB == {}. Attempting "
                        "to "
                        "fallback to lower samples setting.",
                        params->samples);
                    while (params->samples > 0) {
                        params->samples /= 2;
                        attribList[1] = params->samples;
                        attribList[3] = params->samples > 0 ? 1 : 0;
                        if (wglChoosePixelFormatARB(hdc, attribList, nullptr, 1, &pixelFormat, &numFormats) &&
                            numFormats > 0) {
                            valid = true;
                            Log::Warning("Found pixel format with WGL_SAMPLES_ARB == {}.", params->samples);
                            break;
                        }
                    }

                    g_multiSampling = params->samples > 0;
                }

                if (!valid) {
                    wglDeleteContext(tempContext);
                    DestroyWindow(hwnd);
                    Log::Error("Failed to choose a pixel format.");
                    return false;
                }
            }

            // Create new/final window if needed
            if (params) {
                DestroyWindow(hwnd);
                hwnd = nullptr;
                hdc = nullptr;

                if (!createWindow(params, &g_hwnd, &g_hdc)) {
                    wglDeleteContext(tempContext);
                    return false;
                }
            }

            // Set final pixel format for window
            if (!SetPixelFormat(g_hdc, pixelFormat, &pfd)) {
                Log::Error("Failed to set the pixel format: {}.", (int)GetLastError());
                return false;
            }

            // Create our new GL context
            int attribs[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, kOpenGLMajorVersion, WGL_CONTEXT_MINOR_VERSION_ARB,
                             kOpenGLMinorVersion, 0};

            if (!(g_hrc = wglCreateContextAttribsARB(g_hdc, 0, attribs))) {
                wglDeleteContext(tempContext);
                Log::Error("Failed to create OpenGL context.");
                return false;
            }

            // Delete the old/temporary context and window
            wglDeleteContext(tempContext);

            // Make the new context current
            if (!wglMakeCurrent(g_hdc, g_hrc) || !g_hrc) {
                Log::Error("Failed to make the window current.");
                return false;
            }
        } else  // fallback to OpenGL 2.0 if wglChoosePixelFormatARB or wglCreateContextAttribsARB is nullptr.
        {
            // Context is already here, just use it.
            g_hrc = tempContext;
            g_hwnd = hwnd;
            g_hdc = hdc;
        }

        // Vertical sync.
        if (wglSwapIntervalEXT)
            wglSwapIntervalEXT(g_vsync ? 1 : 0);
        else
            g_vsync = false;

        // Some old graphics cards support EXT_framebuffer_object instead of ARB_framebuffer_object.
        // Patch ARB_framebuffer_object functions to EXT_framebuffer_object ones since semantic is same.
        if (!GLEW_ARB_framebuffer_object && GLEW_EXT_framebuffer_object) {
            glBindFramebuffer = glBindFramebufferEXT;
            glBindRenderbuffer = glBindRenderbufferEXT;
            glBlitFramebuffer = glBlitFramebufferEXT;
            glCheckFramebufferStatus = glCheckFramebufferStatusEXT;
            glDeleteFramebuffers = glDeleteFramebuffersEXT;
            glDeleteRenderbuffers = glDeleteRenderbuffersEXT;
            glFramebufferRenderbuffer = glFramebufferRenderbufferEXT;
            glFramebufferTexture1D = glFramebufferTexture1DEXT;
            glFramebufferTexture2D = glFramebufferTexture2DEXT;
            glFramebufferTexture3D = glFramebufferTexture3DEXT;
            glFramebufferTextureLayer = glFramebufferTextureLayerEXT;
            glGenFramebuffers = glGenFramebuffersEXT;
            glGenRenderbuffers = glGenRenderbuffersEXT;
            glGenerateMipmap = glGenerateMipmapEXT;
            glGetFramebufferAttachmentParameteriv = glGetFramebufferAttachmentParameterivEXT;
            glGetRenderbufferParameteriv = glGetRenderbufferParameterivEXT;
            glIsFramebuffer = glIsFramebufferEXT;
            glIsRenderbuffer = glIsRenderbufferEXT;
            glRenderbufferStorage = glRenderbufferStorageEXT;
            glRenderbufferStorageMultisample = glRenderbufferStorageMultisampleEXT;
        }

        // Show the window
        return ShowWindow(g_hwnd, SW_SHOW) == 0;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Maps a Win32 virtual-key code and shift state to a OnePlay::Input::Keyboard::Key value.
     * @param win32KeyCode The Win32 virtual-key code (WPARAM) to translate.
     * @param shiftDown True if the Shift key is currently pressed; affects keys that have shifted
     * variants (e.g., digits vs. symbols, letter case).
     * @return The corresponding OnePlay::Input::Keyboard::Key value for the given key code and shift state.
     * Unhandled or unknown key codes may produce an unspecified result.
     */
    OnePlay::Input::Keyboard::Key getKey(const WPARAM win32KeyCode, bool shiftDown) noexcept {
        // Structure to hold both shifted and unshifted key mappings
        struct KeyMapping {
            Keyboard::Key unshifted;
            Keyboard::Key shifted;

            explicit KeyMapping(Keyboard::Key key) : unshifted(key), shifted(key) {}

            KeyMapping(Keyboard::Key unshifted, Keyboard::Key shifted) : unshifted(unshifted), shifted(shifted) {}
        };

        // Static map initialized once
        static const std::unordered_map<WPARAM, KeyMapping> keyMap = {
            // Function and control keys (no shift variant)
            {VK_PAUSE, KeyMapping(Keyboard::KEY_PAUSE)},
            {VK_SCROLL, KeyMapping(Keyboard::KEY_SCROLL_LOCK)},
            {VK_PRINT, KeyMapping(Keyboard::KEY_PRINT)},
            {VK_ESCAPE, KeyMapping(Keyboard::KEY_ESCAPE)},
            {VK_BACK, KeyMapping(Keyboard::KEY_BACKSPACE)},
            {VK_F16, KeyMapping(Keyboard::KEY_BACKSPACE)},  // CTRL + BACKSPACE
            {VK_TAB, KeyMapping(Keyboard::KEY_TAB, Keyboard::KEY_BACK_TAB)},
            {VK_RETURN, KeyMapping(Keyboard::KEY_RETURN)},
            {VK_CAPITAL, KeyMapping(Keyboard::KEY_CAPS_LOCK)},
            {VK_SHIFT, KeyMapping(Keyboard::KEY_SHIFT)},
            {VK_CONTROL, KeyMapping(Keyboard::KEY_CTRL)},
            {VK_MENU, KeyMapping(Keyboard::KEY_ALT)},
            {VK_APPS, KeyMapping(Keyboard::KEY_MENU)},
            {VK_LSHIFT, KeyMapping(Keyboard::KEY_SHIFT)},
            {VK_RSHIFT, KeyMapping(Keyboard::KEY_SHIFT)},
            {VK_LCONTROL, KeyMapping(Keyboard::KEY_CTRL)},
            {VK_RCONTROL, KeyMapping(Keyboard::KEY_CTRL)},
            {VK_LMENU, KeyMapping(Keyboard::KEY_ALT)},
            {VK_RMENU, KeyMapping(Keyboard::KEY_ALT)},
            {VK_LWIN, KeyMapping(Keyboard::KEY_HYPER)},
            {VK_RWIN, KeyMapping(Keyboard::KEY_HYPER)},
            {VK_BROWSER_SEARCH, KeyMapping(Keyboard::KEY_SEARCH)},

            // Navigation keys
            {VK_INSERT, KeyMapping(Keyboard::KEY_INSERT)},
            {VK_HOME, KeyMapping(Keyboard::KEY_HOME)},
            {VK_PRIOR, KeyMapping(Keyboard::KEY_PG_UP)},
            {VK_DELETE, KeyMapping(Keyboard::KEY_DELETE)},
            {VK_END, KeyMapping(Keyboard::KEY_END)},
            {VK_NEXT, KeyMapping(Keyboard::KEY_PG_DOWN)},
            {VK_LEFT, KeyMapping(Keyboard::KEY_LEFT_ARROW)},
            {VK_RIGHT, KeyMapping(Keyboard::KEY_RIGHT_ARROW)},
            {VK_UP, KeyMapping(Keyboard::KEY_UP_ARROW)},
            {VK_DOWN, KeyMapping(Keyboard::KEY_DOWN_ARROW)},

            // Numpad keys
            {VK_NUMLOCK, KeyMapping(Keyboard::KEY_NUM_LOCK)},
            {VK_ADD, KeyMapping(Keyboard::KEY_KP_PLUS)},
            {VK_SUBTRACT, KeyMapping(Keyboard::KEY_KP_MINUS)},
            {VK_MULTIPLY, KeyMapping(Keyboard::KEY_KP_MULTIPLY)},
            {VK_DIVIDE, KeyMapping(Keyboard::KEY_KP_DIVIDE)},
            {VK_NUMPAD7, KeyMapping(Keyboard::KEY_KP_HOME)},
            {VK_NUMPAD8, KeyMapping(Keyboard::KEY_KP_UP)},
            {VK_NUMPAD9, KeyMapping(Keyboard::KEY_KP_PG_UP)},
            {VK_NUMPAD4, KeyMapping(Keyboard::KEY_KP_LEFT)},
            {VK_NUMPAD5, KeyMapping(Keyboard::KEY_KP_FIVE)},
            {VK_NUMPAD6, KeyMapping(Keyboard::KEY_KP_RIGHT)},
            {VK_NUMPAD1, KeyMapping(Keyboard::KEY_KP_END)},
            {VK_NUMPAD2, KeyMapping(Keyboard::KEY_KP_DOWN)},
            {VK_NUMPAD3, KeyMapping(Keyboard::KEY_KP_PG_DOWN)},
            {VK_NUMPAD0, KeyMapping(Keyboard::KEY_KP_INSERT)},
            {VK_DECIMAL, KeyMapping(Keyboard::KEY_KP_DELETE)},

            // Function keys
            {VK_F1, KeyMapping(Keyboard::KEY_F1)},
            {VK_F2, KeyMapping(Keyboard::KEY_F2)},
            {VK_F3, KeyMapping(Keyboard::KEY_F3)},
            {VK_F4, KeyMapping(Keyboard::KEY_F4)},
            {VK_F5, KeyMapping(Keyboard::KEY_F5)},
            {VK_F6, KeyMapping(Keyboard::KEY_F6)},
            {VK_F7, KeyMapping(Keyboard::KEY_F7)},
            {VK_F8, KeyMapping(Keyboard::KEY_F8)},
            {VK_F9, KeyMapping(Keyboard::KEY_F9)},
            {VK_F10, KeyMapping(Keyboard::KEY_F10)},
            {VK_F11, KeyMapping(Keyboard::KEY_F11)},
            {VK_F12, KeyMapping(Keyboard::KEY_F12)},

            // Space
            {VK_SPACE, KeyMapping(Keyboard::KEY_SPACE)},

            // Number row (with shift variants)
            {0x30, KeyMapping(Keyboard::KEY_ZERO, Keyboard::KEY_RIGHT_PARENTHESIS)},
            {0x31, KeyMapping(Keyboard::KEY_ONE, Keyboard::KEY_EXCLAM)},
            {0x32, KeyMapping(Keyboard::KEY_TWO, Keyboard::KEY_AT)},
            {0x33, KeyMapping(Keyboard::KEY_THREE, Keyboard::KEY_NUMBER)},
            {0x34, KeyMapping(Keyboard::KEY_FOUR, Keyboard::KEY_DOLLAR)},
            {0x35, KeyMapping(Keyboard::KEY_FIVE, Keyboard::KEY_PERCENT)},
            {0x36, KeyMapping(Keyboard::KEY_SIX, Keyboard::KEY_CIRCUMFLEX)},
            {0x37, KeyMapping(Keyboard::KEY_SEVEN, Keyboard::KEY_AMPERSAND)},
            {0x38, KeyMapping(Keyboard::KEY_EIGHT, Keyboard::KEY_ASTERISK)},
            {0x39, KeyMapping(Keyboard::KEY_NINE, Keyboard::KEY_LEFT_PARENTHESIS)},

            // Punctuation (with shift variants)
            {VK_OEM_PLUS, KeyMapping(Keyboard::KEY_PLUS, Keyboard::KEY_EQUAL)},
            {VK_OEM_COMMA, KeyMapping(Keyboard::KEY_COMMA, Keyboard::KEY_LESS_THAN)},
            {VK_OEM_MINUS, KeyMapping(Keyboard::KEY_MINUS, Keyboard::KEY_UNDERSCORE)},
            {VK_OEM_PERIOD, KeyMapping(Keyboard::KEY_PERIOD, Keyboard::KEY_GREATER_THAN)},
            {VK_OEM_1, KeyMapping(Keyboard::KEY_SEMICOLON, Keyboard::KEY_COLON)},
            {VK_OEM_2, KeyMapping(Keyboard::KEY_SLASH, Keyboard::KEY_QUESTION)},
            {VK_OEM_3, KeyMapping(Keyboard::KEY_GRAVE, Keyboard::KEY_TILDE)},
            {VK_OEM_4, KeyMapping(Keyboard::KEY_LEFT_BRACKET, Keyboard::KEY_LEFT_BRACE)},
            {VK_OEM_5, KeyMapping(Keyboard::KEY_BACK_SLASH, Keyboard::KEY_BAR)},
            {VK_OEM_6, KeyMapping(Keyboard::KEY_RIGHT_BRACKET, Keyboard::KEY_RIGHT_BRACE)},
            {VK_OEM_7, KeyMapping(Keyboard::KEY_APOSTROPHE, Keyboard::KEY_QUOTE)},

            // Letters (with shift variants for capitalization)
            {0x41, KeyMapping(Keyboard::KEY_A, Keyboard::KEY_CAPITAL_A)},
            {0x42, KeyMapping(Keyboard::KEY_B, Keyboard::KEY_CAPITAL_B)},
            {0x43, KeyMapping(Keyboard::KEY_C, Keyboard::KEY_CAPITAL_C)},
            {0x44, KeyMapping(Keyboard::KEY_D, Keyboard::KEY_CAPITAL_D)},
            {0x45, KeyMapping(Keyboard::KEY_E, Keyboard::KEY_CAPITAL_E)},
            {0x46, KeyMapping(Keyboard::KEY_F, Keyboard::KEY_CAPITAL_F)},
            {0x47, KeyMapping(Keyboard::KEY_G, Keyboard::KEY_CAPITAL_G)},
            {0x48, KeyMapping(Keyboard::KEY_H, Keyboard::KEY_CAPITAL_H)},
            {0x49, KeyMapping(Keyboard::KEY_I, Keyboard::KEY_CAPITAL_I)},
            {0x4A, KeyMapping(Keyboard::KEY_J, Keyboard::KEY_CAPITAL_J)},
            {0x4B, KeyMapping(Keyboard::KEY_K, Keyboard::KEY_CAPITAL_K)},
            {0x4C, KeyMapping(Keyboard::KEY_L, Keyboard::KEY_CAPITAL_L)},
            {0x4D, KeyMapping(Keyboard::KEY_M, Keyboard::KEY_CAPITAL_M)},
            {0x4E, KeyMapping(Keyboard::KEY_N, Keyboard::KEY_CAPITAL_N)},
            {0x4F, KeyMapping(Keyboard::KEY_O, Keyboard::KEY_CAPITAL_O)},
            {0x50, KeyMapping(Keyboard::KEY_P, Keyboard::KEY_CAPITAL_P)},
            {0x51, KeyMapping(Keyboard::KEY_Q, Keyboard::KEY_CAPITAL_Q)},
            {0x52, KeyMapping(Keyboard::KEY_R, Keyboard::KEY_CAPITAL_R)},
            {0x53, KeyMapping(Keyboard::KEY_S, Keyboard::KEY_CAPITAL_S)},
            {0x54, KeyMapping(Keyboard::KEY_T, Keyboard::KEY_CAPITAL_T)},
            {0x55, KeyMapping(Keyboard::KEY_U, Keyboard::KEY_CAPITAL_U)},
            {0x56, KeyMapping(Keyboard::KEY_V, Keyboard::KEY_CAPITAL_V)},
            {0x57, KeyMapping(Keyboard::KEY_W, Keyboard::KEY_CAPITAL_W)},
            {0x58, KeyMapping(Keyboard::KEY_X, Keyboard::KEY_CAPITAL_X)},
            {0x59, KeyMapping(Keyboard::KEY_Y, Keyboard::KEY_CAPITAL_Y)},
            {0x5A, KeyMapping(Keyboard::KEY_Z, Keyboard::KEY_CAPITAL_Z)},
        };

        // Lookup in the map
        auto it = keyMap.find(win32KeyCode);
        if (it != keyMap.end()) {
            return shiftDown ? it->second.shifted : it->second.unshifted;
        }

        return Keyboard::KEY_NONE;
    }

    //----------------------------------------------------------------------------
    void UpdateCapture(const LPARAM lParam) noexcept {
        if ((lParam & MK_LBUTTON) || (lParam & MK_MBUTTON) || (lParam & MK_RBUTTON))
            SetCapture(g_hwnd);
        else
            ReleaseCapture();
    }

    //----------------------------------------------------------------------------
    void WarpMouse(int clientX, int clientY) noexcept {
        POINT p = {clientX, clientY};
        ClientToScreen(g_hwnd, &p);
        SetCursorPos(p.x, p.y);
    }

    //----------------------------------------------------------------------------
    /**
     * Gets the width and height of the screen in pixels.
     */
    void getDesktopResolution(int& width, int& height) noexcept {
        RECT desktop;
        const HWND hDesktop = GetDesktopWindow();
        // Get the size of screen to the variable desktop
        GetWindowRect(hDesktop, &desktop);
        width = desktop.right;
        height = desktop.bottom;
    }

    //----------------------------------------------------------------------------
    LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
        static OnePlay::Framework::Game* game = OnePlay::Framework::Game::getInstance();

        if (!game->isInitialized() || hwnd != g_hwnd) {
            // Ignore messages that are not for our game window.
            return DefWindowProc(hwnd, msg, wParam, lParam);
        }

        static bool shiftDown = false;
        static bool capsOn = false;

        switch (msg) {
            case WM_CLOSE:
                // WM_DESTROY below shuts the game down in order.
                DestroyWindow(g_hwnd);
                return 0;

            case WM_DESTROY:
                OnePlay::Framework::Platform::shutdownInternal();
                PostQuitMessage(0);
                return 0;

            case WM_LBUTTONDOWN: {
                int x = GET_X_LPARAM(lParam);
                int y = GET_Y_LPARAM(lParam);

                UpdateCapture(wParam);
                if (!OnePlay::Framework::Platform::mouseEventInternal(OnePlay::Input::Mouse::MOUSE_PRESS_LEFT_BUTTON, x,
                                                                      y, 0)) {
                    OnePlay::Framework::Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_PRESS, x, y, 0, true);
                }
                return 0;
            }
            case WM_LBUTTONUP: {
                int x = GET_X_LPARAM(lParam);
                int y = GET_Y_LPARAM(lParam);

                if (!OnePlay::Framework::Platform::mouseEventInternal(OnePlay::Input::Mouse::MOUSE_RELEASE_LEFT_BUTTON,
                                                                      x, y, 0)) {
                    OnePlay::Framework::Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_RELEASE, x, y, 0,
                                                                     true);
                }
                UpdateCapture(wParam);
                return 0;
            }
            case WM_RBUTTONDOWN:
                UpdateCapture(wParam);
                std::ignore = OnePlay::Framework::Platform::mouseEventInternal(
                    OnePlay::Input::Mouse::MOUSE_PRESS_RIGHT_BUTTON, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0);
                break;

            case WM_RBUTTONUP:
                std::ignore = OnePlay::Framework::Platform::mouseEventInternal(
                    OnePlay::Input::Mouse::MOUSE_RELEASE_RIGHT_BUTTON, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0);
                UpdateCapture(wParam);
                break;

            case WM_MBUTTONDOWN:
                UpdateCapture(wParam);
                std::ignore = OnePlay::Framework::Platform::mouseEventInternal(
                    OnePlay::Input::Mouse::MOUSE_PRESS_MIDDLE_BUTTON, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0);
                break;

            case WM_MBUTTONUP:
                std::ignore = OnePlay::Framework::Platform::mouseEventInternal(
                    OnePlay::Input::Mouse::MOUSE_RELEASE_MIDDLE_BUTTON, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0);
                UpdateCapture(wParam);
                break;

            case WM_MOUSEMOVE: {
                int x = GET_X_LPARAM(lParam);
                int y = GET_Y_LPARAM(lParam);

                if (g_mouseCaptured) {
                    // If the incoming position is the mouse capture point, ignore this event
                    // since this is the event that warped the cursor back.
                    if (x == g_mouseCapturePoint.x && y == g_mouseCapturePoint.y)
                        break;

                    // Convert to deltas
                    x -= g_mouseCapturePoint.x;
                    y -= g_mouseCapturePoint.y;

                    // Warp mouse back to center of screen.
                    WarpMouse(g_mouseCapturePoint.x, g_mouseCapturePoint.y);
                }

                // Allow Game::mouseEvent a chance to handle (and possibly consume) the event.
                if (!OnePlay::Framework::Platform::mouseEventInternal(OnePlay::Input::Mouse::MOUSE_MOVE, x, y, 0)) {
                    if ((wParam & MK_LBUTTON) == MK_LBUTTON) {
                        // Mouse move events should be interpreted as touch move only if left mouse is
                        // held and the game did not consume the mouse event.
                        OnePlay::Framework::Platform::touchEventInternal(OnePlay::Input::Touch::TOUCH_MOVE, x, y, 0,
                                                                         true);
                        return 0;
                    }
                }
                break;
            }

            case WM_MOUSEWHEEL:
                tagPOINT point;
                point.x = GET_X_LPARAM(lParam);
                point.y = GET_Y_LPARAM(lParam);
                ScreenToClient(g_hwnd, &point);
                std::ignore = OnePlay::Framework::Platform::mouseEventInternal(
                    OnePlay::Input::Mouse::MOUSE_WHEEL, point.x, point.y,
                    GET_WHEEL_DELTA_WPARAM(wParam) / kMouseWheelDeltaDivisor);
                break;

            case WM_KEYDOWN:
                if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT)
                    shiftDown = true;

                if (wParam == VK_CAPITAL)
                    capsOn = !capsOn;

                OnePlay::Framework::Platform::keyEventInternal(OnePlay::Input::Keyboard::KEY_PRESS,
                                                               getKey(wParam, shiftDown ^ capsOn));
                break;

            case WM_KEYUP:
                if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT)
                    shiftDown = false;

                OnePlay::Framework::Platform::keyEventInternal(OnePlay::Input::Keyboard::KEY_RELEASE,
                                                               getKey(wParam, shiftDown ^ capsOn));
                break;

            case WM_CHAR:
                OnePlay::Framework::Platform::keyEventInternal(
                    OnePlay::Input::Keyboard::KEY_CHAR,
                    OnePlay::Input::Keyboard::fromCharacter(static_cast<char32_t>(wParam)));
                break;

            case WM_UNICHAR:
                OnePlay::Framework::Platform::keyEventInternal(
                    OnePlay::Input::Keyboard::KEY_CHAR,
                    OnePlay::Input::Keyboard::fromCharacter(static_cast<char32_t>(wParam)));
                break;

            case WM_SETFOCUS: break;

            case WM_KILLFOCUS: break;

            case WM_SIZE:
                // Window was resized.
                OnePlay::Framework::Platform::resizeEventInternal((unsigned int)(short)LOWORD(lParam),
                                                                  (unsigned int)(short)HIWORD(lParam));
                break;
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Resolves the initial directory path, using either the provided directory or the current
     * working directory.
     * @param initialDirectory The user-provided initial directory (may be empty).
     * @return The resolved absolute path as a string.
     */
    std::string resolveInitialDirectory(const std::string& initialDirectory) noexcept {
        std::vector<char> buffer(MAX_PATH);

        if (initialDirectory.empty()) {
            GetCurrentDirectoryA(static_cast<DWORD>(buffer.size()), buffer.data());
            return std::string(buffer.data());
        } else {
            GetFullPathNameA(initialDirectory.c_str(), static_cast<DWORD>(buffer.size()), buffer.data(), nullptr);
            return std::string(buffer.data());
        }
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Builds the filter string for the file dialog from description and extensions.
     * @param filterDescription The human-readable description of the filter (e.g., "Image Files").
     * @param filterExtensions Semicolon-delimited list of file extensions (e.g., "png;jpg;bmp").
     * @return A pair containing the description string and the double-null-terminated filter buffer.
     */
    std::pair<std::string, std::vector<char>> buildFilterString(const std::string& filterDescription,
                                                                const std::string& filterExtensions) noexcept {
        // Build extension string
        std::string extStr;
        std::istringstream f(filterExtensions);
        std::string s;
        bool first = true;

        while (std::getline(f, s, ';')) {
            if (!first)
                extStr += ";";
            extStr += "*.";
            extStr += s;
            first = false;
        }

        // Build description string
        std::ostringstream filterStream;
        filterStream << filterDescription << " (" << extStr << ")";
        std::string descStr = filterStream.str();

        // Create double-null-terminated filter string
        std::vector<char> filter(descStr.size() + extStr.size() + 3);
        std::copy(descStr.begin(), descStr.end(), filter.begin());
        filter[descStr.size()] = '\0';
        std::copy(extStr.begin(), extStr.end(), filter.begin() + descStr.size() + 1);
        filter[descStr.size() + extStr.size() + 1] = '\0';
        filter[descStr.size() + extStr.size() + 2] = '\0';

        return {extStr, std::move(filter)};
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Populates an OPENFILENAMEA structure with the provided parameters.
     * @param ofn Reference to the OPENFILENAMEA structure to populate.
     * @param szFileName Reference to the filename buffer.
     * @param title Dialog title.
     * @param filter Reference to the filter buffer.
     * @param initialDir Initial directory path.
     * @param defExt Default extension string.
     */
    void setupOpenFileName(OPENFILENAMEA& ofn, std::vector<char>& szFileName, const std::string& title,
                           const std::vector<char>& filter, const std::string& initialDir,
                           const std::string& defExt) noexcept {
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = GetForegroundWindow();
        ofn.lpstrFile = szFileName.data();
        ofn.nMaxFile = static_cast<DWORD>(szFileName.size());
        ofn.lpstrTitle = title.c_str();
        ofn.lpstrFilter = filter.data();
        ofn.lpstrInitialDir = initialDir.c_str();
        ofn.lpstrDefExt = defExt.c_str();
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Shows the appropriate file dialog (Open or Save) based on the mode.
     * @param mode Dialog mode (FileSystem::OPEN or FileSystem::SAVE).
     * @param ofn Reference to the configured OPENFILENAMEA structure.
     */
    void showFileDialog(OnePlay::Framework::FileSystem::DialogMode mode, OPENFILENAMEA& ofn) noexcept {
        // OFN_NOCHANGEDIR: without it the dialog makes the chosen file's folder the working folder,
        // and every resource path that is relative to the game's folder stops resolving.
        if (mode == OnePlay::Framework::FileSystem::OPEN) {
            ofn.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
            GetOpenFileNameA(&ofn);
        } else {
            ofn.Flags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
            GetSaveFileNameA(&ofn);
        }
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Converts a narrow string to a wide string using Windows MultiByteToWideChar.
     * @param str The narrow string to convert.
     * @return The converted wide string.
     */
    std::wstring convertToWideString(const std::string& str) noexcept {
        if (str.empty())
            return std::wstring();

        int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, nullptr, 0);
        std::vector<wchar_t> wbuffer(len);
        MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, wbuffer.data(), len);
        return std::wstring(wbuffer.data());
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Reads window configuration parameters from the game config.
     * @param game Pointer to the Game instance.
     * @param params Output parameter to populate with window settings.
     */
    void loadWindowConfig(const OnePlay::Framework::Game* game, WindowCreationParams& params) noexcept {
        params.fullscreen = false;
        params.resizable = false;
        params.rect = {0, 0, 0, 0};
        params.samples = 0;

        if (!game->getConfig())
            return;

        OnePlay::Scenes::Properties* config = game->getConfig()->getNamespace("window", {.byName = true});
        if (!config)
            return;

        // Read window title
        const std::string title(config->getString("title"));
        if (!title.empty()) {
            params.windowName = convertToWideString(title);
        }

        // Read window properties
        params.fullscreen = config->getBool("fullscreen");
        params.resizable = config->getBool("resizable");
        params.samples = config->getInt("samples");

        // Read window position and size
        int x = config->getInt("x");
        if (x != 0)
            params.rect.left = x;

        int y = config->getInt("y");
        if (y != 0)
            params.rect.top = y;

        int width = config->getInt("width");
        int height = config->getInt("height");

        // Get desktop resolution for fullscreen if needed
        if (width == 0 && height == 0 && params.fullscreen) {
            getDesktopResolution(width, height);
        }

        if (width != 0)
            params.rect.right = params.rect.left + width;
        if (height != 0)
            params.rect.bottom = params.rect.top + height;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Applies default window dimensions if not specified in config.
     * @param params Window creation parameters to update.
     */
    void applyDefaultWindowSize(WindowCreationParams& params) noexcept {
        if (params.rect.right == 0)
            params.rect.right = params.rect.left + kDefaultResolutionX;

        if (params.rect.bottom == 0)
            params.rect.bottom = params.rect.top + kDefaultResolutionY;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Validates and potentially adjusts fullscreen display mode.
     * @param width Reference to desired width (may be modified if mode unsupported).
     * @param height Reference to desired height (may be modified if mode unsupported).
     * @param params Window creation parameters (may be modified).
     * @return true if the mode is supported or was successfully adjusted, false otherwise.
     */
    bool validateDisplayMode(int& width, int& height, WindowCreationParams& params) noexcept {
        if (!params.fullscreen)
            return true;

        // Enumerate all display settings to check if mode is supported
        bool modeSupported = false;
        DWORD modeNum = 0;
        DEVMODE devMode{};
        devMode.dmSize = sizeof(DEVMODE);

        while (EnumDisplaySettings(nullptr, modeNum++, &devMode) != 0) {
            if (devMode.dmPelsWidth == static_cast<DWORD>(width) &&
                devMode.dmPelsHeight == static_cast<DWORD>(height) && devMode.dmBitsPerPel == kDefaultColorBufferSize) {
                modeSupported = true;
                break;
            }
        }

        // Fallback to default resolution if not supported
        if (!modeSupported) {
            width = kDefaultResolutionX;
            height = kDefaultResolutionY;
            params.rect.right = params.rect.left + width;
            params.rect.bottom = params.rect.top + height;
        }

        return true;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Loads the application icon at the size the system uses for a given metric.
     *
     * The icon comes from the executable's resources, so a game that does not embed one gets the
     * default Windows application icon.
     * @param sizeMetric SM_CXICON for the large icon, SM_CXSMICON for the small one.
     * @return The icon handle.
     */
    [[nodiscard]] HICON loadAppIcon(int sizeMetric) noexcept {
        const int size = ::GetSystemMetrics(sizeMetric);
        auto icon = static_cast<HICON>(
            ::LoadImage(g_hinstance, MAKEINTRESOURCE(kAppIconId), IMAGE_ICON, size, size, LR_DEFAULTCOLOR));
        return icon ? icon : ::LoadIcon(nullptr, IDI_APPLICATION);
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Registers the window class for the application.
     * @return true if registration succeeded, false otherwise.
     */
    [[nodiscard]] bool registerWindowClass() noexcept {
        // Get the application module handle
        g_hinstance = ::GetModuleHandle(nullptr);

        WNDCLASSEX wc{};
        wc.cbSize = sizeof(WNDCLASSEX);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
        wc.lpfnWndProc = (WNDPROC)windowProc;
        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;
        wc.hInstance = g_hinstance;
        wc.hIcon = loadAppIcon(SM_CXICON);
        wc.hIconSm = loadAppIcon(SM_CXSMICON);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszMenuName = nullptr;
        wc.lpszClassName = L"OnePlay";

        if (!::RegisterClassEx(&wc)) {
            Log::Error("Failed to register window class.");
            return false;
        }

        return true;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Sets the display mode to fullscreen with specified dimensions.
     * @param width Desired screen width.
     * @param height Desired screen height.
     * @return true if display settings were applied successfully, false otherwise.
     */
    [[nodiscard]] bool setFullscreenMode(int width, int height) noexcept {
        DEVMODE dm{};
        dm.dmSize = sizeof(dm);
        dm.dmPelsWidth = width;
        dm.dmPelsHeight = height;
        dm.dmBitsPerPel = kDefaultColorBufferSize;
        dm.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;

        if (ChangeDisplaySettings(&dm, CDS_FULLSCREEN) != DISP_CHANGE_SUCCESSFUL) {
            Log::Error("Failed to start game in full-screen mode with resolution {}x{}.", width, height);
            return false;
        }

        return true;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Initializes the high-resolution performance timer.
     */
    void initializePerformanceTimer() noexcept {
        LARGE_INTEGER tps;
        QueryPerformanceFrequency(&tps);
        g_timeTicksPerMillis = static_cast<double>(tps.QuadPart / 1000L);

        LARGE_INTEGER queryTime;
        QueryPerformanceCounter(&queryTime);

        assert(g_timeTicksPerMillis > 0.0);
        g_timeStart = queryTime.QuadPart / g_timeTicksPerMillis;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Processes a single Windows message.
     * @param msg The message to process.
     * @return True if the application should quit, false otherwise.
     */
    bool processWindowsMessage(int& result) noexcept {
        MSG msg{};

        if (!PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
            return false;

        TranslateMessage(&msg);
        DispatchMessage(&msg);

        result = static_cast<int>(msg.wParam);

        if (msg.message == WM_QUIT) {
            OnePlay::Framework::Platform::shutdownInternal();
            return true;
        }

        return false;
    }

    //----------------------------------------------------------------------------
    /**
     * @brief Renders a single frame.
     * @param game Pointer to the game instance.
     */
    void renderFrame(OnePlay::Framework::Game* game) noexcept {
        game->frame();
        SwapBuffers(g_hdc);
    }

}  // namespace

namespace OnePlay {

    //----------------------------------------------------------------------------
    /**
     * @brief Windows implementation of print function that outputs formatted text to both stderr and the Visual Studio
     * debug output.
     * @param format
     * @param
     */
    void print(const char* format, ...) noexcept {
        // Format once into a buffer and write that buffer to both outputs. The buffer is on the
        // stack, so printing does not allocate; only longer text goes on the heap. A va_list can be
        // read only once, so the first attempt works on a copy.
        std::array<char, 1024> stackBuffer;
        va_list args;
        va_start(args, format);
        va_list firstArgs;
        va_copy(firstArgs, args);
        const int size = vsnprintf(stackBuffer.data(), stackBuffer.size(), format, firstArgs);
        va_end(firstArgs);
        if (size >= 0 && static_cast<std::size_t>(size) < stackBuffer.size()) {
            printText(stackBuffer.data());
        } else if (size > 0) {
            auto heapBuffer = std::make_unique<char[]>(size + 1);
            vsnprintf(heapBuffer.get(), size + 1, format, args);
            printText(heapBuffer.get());
        }
        va_end(args);
    }

    //----------------------------------------------------------------------------
    void printText(const char* text) noexcept {
        fputs(text, stderr);
        OutputDebugStringA(text);
    }

    //----------------------------------------------------------------------------
    void debugBreak() noexcept {
#ifndef NDEBUG
        // Without a debugger, __debugbreak would crash the process before Log::Fatal's assert reports.
        if (IsDebuggerPresent())
            __debugbreak();
#endif
    }

}  // namespace OnePlay

namespace OnePlay::Framework {

    //----------------------------------------------------------------------------
    // Platform class
    //----------------------------------------------------------------------------
    Platform::Platform(Core::FactoryKey<Platform> /*key*/, Game* game) noexcept : _game(game) {}

    //----------------------------------------------------------------------------
    Platform::~Platform() {
        if (g_hwnd) {
            DestroyWindow(g_hwnd);
            g_hwnd = 0;
        }
    }

    //----------------------------------------------------------------------------
    std::unique_ptr<Platform> Platform::create(Game* game) noexcept {
        assert(game);

        FileSystem::setResourcePath("./");

        // On any failure below, the platform is deleted and nullptr goes back to the caller,
        // which ends the program with an error code.
        auto platform = std::make_unique<Platform>(Core::FactoryKey<Platform>{}, game);

        // Read and configure window parameters
        WindowCreationParams params;
        loadWindowConfig(game, params);
        applyDefaultWindowSize(params);

        // Calculate window dimensions
        int width = params.rect.right - params.rect.left;
        int height = params.rect.bottom - params.rect.top;

        if (!validateDisplayMode(width, height, params))
            return nullptr;

        if (!registerWindowClass())
            return nullptr;

        if (params.fullscreen)
            params.fullscreen = setFullscreenMode(width, height);

        // Initialize OpenGL
        if (!initializeGL(&params))
            return nullptr;

        return platform;
    }

    //----------------------------------------------------------------------------
    int Platform::enterMessagePump() noexcept {
        assert(_game);

        // Initialize high-resolution timer
        initializePerformanceTimer();

        // Initial buffer swap
        SwapBuffers(g_hdc);

        // Start the game if not already running
        if (_game->getState() != Game::State::RUNNING)
            std::ignore = _game->run();

        // Main message loop
        int result = 0;
        while (_game->getState() != Game::State::UNINITIALIZED) {
            if (processWindowsMessage(result))
                return result;  // processed windows message
            else
                renderFrame(_game);  // Render frame when no messages are pending
        }

        return _game->getExitCode();
    }

    //----------------------------------------------------------------------------
    void Platform::signalShutdown() noexcept {
        // nothing to do
    }

    //----------------------------------------------------------------------------
    bool Platform::canExit() noexcept {
        return true;
    }

    //----------------------------------------------------------------------------
    unsigned int Platform::getDisplayWidth() noexcept {
        static RECT rect;
        GetClientRect(g_hwnd, &rect);
        return rect.right;
    }

    //----------------------------------------------------------------------------
    unsigned int Platform::getDisplayHeight() noexcept {
        static RECT rect;
        GetClientRect(g_hwnd, &rect);
        return rect.bottom;
    }

    //----------------------------------------------------------------------------
    double Platform::getAbsoluteTime() noexcept {
        // The timer starts on first use too, so that code without a window (the tests, a tool) can
        // ask for the time.
        if (g_timeTicksPerMillis == 0.0)
            initializePerformanceTimer();

        LARGE_INTEGER queryTime;
        QueryPerformanceCounter(&queryTime);
        g_timeAbsolute = queryTime.QuadPart / g_timeTicksPerMillis;

        return g_timeAbsolute - g_timeStart;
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
        g_vsync = enable;

        if (wglSwapIntervalEXT)
            wglSwapIntervalEXT(g_vsync ? 1 : 0);
        else
            g_vsync = false;
    }

    //----------------------------------------------------------------------------
    void Platform::swapBuffers() noexcept {
        if (g_hdc)
            SwapBuffers(g_hdc);
    }

    //----------------------------------------------------------------------------
    void Platform::sleep(long ms) noexcept {
        Sleep(ms);
    }

    //----------------------------------------------------------------------------
    void Platform::setMultiSampling(bool enabled) noexcept {
        if (enabled == g_multiSampling) {
            return;
        }

        if (enabled) {
            glEnable(GL_MULTISAMPLE);
        } else {
            glDisable(GL_MULTISAMPLE);
        }

        g_multiSampling = enabled;
    }

    //----------------------------------------------------------------------------
    bool Platform::isMultiSampling() noexcept {
        return g_multiSampling;
    }

    //----------------------------------------------------------------------------
    void Platform::setMultiTouch(bool enabled) noexcept {
        // not supported
    }

    //----------------------------------------------------------------------------
    bool Platform::isMultiTouch() noexcept {
        return false;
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
            *argc = __argc;  // the CRT's own, not the engine's
        if (argv)
            *argv = __argv;
    }

    //----------------------------------------------------------------------------
    bool Platform::hasMouse() noexcept {
        return true;
    }

    //----------------------------------------------------------------------------
    void Platform::setMouseCaptured(bool captured) noexcept {
        if (captured != g_mouseCaptured) {
            if (captured) {
                // Hide the cursor and warp it to the center of the screen
                g_mouseCapturePoint.x = getDisplayWidth() / 2;
                g_mouseCapturePoint.y = getDisplayHeight() / 2;

                ShowCursor(FALSE);
                WarpMouse(g_mouseCapturePoint.x, g_mouseCapturePoint.y);
            } else {
                // Restore cursor
                WarpMouse(g_mouseCapturePoint.x, g_mouseCapturePoint.y);
                ShowCursor(TRUE);
            }

            g_mouseCaptured = captured;
        }
    }

    //----------------------------------------------------------------------------
    bool Platform::isMouseCaptured() noexcept {
        return g_mouseCaptured;
    }

    //----------------------------------------------------------------------------
    void Platform::setCursorVisible(bool visible) noexcept {
        if (visible != g_cursorVisible) {
            ShowCursor(visible ? TRUE : FALSE);
            g_cursorVisible = visible;
        }
    }

    //----------------------------------------------------------------------------
    bool Platform::isCursorVisible() noexcept {
        return g_cursorVisible;
    }

    //----------------------------------------------------------------------------
    void Platform::displayKeyboard(bool display) noexcept {
        // Do nothing.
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

        // Convert to wide string
        int len = MultiByteToWideChar(CP_ACP, 0, url.c_str(), -1, nullptr, 0);
        std::vector<wchar_t> wurl(len);
        MultiByteToWideChar(CP_ACP, 0, url.c_str(), -1, wurl.data(), len);

        INT_PTR r =
            reinterpret_cast<INT_PTR>(ShellExecute(nullptr, nullptr, wurl.data(), nullptr, nullptr, SW_SHOWNORMAL));

        return (r > kShellExecuteSuccessThreshold);
    }

    //----------------------------------------------------------------------------
    std::string Platform::displayFileDialog(FileSystem::DialogMode mode, const std::string& title,
                                            const std::string& filterDescription, const std::string& filterExtensions,
                                            const std::string& initialDirectory) noexcept {
        OPENFILENAMEA ofn{};

        // Resolve initial directory
        std::string initialDirectoryStr = resolveInitialDirectory(initialDirectory);

        // Build filter string
        auto [extStr, filter] = buildFilterString(filterDescription, filterExtensions);

        // Prepare filename buffer
        std::vector<char> szFileName(MAX_PATH, '\0');

        // The default extension is added to a typed name that has none. Windows wants it without
        // "*.", so it is the first of the filter's extensions as given ("particle.yaml").
        const std::string defaultExtension = filterExtensions.substr(0, filterExtensions.find(';'));

        // Setup OPENFILENAMEA structure
        setupOpenFileName(ofn, szFileName, title, filter, initialDirectoryStr, defaultExtension);

        // Show the dialog
        showFileDialog(mode, ofn);

        return std::string(szFileName.data());
    }

}  // namespace OnePlay::Framework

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
#include <oneplay/framework/EngineModules.h>
#include <oneplay/framework/FileSystem.h>
#include <oneplay/framework/Game.h>
#include <oneplay/framework/Platform.h>
#include <oneplay/graphics/Effect.h>
#include <oneplay/renderer/DepthStencilTarget.h>
#include <oneplay/renderer/FrameBuffer.h>
#include <oneplay/renderer/RenderState.h>
#include <oneplay/renderer/RenderTarget.h>
#include <oneplay/renderer/Texture.h>
#include <oneplay/renderer/VertexAttributeBinding.h>
#include <oneplay/scenes/SceneLoader.h>
#include <oneplay/utils/Profiler.h>

namespace {
    LOG_DECLARE_MODULE(Game);
}

using namespace OnePlay::Graphics;
using namespace OnePlay::Input;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;
using namespace OnePlay::Utils;

GLenum g_glErrorCode = GL_NO_ERROR;

namespace OnePlay::Framework {

    static Game* g_gameInstance = nullptr;
    double Game::_pausedTimeLast = 0.0;
    double Game::_pausedTimeTotal = 0.0;

    //----------------------------------------------------------------------------
    Game::Game() noexcept {
        assert(g_gameInstance == nullptr);

        g_gameInstance = this;
    }

    //----------------------------------------------------------------------------
    Game::~Game() {
        // Smart pointers handle cleanup automatically

        // Do not call any virtual functions from the destructor.
        // Finalization is done from outside this class.
        // With GP_USE_MEM_LEAK_DETECTION, DebugNew.cpp prints the leak report at program exit.

        g_gameInstance = nullptr;
    }

    //----------------------------------------------------------------------------
    Game* Game::getInstance() noexcept {
        assert(g_gameInstance);
        return g_gameInstance;
    }

    //----------------------------------------------------------------------------
    bool Game::hasInstance() noexcept {
        return g_gameInstance != nullptr;
    }

    //----------------------------------------------------------------------------
    void Game::initialize() noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::finalize() noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::update(float elapsedTime) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::render(float elapsedTime) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    double Game::getAbsoluteTime() noexcept {
        return Platform::getAbsoluteTime();
    }

    //----------------------------------------------------------------------------
    double Game::getGameTime() noexcept {
        // _pausedTimeTotal gets the length of a pause only when it ends. Until then, game time stands
        // still at the moment the pause began.
        const bool paused = g_gameInstance && g_gameInstance->_state == State::PAUSED;
        return (paused ? _pausedTimeLast : Platform::getAbsoluteTime()) - _pausedTimeTotal;
    }

    //----------------------------------------------------------------------------
    void Game::setVsync(bool enable) noexcept {
        Display::setVsync(enable);
    }

    //----------------------------------------------------------------------------
    bool Game::isVsync() noexcept {
        return Display::isVsync();
    }

    //----------------------------------------------------------------------------
    int Game::run() noexcept {
        if (_state != State::UNINITIALIZED)
            return -1;

        loadConfig();
        Utils::setAllocationProfiling(true);

        // The viewport follows in startup(), when the renderer is up.
        _display._width = Platform::getDisplayWidth();
        _display._height = Platform::getDisplayHeight();

        // Start up game systems.
        if (!startup()) {
            shutdown();
            return -2;
        }

        return 0;
    }

    //----------------------------------------------------------------------------
    bool Game::startup() noexcept {
        if (_state != State::UNINITIALIZED)
            return false;

        // The optional modules this build contains add their scene loaders and controllers.
        registerEngineModules(*this);

        setViewport(Rectangle(0.0f, 0.0f, (float)getWidth(), (float)getHeight()));
        RenderState::initialize();
        FrameBuffer::initialize();

        for (const auto& module : _modules)
            module->initialize();

        _state = State::RUNNING;

        return true;
    }

    //----------------------------------------------------------------------------
    void Game::shutdown() noexcept {
        Utils::setAllocationProfiling(false);

        // Call user finalization.
        if (_state != State::UNINITIALIZED) {
            Platform::signalShutdown();

            // Call user finalize
            finalize();

            Gamepad::removeAllInternal();

            for (auto module = _modules.rbegin(); module != _modules.rend(); ++module)
                (*module)->finalize();
            _modules.clear();

            FrameBuffer::finalize();
            RenderState::finalize();

            _state = State::UNINITIALIZED;
        }
    }

    //----------------------------------------------------------------------------
    Game::PauseToken Game::pause() noexcept {
        // Before startup and after shutdown there is nothing to pause, and the token holds nothing.
        if (_state == State::UNINITIALIZED)
            return {};

        if (_state == State::RUNNING) {
            _state = State::PAUSED;
            _pausedTimeLast = Platform::getAbsoluteTime();
            for (const auto& module : _modules)
                module->pause();
        }

        ++_pausedCount;
        return PauseToken(*this);
    }

    //----------------------------------------------------------------------------
    void Game::PauseToken::release() noexcept {
        if (Game* game = std::exchange(_game, nullptr))
            game->resume();
    }

    //----------------------------------------------------------------------------
    void Game::resume() noexcept {
        if (_state == State::PAUSED) {
            --_pausedCount;

            if (_pausedCount == 0) {
                _state = State::RUNNING;
                _pausedTimeTotal += Platform::getAbsoluteTime() - _pausedTimeLast;
                for (const auto& module : _modules)
                    module->resume();
            }
        }
    }

    //----------------------------------------------------------------------------
    void Game::exit(int exitCode) noexcept {
        _exitCode = exitCode;

        // Always shut down fully. ::exit(0) would skip shutdown() but still run static
        // destructors, which then release engine objects after the systems they need are gone.

        // Schedule a call to shutdown rather than calling it right away, so the frame that asked to
        // exit finishes with every system still running.
        _shutdownTimer = schedule(0.0f, *this, [](Game& game, double) noexcept {
            const Utils::AllowAllocationScope shuttingDown;
            game.shutdown();
        });
    }

    //----------------------------------------------------------------------------
    void Game::setFrameAllocationPolicy(Utils::AllocationPolicy policy) noexcept {
        Utils::setAllocationPolicy(policy);
    }

    //----------------------------------------------------------------------------
    void Game::restartAllocationWarmup() noexcept {
        _allocationWarmupFrames = _kAllocationWarmupFrames;
        // The rest of this frame too: a level loaded in an update is drawn in the same frame.
        _frameNoAllocation.reset();
    }

    //----------------------------------------------------------------------------
    void Game::reportUnexpectedAllocations() noexcept {
        if constexpr (Utils::kAllocationStats) {
            const std::uint64_t unexpected = Utils::getAllocationStats().unexpected;
            if (unexpected == _unexpectedAllocationsSeen)
                return;
            const double now = getGameTime();
            if (Utils::getAllocationPolicy() == Utils::AllocationPolicy::Warn &&
                now - _unexpectedAllocationsReported < 1000.0)
                return;  // at most one warning a second
            if (Utils::getAllocationPolicy() == Utils::AllocationPolicy::Warn) {
                Log::Warning(
                    "{} heap allocations in frames of the running game since the last warning. A frame should "
                    "allocate nothing: set the policy to Break (setFrameAllocationPolicy) to stop at one, or wrap "
                    "work that must allocate in a Utils::AllowAllocationScope.",
                    unexpected - _unexpectedAllocationsSeen);
                Utils::printUnexpectedAllocationStack();
            }
            _unexpectedAllocationsSeen = unexpected;
            _unexpectedAllocationsReported = now;
        }
    }

    //----------------------------------------------------------------------------
    void Game::purgeUnused() noexcept {
        Renderer::Texture::purgeUnused();
        Graphics::Effect::purgeUnused();
        Renderer::VertexAttributeBinding::purgeUnused();
        Renderer::FrameBuffer::purgeUnused();
        Renderer::DepthStencilTarget::purgeUnused();
        Renderer::RenderTarget::purgeUnused();
        for (const std::unique_ptr<Module>& module : _modules)
            module->purgeUnused();
    }

    //----------------------------------------------------------------------------
    void Game::frame() noexcept {
        if (!_initialized) {
            // Perform lazy first time initialization
            initialize();
            _initialized = true;

            // Fire first game resize event
            _input.resizeEvent(getWidth(), getHeight());
            restartAllocationWarmup();
        }

        // A screen such as a splash screen must stay up for a minimum time: draw it instead of the
        // game until then. Returning before _lastFrameTime is first set keeps this wait out of the
        // first game frame's elapsed time.
        if (_heldScreen) {
            if (getAbsoluteTime() < _heldScreenUntil) {
                _heldScreen();
                return;
            }
            _heldScreen = nullptr;
        }

        const double frameTime = getGameTime();
        if (!_lastFrameTime)
            _lastFrameTime = frameTime;

        runFrame(frameTime);
        reportUnexpectedAllocations();
        ONEPLAY_PROFILE_FRAME();
    }

    //----------------------------------------------------------------------------
    void Game::runFrame(double frameTime) noexcept {
        // After the first frames, a frame of the running game allocates nothing (see
        // setFrameAllocationPolicy). A member, so restartAllocationWarmup can end it early.
        if (_allocationWarmupFrames > 0)
            --_allocationWarmupFrames;
        else if (_state == State::RUNNING)
            _frameNoAllocation.emplace();

        // Fire the timers that are due.
        {
            ONEPLAY_PROFILE_ZONE("Timers");
            _scheduler.fire(frameTime);
        }

        if (_state == State::RUNNING) {
            // Update Time.
            const auto elapsedTime = static_cast<float>(frameTime - *_lastFrameTime);
            _lastFrameTime = frameTime;

            // Update the modules (animation, physics, AI, gamepads, ...).
            {
                ONEPLAY_PROFILE_ZONE("Modules update");
                for (const auto& module : _modules) {
                    const Utils::AllocationTagScope tag(module->getAllocationTag());
                    module->update(elapsedTime);
                }
            }

            // Application Update.
            {
                ONEPLAY_PROFILE_ZONE("Game update");
                update(elapsedTime);
            }

            // The modules' work after the game's update (forms, audio, ...).
            {
                ONEPLAY_PROFILE_ZONE("Modules late update");
                for (const auto& module : _modules) {
                    const Utils::AllocationTagScope tag(module->getAllocationTag());
                    module->lateUpdate(elapsedTime);
                }
            }

            // Graphics Rendering.
            {
                ONEPLAY_PROFILE_ZONE("Render");
                render(elapsedTime);
            }

            // Update FPS.
            ++_frameCount;
            if ((Game::getGameTime() - _frameLastFPS) >= 1000) {
                _frameRate = _frameCount;
                _frameCount = 0;
                _frameLastFPS = getGameTime();
            }
        } else if (_state == State::PAUSED) {
            for (const auto& module : _modules) {
                if (module->runsWhilePaused()) {
                    const Utils::AllocationTagScope tag(module->getAllocationTag());
                    module->update(0);
                }
            }

            // Application Update.
            update(0);

            for (const auto& module : _modules) {
                if (module->runsWhilePaused()) {
                    const Utils::AllocationTagScope tag(module->getAllocationTag());
                    module->lateUpdate(0);
                }
            }

            // Graphics Rendering.
            render(0);
        }

        _frameNoAllocation.reset();
    }

    //----------------------------------------------------------------------------
    void Game::holdScreen(std::function<void()> draw, double untilAbsoluteTime) noexcept {
        _heldScreen = std::move(draw);
        _heldScreenUntil = untilAbsoluteTime;
    }

    //----------------------------------------------------------------------------
    void Game::updateOnce() noexcept {
        // Update Time.
        const double frameTime = getGameTime();
        const auto elapsedTime = static_cast<float>(frameTime - _lastUpdateOnceTime.value_or(frameTime));
        _lastUpdateOnceTime = frameTime;

        // Update the internal controllers.
        for (const auto& module : _modules) {
            const Utils::AllocationTagScope tag(module->getAllocationTag());
            module->update(elapsedTime);
        }
        for (const auto& module : _modules) {
            const Utils::AllocationTagScope tag(module->getAllocationTag());
            module->lateUpdate(elapsedTime);
        }
    }

    //----------------------------------------------------------------------------
    void Game::addModule(std::unique_ptr<Module> module) noexcept {
        assert(module);
        assert(_state == State::UNINITIALIZED);
        assert(!findModule(module->getModuleTypeId()));
        _modules.push_back(std::move(module));
    }

    //----------------------------------------------------------------------------
    Module* Game::findModule(Core::TypeId typeId) const noexcept {
        for (const auto& module : _modules) {
            if (module->getModuleTypeId() == typeId)
                return module.get();
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    void Game::clear(ClearFlags flags, float red, float green, float blue, float alpha, float clearDepth,
                     int clearStencil) noexcept {
        clear(flags, Vector4(red, green, blue, alpha), clearDepth, clearStencil);
    }

    //----------------------------------------------------------------------------
    void Game::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    bool Game::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
        // stub
        return false;
    }

    //----------------------------------------------------------------------------
    void Game::resizeEvent(unsigned int width, unsigned int height) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    bool Game::isGestureSupported(Gesture::GestureEvent evt) noexcept {
        return Platform::isGestureSupported(evt);
    }

    //----------------------------------------------------------------------------
    void Game::registerGesture(Gesture::GestureEvent evt) noexcept {
        Platform::registerGesture(evt);
    }

    //----------------------------------------------------------------------------
    void Game::unregisterGesture(Gesture::GestureEvent evt) noexcept {
        Platform::unregisterGesture(evt);
    }

    //----------------------------------------------------------------------------
    bool Game::isGestureRegistered(Gesture::GestureEvent evt) noexcept {
        return Platform::isGestureRegistered(evt);
    }

    //----------------------------------------------------------------------------
    void Game::gestureSwipeEvent(int x, int y, int direction) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::gesturePinchEvent(int x, int y, float scale) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::gestureTapEvent(int x, int y) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::gestureLongTapEvent(int x, int y, float duration) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::gestureDragEvent(int x, int y) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::gestureDropEvent(int x, int y) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) noexcept {
        // stub
    }

    //----------------------------------------------------------------------------
    void Game::getArguments(int* argc, char*** argv) const noexcept {
        Platform::getArguments(argc, argv);
    }

    //----------------------------------------------------------------------------
    Properties* Game::getConfig() const noexcept {
        if (!_properties)
            const_cast<Game*>(this)->loadConfig();

        return _properties.get();
    }

    //----------------------------------------------------------------------------
    void Game::loadConfig() noexcept {
        if (!_properties) {
            // Try to load custom config from file.
            // Without a config file, or with one that does not load (the error is logged), the
            // config is empty, so every setting takes its default.
            if (FileSystem::fileExists("game.config.yaml")) {
                if (Core::Result<std::unique_ptr<Properties>> config = Properties::create("game.config.yaml"))
                    _properties = *std::move(config);
            }
            if (!_properties) {
                _properties = std::make_unique<Properties>(Core::FactoryKey<Properties, Game>{});
                return;
            }

            // Load filesystem aliases.
            Properties* aliases = _properties->getNamespace("aliases", {.byName = true});
            if (aliases) {
                FileSystem::loadResourceAliases(aliases);
            }
        }
    }

}  // namespace OnePlay::Framework

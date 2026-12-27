# The Game Loop

This page follows a game from `main()` to its last frame. It tells you where your code runs, in what order, and what the engine expects of it.

## A game is one global object

A game is a class derived from `Framework::Game`, and the program has exactly one, made as a global:

```cpp
// ViewerGame.cpp
ViewerGame game;  // The game instance the platform runs.
```

`Game`'s constructor records the instance, and `Game::getInstance()` returns it from anywhere. You do not write `main()`. Each platform has its own in `framework/<platform>/oneplay-main-<platform>.cpp`, and all of them do the same thing. This is the Linux one:

```cpp
int main(int argc, char** argv) {
    setPlatformArguments(argc, argv);
    Game* game = Game::getInstance();
    const auto platform = Platform::create(game);
    return platform ? platform->enterMessagePump() : -1;
}
```

`enterMessagePump()` runs the game. On Windows and Linux it loops until the game ends and returns its exit code. In a browser it hands the loop to the browser with `emscripten_set_main_loop_arg` and never returns: the browser calls `Game::frame()` once per animation frame. So the web `main` releases its `platform` pointer first, because nothing may destroy the platform while the page runs.

## Start-up

```mermaid
sequenceDiagram
    participant P as Platform
    participant G as Game
    participant M as Modules
    participant Y as Your game
    P->>G: run()
    G->>G: loadConfig() reads game.config.yaml
    G->>G: startup()
    G->>M: registerEngineModules() adds them
    G->>G: viewport, RenderState, FrameBuffer
    G->>M: initialize(), in module order
    Note over G: state = RUNNING
    P->>G: frame() (the first one)
    G->>Y: initialize()
    G->>Y: resizeEvent(width, height)
    Note over G: frames now run (below)
```

- **`game.config.yaml`** is read before anything else. It holds the window's title and size, file aliases, and settings for modules, such as the UI theme. `getConfig()` returns it as a `Properties` tree.
- **Modules start before your game.** By the time your `initialize()` runs, `getModule<PhysicsController>()` and the others work, and their scene loaders are registered.
- **Your `initialize()` runs in the first frame**, with a GL context. Load scenes, build forms and connect signals there.
- **`resizeEvent` follows at once** with the window's size, so code that sets a camera's aspect ratio can live in one place.

## A frame

`Game::frame()` is the whole frame. The platform calls it, then swaps the buffers.

```mermaid
flowchart TD
    A["frame()"] --> B{"held screen<br/>(splash) still due?"}
    B -- yes --> C["draw the held screen"] --> Z["platform swaps buffers"]
    B -- no --> D["runFrame()"]
    D --> E["after the warm-up:<br/>enter a NoAllocationScope"]
    E --> F["fire due timers<br/>(Scheduler)"]
    F --> G{"state"}
    G -- RUNNING --> H["each Module::update(elapsed)"]
    H --> I["Game::update(elapsed)"]
    I --> J["each Module::lateUpdate(elapsed)"]
    J --> K["Game::render(elapsed)"]
    G -- PAUSED --> L["modules that run while paused:<br/>update(0)"]
    L --> M["Game::update(0)"]
    M --> P["modules that run while paused:<br/>lateUpdate(0)"]
    P --> N["Game::render(0)"]
    K --> O["leave the NoAllocationScope,<br/>report unexpected allocations"]
    N --> O
    O --> Z
```

The order matters:

| Step | What runs | Typical work |
| --- | --- | --- |
| Timers | Functions scheduled with `Game::schedule` whose time has come | Hide a message, spawn the next wave |
| `Module::update` | Modules in `ONEPLAY_MODULE_ORDER`: animations, physics, AI, gamepads, ... | Step animations and the physics world, deliver AI messages |
| `Game::update` | Your game | Game logic: read input state, move things, decide |
| `Module::lateUpdate` | The same modules | Lay out and update forms, refill streamed audio, move the audio listener |
| `Game::render` | Your game | Clear, draw the scene, draw forms and text |

**`elapsedTime` is in milliseconds**, as a `float`. It is the game time since the last running frame.

**The engine does not draw for you.** `render` is yours. The usual pattern is to clear, then visit the scene and draw each node's drawable:

```cpp
void ViewerGame::render(float elapsedTime) noexcept {
    clear(CLEAR_COLOR_DEPTH, Vector4(0.12f, 0.13f, 0.16f, 1.0f), 1.0f, 0);
    _scene->visit(this, &ViewerGame::drawNode);
}

bool ViewerGame::drawNode(Node* node) noexcept {
    if (Drawable* drawable = node->getDrawable())
        std::ignore = drawable->draw();  // draw() returns the number of draw calls
    return true;                         // visit the node's children too
}
```

## Never block

A browser calls the game once per frame, and the WebAssembly build has a single thread. So shared engine code and game code must **never sleep, never wait for a thread and never spin**. A frame that blocks freezes the page.

The engine already follows this:

- **Splash screens** stay up for their minimum time because the game keeps drawing them in later frames, not because it sleeps. Use `ScreenDisplayer`:

  ```cpp
  void MyGame::initialize() noexcept {
      ScreenDisplayer splash;
      splash.run([this]() noexcept { drawSplash(); }, std::chrono::seconds(1));
      loadEverything();
  }   // if a second has not passed, frame() keeps drawing the splash until it has
  ```

- **Streamed audio** is refilled in `AudioController::lateUpdate`, on the game's thread.
- **Long work** is split across frames, or scheduled with a timer.

## Time

| Function | What it measures |
| --- | --- |
| `Game::getAbsoluteTime()` | Milliseconds since the platform started, including time paused |
| `Game::getGameTime()` | Milliseconds of running game: absolute time minus time paused |
| `elapsedTime` in `update` and `render` | Game milliseconds since the last running frame; 0 while paused |
| `getFrameRate()` | Frames counted in the last game second |

Use game time for anything that should stop while the game is paused, such as animation, physics and timers.

## Pausing

`Game::pause()` returns a `PauseToken`. The game stays paused while any token lives:

```cpp
class PauseMenu {
    Game::PauseToken _pause;
public:
    void open() noexcept { _pause = Game::getInstance()->pause(); }
    void close() noexcept { _pause = {}; }  // resumes, unless another token still holds the pause
};
```

- **Pauses nest.** Two menus that each hold a token both have to let go.
- **A token you do not keep would resume the game at once**, so ignoring the result of `pause()` does not compile.
- **While paused**, game time stops, modules get `pause()`, and only modules whose `runsWhilePaused()` is true get updates (with an elapsed time of 0). Your `update` and `render` still run with 0, so menus keep drawing and taking input.

## Timers

`Game::schedule` calls a member function once, a number of game milliseconds from now:

```cpp
_hideMessage = game->schedule<&Hud::hideMessage>(3000.0f, *this);  // void Hud::hideMessage(double gameTime) noexcept
```

- **It returns a `ScopedConnection`.** Keep it as a member. Destroying it cancels the timer, so a timer never calls an object that is gone.
- **An offset of 0** calls the function in the next frame.
- **Timers fire at the start of a frame**, before the modules update, with the frame's game time.
- **A timer scheduled from a timer** fires in a later frame, never in the same one.

Timers are built on [signals](patterns/signals.md): the scheduler is a `Signal` whose connections are sorted by their due time.

## Input

Input arrives from the platform and goes through the [`InputDispatcher`](../OnePlayLib/core/oneplay/framework/InputDispatcher.h):

1. **The modules first**, in module order. A module that returns `true` from `keyEvent`, `touchEvent`, `mouseEvent` or a gamepad event *consumes* it, and nobody after it sees it. This is how a form takes the click on its button before your game sees it.
2. **Your game second**, through its virtual functions: `keyEvent`, `touchEvent`, `mouseEvent`, `gamepadEvent`, the gesture events and `resizeEvent`.

Things to know:

- **A mouse event your game does not consume becomes a touch event.** Return `false` from `mouseEvent` for a left-button press or a move, and the same input arrives at `touchEvent`. Handle touch, and the game works with both a mouse and a finger. The modules do not see that touch, because they were already offered the mouse event. Return `true` for the mouse events you handle yourself, such as the right button or the wheel.
- **`resizeEvent` goes to your game, then to the modules.** A window of no area (minimised, or a hidden canvas) is not delivered.
- **Gestures** go to your game only, after you `registerGesture` them.
- **Physical gamepads** come from the `gamepads` module. Override `gamepadEvent` to hear about connects and disconnects, keep the `Gamepad*`, and poll it in `update`.
- **Tests can send input** through `getInputDispatcher()`, without a platform.

## Ending the game

`Game::exit(code)` does not stop at once. It schedules the shutdown for the next frame, so the frame that asked to exit finishes with every system running. Shutdown then runs in this order:

1. **Your `finalize()`.** Release what you hold: scenes, forms, connections.
2. **Gamepads** are removed.
3. **Each module's `finalize()`**, in the reverse of the order they were added, and the modules are destroyed.
4. **The renderer's caches** (`FrameBuffer`, `RenderState`) are released.

The platform's loop sees that the game is no longer running and returns the code given to `exit`. The browser sample's tour, for example, exits with 1 when a sample allocated in its running frames.

Never call `std::exit` or `abort` from game code to stop the game. It skips the shutdown above, and static destructors then release engine objects after the systems they need are gone.

## Which callback for what

| You want to… | Do it in |
| --- | --- |
| Load scenes, fonts, forms; connect signals | `initialize()` |
| Release everything you hold | `finalize()` |
| Move things, run rules, poll gamepads | `update(elapsedTime)` |
| Clear and draw | `render(elapsedTime)` |
| Keep a camera's aspect ratio right | `resizeEvent(width, height)` |
| Do something later | `schedule<&T::method>(milliseconds, *this)` |
| React to a button, a collision, the end of a clip | Connect to its [signal](patterns/signals.md) in `initialize()` |
| Load a level while the game runs | `update`, inside a `Utils::AllowAllocationScope`, then `restartAllocationWarmup()`; see [Memory and frames](patterns/memory-and-frames.md) |
| Stop for a menu | Keep a `PauseToken` |

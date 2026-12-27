# Architecture

This page explains how the engine is put together: its layers, its modules, where code lives and how the optional modules plug into the core without the core knowing about them.

## The layers

```mermaid
flowchart TD
    Game["Your game<br/>(a class derived from Framework::Game)"]
    Platform["Platform layer<br/>framework/windows · posix · web"]
    Framework["Framework<br/>Game, Scheduler, InputDispatcher, Display, FileSystem"]
    Modules["Optional modules<br/>physics · audio · ui · animations · ai · particles · sprites · terrains · gamepads"]
    Scenes["Scenes<br/>Scene, Node, SceneLoader, Bundle, Properties"]
    Render["Graphics and renderer<br/>Model, Mesh, Material, Effect, Texture, Camera, Light"]
    Base["Foundations<br/>core (Signal, Result, Factory, ...) · math · utils (Logger, YAML, allocation stats) · input"]

    Platform -->|"calls frame() once per frame,<br/>delivers input"| Framework
    Framework -->|"initialize, update, render, events"| Game
    Framework -->|"update, lateUpdate, input first"| Modules
    Game --> Scenes
    Game --> Modules
    Modules --> Scenes
    Scenes --> Render
    Render --> Base
    Modules --> Base
```

The diagram shows who calls whom. The platform calls the framework, which runs the modules and your game. Both use the scenes, which use the renderer, and every layer rests on the foundations.

- **The platform layer** owns the window and the GL context, reads input, and calls `Game::frame()` once per frame. There is one per platform, and only one is built.
- **The framework** runs the frame: timers, then the modules, then your game, then drawing. It also hands input to the modules first and to your game second. See [The game loop](game-loop.md).
- **Your game** derives from `Framework::Game` and overrides `initialize`, `update`, `render` and the input events it wants.
- **The modules** are optional parts of the engine. Each one adds its per-frame work, and sometimes its own parts of scene files and node components.
- **Scenes, graphics and the renderer** are the core of a 3D engine: a tree of nodes, the things they draw, and the GL code that draws them.
- **The foundations** are small building blocks that every layer uses: signals, results, factories, math, logging.

## Core and optional modules

The engine is one always-built library, `oneplay-core`, and nine optional ones.

| Library | Folder | Namespace | Always built |
| --- | --- | --- | --- |
| `oneplay-core` | `core/oneplay/core` | `OnePlay::Core` | yes |
| | `core/oneplay/utils` | `OnePlay::Utils` | yes |
| | `core/oneplay/math` | `OnePlay::Math` | yes |
| | `core/oneplay/framework` | `OnePlay::Framework` | yes |
| | `core/oneplay/input` | `OnePlay::Input` | yes |
| | `core/oneplay/graphics` | `OnePlay::Graphics` | yes |
| | `core/oneplay/renderer` | `OnePlay::Renderer` | yes |
| | `core/oneplay/scenes` | `OnePlay::Scenes` | yes |
| `oneplay-animations` | `animations/oneplay/animations` | `OnePlay::Animations` | `ONEPLAY_ANIMATION` |
| `oneplay-physics` | `physics/oneplay/physics` | `OnePlay::Physics` | `ONEPLAY_PHYSICS` |
| `oneplay-ai` | `ai/oneplay/ai` | `OnePlay::AI` | `ONEPLAY_AI` |
| `oneplay-gamepads` | `gamepads/oneplay/gamepads` | `OnePlay::Gamepads` | `ONEPLAY_GAMEPAD` |
| `oneplay-ui` | `ui/oneplay/ui` | `OnePlay::UI` | `ONEPLAY_UI` |
| `oneplay-audio` | `audio/oneplay/audio` | `OnePlay::Audio` | `ONEPLAY_AUDIO` |
| `oneplay-particles` | `particles/oneplay/particles` | `OnePlay::Particles` | `ONEPLAY_PARTICLES` |
| `oneplay-sprites` | `sprites/oneplay/sprites` | `OnePlay::Sprites` | `ONEPLAY_SPRITES` |
| `oneplay-terrains` | `terrains/oneplay/terrains` | `OnePlay::Terrains` | `ONEPLAY_TERRAIN` |

[Engine modules](modules.md) describes what each optional module adds.

### Why the module name appears twice

A path like `physics/oneplay/physics/PhysicsController.h` has two parts:

- **`physics/`** is the module's *include root*. CMake adds it to the include path only when the build has the module.
- **`oneplay/physics/PhysicsController.h`** is what code writes in `#include <oneplay/physics/PhysicsController.h>`.

So when a module is off, its headers are not on the include path at all. Core code that tried to include a physics header would not compile in a build without physics, such as the `minimal` preset. That is what keeps the core independent of the modules.

### Namespaces

Each folder's code is in a namespace named after the folder. A folder whose main class has the folder's name uses the plural, so the class and the namespace never share a name: `Scenes::Scene`, `Animations::Animation`, `Terrains::Terrain`.

A few things every module uses, such as `print`, `kPi` and `emptyString()`, are in `OnePlay` itself, from `oneplay/Base.h`.

## The folders

```
OnePlayLib/
├── core/oneplay/        # Always built
│   ├── Base.h           # Included first by every file: standard headers, logging, math constants
│   ├── GL.h             # The OpenGL or OpenGL ES 3 headers, for the engine's .cpp files only
│   ├── GlTypes.h        # OpenGL's names as plain integers, for the headers
│   ├── core/            # Concepts, factories, type IDs and other small building blocks
│   ├── utils/           # Logging, YAML reader, leak detection, memory use
│   │   ├── windows/     # Leak-report stack traces with dbghelp
│   │   ├── posix/       # Leak-report stack traces with backtrace()
│   │   └── web/         # Heap use in the browser
│   ├── math/            # Vectors, matrices, quaternions, transforms, curves
│   ├── framework/       # Game, platform, file system
│   │   ├── windows/     # Win32 platform layer and WinMain
│   │   ├── posix/       # SDL3 platform layer and main() for Linux
│   │   └── web/         # Emscripten platform layer
│   ├── input/           # Keyboard, mouse, touch, gestures, gamepad state
│   ├── graphics/        # Meshes, models, lights, bounding volumes, images
│   ├── renderer/        # Camera, materials, textures, frame buffers
│   └── scenes/          # Scene, nodes, scene and bundle loading
├── ai/oneplay/ai/                   # AI agents and state machines
├── animations/oneplay/animations/   # Animations and animation clips
├── audio/oneplay/audio/             # Audio sources, listener, OpenAL
├── gamepads/oneplay/gamepads/       # Physical gamepads: XInput, SDL, the browser's Gamepad API
├── particles/oneplay/particles/     # Particle emitters
├── physics/oneplay/physics/         # Bullet physics
├── sprites/oneplay/sprites/         # Sprites and tile sets
├── terrains/oneplay/terrains/       # Height-map terrain
├── ui/oneplay/ui/                   # Forms, controls, themes, fonts, text, virtual gamepads
└── res/                             # Shaders, logo, materials, UI design
samples/                             # Executable samples (see the main README)
├── common/                          # FreeCamera and OnePlayAll.h, shared by the samples
└── web/                             # The test page each web sample gets
tools/
├── convert_to_yaml.py               # Converts older data files to YAML
├── properties-check/                # Checks the YAML reader and each conversion
├── check.sh                         # Runs every check a change must pass
├── format.sh                        # Formats the sources with clang-format
└── tidy.sh                          # Runs clang-tidy
tests/                               # Unit, heap and compile-fail tests
docs/                                # The developer guide
branding/                            # OnePlay logos and icons
```

## How a module joins the build

Everything below happens in [`OnePlayLib/CMakeLists.txt`](../OnePlayLib/CMakeLists.txt).

1. **An option** turns the module on: `option(ONEPLAY_PHYSICS ... ON)`.
2. **`oneplay_add_module(physics ...)`** makes the static library `oneplay-physics`. It globs the module's sources, keeps the current platform's folder and drops the others, links `oneplay-core`, and adds the include root. `DEPENDS` names other optional modules it needs; the configure stops with a message if one is off.
3. **`ONEPLAY_MODULE_ORDER`** lists the modules in the order the game runs them: `animations physics ai gamepads ui audio particles sprites terrains`. Animation, physics and AI update before your game's `update`; forms and audio finish after it.
4. **CMake generates three files** into `build/<preset>/OnePlayLib/generated/`:
   - `EngineModules.cpp` defines `Framework::registerEngineModules(Game&)`. It calls each enabled module's `registerModule(game)`, in `ONEPLAY_MODULE_ORDER`. CMake finds that function by globbing the module folder for `*Module.h` and reading the first `namespace OnePlay::X` line in it.
   - `oneplay/OnePlay.h` includes every public header of the enabled modules.
   - `oneplay/Version.h` holds the engine's version, as `OnePlay::kVersion`.
5. **`OnePlayLib`** is an interface target that links `oneplay-core`, every enabled module, and compiles the generated `EngineModules.cpp` into the game. A game links only `OnePlayLib` and needs no `#if` for modules.
6. **vcpkg** installs a module's third-party libraries only when the module is on: `audio` and `physics` are features in [`vcpkg.json`](../vcpkg.json), chosen at the top of the root `CMakeLists.txt`.

When the game starts, `Game::startup()` calls `registerEngineModules(*this)`. Each module's `registerModule` then adds its `Framework::Module` and its scene-file loaders.

## How modules plug into the core

The core never names a module type. It offers extension points, and each module fills them in when it registers. These are the extension points, from the most common:

| Extension point | What a module gives it | Examples |
| --- | --- | --- |
| [`Framework::Module`](../OnePlayLib/core/oneplay/framework/Module.h) | An object the game runs every frame and offers input to. Found with `game->getModule<T>()`. | `PhysicsController`, `AudioController`, `UIController`, `AnimationController`, `AIController`, `GamepadController` |
| [`Scenes::NodeComponent`](../OnePlayLib/core/oneplay/scenes/NodeComponent.h) | Per-node data. A node holds at most one of each type; `node->getComponent<T>()` finds it. | `AudioSource`, `PhysicsCollisionObject`, `AIAgent` |
| [`Graphics::Drawable`](../OnePlayLib/core/oneplay/graphics/Drawable.h) | Something a node draws. | `Model` (core), `Sprite`, `TileSet`, `ParticleEmitter`, `Terrain`, `Text`, `Form` |
| [`SceneLoader::addNodePropertyLoader`](../OnePlayLib/core/oneplay/scenes/SceneLoader.h) | Loads a node property of a `.scene.yaml` file. | `collisionObject`, `audio`, `particle`, `sprite`, `tileset`, `terrain`, `text` |
| [`SceneLoader::addSceneSectionLoader`](../OnePlayLib/core/oneplay/scenes/SceneLoader.h) | Loads a section of a scene file after every node exists. | `physics` (gravity and constraints) |
| Function tables | Functions the core calls through a pointer the module sets. | `AnimationTarget::setAnimationFunctions`: the core can ask for an animation, and gets none in a build without the module. |
| Observers | Plain function pointers the core calls. | `Scene::addActiveCameraObserver`: the audio listener follows the active camera. |
| Narrow interfaces | Abstract classes in the core that a module implements. | `IParticleEmission` and friends in `graphics/`, implemented by `ParticleEmitter`. |

The physics module's [`registerModule`](../OnePlayLib/physics/oneplay/physics/PhysicsModule.cpp) shows three of these at once:

```cpp
void registerModule(Game& game) noexcept {
    game.addModule(std::make_unique<PhysicsController>());
    SceneLoader::addNodePropertyLoader({.name = "collisionObject",
                                        .load = &loadCollisionObject,
                                        .afterOtherProperties = true,
                                        .readsAttributes = {"rigidBodyModel", "collisionMesh"}});
    SceneLoader::addSceneSectionLoader({.name = "physics", .load = &loadPhysics});
}
```

**The rule:** if the core needs something from a module, add an extension point to the core and have the module fill it in. Never include a module header from `core/`.

## Platform code

Code that differs per platform lives in a platform folder next to the shared code: `windows/`, `posix/` (Linux, with SDL3) or `web/` (Emscripten).

```
framework/
├── Game.cpp, Platform.h, ...           shared
├── windows/PlatformWindows.cpp, oneplay-main-windows.cpp
├── posix/PlatformSdl.cpp, oneplay-main-posix.cpp
└── web/PlatformWeb.cpp, oneplay-main-web.cpp
```

CMake sets `ONEPLAY_PLATFORM` to `windows`, `posix` or `web` from the target system, builds that folder, and skips the others. So the shared code has **no platform `#ifdef`s**. A platform without a `framework/<platform>/` folder builds the library only, without samples. To add platform code, declare a function in a shared header and define it once in each platform folder. The same pattern is used in `utils/` (stack traces, heap use) and `gamepads/` (XInput, SDL, the browser's Gamepad API).

The renderer is a second choice, separate from the platform: desktop OpenGL, or OpenGL ES 3 (`ONEPLAY_GLES`), which is also what WebGL 2 offers. Browser builds always use ES 3. The difference is kept inside `GL.h`, the shader prelude in `Effect.cpp`, and a few lines of `Display.cpp` and `Texture.cpp`.

## Public and internal headers

A game that includes the engine's headers compiles none of OpenGL's, Bullet's, OpenAL's, Vorbis', SDL's or `windows.h`. Only the engine's `.cpp` files include those, through a few internal headers:

| Internal header | Hides |
| --- | --- |
| `oneplay/GL.h`, `renderer/GlEnums.h`, `renderer/GlObjects.h` | OpenGL or OpenGL ES |
| `physics/Bullet.h`, `physics/detail/` | Bullet |
| `audio/OpenAL.h` | OpenAL |
| `<platform>/` folders, `utils/DebugNewStackTrace.h`, `utils/HeapUsage.h` | Win32, SDL, Emscripten |

`ONEPLAY_INTERNAL_HEADERS_REGEX` in `OnePlayLib/CMakeLists.txt` lists them, and the umbrella header `oneplay/OnePlay.h` leaves them out. [`tests/unit/PublicHeaders.cpp`](../tests/unit/PublicHeaders.cpp) fails to compile if a public header brings one in. [Hidden libraries](patterns/hidden-libraries.md) explains how a header can hold, say, a Bullet world without including Bullet.

## Third-party libraries

| Library | Used by | From |
| --- | --- | --- |
| libpng | Textures and images (core) | vcpkg |
| GLEW and OpenGL | Desktop GL renderer (core) | vcpkg, system |
| OpenGL ES 3 | ES renderer on Linux; WebGL 2 in browsers | system, Emscripten |
| SDL3 | Linux platform layer | vcpkg |
| Bullet | `physics` | vcpkg feature `physics` |
| OpenAL Soft, Ogg Vorbis | `audio` | vcpkg feature `audio`; Emscripten's own OpenAL in browsers |
| XInput | `gamepads` on Windows | Windows SDK |
| Tracy | Profiling, when `ONEPLAY_TRACY` is on | vcpkg feature `tracy` |
| Google Test | Tests only | downloaded by CMake (`FetchContent`) |

The engine reads YAML with its own reader; there is no YAML library.

## Where it came from

OnePlay started as [gameplay3d](https://github.com/gameplay3d/gameplay) and was modernised step by step. You will still see traces of it:

- **`.gpb` bundles** are gameplay3d's binary format for meshes, nodes, animations and fonts. The encoder that makes them from FBX files is not part of this repository.
- **Some names keep the old prefix**, such as the `GP_USE_MEM_LEAK_DETECTION` define.
- **Some doc comments are gameplay3d's**, written before the modernisation. When one disagrees with the code, the code is right.
- **Older data files** in gameplay3d's own text format can still be read; [`tools/convert_to_yaml.py`](../tools/convert_to_yaml.py) converts them.

# Glossary

The engine's terms, in one or two lines each, with where to read more.

| Term | Meaning |
| --- | --- |
| **Active camera** | The camera a scene draws with. The view and projection auto-bindings use it, and the audio listener follows it. `Scene::setActiveCamera`. |
| **Alias** | A short name for a file path, defined under `aliases` in `game.config.yaml` and used as `@name`. [Data files](data-files.md#references-between-files-urls) |
| **Allocation tag** | The part of the engine an allocation is counted under: `Loading`, `Physics`, `UI`, ... [Memory and frames](patterns/memory-and-frames.md#tags-who-allocated) |
| **Auto-binding** | A material parameter that the engine sets each draw from the node or the camera, such as `WORLD_VIEW_PROJECTION_MATRIX`. [Scenes and rendering](scenes-and-rendering.md#materials) |
| **Bundle (`.gpb`)** | gameplay3d's binary file of nodes, meshes, skins, animations and fonts. `Bundle`, `Scene::load`. |
| **Checked cast** | A cast that returns `nullptr` for an object of another type, without RTTI: `checkedCast<T>`, `drawableCast<T>`, `getControl<T>`. [Type safety](patterns/type-safety.md#checked-casts-without-rtti) |
| **Clip** | An `AnimationClip`: a range of an animation, played with a speed, repeat count and blending. |
| **Compile-fail test** | A test that passes only if a piece of misuse fails to compile. [Testing](testing.md#compile-fail-tests) |
| **Component** | A `NodeComponent`: per-node data an optional module attaches, such as an `AudioSource` or a collision object. One of each type per node. |
| **Connection** | A `ScopedConnection`: the subscriber's end of a signal. The signal calls it while it lives. [Signals](patterns/signals.md) |
| **Control** | A UI element: label, button, slider, text box, container, ... Made by `ControlFactory`, styled by a theme. |
| **Controller** | The `Framework::Module` of an optional module, such as `PhysicsController` or `AudioController`. |
| **Core** | `oneplay-core`, the always-built part of the engine: framework, scenes, graphics, renderer, math, input, utils, core. |
| **Drawable** | Anything a node can draw: `Model`, `Sprite`, `TileSet`, `ParticleEmitter`, `Terrain`, `Text`, `Form`. |
| **Effect** | A compiled and linked shader program: a vertex and fragment shader and a list of defines. Cached. |
| **Elapsed time** | The game milliseconds since the last running frame, passed to `update` and `render`. 0 while paused. |
| **Emit** | To call every connection of a signal. Only the signal's owner may. |
| **`ErrorCode`** | Why a `Result` holds no value: `FileNotFound`, `InvalidData`, `GpuError`, ... [Errors](patterns/errors.md#the-error-codes) |
| **Extension point** | A place where an optional module plugs into the core without the core naming it: modules, components, drawables, scene loaders, function tables, observers. [Architecture](architecture.md#how-modules-plug-into-the-core) |
| **Factory key** | `Core::FactoryKey<T>`: a passkey that only `T` (and its maker) can make, so only its factories can call its constructors. [Ownership](patterns/ownership.md#factories-and-factorykey) |
| **Form** | A drawable container of controls, loaded from a `.form.yaml` file. |
| **Frame** | One call of `Game::frame()`: timers, module updates, your update, module late updates, your render. [The game loop](game-loop.md#a-frame) |
| **Game time** | Milliseconds of running game, excluding time paused. `Game::getGameTime()`. |
| **Handle** | `Core::Handle<T>`: a 32-bit index and generation for a pooled object the engine may destroy. A stale handle finds nothing. |
| **Held screen** | A screen, such as a splash, that `Game::frame()` keeps drawing instead of the game until a minimum time has passed. `ScreenDisplayer`. |
| **Include root** | The outer folder of a module (`physics/` in `physics/oneplay/physics/`), added to the include path only when the module is built. |
| **`InPlacePimpl`** | A class's private part kept inside the object instead of on the heap, so its header can hide a library. [Hidden libraries](patterns/hidden-libraries.md) |
| **Internal header** | A header only the engine's `.cpp` files include, because it includes OpenGL, Bullet, OpenAL or a platform's headers. |
| **Intrusive list** | A list whose links are inside its elements, so adding one allocates nothing. Signals use one. [Signals](patterns/signals.md#how-it-works-inside) |
| **`isKindOf`** | The override each class of a hierarchy gives so checked casts work without RTTI. |
| **Late update** | `Module::lateUpdate`, which runs after your game's update: forms, audio. |
| **Loading scope** | `Utils::LoadingScope`: allocations inside it are expected and tagged `Loading`. Every loader opens one. |
| **Log module** | The name a file's log messages carry, declared with `LOG_DECLARE_MODULE(Name)`. |
| **Material** | How to draw a model's part: one or more techniques, each with passes, each with an effect, parameters and render state. |
| **Mesh, mesh part** | A vertex buffer, and an index buffer that draws part of it with one primitive type. |
| **Module** | (1) An optional part of the engine, such as `physics`, and its library `oneplay-physics`. (2) A `Framework::Module`: an object the game runs every frame. |
| **Module order** | `ONEPLAY_MODULE_ORDER`: the order modules are registered, updated and offered input. |
| **No-allocation scope** | `Utils::NoAllocationScope`: an allocation inside it is unexpected. Every running frame after the warm-up is one. |
| **Node** | An element of the scene tree: a transform, with an optional drawable, camera, light and components. |
| **Node property loader** | A function a module registers to read its own property of a scene file's nodes, such as `collisionObject`. |
| **`OnePlayLib`** | The CMake target a game links: the core, every enabled module, and the generated `EngineModules.cpp`. |
| **Owner (of a signal)** | The class named first in `Signal<Owner, ...>`, the only one that may emit it. |
| **Pass** | One drawing of a model's part in a technique: an effect, parameters and render state. |
| **Passkey** | A parameter type that only chosen classes can make, so only they can call the function that takes it. See *Factory key*. |
| **Pause token** | `Game::PauseToken`: holds the game paused while it lives. |
| **Platform folder** | `windows/`, `posix/` or `web/` inside a folder: code for one platform, built only there. |
| **`Properties`** | The tree every data file is read into: namespaces and text properties. [Data files](data-files.md) |
| **Purge** | `Game::purgeUnused()`: forget cached assets that nobody holds any more. |
| **`Result`** | `Core::Result<T>`: a value, or an `ErrorCode`. `std::expected`'s subset. [Errors](patterns/errors.md) |
| **Scene** | A tree of nodes with an active camera, made in code or loaded from `.scene.yaml` or `.gpb`. |
| **Scene section loader** | A function a module registers to read a section of a scene file, such as `physics`, after every node exists. |
| **Signal** | `Core::Signal<Owner, Args...>`: a list of functions to call when something happens. [Signals](patterns/signals.md) |
| **State block** | `RenderState::StateBlock`: culling, depth and blend settings for a pass. |
| **Technique** | One way of drawing a material, of several it may offer. |
| **Theme** | A `.theme.yaml` file of styles, images and fonts for controls. |
| **The tour** | `sample-browser --all <seconds>`: runs every browser sample. In a debug build, it fails on per-frame allocations and stops at a GL error. [Testing](testing.md#the-sample-tour) |
| **Type id** | `Core::typeId<T>()`: a unique address per type, used to find modules and components without RTTI. |
| **Umbrella header** | The generated `oneplay/OnePlay.h`, which includes every public header of the build's modules. |
| **Unexpected allocation** | A heap allocation inside a no-allocation scope and outside an allow scope. Counted, then warned about or stopped at. |
| **Warm-up** | The 30 frames after start or `restartAllocationWarmup()` that may allocate. |

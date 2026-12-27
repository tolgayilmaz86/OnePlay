# How-To Recipes

Step-by-step instructions for the changes newcomers make most often. Each recipe links to the page that explains the why.

- [Write a new game](#write-a-new-game)
- [Add a page to the browser sample](#add-a-page-to-the-browser-sample)
- [Add an event to an engine class](#add-an-event-to-an-engine-class)
- [Load a new kind of file](#load-a-new-kind-of-file)
- [Read a new node property from scene files](#read-a-new-node-property-from-scene-files)
- [Attach new data to nodes](#attach-new-data-to-nodes)
- [Add a control type](#add-a-control-type)
- [Add an optional module](#add-an-optional-module)
- [Add platform-specific code](#add-platform-specific-code)
- [Load a level while the game runs](#load-a-level-while-the-game-runs)

---

## Write a new game

A game in this repository is a sample: a folder in `samples/` and a line in `samples/CMakeLists.txt`.

**1. Make the folder.**

```
samples/mygame/
├── src/
│   ├── MyGame.h
│   └── MyGame.cpp
├── res/                 your scenes, materials, textures; the build adds res/shaders
└── game.config.yaml
```

```yaml
# game.config.yaml
window: {title: My Game, width: 1280, height: 720, fullscreen: false}
```

**2. Write the game class.**

```cpp
// MyGame.h
#pragma once

#include <oneplay/framework/Game.h>
#include <oneplay/scenes/Scene.h>

class MyGame final : public OnePlay::Framework::Game {
protected:
    void initialize() noexcept override;
    void finalize() noexcept override;
    void update(float elapsedTime) noexcept override;
    void render(float elapsedTime) noexcept override;
    void resizeEvent(unsigned int width, unsigned int height) noexcept override;

private:
    [[nodiscard]] bool drawNode(OnePlay::Scenes::Node* node) noexcept;

    OnePlay::Scenes::ScenePtr _scene;
};
```

```cpp
// MyGame.cpp
#include "MyGame.h"

#include <oneplay/graphics/Drawable.h>
#include <oneplay/renderer/Camera.h>

using namespace OnePlay;
using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Scenes;

namespace {
    LOG_DECLARE_MODULE(MyGame);
}

// The game instance the platform runs.
MyGame game;

//----------------------------------------------------------------------------
void
MyGame::initialize() noexcept {
    Core::Result<ScenePtr> scene = Scene::load("res/level.scene.yaml");
    if (!scene) {
        Log::Error("The game cannot run without its level ({}).", scene.error());
        exit(1);
        return;
    }
    _scene = *std::move(scene);
}

//----------------------------------------------------------------------------
void
MyGame::finalize() noexcept {
    _scene.reset();
}

//----------------------------------------------------------------------------
void
MyGame::update(float elapsedTime) noexcept {}

//----------------------------------------------------------------------------
void
MyGame::render(float elapsedTime) noexcept {
    clear(CLEAR_COLOR_DEPTH, Vector4(0.1f, 0.1f, 0.1f, 1.0f), 1.0f, 0);
    if (_scene)
        _scene->visit(this, &MyGame::drawNode);
}

//----------------------------------------------------------------------------
bool
MyGame::drawNode(Node* node) noexcept {
    if (Drawable* drawable = node->getDrawable())
        std::ignore = drawable->draw();
    return true;
}

//----------------------------------------------------------------------------
void
MyGame::resizeEvent(unsigned int width, unsigned int height) noexcept {
    if (_scene && _scene->getActiveCamera())
        _scene->getActiveCamera()->setAspectRatio(getAspectRatio());
}
```

**3. Add it to the build** in [`samples/CMakeLists.txt`](../samples/CMakeLists.txt), naming the optional modules it needs:

```cmake
oneplay_add_sample(mygame REQUIRES ui physics)
```

A build without one of those modules leaves the game out, with a message. With `ui` in the list, the build also copies the UI theme and the logo into `res/`.

**4. Build and run it from its folder:**

```powershell
cmake --build --preset debug --target sample-mygame
cd samples\mygame
..\..\build\debug\bin\sample-mygame.exe
```

For VS Code, copy one of the "Sample: ..." entries in `.vscode/launch.json`.

Read next: [The game loop](game-loop.md), and the [`viewer`](../samples/viewer/src/ViewerGame.cpp) and [`basketmaster`](../samples/basketmaster/src/) samples.

---

## Add a page to the browser sample

Each page of `sample-browser` is a class derived from `Sample` in `samples/browser/src/`. It registers itself in the menu:

```cpp
// MyFeatureSample.cpp
#include "MyFeatureSample.h"

#include "SamplesGame.h"

#if defined(ADD_SAMPLE)
ADD_SAMPLE("Graphics", "My Feature", MyFeatureSample, 20);   // group, title, class, order in the group
#endif
```

`Sample` has the same `initialize`, `finalize`, `update`, `render` and event functions as `Game`, so the code can move to a game with few changes. Declare your overrides `noexcept`: `Sample` does not ask for it, but `Game` does, and an override without it does not compile there. Replace the helpers that only `Sample` has, such as `enableFreeCamera` and `drawFrameRate`.

If the page needs an optional module the browser sample does not require, say so in `samples/CMakeLists.txt`. The page is then left out of builds without it:

```cmake
oneplay_source_requires(MyFeatureSample physics)
```

Then run the tour (`sample-browser --all 4`) to check that the new page draws, and allocates nothing per frame.

---

## Add an event to an engine class

See [Signals](patterns/signals.md).

1. **Declare the signal** as a public member, with the class as its owner and the sender as its first argument:

   ```cpp
   /** Sent when the door finishes opening. Keep the connection for as long as you listen. */
   Core::Signal<Door, Door*> onOpened;
   ```

2. **Emit it** from the class's own code: `onOpened.emit(this);`.
3. **If a callback may release the emitter**, keep it alive until `emit` returns. A click that closes a form releases the button that was clicked:

   ```cpp
   const auto self = weak_from_this().lock();   // Control::notify keeps itself alive the same way
   onClick.emit(this);
   ```

4. **Do not emit from a subclass.** Friendship is not inherited. If a subclass has an event its base does not, declare the signal on the subclass, with the subclass as owner.
5. **Test it** in `tests/unit/`: connect, emit, disconnect from a callback. If the event is in per-frame code, add a heap test that emitting allocates nothing.

---

## Load a new kind of file

See [Errors](patterns/errors.md) and [Memory and frames](patterns/memory-and-frames.md).

```cpp
/**
 * Loads a path from a .route.yaml file.
 *
 * @param url The file, and optionally a namespace in it: "res/routes.route.yaml#north".
 * @return The route; or FileNotFound, InvalidData (a file that does not parse, or a route of fewer
 *         than two points) or NotFound. The details are logged.
 */
[[nodiscard]] static Core::Result<RoutePtr> load(const std::string& url) noexcept;
```

```cpp
//----------------------------------------------------------------------------
Core::Result<RoutePtr>
Route::load(const std::string& url) noexcept {
    const Utils::LoadingScope loading;  // expected allocations, even in a frame

    auto properties = Properties::create(url);
    if (!properties)
        return fail(properties.error());           // logged by Properties::create

    std::vector<Vector3> points;
    // ... read them with get<Vector3>, checking each ...
    if (points.size() < 2) {
        Log::Error("Route '{}' needs at least two points; it has {}.", url, points.size());
        return fail(ErrorCode::InvalidData);
    }
    return std::make_shared<Route>(Core::FactoryKey<Route>{}, std::move(points));
}
```

Checklist:

- [ ] **Returns `Core::Result`**, is `[[nodiscard]]` and `noexcept`, and its comment lists the error codes it returns.
- [ ] **Opens a `Utils::LoadingScope`** at the top.
- [ ] **Logs each new failure once**, where it starts, with the file and the bad value; passes on failures from below without logging again.
- [ ] **For a binary format, checks every size and count against the data** before allocating or indexing.
- [ ] **Holds partly built GL objects** in `UniqueShader`, `UniqueBuffer` and the rest, so an early return frees them.
- [ ] **If the asset is shared**, caches it with a `weak_ptr` and clears empty entries in a `purgeUnused()`.
- [ ] **Tests** a good file, a missing file, and a malformed one (`TestFiles.h` writes files to the temporary folder).

---

## Read a new node property from scene files

A module adds its own node properties to `.scene.yaml` files when it registers. See [Architecture](architecture.md#how-modules-plug-into-the-core).

```cpp
void registerModule(Framework::Game& game) noexcept {
    SceneLoader::addNodePropertyLoader(
        {.name = "route",
         .load = [](Node& node, Properties& definition, const SceneLoader::NodePropertyContext& context) noexcept {
             // A route that does not load (the error is logged) leaves the node without one.
             if (Core::Result<RouteFollowerPtr> follower = RouteFollower::create(definition))
                 node.addComponent(*std::move(follower));
         }});
}
```

```yaml
node:
  - id: Bus
    route: res/routes.route.yaml#north
```

- **`name`** is both the attribute (`route: <url>`) and the child namespace (`route: {...}`) the loader handles.
- **`afterOtherProperties = true`** runs it after the node's transform and its other properties, as collision objects need.
- **`readsAttributes`** lists other node attributes the loader reads itself, which the scene loader then skips.
- **A failure leaves the node without the property.** It does not fail the scene.

For a section of the scene file, rather than a node property, use `SceneLoader::addSceneSectionLoader`. It runs after every node exists.

---

## Attach new data to nodes

Per-node data that an optional module owns is a [`NodeComponent`](../OnePlayLib/core/oneplay/scenes/NodeComponent.h). The core never needs to know the type.

```cpp
class RouteFollower : public Scenes::NodeComponent {
public:
    RouteFollower(Core::FactoryKey<RouteFollower>, RoutePtr route) noexcept
        : NodeComponent(Core::typeId<RouteFollower>())
        , _route(std::move(route)) {}

protected:
    void attachedTo(Scenes::Node* node) noexcept override { _node = node; }   // nullptr when removed
    void nodeEnabledChanged(bool enabled) noexcept override { _moving = enabled; }

private:
    Scenes::Node* _node{nullptr};   // raw: the node owns this component
    RoutePtr _route;
    bool _moving{true};
};

node->addComponent(follower);                              // replaces any RouteFollower it had
if (auto* f = node->getComponent<RouteFollower>()) { ... }
```

- **One component of each type per node.** `addComponent` replaces the one of the same type.
- **Never hold a `NodePtr` to your own node**; that is a reference cycle.
- **Override `cloneFor`** if a cloned node should get a copy.
- **Override `drivesWorldTransform` or `makesNodeStatic`** only if the component moves the node itself, as a rigid body does.

---

## Add a control type

1. **Derive from the closest control**, such as `Label` or `Button`.
2. **Override `isKindOf`** so `checkedCast` and `getControl<T>` work. This is required: a class that does not declare it cannot be cast to.

   ```cpp
   [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
       return type == Core::typeId<Dial>() || Slider::isKindOf(type);
   }
   std::string_view getTypeName() const noexcept override { return "Dial"; }
   ```

3. **Declare the signals it adds** with itself as owner: `Core::Signal<Dial, Dial*> onTurned;`.
4. **Give it a `create(Theme::Style*, Properties*)` function** and register it, so forms can name it:

   ```cpp
   std::ignore = ControlFactory::getInstance()->registerCustomControl("DIAL", &Dial::create);
   ```

   A control that is part of the engine is registered in `ControlFactory::registerStandardControls()` instead.
5. **Give it a style** in the theme, under its type name.
6. **Test it** in `tests/unit/UiTests.cpp`: creation from properties, `getControl<Dial>`, its signals.

---

## Add an optional module

See [Architecture](architecture.md#how-a-module-joins-the-build).

**1. The folder and the entry point.** Make `OnePlayLib/<folder>/oneplay/<folder>/`, with a namespace named after the folder (`OnePlay::<Folder>`). Its entry header is `<Name>Module.h`:

```cpp
#pragma once

#include <oneplay/Base.h>

namespace OnePlay::Framework {
    class Game;
}  // namespace OnePlay::Framework

namespace OnePlay::Weather {

    /**
     * Adds the weather module to a game: the weather controller and the "weather" node property of
     * .scene files. Framework::registerEngineModules calls it when the build has the module.
     */
    void registerModule(Framework::Game& game) noexcept;

}  // namespace OnePlay::Weather
```

CMake finds the entry header by globbing for `*Module.h` in the module's folder, and the namespace by reading the first line that starts with `namespace OnePlay::` and is not `Framework`. Keep both forms exactly.

**2. The controller**, if the module has per-frame work:

```cpp
class WeatherController final : public Framework::Module {
public:
    WeatherController() noexcept : Module(Core::typeId<WeatherController>()) {}
    void update(float elapsedTime) noexcept override;
};
```

`registerModule` adds it with `game.addModule(std::make_unique<WeatherController>())`, and adds any scene loaders.

**3. CMake,** in [`OnePlayLib/CMakeLists.txt`](../OnePlayLib/CMakeLists.txt):

```cmake
option(ONEPLAY_WEATHER "Rain, snow and wind (the weather module)" ON)
# ...
set(ONEPLAY_MODULE_ORDER animations physics ai gamepads ui audio particles sprites terrains weather)
# ...
if(ONEPLAY_WEATHER)
    oneplay_add_module(weather DEPENDS particles)
endif()
```

- **Place it in `ONEPLAY_MODULE_ORDER`** where its update must run relative to the others.
- **`DEPENDS`** names other optional modules it needs. The `if` must come after theirs.
- **A third-party library** links `PRIVATE` to the module and `INTERFACE` to `oneplay-internal`. If vcpkg provides it, add a feature to `vcpkg.json` and the module to the `foreach(module IN ITEMS AUDIO PHYSICS)` list at the top of the root `CMakeLists.txt`.
- **A header that includes the library** is internal: add it to `ONEPLAY_INTERNAL_HEADERS_REGEX`. See [Hidden libraries](patterns/hidden-libraries.md).

**4. The rest of the repository:**

- [ ] Turn the option off (`"ONEPLAY_WEATHER": "OFF"`) in the `minimal`, `linux-gcc-minimal` and `web-minimal-release` presets in [`CMakePresets.json`](../CMakePresets.json). They name each module, so a new one stays on until you add it.
- [ ] Declare the namespace and add a `using namespace` in [`samples/common/OnePlayAll.h`](../samples/common/OnePlayAll.h).
- [ ] Add tests in `tests/unit/<Name>Tests.cpp`, listed in `module_tests` in `tests/CMakeLists.txt`.
- [ ] If its update allocates under its own name, add an `AllocationTag` (and its name in `AllocationStats.cpp`, and `kAllocationTagCount`), and override `getAllocationTag()`.
- [ ] Add it to the module tables in the [README](building.md#choosing-engine-modules) and in [Engine modules](modules.md).
- [ ] Build both the full `debug` preset and the `minimal` preset. The second proves that nothing in the core includes the new module.

---

## Add platform-specific code

The shared code has no platform `#ifdef`s. See [Architecture](architecture.md#platform-code).

1. **Declare the function in a shared header**, in the folder where it belongs:

   ```cpp
   // utils/HeapUsage.h
   namespace OnePlay::Utils {
       /** Returns how much heap memory the process uses, as far as the platform can tell. */
       [[nodiscard]] HeapUsage getHeapUsage() noexcept;
   }
   ```

2. **Define it once per platform**, in `utils/windows/HeapUsage.cpp`, `utils/posix/HeapUsage.cpp` and `utils/web/HeapUsage.cpp`. CMake builds the current platform's folder and skips the others; no CMake change is needed.
3. **If the header itself names platform types**, make it internal: add it to `ONEPLAY_INTERNAL_HEADERS_REGEX`.
4. **Build on every platform you can**, at least Windows and Linux (WSL works). A platform folder you did not touch can still fail to link if you forgot its definition.

The one place where a `#ifdef` is right is the renderer's choice of OpenGL or OpenGL ES, which is not a platform: it is kept inside `GL.h` and `Effect.cpp`.

---

## Load a level while the game runs

See [Memory and frames](patterns/memory-and-frames.md#allowing-an-allocation).

```cpp
void MyGame::enterLevel(int number) noexcept {
    const Utils::AllowAllocationScope loading;    // this frame's loading may allocate

    _level.reset();                               // let the old one go first
    purgeUnused();                                // and forget its assets

    std::array<char, 64> path;
    Utils::formatTo(path, "res/level{}.scene.yaml", number);
    if (Core::Result<ScenePtr> scene = Scene::load(path.data()))
        _level = *std::move(scene);

    restartAllocationWarmup();                    // the level's first frames make GPU objects
}
```

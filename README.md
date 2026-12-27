<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="branding/oneplay/oneplay-logo-horizontal-on-dark.png">
    <img src="branding/oneplay/oneplay-logo-horizontal.png" alt="OnePlay" width="420">
  </picture>
</h1>

<p align="center">
  <strong>A modular C++20 game engine for small devices, desktops and the web.</strong>
</p>

<p align="center">
  <a href="https://tolgayilmaz86.github.io/OnePlay/">Try the web demo</a> ·
  <a href="https://github.com/tolgayilmaz86/OnePlay/releases">Download the libraries</a> ·
  <a href="docs/README.md">Read the docs</a>
</p>

<p align="center">
  <a href="LICENSE.txt"><img src="https://img.shields.io/badge/License-Apache%202.0-blue.svg" alt="License: Apache 2.0"></a>
  <a href="docs/building.md"><img src="https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20Web-lightgrey.svg" alt="Platforms: Windows, Linux and web"></a>
  <a href="docs/cpp-techniques.md"><img src="https://img.shields.io/badge/C%2B%2B-20-blue.svg" alt="Language: C++20"></a>
</p>

![The racer sample: a red car drives along a winding road through hills and autumn trees, at 123 km/h](docs/images/racer.jpg)

OnePlay is a 3D game engine for devices with little memory and processing power. The same game runs as a Windows program, as a Linux program and inside a web page. You build only the engine modules your game needs, so a small game stays small.

## Contents

- [Highlights](#highlights)
- [Modular by design](#modular-by-design)
- [Built for limited hardware](#built-for-limited-hardware)
- [Gallery](#gallery)
- [Features](#features)
- [Quick start](#quick-start)
- [A small game](#a-small-game)
- [Samples](#samples)
- [Documentation](#documentation)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [License](#license)

## Highlights

- **Three platforms, one code base.** Windows (Win32 and OpenGL), Linux (SDL3 with OpenGL or OpenGL ES 3) and browsers (WebAssembly and WebGL 2).
- **Modular.** Nine of the engine's modules are optional. Leaving them all out makes a game's program about 80% smaller.
- **Light on resources.** Every sample's web build runs in 32 MB of heap, and the engine allocates none of it in a running frame.
- **Mistakes caught by the compiler.** Angles have units, flags have types, and an ignored error does not compile.
- **Errors you can handle.** Loading a missing or corrupt file returns a `Core::Result`. The engine does not end your program.
- **Plain-text data.** Scenes, materials, forms, themes and game settings are YAML files.

## Modular by design

A page that shows one 3D model should not have to download physics, audio and a UI. So each of those is a module that you can turn off:

```sh
cmake --preset release -DONEPLAY_AUDIO=OFF -DONEPLAY_PHYSICS=OFF
```

This is the `viewer` sample, which needs no optional module, in release builds:

| Build | All modules | No optional module |
| --- | --- | --- |
| Windows program | 1,296 KB | 263 KB |
| WebAssembly, compressed with gzip | 561 KB | 113 KB |

- **No unused libraries.** A build without physics does not install Bullet, and one without audio does not install OpenAL or Ogg Vorbis.
- **No `#if` in your game.** CMake links and registers the modules that the build has.
- **A core that stands alone.** It never names a module's type, so the compiler reports any dependency that creeps in.
- **Room for your own.** A new module plugs in through the same extension points as the built-in ones.

[Choosing engine modules](docs/building.md#choosing-engine-modules) lists the options, and [Architecture](docs/architecture.md#how-modules-plug-into-the-core) explains the extension points.

## Built for limited hardware

OnePlay's main target is a web page on a small device, such as a Raspberry Pi Compute Module 4. That target shapes the whole engine:

- **Little memory.** In the web build, the `racer`, `character` and `spaceship` samples each stay within 16 MB of heap. The tour of all 21 browser samples peaks at 30 MB.
- **No allocation in a running frame.** The engine allocates while it loads and then reuses what it has, so the heap does not fragment over hours of play. Debug builds report any frame that breaks this rule.
- **One thread is enough.** The game loop never sleeps or waits, and streamed audio needs no thread of its own.
- **Lean code.** The engine is built without exceptions and without run-time type information (RTTI).
- **Modest graphics needs.** OpenGL ES 3 or WebGL 2 is enough.
- **Older embedded browsers.** The web build supports Chromium 83, which includes Qt WebEngine 5.15.

[Memory and frames](docs/patterns/memory-and-frames.md) explains how the engine keeps to this, and how to check your own game.

## Gallery

These pictures come from the [samples](#samples) in this repository.

<table>
  <tr>
    <td width="50%"><img src="docs/images/character.jpg" alt="A boy walks past a table and stools in a playroom, with shadows on the wooden floor"><br><strong>Character:</strong> animation clips and a physics character</td>
    <td width="50%"><img src="docs/images/basketmaster.jpg" alt="A basketball in front of a hoop at night, with score, distance and shot power on the screen"><br><strong>Basket Master:</strong> a small complete game</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/terrain.jpg" alt="A hilly landscape with rocks and a cloudy sky, beside a panel of terrain options"><br><strong>Terrain:</strong> height maps with levels of detail</td>
    <td width="50%"><img src="docs/images/water.jpg" alt="A pond of rippled water between grassy banks"><br><strong>Water:</strong> reflection and refraction</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/particles.jpg" alt="A bright orange fire between two panels of sliders that change its particles"><br><strong>Particles:</strong> an editor for emitters</td>
    <td width="50%"><img src="docs/images/billboards.jpg" alt="A field of tall grass under a blue sky, with an on-screen joystick and buttons"><br><strong>Billboards:</strong> a field of grass, with a virtual gamepad</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/physics.jpg" alt="A yellow duck, a red ball, a green box and a blue capsule on the floor of a grey room"><br><strong>Physics:</strong> collision shapes</td>
    <td width="50%"><img src="docs/images/sprites.jpg" alt="A cartoon character stands on a grassy cliff above water in a side view"><br><strong>Sprites:</strong> 2D scenes and tile sets</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/images/spaceship.jpg" alt="A metal and glass spaceship hovers in a blue tunnel, with its engine glowing"><br><strong>Spaceship:</strong> touch and mouse control</td>
    <td width="50%"><img src="docs/images/scene.jpg" alt="A sphere, a cone, a box, a ring and a yellow duck, each lit from one side"><br><strong>Scenes:</strong> loaded from a YAML file</td>
  </tr>
</table>

## Features

Every build has the core. The other modules are optional, and each has a CMake option that turns it off.

| Module | What you get |
| --- | --- |
| **Core** | Scene graph, models, materials, cameras and picking. Directional, point and spot lights, with bump maps. Rendering to textures for post-processing. Keyboard, mouse, touch and gesture input. |
| `animations` | Keyframe animation of nodes, materials and controls. Clips that blend, cross-fade and signal events, and skinned characters. |
| `physics` | Rigid bodies, characters, vehicles, ghost objects and constraints, on Bullet. |
| `ui` | Forms with buttons, sliders, text boxes and layouts. Themes, fonts and virtual gamepads. |
| `audio` | 3D sound sources and streamed music, on OpenAL and Ogg Vorbis. |
| `particles` | Particle emitters, set up in YAML or in code. |
| `sprites` | Sprites, sprite sheets and tile sets. |
| `terrains` | Height-map terrain with levels of detail and blended texture layers. |
| `ai` | Agents with state machines, and messages between them. |
| `gamepads` | Physical gamepads through XInput, SDL and the browser's Gamepad API. |

[Engine modules](docs/modules.md) describes each one.

**For developers:**

- **Tests.** Unit tests, heap tests that find leaks, and compile-fail tests that prove misuse does not compile.
- **Checks.** Presets for leak detection and sanitizers, plus clang-tidy and clang-format scripts.
- **Profiling.** Allocation statistics for each module, and optional [Tracy](https://github.com/wolfpld/tracy) support.
- **Clean headers.** No public header brings in OpenGL, Bullet, OpenAL or `windows.h`.

## Quick start

These steps build and start the sample browser on Windows.

1. **Install the tools:** Visual Studio 2022 with "Desktop development with C++", CMake 3.26 or later, Ninja, and [vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` pointing at it.
2. **Get the code**, in a Developer PowerShell for VS 2022:

   ```powershell
   git clone https://github.com/tolgayilmaz86/OnePlay.git
   cd OnePlay
   ```

3. **Build it.** The first configure also builds the third-party libraries, which takes several minutes:

   ```powershell
   cmake --preset debug
   cmake --build --preset debug
   ```

4. **Run a sample** from its own folder, because it loads its files from there:

   ```powershell
   cd samples\browser
   ..\..\build\debug\bin\sample-browser.exe
   ```

To use the engine in a project of your own without building it, download a [library package](docs/building.md#library-packages).

For another platform or editor, see:

- [Linux (GCC)](docs/building.md#linux-gcc)
- [Web (Emscripten)](docs/building.md#web-emscripten)
- [VS Code](docs/building.md#vs-code)
- [Visual Studio](docs/building.md#visual-studio)

## A small game

This game loads a scene and a menu from YAML files, and kicks a ball when the player clicks a button:

```cpp
#include <oneplay/OnePlay.h>

using namespace OnePlay;
using namespace OnePlay::Physics;
using namespace OnePlay::Scenes;
using namespace OnePlay::UI;

class HelloGame final : public Framework::Game {
    void initialize() noexcept override {
        Core::Result<ScenePtr> scene = Scene::load("res/level.scene.yaml");
        Core::Result<FormPtr> menu = Form::create("res/menu.form.yaml");
        if (!scene || !menu) {
            exit(1);  // the loaders have logged which file is wrong, and why
            return;
        }
        _scene = *std::move(scene);
        _menu = *std::move(menu);

        if (Button* kick = _menu->getControl<Button>("kick"))
            _kickClicked = kick->onClick.connect<&HelloGame::kickBall>(*this);
    }

    void render(float elapsedTime) noexcept override {
        clear(CLEAR_COLOR_DEPTH, Math::Vector4(0.1f, 0.1f, 0.1f, 1.0f), 1.0f, 0);
        _scene->visit(this, &HelloGame::drawNode);
        std::ignore = _menu->draw();
    }

    void update(float elapsedTime) noexcept override {}

    void finalize() noexcept override {
        _menu.reset();
        _scene.reset();
    }

    bool drawNode(Node* node) noexcept {
        if (Graphics::Drawable* drawable = node->getDrawable())
            std::ignore = drawable->draw();
        return true;
    }

    void kickBall(Control*) noexcept {
        if (Node* ball = _scene->findNode("ball"))
            if (auto* body = getCollisionObject<PhysicsRigidBody>(*ball))
                body->applyImpulse(Math::Vector3(0.0f, 4.0f, -8.0f));
    }

    ScenePtr _scene;
    FormPtr _menu;
    Core::ScopedConnection _kickClicked;  // ends by itself when the game or the button goes
};

HelloGame game;  // the instance the platform runs
```

[Write a new game](docs/how-to.md#write-a-new-game) shows the folder, the settings file and the CMake line that go with it. To run a game in a page of your own, see [Embedding the engine in a web page](docs/building.md#embedding-the-engine-in-a-web-page).

## Samples

Each sample is in `samples/<name>` and builds as `sample-<name>`. A build that lacks a module leaves out the samples that need it.

| Sample | What it shows | Modules it needs |
| --- | --- | --- |
| `browser` | A menu of 21 small samples: graphics, input, media and physics | `ui` |
| `basketmaster` | Shoot a basketball into the hoop from anywhere on the court | `ui`, `audio`, `physics`, `particles` |
| `character` | A character that walks, jumps and kicks a basketball | `ui`, `physics`, `animations` |
| `racer` | A car to drive on a track, with vehicle physics and sound | `ui`, `audio`, `physics`, `animations` |
| `spaceship` | A spaceship that you push with the mouse or a finger | `ui`, `audio` |
| `viewer` | Coloured blocks to pick and drag; the smallest complete game to read | none |

## Documentation

The [developer guide](docs/README.md) lists every page. Good places to start:

| Page | Read it to |
| --- | --- |
| [Getting started](docs/getting-started.md) | Build, run and test for the first time |
| [Building](docs/building.md) | Look up a preset, a CMake option or a platform |
| [Architecture](docs/architecture.md) | See how the layers and modules fit together |
| [How-to recipes](docs/how-to.md) | Add a game, a control, a module or a test |
| [Design decisions](docs/design-decisions.md) | Learn why the engine is built this way, and what each choice costs |
| [Modernization](docs/modernization.md) | Compare older C++ with the C++20 that replaced it |
| [Changelog](CHANGELOG.md) | See what changed in each version |

## Roadmap

- [ ] Compress textures (ETC2) and make asset packs smaller for the browser
- [ ] Extend the tests
- [ ] Consider an entity component system (ECS)

## Contributing

Contributions are welcome. Before you open a pull request:

1. **Follow the [code conventions](docs/conventions.md)** and the [patterns](docs/patterns/README.md).
2. **Format your code** with `tools/format.sh`, which needs clang-format 21.
3. **Run `tools/check.sh`.** It checks the format, builds with warnings as errors, and runs the tests and clang-tidy.
4. **Run the sample tour** on each platform you changed: `sample-browser --all 4`, from `samples/browser`. In a debug build it fails if a sample allocates memory in its running frames.

On Windows, run the scripts from Git Bash. [Testing](docs/testing.md) explains each check.

## License

OnePlay is licensed under the Apache License 2.0. See [LICENSE.txt](LICENSE.txt).

It is based on [gameplay3d](https://github.com/gameplay3d/gameplay), which is also licensed under the Apache License 2.0. The code has been modified since.

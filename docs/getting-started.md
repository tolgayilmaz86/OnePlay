# Getting Started

This page takes you from a fresh clone to a running sample and a passing test run. [Building](building.md) has the full build reference: every preset, every CMake option, Linux and the web.

## 1. Install the tools

On Windows you need:

- **Visual Studio 2022** with the "Desktop development with C++" workload.
- **CMake 3.26 or later and Ninja.** The Visual Studio component "C++ CMake tools for Windows" has both.
- **vcpkg**, cloned with git, with `VCPKG_ROOT` pointing at it. CMake uses it to install Bullet, libpng, GLEW, Ogg Vorbis and OpenAL Soft.
- **Git Bash**, for the scripts in `tools/`.

On Linux, follow [Linux (GCC)](building.md#linux-gcc). It lists the `apt` packages.

## 2. Build

From a **Developer PowerShell for VS 2022** in the repository folder:

```powershell
cmake --preset debug
cmake --build --preset debug
```

The first configure builds the vcpkg packages and takes several minutes. Later configures reuse vcpkg's binary cache.

In **VS Code**, accept the recommended extensions, choose the `debug` preset when CMake Tools asks, and press `Ctrl+Shift+B`.

## 3. Run a sample

A sample loads its resources from the current folder, so start it from its own folder:

```powershell
cd samples\browser
..\..\build\debug\bin\sample-browser.exe
```

`sample-browser` is a menu of 21 small samples. It is the quickest way to see what the engine does. In VS Code, pick "Sample: browser" in Run and Debug and press `F5`.

| Sample | Look at it for |
| --- | --- |
| `viewer` | The smallest complete game: a scene built in code, picking, dragging. It uses no optional module. Read this one first. |
| `browser` | One small sample per feature. Each is a class in `samples/browser/src/`. |
| `basketmaster` | A small real game: two screens, physics, sound, particles, forms. |
| `character` | Animation clips and a physics character. |
| `racer` | Vehicle physics and sound. |
| `spaceship` | Input, sound, and a material driven by the game. |

## 4. Run the tests

```powershell
ctest --preset debug
```

This runs the unit tests, the heap tests and the compile-fail tests. [Testing](testing.md) explains each kind.

To run every browser sample for 4 seconds each and check that none of them allocates in a running frame:

```powershell
cd samples\browser
..\..\build\debug\bin\sample-browser.exe --all 4
```

The tour exits with 1 if one does. See [Memory and frames](patterns/memory-and-frames.md).

## 5. Before you commit

```sh
tools/check.sh          # from Git Bash: format check, build with warnings as errors, tests, clang-tidy
tools/format.sh --changed-only
```

[Code conventions](conventions.md) has the rest.

## Where things are

```
OnePlayLib/                 The engine
├── core/oneplay/           Always built: framework, scenes, renderer, graphics, math, input, utils, core
├── <module>/oneplay/<module>/   One folder per optional module: ai, animations, audio, gamepads,
│                                particles, physics, sprites, terrains, ui
└── res/                    Shaders, UI theme, logo; copied into each sample's res/ when it builds
samples/                    Games built on the engine; each runs from its own folder
├── common/                 OnePlayAll.h (every header, every namespace) and FreeCamera
└── web/                    The HTML page each web sample gets
tests/
├── unit/                   Google Test unit tests (oneplay-tests)
├── heap/                   Google Test heap tests (oneplay-heap-tests), in debug builds
└── compile-fail/           Code that must not compile, one file per mistake
tools/                      check.sh, format.sh, tidy.sh, convert_to_yaml.py, properties-check
docs/                       These pages
```

The [Architecture](architecture.md) page explains why each module appears twice in its path.

### Where to look for…

| You want to… | Start in |
| --- | --- |
| See what a frame does | [`Game::runFrame`](../OnePlayLib/core/oneplay/framework/Game.cpp) |
| See how a platform starts the game | `OnePlayLib/core/oneplay/framework/<platform>/` |
| Load or walk a scene | [`Scene.h`](../OnePlayLib/core/oneplay/scenes/Scene.h), [`Node.h`](../OnePlayLib/core/oneplay/scenes/Node.h) |
| Change how `.scene.yaml` files load | [`SceneLoader.cpp`](../OnePlayLib/core/oneplay/scenes/SceneLoader.cpp) |
| Read a data file | [`Properties.h`](../OnePlayLib/core/oneplay/scenes/Properties.h) |
| Understand a core building block | [`OnePlayLib/core/oneplay/core/`](../OnePlayLib/core/oneplay/core/): `Signal`, `Result`, `Factory`, `Handle`, `Flags`, `TypeId`, `InPlacePimpl` |
| Log something | [`Logger.h`](../OnePlayLib/core/oneplay/utils/Logger.h) |
| Find how CMake builds modules | [`OnePlayLib/CMakeLists.txt`](../OnePlayLib/CMakeLists.txt) |

## When something goes wrong

- **A sample starts and shows nothing, or logs "file not found".** It was started from the wrong folder. Run it from `samples/<name>`.
- **A sample's `res/shaders` folder is missing.** The build copies the engine's shaders into it. Build the sample's target, not just the library.
- **The log says "Sound is off".** There is no sound device, as in WSL, and the samples run silent. Only the browser's "Audio Player" page ends the program. Set `ALSOFT_DRIVERS=null` to run that page too.
- **"Discarding return value of function with 'nodiscard' attribute" is an error.** That is on purpose. Use the value, or write `std::ignore = f();` if ignoring it is right. See [Errors](patterns/errors.md).
- **A debug run logs "heap allocations in frames of the running game".** Code in a frame allocated. See [Memory and frames](patterns/memory-and-frames.md) to find it.
- **Configuring a minimal build reinstalls packages.** That is expected. A build without audio or physics has its own vcpkg folder (`build/vcpkg_installed-core` and so on).

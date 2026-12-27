# Building

The full build reference: every preset and CMake option, on Windows, on Linux and for the web. For a first build on your machine, follow [Getting started](getting-started.md), which is shorter.

## Contents

- [Prerequisites](#prerequisites)
- [CMake (command line)](#cmake-command-line)
- [Choosing engine modules](#choosing-engine-modules)
- [VS Code](#vs-code)
- [Visual Studio](#visual-studio)
- [Linux (GCC)](#linux-gcc)
- [Testing every sample without clicking](#testing-every-sample-without-clicking)
- [Tests and checks](#tests-and-checks)
- [Web (Emscripten)](#web-emscripten)
- [Embedding the engine in a web page](#embedding-the-engine-in-a-web-page)
- [Library packages](#library-packages)
- [GitHub Actions](#github-actions)

## Overview

You build OnePlay with CMake, on Windows, on Linux or for the web. Every build uses the presets in `CMakePresets.json`. On Windows you can build from the command line, VS Code or Visual Studio.

## Prerequisites

For Windows builds, you need:
- **Windows 10/11 x64.**
- **Visual Studio 2022** (17.0 or later) with the "Desktop development with C++" workload (MSVC v143).
- **CMake 3.26 or later** and **Ninja**. The Visual Studio component "C++ CMake tools for Windows" includes both; standalone installs also work.
- **vcpkg**, cloned with git, with the `VCPKG_ROOT` environment variable pointing at it.

## CMake (command line)

The CMake build reads `vcpkg.json` and installs Bullet, libpng, GLEW, libvorbis and OpenAL Soft by itself. The first configure builds these packages and takes several minutes; later configures reuse the vcpkg binary cache.

Open a **Developer PowerShell for VS 2022** in the repository folder, then run:

```powershell
cmake --preset debug             # or: release
cmake --build --preset debug
```

The samples are written to `build/<preset>/bin`, next to the DLLs they need. A sample loads its resources from the current folder, so start it from its own folder:

```powershell
cd samples\browser
..\..\build\debug\bin\sample-browser.exe
```

| Preset | Build type | Notes |
| --- | --- | --- |
| `debug` | Debug | Everyday development build. |
| `debug-mem` | Debug | Tracks heap allocations and reports leaks on exit, each with the call stack that made it. |
| `debug-asan` | Debug | Built with AddressSanitizer: run the tests and the sample tour with it to find memory errors (see [Tests and checks](#tests-and-checks)). |
| `release` | Release | Optimised build. |
| `minimal` | Release | Optimised build with every optional engine module off (see [Choosing engine modules](#choosing-engine-modules)). |

The CMake option `ONEPLAY_MEM_LEAK_DETECTION` replaces the old `DebugMem` configuration. The `debug-mem` preset turns it on.

| CMake option | Default | Effect |
| --- | --- | --- |
| `ONEPLAY_BUILD_SAMPLES` | `ON` | Builds the samples in `samples/`. |
| `ONEPLAY_BUILD_TOOLS` | `ON` | Builds the developer tools in `tools/`, such as `properties-check`. Web builds skip them, because they run on the build machine. |
| `ONEPLAY_BUILD_TESTS` | `ON` | Builds the unit tests and the compile-fail tests in `tests/`, which `ctest` runs. Web builds skip them. |
| `ONEPLAY_WARNINGS_AS_ERRORS` | `OFF` | Makes every compiler warning an error. `tools/check.sh` turns it on. |
| `ONEPLAY_SANITIZE` | empty | Sanitizers to build with: `address;undefined` with GCC or Clang, `address` with MSVC. Set by the `*-asan` presets. Cannot be combined with `ONEPLAY_MEM_LEAK_DETECTION`. |
| `ONEPLAY_MEM_LEAK_DETECTION` | `OFF` | Tracks heap allocations and reports leaks on exit. |
| `ONEPLAY_ALLOCATION_STATS` | `ON` in debug builds | Counts allocations by tag and finds the ones in running frames. |
| `ONEPLAY_TRACY` | `OFF` | Profiles frames, zones and allocations with Tracy (not in the browser). |
| `ONEPLAY_TOUR_TEST` | `OFF` | Adds a ctest that runs the sample tour and fails on allocations in running frames. |
| `ONEPLAY_GLES` | `OFF` (`ON` for Emscripten) | Renders with OpenGL ES 3, the feature set of WebGL 2, instead of desktop OpenGL. Needs OpenGL ES libraries, so it works on Linux and Emscripten but not Windows. |
| `ONEPLAY_STD_EXPECTED` | `OFF` | Builds in C++23 with `Core::Result` as `std::expected`, to check that the switch needs no other change. Set by the `linux-gcc14-cxx23` preset. |
| `ONEPLAY_GL_CHECKS` | `ON` (`OFF` for Emscripten) | In debug builds, checks for an OpenGL error after every GL call. Checking stalls WebGL, so browser builds skip it. |

Each sample build also copies the shared engine resources into `samples/<name>/res`: the shaders, and for a sample that uses the UI module, `res/ui` and the logo. Git ignores these copies.

## Choosing engine modules

You can leave out the engine modules a game does not need, so the game is smaller and needs fewer third-party libraries. Each optional module is a CMake option, and every option is `ON` unless you turn it off.

| CMake option | Module | What a build without it loses | Third-party libraries |
| --- | --- | --- | --- |
| `ONEPLAY_ANIMATION` | `animations` | Keyframe animations and animation clips. `createAnimation` and the other animation functions create and find nothing. | – |
| `ONEPLAY_PHYSICS` | `physics` | Rigid bodies, characters, vehicles, ghost objects and constraints, and the `collisionObject` and `physics` parts of `.scene.yaml` files. | Bullet |
| `ONEPLAY_AI` | `ai` | AI agents, state machines and messages. | – |
| `ONEPLAY_GAMEPAD` | `gamepads` | Physical gamepads. Virtual gamepads, which the UI draws on the screen, still work. | XInput on Windows |
| `ONEPLAY_UI` | `ui` | Forms, controls, themes, fonts, text and virtual gamepads, and the `text` part of `.scene.yaml` files. | – |
| `ONEPLAY_AUDIO` | `audio` | Sound sources, the listener and the `audio` part of `.scene.yaml` files. | OpenAL, Ogg Vorbis |
| `ONEPLAY_PARTICLES` | `particles` | Particle emitters. | – |
| `ONEPLAY_SPRITES` | `sprites` | Sprites and tile sets. | – |
| `ONEPLAY_TERRAIN` | `terrains` | Height-map terrain. | – |

Every build keeps the core: scenes and nodes, models, materials, lights and cameras, the renderer, keyboard, mouse, touch and gamepad input, and loading of `.scene.yaml`, `.material.yaml` and `.gpb` files. That is enough to show a scene and let the user pick, move and turn its objects: `Scene::pick` returns the node under a ray from `Camera::pickRay`. The `viewer` sample shows how, and builds without any optional module.

**Turn modules off** on the configure command line, or in a preset of your own:

```sh
cmake --preset release -DONEPLAY_AUDIO=OFF -DONEPLAY_PARTICLES=OFF
```

**Build with every module off** with a minimal preset: `minimal` on Windows, `linux-gcc-minimal` on Linux and `web-minimal-release` for the browser.

**What CMake does for you:**

- **vcpkg** installs Bullet only for the physics module, and OpenAL and Ogg Vorbis only for the audio module. They are the `physics` and `audio` features in `vcpkg.json`.
- **A build without the audio or physics module** gets a vcpkg folder of its own, named after the features it has, such as `build/vcpkg_installed-core`. vcpkg removes the packages a build does not ask for, so sharing the full builds' folder would break them.
- **A module that needs another** stops the configure with a message if the other is off.
- **Samples that need a module** are left out of a build without it, with a message. The browser sample also leaves out the sample pages whose modules are off, so its menu shows only what the build can run.
- **Your game** links `OnePlayLib` as before. That target links the modules the build has and registers them with `Game`, so a game's code needs no `#if` for modules. The generated header `oneplay/OnePlay.h` includes every header of those modules.

**What the modules save.** These are the `viewer` sample's sizes in release builds (September 2026):

| Build | All modules | No optional module |
| --- | --- | --- |
| Windows, `sample-viewer.exe` | 1,296 KB | 263 KB |
| Web, `sample-viewer.wasm` | 1,371 KB | 288 KB |
| Web, `sample-viewer.wasm` compressed with gzip | 561 KB | 113 KB |


## VS Code

1. **Install the extensions** that VS Code recommends when you open the folder: C/C++ (`ms-vscode.cpptools`) and CMake Tools (`ms-vscode.cmake-tools`).
2. **Pick a preset.** CMake Tools asks for a configure preset when it opens the folder. Choose `debug`. You can change it later from the status bar.
3. **Build.** Press `Ctrl+Shift+B` to run the default task, "CMake: build all". The "Tasks: Run Task" command also lists tasks that configure, clean, rebuild, or build one target.
4. **Run or debug a sample.** Open Run and Debug, pick "Sample: browser" (or basketmaster, character, racer, spaceship, viewer) and press `F5`. The launch configuration builds the sample first and starts it from its own folder.

You do not need a developer prompt in VS Code: CMake Tools loads the Visual Studio environment for you.

## Visual Studio

Visual Studio 2022 builds from the same CMake presets:

1. **Open the folder:** File > Open > Folder, and choose the repository folder. Visual Studio reads `CMakePresets.json` and configures the `debug` preset.
2. **Build:** Build > Build All.
3. **Run a sample:** choose `sample-browser.exe` (or another sample) as the startup item. A sample loads its resources from the current folder, so in Debug > Debug and Launch Settings, set `"currentDir": "${workspaceRoot}\samples\browser"` (with the sample's folder name).

## Linux (GCC)

On Linux, the engine and the samples build with GCC. SDL3 provides the window, the OpenGL context and input. It picks X11 or Wayland when the program starts, so the samples also run in WSLg on Windows 11.

**Prerequisites:**
- **Ubuntu 24.04**, on its own or in WSL 2 on Windows. Other distributions work if they have the same packages.
- **GCC 13 or later.** GCC 12 is too old, because the engine uses `<format>`.
- **CMake 3.26 or later, Ninja and vcpkg**, as on Windows.

1. **Install the system packages.** vcpkg builds most dependencies itself, but some of them need these tools and headers from the system:

   ```sh
   sudo apt install -y build-essential g++-14 cmake ninja-build git curl zip unzip tar pkg-config \
     autoconf automake libtool libltdl-dev python3-jinja2 \
     libxmu-dev libxi-dev libgl-dev libglu1-mesa-dev \
     libx11-dev libxft-dev libxext-dev libxrandr-dev libxcursor-dev libxss-dev libxtst-dev \
     libwayland-dev libxkbcommon-dev libegl1-mesa-dev libgles2-mesa-dev
   ```

   | Packages | Needed by |
   | --- | --- |
   | `build-essential`, `g++-14`, `cmake`, `ninja-build`, `pkg-config` | The compilers and build tools. `g++-14` is for the `linux-gcc14-debug` preset. |
   | `git`, `curl`, `zip`, `unzip`, `tar` | vcpkg, to download and unpack sources. |
   | `autoconf`, `automake`, `libtool` | vcpkg's `alsa` port, which OpenAL Soft uses for sound. |
| `libltdl-dev`, `python3-jinja2` | vcpkg's `libxcrypt` and `libsystemd` ports, which SDL3 needs. |
   | `libxmu-dev`, `libxi-dev`, `libgl-dev`, `libglu1-mesa-dev` | vcpkg's `glew` port. |
   | The X11, Wayland, EGL and GLES packages | The Linux platform layer (SDL3) and the OpenGL ES renderer, which come next. |

2. **Install vcpkg** once, and point `VCPKG_ROOT` at it. Add the `export` line to `~/.profile` so every login shell has it, including the `wsl ... bash -lc` command below:

   ```sh
   git clone https://github.com/microsoft/vcpkg ~/vcpkg
   ~/vcpkg/bootstrap-vcpkg.sh
   export VCPKG_ROOT=$HOME/vcpkg
   ```

3. **Configure and build.** The first configure builds the vcpkg packages and takes several minutes:

   ```sh
   cmake --preset linux-gcc-debug
   cmake --build --preset linux-gcc-debug
   ```

| Preset | Compiler | Build type |
| --- | --- | --- |
| `linux-gcc-debug` | `g++` (GCC 13 on Ubuntu 24.04) | Debug |
| `linux-gcc-debug-mem` | `g++` | Debug with leak detection (`ONEPLAY_MEM_LEAK_DETECTION=ON`), like `debug-mem` on Windows |
| `linux-gcc-asan` | `g++` | Debug with the address and undefined-behaviour sanitizers (`ONEPLAY_SANITIZE=address;undefined`); the first error stops the program |
| `linux-gcc-release` | `g++` | Release |
| `linux-gcc14-debug` | `g++-14` | Debug |
| `linux-gcc14-cxx23` | `g++-14` | C++23, with `Core::Result` as `std::expected` (`ONEPLAY_STD_EXPECTED=ON`) |
| `linux-gles-debug` | `g++` | Debug, rendering with OpenGL ES 3 (`ONEPLAY_GLES=ON`), to see on the desktop what WebGL 2 will do |
| `linux-gcc-minimal` | `g++` | Release with every optional engine module off (see [Choosing engine modules](#choosing-engine-modules)) |

The Linux presets install their packages into `build/vcpkg_installed-linux`, so they never clash with the Windows packages in `build/vcpkg_installed`.

**Run a sample** from its own folder, as on Windows:

```sh
cd samples/spaceship
../../build/linux-gcc-debug/bin/sample-spaceship
```

**Without sound hardware**, as in WSL, OpenAL cannot open a device. The engine logs "Sound is off", loading a sound returns `AudioError`, and the samples run silent. The one exception is the browser sample's "Audio Player" page, which cannot run without its sound and ends the program. Set `ALSOFT_DRIVERS=null` to give OpenAL a silent device, so that page and the sample tour run too:

```sh
ALSOFT_DRIVERS=null ../../build/linux-gcc-debug/bin/sample-spaceship
```

**Leak detection on Linux** also counts a few allocations made by system libraries, such as Mesa's LLVM, which stay until the program ends. They show `line 0 in file ''`. Leak-detection builds link with `-rdynamic`, so stack traces show function names.

## Testing every sample without clicking

The browser sample takes command-line options, so a build can be checked from a script:

| Option | Effect |
| --- | --- |
| `--sample "<title>"` | Opens the sample with that menu title, for example `--sample "Post Process"`. |
| `--all <seconds>` | Runs every sample in menu order for that many seconds each, then exits. In a debug build, an OpenGL error stops the run. A shader that fails to compile stops it only if the sample cannot run without it; otherwise the error is only logged. It also prints each sample's memory use (heap, and GPU memory for textures and buffers) and the peaks at the end. For the second half of each sample, it prints the average time spent in update and render (the CPU work of a frame) and the frame rate. |
| `--screenshots <folder>` | With `--all`, saves the last frame of each sample to that folder as a BMP file, for comparing renderers or builds. |

**Finding per-frame allocations.** In a debug build, `--all` also counts heap allocations during the second half of each sample. It prints `Allocations per frame in <sample>: N`, and `ALLOCATED: ...` for a sample that allocated in its running frames, which makes the tour exit with 1. The engine's warning shows the call stack of the first such allocation; a leak-detection build (`debug-mem` or `linux-gcc-debug-mem`) also prints the three call stacks that allocated most often. At the end the tour prints the allocations by tag.

No sample should be reported as `ALLOCATED`. The `Allocations per frame` figure counts every allocation, including the allowed ones, so it can be above 0.0 for a sample that passes. Linux gives the clearest numbers, because some allocations are not the engine's:

- **MSVC debug builds** allocate a small debug record (`std::_Container_proxy`) for every string and container they create, even short strings. So Windows debug numbers are higher, and the stacks show `_Container_proxy`.
- **Mesa's software renderer** (llvmpipe, used in WSLg) compiles shader variants the first time it draws with them. Those allocations show `libLLVM` in the stack.

For example, on Linux, to compare desktop OpenGL with OpenGL ES 3:

```sh
cd samples/browser
ALSOFT_DRIVERS=null ../../build/linux-gcc-debug/bin/sample-browser --all 4 --screenshots ../../build/shots-gl
ALSOFT_DRIVERS=null ../../build/linux-gles-debug/bin/sample-browser --all 4 --screenshots ../../build/shots-gles
```

**From Windows, through WSL:** you can build the same checkout from WSL. Git Bash rewrites paths that start with `/`, so run `wsl` from PowerShell, or set `MSYS_NO_PATHCONV=1` first:

```powershell
wsl -d Ubuntu-24.04 --cd /mnt/d/repos/OnePlay -- bash -lc "cmake --preset linux-gcc-debug && cmake --build --preset linux-gcc-debug"
```

Use your own distribution name (`wsl -l` lists them) and your own path to the repository.

## Tests and checks

**Unit tests** live in `tests/unit` and use [Google Test](https://github.com/google/googletest), which CMake downloads and builds with them. They test what runs without a window or a GL context: math, the scene graph, parsers and the engine's core types. **Compile-fail tests** in `tests/compile-fail` prove that misuse of the API does not compile, such as throwing away a `[[nodiscard]]` result. Each file holds the misuse inside `#ifdef ONEPLAY_EXPECT_COMPILE_ERROR` and names the error it expects in a `// expect-error:` line. The test passes only if the compiler reports that error, and a second test compiles the file without the misuse, to show the file is otherwise sound. `tests/unit/PublicHeaders.cpp` compiles every public header and fails if one brings in OpenGL, Bullet, OpenAL, Vorbis, SDL or `windows.h`. ctest runs both kinds:

```sh
cmake --build --preset debug
ctest --preset debug                     # or linux-gcc-debug, debug-asan, linux-gcc-asan
build/debug/bin/oneplay-tests --help     # Google Test's options, e.g. --gtest_filter='Matrix.*'
```

`EXPECT_*` checks a condition and lets the test go on; `ASSERT_*` checks one that the rest of the test needs, and ends the test when it fails. `ASSERT_*` returns from the function it is in, so it belongs in the test itself rather than in a helper. `tests/unit/TestSupport.h` has `errorOf`, to check the error a `Result` holds, and makes a failed check print an `ErrorCode`, `Vector3` or `Vector4` by value: `EXPECT_EQ(errorOf(Image::create(path)), ErrorCode::FileNotFound)`.

**Heap tests** live in `tests/heap` and use Google Test too. They test memory: every heap test fails if it ends with more heap allocated than it started with, and `tests/heap/HeapTestSupport.h` measures what a piece of code allocates and how high its heap peaks:

```cpp
TEST_F(SceneHeap, FindingANodeByIdAllocatesNothing) {
    const ScenePtr scene = makeScene();
    const HeapTest::Usage usage = HeapTest::measure([&] { std::ignore = scene->findNode("leaf-9-9"); });
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));  // also noLeaks(usage), peakAtMost(usage, 64_KiB)
}
```

They read the engine's allocation counts (`Utils::getAllocationStats()`), so they are built only where `ONEPLAY_ALLOCATION_STATS` is on: the debug presets, including the leak-detection ones. ctest runs them as `heap`. Memory that is meant to last as long as the program, such as the list of scenes, is made before a test starts or allowed with `HeapTest::allowLeaksInCurrentTest()`. Exact allocation counts differ between platforms (MSVC's debug containers each allocate a small record), so a test checks for none, or for a budget.

```sh
build/debug/bin/oneplay-heap-tests --heap_report   # each test's peak and allocations
build/debug/bin/oneplay-heap-tests --gtest_also_run_disabled_tests --gtest_filter=LeakCheck.*   # what a leak looks like
```

**Sanitizers.** The `debug-asan` (MSVC) and `linux-gcc-asan` (GCC, with UBSan) presets build everything with sanitizers. Run the tests and the sample tour with them:

```sh
cmake --preset linux-gcc-asan && cmake --build --preset linux-gcc-asan && ctest --preset linux-gcc-asan
cd samples/browser && ALSOFT_DRIVERS=null ../../build/linux-gcc-asan/bin/sample-browser --all 2
```

A sanitizer brings its own heap, so the heap figures the tour prints are meaningless in these builds. MSVC's sanitizer cannot check inside `std::vector` and `std::string` here, because vcpkg's libraries are built without it; see the comment in `CMakeLists.txt`.

**clang-tidy.** `.clang-tidy` lists the checks and why each is on or off. `tools/tidy.sh` runs them over a configured build (`build/debug` by default), and `tools/tidy.sh --changed-only` checks only the `.cpp` files you changed. It needs clang-tidy 19 or later (LLVM 21 on Windows is what the project uses).

**Everything at once.** `tools/check.sh` runs the checks for a change: the format, that `OnePlayLib` calls no `Log::Fatal`, a build with warnings as errors, the tests, and clang-tidy on the files you changed. clang-tidy's findings are printed but do not fail the script unless you pass `--tidy-gate`. On Linux with g++-14 it also builds and tests the `linux-gcc14-cxx23` preset, where `Core::Result` is C++23's `std::expected`. From Git Bash it sets up the MSVC environment itself. `tools/check.sh --preset linux-gcc-debug` does the same in WSL or on Linux.

## Web (Emscripten)

The engine and the samples also build as WebAssembly, drawing with WebGL 2 on a `<canvas>` in a web page. Each sample becomes four files in `build/<preset>/bin`:

| File | Contents |
| --- | --- |
| `sample-<name>.js` | An ES module whose default export, `createOnePlay(options)`, starts the game. `options.canvas` is the canvas to draw on; `options.arguments` are the game's command-line arguments. [Embedding the engine in a web page](#embedding-the-engine-in-a-web-page) lists more options. |
| `sample-<name>.wasm` | The compiled engine and sample. |
| `sample-<name>.data` | The sample's `res` folder and `game.config.yaml`, loaded before the game starts. |
| `sample-<name>.html` | A test page that starts the module in a full-window canvas. |

The web build targets **Chromium 83**, so it runs in older embedded browsers, such as Qt WebEngine 5.15. That is why it needs **Emscripten 5.0.7**: Emscripten 6.0 and later only support Chrome 85 and newer. The build also turns off the features Chromium 83 lacks: WebAssembly BigInt integration, threads and native WebAssembly exceptions.

1. **Install the emsdk** once, in Linux or WSL, next to vcpkg. It needs no system packages beyond the ones for the Linux build:

   ```sh
   git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
   ~/emsdk/emsdk install 5.0.7
   ~/emsdk/emsdk activate 5.0.7
   ```

2. **Load the emsdk into the shell** before configuring. It sets `EMSDK`, which the presets use:

   ```sh
   source ~/emsdk/emsdk_env.sh
   ```

3. **Configure and build.** The first configure builds the vcpkg packages for WebAssembly and takes a long time:

   ```sh
   cmake --preset web-release   # or: web-debug
   cmake --build --preset web-release
   ```

4. **Serve the folder over HTTP and open a page.** Browsers do not load WebAssembly from `file://` URLs:

   ```sh
   cd build/web-release/bin
   python3 -m http.server 8080
   ```

   Then open `http://localhost:8080/sample-spaceship.html`. URL parameters named `arg` become the game's arguments, so `sample-browser.html?arg=--all&arg=3` runs the browser sample's tour.

| Preset | Build type | Size of one sample's `.wasm` |
| --- | --- | --- |
| `web-debug` | Debug, with Emscripten's run-time checks | about 31 MB |
| `web-release` | Release (`-O3`) | 1.4 MB (spaceship) to 1.8 MB (browser); 0.57 to 0.72 MB with gzip |
| `web-minimal-release` | Release, with every optional module off | 288 KB (viewer); 113 KB with gzip |

**Why `-O3` and no link-time optimisation.** We measured the release options with Emscripten 5.0.7 (September 2026, browser sample, gzip level 9):

| Option | `.wasm` | With gzip | Frame time |
| --- | --- | --- | --- |
| `-O3` (used) | 2.12 MB | 851 KB | baseline |
| `-O2` | 2.05 MB | 813 KB | same as `-O3`, within the noise |
| `-Os` | 1.86 MB | 787 KB | not measured |
| `-Oz` | 1.71 MB | 741 KB | up to 10% slower |
| `-O3 -flto` | 2.17 MB | 866 KB | not measured |

- **`-Oz` saves about 110 KB** over the network, which is small next to a sample's `.data` file (6 to 58 MB). A small device, such as the Cortex-A72 of a Raspberry Pi Compute Module 4, needs the speed more.
- **`-flto` makes the file larger** and the build 50% slower. The vcpkg libraries are not built for link-time optimisation, so it only reaches the engine's own code.

**In the page:**
- **Keyboard:** the canvas receives keys only while it has focus. Clicking it gives it focus, and the test page focuses it on start. This keeps the page's other input fields working.
- **Sound** starts after the first click or key press, because browsers do not play audio before the user interacts with the page.
- **The canvas size comes from the page's layout (CSS).** The engine renders at that size times the display's pixel ratio, and follows it when it changes.

## Embedding the engine in a web page

A web application can run a game in one of its own pages. Import the sample's module, and pass it a canvas:

```html
<canvas id="canvas" tabindex="0"></canvas>
```

```js
const moduleUrl = new URL('assets/oneplay/sample-viewer.js', document.baseURI).href;
const { default: createOnePlay } = await import(moduleUrl);

await createOnePlay({
  canvas: document.getElementById('canvas'),
  locateFile: (path) => new URL(path, moduleUrl).href,
});
```

The test page, [sample.html.in](../samples/web/sample.html.in), is a complete example. The options are Emscripten's own; these are the useful ones:

| Option | What it does |
| --- | --- |
| `canvas` | The canvas to draw on. Give it `id="canvas"`, because the engine also looks it up by that id. |
| `arguments` | The game's command-line arguments, as an array of strings. |
| `locateFile(path)` | Returns the URL of one of the engine's files. **Pass it when the page is not in the same folder as the files.** Without it, Emscripten looks for the `.data` file next to the page. |
| `setStatus(text)` | Receives loading progress, as text to show. |
| `onAbort(reason)` | Emscripten calls it when the program stops on an error it cannot recover from. |

- **Set the canvas's size with CSS.** The engine follows it.
- **Leave `tabindex` off** for a touch-only page. The canvas then never takes the keyboard, so the page's own input fields keep every key.
- **Start the engine once** and keep it for the page's life. Each start costs a new WebGL context and a new WebAssembly heap.
- **The heap** starts at 32 MB and may grow to 256 MB. The browser's console shows each growth.
- **The engine has no page API of its own yet.** A page cannot pause the game or receive events from it. To add that, export functions from [PlatformWeb.cpp](../OnePlayLib/core/oneplay/framework/web/PlatformWeb.cpp).

## Library packages

A library package lets a game in its own repository use OnePlay without building the engine. The [releases page](https://github.com/tolgayilmaz86/OnePlay/releases) has one for each platform:

| Package | Built with | Use it for |
| --- | --- | --- |
| `oneplay-<version>-windows-x64-debug.zip` | Visual Studio 2022 | Debug builds of a Windows game |
| `oneplay-<version>-windows-x64-release.zip` | Visual Studio 2022 | Release builds of a Windows game |
| `oneplay-<version>-linux-x64-release.tar.gz` | GCC 13 on Ubuntu 24.04 | Linux games |

Each package has every optional module. It holds the static libraries, the public headers, the engine's resources and a CMake package. It does not hold the third-party libraries, such as Bullet: vcpkg installs those from the package's own `vcpkg.json`.

**Use a package in a game:**

1. **Unpack it**, for example to `C:\libs\oneplay`.
2. **Find and link it** in the game's `CMakeLists.txt`. `OnePlay_RESOURCES` is the engine's `res` folder, which the game needs in the folder it runs in:

   ```cmake
   find_package(OnePlay CONFIG REQUIRED)

   add_executable(my-game WIN32 main.cpp)
   target_link_libraries(my-game PRIVATE OnePlay::OnePlayLib)
   file(COPY "${OnePlay_RESOURCES}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
   ```

3. **Configure the game** with vcpkg, and point CMake at the package. In a Developer PowerShell for VS 2022:

   ```powershell
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
     -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
     -DVCPKG_MANIFEST_DIR=C:/libs/oneplay/share/oneplay `
     -DCMAKE_PREFIX_PATH=C:/libs/oneplay
   cmake --build build
   ```

**What to know first:**

- **Use the same compiler or a newer one** than the table names. Static C++ libraries do not work with older ones.
- **Match the build type on Windows.** Visual Studio cannot link debug and release libraries together.
- **Your game is built without exceptions and RTTI**, like the engine. The package sets the compiler options.

**Make a package yourself** from any desktop build. It has the modules that the build has:

```sh
cmake --install build/release --prefix build/oneplay-package
```

[`tests/package`](../tests/package/) is a small game that tests a package. Build it with the commands in step 3, with `-S tests/package`. It exits with 0 if everything it needs is in the package.

## GitHub Actions

Two workflows run on GitHub. The tests are not part of them: run `tools/check.sh` on your machine. `release.yml` has the test steps ready as comments.

| Workflow | Starts | Makes |
| --- | --- | --- |
| [Library packages](../.github/workflows/release.yml) | When you push a version tag, or by hand | The library packages. For a tag, it also publishes them as a release and starts the web demo's workflow. |
| [Web demo](../.github/workflows/web-demo.yml) | After a release, or by hand | The samples as a [web site](https://tolgayilmaz86.github.io/OnePlay/) on GitHub Pages |

- **To start one by hand:** open the repository's Actions tab, choose the workflow, then "Run workflow".
- **For the web demo in a fork:** first set Settings > Pages > Source to "GitHub Actions".

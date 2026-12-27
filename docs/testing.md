# Testing

This page describes each kind of test and check, how to run it, and how to add one. The [Tests and checks](building.md#tests-and-checks) section of Building has the command lines in short.

## The kinds of tests

| Kind | Where | Built as | Proves |
| --- | --- | --- | --- |
| Unit tests | [`tests/unit/`](../tests/unit/) | `oneplay-tests` (Google Test) | Behaviour that needs no window or GL context: math, the scene graph, parsers, loaders, signals, results |
| Heap tests | [`tests/heap/`](../tests/heap/) | `oneplay-heap-tests` (Google Test), debug builds only | No leaks; what a piece of code allocates; how high its heap peaks |
| Compile-fail tests | [`tests/compile-fail/`](../tests/compile-fail/) | Built by `ctest` itself | Misuse of the API does not compile |
| Public headers | [`tests/unit/PublicHeaders.cpp`](../tests/unit/PublicHeaders.cpp) | Part of `oneplay-tests` | No public header brings in a hidden library |
| Package test | [`tests/package/`](../tests/package/) | A CMake project of its own ([Library packages](building.md#library-packages)) | A game outside this repository can build and run with a library package |
| Sample tour | `sample-browser --all <seconds>` | The browser sample | Every sample runs and, in a debug build, makes no GL error and allocates nothing per frame |

## Running them

```sh
cmake --build --preset debug
ctest --preset debug                          # everything: unit, heap, compile-fail
ctest --preset debug -L compile-fail          # only the compile-fail tests
ctest --preset debug -LE compile-fail         # everything else, which is quick

build/debug/bin/oneplay-tests --gtest_filter='Matrix.*'
build/debug/bin/oneplay-tests --help          # Google Test's options
build/debug/bin/oneplay-heap-tests --heap_report
```

On Linux, use the `linux-gcc-debug` preset and paths. The test presets are `debug`, `debug-asan`, `release`, `linux-gcc-debug`, `linux-gcc-asan`, `linux-gcc-release` and `linux-gcc14-cxx23`.

Web builds build no tests: they run on the build machine.

## Unit tests

### Writing one

Add a test to the file for its area, or add a new `tests/unit/<Area>Tests.cpp`. CMake globs the folder, so a new file needs no CMake change unless it tests an optional module (below).

```cpp
#include <oneplay/Base.h>
#include <oneplay/scenes/Node.h>

#include "TestSupport.h"

using namespace OnePlay::Scenes;

TEST(Node, AddChildLinksParentAndChild) {
    NodePtr parent = Node::create("parent");
    NodePtr child = Node::create("child");

    parent->addChild(child);

    EXPECT_EQ(parent->getChildCount(), 1U);
    EXPECT_EQ(child->getParent(), parent.get());
}
```

- **Name a test as a sentence** of what it proves, in CamelCase: `RemoveChildUnlinksIt`, `CorruptBundleIsRefused`. The suite is the class or area.
- **`EXPECT_*` checks and goes on.** **`ASSERT_*` checks what the rest of the test needs**, such as a `Result` holding a value, and ends the test when it fails. `ASSERT_*` returns from the function it is in, so it belongs in the test, not in a helper.
- **Test failures, not only success.** Every loader has tests that feed it a missing file, a truncated file and a corrupt file.

### Helpers

[`TestSupport.h`](../tests/unit/TestSupport.h), included by every test, gives:

- **`errorOf(result)`**, which returns the error a `Result` holds, or nothing:

  ```cpp
  EXPECT_EQ(errorOf(Image::create(path)), ErrorCode::FileNotFound);
  ```

- **Printers** so a failed check shows an `ErrorCode` by name, and a `Vector3` or `Vector4` as `(x, y, z)`.

[`TestFiles.h`](../tests/unit/TestFiles.h) writes files to the temporary folder and builds binary files, such as bundles, byte by byte. That is how the loader tests make corrupt files.

### What can be tested without a window

No test has a window or a GL context. So:

- **Math, curves, the scene graph, transforms, properties, YAML, signals, results, flags, checked casts**: all of them.
- **Loaders**: up to the point where they would create a GL object. A test can check that a corrupt file is refused before that.
- **Modules**: `PhysicsController`, `AIController`, the animation clips and the UI controls can be made and driven directly.
- **Input**: through `Game::getInputDispatcher()`, without a platform.
- **Rendering**: not in unit tests. The sample tour covers it.

### Tests of an optional module

A test file for an optional module must be left out of builds without it. Add it to `module_tests` in [`tests/CMakeLists.txt`](../tests/CMakeLists.txt):

```cmake
set(module_tests
    "AITests.cpp:ai"
    "AnimationClipTests.cpp:animations"
    ...
    "MyModuleTests.cpp:mymodule")
```

## Heap tests

Heap tests use the engine's own allocation counts, so they are built only where `ONEPLAY_ALLOCATION_STATS` is on: the debug presets, including the leak-detection ones. Not the release or sanitizer presets.

- **Every heap test fails if it ends with more heap allocated than it started with.** The check runs after each test.
- **[`HeapTestSupport.h`](../tests/heap/HeapTestSupport.h) measures a piece of code:**

  ```cpp
  const HeapTest::Usage usage = HeapTest::measure([&] { std::ignore = scene->findNode("leaf-9-9"); });
  EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));
  EXPECT_TRUE(HeapTest::noLeaks(usage));
  EXPECT_TRUE(HeapTest::peakAtMost(usage, 64_KiB));
  ```

  `HeapTest::HeapScope` does the same for a block, and scopes nest.

- **Keep `EXPECT` and `ASSERT` out of measured code.** A failing one allocates its message, which then looks like a leak.
- **Memory meant to last as long as the program**, such as the list of scenes, is made before a test starts, or allowed with `HeapTest::allowLeaksInCurrentTest()`.
- **Check for none, or for a budget**, not for an exact count. Counts differ between platforms: MSVC's debug containers each allocate a small record.
- **See what a leak looks like:** `oneplay-heap-tests --gtest_also_run_disabled_tests --gtest_filter=LeakCheck.*`.

## Compile-fail tests

A compile-fail test proves that a mistake does not compile. Each file holds the mistake inside `#ifdef ONEPLAY_EXPECT_COMPILE_ERROR`, and says in a comment which error it expects:

```cpp
// Only the class that owns a signal may emit it; anyone may connect to it.
// expect-error: C2248|private|inaccessible

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

using OnePlay::Core::Signal;

class Button {
public:
    Signal<Button, int> onClick;
    void click() noexcept { onClick.emit(1); }
};

void fakeClick(Button& button) noexcept {
#ifdef ONEPLAY_EXPECT_COMPILE_ERROR
    button.onClick.emit(1);        // the mistake
#else
    button.click();                // the right way, so the file is otherwise sound
#endif
}
```

Each file gives two tests:

- **`compile-fail.<name>.control`** compiles the file without the macro, and must succeed. It proves the file is sound, so the other test fails for the intended reason and not because of a typo.
- **`compile-fail.<name>`** compiles it with the macro, and passes only if the compiler's output matches the `expect-error` regular expression.

To add one:

1. **Write `tests/compile-fail/<Name>.cpp`** with the comment explaining the rule, the `// expect-error:` line, and both branches.
2. **Write the regular expression for every compiler**: MSVC's error number, and words from GCC's and Clang's messages, joined with `|`. Look at the existing files for examples.
3. **If it needs an optional module**, leave it out of builds without it, as `ValueSignalOnButton.cpp` is in `tests/CMakeLists.txt`.
4. **Reconfigure**, so CMake sees the new file, and run `ctest -L compile-fail`.

The compile-fail tests build targets of the build folder, so they take a lock and run one at a time. They are slower than the others.

## Sanitizers

The `debug-asan` (MSVC, AddressSanitizer) and `linux-gcc-asan` (GCC, AddressSanitizer and UndefinedBehaviorSanitizer) presets build everything with sanitizers. Run the tests and the tour with them:

```sh
cmake --preset linux-gcc-asan && cmake --build --preset linux-gcc-asan && ctest --preset linux-gcc-asan
cd samples/browser && ALSOFT_DRIVERS=null ../../build/linux-gcc-asan/bin/sample-browser --all 2
```

- **The first error stops the program** on GCC, so a test or the tour fails on it.
- **A sanitizer replaces `operator new`**, so these builds have no allocation statistics, no heap tests, and meaningless heap figures in the tour.
- **MSVC's sanitizer cannot check inside `std::vector` and `std::string`** here, because vcpkg's libraries are built without it.

## The sample tour

```sh
cd samples/browser
../../build/debug/bin/sample-browser --all 4                              # 4 seconds per sample
../../build/debug/bin/sample-browser --all 4 --screenshots ../../build/shots
../../build/debug/bin/sample-browser --sample "Post Process"              # open one sample
```

The tour runs every browser sample in menu order. What it detects depends on the problem:

| Problem | What the tour does |
| --- | --- |
| A sample allocates in its running frames | Prints `ALLOCATED: ...`, runs the other samples, and exits with 1. Only in builds that count allocations, such as debug builds. |
| A GL error | Stops at the assert in `GL_ASSERT`. Only in debug builds with `ONEPLAY_GL_CHECKS=ON`; other builds do not notice it. |
| A file or shader the sample cannot run without fails to load | Logs the error and ends the program. |
| A shader the sample can run without fails to compile | Logs the error and goes on. **The tour can still exit with 0**, so read the log after you change a shader. |

The tour prints each sample's memory use (heap, and GPU memory for textures and buffers), its update and render time, and its frame rate.

Run it on every platform you changed, and for any change to code that runs every frame. `--screenshots` saves the last frame of each sample as a BMP, for comparing two renderers or two builds. `ONEPLAY_TOUR_TEST=ON` adds it to `ctest`.

## clang-tidy

[`.clang-tidy`](../.clang-tidy) lists the checks and why each is on or off: likely bugs, needless copies, class-design mistakes, and the project's conventions (`override`, `[[nodiscard]]`, `make_shared`). [`tests/.clang-tidy`](../tests/.clang-tidy) relaxes a few for the tests.

```sh
tools/tidy.sh                    # over build/debug
tools/tidy.sh --changed-only     # only the .cpp files you changed
```

It needs clang-tidy 19 or later.

## Before you commit: `tools/check.sh`

[`tools/check.sh`](../tools/check.sh) runs what a change must pass, in order:

1. **Format:** `tools/format.sh --check`.
2. **No `Log::Fatal` in `OnePlayLib`.** The engine returns its errors.
3. **Build with warnings as errors** (`ONEPLAY_WARNINGS_AS_ERRORS=ON`).
4. **`ctest`**: unit, heap and compile-fail tests.
5. **C++23**, on Linux with g++-14: build and test `linux-gcc14-cxx23`, where `Core::Result` is `std::expected`.
6. **clang-tidy** on the `.cpp` files you changed. Its findings are printed, and fail the script only with `--tidy-gate`.

```sh
tools/check.sh                           # debug on Windows (from Git Bash), linux-gcc-debug elsewhere
tools/check.sh --preset linux-gcc-asan
tools/check.sh --no-tidy --no-cxx23
```

From Git Bash on Windows it sets up the MSVC environment itself.

# Memory and Frames

**A running frame allocates no heap memory.** This is the rule that most shapes the engine's per-frame code. This page explains why, how debug builds check it, how to find an allocation that breaks it, and the techniques that keep code within it.

## Why

OnePlay's main target is a web page on a small device, such as a Raspberry Pi Compute Module 4.

- **Allocating every frame fragments the heap**, and on a small device the heap is small. A game that runs fine for a minute can fail after an hour.
- **Allocation costs time unevenly**, and a frame that sometimes takes longer stutters.
- **The WebAssembly heap only grows.** Memory it takes once is never given back to the browser.

So the engine allocates while it loads, and then reuses what it has.

## How it is checked

In debug builds, `ONEPLAY_ALLOCATION_STATS` is on. The engine replaces `operator new` and `delete` and counts every allocation (memory from `malloc` or a library's own allocator, such as Bullet's, is not counted).

```mermaid
flowchart LR
    A["Game starts, or<br/>restartAllocationWarmup()"] --> B["30 warm-up frames:<br/>allocations allowed"]
    B --> C["every later running frame is a<br/>Utils::NoAllocationScope"]
    C --> D{"an allocation<br/>in the frame?"}
    D -- "inside an AllowAllocationScope" --> C
    D -- "otherwise" --> E["counted as unexpected,<br/>then the policy acts"]
```

The diagram shows the check. After 30 warm-up frames, an allocation in a running frame is unexpected, unless it is inside an `AllowAllocationScope`. The parts are:

- **The warm-up.** The first 30 frames after the game starts may allocate, because the first frames that draw something create GPU objects and caches.
- **After it, each running frame is a `Utils::NoAllocationScope`.** An allocation inside one is *unexpected*.
- **The policy** decides what an unexpected allocation does. Set it with `Game::setFrameAllocationPolicy`:

  | `Utils::AllocationPolicy` | Effect |
  | --- | --- |
  | `Warn` (default) | Logs how many there were, at most once a second, with the call stack of the first |
  | `Break` | Stops in the debugger at the allocation |
  | `Ignore` | Only counts it |

- **Release builds count nothing.** The scopes compile to nothing, so you can use them everywhere.

## Allowing an allocation

Some work in a frame must allocate: loading a level when the player reaches a door, saving a screenshot. Say so:

```cpp
void MyGame::loadLevel() noexcept {
    const Utils::AllowAllocationScope loading;     // allocations here are expected
    _level = Scene::load("res/level2.scene.yaml").value_or(nullptr);
    restartAllocationWarmup();                     // the level's first frames make GPU objects
}
```

- **The engine's loaders already allow their own allocations**: `Scene::load`, `Texture::create`, `Font::create` and the others each open a `Utils::LoadingScope`, which allows allocations and tags them `Loading`.
- **`restartAllocationWarmup()`** gives the rest of this frame, and the next 30, room to allocate.
- **Do not use `AllowAllocationScope` to silence a warning in per-frame code.** Fix the allocation.

## Tags: who allocated

Every allocation is counted under a [`Utils::AllocationTag`](../../OnePlayLib/core/oneplay/utils/AllocationStats.h): `Engine`, `Loading`, `Physics`, `Audio`, `UI`, `Animation`, `AI` or `Game`. The frame tags each module's `update` and `lateUpdate` with the module's tag (`Module::getAllocationTag()`), and loaders tag theirs `Loading`. Tag your own work with a scope:

```cpp
const Utils::AllocationTagScope tag(Utils::AllocationTag::Physics);
```

`Utils::getAllocationStats()` returns the counts: in total, by tag, and the unexpected ones.

## Finding an allocation

1. **Run the sample tour in a debug build:** `sample-browser --all 4` from `samples/browser`. For each sample it prints `Allocations per frame in <sample>: N`, and `ALLOCATED: ...` for one that allocated in its running frames. The tour then exits with 1. At the end it prints the allocations by tag.
2. **Read the warning's call stack.** The `Warn` policy prints the stack of the first unexpected allocation.
3. **Stop at it.** Call `setFrameAllocationPolicy(Utils::AllocationPolicy::Break)` and run under a debugger.
4. **See which stacks allocate most.** A leak-detection build (`debug-mem` or `linux-gcc-debug-mem`) also prints the three call stacks that allocated most often during the tour.
5. **Profile.** With `ONEPLAY_TRACY`, [Tracy](https://github.com/wolfpld/tracy) shows each frame, its stages (`Timers`, `Modules update`, `Game update`, `Modules late update`, `Render`) and every allocation.

**Linux gives the clearest numbers.** Some allocations are not the engine's:

- **MSVC debug builds** allocate a small record (`std::_Container_proxy`) for every string and container they create, even short strings. Windows debug numbers are higher, and the stacks show `_Container_proxy`.
- **Mesa's software renderer** (llvmpipe, used in WSLg) compiles shader variants the first time it draws with them. Those stacks show `libLLVM`.

No sample should be reported as `ALLOCATED`. The `Allocations per frame` figure counts every allocation, including the allowed ones, so it can be above 0.0 for a sample that passes.

`ONEPLAY_TOUR_TEST=ON` adds the tour to `ctest`. It opens a window, so it is off by default.

## Techniques that do not allocate

### Text built every frame

Keep the string as a member. `clear()` keeps its capacity, so once it has grown, appending does not allocate:

```cpp
// Before: a new stream and string every frame.
std::ostringstream statusStream;
statusStream << "Player: " << player << " - " << gamepad->getName();

// After: _status is a member.
_status.clear();
Utils::formatAppend(_status, "Player: {} - {}", player, gamepad->getName());
```

For short text, format into a buffer on the stack with `Utils::formatTo`, or keep a [`Core::InlineString<N>`](../../OnePlayLib/core/oneplay/core/InlineString.h), whose characters live inside it:

```cpp
std::array<char, 32> buffer;
Utils::formatTo(buffer, "{} fps", getFrameRate());
font->drawText(buffer.data(), x, y, color);
```

Fonts draw and measure text from a `std::string_view`, with buffers they keep between frames.

### Lookups by name

Functions that look something up by name take a `std::string_view` and compare without copying: `findNode`, `getControl`, `getClip`, `getUniform`, `Properties::get`, and more. When you write a map keyed by string, make it searchable by `string_view`:

```cpp
std::unordered_map<std::string, Thing, Utils::StringHash, std::equal_to<>> _things;
auto it = _things.find(name);   // name is a std::string_view: no std::string is built
```

### Containers

- **`reserve`** vectors when you load, to the size they will need.
- **`clear()`, don't destroy:** a cleared vector keeps its capacity.
- **Reuse objects instead of creating them.** Disable and re-enable a node (`setEnabled`) rather than removing it and making a new one. Keep a pool of bullets or particles.
- **Avoid `std::function` in per-frame code.** It can allocate for a large callable. Use a [signal](signals.md), a template parameter or a function pointer.
- **Never `make_shared` or `make_unique` in `update` or `render`.**

### What the engine already does

- **Signals** keep their links inside the connections, so connecting, emitting and disconnecting never allocate.
- **AI messages** are values with their parameters inline.
- **Animation clips** reuse the list nodes of clips that finished.
- **Logging** formats in a 1 KB buffer on the stack.
- **Physics and audio** keep their library objects inside the controller with [`InPlacePimpl`](hidden-libraries.md), not in separate allocations.

## Never block

A browser calls the game once per frame on a single thread, so a frame must also never wait. No `sleep`, no waiting on a thread or a mutex, no busy loops. Split long work across frames, or use a timer. See [The game loop](../game-loop.md#never-block).

## Leaks

The `debug-mem` and `linux-gcc-debug-mem` presets turn on `ONEPLAY_MEM_LEAK_DETECTION`. Every allocation is tracked with the call stack that made it, and a report of what was never freed is printed when the program ends.

- **On Linux**, a few allocations by system libraries, such as Mesa's LLVM, stay until the end. They show `line 0 in file ''`.
- **Leak-detection builds link with `-rdynamic` on Linux**, so the stacks show function names.
- **A leak-detection build cannot be combined with a sanitizer**: both replace `operator new`.

## Heap tests

The heap tests in [`tests/heap/`](../../tests/heap/) check memory directly. Every heap test fails if it ends with more heap allocated than it started with, and a test can measure what a piece of code does:

```cpp
TEST_F(SceneHeap, FindingANodeByIdAllocatesNothing) {
    const ScenePtr scene = makeScene();
    const HeapTest::Usage usage = HeapTest::measure([&] { std::ignore = scene->findNode("leaf-9-9"); });
    EXPECT_TRUE(HeapTest::allocationsAtMost(usage, 0));   // also noLeaks(usage), peakAtMost(usage, 64_KiB)
}
```

Add one when you write code that must not allocate, so it stays that way. See [Testing](../testing.md#heap-tests).

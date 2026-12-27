# Design Decisions

This page explains the engine's main design choices: the problem behind each one, what else could have been done, and what the choice costs. It is for engineers who want to know why the engine is built this way, or who are about to change it.

To learn how to use what is described here, read the [patterns](patterns/README.md). For the C++ behind it, read [C++ techniques](cpp-techniques.md).

## Overview

Two facts drive most of the choices. The engine must run in a web page on a small device, and mistakes should fail when the code compiles, not when the game runs.

| Decision | Chosen instead of | Main cost |
| --- | --- | --- |
| [No exceptions and no RTTI](#no-exceptions-and-no-rtti) | The compiler's defaults | A standard library call that throws ends the program |
| [Errors are return values](#errors-are-return-values) | Exceptions, error codes with out-parameters, ending the program | Every caller must check |
| [Signals replace listener interfaces](#signals-replace-listener-interfaces) | Virtual listeners, `std::function` lists | Callbacks cannot capture |
| [Factories make every shared object](#factories-make-every-shared-object) | Public constructors, manual reference counts | A key parameter in each constructor |
| [Handles name what the engine may destroy](#handles-name-what-the-engine-may-destroy) | Raw pointers, `shared_ptr` | A lookup at each use |
| [A running frame allocates nothing](#a-running-frame-allocates-nothing) | A custom allocator, or no rule | Buffers are kept, and code must reuse them |
| [Libraries stay out of the headers](#libraries-stay-out-of-the-headers) | Including them, or a pimpl on the heap | A size to maintain by hand |
| [Modules plug into the core](#modules-plug-into-the-core) | One library with `#ifdef`s | Extension points to design |
| [One renderer for three platforms](#one-renderer-for-three-platforms) | A renderer for each API | Only what OpenGL ES 3 offers |
| [One thread that never blocks](#one-thread-that-never-blocks) | Worker threads | One core does all the work |
| [A YAML reader of our own](#a-yaml-reader-of-our-own) | A YAML library | Part of YAML is not supported |

[Known limits](#known-limits) lists what the engine does not do, and [Problems that shaped the design](#problems-that-shaped-the-design) tells where some of the rules came from.

## No exceptions and no RTTI

**The problem.** Exceptions need unwinding tables in the binary, and run-time type information (RTTI) adds data for each class with virtual functions. The web build also targets Chromium 83, which has no native WebAssembly exceptions.

**The choice.** Every platform builds with `-fno-exceptions -fno-rtti`, or MSVC's equivalents. Every function is `noexcept`. Three small mechanisms replace `dynamic_cast`; see [Checked casts without RTTI](patterns/type-safety.md#checked-casts-without-rtti).

**Alternatives.**

- **Turn them off for the web only.** Then the same code would fail in different ways on different platforms, and desktop testing would not cover the web.
- **Keep RTTI, avoid exceptions.** The engine had 77 uses of `dynamic_cast`. They asked which kind of drawable, joint or container an object is, and one virtual call answers that.

**What it costs.**

- **A throwing call ends the program.** `std::stoi` on bad text, or running out of memory, cannot be caught. The engine uses the functions that do not throw; see [Errors](patterns/errors.md#no-exceptions).
- **Each class in a checked hierarchy writes its own `isKindOf`.** Forgetting it is a compile error when code casts to that class.
- **Some standard types are off limits**, such as `std::any`, which needs RTTI for its casts.

## Errors are return values

**The problem.** In gameplay3d, a missing file ended the program inside the loader. That is wrong for a web page, and for a device with no keyboard.

**The choice.** A function that can fail returns `Core::Result<T>`: a value or an `ErrorCode`. The details are logged where the failure happens. The game decides what it can run without.

**Alternatives.**

- **Exceptions** are off, for the reasons above. They also hide which calls can fail.
- **A null pointer** says that something failed, but not why, and nothing makes the caller check it.
- **`std::expected`** is the right type, but it needs C++23 and the engine is C++20.

So `Result` is a subset of `std::expected` with the same names. One alias in [`Result.h`](../OnePlayLib/core/oneplay/core/Result.h) decides which type it is. The `linux-gcc14-cxx23` preset builds the whole engine on the real `std::expected`, which proves that the switch needs no other change.

**What it costs.**

- **Every caller has a check to write.** `[[nodiscard]]` makes forgetting it a compile error, and `and_then` and `transform` shorten chains.
- **The code alone is coarse.** A caller learns `InvalidData`, not the line number. The line is in the log.
- **Our own type is code to maintain** until the engine moves to C++23.

## Signals replace listener interfaces

**The problem.** A listener registered a raw pointer to itself, and had to unregister before it died. Forgetting that left a dangling pointer. One interface also had one callback for every event, so each listener switched on an event type.

**The choice.** `Core::Signal` and `Core::ScopedConnection`. The subscriber keeps the connection as a member, and the connection ends when either side is destroyed.

**Alternatives.**

- **A list of `std::function`.** It accepts any callable, but may allocate for one with captures. Removing an entry needs a token anyway.
- **A list of `weak_ptr` to listeners.** Every subscriber would have to be a `shared_ptr`, and each call would lock one.
- **An event queue.** Events would arrive later than they happened, and the queue needs storage. Only delayed AI messages work that way, because being late is their purpose.

**What it costs.**

- **No captures.** A connection stores one object pointer and one function pointer. State goes in the object that is passed.
- **A connection is seven words**, because it holds its own list links. That is what makes connecting free of allocations.
- **One thread only.** There is no locking.

[Signals](patterns/signals.md#how-it-works-inside) explains the implementation.

## Factories make every shared object

**The problem.** gameplay3d counted references by hand. A missing `release` leaked, and an extra one freed an object still in use.

**The choice.** Factories return smart pointers. Constructors take a `Core::FactoryKey<T>` that only the class itself can make, so no other code can call them.

**Alternatives.**

- **A private constructor and `shared_ptr<T>(new T)`.** `std::make_shared` cannot call a private constructor. So this needs a raw `new` and two allocations: the object, and its reference counts.
- **Public constructors.** Someone will put a `Node` on the stack, and `weak_from_this()` then finds nothing.
- **`unique_ptr` everywhere.** Textures, materials and meshes really are shared, and gameplay code needs to hold nodes safely.

**What it costs.**

- **`shared_ptr` usually counts with atomic operations**, even though the engine uses one thread. So hot code passes references and raw pointers, and does not copy the smart pointer.
- **Weak caches keep memory a little longer.** `make_shared` puts the object and its counts in one block. The object is destroyed on time, but the block stays until the last `weak_ptr` goes. `Game::purgeUnused()` clears those.
- **Cycles can still leak.** Trees therefore point up with raw pointers; see [Trees](patterns/ownership.md#trees).

## Handles name what the engine may destroy

**The problem.** A physics constraint goes when either of its two bodies goes. Game code that kept a pointer to it would then hold a dangling one.

**The choice.** `Core::Handle<T>`: 32 bits, with a slot index (20 bits) and a generation (12 bits). When a constraint goes, its slot's generation changes, so older handles find nothing.

**Alternatives.**

- **A raw pointer** cannot tell that its object is gone.
- **A `shared_ptr`** would keep alive a constraint whose bodies no longer exist.
- **A `weak_ptr`** would be safe. But the controller would have to share ownership of an object that has one owner, and each handle would be 16 bytes on a 64-bit platform.

**What it costs.**

- **A lookup for each use**: a bounds check and a comparison.
- **The generation wraps around.** After 4,095 reuses of one slot, a very old handle could match a new object. Constraints are not made and destroyed that often, so 12 bits are enough here. A pool of bullets would need more.

## A running frame allocates nothing

**The problem.** Allocating in every frame fragments a small heap and makes frame times uneven. A WebAssembly heap only grows.

**The choice.** The engine allocates while it loads. After 30 warm-up frames, debug builds report every allocation in a running frame, with its call stack. The sample tour then fails.

**Alternatives.**

- **A frame arena or pool allocator.** It makes allocations cheap, but each container must then be told about it, and data must not outlive the frame. Kept buffers were enough here.
- **A guideline without a check.** Nobody sees one more `std::string` in a review. A counter does.

**What it costs.**

- **Memory stays reserved.** A buffer keeps the largest size it ever needed.
- **APIs are shaped by it**: `std::string_view` parameters, messages with inline storage, connections that hold their own links.
- **Only `operator new` is counted.** `malloc` and a library's own allocator are not seen.

[Memory and frames](patterns/memory-and-frames.md) has the techniques and tools.

## Libraries stay out of the headers

**The problem.** Including `PhysicsController.h` compiled all of Bullet. `windows.h` brought in macros such as `min`, `max`, `near` and `far`.

**The choice.** Public headers name no third-party library. Where a class must hold library objects by value, `Core::InPlacePimpl` keeps them inside the object, in storage whose size the header states.

**Alternatives.**

- **A pimpl with `std::unique_ptr`.** It hides the library as well, and never needs a size. It costs an allocation and a pointer to follow.
- **Forward declarations only.** They are used wherever a header needs just a pointer or reference. They cannot declare a member held by value.
- **An abstract interface.** It adds a virtual call to each function, for a class that has only one implementation.

**What it costs.**

- **The size is a constant that someone must keep.** If it is too small, the build stops with a message that says so. If it is too large, it wastes memory without a warning.
- **The owner cannot be copied or moved.** The controllers never are.

For a class whose private part varies in size, the classic pimpl is the better choice. [Hidden libraries](patterns/hidden-libraries.md#which-technique-to-use) compares the techniques.

## Modules plug into the core

**The problem.** A page that shows one 3D model should not have to download physics, audio and a UI.

**The choice.** Nine optional static libraries. The core offers extension points, and never names a module's type. CMake generates the one file that registers the modules a build has.

**Alternatives.**

- **`#ifdef` in one library.** Each combination of options is then a different program, and most are never compiled.
- **Modules that register themselves from static objects.** A linker drops an object file in a static library when nothing refers to it. Such a module could vanish without an error. The order of static objects in different files is also not defined.
- **Plug-ins loaded at run time.** They add an ABI to keep stable, and the web build is one file.

**What it costs.** The core must have an extension point for each thing a module needs. Terrain is an example: physics used its internals, so the core gained an interface for "a drawable with heights". Physics now builds without the terrain module.

**What it saves.** The `viewer` sample shrinks from 1,296 KB to 263 KB on Windows, and from 561 KB to 113 KB in the browser with gzip. [Choosing engine modules](building.md#choosing-engine-modules) has the table, and [Architecture](architecture.md#how-modules-plug-into-the-core) lists the extension points.

## One renderer for three platforms

**The problem.** The engine runs on desktop OpenGL, OpenGL ES 3 and WebGL 2.

**The choice.** The renderer uses only what all three offer. Every draw goes through a vertex array object and a buffer object. The differences are in `GL.h`, in the lines that `Effect.cpp` puts before each shader, and in a few lines of `Display.cpp` and `Texture.cpp`.

**Alternatives.**

- **A renderer interface with one implementation for each API.** That is the way to add Vulkan or WebGPU. For three versions of nearly the same API, it would be three copies of the same code.
- **Desktop OpenGL first, and a port later.** The desktop build would then keep using features the web does not have.

**What it costs.** No compute or geometry shaders, because WebGL 2 has neither. In return, `linux-gles-debug` shows on a desktop what the browser will do.

## One thread that never blocks

**The problem.** A browser calls the game once per frame. A frame that waits freezes the page. Threads in WebAssembly also need special HTTP headers from the server that hosts the page.

**The choice.** All engine code runs on the game's thread, and never sleeps. The audio streaming thread, its mutex and its condition variable were removed; streams are refilled once per frame.

**Alternatives.**

- **Threads on desktop only.** Two audio paths would need testing, and only one would run in the browser.
- **A job system.** It helps when one core is not enough. No sample needs that yet.

**What it costs.**

- **Work is limited to one core**, and a long load stops the frames until it is done.
- **A long frame can starve an audio stream**, because nothing refills it in between.

In return, signals, scene changes and caches need no locks. A data race between engine threads cannot happen.

## A YAML reader of our own

**The problem.** gameplay3d had its own text format, which no editor understood.

**The choice.** Data files are YAML, read by [one source file](../OnePlayLib/core/oneplay/utils/YamlReader.cpp) into the same `Properties` tree as before. The reader supports the part of YAML the files use. Anything else is an error with a line number.

**Alternatives.**

- **A YAML library.** It would support far more than the files need, and add to the download. Some, such as yaml-cpp, also report errors with exceptions.
- **JSON.** It has no comments, and is harder to write by hand.

**What it costs.** Anchors and block scalars do not work, and the reader is code to maintain. It must also defend itself: nesting is limited to 64 levels, because a deeper file could overflow the browser's 1 MB stack.

## Problems that shaped the design

Each of these was found by measuring or by a new kind of build, and left a rule behind.

- **A web build that got slower with each sample.** The frame time rose from 0.3 ms to 4.5 ms during the tour. A CPU profile showed the audio listener's position being sent every frame. While the page's audio is suspended, the browser queues each update. The listener is now sent only when it changes, and every sample averages between 0.15 and 0.55 ms. *The rule: do not send state that did not change.*
- **Terrain that drew black.** The terrain module registered itself from a static object. Once it was a library of its own, that object was made before the list it registered in, and the list then started empty. The list is now a static inside a function, made at first use. *The rule: a static object may not depend on a static in another file.*
- **Frame buffers that were never freed.** A cache held them with `shared_ptr`, so each one lived until the program ended. *The rule: caches hold weak pointers.*
- **Log messages with wrong arguments.** The move from `printf` to `std::format` strings, which the compiler checks, found two of them. One printed floats with `%d`. *The rule: let the compiler check what it can.*
- **Constraints that were skipped.** A rigid body destroyed its constraints while it walked the list of them, and each one removed itself from that list. Every other constraint was missed. *The rule: a list that changes while it is walked needs a type made for that.*
- **Corrupt files that asked for gigabytes.** Loaders trusted the sizes in a file. They now compare each size with what is left of the file, and tests build corrupt files byte by byte. *The rule: refuse, do not trust.*

## Known limits

- **One game per process.** `Game::getInstance()` is global, which also makes some code hard to test alone.
- **No entity component system.** Nodes are separate heap objects in a tree, with a few components each. That keeps files and game code simple. A scene with tens of thousands of moving objects would want their data in arrays.
- **The game walks and draws the scene itself.** The engine does not sort draws. `Scene::getNext()` skips a group node outside the camera's view, but not a node that has a drawable of its own. The bounding volumes and `Frustum` are there for a game that needs more.
- **No ETC2 textures yet.** Most images are PNG, which makes the web build's `.data` files and its use of GPU memory larger.
- **Rendering has no unit tests.** The sample tour checks for GL errors, and its screenshots are compared by eye.
- **Forward rendering, one API family.** There is no Vulkan, Metal or WebGPU.

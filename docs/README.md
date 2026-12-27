# OnePlay Developer Guide

These pages are for engineers who are new to OnePlay and want to work on the engine or write a game with it. They explain how the engine is put together, the patterns its code follows, and why.

The [main README](../README.md) introduces the engine, its features and its samples.

## Where to start

Read these in order on your first day. Together they take about an hour.

1. **[Getting started](getting-started.md)**: build, run a sample, run the tests, and find your way around the repository.
2. **[Architecture](architecture.md)**: the layers, the modules, the folders and namespaces, and how optional modules plug into the core.
3. **[The game loop](game-loop.md)**: what happens from `main()` to the last frame, and where your code runs.
4. **[Patterns](patterns/README.md)**: the handful of rules that every file follows. Read them before you change code.

Then read [Design decisions](design-decisions.md) to learn why the engine is built this way, and the rest when you need it.

## All pages

| Page | What it covers |
| --- | --- |
| [Getting started](getting-started.md) | First build, first run, first test, and a map of the repository |
| [Building](building.md) | Every preset and CMake option, on Windows, on Linux and for the web; embedding a game in a page; library packages |
| [Architecture](architecture.md) | Layers, modules, namespaces, platform folders, public and internal headers |
| [The game loop](game-loop.md) | Start-up, the frame, time, pausing, input, timers and shutdown |
| [Scenes and rendering](scenes-and-rendering.md) | Scenes, nodes, drawables, components, cameras, lights, materials and drawing |
| [Data files](data-files.md) | The YAML data files, `Properties`, references between files, and bundles |
| [Engine modules](modules.md) | What each optional module adds, and what it hooks into |
| **Why and how** | |
| [Design decisions](design-decisions.md) | The main choices, the alternatives, what each one costs, and the known limits |
| [C++ techniques](cpp-techniques.md) | The C++ behind the engine: where each technique is used, and four explained step by step |
| [Modernization](modernization.md) | What changed from gameplay3d, category by category, with "before and after" code |
| **Patterns** | |
| [Patterns overview](patterns/README.md) | The rules in one page, with links to the details |
| [Ownership and factories](patterns/ownership.md) | `FactoryKey`, who owns what, weak references, handles, asset caches |
| [Signals](patterns/signals.md) | `Core::Signal` and `ScopedConnection`, which replace listener interfaces |
| [Errors](patterns/errors.md) | No exceptions, `Core::Result`, logging, and who may end the program |
| [Type safety](patterns/type-safety.md) | Angles, flags, enums, checked casts without RTTI, typed properties |
| [Memory and frames](patterns/memory-and-frames.md) | No heap allocation in a running frame, and the tools that check it |
| [Hidden libraries](patterns/hidden-libraries.md) | Keeping OpenGL, Bullet and OpenAL out of public headers, `InPlacePimpl` |
| **Working on the code** | |
| [Testing](testing.md) | Unit tests, heap tests, compile-fail tests, sanitizers, the sample tour |
| [How-to recipes](how-to.md) | Step-by-step: a new game, signal, loader, control, module, test |
| [Code conventions](conventions.md) | Naming, includes, comments, formatting and commit messages |
| [Glossary](glossary.md) | The engine's terms in one line each |

## OnePlay in one paragraph

OnePlay is a C++20 3D game engine, started from [gameplay3d](https://github.com/gameplay3d/gameplay) and rewritten for small devices and web pages. It runs on Windows (Win32 and OpenGL), Linux (SDL3 with OpenGL or OpenGL ES 3) and in browsers (WebAssembly and WebGL 2). It builds without exceptions and without RTTI. It returns errors as values, never ends the program on a bad file, and does not touch the heap in a running frame. Most of the engine is optional modules that a game can leave out. Data files are YAML.

## Other reading

- **[No Fear Templates](NoFearTemplates.md)**: a guide to C++ templates, from function templates to C++20 concepts. Read it if `requires` clauses or `template <auto Method>` look strange to you; the engine uses both.
- **The headers.** Every public function has a Doxygen comment. When a page here and a header disagree, the header is right, and the page needs fixing.

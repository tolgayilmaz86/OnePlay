# Code Conventions

How code in OnePlay is named, laid out, commented and committed. Most of the layout is enforced by clang-format; the rest is checked in review. When in doubt, match the file you are in.

## Naming

| What | Style | Examples |
| --- | --- | --- |
| Classes, structs, enums, concepts | `PascalCase` | `PhysicsController`, `FindOptions`, `KnownDrawable` |
| Functions, variables, parameters | `camelCase` | `getWorldMatrix`, `elapsedTime` |
| Member variables | `_camelCase` | `_scene`, `_firstChild` |
| Constants | `kPascalCase` | `kPi`, `kMaxIndex`, `Control::kAnimateOpacity` |
| Private and protected class constants | `_kPascalCase` | `_kAllocationWarmupFrames`, `_kImplSize` |
| File-scope globals in a `.cpp` | `g_camelCase` | `g_gameInstance`, `g_effectCache` |
| Enumerators | `UPPER_CASE` in the older enums, `PascalCase` in newer ones | `Texture::LINEAR`; `ErrorCode::FileNotFound` |
| Namespaces | Named after the folder, plural when the folder's main class has its name | `Scenes`, `Animations`, `Terrains`, `Physics`, `UI` |
| Shared pointer aliases | `<Class>Ptr`, `<Class>WeakPtr` | `NodePtr`, `ControlWeakPtr` |
| Getters and setters | `getX`, `setX`, `isX`, `hasX` | `getTranslation`, `isEnabled`, `hasTag` |
| Signals | `onEvent` | `onClick`, `onValueChanged`, `onChanged` |
| Files | Named after their main class | `PhysicsController.h`, `PhysicsController.cpp` |

Names do not begin with two underscores, or with an underscore and a capital letter, which are reserved: `_kImplSize` is fine, `_Impl` is not.

## Files

### Headers

```cpp
/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * ...
 */
#pragma once

#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

#include <memory>

namespace OnePlay::Physics {
    class PhysicsRigidBody;   // other modules' types: forward-declared, named with their namespace
}  // namespace OnePlay::Physics

namespace OnePlay::Scenes {

    /**
     * What the class is for, in a sentence or two.
     */
    class Door {
    public:
        /**
         * Opens the door.
         *
         * @param speed How fast, in metres per second.
         */
        void open(float speed) noexcept;
    };

}  // namespace OnePlay::Scenes
```

- **Every file starts with the Apache licence comment.**
- **`#pragma once`**, not include guards.
- **Every public and protected function has a Doxygen comment** (`/** ... */`), with `@param`, `@return` and `@tparam` where they help. An override of an interface function uses `/** @copydoc Interface::function */`.
- **Name another module's types with their namespace** in headers: `Scenes::Node*`, `Math::Vector3`.
- **No `using namespace` in headers.**
- **Forward-declare** what you only name by pointer or reference.
- **No third-party library header** in a public header. See [Hidden libraries](patterns/hidden-libraries.md).

### Sources

```cpp
#include <oneplay/Base.h>
#include <oneplay/scenes/Door.h>

#include <algorithm>

namespace {
    LOG_DECLARE_MODULE(Door);
}

using namespace OnePlay::Math;

namespace OnePlay::Scenes {

    //----------------------------------------------------------------------------
    void Door::open(float speed) noexcept {
        // ...
    }

}  // namespace OnePlay::Scenes
```

- **Declare the file's log module** at the top, in an anonymous namespace.
- **`using namespace` is allowed in `.cpp` files**, for the modules the file uses.
- **Each function definition starts with the separator line** `//----------------------------------------------------------------------------`, above its comments.
- **File-local helpers** go in an anonymous namespace or are `static`.
- **Samples** include `samples/common/OnePlayAll.h`, which includes every engine header and brings every namespace into scope. A game outside the repository would include and name only what it uses.

### Includes

- **Engine headers use angle brackets and the full path**: `#include <oneplay/scenes/Node.h>`. Never a relative path.
- **Only a sample's own headers use quotes**: `#include "SamplesGame.h"`.
- **The order is kept by clang-format**, in groups separated by a blank line: the file's own header (in a `.cpp`), engine headers with `<oneplay/Base.h>` first, the standard library, other libraries (with `<Windows.h>` first), then a sample's own headers.
- **`<oneplay/Base.h>` comes first in every engine file.** It brings in the standard headers in the right order (before the leak detector's redefinition of `new`) and the logger.

## Functions

The [patterns](patterns/README.md) explain these; here they are as a checklist for each function you write:

- [ ] **`noexcept`**, always.
- [ ] **`[[nodiscard]]`** on getters, queries, factories and anything returning a `Result`.
- [ ] **`const`** when it does not change the object.
- [ ] **A reference** for an argument that must not be null; a pointer only when null is allowed.
- [ ] **`std::string_view`** for a name it only reads; `const std::string&` when it keeps a copy.
- [ ] **`Math::Radians`** for an angle; **`Core::Flags<E>`** for a set of flags; **an options struct** instead of a second `bool`.
- [ ] **`Core::Result<T>`** if it can fail for a reason the caller should know.
- [ ] **`explicit`** on a constructor of one argument.
- [ ] **`override`** on an override, and **`final`** on a class nothing derives from.
- [ ] **No allocation** if it runs every frame.

## Classes

- **Initialise members where they are declared**: `bool _active{false};`. Constructors then only set what differs.
- **`= default` and `= delete`** for special members, and the rule of five: a class that declares one declares all of them.
- **A class with virtual functions has a virtual destructor.**
- **Factories, not constructors**, for objects the engine hands out. See [Ownership](patterns/ownership.md).
- **Small, single-purpose functions.** A long function is split by what its parts do; clang-tidy's cognitive-complexity check lists the candidates, and the commit history has many such splits.

## Formatting

[`tools/format.sh`](../tools/format.sh) runs clang-format **21** with [`.clang-format`](../.clang-format): Google style, with

- 4-space indents, 120 columns, attached braces;
- namespace bodies and `case` labels indented;
- constructor initialisers and base lists broken before the comma;
- short functions on one line only when empty;
- a top-level function's return type on its own line.

```sh
tools/format.sh                  # format every tracked source
tools/format.sh --changed-only   # only the files you touched
tools/format.sh --check          # report, change nothing (exit 1 if any)
```

Other clang-format versions format differently, so the script warns when it finds another one.

## Warnings

The build turns on many warnings (see the comments in [`CMakeLists.txt`](../CMakeLists.txt) for each one and why), and makes the most important ones errors in every build:

- a discarded `[[nodiscard]]` result (MSVC C4834, GCC/Clang `unused-result`);
- a function that does not return a value (`return-type`);
- a wrong format string (`format`), or a class passed to a C variadic function (C4840).

`tools/check.sh` builds with all warnings as errors. A change must build without warnings on Windows and, if you can, on Linux.

Conversion warnings (C4244, C4267, `-Wconversion`) are off for now. They are being fixed module by module; do not add new ones.

## Comments

- **Say why, not what.** The code says what it does; a comment says what the code cannot: the reason, the constraint, the measured number.
- **Write plain sentences**, in the present tense: "Sent when the slider's value changes." "Returns the node, or nullptr if there is none."
- **Name the unit** of a number that has one: milliseconds, pixels, bytes, degrees.
- **Keep comments true.** When you change code, change its comments. Some older comments are gameplay3d's and may be wrong; fix one when you see it.

## Commits

Look at `git log` for the style:

```
Split Theme::create into the cache, the sprites and the styles
Fix out-of-bounds reads of B-spline and smooth curves blending a loop
Keep Bullet out of the physics headers
Give physics objects their controller instead of looking it up
```

- **The subject says what the commit does**, in the imperative, in sentence case, without a prefix or a full stop. It names the code it changes.
- **The body says why**, and what was checked: "Every interpolation type gave bit-identical results before and after."
- **One change per commit.** A refactor and a behaviour change are two commits. A reformat is its own commit.
- **Run `tools/check.sh` before you commit.**

## Documentation

- **The README** is the feature overview. **These pages** explain the design, and [Building](building.md) is the build reference. **The headers** document each function.
- **Update the docs in the same commit** as the change that makes them wrong.
- **Write as the existing pages do**: short sentences, plain words, bold lead-ins on list items, tables for comparisons, real code from the repository in examples.

## Do not

| Do not | Instead |
| --- | --- |
| `new`, `delete`, `SAFE_DELETE` | A factory, `make_shared`, `make_unique` |
| `dynamic_cast`, `typeid` | `checkedCast`, `drawableCast`, `getControl<T>`, `getComponent<T>` |
| `throw`, `try`, `catch` | `Core::Result` |
| `Log::Fatal`, `exit`, `abort` in the engine | Log with `Log::Error` and return the error |
| `printf`, `std::cout` for diagnostics | `Log::Info` and the other levels |
| `#ifdef _WIN32` in shared code | A platform folder |
| A listener interface | A `Core::Signal` |
| A `bool` pair in a signature | An options struct |
| A `float` angle | `Radians`, `90_deg` |
| An `int` of flags | `Core::Flags<E>` |
| Allocate in `update` or `render` | Allocate when loading; reuse |
| `sleep`, or waiting on a thread | Split the work across frames; use a timer |
| A third-party header in a public header | Forward declarations, `GlTypes.h`, `InPlacePimpl` |

## Versions

OnePlay uses [Semantic Versioning](https://semver.org/). A version is `MAJOR.MINOR.PATCH`:

| Part | Raise it when | Example |
| --- | --- | --- |
| `MAJOR` | A game must change its code or its data files to keep working | Renaming a public function |
| `MINOR` | You add something, and existing games still build and run | A new control |
| `PATCH` | You only fix something | A loader that rejected a valid file |

The version is in one place: `project(OnePlay VERSION ...)` in the root [`CMakeLists.txt`](../CMakeLists.txt). CMake generates `oneplay/Version.h` from it, so a game can read the version from `OnePlay::kVersion`:

```cpp
Log::Info("OnePlay {}", OnePlay::kVersion);
```

To release a version:

1. **Set the version** there.
2. **Describe the changes** in [`CHANGELOG.md`](../CHANGELOG.md), newest version first.
3. **Run `tools/check.sh`.**
4. **Commit, then tag the commit** with a `v` and the version, such as `v1.0.0`.
5. **Push the commit, then the tag.** The tag starts the [workflows](building.md#github-actions) that publish the library packages and the web demo.

Leave a released tag where it is. If a release has a mistake, fix it in the next `PATCH` version.

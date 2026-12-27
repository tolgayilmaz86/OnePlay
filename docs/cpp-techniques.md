# C++ Techniques

This page lists the C++ techniques the engine uses, where to see each one in the code, and why it is there. It is for engineers who know C++ and want to read the engine's core headers with ease.

[Design decisions](design-decisions.md) explains the choices behind the engine. [No Fear Templates](NoFearTemplates.md) teaches templates from the start.

## Overview

The first six sections are tables to look things up in. The last one explains four pieces of code step by step.

- [Object lifetime](#object-lifetime)
- [Types that prevent mistakes](#types-that-prevent-mistakes)
- [Templates and concepts](#templates-and-concepts)
- [Work done by the compiler](#work-done-by-the-compiler)
- [Memory](#memory)
- [Statics and threads](#statics-and-threads)
- [Four techniques step by step](#four-techniques-step-by-step)

## Object lifetime

| Technique | Where | Why it is there |
| --- | --- | --- |
| Resource acquisition is initialization (RAII): a destructor releases what the object holds | [`GlObjects.h`](../OnePlayLib/core/oneplay/renderer/GlObjects.h), `ScopedConnection`, `Game::PauseToken`, the allocation scopes | Every early return cleans up |
| Move-only types with `std::exchange` | `UniqueGlName` in [`GlObjects.h`](../OnePlayLib/core/oneplay/renderer/GlObjects.h) | A GL name has one owner, and a moved-from owner holds 0 |
| Stateless deleter as a template argument | `UniqueGlName<ShaderDeleter>` | The owner is one integer; the delete call is inlined |
| Passkey: a public constructor that needs a key only one class can make | [`Factory.h`](../OnePlayLib/core/oneplay/core/Factory.h) | `std::make_shared` works, and nobody else can construct |
| Weak cache | `Texture`, `Effect`, `FrameBuffer` | The same file gives the same object, without keeping it alive |
| `weak_from_this().lock()` | [`FormManager.cpp`](../OnePlayLib/ui/oneplay/ui/FormManager.cpp) | It gives a null pointer when there is no owner; `shared_from_this()` would throw |
| Index and generation | [`Handle.h`](../OnePlayLib/core/oneplay/core/Handle.h) | A stale handle finds nothing, instead of another object |
| Members ordered for destruction | [Signals](patterns/signals.md#scopedconnection) | Members are destroyed in reverse order, so connections go first |

## Types that prevent mistakes

| Technique | Where | Why it is there |
| --- | --- | --- |
| Strong types with user-defined literals | `90_deg` in [`Angle.h`](../OnePlayLib/core/oneplay/math/Angle.h) | A plain number is not an angle |
| One implicit conversion, chosen on purpose | `Degrees` to `Radians` | Callers may use either unit; a `float` still does not convert |
| Flag sets over a scoped enum | [`Flags.h`](../OnePlayLib/core/oneplay/core/Flags.h) | An integer, or another enum's flag, does not compile |
| Hidden friends: operators defined inside the class | `operator\|` in [`Flags.h`](../OnePlayLib/core/oneplay/core/Flags.h) | They are found only for flags, and allow a conversion on either side |
| Phantom tag type | `Handle<Tag>` | Handles to different objects are different types, at no cost |
| Options struct with designated initializers | `findNode("x", {.exactMatch = false})` | A call names its options; two bools cannot be swapped |
| `[[nodiscard]]` on a type | `ScopedConnection`, `Game::PauseToken` | Ignoring one would undo it at once |
| Friend named by a template argument | `friend Owner;` in [`Signal.h`](../OnePlayLib/core/oneplay/core/Signal.h) | Only the owner can emit |

## Templates and concepts

| Technique | Where | Why it is there |
| --- | --- | --- |
| Concepts on public templates | [`Concepts.h`](../OnePlayLib/core/oneplay/core/Concepts.h), `IndexType` in [`Mesh.h`](../OnePlayLib/core/oneplay/graphics/Mesh.h) | A wrong argument fails at the call, with a short message |
| A concept that checks who declares a member | `DeclaresKind` in [`TypeId.h`](../OnePlayLib/core/oneplay/core/TypeId.h) | A class that only inherits `isKindOf` would answer as its base |
| The curiously recurring template pattern (CRTP): a base that knows its derived class | `CreatableWithKey<T>` in [`Factory.h`](../OnePlayLib/core/oneplay/core/Factory.h) | One `create()` for many classes, with no virtual call |
| A function as a template argument: `template <auto Method>` | `connect<&Menu::play>(*this)` in [`Signal.h`](../OnePlayLib/core/oneplay/core/Signal.h) | The function is part of the type, so nothing is stored for it |
| Type erasure without the heap | `Delegate` in [`Signal.h`](../OnePlayLib/core/oneplay/core/Signal.h) | One connection type for every signal; see [Signals](patterns/signals.md#how-it-works-inside) |
| `std::type_identity_t` to stop deduction | [`Logger.h`](../OnePlayLib/core/oneplay/utils/Logger.h) | The format string's type comes from the arguments, not the other way round |
| Inheriting `operator()` from several lambdas | `overloaded` in [`VariantUtils.h`](../OnePlayLib/core/oneplay/utils/VariantUtils.h) | `std::visit` with one lambda for each type |
| Fold expression | `variant_alternative_count` in [`VariantUtils.h`](../OnePlayLib/core/oneplay/utils/VariantUtils.h) | Counts a type among a variant's alternatives |
| A lambda that takes itself as an argument | `Scene::pick` in [`Scene.cpp`](../OnePlayLib/core/oneplay/scenes/Scene.cpp) | A recursive walk without a `std::function` |

## Work done by the compiler

| Technique | Where | Why it is there |
| --- | --- | --- |
| `consteval` constructor | `FormatWithLocation` in [`Logger.h`](../OnePlayLib/core/oneplay/utils/Logger.h) | A format string that does not match its arguments does not compile |
| `std::source_location` as a default argument | The same constructor | A log line names its caller's file and line, without a macro |
| `if constexpr` on the log level | `Module::log` in [`Logger.h`](../OnePlayLib/core/oneplay/utils/Logger.h) | A level that is left out compiles to nothing, though its arguments are still evaluated |
| `static_assert` on another library's types | [`GL.h`](../OnePlayLib/core/oneplay/GL.h) | The engine's plain integers cannot drift from OpenGL's |
| Tests that must not compile | [`tests/compile-fail/`](../tests/compile-fail/) | They prove that the mistakes above are really refused |

## Memory

| Technique | Where | Why it is there |
| --- | --- | --- |
| Placement `new` in aligned storage | [`InPlacePimpl.h`](../OnePlayLib/core/oneplay/core/InPlacePimpl.h) | A hidden member that costs no allocation |
| A union with `construct_at` and `destroy_at` | [`detail/Expected.h`](../OnePlayLib/core/oneplay/core/detail/Expected.h) | A value or an error in the same place |
| Intrusive list | [`Signal.h`](../OnePlayLib/core/oneplay/core/Signal.h) | The subscriber's member is the list node |
| Fixed-capacity text | [`InlineString.h`](../OnePlayLib/core/oneplay/core/InlineString.h) | A message can be copied and queued without the heap |
| Heterogeneous lookup: a hash with `is_transparent` | `StringHash` in [`StringUtil.h`](../OnePlayLib/core/oneplay/utils/StringUtil.h) | A `std::string_view` finds a `std::string` key without a copy |
| `std::format_to_n` into a stack buffer | [`Logger.h`](../OnePlayLib/core/oneplay/utils/Logger.h), `Utils::formatTo` | Text without an allocation |
| Dirty flags, and work done on first use | [`Transform.cpp`](../OnePlayLib/core/oneplay/math/Transform.cpp) | A node moved three times builds its matrix once |

## Statics and threads

| Technique | Where | Why it is there |
| --- | --- | --- |
| A static inside a function | `customAutoBindingResolvers` in [`RenderState.cpp`](../OnePlayLib/core/oneplay/renderer/RenderState.cpp) | It is made at first use, whichever file runs first |
| `constinit` | [`AllocationStats.cpp`](../OnePlayLib/core/oneplay/utils/AllocationStats.cpp) | `operator new` runs before other statics are made, so its counters must already exist |
| `thread_local` | The same file | Each thread has its own tag and scopes |
| Relaxed atomics, and one acquire and release pair | The same file | Counters need no order; the saved call stack does |
| `inline` variable template | `kTypeTag` in [`TypeId.h`](../OnePlayLib/core/oneplay/core/TypeId.h) | One address per type in the whole program |

## Four techniques step by step

### A type identifier without RTTI

The engine needs to ask at run time which type an object is. `typeid` is off, so each type gets a variable, and the variable's address is the identifier:

```cpp
using TypeId = const void*;

template <typename T>
inline constexpr char kTypeTag = 0;

template <typename T>
constexpr TypeId typeId() noexcept { return &kTypeTag<T>; }
```

- **Why it is unique.** The template makes one variable for each `T`. `inline` makes the copies in different source files the same object.
- **What it costs.** One byte for each type, and a pointer comparison for each check.
- **What it cannot do.** It compares exact types. For "is this a `Slider` or derived from it?", each class adds an `isKindOf`.
- **What could break it.** Identifiers are not the same in two runs, so never write one to a file. A shared library may get its own copy of each variable; the engine links statically. Microsoft documents that its linker's `/OPT:ICF` may merge equal constants. In a test with MSVC 19.51 and release options, it did not.

### A pimpl without an allocation

[`InPlacePimpl`](../OnePlayLib/core/oneplay/core/InPlacePimpl.h) keeps an object whose type the header does not know:

```cpp
::new (static_cast<void*>(_storage.data())) Impl(std::forward<Args>(args)...);   // construct
return *std::launder(reinterpret_cast<Impl*>(_storage.data()));                  // access
get().~Impl();                                                                   // destroy
```

- **The storage** is an aligned array of `std::byte`. Its size is a template argument, because the header cannot ask for `sizeof(Impl)`.
- **Placement `new`** constructs an object in memory that already exists. Such an object needs an explicit destructor call.
- **`std::launder`** tells the compiler that a different object now lives at that address. Without it, using the converted pointer is undefined behaviour.
- **The checks are inside member functions.** A template's member function is compiled only where it is used. That is in the owner's `.cpp`, where `Impl` is complete. A check in the class itself would run too early.
- **Copying and moving are deleted.** Bullet's world keeps pointers to its neighbours in the same `Impl`, and a move would leave them pointing at the old place.

### A log call that checks its format

`Log::Warning("Failed to open '{}'.", path)` checks the text against the arguments, and records the caller's line. One parameter does both:

```cpp
template <typename... Args>
struct FormatWithLocation {
    template <typename Text>
        requires std::convertible_to<const Text&, std::string_view>
    consteval FormatWithLocation(const Text& text,
                                 std::source_location location = std::source_location::current()) noexcept
        : format(text), location(location) {}

    std::format_string<Args...> format;
    std::source_location location;
};

template <typename... Args>
static void Warning(FormatWithLocation<std::type_identity_t<Args>...> format, Args&&... args) noexcept;
```

- **`consteval`** makes the constructor run in the compiler. `std::format_string` checks the text there, and a mismatch is a compile error.
- **The default argument is evaluated at the caller.** That is why `current()` gives the caller's line. A parameter pack must come last, so a default argument after `args` would not work. The location is therefore part of the format parameter.
- **`std::type_identity_t`** stops the compiler from working out `Args` from the first parameter. It would fail, because a string literal is not a `FormatWithLocation` yet.

### Counting every allocation

Debug builds replace the global `operator new` and `delete` in [`AllocationStats.cpp`](../OnePlayLib/core/oneplay/utils/AllocationStats.cpp):

1. **`new` asks `malloc` for a little more**, and writes a header with the size and the tag before the memory it returns. The header's own alignment keeps that memory aligned.
2. **`delete` steps back to the header.** It then knows how many bytes to subtract, and from which tag.
3. **The counters are atomic, with relaxed order.** Libraries may allocate on their own threads. Each total must be right, but no thread uses a counter to learn about other memory.
4. **The peak uses a compare-and-swap loop.** Two threads may raise it at once, and the higher value must win.
5. **The first unexpected allocation saves its call stack.** One thread claims the slot with a compare-and-swap. It writes the stack, then sets a flag with release order. The reader loads the flag with acquire order, so it sees the whole stack.
6. **A flag for each thread stops recursion.** Capturing a stack may itself allocate.

**The limits.** Sanitizers bring their own `operator new`, so the two cannot be combined. Memory from `malloc` is not counted. Neither are types with stricter alignment than normal, because the engine does not replace that form of `new`.

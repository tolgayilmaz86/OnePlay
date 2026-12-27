# Type Safety

The public API is typed so that the mistakes gameplay3d allowed are now compile errors: an angle in the wrong unit, an integer where a flag was meant, two bools in the wrong order, a cast to the wrong type. Each mistake has a test in [`tests/compile-fail/`](../../tests/compile-fail/) that proves it does not compile.

```cpp
// Before: all of these compiled.
auto* volume = static_cast<Slider*>(form->getControl("volume"));
node->rotateY(90);                                     // degrees? radians?
game->clear(3, color, 1, 0);
scene->findNodes("wall", nodes, true, false);
properties->getVector3("gravity", &gravity);

// After: the call says what it means, and the mistakes above do not compile.
Slider* volume = form->getControl<Slider>("volume");   // or nullptr
node->rotateY(90_deg);
game->clear(Game::CLEAR_COLOR_DEPTH, color, 1, 0);
scene->findNodes("wall", nodes, {.exactMatch = false});
gravity = properties->get<Vector3>("gravity").value_or(gravity);
```

## Angles have a unit

[`Math::Degrees` and `Math::Radians`](../../OnePlayLib/core/oneplay/math/Angle.h) are types, not floats.

- **Functions that take an angle take `Radians`.** A `Degrees` converts to `Radians` on its own, so either unit can be passed.
- **A plain `float` does not convert.** Write its unit: `Radians(yaw)`, `Degrees(fov)`.
- **Literals:** `90_deg`, `0.5_rad`, after `using namespace OnePlay::Literals;`.
- **Get the number back** with `.value()` when you need it for math.

```cpp
node->rotateY(90_deg);
camera = Camera::createPerspective(45_deg, ratio, 0.1f, 100.0f);
hinge->setLimits(0_deg, Degrees(maxOpen));
Quaternion::createFromAxisAngle(Vector3::unitY(), Radians(_yaw), &turn);
```

When you add a function that takes an angle, make the parameter `Math::Radians`. Test: `AngleWithoutUnit.cpp`.

## Enums

**Every enum is scoped** (`enum class`). A scoped enum does not convert to an integer or to another enum, so a texture filter cannot be passed where a wrap mode or a GL constant is expected. Test: `EnumToInt.cpp`.

**`using enum` keeps the short spellings** that game code was written with:

```cpp
class Game {
public:
    enum class State : std::uint8_t { UNINITIALIZED, RUNNING, PAUSED };
    using enum State;          // Game::RUNNING works, as well as Game::State::RUNNING
};
```

**Enumerators keep upper-case names** (`LINEAR`, `CLEAR_COLOR`), the gameplay3d spelling. Newer enums in the core use mixed case (`ErrorCode::FileNotFound`, `VisitResult::Continue`); follow the style of the class you are in.

**The renderer's enums hold the engine's own values**, not GL's. [`GlEnums.h`](../../OnePlayLib/core/oneplay/renderer/GlEnums.h), an internal header, maps them to GL constants. That keeps GL out of the public headers.

## Flags

A set of flags is a [`Core::Flags<E>`](../../OnePlayLib/core/oneplay/core/Flags.h), never an `int`. It holds only flags of its own enum. Test: `FlagsFromInt.cpp`.

```cpp
class Display {
public:
    enum class ClearFlag : std::uint8_t { CLEAR_COLOR = 1, CLEAR_DEPTH = 2, CLEAR_STENCIL = 4,
                                          CLEAR_COLOR_DEPTH = CLEAR_COLOR | CLEAR_DEPTH, ... };
    using ClearFlags = Core::Flags<ClearFlag>;

    // Opt in to `a | b`, with a hidden friend next to the enum:
    friend constexpr ClearFlags operator|(ClearFlag a, ClearFlag b) noexcept { return ClearFlags(a) | b; }
};

ClearFlags flags = Display::CLEAR_COLOR | Display::CLEAR_DEPTH;
if (flags.has(Display::CLEAR_DEPTH)) { ... }
flags.set(Display::CLEAR_STENCIL).clear(Display::CLEAR_COLOR);
```

- **`has`** (every bit), **`hasAny`**, **`none`**, **`set`**, **`clear`**, and `|`, `&`, `^`.
- **`Flags::fromBits(n)` and `bits()`** convert to and from an integer. Use them only at a border, such as a value read from a file or passed to GL.
- **An enum whose values combine bits but is kept as one value**, such as a control's alignment `ALIGN_TOP_LEFT`, uses `Core::hasFlag(value, flag)` and `Core::withoutFlag(value, flag)` instead.

## Named options instead of bools

`findNode(id, true, false)` did not say which bool was which. Options are small structs with defaults now, used with designated initializers:

```cpp
scene->findNode("wheel", {.exactMatch = false});
config->getNamespace("window", {.byName = true});
```

A bare `bool` does not convert to them. Test: `BoolArguments.cpp`. Others: `FindOptions`, `NamespaceSearch`, `Font::TextLayout`.

When you add a function with a second `bool` parameter, make an options struct instead.

## Checked casts without RTTI

The engine builds with `-fno-rtti` (`/GR-` on MSVC): the code is smaller, and there is no `dynamic_cast` or `typeid`. Three mechanisms replace them. Pick the one the hierarchy already uses.

### 1. `Core::typeId<T>()`: find by exact type

[`TypeId.h`](../../OnePlayLib/core/oneplay/core/TypeId.h) gives each type a unique address: `typeId<T>()` is the address of an `inline` variable per type, the same in the whole program. It needs no RTTI and costs nothing at run time.

Modules and node components register under a type id, and are found by it:

```cpp
class AIController final : public Framework::Module {
public:
    AIController() noexcept : Module(Core::typeId<AIController>()) {}
};

AIController* ai = game->getModule<AIController>();        // compares type ids, then static_cast
AudioSource* sound = node->getComponent<AudioSource>();
```

A component can register as a base type, so it is found as that: every collision object registers as `PhysicsCollisionObject`.

### 2. `isKindOf` and `Core::checkedCast<T>()`: a class hierarchy

A hierarchy where code asks "is this a T, or derived from T?" gives each class an `isKindOf` override:

```cpp
class Slider : public Label {
public:
    [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
        return type == Core::typeId<Slider>() || Label::isKindOf(type);
    }
};

Slider* volume = Core::checkedCast<Slider>(control);   // nullptr if it is not a Slider
Slider* same = form->getControl<Slider>("volume");     // the same check, by id
if (control->is<Button>()) { ... }
```

`checkedCast<T>` requires that `T` itself declares `isKindOf`. A class that only inherits it would answer as its base, and a cast to it would pass for any object of the base; that does not compile. Test: `CheckedCastUndeclared.cpp`.

**Every new control type must override `isKindOf`.** Controls, containers and collision objects use this mechanism.

### 3. A type enum: `drawableCast<T>()`

A closed set of types can name itself with an enum. Drawables do: `Drawable::getType()` returns a `Drawable::Type`, and each drawable class has a `static constexpr Drawable::Type kType`.

```cpp
if (auto* model = node->getDrawableAs<Model>()) { ... }
auto* sprite = Graphics::drawableCast<Sprite>(drawable);   // nullptr for another type
```

The `KnownDrawable` concept requires `kType`, so asking for a type without one does not compile. Nodes use the same idea (`Node::getType()` is `NODE` or `JOINT`, and `jointCast` checks it).

## Typed properties

`Properties::get<T>` returns `std::optional<T>`, and `T` must be a type it knows how to read. See [Data files](../data-files.md#reading-a-file). Test: `PropertyType.cpp`.

## Typed buffers

- **`Mesh::setVertexData(vertices)`** takes a range of vertices and checks its size against the mesh.
- **`Mesh::addPart(type, indices)`** takes the index format from the indices' type: `std::uint8_t`, `std::uint16_t` or `std::uint32_t`. Signed or wider types do not compile, and no format can disagree with the data. Test: `IndexType.cpp`.
- **`MeshBatch::add`** takes any contiguous range of vertex structs that satisfy `Core::VertexLike` (trivially copyable, standard layout).
- **`std::span` with a size in its type** where a function writes a fixed number of values: `BoundingBox::getCorners(std::span<Vector3, 8>)`.

## Other rules

- **Constructors of one argument are `explicit`**, so a pointer does not turn into a `Vector3` by accident. Test: `ImplicitVector.cpp`. (`Flags(E)` is the deliberate exception: a flag is a set of one.)
- **Arguments that must not be null are references**, such as `setCollisionObject(Node&, ...)`. A pointer parameter means `nullptr` is allowed.
- **Templates are constrained with concepts**, so a wrong argument fails at the call with "constraint not satisfied", not deep inside the template. The shared ones are in [`Concepts.h`](../../OnePlayLib/core/oneplay/core/Concepts.h). [No Fear Templates](../NoFearTemplates.md) explains concepts from the start.
- **Getters and queries are `[[nodiscard]]`** and `const`. See [Errors](errors.md#nodiscard).

## The compile-fail tests

| Test | Proves that… |
| --- | --- |
| `AngleWithoutUnit` | a plain float is not an angle |
| `BoolArguments` | a bool is not an options struct |
| `CheckedCastUndeclared` | `checkedCast` refuses a class that does not declare `isKindOf` |
| `CreateWithoutFactory` | an object cannot be made without its factory |
| `DiscardedConnection`, `DiscardedPause`, `DiscardedProfiler` | a connection, pause token or profiler zone must be kept |
| `DiscardedNodiscard`, `DiscardedResult`, `UncheckedResult`, `ResultValue` | a result must be used and checked, and has no `value()` |
| `EnumToInt`, `FlagsFromInt` | enums and flags do not mix with integers |
| `ImplicitVector` | a pointer does not become a vector |
| `IndexType` | only unsigned 8-, 16- and 32-bit integers are indices |
| `PimplTooSmall` | an in-place pimpl that does not fit is an error |
| `PropertyType` | `get<T>` reads only types it knows |
| `SignalEmitOutsideOwner`, `SignalWrongSignature`, `ValueSignalOnButton` | signals are emitted by their owner and connected with the right signature |

[Testing](../testing.md#compile-fail-tests) explains how to add one.

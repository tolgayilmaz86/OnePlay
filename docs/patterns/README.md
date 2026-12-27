# Patterns

OnePlay's code follows a small set of rules. Most of them exist for one of three reasons: the engine runs on small devices and in web pages, it builds without exceptions and RTTI, and mistakes should fail at compile time rather than at run time.

Learn these before you change code. Reviewers will ask for them, and several are enforced by the compiler, by tests that check misuse does not compile, or by `tools/check.sh`. [Design decisions](../design-decisions.md) explains why these rules were chosen over others.

## The rules on one page

### Objects and ownership → [Ownership and factories](ownership.md)

- **Objects the engine hands out are made by factories**, such as `Node::create()` or `Light::createPoint()`, and returned as smart pointers. Constructors take a private `Core::FactoryKey<T>`, so nobody else can call them.
- **No `new` or `delete`** in engine code.
- **Every relationship has one kind of pointer:** `unique_ptr` for a sole owner, `shared_ptr` for shared assets and trees, a reference for "never null, not owned", a raw pointer for "maybe null, lives as long as its owner", `weak_ptr` for "may be gone", `Core::Handle<T>` for pooled objects the engine destroys.
- **Asset caches hold their assets weakly.** Call `Game::purgeUnused()` after unloading a level.

### Events → [Signals](signals.md)

- **Events are `Core::Signal<Owner, Args...>`**, not listener interfaces. Only `Owner` emits; anyone connects.
- **Connecting returns a `ScopedConnection`.** Keep it as a member of the object it calls. When either side goes, the connection ends.
- **Signals never allocate** and are safe to change from inside a callback.

### Errors → [Errors](errors.md)

- **No exceptions.** Every function is `noexcept`. A standard library call that would throw ends the program.
- **Failures are returned** as `Core::Result<T>`, a value or an `ErrorCode`, logged where they happen.
- **The engine never ends the program.** `Log::Fatal` is banned in `OnePlayLib`; the game decides what it cannot run without.
- **Results and getters are `[[nodiscard]]`**, and ignoring one is a compile error.

### Types → [Type safety](type-safety.md)

- **Angles have a unit:** functions take `Radians`; write `90_deg`.
- **Enums are scoped.** Sets of flags are `Core::Flags<E>`, not integers.
- **No RTTI.** Use `Core::typeId<T>()`, `checkedCast<T>`, `drawableCast<T>`, `getControl<T>`, `getComponent<T>`; never `dynamic_cast`.
- **Named options, not bool pairs:** `findNode("x", {.exactMatch = false})`.
- **Typed reads:** `properties->get<Vector3>("gravity")` returns `std::optional<Vector3>`.

### Memory → [Memory and frames](memory-and-frames.md)

- **A running frame allocates no heap memory.** Debug builds check every frame after a warm-up.
- **Look up by `std::string_view`**, reuse buffers, format into kept strings with `Utils::formatAppend`.
- **Allocate during loading**, inside a `LoadingScope` or `AllowAllocationScope`.
- **Never block** the game loop: no sleeps, no waiting on threads.

### Headers → [Hidden libraries](hidden-libraries.md)

- **Public headers include no OpenGL, Bullet, OpenAL, Vorbis, SDL or `windows.h`.** A test checks it.
- **`Core::InPlacePimpl`** keeps a class's private part, such as a Bullet world, inside the object, with no heap allocation.

## Where the building blocks are

All of them are small headers in [`OnePlayLib/core/oneplay/core/`](../../OnePlayLib/core/oneplay/core/) and [`utils/`](../../OnePlayLib/core/oneplay/utils/). Each has a long comment at the top; read it.

| Header | Gives you |
| --- | --- |
| [`core/Factory.h`](../../OnePlayLib/core/oneplay/core/Factory.h) | `FactoryKey`, `CreatableWithKey`, `StandaloneCreatableWithKey` |
| [`core/Signal.h`](../../OnePlayLib/core/oneplay/core/Signal.h) | `Signal`, `ScopedConnection` |
| [`core/Result.h`](../../OnePlayLib/core/oneplay/core/Result.h) | `Result`, `ErrorCode`, `fail` |
| [`core/Handle.h`](../../OnePlayLib/core/oneplay/core/Handle.h) | `Handle<Tag>`: index and generation |
| [`core/TypeId.h`](../../OnePlayLib/core/oneplay/core/TypeId.h) | `typeId<T>()`, `checkedCast<T>()` |
| [`core/Flags.h`](../../OnePlayLib/core/oneplay/core/Flags.h) | `Flags<E>` |
| [`core/InPlacePimpl.h`](../../OnePlayLib/core/oneplay/core/InPlacePimpl.h) | A pimpl stored inside its owner |
| [`core/InlineString.h`](../../OnePlayLib/core/oneplay/core/InlineString.h) | Text of fixed capacity that never allocates |
| [`core/Concepts.h`](../../OnePlayLib/core/oneplay/core/Concepts.h) | `VertexLike`, `TriviallyReadable`, `Vector3Like`, ... |
| [`math/Angle.h`](../../OnePlayLib/core/oneplay/math/Angle.h) | `Degrees`, `Radians`, `_deg`, `_rad` |
| [`utils/Logger.h`](../../OnePlayLib/core/oneplay/utils/Logger.h) | `LOG_DECLARE_MODULE`, `Log::Info` and the other levels |
| [`utils/AllocationStats.h`](../../OnePlayLib/core/oneplay/utils/AllocationStats.h) | Allocation tags and scopes |
| [`utils/ReentrantList.h`](../../OnePlayLib/core/oneplay/utils/ReentrantList.h) | A list that may change while it is walked |
| [`utils/StringUtil.h`](../../OnePlayLib/core/oneplay/utils/StringUtil.h) | `StringHash` for `string_view` lookups, `formatAppend` |

# Hidden Libraries

A game that includes the engine's headers compiles none of OpenGL's, Bullet's, OpenAL's, Vorbis', SDL's or `windows.h`. Only the engine's own `.cpp` files include them. This page explains why, the techniques that make it possible, and how to keep it that way when you add code.

## Why

- **Faster builds.** Bullet's and `windows.h`'s headers are large. A game that includes `PhysicsController.h` used to compile all of Bullet.
- **No accidental dependencies.** A game that sees GL's constants starts using them, and then cannot move to another renderer. One that cannot see them cannot depend on them.
- **No macro pollution.** `windows.h` defines `min`, `max`, `near`, `far` and hundreds more.

## The rule, and its check

**Public headers include no third-party library header.** The few headers that do are *internal*: only `.cpp` files of the engine include them.

| Internal header | Includes |
| --- | --- |
| [`oneplay/GL.h`](../../OnePlayLib/core/oneplay/GL.h) | OpenGL (through GLEW) or OpenGL ES 3 |
| [`renderer/GlEnums.h`](../../OnePlayLib/core/oneplay/renderer/GlEnums.h) | GL constants, to map the engine's enums |
| [`renderer/GlObjects.h`](../../OnePlayLib/core/oneplay/renderer/GlObjects.h) | Owners of GL objects: `UniqueShader`, `UniqueProgram`, `UniqueBuffer`, `UniqueTexture` |
| [`physics/Bullet.h`](../../OnePlayLib/physics/oneplay/physics/Bullet.h), `physics/detail/` | Bullet |
| [`audio/OpenAL.h`](../../OnePlayLib/audio/oneplay/audio/OpenAL.h) | OpenAL |
| `<platform>/` folders, `utils/DebugNewStackTrace.h`, `utils/HeapUsage.h` | Win32, SDL, Emscripten |

- **`ONEPLAY_INTERNAL_HEADERS_REGEX`** in [`OnePlayLib/CMakeLists.txt`](../../OnePlayLib/CMakeLists.txt) lists them. The umbrella header `oneplay/OnePlay.h` leaves them out.
- **[`tests/unit/PublicHeaders.cpp`](../../tests/unit/PublicHeaders.cpp)** includes every public header, without the precompiled header, and fails to compile if one of them brought in OpenGL, Bullet, OpenAL, Vorbis, SDL or `windows.h`.
- **The libraries link `PRIVATE`** to the engine's static libraries, so a game links them without getting their include paths.
- **Tests that look at internals** link `oneplay-internal`, an interface target that gives them those include paths.

## The techniques

### 1. Plain integers for GL names

GL's object names and enum values are plain integers in the headers, with names that say what they are. [`GlTypes.h`](../../OnePlayLib/core/oneplay/GlTypes.h) declares them:

```cpp
using GlTextureName = std::uint32_t;   // GLuint
using GlProgramName = std::uint32_t;   // GLuint
using GlEnum = std::uint32_t;          // GLenum
```

`GL.h` checks with `static_assert` that they are GL's own types, so they cannot drift.

### 2. The engine's own enums

Public enums hold the engine's own values, not GL constants: `Texture::Filter`, `FrameBuffer::Target`, `Mesh::PrimitiveType`, `RenderState::Blend`. `GlEnums.h` maps each to its GL constant inside the `.cpp` files. A game never writes `GL_FRAMEBUFFER`.

### 3. Forward declarations

A header that only names a library's types by pointer or reference declares them. [`BulletFwd.h`](../../OnePlayLib/physics/oneplay/physics/BulletFwd.h) declares the Bullet classes the physics headers name:

```cpp
class btCollisionObject;
class btRigidBody;
class btTransform;
// ...
```

OpenAL's object names are `std::uint32_t` in the audio headers, as GL's are.

### 4. `Core::InPlacePimpl`: library objects kept inside the owner

Some classes must hold library objects by value. `PhysicsController` holds a Bullet world, its dispatcher, its broadphase and its solver; they point into each other, so they cannot be moved. A classic pimpl (`std::unique_ptr<Impl>`) would hide Bullet but cost a heap allocation, and the old code made six of them.

[`Core::InPlacePimpl<Impl, kSize, kAlign>`](../../OnePlayLib/core/oneplay/core/InPlacePimpl.h) keeps the private part inside the object instead. The header gives it room; the `.cpp`, where `Impl` is defined, checks at compile time that it fits:

```cpp
// PhysicsController.h: no Bullet header.
class PhysicsController final : public Framework::Module {
public:
    PhysicsController() noexcept;
    ~PhysicsController() override;
private:
    struct Impl;   // defined in PhysicsController.cpp
    static constexpr std::size_t _kImplSize = std::size_t{23} * 1024;  // 22256 bytes on 64-bit MSVC
    static constexpr std::size_t _kImplAlign = 16;
    Core::InPlacePimpl<Impl, _kImplSize, _kImplAlign> _impl;
};

// PhysicsController.cpp: includes Bullet.
struct PhysicsController::Impl {
    explicit Impl(PhysicsController* controller) noexcept : collisionCallback(controller) {}

    std::optional<World> world;          // the Bullet world, its dispatcher, broadphase and solver
    CollisionCallback collisionCallback;
    std::unique_ptr<DebugDrawer> debugDrawer;
};

PhysicsController::PhysicsController() noexcept
    : Module(Core::typeId<PhysicsController>())
    , _impl(std::in_place, this) {}       // the arguments go to Impl's constructor

PhysicsController::~PhysicsController() = default;

btDynamicsWorld* PhysicsController::getWorld() noexcept {
    std::optional<World>& world = _impl->world;
    return world.has_value() ? &world->world : nullptr;
}
```

What to know when you use it:

- **Define the owner's constructor and destructor in the `.cpp`**, where `Impl` is complete. That is where the size checks run.
- **A size too small is a compile error**, "Impl does not fit: raise kSize in the owner's header", on whichever compiler and platform it does not fit. Test: [`PimplTooSmall.cpp`](../../tests/compile-fail/PimplTooSmall.cpp).
- **Choose the size from the largest platform**, with some room, and write the measured size in a comment next to it. 64-bit MSVC debug builds are usually the largest.
- **It cannot be copied or moved**, because `Impl` may point into itself. Neither can its owner.
- **`Impl`'s constructor and destructor must be `noexcept`.** A `static_assert` checks it.
- **Access is `_impl->member` or `_impl.get()`.**

`PhysicsController`, `PhysicsCharacter` and `AudioController` use it.

### Which technique to use

| The header needs to… | Use |
| --- | --- |
| Keep a GL object's name | A `Gl...Name` integer from `GlTypes.h` |
| Take or return a GL setting | An engine enum, mapped in `GlEnums.h` |
| Name a library type by pointer or reference | A forward declaration |
| Hold library objects by value, in a class made once or rarely | `InPlacePimpl` |
| Hold library objects whose size is unknown or large and variable | `std::unique_ptr<Impl>`, the classic pimpl (one allocation, at load time) |

## Precompiled headers

Each engine library precompiles `Base.h` and `GL.h` privately, and the physics and audio libraries also precompile `Bullet.h` and `OpenAL.h`. That makes the engine's own build fast, without putting those headers in front of a game. The unit tests precompile `TestSupport.h`, except `PublicHeaders.cpp`, which must not see anything it did not include itself.

## Checklist for a new header

- [ ] Does it include anything from `<GL/...>`, `<GLES3/...>`, `<btBulletDynamicsCommon.h>`, `<AL/...>`, `<vorbis/...>`, `<SDL3/...>` or `<windows.h>`? Move it to the `.cpp`.
- [ ] Does it include one of the internal headers above? It must be internal itself; add it to `ONEPLAY_INTERNAL_HEADERS_REGEX`.
- [ ] Does it hold a library object by value? Use `InPlacePimpl` or a pimpl.
- [ ] Do its enums hold GL constants? Give them the engine's own values and map them in `GlEnums.h`.

# Modernization

What changed as gameplay3d's code became OnePlay's, category by category. Most changes have a "before and after" example. Read it if you know gameplay3d, or want to see what modern C++ replaced in an older code base.

[C++ techniques](cpp-techniques.md) lists the techniques the engine uses today and where to find them, and [Design decisions](design-decisions.md) explains the choices behind them.

## Contents

- [1. Foundational Safety and Readability](#1-foundational-safety-and-readability)
- [2. Modern C++ Idioms](#2-modern-c-idioms)
- [3. Memory and Resource Management](#3-memory-and-resource-management)
- [4. Function Correctness](#4-function-correctness)
- [5. Advanced Modern C++ Features](#5-advanced-modern-c-features)
- [6. Built for Small Devices](#6-built-for-small-devices)
- [7. Data Files in YAML](#7-data-files-in-yaml)
- [Checklist](#checklist)

## 1. Foundational Safety and Readability

### Null Pointer Safety
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
Game* __gameInstance = NULL;
if (ptr == 0) {
    // handle null case
}
```

</td>
<td>

```cpp
Game* g_gameInstance = nullptr;
if (ptr == nullptr) {
    // handle null case
}
```

</td>
</tr>
</table>

**Benefits**: Type-safe null pointers prevent ambiguity between null pointers and integer zeros.

### In-Class Member Initialization
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
class GameEntity {
private:
    int _health;
    float* _position;
    bool _active;
public:
    GameEntity();
};

GameEntity::GameEntity() 
    : _health(100)
    , _position(nullptr)
    , _active(false) {
}
```

</td>
<td>

```cpp
class GameEntity {
private:
    int _health{100};
    float* _position{nullptr};
    bool _active{false};
public:
    GameEntity() = default;
};
```

</td>
</tr>
</table>

**Benefits**: Clearer intent, reduced constructor boilerplate, impossible to forget initialization.

### Explicit Special Member Functions
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
class NonCopyable {
private:
    NonCopyable(const NonCopyable&);
    NonCopyable& operator=(const NonCopyable&);
};
```

</td>
<td>

```cpp
class NonCopyable {
public:
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
    NonCopyable() = default;
    ~NonCopyable() = default;
};
```

</td>
</tr>
</table>

**Benefits**: Explicit intent, better error messages, compiler optimizations.

### Virtual Function Safety
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
class Renderer : public BaseRenderer {
    virtual void render();
    virtual void cleanup();
};
```

</td>
<td>

```cpp
class Renderer final : public BaseRenderer {
    void render() override;
    void cleanup() override;
};
```

</td>
</tr>
</table>

**Benefits**: Compile-time verification of overrides, performance optimizations with `final`.

### Strong Type Safety
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
enum EntityType {
    PLAYER,
    ENEMY,
    ITEM
};

void processEntity(int type) {
    if (type == PLAYER) { /* ... */ }
}
```

</td>
<td>

```cpp
enum class EntityType {
    Player,
    Enemy,
    Item
};

void processEntity(EntityType type) {
    if (type == EntityType::Player) { /* ... */ }
}
```

</td>
</tr>
</table>

**Benefits**: Prevents implicit conversions, eliminates naming conflicts, clearer scope.

### Mistakes That Do Not Compile
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
auto* volume = static_cast<Slider*>(
    form->getControl("volume"));
node->rotateY(90);        // degrees? radians?
camera = Camera::createPerspective(
    45, ratio, 0.1f, 100);  // this one: degrees
game->clear(3, color, 1, 0);
scene->findNodes("wall", nodes, true, false);
properties->getVector3("gravity", &gravity);
```

</td>
<td>

```cpp
Slider* volume =
    form->getControl<Slider>("volume");  // or nullptr
node->rotateY(90_deg);
camera = Camera::createPerspective(
    45_deg, ratio, 0.1f, 100);
game->clear(Game::CLEAR_COLOR_DEPTH, color, 1, 0);
scene->findNodes("wall", nodes, {.exactMatch = false});
gravity = properties->get<Vector3>("gravity")
              .value_or(gravity);
```

</td>
</tr>
</table>

**Benefits**: The call site says what it means, and the mistakes on the left are compile errors on the right. Each has a compile-fail test in `tests/compile-fail`.

- **Scoped enums** everywhere; `using enum` keeps spellings like `Texture::LINEAR`. Sets of flags are `Core::Flags<E>` ([Flags.h](../OnePlayLib/core/oneplay/core/Flags.h)), so an integer is not a flag set. The renderer's enums hold the engine's own values, and [GlEnums.h](../OnePlayLib/core/oneplay/renderer/GlEnums.h) maps them to GL.
- **Angles have a unit** ([Angle.h](../OnePlayLib/core/oneplay/math/Angle.h)): functions take `Radians`, which `Degrees`, `90_deg` and `0.5_rad` convert to; a plain `float` does not.
- **Checked casts without RTTI**: `Container::getControl<T>`, `getCollisionObject<T>` and `Core::checkedCast<T>` return `nullptr` for an object of another type. A control's value and text signals are on the type that sends them, so `button->onValueChanged` does not compile.
- **Typed buffers**: `setVertexData` takes a range of vertices and checks its size; `addPart(type, indices)` takes the index type (`std::uint16_t` and so on) as the index format.
- **Named options** instead of bool pairs: `FindOptions`, `NamespaceSearch`, `Font::TextLayout`, `Orbit` flags.
- **Typed properties**: `Properties::get<T>` returns `std::optional<T>`, for the types it can read.
- **Resources that clean up**: `Game::pause()` returns a `[[nodiscard]]` `PauseToken` that resumes the game when it goes. Constructors of one argument are `explicit`, getters and queries are `[[nodiscard]]`, and arguments that must not be null are references.

### Modern String Handling
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
Node* Scene::addNode(const char* id) {
    if (id == nullptr) return nullptr;
    // ... string operations
}
```

</td>
<td>

```cpp
Node* Scene::addNode(const std::string& id) {
    if (id.empty()) return nullptr;
    // ... string operations
}
```

</td>
</tr>
</table>

**Benefits**: Automatic memory management, no null checks needed, rich string interface.

## 2. Modern C++ Idioms

### Range-Based Loops
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
for (auto it = entities.begin(); 
     it != entities.end(); ++it) {
    it->update();
}

for (size_t i = 0; i < entities.size(); ++i) {
    entities[i].render();
}
```

</td>
<td>

```cpp
for (auto& entity : entities) {
    entity.update();
}

for (const auto& entity : entities) {
    entity.render();
}
```

</td>
</tr>
</table>

**Benefits**: Cleaner syntax, no iterator errors, clear iteration intent.

### Type Deduction
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
std::map<std::string, Entity*>::const_iterator it = 
    entityMap.find("player");

std::vector<std::shared_ptr<Component>> components = 
    entity.getComponents();
```
</td>
<td>

```cpp
auto it = entityMap.find("player");

auto components = entity.getComponents();
```
</td>
</tr>
</table>

**Benefits**: Reduced verbosity, easier refactoring, maintains type safety.

### Standard Library Algorithms
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
float cpX = center.x;
const Vector3& boxMin = box.min;
const Vector3& boxMax = box.max;

if (center.x < boxMin.x) {
    cpX = boxMin.x;
} else if (center.x > boxMax.x) {
    cpX = boxMax.x;
}
```

</td>
<td>

```cpp
float cpX = std::clamp(center.x, box.min.x, box.max.x);
```
</td>
</tr>
</table>

**Benefits**: Compiler optimizations, less error-prone, clearer intent.

### Modern Function Signatures
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
void Matrix::createOrthographic(
    float width, float height, 
    float zNear, float zFar, 
    Matrix* dst) {
    // modify dst
}
```

</td>
<td>

```cpp
Matrix Matrix::createOrthographic(
    float width, float height, 
    float zNear, float zFar) {
    // return result
}
```

</td>
</tr>
</table>

**Benefits**: Clear ownership, return value optimization, functional style.

### Array Views with std::span
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
// Writes 8 corners to dst. Nothing checks
// that dst has room for them.
void BoundingBox::getCorners(Vector3* dst) const;

VertexFormat format(elements, 3);
```

</td>
<td>

```cpp
// The size is part of the type: an array
// of fewer than 8 Vector3s does not compile.
void BoundingBox::getCorners(
    std::span<Math::Vector3, 8> dst) const noexcept;

VertexFormat format(elements); // size from the array
```

</td>
</tr>
</table>

**Benefits**: The size travels with the data, so callers no longer pass hand-written counts. Fixed-size spans are checked at compile time, and dynamic spans can be checked with an assertion.

## 3. Memory and Resource Management

### Smart Pointers
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
class Game {
    AnimationController* _animController;
public:
    Game() : _animController(nullptr) {}
    ~Game() { 
        SAFE_DELETE(_animController); 
    }
    
    void initialize() {
        _animController = new AnimationController();
    }
};
```

</td>
<td>

```cpp
class Game {
    std::unique_ptr<AnimationController> _animController;
public:
    Game() = default;
    ~Game() = default; // Automatic cleanup
    
    void initialize() {
        _animController = 
            std::make_unique<AnimationController>();
    }
};
```

</td>
</tr>
</table>

**Benefits**: Automatic memory management, exception safety, clear ownership semantics.

### Shared Ownership Instead of Reference Counting
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
Mesh* mesh = Mesh::createQuad(-1, -1, 2, 2);
Model* model = Model::create(mesh);
SAFE_RELEASE(mesh);   // model keeps a reference

node->setDrawable(model);
SAFE_RELEASE(model);  // node keeps a reference
```

</td>
<td>

```cpp
auto mesh = Mesh::createQuad(-1, -1, 2, 2);
ModelPtr model = Model::create(mesh);

node->setDrawable(model);  // node shares ownership
```

</td>
</tr>
</table>

**Benefits**: No `addRef()` or `release()` calls to get wrong. A missing release can no longer leak an object, and an extra one can no longer free an object that is still in use.

**Objects are made by factories.** Classes such as `Node`, `Light` and `Texture` have a `create()` function that returns a smart pointer. Their public constructors take a `Core::FactoryKey<T>` ([Factory.h](../OnePlayLib/core/oneplay/core/Factory.h)), and only the class itself, or the one class that makes its objects (`FactoryKey<Skin, Theme>`), can make that key. So `std::make_shared` can call the constructor, which puts the object and its reference counts in one allocation, while your code cannot:

```cpp
auto light = Light::createPoint(Vector3::one(), 10.0f);                  // compiles
auto other = std::make_shared<Light>(FactoryKey<Light>{}, Vector3::one()); // does not: the key is private
```

Every object therefore has an owner from the start, `weak_from_this()` always works, and no engine code calls `new` or `delete`.

### Who Owns What

| Relationship | Use | Examples |
|---|---|---|
| Sole owner | `std::unique_ptr`, or a member by value | a model's `MeshSkin`, a theme's styles, the physics world, `SpriteBatch::create()` |
| Shared assets and trees | `std::shared_ptr`, made by the class's factory | `Texture`, `Material`, `Node`, `Control`, `Theme`, `AudioBuffer` |
| Never null, not owned | a reference, `T&` | `NodeCloneContext&`, `setCollisionObject(Node&, …)` |
| Maybe null, lives as long as its owner | a raw pointer, which the owner clears | a node's parent, a drawable's node, `Node::getScene()` |
| Maybe gone: independent lifetime | `std::weak_ptr` | the focused and active controls, the asset caches |
| Pooled objects the engine may destroy | a `Core::Handle<T>` with a generation | `PhysicsConstraintHandle<PhysicsHingeConstraint>` |
| Listeners | a `Core::ScopedConnection` | `node->onChanged.connect<&MyGame::moved>(*this)` |

Physics constraints show the handle: the controller owns them, and a constraint goes when either of its rigid bodies does. A handle to it then finds nothing, instead of a freed object:

```cpp
PhysicsController* physics = getModule<PhysicsController>();
auto hinge = physics->createHingeConstraint(doorBody, Quaternion(), Vector3(), frameBody, Quaternion(), Vector3());
if (PhysicsHingeConstraint* constraint = physics->getConstraint(hinge))
    constraint->setLimits(0_deg, 90_deg);
// ... after the door node is removed:
assert(physics->getConstraint(hinge) == nullptr);
```

The asset caches hold their assets weakly, so an asset goes with its last user. `Game::purgeUnused()` also drops their empty entries; call it after unloading a scene or a level.

In game code:
- Hold a `NodePtr` or `ControlPtr` for what you own.
- Hold a `NodeWeakPtr` or `ControlWeakPtr` (from `weak_from_this()`) for what gameplay or the engine may remove, such as enemies or dynamic UI, and `lock()` it when you use it.
- Use a raw `Node*` within a frame, or for nodes of a scene you own.

## 4. Function Correctness

### Compile-Time Constants
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
#define MAX_ENTITIES 1024
#define PI 3.14159f

// In global scope
static const int BUFFER_SIZE = 512;
```

</td>
<td>

```cpp
// Header, namespace scope
inline constexpr int kMaxEntities = 1024;
inline constexpr float kPi = 3.14159f;

// .cpp file scope
static constexpr int kBufferSize = 512;
```

</td>
</tr>
</table>

Constants use a `k` prefix followed by mixed case (`kPi`, `Control::kAnimateOpacity`). Private and protected class constants add a leading underscore (`_kDirtyBounds`). Enumerators keep their upper-case names.

**Benefits**: Type safety, proper scoping, debugger support, compile-time evaluation.

### Function Qualifiers
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
class Game {
public:
    static Game* getInstance();
    bool isVsync();
    Vector3 getPosition();
};
```

</td>
<td>

```cpp
class Game {
public:
    [[nodiscard]] static Game* getInstance() noexcept;
    [[nodiscard]] bool isVsync() const noexcept;
    [[nodiscard]] const Vector3& getPosition() const noexcept;
};
```

</td>
</tr>
</table>

**Benefits**: Compiler optimizations, const correctness, clear API contracts.

The engine does not use exceptions to report errors:

- **Every function is `noexcept`** except destructors (already implicitly `noexcept`) and defaulted or deleted members.
- **Allocation failure ends the program.** So does any standard library call that would throw. The engine builds without exceptions (see [No Exceptions](#no-exceptions)), so there is nothing to catch them.
- **Overrides must match.** A virtual function that is `noexcept` in the engine must be `noexcept` in your override too, or the compiler rejects it.
- **Results marked `[[nodiscard]]` must be used.** Discarding one is a compile error (MSVC C4834, promoted to an error in `CMakeLists.txt`). When ignoring the result is intended, write `std::ignore = matrix.invert();`.

## 5. Advanced Modern C++ Features

### Template Constraints with Concepts
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
template <class T>
void MeshBatch::add(
    const T* vertices,
    unsigned int vertexCount,
    const unsigned short* indices = NULL,
    unsigned int indexCount = 0);
```

</td>
<td>

```cpp
template <std::ranges::contiguous_range Vertices>
    requires std::ranges::sized_range<Vertices>
          && Core::VertexLike<
                 std::ranges::range_value_t<Vertices>>
void MeshBatch::add(
    const Vertices& vertices,
    std::span<const unsigned short> indices = {}) noexcept;
```

</td>
</tr>
</table>

**Benefits**: A wrong argument fails at the call site with "constraint not satisfied", not deep inside the template. `add` now takes any contiguous array of plain vertex structs, such as a `std::vector` or a `std::array`, and knows its size.

The shared concepts, such as `VertexLike` and `TriviallyReadable`, are in [Concepts.h](../OnePlayLib/core/oneplay/core/Concepts.h). For a longer guide to templates, from function templates to C++20 concepts, read [No Fear Templates](NoFearTemplates.md).

### Ranges and Views
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
int maxFocusIndex = 0;
for (size_t i = 0; i < _controls.size(); ++i) {
    if (_controls[i]->_focusIndex > maxFocusIndex) {
        maxFocusIndex = _controls[i]->_focusIndex;
    }
}
```

</td>
<td>

```cpp
int maxFocusIndex = 0;
if (!_controls.empty()) {
    maxFocusIndex = std::ranges::max(
        _controls | std::views::transform(
            [](const Control* c) {
                return c->getFocusIndex();
            }));
}
```

</td>
</tr>
</table>

### Standard Library Power
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
for (unsigned int i = 0; i < data->vertexCount; i++) {
    indexData[i] = i;
}

// Check if any contact exists
for (size_t i = 0; i < MAX_CONTACTS; ++i) {
    if (_contactIndices[i]) return true;
}
return false;
```
</td>
<td>

```cpp
std::ranges::copy(
    std::views::iota(0u, data->vertexCount), 
    indexData);

// Check if any contact exists
return std::ranges::any_of(_contactIndices, 
    [](bool contact) { return contact; });
```
</td>
</tr>
</table>

### Optional Values
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
Entity* findEntity(const std::string& name) {
    // ... search logic
    return nullptr; // if not found
}

// Usage
Entity* entity = findEntity("player");
if (entity != nullptr) {
    entity->update();
}
```

</td>
<td>

```cpp
std::optional<Entity> findEntity(const std::string& name) {
    // ... search logic
    return std::nullopt; // if not found
}

// Usage
if (auto entity = findEntity("player")) {
    entity->update();
}
```

</td>
</tr>
</table>

### Type-Safe Variants
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
union PropertyValue {
    int intValue;
    float floatValue;
    char* stringValue;
};

struct Property {
    PropertyType type;
    PropertyValue value;
};
```

</td>
<td>

```cpp
using PropertyValue = std::variant<
    int, 
    float, 
    std::string
>;

struct Property {
    PropertyValue value;
};

// Usage with visitor pattern
std::visit([](const auto& val) {
    std::cout << val << '\n';
}, property.value);
```

</td>
</tr>
</table>

## 6. Built for Small Devices

OnePlay's main target is devices with few resources, where the download size, the heap and the frame time all matter.

### Logging with std::format
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
GP_WARN("Failed to open file '%s'.", path.c_str());

GP_ERROR("Invalid wrap mode %d.", mode);
```

</td>
<td>

```cpp
namespace { LOG_DECLARE_MODULE(Texture); }

Log::Warning("Failed to open file '{}'.", path);

Log::Error("Invalid wrap mode {}.",
           static_cast<int>(mode));
```

</td>
</tr>
</table>

The warning prints `[WARN] Texture: Failed to open file 'wood.png'. (Texture.cpp:412)`.

- **Five levels.** `Log::Debug`, `Info`, `Warning`, `Error` and `Fatal`. `Fatal` does what `GP_ERROR` did: it logs, stops in an attached debugger and ends the program. The engine itself never calls it (see [Errors as Results](#errors-as-results)); it is there for a game that cannot run without something.
- **Checked format strings.** The compiler checks each `std::format` string against its arguments, on MSVC, GCC and Clang. The printf strings before it were not checked, and two of them were wrong.
- **No heap allocation.** A message is formatted in a 1 KB buffer on the stack. A longer message is cut and ends in `...`.
- **Where it came from.** `Warning`, `Error` and `Fatal` add the file and line of the call, from `std::source_location`.
- **Levels left out at compile time.** `ONEPLAY_LOG_MIN_LEVEL` sets the lowest level that is compiled in, and release builds leave out `Debug`. A log call still evaluates its arguments, so check `Log::isEnabled<Log::Level::Debug>()` before building a costly one.
- **Your own output.** `Logger::set(level, function)` sends one level to a C function, and `Logger::setEnabled` turns a level off.

The logger is in [Logger.h](../OnePlayLib/core/oneplay/utils/Logger.h).

### No Run-Time Type Information
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
Model* model =
    dynamic_cast<Model*>(node->getDrawable());
if (model) {
    // ...
}
```

</td>
<td>

```cpp
if (auto* model = node->getDrawableAs<Model>()) {
    // ...
}

// For any Drawable*:
auto* sprite = drawableCast<Sprite>(drawable);
```

</td>
</tr>
</table>

**Benefits**: The engine builds with `-fno-rtti` (`/GR-` on MSVC), so the code is smaller. A type check costs one virtual call to `getType()`, then a `static_cast`.

- **Drawables** are checked with `drawableCast<T>()` and `Node::getDrawableAs<T>()`, and joints with `jointCast()`.
- **Modules and node components** are found by `Core::typeId<T>()`: the address of one variable per type. See [TypeId.h](../OnePlayLib/core/oneplay/core/TypeId.h).

### No Exceptions
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
try {
    _parameters.push_back(
        param->shared_from_this());
} catch (const std::bad_weak_ptr&) {
    // not owned by a shared_ptr
}
```

</td>
<td>

```cpp
if (auto shared = param->weak_from_this().lock()) {
    _parameters.push_back(shared);
}
```

</td>
</tr>
</table>

**Benefits**: The engine builds with `-fno-exceptions` (`/EHs-c-` and `_HAS_EXCEPTIONS=0` on MSVC). The code has no unwinding tables, and the WebAssembly runs in browsers without native WebAssembly exceptions.

- **Parsing** uses `std::from_chars`, or `std::strtod` with an error check, instead of catching what `std::stod` throws.
- **File checks** use the `std::error_code` overloads of `std::filesystem`.
- **A call that would still throw** ends the program, as an uncaught exception did before.

### Errors as Results
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
TexturePtr texture = Texture::create(path);
// A missing file ended the program inside
// create (GP_ERROR). A corrupt one could crash
// it later.
auto sampler = Texture::Sampler::create(texture);
```

</td>
<td>

```cpp
Result<TexturePtr> texture = Texture::create(path);
if (!texture) {
    // Logged already; texture.error() says why:
    // FileNotFound, InvalidData, ...
    return;
}
auto sampler = Texture::Sampler::create(*texture);
```

</td>
</tr>
</table>

**Benefits**: A typo in a scene file, a missing sound or a corrupt texture no longer ends the program, which matters most in a web page or on a device without a keyboard. The caller decides what a failure means: a game can run without its music, and not without its scene.

- **One type.** Functions that load a file return `Core::Result<T>`: a value, or a `Core::ErrorCode` such as `FileNotFound`, `InvalidData` or `GpuError`. The details are logged where the failure happens. Every such function is `[[nodiscard]]`, and a `Result<TexturePtr>` does not convert to a `TexturePtr`, so an unchecked result does not compile.
- **Ready for C++23.** `Result` is `std::expected`'s subset with the same names: `has_value()`, `*`, `->`, `error()`, `value_or()`, `and_then()`, `transform()`, `or_else()`. [Result.h](../OnePlayLib/core/oneplay/core/Result.h) is the only place that says what it is; the `ONEPLAY_STD_EXPECTED` option (the `linux-gcc14-cxx23` preset) builds everything on `std::expected` to prove the switch is that one alias. There is no `value()`, which throws.
- **Corrupt files are refused, not trusted.** Loaders check the sizes and counts they read against what the file holds before they allocate or index anything, and tests build corrupt bundles, images, sounds and fonts byte by byte to prove it.
- **Cleanup by construction.** Objects being built are held by owners that free them on every early return: `UniqueShader` and friends ([GlObjects.h](../OnePlayLib/core/oneplay/renderer/GlObjects.h)) for GL objects, `unique_ptr` for the rest.
- **No sound device, no problem.** Without one, the game runs silent: loading a sound returns `AudioError`.
- The samples take what they cannot run without through `required()` in `samples/common/OnePlayAll.h`, which ends the program with the error. That is the game's decision to make, not the engine's.

### Signals Instead of Listeners
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
class Menu : public Control::Listener {
    void controlEvent(Control* control,
                      EventType evt) override;
};

button->addListener(this, Control::Listener::CLICK);
// ... and removeListener(this) before Menu dies,
// or the button calls a dangling pointer.
```

</td>
<td>

```cpp
class Menu {
    void play(Control* button) noexcept;
    Core::ScopedConnection _playClicked;
};

_playClicked =
    button->onClick.connect<&Menu::play>(*this);
// Ends when Menu or the button is destroyed.
```

</td>
</tr>
</table>

**Benefits**: A subscriber cannot outlive its subscription, a wrong function signature does not compile, and connecting never allocates.

- **`Core::Signal<Owner, Args...>`** ([Signal.h](../OnePlayLib/core/oneplay/core/Signal.h)) is a list of functions to call when something happens. Only `Owner` may emit it; anyone may connect a member function (`connect<&Menu::play>(*this)`) or a lambda without captures that takes the object (`connect(*this, [](Menu& menu, Control* button) noexcept { ... })`).
- **`Core::ScopedConnection`** is what connecting returns. It is `[[nodiscard]]`, move-only, and ends the connection when it is destroyed, so keep it as a member of the object it calls. If the emitter goes first, `connected()` becomes false.
- **Reentrant.** A callback may connect, disconnect itself or others, emit again, or destroy the emitter. A connection made during an emission is first called by the next one.
- **Heapless.** Each connection holds its own links (an intrusive list), so a signal is four words and a connection seven, and neither allocates.
- **Where they are:** controls (`onClick`, `onPress`, `onRelease`, `onValueChanged`, `onTextChanged`, `onActivated`, `onFocusGained`, `onFocusLost`), animation clips (`onBegin`, `onEnd`, and `connectAt` for a time during playback), transforms and cameras (`onChanged`), the physics world (`onStatusChanged`, and `onCollision` on each collision object), and timers (`Game::schedule`, which returns the connection; destroying it cancels the timer).

### No Heap Allocation in a Running Frame
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
std::ostringstream statusStream;
statusStream << "Player: " << player
             << " - " << gamepad->getName();
```

</td>
<td>

```cpp
// _status is a member: it keeps its capacity.
_status.clear();
Utils::formatAppend(_status, "Player: {} - {}",
                    player, gamepad->getName());
```

</td>
</tr>
</table>

**Benefits**: Allocating in every frame fragments the heap on small devices. No sample of the tour allocates in its running frames, on Linux or on Windows.

- **Text** is drawn and measured from a `std::string_view`, with buffers the font keeps between frames.
- **Lookups by name** take `std::string_view` and compare without copying: `findNode`, `getClip`, `getUniform`, `getControl`, the property getters and more. String-keyed maps hash with `Utils::StringHash`, so a view finds without a copy.
- **Signals** keep their connections in the connections themselves (see [Signals Instead of Listeners](#signals-instead-of-listeners)), so connecting and disconnecting never allocate.
- **AI messages** are values with their parameters inline, and animation clips reuse the list nodes of the clips that finished.

**The frames are checked.** Debug builds (`ONEPLAY_ALLOCATION_STATS`) count every `operator new` by the part of the engine that makes it (`Utils::AllocationTag`: Loading, Physics, UI, ...). After its first 30 frames, each frame of the running game is a `Utils::NoAllocationScope`, and an allocation in one logs a warning with the call stack that made it:

```cpp
setFrameAllocationPolicy(Utils::AllocationPolicy::Break);  // or Warn (the default), or Ignore

void MyGame::loadLevel() {
    const Utils::AllowAllocationScope loading;  // loading in a frame is expected
    _level = Scene::load("res/level2.scene.yaml").value_or(nullptr);
    restartAllocationWarmup();                  // the level's first frames make GPU objects
}
```

The loaders (`Scene::load`, `Texture::create`, `Font::create`, ...) already allow their allocations and tag them Loading. Release builds count nothing, and the scopes compile to nothing. With `ONEPLAY_TRACY`, [Tracy](https://github.com/wolfpld/tracy) shows each frame, its stages and every allocation.

The tour fails, with exit code 1, when a sample allocates in its running frames; `ONEPLAY_TOUR_TEST` runs it from ctest. See [Finding per-frame allocations](building.md#testing-every-sample-without-clicking).

### A Game Loop That Never Blocks

A browser calls the game once per frame, and the WebAssembly build has one thread. So the shared code never sleeps and never waits for a thread.

- **Splash screens** stay up for their minimum time because `Game::frame()` keeps drawing them, not because the game sleeps.
- **Streamed audio** is refilled in `AudioController::lateUpdate()`, on the game's thread. The streaming thread, its mutex and its condition variable are gone.

### Drawing from Buffer Objects

OpenGL ES 3 and WebGL 2 cannot draw from vertex arrays in client memory, so the engine no longer does.

- **Every draw** goes through a vertex array object (VAO) over a buffer object. `MeshBatch`, which draws sprites, text, forms, particles and tile sets, owns its vertex and index buffers.
- **The same renderer** runs on desktop OpenGL, OpenGL ES 3 and WebGL 2. The `ONEPLAY_GLES` option chooses OpenGL ES, and the 21 browser samples look the same with both.

### Headers That Hide Their Libraries
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (Modern C++)</th>
</tr>
<tr>
<td>

```cpp
// PhysicsController.h
#include "Bullet.h"  // all of Bullet

std::unique_ptr<btCollisionDispatcher> _dispatcher;
std::unique_ptr<btDynamicsWorld> _world;
// ... four more, each its own allocation
```

</td>
<td>

```cpp
// PhysicsController.h
#include <oneplay/physics/BulletFwd.h>

struct Impl;  // defined in PhysicsController.cpp
Core::InPlacePimpl<Impl, 23 * 1024, 16> _impl;
```

</td>
</tr>
</table>

**Benefits**: A game that includes the engine's headers compiles none of OpenGL's, Bullet's, OpenAL's or Vorbis', so it builds faster and cannot come to depend on them. The physics world and its parts live inside the controller rather than in six heap allocations.

- **`Core::InPlacePimpl`** ([InPlacePimpl.h](../OnePlayLib/core/oneplay/core/InPlacePimpl.h)) keeps a class's private part inside the object. The header gives it room, and the `.cpp`, where the private part is defined, checks at compile time that it fits. `PhysicsController`, `PhysicsCharacter` and `AudioController` use it.
- **OpenGL's names** are plain integers in the headers (`GlTypes.h`: `GlTextureName`, `GlEnum`, ...), and engine enums replace GL constants, such as `FrameBuffer::Target` for `GL_FRAMEBUFFER`. `GL.h` checks that the integers are OpenGL's types.
- **Bullet's classes** are declared, not defined, in the physics headers (`BulletFwd.h`), and OpenAL's names are `std::uint32_t`.
- **`GL.h`, `GlEnums.h`, `Bullet.h` and `OpenAL.h`** are internal: only the engine's `.cpp` files include them, and the umbrella header `oneplay/OnePlay.h` leaves them out. `tests/unit/PublicHeaders.cpp` fails to compile if a public header brings in one of these libraries, SDL or `windows.h`.

## 7. Data Files in YAML
<table>
<tr>
<th>Before (Legacy)</th>
<th>After (YAML)</th>
</tr>
<tr>
<td>

```
form menu
{
    width = 120
    alignment = ALIGN_TOP_RIGHT
    style = Empty

    button menuButton
    {
        position = 10, 10
        width = 100
        text = Menu
    }
}
```

</td>
<td>

```yaml
form:
  id: menu
  width: 120
  alignment: ALIGN_TOP_RIGHT
  style: Empty
  button: {id: menuButton, position: [10, 10], width: 100, text: Menu}
```

</td>
</tr>
</table>

**Benefits**: YAML is a common format that editors highlight and check, and the files are shorter.

- **Every loader works as before.** `Properties::create` reads a file whose name ends in `.yaml` into the same `Properties` tree as the old format. Game settings are in `game.config.yaml`, and data files are named like `sample.scene.yaml` and `sample.material.yaml`.
- **The engine has its own reader**, with no third-party library. It reads the part of YAML that the data files use. Anything else, such as anchors or block scalars, is an error with its line number. See [YamlReader.h](../OnePlayLib/core/oneplay/utils/YamlReader.h).
- **Converting older files.** `python tools/convert_to_yaml.py FILE...` writes `FILE.yaml` next to each file, and `--all` converts every data file in `samples/` and `OnePlayLib/res/`. `--rename-references` also updates the references to the converted files.
- **Checking a conversion.** `properties-check FILE.yaml` loads the YAML file and the old file beside it, and checks that both give the same tree. Run it before you delete the old file.

## Checklist

- [x] Replace NULL with nullptr
- [x] Implement in-class member initialization
- [x] Use = default and = delete for special members
- [x] Add override and final specifiers
- [x] Convert to enum class
- [x] Replace C-strings with std::string
- [x] Implement smart pointers (unique_ptr/shared_ptr)
- [x] Use range-based for loops
- [x] Apply auto type deduction
- [x] Leverage std algorithms
- [x] Use constexpr for compile-time constants
- [x] Add const and noexcept qualifiers
- [x] Implement concepts for template constraints
- [x] Utilize std::span for array views
- [x] Apply std::optional for nullable returns
- [x] Use std::variant for type-safe unions
- [x] Add a logging system (`Log::` functions with `std::format`)
- [x] Make discarding a `[[nodiscard]]` result a compile error
- [x] Build without exceptions and without RTTI
- [x] Return errors as `Core::Result` (C++23 `std::expected` ready) instead of ending the program
- [x] Replace listener interfaces with heapless signals and scoped connections (the AI module still has two)
- [x] Make the public API typed: angle units, flag sets, checked casts, typed buffers and properties
- [x] Give every object a clear owner: passkey factories, no `new` or `delete`, weak observers, handles
- [x] Build with GCC and Clang with zero warnings
- [x] Split the engine into modules, most of them optional
- [x] Run on Linux (SDL3) and in the browser (Emscripten and WebGL 2)
- [x] Render with OpenGL ES 3, the WebGL 2 feature set
- [x] Stop allocating heap memory in a running frame, and check it: allocation statistics, no-allocation scopes, Tracy
- [x] Keep OpenGL, Bullet, OpenAL and Vorbis out of the public headers, with heapless in-place pimpls
- [x] Read data files as YAML
- [x] Document every public function with Doxygen comments
- [x] Remove Lua scripting, which could not call the engine
- [ ] Add comprehensive testing
- [ ] Compress textures (ETC2) and make asset packs smaller for the browser
- [ ] Consider ECS architecture

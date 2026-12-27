# Ownership and Factories

Every object in the engine has one clear owner, and the type of each pointer says what the relationship is. No engine code calls `new` or `delete`.

## Before and after

gameplay3d counted references by hand, and every `create` had to be paired with a `release`:

```cpp
Mesh* mesh = Mesh::createQuad(-1, -1, 2, 2);
Model* model = Model::create(mesh);
SAFE_RELEASE(mesh);   // the model keeps a reference
node->setDrawable(model);
SAFE_RELEASE(model);  // the node keeps a reference
```

A missing release leaked, and an extra one freed an object still in use. Now:

```cpp
auto mesh = Mesh::createQuad(-1, -1, 2, 2);
ModelPtr model = Model::create(mesh);
node->setDrawable(model);  // the node shares ownership
```

## Who owns what

| Relationship | Use | Examples |
| --- | --- | --- |
| Sole owner | `std::unique_ptr`, or a member by value | A model's `MeshSkin`, a theme's styles, the game's modules, `Properties::create` |
| Shared assets and trees | `std::shared_ptr`, made by the class's factory | `Texture`, `Material`, `Node`, `Control`, `Theme`, `AudioBuffer` |
| Never null, not owned | A reference, `T&` | `NodeCloneContext&`, `getCollisionObject(const Node&)` |
| Maybe null, lives as long as its owner | A raw pointer, which the owner clears | A node's parent, a drawable's node, `Node::getScene()` |
| Maybe gone: an independent lifetime | `std::weak_ptr` | The focused and active controls, the asset caches |
| Pooled objects the engine may destroy | `Core::Handle<T>`, with a generation | `PhysicsConstraintHandle<PhysicsHingeConstraint>` |
| Listeners | `Core::ScopedConnection` | `node->onChanged.connect<&MyGame::moved>(*this)` ([Signals](signals.md)) |

Most classes give their pointer types a name next to the class: `NodePtr`, `NodeWeakPtr`, `ModelPtr`, `TexturePtr`, `ControlPtr`, `ControlWeakPtr`, `ScenePtr`.

### In game code

- **Hold a `NodePtr` or `ControlPtr`** for what you own: your scene, your HUD form, your player node.
- **Hold a `NodeWeakPtr` or `ControlWeakPtr`** for what gameplay or the engine may remove, such as enemies or dynamic UI. `lock()` it when you use it:

  ```cpp
  if (NodePtr target = _target.lock())
      aimAt(*target);
  ```

- **Use a raw `Node*`** within a frame, or for nodes of a scene you own and keep.

## Factories and `FactoryKey`

Classes such as `Node`, `Light`, `Texture` and `Control` are made only by their factories, which return a smart pointer. Their constructors are public, so `std::make_shared` can call them, but each takes a [`Core::FactoryKey<T>`](../../OnePlayLib/core/oneplay/core/Factory.h) first, and only `T` can make that key:

```cpp
class Light {
public:
    Light(Core::FactoryKey<Light>, const Vector3& color) noexcept;   // public, but needs the key

    static LightPtr createPoint(const Vector3& color, float range) noexcept {
        auto light = std::make_shared<Light>(Core::FactoryKey<Light>{}, color);
        light->_range = range;
        return light;
    }
};

auto light = Light::createPoint(Vector3::one(), 10.0f);                        // compiles
auto other = std::make_shared<Light>(Core::FactoryKey<Light>{}, Vector3::one()); // does not: the key's constructor is private
```

This is the *passkey* idiom. It gives three things:

- **Every object has an owner from the moment it exists.** Nobody can make a `Node` on the stack, or with `new`, and lose track of it.
- **One allocation.** `make_shared` puts the object and its reference counts together.
- **`weak_from_this()` always works**, because every object that derives from `enable_shared_from_this` was made by `make_shared`.

### The three forms

1. **A factory with its own logic**, as `Light` above: write the static `create` functions yourself.
2. **`CreatableWithKey<T>`**, when `create` only forwards its arguments. It also adds `enable_shared_from_this<T>`:

   ```cpp
   class AIAgent : public Core::CreatableWithKey<AIAgent>, ... {
   public:
       explicit AIAgent(Key) noexcept;
   };
   auto agent = AIAgent::create();
   ```

3. **`StandaloneCreatableWithKey<T>`**: the same without `enable_shared_from_this`. `Curve` and `AIState` use it.

### When another class makes the objects

The key can name a second class, the *maker*, which may also make it. `FactoryKey<AnimationChannel, Animation>` can be made by `AnimationChannel` and by `Animation` only; `FactoryKey<PhysicsCollisionShape, PhysicsController>` by the shape and the controller.

### Derived classes

A class that derives from a factory-made class, and is itself factory-made, takes its own key and calls a protected, keyless constructor of its base. `Joint` derives from `Node` this way:

```cpp
class Node {
public:
    Node(Core::FactoryKey<Node>, const std::string& id) noexcept : Node(id) {}
protected:
    explicit Node(const std::string& id) noexcept;   // for derived classes
};
```

### A misuse test

[`tests/compile-fail/CreateWithoutFactory.cpp`](../../tests/compile-fail/CreateWithoutFactory.cpp) proves that making an object without its factory does not compile.

## Getting a `shared_ptr` from `this`

`shared_from_this()` throws `std::bad_weak_ptr` when the object is not owned by a `shared_ptr`. Without exceptions, that ends the program. Use `weak_from_this()` and check:

```cpp
if (auto self = weak_from_this().lock())
    _parameters.push_back(self);
```

## Trees

Nodes and controls are trees, and a tree must not hold reference cycles:

- **A parent owns its children** with `shared_ptr`.
- **A child points to its parent with a raw pointer.** The parent clears it when the child is removed, and before the parent goes.
- **A drawable points to its node with a raw pointer**, set by the node.
- **A component points to its node** the same way, through `NodeComponent::attachedTo(Node*)`, which is called with `nullptr` when it is removed.

A component or a drawable must never hold a `NodePtr` to its own node: that is a cycle, and both would leak.

## Handles for objects the engine may destroy

Some objects are owned by a pool and destroyed by the engine when something else happens. A physics constraint, for example, goes when either of its rigid bodies does. A raw pointer to it would dangle. A `shared_ptr` would keep a constraint alive that the physics world no longer has.

[`Core::Handle<Tag>`](../../OnePlayLib/core/oneplay/core/Handle.h) solves this. It is 32 bits: a 20-bit slot index and a 12-bit generation. The owner changes a slot's generation when its object goes, so a handle made before then finds nothing:

```cpp
PhysicsController* physics = getModule<PhysicsController>();
auto hinge = physics->createHingeConstraint(doorBody, Quaternion(), Vector3(), frameBody, Quaternion(), Vector3());
if (PhysicsHingeConstraint* constraint = physics->getConstraint(hinge))
    constraint->setLimits(0_deg, 90_deg);

// ... after the door node is removed:
assert(physics->getConstraint(hinge) == nullptr);
```

- **The tag makes each handle a different type.** A `PhysicsConstraintHandle<PhysicsHingeConstraint>` cannot be passed where a handle to a spring is expected.
- **Look the object up every time** you use it. Do not keep the pointer `getConstraint` returns past the current frame.
- **`valid()`** says only that the handle names a slot, not that its object is still there. Ask the owner.

## Asset caches

Textures, effects, fonts, themes, sounds and frame buffers are cached by name, so loading the same file twice gives the same object. The caches hold **weak** pointers: an asset goes when its last user lets go of it, not when the program ends.

The cache's entry, and the memory `make_shared` gave the asset and its counts, stay until the cache is walked again. Call **`Game::purgeUnused()`** after unloading a scene or a level. It walks the core's caches, then calls `Module::purgeUnused()` on every module so each can clear its own.

## Checklist

- [ ] Did you make the object with its factory, and keep the smart pointer it returned?
- [ ] Does each pointer member's type match the relationship in the table above?
- [ ] Does any child, drawable or component hold a strong pointer to its own parent or node?
- [ ] Do you keep a raw pointer to something gameplay may remove across frames? Use a weak pointer or a handle.
- [ ] Did you write `new` or `delete`? Use `make_unique`, `make_shared` or a factory.

# Engine Modules

Every optional module is a CMake option (`ONEPLAY_<MODULE>`, on by default) and its own static library. This page lists what each one adds and which [extension points](architecture.md#how-modules-plug-into-the-core) it fills in. To turn modules off, see [Choosing engine modules](building.md#choosing-engine-modules).

## At a glance

| Module | Option | `Framework::Module` | Node component | Drawables | Scene file parts | Third-party |
| --- | --- | --- | --- | --- | --- | --- |
| `animations` | `ONEPLAY_ANIMATION` | `AnimationController` | – | – | `animations` (core reads it, the module makes them) | – |
| `physics` | `ONEPLAY_PHYSICS` | `PhysicsController` | `PhysicsCollisionObject` | – | `collisionObject`, `physics` section | Bullet |
| `ai` | `ONEPLAY_AI` | `AIController` | `AIAgent` | – | – | – |
| `gamepads` | `ONEPLAY_GAMEPAD` | `GamepadController` | – | – | – | XInput (Windows) |
| `ui` | `ONEPLAY_UI` | `UIController` | – | `Form`, `Text` | `text` | – |
| `audio` | `ONEPLAY_AUDIO` | `AudioController` | `AudioSource` | – | `audio` | OpenAL, Ogg Vorbis |
| `particles` | `ONEPLAY_PARTICLES` | – | – | `ParticleEmitter` | `particle` | – |
| `sprites` | `ONEPLAY_SPRITES` | – | – | `Sprite`, `TileSet` | `sprite`, `tileset` | – |
| `terrains` | `ONEPLAY_TERRAIN` | – | – | `Terrain` | `terrain` | – |

The rows are in `ONEPLAY_MODULE_ORDER`, which is the order the modules update each frame.

**What every build has without any of them:** scenes and nodes, models, materials, lights and cameras, the renderer, keyboard, mouse, touch and gamepad *input state*, picking, and loading `.scene.yaml`, `.material.yaml` and `.gpb` files. The `viewer` sample builds that way.

**Finding a module from game code:**

```cpp
if (auto* physics = getModule<Physics::PhysicsController>())   // nullptr in a build without physics
    physics->setGravity(Vector3(0, -20, 0));
```

## animations

Keyframe animation of anything that is an `AnimationTarget`: node transforms, material parameters, control properties.

- **`Animation`** holds the keyframes for one property of one target. **`AnimationClip`** plays a range of it, with speed, repeat count, blending and cross-fading.
- **Clips have signals:** `onBegin`, `onEnd`, and `connectAt(time, ...)` for an event at a time during playback, such as a footstep:

  ```cpp
  _kickLanded = kickClip->connectAt<&CharacterGame::kickLanded>(416, *this);  // void kickLanded(AnimationClip*)
  ```

- **The hook into the core:** the core's `AnimationTarget` creates animations through a table of functions that the module installs (`AnimationTarget::setAnimationFunctions`). In a build without the module, asking for an animation gives none.
- **Allocation:** the controller keeps the list nodes of clips that finished and reuses them, so restarting a clip does not allocate.

Sample: `character`; the browser's "Sprite" and "Forms" samples.

## physics

Rigid bodies, characters, vehicles, ghost objects and constraints, on [Bullet](https://github.com/bulletphysics/bullet3).

- **`PhysicsController`** owns the Bullet world. It keeps it inside itself with an [`InPlacePimpl`](patterns/hidden-libraries.md), so its header includes no Bullet header and the world takes no separate allocations.
- **Collision objects are node components.** `PhysicsRigidBody`, `PhysicsCharacter`, `PhysicsVehicle`, `PhysicsVehicleWheel` and `PhysicsGhostObject` all derive from `PhysicsCollisionObject`, and are found as that type. Get one as its own type with `getCollisionObject<PhysicsRigidBody>(*node)`, which returns `nullptr` for another type.
- **A rigid body drives its node.** Its `drivesWorldTransform()` makes the node take its world transform from physics instead of its parent.
- **Collisions are signals.** Each collision object has `onCollision()`; its owner type is `PhysicsController`, so only the controller can emit it. You may not disable a physics object from a collision callback, because that removes it from the world while the world updates.
- **Constraints are handles.** `createHingeConstraint` and the others return a `PhysicsConstraintHandle<T>`. A constraint goes with either of its bodies, and a stale handle then finds nothing. See [Ownership](patterns/ownership.md#handles-for-objects-the-engine-may-destroy).
- **`onStatusChanged`** tells you when the world starts or stops moving.

Sample: `basketmaster`, `character`, `racer`; the browser's "Collision 3D" sample.

## ai

Agents with state machines, and messages between them.

- **`AIAgent`** is a node component. It has an `AIStateMachine` of `AIState`s, each with enter, exit and update hooks.
- **`AIController`** updates the state machines and delivers `AIMessage`s. An agent may be added or removed from inside a callback.
- **Two listener interfaces remain here:** `AIState::Listener` (`stateEnter`, `stateExit`, `stateUpdate`) and `AIAgent::Listener` (`messageReceived`). A listener is a raw pointer, so clear it with `setListener(nullptr)` before it dies. The rest of the engine uses [signals](patterns/signals.md).
- **Messages are values.** An `AIMessage` holds its id, sender, receiver and parameters inline, so making, copying and queueing one never allocates. An empty receiver broadcasts.

Sample: tested in `tests/unit/AITests.cpp`; no sample uses it yet.

## gamepads

Physical gamepads: XInput on Windows, SDL on Linux, the Gamepad API in browsers.

- **`GamepadController`** finds gamepads, adds them with `Input::Gamepad::add`, and sets each one's buttons, joysticks and triggers every frame before the game's update. Each platform folder has its own implementation.
- **Your game** hears about connects and disconnects in `gamepadEvent`, and polls the `Gamepad` in `update`.
- **It runs while the game is paused**, as `UIController` does, so a gamepad can work a pause menu.
- **Virtual gamepads**, drawn on screen as a form, belong to the `ui` module and work without this one.

Sample: the browser's "Gamepads" sample.

## ui

Forms, controls, layouts, themes, fonts, text and virtual gamepads.

- **`Form`** is a drawable and a container of controls. Load one with `Form::create("res/menu.form.yaml")`, which returns a `Result`.
- **Controls:** `Label`, `Button`, `CheckBox`, `RadioButton`, `Slider`, `TextBox`, `ImageControl`, `JoystickControl`, and `Container` with absolute, flow and vertical layouts.
- **Events are signals.** Every control has `onPress`, `onRelease`, `onClick`, `onFocusGained` and `onFocusLost`. The value and text signals are on the types that send them: `Slider::onValueChanged`, `TextBox::onTextChanged`, `TextBox::onActivated`. So `button->onValueChanged` does not compile.
- **Finding a control by type:** `form->getControl<Slider>("volume")` returns `nullptr` if `volume` is not a slider. Controls answer `isKindOf`, so this works without RTTI. See [Type safety](patterns/type-safety.md#checked-casts-without-rtti).
- **`UIController`** owns the `FormManager`: the forms, the focused control, and which control each touch presses. It takes input before your game, and it runs while the game is paused, so pause menus work.
- **`Theme`** styles controls from a `.theme.yaml` file. The default is `ui: {theme: ...}` in `game.config.yaml`.
- **`Font`** draws text from a `std::string_view`, with buffers it keeps between frames, so drawing text does not allocate. `Text` is a drawable that puts text on a node.
- **Custom controls** register with `ControlFactory::registerCustomControl`.

Sample: every sample except `viewer`; the browser's "Forms" and "Font" samples.

## audio

Sound sources, the listener, OpenAL and Ogg Vorbis.

- **`AudioSource`** is a node component, so a sound moves with its node. `AudioBuffer` holds the decoded sound and is shared between sources.
- **The listener follows the active camera**, through the core's `Scene::addActiveCameraObserver`.
- **Streamed sounds** are refilled in `AudioController::lateUpdate`, on the game's thread. There is no streaming thread, so it works in a browser.
- **No sound device is not an error for the game.** Loading a sound returns `AudioError`, and the game runs silent. On Linux without sound hardware, set `ALSOFT_DRIVERS=null`.
- **In a browser,** sound starts after the user's first click or key press.
- **Hidden libraries:** OpenAL's names are `std::uint32_t` in the headers, and `AudioController` keeps its device in an `InPlacePimpl`.

Sample: `spaceship`, `racer`, `basketmaster`; the browser's "Audio 3D" and "Audio Player" samples.

## particles

- **`ParticleEmitter`** is a drawable, configured from a `.particle.yaml` file or in code. It draws its particles with a `SpriteBatch`.
- **Narrow interfaces in the core:** `IParticleEmission`, `IParticleAppearance`, `IParticlePhysics` and `IParticleSprite` in `graphics/` let code depend on one part of an emitter, such as starting and stopping it, without the module.

Sample: `basketmaster`; the browser's "Particles" sample.

## sprites

- **`Sprite`**: a textured quad on a node. It can show one frame of a sprite sheet, and the `animations` module can step through the frames.
- **`TileSet`**: a grid of tiles from one texture.

Both are drawables. Sample: the browser's "Sprite" sample.

## terrains

- **`Terrain`** is a drawable made from a height map, in patches with levels of detail, with texture layers blended by maps. It is configured from a `.terrain.yaml` file.
- **`HeightField`** is in the core (`graphics/`), so physics can make a collision shape from the same heights.

Sample: the browser's "Terrain" sample, which also needs physics.

## Allocation tags

Each module's `update` and `lateUpdate` run under its own allocation tag, so the allocation statistics say which module allocated. See [Memory and frames](patterns/memory-and-frames.md).

| Module | Tag |
| --- | --- |
| `animations` | `Animation` |
| `physics` | `Physics` |
| `ai` | `AI` |
| `ui` | `UI` |
| `audio` | `Audio` |
| others | `Engine` |

# Scenes and Rendering

This page explains the scene graph (scenes, nodes and what hangs off them) and the path from a node to pixels: models, meshes, materials, effects and render state.

## The pieces

```mermaid
flowchart LR
    Scene -->|"owns a tree of"| Node
    Node -->|"0..1"| Drawable
    Node -->|"0..1"| Camera
    Node -->|"0..1"| Light
    Node -->|"0..n, one per type"| NodeComponent
    Drawable --> Model
    Drawable --> Others["Sprite, TileSet, ParticleEmitter,<br/>Terrain, Text, Form (modules)"]
    Model --> Mesh
    Model -->|"one per part"| Material
    Mesh --> MeshPart
    Material --> Technique --> Pass
    Pass --> Effect["Effect (shader program)"]
    Pass --> Params["MaterialParameters (uniforms)"]
    Pass --> State["RenderState::StateBlock"]
```

| Class | Namespace | What it is |
| --- | --- | --- |
| `Scene` | `Scenes` | A tree of nodes, an active camera and an ambient colour |
| `Node` | `Scenes` | A transform in the tree, with an optional drawable, camera, light and components |
| `Joint` | `Scenes` | A node that is a bone of a skeleton, for skinned models |
| `Drawable` | `Graphics` | Anything a node can draw |
| `NodeComponent` | `Scenes` | Data an optional module attaches to a node: audio source, collision object, AI agent |
| `Camera` | `Renderer` | A perspective or orthographic projection; it takes its view from its node |
| `Light` | `Graphics` | A directional, point or spot light; it takes its position and direction from its node |
| `Model` | `Graphics` | The drawable for 3D geometry: a mesh, and a material for each of its parts |
| `Mesh`, `MeshPart` | `Graphics` | A vertex buffer, and the index buffers that draw parts of it |
| `Material`, `Technique`, `Pass` | `Renderer` | How to draw: shaders, uniform values and render state |
| `Effect` | `Graphics` | A compiled and linked shader program |

## Scenes

A scene is made in code or loaded from a file:

```cpp
ScenePtr scene = Scene::create();                                  // empty
Result<ScenePtr> loaded = Scene::load("res/level.scene.yaml");      // or a .gpb bundle
```

`Scene::load` returns a [`Result`](patterns/errors.md): check it before you use it. A scene file whose parts cannot all be applied, such as a node it names that the bundle lacks, still loads; each part that failed is logged and skipped.

### Finding nodes

```cpp
Node* wall = scene->findNode("wall");                              // the whole tree, exact id
Node* first = scene->findNode("wheel", {.exactMatch = false});     // first id that starts with "wheel"
Node* child = car->findNode("door", {.recursive = false});         // direct children only
```

Lookups take a `std::string_view` and do not allocate.

### Walking the tree

`Scene::visit` walks the tree depth first. The lambda form returns what to do next:

```cpp
scene->visit([&](Node& node) noexcept {
    if (!node.isEnabled())
        return Scene::VisitResult::SkipChildren;
    if (Drawable* drawable = node.getDrawable())
        std::ignore = drawable->draw();
    return Scene::VisitResult::Continue;
});
```

The older member-function form, `scene->visit(this, &MyGame::drawNode)`, is still used by the samples. There, returning `false` skips the node's children.

`scene->reset()` and then `scene->getNext()` until it returns `nullptr` is a third way. It skips disabled nodes, and group nodes whose bounding sphere is outside the active camera's view. It does not test a node that has a drawable, light or camera of its own, and the scene must have an active camera.

A visitor may remove the node it was given. Removing other nodes during a walk is allowed but may end the walk of their siblings early.

### Picking

`Scene::pick` returns the node under a ray, and optionally the point it hit. `Camera::pickRay` makes the ray from a point in the window:

```cpp
Ray ray;
scene->getActiveCamera()->pickRay(getViewport(), float(x), float(y), &ray);
Vector3 hit;
if (Node* node = scene->pick(ray, &hit)) { /* ... */ }
```

This works in every build, without the physics module. The `viewer` sample is built around it.

## Nodes

A node **is** a `Math::Transform`: it has a translation, a rotation and a scale, and everything `Transform` offers (`translate`, `rotateY(90_deg)`, `setScale`, ...). It adds the tree and the matrices that come from it: `getWorldMatrix()`, `getWorldViewProjectionMatrix()`, `getForwardVectorWorld()` and so on, which are computed when asked for and cached until the transform changes.

### Ownership in the tree

- **A parent owns its children.** It holds them with `shared_ptr` (as a first child and a chain of next siblings).
- **A child points to its parent with a raw pointer**, which the parent clears. So there is no reference cycle.
- **The scene owns its top-level nodes** the same way.
- **Nodes are made by `Node::create(id)` or `scene->addNode(id)`.** Both return a `NodePtr`. See [Ownership](patterns/ownership.md).

```cpp
NodePtr car = scene->addNode("car");
NodePtr wheel = Node::create("wheel");
car->addChild(wheel);           // car now shares ownership of wheel
car->removeChild(wheel.get());  // and lets go of it
```

Hold a `NodePtr` for nodes you own, a `NodeWeakPtr` for nodes gameplay may remove, and a raw `Node*` only within a frame.

### What hangs off a node

| Attach | With | Find with |
| --- | --- | --- |
| A drawable | `setDrawable(ModelPtr)` (any `shared_ptr` of a drawable type) | `getDrawable()`, `getDrawableAs<Model>()` |
| A camera | `setCamera(CameraPtr)` | `getCamera()` |
| A light | `setLight(LightPtr)` | `getLight()` |
| A component | `addComponent(NodeComponentPtr)` | `getComponent<AudioSource>()` |
| Tags | `setTag("dynamic")` | `hasTag`, `getTag` |

`getDrawableAs<T>()` checks the drawable's type without RTTI and returns `nullptr` for another type. See [Type safety](patterns/type-safety.md).

### Other things to know

- **`onChanged`** is a [signal](patterns/signals.md) every transform has: connect to it to hear when a node moves.
- **`setEnabled(false)`** hides a node and its subtree from drawing loops that check `isEnabledInHierarchy()`, and tells its components (a collision object leaves the physics world).
- **`clone()`** copies a node, its subtree, its drawable, and the components that support cloning (`NodeComponent::cloneFor`).
- **`getBoundingSphere()`** is a rough world-space bound of the node and its children, for culling and first-pass tests.

## Drawables

`Drawable` is the base of everything a node can draw. Each subtype names its `Drawable::Type` in a `kType` constant, so `drawableCast<T>()` can check it.

| Drawable | Module | Type |
| --- | --- | --- |
| `Model` | core | `MODEL` |
| `Sprite` | `sprites` | `SPRITE` |
| `TileSet` | `sprites` | `TILESET` |
| `ParticleEmitter` | `particles` | `PARTICLE_EMITTER` |
| `Terrain` | `terrains` | `TERRAIN` |
| `Text` | `ui` | `TEXT` |
| `Form` | `ui` | `FORM` |

`draw()` draws the drawable with its node's transform, and returns the number of draw calls it made.

## Cameras and lights

```cpp
CameraPtr camera = Camera::createPerspective(45_deg, getAspectRatio(), 0.5f, 100.0f);
NodePtr cameraNode = scene->addNode("camera");
cameraNode->setCamera(camera);
scene->setActiveCamera(camera);

NodePtr sun = scene->addNode("sun");
sun->setLight(Light::createDirectional(0.85f, 0.85f, 0.8f));
sun->rotateX(-60_deg);
```

- **A camera looks along its node's -Z axis**, and a light shines along its node's forward vector. Move and turn the node, not the camera.
- **The field of view is an angle**, so it takes `45_deg` or a `Radians`, never a plain number.
- **Update the aspect ratio in `resizeEvent`**: `camera->setAspectRatio(getAspectRatio())`.
- **The active camera** is what the `VIEW_MATRIX`, `WORLD_VIEW_PROJECTION_MATRIX` and other auto-bindings use when drawing the scene's nodes.

## From a model to pixels

### Models and meshes

A `Mesh` is a vertex buffer with a `VertexFormat`, and one or more `MeshPart`s, each an index buffer drawn with one primitive type. A `Model` is a mesh plus a material for each part.

```cpp
const VertexFormat::Element elements[] = {VertexFormat::Element(VertexFormat::POSITION, 3),
                                          VertexFormat::Element(VertexFormat::NORMAL, 3)};
auto mesh = Mesh::createMesh(VertexFormat(elements), kVertexCount, false);
mesh->setVertexData(vertices);                  // a range of vertices; its size is checked
mesh->addPart(Mesh::TRIANGLES, indices);        // the index type (std::uint16_t, ...) sets the format
ModelPtr model = Model::create(mesh);
```

`Mesh::createQuad`, `createLines` and `createBoundingBox` make common shapes. Meshes loaded from a `.gpb` bundle come with their parts and skins.

### Materials

A material says how to draw. It holds one or more **techniques** (alternatives, such as "with shadows" and "without"); each technique has one or more **passes**; each pass has:

- an **`Effect`**: a vertex and fragment shader, compiled with a list of defines, linked, and cached by its files and defines;
- **material parameters**: values for the shader's uniforms;
- a **state block**: culling, depth test and write, blending.

Materials usually come from a `.material.yaml` file (see [Data files](data-files.md)):

```cpp
model->setMaterial("res/common/box.material.yaml");
model->setMaterial("res/design/court.material.yaml#Court__CourtTex", partIndex);  // one namespace of a file
```

or from shaders directly:

```cpp
Material* material = model->setMaterial("res/shaders/colored.vert", "res/shaders/colored.frag",
                                        "LIGHTING;DIRECTIONAL_LIGHT_COUNT 1");
material->setParameterAutoBinding("u_worldViewProjectionMatrix", "WORLD_VIEW_PROJECTION_MATRIX");
material->getParameter("u_diffuseColor")->setValue(Vector4(0.85f, 0.25f, 0.2f, 1.0f));
material->getParameter("u_directionalLightDirection[0]")->bindValue(sun.get(), &Node::getForwardVectorView);
material->getStateBlock()->setDepthTest(true);
```

A parameter's value can be:

| Kind | Example | Updated |
| --- | --- | --- |
| A fixed value | `setValue(Vector3(0.25f, 0.25f, 0.28f))` | When you set it |
| An auto-binding | `WORLD_VIEW_PROJECTION_MATRIX`, `INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX`, `CAMERA_WORLD_POSITION`, `MATRIX_PALETTE`, ... | Each draw, from the node and the scene's active camera |
| A bound getter | `bindValue(node, &Node::getForwardVectorView)` | Each draw, by calling the getter |

The full list of auto-bindings is `RenderState::AutoBinding` in [`RenderState.h`](../OnePlayLib/core/oneplay/renderer/RenderState.h).

### Shaders

The engine's shaders are in [`OnePlayLib/res/shaders`](../OnePlayLib/res/shaders): `colored`, `textured`, `lighting`, `skinning`, `sprite`, `font` and `terrain`. Each sample build copies them into `samples/<name>/res/shaders`.

They are written once, in GLSL 1.x (OpenGL 2 style: `attribute`, `varying`, `texture2D`, `gl_FragColor`). For OpenGL ES 3 and WebGL 2, `Effect.cpp` puts a few lines in front that make them GLSL ES 3.00. Features are switched with defines, such as `LIGHTING`, `DIRECTIONAL_LIGHT_COUNT 1`, `SKINNING`, `TEXTURE_REPEAT`.

### Textures and render targets

```cpp
Result<TexturePtr> texture = Texture::create("res/png/crate.png", true);  // with mipmaps
```

Textures are cached by path and held weakly: a texture goes when its last user does. `Texture::Sampler` adds wrap and filter modes. `FrameBuffer`, `RenderTarget` and `DepthStencilTarget` draw to a texture, for post-processing (see the browser's "Post Process" sample).

### Batches

`MeshBatch` draws geometry that changes every frame, such as particles or UI quads, in one draw call. `SpriteBatch` builds on it for textured quads. Both own their vertex and index buffers: every draw in the engine goes through a vertex array object over buffer objects, because OpenGL ES 3 and WebGL 2 cannot draw from client memory.

## Bundles

A `.gpb` file is a binary **bundle** of nodes, meshes, skins, animations and fonts, in gameplay3d's format. `Scene::load("res/x.gpb")` loads a whole bundle as a scene. A `.scene.yaml` file usually names a bundle with `path:` and then adds materials, physics and other properties to its nodes by id:

```yaml
scene:
  path: res/design/basketmaster.gpb
  activeCamera: Camera
  node:
    - id: Court
      material: res/design/basketmaster.material.yaml#Court__CourtTex
      collisionObject: res/design/basketmaster.physics.yaml#Court
```

`Bundle` checks every size and count it reads against the file before it allocates or indexes anything, so a corrupt bundle fails with `InvalidData` instead of crashing. [Data files](data-files.md) has the rest of the scene file format.

## Building a scene in code

The [`viewer`](../samples/viewer/src/ViewerGame.cpp) sample builds its whole scene in code, with no optional module: a camera node, a light node, a floor and five blocks, each a `Model` of one cube mesh with its own material. It is short, and the best example to read next to this page.

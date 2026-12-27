# Data Files

Scenes, materials, forms, themes, particles, physics and game settings are YAML files. This page explains how they are read, how they refer to each other, and what each kind holds.

## One tree for every file: `Properties`

Every data file is read into the same structure, a [`Scenes::Properties`](../OnePlayLib/core/oneplay/scenes/Properties.h) tree:

- **A namespace** has a name (such as `material` or `node`), an optional id, properties, and child namespaces.
- **A property** is a name and a text value. A list is joined into one value: `[1, 2, 3]` becomes `"1, 2, 3"`.
- **Values are text** until you read them as something else. The YAML reader never guesses numbers or booleans.

The YAML maps onto that tree like this:

| YAML | Becomes |
| --- | --- |
| `key: value`, `key: [1, 2, 3]` | A property |
| `key: { ... }` or a nested block | A namespace named `key`. Its `id:` sets the namespace's id; `extends:` names a namespace it inherits from |
| `key:` followed by a list of mappings | One namespace named `key` per item, in order (how a scene lists its nodes) |
| `children:` with `- name: { ... }` items | Child namespaces of different names whose order matters (how a form lists its controls) |
| `${name}: value` | A variable, which other values use as `${name}` |

## Reading a file

```cpp
Result<std::unique_ptr<Properties>> file = Properties::create("res/game.settings.yaml#difficulty/hard");
if (!file)
    return fail(file.error());   // FileNotFound, InvalidData, NotFound, ...

Properties& hard = **file;
const float speed = hard.get<float>("enemySpeed").value_or(1.0f);
const Vector3 gravity = hard.get<Vector3>("gravity").value_or(Vector3(0, -9.8f, 0));
if (auto tint = hard.get<Color>("tint"))       // "#rrggbb", "#rrggbbaa" or "r, g, b[, a]"
    setTint(*tint);                            // a Vector4
const Quaternion turn = hard.get<AxisAngle>("rotate").value_or(Quaternion());  // "x, y, z, degrees"
```

- **`get<T>` returns `std::optional`**: nothing if the property is missing or cannot be read as `T`. A value that is there but malformed is also logged.
- **`T` is checked at compile time.** It can be `bool`, `int`, `long`, `float`, `std::string`, `Vector2`, `Vector3`, `Vector4`, `Matrix`, or one of the tags `ColorRgb`, `Color`, `AxisAngle` and `FilePath`, which read text in a particular way. Any other type does not compile.
- **`getString(name)`** returns a `std::string_view` of the raw text.
- **`getNamespace("window", {.byName = true})`** finds a child namespace by name rather than id.
- **`getNextNamespace()` and `getNextProperty()`** iterate; `rewind()` starts again.

## References between files: URLs

Files refer to each other, and to a namespace inside another file, with a URL:

```
res/design/basketmaster.material.yaml#Court__CourtTex
<file path>                           #<namespace id>/<namespace id>/...
```

The part after `#` is optional, and walks down by namespace id. `Properties::create`, `Material` loading, `Form::create`, scene node properties and most other loaders accept a URL.

**Paths are relative to the working folder**, which for a sample is `samples/<name>`. That is why samples must be started from their own folder.

**Aliases.** A path that starts with `@` is looked up in the `aliases` namespace of `game.config.yaml`:

```yaml
# game.config.yaml
aliases: {gamepad: res/png/gamepad.png}

# gamepad.theme.yaml
texture: "@gamepad"
```

The `character` and `racer` samples use aliases to swap texture formats: `game.dxt.config.yaml` points every alias at a `.dds` texture, and the build copies it over `game.config.yaml`.

## The kinds of files

| File | Read by | Holds |
| --- | --- | --- |
| `game.config.yaml` | `Game`, at start-up | `window` (title, width, height, fullscreen, resizable, samples, x, y), `aliases`, `graphics` (`shaderDefines` for every shader), `ui` (`theme`), `gamepad` (`form` of a virtual gamepad) |
| `*.scene.yaml` | `Scene::load` | The scene's bundle, active camera, ambient colour, and properties per node |
| `*.material.yaml` | `Material`, `Model::setMaterial` | Techniques, passes, shaders, defines, uniform values, samplers, render state |
| `*.physics.yaml` | the `physics` module, through `collisionObject:` URLs | Collision object shapes and rigid body settings; constraints |
| `*.audio.yaml` | the `audio` module | Sound sources: id, path, streamed, looped, gain, pitch |
| `*.particle.yaml` | the `particles` module | Emitter settings |
| `*.terrain.yaml` | the `terrains` module | Material, height map, size, patch size, detail levels, texture layers |
| `*.animation.yaml` | the `animations` module | Animation clips: id, begin and end frames, repeat count, blend time |
| `*.form.yaml` | `Form::create` | A form and its controls |
| `*.theme.yaml` | `Theme`, the `ui` module | Styles, images, fonts and skins for controls |

### A scene file

```yaml
scene:
  path: res/design/basketmaster.gpb      # the bundle with the nodes and meshes
  activeCamera: Camera                   # a node id
  ambientColor: [0.2, 0.2, 0.2]

  node:
    - id: Court
      material: res/design/basketmaster.material.yaml#Court__CourtTex
      collisionObject: res/design/basketmaster.physics.yaml#Court

    - id: Basketball
      material: res/design/basketmaster.material.yaml#Basketball__BasketballTex
      collisionObject: res/design/basketmaster.physics.yaml#Basketball
      tags: {dynamic: ""}

  physics:
    gravity: [0, -9.8, 0]
```

The core reads a node's `url`, `material`, `light`, `camera`, `translate`, `rotate`, `scale`, `enabled` and `tags`. Each optional module reads its own node properties (`collisionObject`, `audio`, `particle`, `sprite`, `tileset`, `terrain`, `text`) and sections (`physics`), through the loaders it registers. In a build without a module, its properties are not understood. See [Architecture](architecture.md#how-modules-plug-into-the-core).

### A material file

```yaml
material:
  id: lambert1
  technique:
    pass:
      id: 0
      vertexShader: res/shaders/textured.vert
      fragmentShader: res/shaders/textured.frag
      defines: DIRECTIONAL_LIGHT_COUNT 1
      u_worldViewProjectionMatrix: WORLD_VIEW_PROJECTION_MATRIX     # an auto-binding
      u_ambientColor: [0.4, 0.4, 0.4]                               # a value
      sampler:
        id: u_diffuseTexture
        path: res/png/crate.png
        mipmap: true
        wrapS: CLAMP
        minFilter: NEAREST_MIPMAP_LINEAR
      renderState:
        cullFace: true
        depthTest: true
```

Properties named like a uniform set that uniform. The value is either an auto-binding name or a value. [Scenes and rendering](scenes-and-rendering.md#materials) explains auto-bindings.

### A form file

```yaml
form:
  id: basicControls
  layout: LAYOUT_ABSOLUTE
  size: [600, 600]
  children:
    - label: {id: title, position: [185, 10], text: Title Label, fontSize: 32}
    - button: {id: testButton, position: [20, 110], text: This is a button}
    - slider:
        id: testSlider
        position: [25, 315]
        min: -100
        max: 100
        valueTextVisible: true
```

In code, find a control by id and type, then connect to its signals:

```cpp
_form = required(Form::create("res/menu.form.yaml"), "the menu");  // samples only; see Errors
if (Slider* volume = _form->getControl<Slider>("volume"))
    _volumeChanged = volume->onValueChanged.connect<&Menu::volumeChanged>(*this);
```

## The YAML the engine reads

The engine has its own YAML reader, [`YamlReader.h`](../OnePlayLib/core/oneplay/utils/YamlReader.h), with no third-party library. It reads the part of YAML the data files use:

- block mappings and sequences, indented with spaces;
- `- key: value` sequence items, and a sequence at the same indentation as its key;
- flow collections on one line, which may nest: `[1, 2]`, `{a: 1, b: [1, 2]}`;
- plain, `'single-quoted'` and `"double-quoted"` scalars;
- `#` comments, an optional `---` first line, and CRLF line endings.

Anything else is an error with its line number: anchors and aliases, tags, block scalars (`|` and `>`), tabs in indentation, flow collections over several lines, and duplicate keys.

**Quote values that start with `@`, `#` or `{`**, such as `"@gamepad"` or `"#ff8800"`.

## Older files

gameplay3d had its own text format for data files (`form menu { width = 120 ... }`). `Properties` still reads it for any file whose name does not end in `.yaml` or `.yml`. To convert one:

```sh
python tools/convert_to_yaml.py res/menu.form          # writes res/menu.form.yaml
python tools/convert_to_yaml.py --all --rename-references
build/debug/bin/properties-check res/menu.form.yaml    # loads both files and checks they give the same tree
```

Run `properties-check` before you delete the old file.

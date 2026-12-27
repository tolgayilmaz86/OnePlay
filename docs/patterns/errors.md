# Errors

The engine reports failures as return values, never as exceptions, and never ends the program because of a bad file. This page explains the three parts of that: building without exceptions, `Core::Result`, and logging.

## No exceptions

The engine builds with `-fno-exceptions` (`/EHs-c-` and `_HAS_EXCEPTIONS=0` on MSVC). The code has no unwinding tables, and the WebAssembly runs in browsers that have no native WebAssembly exceptions.

What follows from that:

- **Every function is `noexcept`**, except destructors (already `noexcept`) and defaulted or deleted members. Write it on every function you add.
- **Overrides must match.** A virtual function that is `noexcept` in the engine must be `noexcept` in your override, or the compiler rejects it.
- **A standard library call that would throw ends the program.** So does running out of memory. There is nothing to catch them.
- **Choose the standard functions that do not throw:**

  | Instead of | Use |
  | --- | --- |
  | `std::stoi`, `std::stof`, `std::stod` | `std::from_chars`, or `std::strtod` with an error check |
  | `std::filesystem::exists(path)` | The `std::error_code` overload: `exists(path, error)` |
  | `vector.at(i)` | Check the index, then `vector[i]` |
  | `optional.value()` | `if (opt)` then `*opt`, or `value_or` |
  | `shared_from_this()` | `weak_from_this().lock()`, and check |

## `Core::Result<T>`

A function that can fail for a reason the caller should know returns a [`Core::Result<T>`](../../OnePlayLib/core/oneplay/core/Result.h): either a `T`, or an `ErrorCode` that says why there is none.

```cpp
Result<TexturePtr> texture = Texture::create("res/png/crate.png");
if (!texture) {
    // Already logged where it failed. texture.error() says why: FileNotFound, InvalidData, ...
    return;
}
auto sampler = Texture::Sampler::create(*texture);   // * or -> once checked
```

### The error codes

| `ErrorCode` | Means |
| --- | --- |
| `FileNotFound` | A file does not exist, or cannot be opened |
| `ReadFailed` | A file or stream ended early, or could not be read |
| `InvalidData` | The data is corrupt, or breaks the format's rules |
| `UnsupportedFormat` | The data is valid, but in a format or version the engine does not read |
| `NotFound` | Something named, such as a node, style or uniform, does not exist |
| `InvalidArgument` | The caller passed a value the function does not accept |
| `OutOfMemory` | The data asks for more memory than the engine allows |
| `GpuError` | The graphics driver refused, such as a shader that does not compile |
| `AudioError` | The audio device refused, or there is none |

A `Result` carries only the code. **The details, such as the file name and the line, are logged with `Log::Error` where the failure happens.** So the caller does not log it again; it decides what the failure means.

### What it guarantees

- **An unchecked result does not compile.** Every function that returns a `Result` is `[[nodiscard]]`, and a `Result<TexturePtr>` does not convert to a `TexturePtr`.
- **There is no `value()`.** The standard one throws, which would end the program. Check, then use `*` or `->`.
- **It is `std::expected`'s subset with the same names:** `has_value()`, `operator bool`, `*`, `->`, `error()`, `value_or()`, `and_then()`, `transform()`, `or_else()`. When the project moves to C++23, `Result` becomes an alias of `std::expected<T, ErrorCode>` and nothing else changes. The `linux-gcc14-cxx23` preset (`ONEPLAY_STD_EXPECTED`) already builds everything that way, and `tools/check.sh` runs it on Linux.

### Writing a function that can fail

```cpp
[[nodiscard]] Result<LevelPtr> Level::load(const std::string& path) noexcept {
    auto properties = Properties::create(path);
    if (!properties)
        return fail(properties.error());              // pass the failure up; it was logged already

    const std::optional<int> waves = (*properties)->get<int>("waves");
    if (!waves || *waves <= 0) {
        Log::Error("Level '{}' needs a positive number of waves.", path);
        return fail(ErrorCode::InvalidData);         // a new failure: log it here
    }
    return Level::create(*waves);
}
```

- **`fail(code)`** makes a failure that converts to any `Result`.
- **Log where the failure starts**, once, with what the caller cannot know: the file, the line, the bad value.
- **Pass a failure on** with `return fail(result.error());`, without logging again.
- **Write only `Result`, `fail` and `ErrorCode`.** Never name the type behind them (`Detail::Expected`, `std::expected`, `std::unexpected`); then the move to C++23 is one alias in one file.

### Where the engine returns a `Result`

Anything that reads a file or makes a GPU or audio object: `Scene::load`, `Properties::create`, `Texture::create`, `Image::create`, `Effect::createFromFile`, `Font::create`, `Form::create`, `Bundle::create`, `AudioBuffer::create`, and the loaders behind them.

Lookups that find nothing return `nullptr` or `std::nullopt` instead: `findNode`, `getControl<T>`, `getComponent<T>`, `Properties::get<T>`. A missing node is not an error; a missing file is.

### Corrupt files are refused, not trusted

Loaders check every size and count they read against what the file holds before they allocate or index anything. A bundle that claims a billion vertices fails with `InvalidData` or `OutOfMemory`, instead of crashing or allocating gigabytes. The unit tests build corrupt bundles, images, sounds and fonts byte by byte to prove it (`tests/unit/LoaderTests.cpp`, `BundleTests.cpp`).

### Cleaning up on failure

A function that builds something in steps holds each part in an owner that frees it on every early return:

- **GL objects** in `UniqueShader`, `UniqueProgram` and the rest of [`GlObjects.h`](../../OnePlayLib/core/oneplay/renderer/GlObjects.h).
- **Everything else** in a `unique_ptr`, released or moved out only on success.

## Who may end the program

**The engine never does.** A typo in a scene file, a missing sound or a corrupt texture must not end a game running in a web page or on a device without a keyboard. `tools/check.sh` fails if `OnePlayLib` contains a call to `Log::Fatal`.

**The game may.** It knows what it cannot run without: a game can run without its music, and not without its first scene. The samples take what they need through `required()` in [`samples/common/OnePlayAll.h`](../../samples/common/OnePlayAll.h):

```cpp
_scene = required(Scene::load("res/common/box.gpb"), "the box scene");   // ends the program with the error
_music = AudioSource::create("res/common/audio/sample.audio.yaml#backgroundTrack").value_or(nullptr);  // silent if it failed
```

## Logging

Each source file declares its log module once, at file scope:

```cpp
namespace {
    LOG_DECLARE_MODULE(Texture);
}

Log::Warning("Failed to open file '{}'.", path);
// [WARN] Texture: Failed to open file 'wood.png'. (Texture.cpp:412)
```

- **Five levels:** `Log::Debug`, `Info`, `Warning`, `Error`, and `Fatal`, which logs, stops in an attached debugger and ends the program. Only games use `Fatal`.
- **Format strings are `std::format` strings, checked at compile time** against their arguments, on every compiler.
- **Logging does not allocate.** A message is formatted in a 1 KB buffer on the stack, and a longer one is cut and ends in `...`.
- **`Warning`, `Error` and `Fatal` add the file and line** of the call, from `std::source_location`.
- **Levels below `ONEPLAY_LOG_MIN_LEVEL` compile to nothing.** Release builds leave out `Debug`. Arguments are still evaluated, so guard a costly one:

  ```cpp
  if (Log::isEnabled<Log::Level::Debug>())
      Log::Debug("Scene: {}", describe(*scene));
  ```

- **`ErrorCode` formats by name**: `Log::Error("Could not load the level: {}", result.error())`.
- **Redirect output** with `Logger::set(level, function)`, or turn a level off with `Logger::setEnabled`.
- **A class can have its own module**: put `LOG_DECLARE_MODULE(Name);` inside the class.

Do not use `printf`, `std::cout` or `OnePlay::print` for diagnostics. Use the logger, so messages have a level and a module, and can be turned off.

## `[[nodiscard]]`

Getters, queries, factories and anything returning a `Result` are `[[nodiscard]]`. Discarding the value is a compile error (MSVC C4834 and GCC/Clang `unused-result`, both promoted to errors in `CMakeLists.txt`). When ignoring a result is what you mean, say so:

```cpp
std::ignore = matrix.invert();
std::ignore = drawable->draw();
```

Types whose whole purpose is to be kept are `[[nodiscard]]` themselves: `ScopedConnection`, `Game::PauseToken`, and the allocation scopes.

## Assertions

`assert` checks the engine's own assumptions in debug builds: a pointer that cannot be null there, an index that must be in range, a module added before start-up. It is not for checking data from files or input from the user. Those are errors, returned as a `Result` or handled.

# Beam

Beam is a small C++17 game engine built on top of [raylib](https://www.raylib.com/), with a
`Node` → `Scene`/`GameObject` hierarchy, an `App`/`Manager` game loop, and optional
[nanobind](https://github.com/wjakob/nanobind)-based Python bindings, as well as Rust bindings.

## Features

- **Node hierarchy** — `Node`, `Event`, `Scene`, and `SceneManager` for composing and updating a
  tree of game objects.
- **Game objects** — `Text`, `Button`, `Input`, `Sprite`, `Frame`, and `TileMap` built on a common
  `GameObject` base.
- **App loop** — `App`/`Manager` wrap raylib's window, input, and asset handling.
- **Sound** — `AudioSource` for effects and `MusicPlayer` for music. A placed `AudioSource` is
  binaural: over headphones it comes from a direction and a distance, see
  [Placed sounds](#placed-sounds).
- **WebSockets** — `WebSocketClient` (via websocketpp/ASIO) for talking to a server from the game
  loop. See [WEBSOCKET_INTEGRATION.md](WEBSOCKET_INTEGRATION.md).
- **Python bindings** — the same API exposed as the `beam` package, generated from
  [python/src/bindings.cpp](python/src/bindings.cpp).
- **Rust bindings** — the same API as the `beam` crate, in [rust/](rust/).

## Placed sounds

`place(right, up, ahead)` puts a sound somewhere around the listener's head, in metres. The rest is
a model of a head and its ears, so it is meant for headphones.

```rust
let shot = AudioSource::new(&manager, "shot", "shot.wav")?;
shot.set_voices(&manager, 8)?;     // up to 8 at once, each from its own place
shot.set_reference_distance(5.0);  // full loudness up to 5 m, half of it at 10 m
shot.place(3.0, 0.0, -4.0);        // to the right and behind
shot.play();
```

Sounds stay where they started. For one that moves while it plays, or a listener that turns, call
`move_to` every frame, which takes along everything the source is playing. `unplace` goes back to
plain stereo. C++ and Python have the same methods.

## Screens and frame limit

`Manager` names the monitors, chooses the one that a borderless or fullscreen window covers, and
changes the frame limit while the game runs:

```rust
let names = manager.monitor_names();   // for a settings menu
manager.set_monitor(Some(1));          // None: the automatic choice
manager.set_borderless(true);
manager.set_target_fps(144);           // 0: no limit
```

The automatic choice at the start is the monitor the mouse is on under X11 and the primary one
elsewhere; later, the one the window is on. Under Wayland a program cannot know either, so the
compositor chooses, for which beam changes the GLFW that comes with raylib
([cmake/PatchGlfw.cmake](cmake/PatchGlfw.cmake)). A chosen monitor is used on every system. With an
installed raylib instead of the one beam builds, borderless covers what raylib picks. C++ and Python
have the same methods (`setMonitor` and so on in C++).

## A second view: scopes, mirrors, screens

A `View3D` draws the world again from a camera of its own into a small picture, so that only the
glass of a scope shows it enlarged while the rest stays as it is.

```rust
let view = View3D::new("glass", eye, target, 128, 128); // as many pixels as the glass covers
view.set_fovy(4.0);                   // a small field of view enlarges
view.show(&world);                    // a camera's children; the gun's camera is left out
lens.set_view(&view);                 // a mesh that belongs to the gun
scene.add(&world);
scene.add(&view);                     // before the camera that holds its lens
scene.add(&hands);
```

![The glass shows the target enlarged](examples/rust_scope/scope.png)

- The picture is upside down, as OpenGL keeps it: give the lens texcoords with `v = 0` at the bottom.
  Rim, shadow, thermal colours and the like are then up to the shader of the lens.
- `set_area` draws it flat on the screen instead, as a circle or rounded box, with `set_rim` and
  `set_shift` (for an eye that is not in line).
- `on_begin` and `on_end` run around each picture: set there whatever uniforms differ in it, such as
  the size or the place of the eye that a shader works with.
- Only meshes, models and cubes within the narrow view are drawn for it. For what a vertex shader
  puts elsewhere than its mesh says, call `set_cullable(false)`. Draw callbacks of the nodes shown run
  once more for each picture.
- `set_interval(2)` takes a new picture every second frame, a smaller size a coarser one, and
  `set_active(false)` costs nothing.

It draws into a texture, not through a stencil or scissor: raylib's render textures have no stencil
and a scissor only cuts rectangles, while a texture follows any mesh. C++ and Python have the same
class. See [examples/rust_scope](examples/rust_scope/main.rs).

## Building the C++ library and examples

Requires CMake 3.15+ and a C++17 compiler. raylib, ASIO, and websocketpp are fetched
automatically via `FetchContent` if not already installed.

```sh
./init.sh          # configures into ./build
cmake --build build
```

Example binaries are written under `build/examples/<name>/`. Build options (set with
`-D<OPTION>=ON|OFF` at configure time):

| Option                        | Default | Description                              |
|-------------------------------|---------|-------------------------------------------|
| `BEAM_BUILD_EXAMPLES`         | `ON`    | Build the executables under `examples/`.   |
| `BEAM_BUILD_PYTHON_BINDINGS`  | `OFF`   | Build the `_beam` nanobind extension module (requires the `nanobind` Python package). |
| `BEAM_BUILD_TESTS`            | `OFF`   | Build the C++ tests, to be run with `ctest`. They make no sound. |

## Python bindings

The Python package lives in [python/beam/](python/beam/) and wraps the compiled `_beam` extension
module. Build and install it with [scikit-build-core](https://scikit-build-core.readthedocs.io/):

```sh
uv sync   # or: pip install -e .
```

```python
import beam

app = beam.App("my game", 640, 360, 60)
...
```

See [examples/python_demo/main.py](examples/python_demo/main.py) for a complete example.

## Rust bindings

The `beam-engine` crate in [rust/](rust/) builds the engine from this repository, so it needs what
the C++ build needs: CMake and a C++17 compiler. It is only tested on Linux so far. Depend on it by
git or path; the library is called `beam`:

```toml
[dependencies]
beam-engine = { git = "https://github.com/Qinbeans/beam" }
```

```rust
let app = beam::App::new("my game", 640, 360, 60)?;
```

See [examples/rust_demo/main.rs](examples/rust_demo/main.rs) for a complete example, and
`cargo doc --open` for how the API differs from Python's. From `rust/`:

```sh
cargo run --example rust_demo
cargo test                              # what works without a display
cargo test --test window -- --ignored   # the rest; opens windows
```

Most classes are declared in [rust/objects.api](rust/objects.api), from which `build.rs` generates
both the C++ and the Rust side. A new method on such a class is one line there.

## Repository layout

```
include/beam/    Public C++ headers (core, objects, scene)
src/             C++ implementation
tests/           C++ tests
python/          nanobind bindings (python/src) and the beam package (python/beam)
rust/            the Rust crate: objects.api, the C++ shim and the safe API over it
examples/        basic_game, websocket_example, python_demo, and rust_demo
scripts/         maintenance scripts (e.g. bump_version.py)
```

## Versioning

`CMakeLists.txt`'s `project(Beam VERSION X.Y.Z ...)` is the source of truth for the project
version; the `version` in `pyproject.toml` and `rust/Cargo.toml` is kept in sync with it. Bump them
all with:

```sh
scripts/bump_version.py {major,minor,patch}
```

## Licence

MIT, see [LICENSE](LICENSE). The libraries that the build fetches, such as raylib, have licences of their own.

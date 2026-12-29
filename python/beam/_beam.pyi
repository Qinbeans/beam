"""Type stubs for the compiled beam._beam nanobind extension module.

This module is built from src/bindings.cpp via CMake/scikit-build and has
no Python source of its own, so pyright cannot infer its types from the
extension binary. These stubs mirror the bindings by hand and must be kept
in sync with python/src/bindings.cpp.
"""

from collections.abc import Buffer, Callable
from typing import overload

# -- raylib value types -----------------------------------------------------

class Vector2:
    """A 2D vector with `x` and `y` components."""
    x: float
    y: float

    def __init__(self, x: float = 0.0, y: float = 0.0) -> None:
        """Construct a new `Vector2`."""
        ...

class Color:
    """An RGBA color with 8-bit channels."""
    r: int
    g: int
    b: int
    a: int

    def __init__(self, r: int = 0, g: int = 0, b: int = 0, a: int = 255) -> None:
        """Construct a new `Color`."""
        ...

class Rectangle:
    """An axis-aligned rectangle defined by position and size."""
    x: float
    y: float
    width: float
    height: float

    def __init__(
        self,
        x: float = 0.0,
        y: float = 0.0,
        width: float = 0.0,
        height: float = 0.0,
    ) -> None:
        """Construct a new `Rectangle`."""
        ...

class Padding:
    """Edge padding/margins for a UI element."""
    top: int
    left: int
    bottom: int
    right: int

    def __init__(
        self, top: int = 0, left: int = 0, bottom: int = 0, right: int = 0
    ) -> None:
        """Construct a new `Padding`."""
        ...

# -- 3D value types -----------------------------------------------------

class Vector3:
    """A 3D vector with `x`, `y`, and `z` components."""
    x: float
    y: float
    z: float

    def __init__(self, x: float = 0.0, y: float = 0.0, z: float = 0.0) -> None:
        """Construct a new `Vector3`."""
        ...

class BoundingBox:
    """An axis-aligned 3D bounding box defined by `min` and `max` corners."""
    min: Vector3
    max: Vector3

    def __init__(self, min: Vector3, max: Vector3) -> None:
        """Construct a new `BoundingBox`."""
        ...

class Ray:
    """A 3D ray defined by an origin `position` and a `direction`."""
    position: Vector3
    direction: Vector3

    def __init__(self, position: Vector3, direction: Vector3) -> None:
        """Construct a new `Ray`."""
        ...

class RayCollision:
    """The result of a ray-object collision test."""
    hit: bool
    distance: float
    point: Vector3
    normal: Vector3

class Matrix:
    """A 4x4 transformation matrix."""
    @property
    def values(self) -> list[float]:
        """Return the matrix's 16 elements in row-major order."""
        ...

# -- asset resource types -------------------------------------------------
#
# Only obtained via load_image/load_texture/load_font/load_sound or
# Manager's asset getters below - there is no public constructor.

class Image:
    """CPU-side pixel data loaded via `load_image` or a `Manager` asset getter."""
    @property
    def width(self) -> int:
        """Return the width, in pixels."""
        ...
    @property
    def height(self) -> int:
        """Return the height, in pixels."""
        ...
    def pixels(self) -> bytes:
        """Return the pixels as RGBA, four bytes each, row by row from the top."""
        ...
    def export(self, path: str) -> bool:
        """Write the image to a file (PNG and the other formats raylib exports
        by extension). Returns whether it was written."""
        ...

class Texture:
    """A GPU-resident texture loaded via `load_texture`/`load_texture_from_image` or a
    `Manager` asset getter."""
    @property
    def width(self) -> int:
        """Return the width, in pixels."""
        ...
    @property
    def height(self) -> int:
        """Return the height, in pixels."""
        ...

class Font:
    """A loaded font resource used for text rendering."""
    @property
    def base_size(self) -> int:
        """Return the font's base glyph size, in pixels."""
        ...
    @property
    def glyph_count(self) -> int:
        """Return the number of glyphs available in the font."""
        ...

class Sound:
    """A short sound effect resource loaded via `load_sound`."""
    @property
    def frame_count(self) -> int:
        """Return the total number of audio frames."""
        ...

class Music:
    """A streamed music resource loaded via `load_music`."""
    @property
    def frame_count(self) -> int:
        """Return the total number of audio frames."""
        ...
    @property
    def looping(self) -> bool:
        """Return whether the track is set to loop."""
        ...

class Mesh:
    """Raw vertex/index geometry data, e.g. produced by a `gen_mesh_*` function."""
    @property
    def vertex_count(self) -> int:
        """Return the number of vertices in the mesh."""
        ...
    @property
    def triangle_count(self) -> int:
        """Return the number of triangles in the mesh."""
        ...

class Material:
    """A model material resource."""

class Model:
    """A 3D model resource loaded via `load_model`, made up of meshes and materials."""
    @property
    def mesh_count(self) -> int:
        """Return the number of meshes in the model."""
        ...
    @property
    def material_count(self) -> int:
        """Return the number of materials in the model."""
        ...
    @property
    def bone_count(self) -> int:
        """Return the number of bones in the model's skeleton."""
        ...

def load_image(path: str) -> Image:
    """Load an image from `path` into memory (not GPU-uploaded)."""
    ...
def load_texture(path: str) -> Texture:
    """Load a texture from `path`, uploading it to the GPU."""
    ...
def load_font(path: str) -> Font:
    """Load a font from `path`."""
    ...
def load_sound(path: str) -> Sound:
    """Load a sound effect from `path`."""
    ...
def load_music(path: str) -> Music:
    """Load a streamed music track from `path`."""
    ...
def load_model(path: str) -> Model:
    """Load a 3D model from `path`."""
    ...
def load_material_default() -> Material:
    """Return raylib's default material."""
    ...
def gen_mesh_cube(width: float, height: float, length: float) -> Mesh:
    """Generate a cuboid mesh with the given dimensions."""
    ...
def gen_mesh_sphere(radius: float, rings: int = 16, slices: int = 16) -> Mesh:
    """Generate a sphere mesh with the given radius, rings, and slices."""
    ...
def gen_mesh_cylinder(radius: float, height: float, slices: int = 16) -> Mesh:
    """Generate a cylinder mesh with the given radius, height, and slices."""
    ...
def gen_mesh_cone(radius: float, height: float, slices: int = 16) -> Mesh:
    """Generate a cone mesh with the given radius, height, and slices."""
    ...
def gen_mesh_torus(
    radius: float, size: float, rad_seg: int = 16, sides: int = 16
) -> Mesh:
    """Generate a torus mesh with the given radius, tube size, and segment counts."""
    ...
def gen_mesh_plane(
    width: float, length: float, res_x: int = 1, res_z: int = 1
) -> Mesh:
    """Generate a subdivided flat plane mesh."""
    ...
class Shader:
    """A compiled GLSL program, for `Mesh3D.set_shader`.

    Uniform values live on the program, so setting one affects every mesh
    drawn with it from the next draw on.
    """
    @property
    def id(self) -> int:
        """The GL program id."""
        ...
    def is_valid(self) -> bool:
        """Whether it compiled. raylib substitutes its default shader on failure
        (logging why), and that reports False here."""
        ...
    def get_location(self, name: str) -> int:
        """Return a uniform's location, or -1 if the program has no such uniform."""
        ...
    def set_float(self, loc: int, value: float) -> None:
        """Set a `float` uniform."""
        ...
    def set_int(self, loc: int, value: int) -> None:
        """Set an `int` uniform."""
        ...
    def set_vec2(self, loc: int, x: float, y: float) -> None:
        """Set a `vec2` uniform."""
        ...
    def set_vec3(self, loc: int, x: float, y: float, z: float) -> None:
        """Set a `vec3` uniform."""
        ...
    def set_vec4(self, loc: int, x: float, y: float, z: float, w: float) -> None:
        """Set a `vec4` uniform."""
        ...

def load_image_from_screen() -> Image:
    """Read back what has been drawn so far this frame, from the GPU.

    Call it from a draw callback (`Mesh3D.on_draw`, say): by the time a scene's
    update runs, the last frame has been presented. Reads the GL framebuffer
    directly, so it works where the desktop does not allow screenshots.
    """
    ...

def load_shader(
    vertex_path: str | None = None, fragment_path: str | None = None
) -> Shader:
    """Compile a shader from GLSL files. Either may be None for raylib's default
    stage. raylib binds its usual attribute and uniform names (`vertexPosition`,
    `vertexNormal`, `vertexColor`, `mvp`, `matModel`, `colDiffuse`, ...) on load."""
    ...

def load_shader_from_memory(
    vertex_code: str | None = None, fragment_code: str | None = None
) -> Shader:
    """Compile a shader from GLSL source strings. See `load_shader`."""
    ...

def upload_mesh(
    vertices: Buffer,
    indices: Buffer | None = None,
    normals: Buffer | None = None,
    texcoords: Buffer | None = None,
    colors: Buffer | None = None,
    dynamic: bool = False,
) -> Mesh:
    """Upload geometry you generated yourself to the GPU and return it as a
    `Mesh`, ready to hand to `Mesh3D`. This is the counterpart to the
    `gen_mesh_*` primitives, for shapes that have no primitive form - a voxel
    chunk mesher being the usual case.

    Every array is a 1-D, C-contiguous CPU buffer rather than a list: numpy
    arrays, `array.array`, `memoryview` and `bytes` all work, and the data is
    copied straight out without a per-element Python conversion.

    `vertices` holds 3 floats per vertex, `normals` 3, `texcoords` 2, and
    `colors` 4 bytes (RGBA); each optional attribute must cover every vertex.
    `indices` holds 3 unsigned shorts per triangle, which caps an indexed mesh
    at 65536 vertices - split larger geometry across several meshes. Without
    `indices`, vertices are drawn as consecutive triples.

    Pass `dynamic=True` if the buffers will be rewritten later. Requires an
    initialized window, since the upload needs a GL context.

    Raises:
        ValueError: if an array's length disagrees with the vertex count, or an
            index points past the last vertex.
    """
    ...
def load_texture_from_image(image: Image) -> Texture:
    """Upload `image` to the GPU and return the resulting texture."""
    ...
def measure_text_ex(
    text: str, font_size: float, spacing: float = 1.0, font: Font | None = None
) -> Vector2:
    """Measure the pixel size of `text` rendered with `font` at `font_size`."""
    ...
def load_gui_style(path: str) -> None:
    """Load a raygui style file from `path` and apply it globally."""
    ...

# -- core ---------------------------------------------------------------

class Manager:
    """Provides access to the asset cache, window/input state, and other engine
    services; passed to nodes during init/update/draw."""
    def has_asset(self, name: str) -> bool:
        """Return whether an asset named `name` exists in the cache."""
        ...
    def remove_asset(self, name: str) -> bool:
        """Drop the asset named `name` from the cache, releasing it.

        For a mesh this frees its GPU buffers immediately, so anything still
        drawing it must be detached first. Returns whether `name` existed.
        """
        ...
    @overload
    def set_asset(self, name: str, value: Image) -> None:
        """Store `value` (a Image) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Texture) -> None:
        """Store `value` (a Texture) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Font) -> None:
        """Store `value` (a Font) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Sound) -> None:
        """Store `value` (a Sound) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Music) -> None:
        """Store `value` (a Music) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Mesh) -> None:
        """Store `value` (a Mesh) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Material) -> None:
        """Store `value` (a Material) under `name` in the asset cache."""
        ...
    @overload
    def set_asset(self, name: str, value: Model) -> None:
        """Store `value` (a Model) under `name` in the asset cache."""
        ...
    def get_image_asset(self, name: str) -> Image:
        """Return the image asset."""
        ...
    def get_texture_asset(self, name: str) -> Texture:
        """Return the texture asset."""
        ...
    def get_font_asset(self, name: str) -> Font:
        """Return the font asset."""
        ...
    def get_sound_asset(self, name: str) -> Sound:
        """Return the sound asset."""
        ...
    def get_music_asset(self, name: str) -> Music:
        """Return the music asset."""
        ...
    def get_mesh_asset(self, name: str) -> Mesh:
        """Return the mesh asset."""
        ...
    def get_material_asset(self, name: str) -> Material:
        """Return the material asset."""
        ...
    def get_model_asset(self, name: str) -> Model:
        """Return the model asset."""
        ...
    def close(self) -> None:
        """Close the window and shut down the manager, releasing GPU resources."""
        ...
    def closed(self) -> bool:
        """Return whether the window has been closed."""
        ...
    def set_background_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def get_background_color(self) -> Color:
        """Return the background color."""
        ...
    def get_screen_width(self) -> int:
        """Return the render/screen width in pixels."""
        ...
    def get_screen_height(self) -> int:
        """Return the render/screen height in pixels."""
        ...
    def get_window_width(self) -> int:
        """Return the OS window width in pixels."""
        ...
    def get_window_height(self) -> int:
        """Return the OS window height in pixels."""
        ...
    def get_fps(self) -> int:
        """Return the current frames-per-second."""
        ...
    def is_window_resized(self) -> bool:
        """Return whether the window was resized this frame."""
        ...
    def is_window_focused(self) -> bool:
        """Return whether the window has the keyboard focus."""
        ...
    def set_virtual_size(self, width: int, height: int) -> None:
        """Draw at this small size and scale it up to the window, unsmoothed.

        Positions, the mouse and `get_screen_width` are in its pixels from then
        on. A width of 0 follows the shape of the window; any other gets black
        bars where the shapes differ. A height of 0 turns it off.
        """
        ...
    def set_fine_height(self, lines: int) -> None:
        """Draw the cameras that are `set_fine` with this many lines, behind the rest.

        Positions and the mouse stay in the small picture's pixels. Whatever is
        drawn before the first of these cameras in a frame is lost behind them. 0
        turns it off, and without a virtual size it does nothing.
        """
        ...
    def set_screen_shader(self, shader: Shader) -> None:
        """Scale the small picture up through `shader`, which is kept alive.

        Does nothing without a virtual size. With a fine picture, `uniform
        sampler2D fine` is that and `uniform float fineDrawn` is 1 in frames that
        have one; the shader has to put the two together, as `texture0.rgb +
        fine.rgb * (1.0 - texture0.a)`.
        """
        ...
    def reset_screen_shader(self) -> None:
        """Go back to scaling the picture up as it is."""
        ...
    def save_screenshot(self, path: str) -> None:
        """Save the next finished frame, with everything drawn on it."""
        ...
    def set_target_fps(self, fps: int) -> None:
        """Limit the frames per second from now on; 0 is no limit."""
        ...
    def monitor_names(self) -> list[str]:
        """Return the monitors' names; the index is what `set_monitor` takes."""
        ...
    def set_monitor(self, monitor: int | None) -> None:
        """Choose the monitor that borderless and fullscreen windows cover.

        A window that is one now moves at once; a windowed one is moved where the
        system allows it. With None, or an index there is no monitor for: under
        X11 the monitor the mouse is on and elsewhere the primary one at the
        start, later the one the window is on. Under Wayland the compositor
        chooses.
        """
        ...
    def set_borderless(self, borderless: bool) -> None:
        """Cover the monitor with a borderless window, or go back."""
        ...
    def is_borderless(self) -> bool:
        """Return whether the window is borderless fullscreen."""
        ...
    def set_fullscreen(self, fullscreen: bool) -> None:
        """Take the monitor over (exclusive fullscreen), or go back."""
        ...
    def is_fullscreen(self) -> bool:
        """Return whether the window is in exclusive fullscreen."""
        ...
    def get_graphics_card_name(self) -> str:
        """Return the graphics card's name, or an empty string without a window."""
        ...
    def get_graphics_vendor(self) -> str:
        """Return the graphics card's vendor, or an empty string without a window."""
        ...
    def get_opengl_version(self) -> str:
        """Return the OpenGL version, or an empty string without a window."""
        ...
    def get_key_pressed(self) -> int:
        """Return the key code of the last key pressed this frame, or 0 if none."""
        ...
    def get_char_pressed(self) -> str:
        """Return the character typed this frame, or an empty string if none."""
        ...
    def get_mouse_x(self) -> int:
        """Return the mouse cursor's X position in window coordinates."""
        ...
    def get_mouse_y(self) -> int:
        """Return the mouse cursor's Y position in window coordinates."""
        ...
    def set_mouse_captured(self, captured: bool) -> None:
        """Hide the pointer and keep it in the window, or release it."""
        ...
    def is_mouse_captured(self) -> bool:
        """Return whether the mouse is captured."""
        ...
    def get_mouse_delta(self) -> Vector2:
        """Return the mouse movement since the last frame, in window pixels.

        Zero while the window is not focused.
        """
        ...
    def get_mouse_wheel(self) -> float:
        """Return the notches turned; positive is away from the user."""
        ...
    def is_mouse_button_down(self, button: int) -> bool:
        """Return whether `button` is currently held down."""
        ...
    def is_mouse_button_pressed(self, button: int) -> bool:
        """Return whether `button` was pressed this frame."""
        ...
    def is_mouse_button_released(self, button: int) -> bool:
        """Return whether `button` was released this frame."""
        ...
    def is_key_down(self, key: int) -> bool:
        """Return whether `key` is currently held down."""
        ...
    def is_key_pressed(self, key: int) -> bool:
        """Return whether `key` was pressed this frame."""
        ...
    def is_key_released(self, key: int) -> bool:
        """Return whether `key` was released this frame."""
        ...

class Node:
    """Base class for everything in the scene graph, providing lifecycle hooks and
    parent/child relationships."""
    def __init__(self, name: str = "Node") -> None:
        """Construct a new `Node`."""
        ...
    def init(self, manager: Manager) -> None:
        """Called once before the first update; override to perform setup using
        `manager`."""
        ...
    def update(self, delta_time: float, manager: Manager) -> None:
        """Called every frame with the elapsed `delta_time`; override to update state.
        Called every frame with the elapsed `delta_time`; override to update state."""
        ...
    def draw(self, manager: Manager) -> None:
        """Called every frame after `update`; override to render using `manager`."""
        ...
    def set_position(self, x: float, y: float) -> None:
        """Set the position."""
        ...
    def set_active(self, active: bool) -> None:
        """Set whether this node and its subtree are active (updated and drawn)."""
        ...
    def set_parent(self, parent: Node) -> None:
        """Reparent this node under `parent`.

        The parent is held weakly, so something else must already own it - add
        it to its `Scene`, `Frame` or `Camera3D` first. Passing a node nothing
        else holds raises `RuntimeError` rather than silently leaving this node
        unparented.
        """
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def is_active(self) -> bool:
        """Return True if active, otherwise False."""
        ...
    def get_name(self) -> str:
        """Return this node's name."""
        ...
    def get_parent(self) -> Node | None:
        """Return the parent node, or None if this is a root node."""
        ...

class Event(Node):
    """A `Node` that groups child event handlers/listeners under a common parent."""
    def __init__(self, name: str = "Event") -> None:
        """Construct a new `Event`."""
        ...
    def add(self, child: Node) -> Event:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: Node) -> Event:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...

class WebSocketClient:
    """A client connection to a WebSocket server with async message/open/close
    callbacks."""
    def __init__(self) -> None:
        """Construct a new `WebSocketClient`."""
        ...
    def connect(self, uri: str) -> bool:
        """Connect to the WebSocket server at `uri`. Return True on success."""
        ...
    def disconnect(self) -> None:
        """Close the connection."""
        ...
    def send_message(self, message: str) -> None:
        """Send `message` as a text frame to the server."""
        ...
    def set_message_handler(self, handler: Callable[[str], None]) -> None:
        """Set the callback invoked with each received text message."""
        ...
    def set_open_handler(self, handler: Callable[[], None]) -> None:
        """Set the callback invoked when the connection is established."""
        ...
    def set_close_handler(self, handler: Callable[[], None]) -> None:
        """Set the callback invoked when the connection is closed."""
        ...
    def is_connected(self) -> bool:
        """Return True if connected, otherwise False."""
        ...

# -- scene --------------------------------------------------------------

class Scene(Node):
    """A `Node` representing a distinct screen or state of the application, managed by a
    `SceneManager`."""
    def __init__(self, name: str = "Scene") -> None:
        """Construct a new `Scene`."""
        ...
    def add(self, child: Node) -> Scene:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: Node) -> Scene:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...
    def on_enter(self, manager: Manager) -> None:
        """Called by the `SceneManager` when this scene becomes active."""
        ...
    def on_exit(self, manager: Manager) -> None:
        """Called by the `SceneManager` when this scene is deactivated."""
        ...

class SceneManager(Node):
    """A `Node` that owns a collection of `Scene`s and switches between them."""
    def __init__(self, name: str = "SceneManager") -> None:
        """Construct a new `SceneManager`."""
        ...
    def add(self, scene: Scene) -> SceneManager:
        """Register `scene` under its name and return self for chaining."""
        ...
    def __lshift__(self, scene: Scene) -> SceneManager:
        """Operator alias for `add`; append `scene` and return self for chaining."""
        ...
    def switch_to_scene(self, name: str, manager: Manager) -> None:
        """Switch the active scene to the one registered under `name`."""
        ...
    def get_current_scene(self) -> Scene | None:
        """Return the currently active scene, or None if none is active."""
        ...
    def get_scene(self, name: str) -> Scene | None:
        """Return the registered scene named `name`, or None if not found."""
        ...

# -- objects --------------------------------------------------------------

class GameObject(Node):
    """Base class for renderable/interactive nodes placed within a scene."""
    def __init__(self, name: str = "GameObject") -> None:
        """Construct a new `GameObject`."""
        ...

class Text(GameObject):
    """A `GameObject` that draws a line of styled text."""
    def __init__(
        self,
        text: str,
        x: float,
        y: float,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `Text`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_color(self, color: Color) -> None:
        """Set the color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_color(self) -> Color:
        """Return the color."""
        ...
    def get_font_size(self) -> float:
        """Return the font size."""
        ...

class Button(GameObject):
    """A clickable `GameObject` with background/foreground colors and hover state."""
    def __init__(
        self,
        text: str,
        font_size: float,
        font_spacing: float,
        position: Vector2,
        size: Vector2,
        padding: Padding,
        bg: Color,
        fg: Color,
        bg_hover: Color,
        fg_hover: Color,
        font_name: str = "default",
    ) -> None:
        """Construct a new `Button`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_padding(self, padding: Padding) -> None:
        """Set the padding."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_bg_hover_color(self, color: Color) -> None:
        """Set the background hover color."""
        ...
    def set_fg_hover_color(self, color: Color) -> None:
        """Set the foreground hover color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def get_size(self) -> Vector2:
        """Return how big the button is on screen: its size plus its padding.

        The rectangle that is drawn, hovered and clicked, and the same
        dimensions as `get_bounds`. Not what was passed to `set_size`, which is
        the box the label sits in -- a column laid out with that one stacks
        closer together than it is drawn. `get_padding` recovers it.
        """
        ...
    def get_padding(self) -> Padding:
        """Return the space kept around the button's label."""
        ...
    def is_hovered(self) -> bool:
        """Return True if hovered, otherwise False."""
        ...
    def is_clicked(self) -> bool:
        """Return True if clicked, otherwise False."""
        ...
    def on_update(
        self, callback: Callable[[float, Button, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_hover(self, callback: Callable[[Button, Manager], None]) -> None:
        """Register a callback invoked when it is hovered."""
        ...
    def on_click(self, callback: Callable[[Button, Manager], None]) -> None:
        """Register a callback invoked when it is clicked."""
        ...

class Input(Button):
    """A `Button` variant that accepts and displays typed text input."""
    def __init__(
        self,
        placeholder: str,
        font_size: float,
        font_spacing: float,
        position: Vector2,
        size: Vector2,
        padding: Padding,
        bg: Color,
        fg: Color,
        bg_hover: Color,
        fg_hover: Color,
        cursor_blink_time: float = 0.5,
        font_name: str = "default",
    ) -> None:
        """Construct a new `Input`."""
        ...
    def set_content(self, content: str) -> None:
        """Set the content text."""
        ...
    def set_focused(self, focused: bool) -> None:
        """Set the focused."""
        ...
    def get_content(self) -> str:
        """Return the content text."""
        ...
    def is_focused(self) -> bool:
        """Return True if focused, otherwise False."""
        ...
    def on_focus(self, callback: Callable[[Input, Manager], None]) -> None:
        """Register a callback invoked when it gains focus."""
        ...
    def on_blur(self, callback: Callable[[Input, Manager], None]) -> None:
        """Register a callback invoked when it loses focus."""
        ...

class CheckBox(GameObject):
    """A `GameObject` presenting a labeled boolean checkbox control."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        checked: bool = False,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `CheckBox`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_checked(self, checked: bool) -> None:
        """Set the checked."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def is_checked(self) -> bool:
        """Return True if checked, otherwise False."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[CheckBox, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class Toggle(GameObject):
    """A `GameObject` presenting a labeled on/off toggle control."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        active: bool = False,
        bg: Color = ...,
        fg: Color = ...,
        bg_active: Color = ...,
        fg_active: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `Toggle`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_active(self, active: bool) -> None:
        """Set the active."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_bg_active_color(self, color: Color) -> None:
        """Set the background active color."""
        ...
    def set_fg_active_color(self, color: Color) -> None:
        """Set the foreground active color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def is_active(self) -> bool:
        """Return True if active, otherwise False."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bg_active_color(self) -> Color:
        """Return the background active color."""
        ...
    def get_fg_active_color(self) -> Color:
        """Return the foreground active color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[Toggle, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class Slider(GameObject):
    """A `GameObject` presenting a draggable value slider."""
    def __init__(
        self,
        position: Vector2,
        size: Vector2,
        value: float = 0.0,
        min_value: float = 0.0,
        max_value: float = 1.0,
        bg: Color = ...,
        fg: Color = ...,
        text_left: str = "",
        text_right: str = "",
    ) -> None:
        """Construct a new `Slider`."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_value(self, value: float) -> None:
        """Set the value."""
        ...
    def set_range(self, min_value: float, max_value: float) -> None:
        """Set the allowed minimum and maximum values."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_text_left(self, text: str) -> None:
        """Set the text left."""
        ...
    def set_text_right(self, text: str) -> None:
        """Set the text right."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_value(self) -> float:
        """Return the value."""
        ...
    def get_min_value(self) -> float:
        """Return the minimum value."""
        ...
    def get_max_value(self) -> float:
        """Return the maximum value."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[Slider, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ProgressBar(GameObject):
    """A `GameObject` that visually represents progress toward a value range."""
    def __init__(
        self,
        position: Vector2,
        size: Vector2,
        value: float = 0.0,
        min_value: float = 0.0,
        max_value: float = 1.0,
        bg: Color = ...,
        fg: Color = ...,
        text_left: str = "",
        text_right: str = "",
    ) -> None:
        """Construct a new `ProgressBar`."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_value(self, value: float) -> None:
        """Set the value."""
        ...
    def set_range(self, min_value: float, max_value: float) -> None:
        """Set the allowed minimum and maximum values."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_text_left(self, text: str) -> None:
        """Set the text left."""
        ...
    def set_text_right(self, text: str) -> None:
        """Set the text right."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_value(self) -> float:
        """Return the value."""
        ...
    def get_min_value(self) -> float:
        """Return the minimum value."""
        ...
    def get_max_value(self) -> float:
        """Return the maximum value."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...

class GroupBox(GameObject):
    """A `GameObject` that draws a labeled bordered group container."""
    def __init__(
        self, text: str, position: Vector2, size: Vector2, color: Color = ...
    ) -> None:
        """Construct a new `GroupBox`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_color(self, color: Color) -> None:
        """Set the color."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_color(self) -> Color:
        """Return the color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...

class Line(GameObject):
    """A `GameObject` that draws a horizontal divider line with optional text."""
    def __init__(
        self, position: Vector2, size: Vector2, text: str = "", color: Color = ...
    ) -> None:
        """Construct a new `Line`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_color(self, color: Color) -> None:
        """Set the color."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_color(self) -> Color:
        """Return the color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...

class DummyRec(GameObject):
    """A `GameObject` representing a simple clickable placeholder rectangle."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `DummyRec`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_click(self, callback: Callable[[DummyRec, Manager], None]) -> None:
        """Register a callback invoked when it is clicked."""
        ...

class StatusBar(GameObject):
    """A `GameObject` that draws a single-row status/info bar."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `StatusBar`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_click(self, callback: Callable[[StatusBar, Manager], None]) -> None:
        """Register a callback invoked when it is clicked."""
        ...

class Grid(GameObject):
    """A `GameObject` that draws a subdivided grid, useful for editors/level tools."""
    def __init__(
        self,
        position: Vector2,
        size: Vector2,
        spacing: float = 16.0,
        subdivisions: int = 4,
        color: Color = ...,
    ) -> None:
        """Construct a new `Grid`."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_spacing(self, spacing: float) -> None:
        """Set the spacing."""
        ...
    def set_subdivisions(self, subdivisions: int) -> None:
        """Set the subdivisions."""
        ...
    def set_color(self, color: Color) -> None:
        """Set the color."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_spacing(self) -> float:
        """Return the spacing."""
        ...
    def get_subdivisions(self) -> int:
        """Return the subdivisions."""
        ...
    def get_color(self) -> Color:
        """Return the color."""
        ...
    def get_mouse_cell(self) -> Vector2:
        """Return the grid cell currently under the mouse cursor."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...

class LabelButton(GameObject):
    """A `GameObject` presenting clickable text with no background."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `LabelButton`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_click(self, callback: Callable[[LabelButton, Manager], None]) -> None:
        """Register a callback invoked when it is clicked."""
        ...

class ToggleGroup(GameObject):
    """A `GameObject` presenting a set of mutually exclusive toggle buttons."""
    def __init__(
        self,
        items: list[str],
        position: Vector2,
        size: Vector2,
        active: int = 0,
        bg: Color = ...,
        fg: Color = ...,
        bg_active: Color = ...,
        fg_active: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `ToggleGroup`."""
        ...
    def set_items(self, items: list[str]) -> None:
        """Set the items."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_active(self, active: int) -> None:
        """Set the active."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_bg_active_color(self, color: Color) -> None:
        """Set the background active color."""
        ...
    def set_fg_active_color(self, color: Color) -> None:
        """Set the foreground active color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_items(self) -> list[str]:
        """Return the items."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_active(self) -> int:
        """Return the active."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bg_active_color(self) -> Color:
        """Return the background active color."""
        ...
    def get_fg_active_color(self) -> Color:
        """Return the foreground active color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ToggleGroup, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ToggleSlider(GameObject):
    """A `GameObject` presenting a slider-style control for choosing among a set of
    items."""
    def __init__(
        self,
        items: list[str],
        position: Vector2,
        size: Vector2,
        active: int = 0,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `ToggleSlider`."""
        ...
    def set_items(self, items: list[str]) -> None:
        """Set the items."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_active(self, active: int) -> None:
        """Set the active."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_items(self) -> list[str]:
        """Return the items."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_active(self) -> int:
        """Return the active."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ToggleSlider, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ComboBox(GameObject):
    """A `GameObject` presenting a combo box for selecting one of several items."""
    def __init__(
        self,
        items: list[str],
        position: Vector2,
        size: Vector2,
        active: int = 0,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `ComboBox`."""
        ...
    def set_items(self, items: list[str]) -> None:
        """Set the items."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_active(self, active: int) -> None:
        """Set the active."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_items(self) -> list[str]:
        """Return the items."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_active(self) -> int:
        """Return the active."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ComboBox, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class SliderBar(GameObject):
    """A `GameObject` presenting a slider bar control for a numeric value range."""
    def __init__(
        self,
        position: Vector2,
        size: Vector2,
        value: float = 0.0,
        min_value: float = 0.0,
        max_value: float = 1.0,
        bg: Color = ...,
        fg: Color = ...,
        text_left: str = "",
        text_right: str = "",
    ) -> None:
        """Construct a new `SliderBar`."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_value(self, value: float) -> None:
        """Set the value."""
        ...
    def set_range(self, min_value: float, max_value: float) -> None:
        """Set the allowed minimum and maximum values."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_text_left(self, text: str) -> None:
        """Set the text left."""
        ...
    def set_text_right(self, text: str) -> None:
        """Set the text right."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_value(self) -> float:
        """Return the value."""
        ...
    def get_min_value(self) -> float:
        """Return the minimum value."""
        ...
    def get_max_value(self) -> float:
        """Return the maximum value."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[SliderBar, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class DropdownBox(GameObject):
    """A `GameObject` presenting a collapsible dropdown list of items."""
    def __init__(
        self,
        items: list[str],
        position: Vector2,
        size: Vector2,
        active: int = 0,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `DropdownBox`."""
        ...
    def set_items(self, items: list[str]) -> None:
        """Set the items."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_active(self, active: int) -> None:
        """Set the active."""
        ...
    def set_open(self, open: bool) -> None:
        """Set whether the dropdown list is expanded (open)."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_items(self) -> list[str]:
        """Return the items."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_active(self) -> int:
        """Return the active."""
        ...
    def is_open(self) -> bool:
        """Return True if open, otherwise False."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[DropdownBox, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class Spinner(GameObject):
    """A `GameObject` presenting a numeric spinner control with increment/decrement
    buttons."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        value: int = 0,
        min_value: int = 0,
        max_value: int = 100,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `Spinner`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_value(self, value: int) -> None:
        """Set the value."""
        ...
    def set_range(self, min_value: int, max_value: int) -> None:
        """Set the allowed minimum and maximum values."""
        ...
    def set_edit_mode(self, edit_mode: bool) -> None:
        """Set whether the control is in editable (typing) mode."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_value(self) -> int:
        """Return the value."""
        ...
    def get_min_value(self) -> int:
        """Return the minimum value."""
        ...
    def get_max_value(self) -> int:
        """Return the maximum value."""
        ...
    def is_edit_mode(self) -> bool:
        """Return whether the control is in editable (typing) mode."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[Spinner, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ValueBox(GameObject):
    """A `GameObject` presenting an editable integer value box."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        value: int = 0,
        min_value: int = 0,
        max_value: int = 100,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `ValueBox`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_value(self, value: int) -> None:
        """Set the value."""
        ...
    def set_range(self, min_value: int, max_value: int) -> None:
        """Set the allowed minimum and maximum values."""
        ...
    def set_edit_mode(self, edit_mode: bool) -> None:
        """Set whether the control is in editable (typing) mode."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_value(self) -> int:
        """Return the value."""
        ...
    def get_min_value(self) -> int:
        """Return the minimum value."""
        ...
    def get_max_value(self) -> int:
        """Return the maximum value."""
        ...
    def is_edit_mode(self) -> bool:
        """Return whether the control is in editable (typing) mode."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ValueBox, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ValueBoxFloat(GameObject):
    """A `GameObject` presenting an editable floating-point value box."""
    def __init__(
        self,
        text: str,
        position: Vector2,
        size: Vector2,
        value: float = 0.0,
        bg: Color = ...,
        fg: Color = ...,
        font_name: str = "default",
        font_size: float = 20.0,
        font_spacing: float = 1.0,
    ) -> None:
        """Construct a new `ValueBoxFloat`."""
        ...
    def set_text(self, text: str) -> None:
        """Set the text."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_value(self, value: float) -> None:
        """Set the value."""
        ...
    def set_edit_mode(self, edit_mode: bool) -> None:
        """Set whether the control is in editable (typing) mode."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_font_name(self, font_name: str) -> None:
        """Set the font name."""
        ...
    def set_font_size(self, size: float) -> None:
        """Set the font size."""
        ...
    def set_font_spacing(self, spacing: float) -> None:
        """Set the font spacing."""
        ...
    def get_text(self) -> str:
        """Return the text."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_value(self) -> float:
        """Return the value."""
        ...
    def is_edit_mode(self) -> bool:
        """Return whether the control is in editable (typing) mode."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ValueBoxFloat, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class WindowBox(GameObject):
    """A `GameObject` container that draws a titled window frame around its children."""
    def __init__(
        self,
        title: str,
        position: Vector2,
        size: Vector2,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `WindowBox`."""
        ...
    def add(self, child: GameObject) -> WindowBox:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: GameObject) -> WindowBox:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...
    def set_title(self, title: str) -> None:
        """Set the title."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_title(self) -> str:
        """Return the title."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_close(self, callback: Callable[[WindowBox, Manager], None]) -> None:
        """Register a callback invoked when it is closed."""
        ...

class ScrollPanel(GameObject):
    """A `GameObject` container that clips and scrolls its content within a viewport."""
    def __init__(
        self,
        position: Vector2,
        size: Vector2,
        content: Rectangle,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `ScrollPanel`."""
        ...
    def add(self, child: GameObject) -> ScrollPanel:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: GameObject) -> ScrollPanel:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_content(self, content: Rectangle) -> None:
        """Set the content text."""
        ...
    def set_scroll(self, scroll: Vector2) -> None:
        """Set the scroll."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_content(self) -> Rectangle:
        """Return the content text."""
        ...
    def get_scroll(self) -> Vector2:
        """Return the scroll."""
        ...
    def get_view(self) -> Rectangle:
        """Return the view."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...

class ListView(GameObject):
    """A `GameObject` presenting a scrollable, selectable list of items."""
    def __init__(
        self,
        items: list[str],
        position: Vector2,
        size: Vector2,
        active: int = -1,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `ListView`."""
        ...
    def set_items(self, items: list[str]) -> None:
        """Set the items."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_scroll_index(self, scroll_index: int) -> None:
        """Set the scroll index."""
        ...
    def set_active(self, active: int) -> None:
        """Set the active."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_items(self) -> list[str]:
        """Return the items."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_scroll_index(self) -> int:
        """Return the scroll index."""
        ...
    def get_active(self) -> int:
        """Return the active."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_focus_index(self) -> int:
        """Return the focus index."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ListView, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class TabBar(GameObject):
    """A `GameObject` presenting a horizontally scrollable row of selectable tabs."""
    def __init__(
        self,
        items: list[str],
        position: Vector2,
        size: Vector2,
        active: int = 0,
        bg: Color = ...,
        fg: Color = ...,
        bg_active: Color = ...,
        fg_active: Color = ...,
    ) -> None:
        """Construct a new `TabBar`."""
        ...
    def set_items(self, items: list[str]) -> None:
        """Set the items."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_hscroll(self, hscroll: int) -> None:
        """Set the horizontal scroll."""
        ...
    def set_active(self, active: int) -> None:
        """Set the active."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def set_bg_active_color(self, color: Color) -> None:
        """Set the background active color."""
        ...
    def set_fg_active_color(self, color: Color) -> None:
        """Set the foreground active color."""
        ...
    def get_items(self) -> list[str]:
        """Return the items."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_hscroll(self) -> int:
        """Return the horizontal scroll."""
        ...
    def get_active(self) -> int:
        """Return the active."""
        ...
    def get_focus_index(self) -> int:
        """Return the focus index."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bg_active_color(self) -> Color:
        """Return the background active color."""
        ...
    def get_fg_active_color(self) -> Color:
        """Return the foreground active color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[TabBar, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class MessageBox(GameObject):
    """A `GameObject` presenting a modal message dialog with a title, message, and
    buttons."""
    def __init__(
        self,
        title: str,
        message: str,
        buttons: list[str],
        position: Vector2,
        size: Vector2,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `MessageBox`."""
        ...
    def set_title(self, title: str) -> None:
        """Set the title."""
        ...
    def set_message(self, message: str) -> None:
        """Set the message."""
        ...
    def set_buttons(self, buttons: list[str]) -> None:
        """Set the buttons."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_title(self) -> str:
        """Return the title."""
        ...
    def get_message(self) -> str:
        """Return the message."""
        ...
    def get_buttons(self) -> list[str]:
        """Return the buttons."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_last_button(self) -> int:
        """Return the index of the last button pressed, or -1 if none."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_button(
        self, callback: Callable[[MessageBox, Manager, int], None]
    ) -> None:
        """Register a callback invoked when one of its buttons is pressed."""
        ...

class TextInputBox(GameObject):
    """A `GameObject` presenting a modal dialog with a text entry field and buttons."""
    def __init__(
        self,
        title: str,
        message: str,
        buttons: list[str],
        position: Vector2,
        size: Vector2,
        bg: Color = ...,
        fg: Color = ...,
    ) -> None:
        """Construct a new `TextInputBox`."""
        ...
    def set_title(self, title: str) -> None:
        """Set the title."""
        ...
    def set_message(self, message: str) -> None:
        """Set the message."""
        ...
    def set_content(self, content: str) -> None:
        """Set the content text."""
        ...
    def set_buttons(self, buttons: list[str]) -> None:
        """Set the buttons."""
        ...
    def set_secret_view(self, secret_view: bool) -> None:
        """Set whether typed text is masked (e.g. for password entry)."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def set_bg_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_fg_color(self, color: Color) -> None:
        """Set the foreground color."""
        ...
    def get_title(self) -> str:
        """Return the title."""
        ...
    def get_message(self) -> str:
        """Return the message."""
        ...
    def get_content(self) -> str:
        """Return the content text."""
        ...
    def get_buttons(self) -> list[str]:
        """Return the buttons."""
        ...
    def is_secret_view(self) -> bool:
        """Return whether typed text is masked (e.g. for password entry)."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_last_button(self) -> int:
        """Return the index of the last button pressed, or -1 if none."""
        ...
    def get_bg_color(self) -> Color:
        """Return the background color."""
        ...
    def get_fg_color(self) -> Color:
        """Return the foreground color."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_button(
        self, callback: Callable[[TextInputBox, Manager, int], None]
    ) -> None:
        """Register a callback invoked when one of its buttons is pressed."""
        ...

class ColorPicker(GameObject):
    """A `GameObject` presenting a full color picker (hue/saturation/value + alpha)."""
    def __init__(
        self, position: Vector2, size: Vector2, color: Color = ...
    ) -> None:
        """Construct a new `ColorPicker`."""
        ...
    def set_color(self, color: Color) -> None:
        """Set the color."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def get_color(self) -> Color:
        """Return the color."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ColorPicker, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ColorPanel(GameObject):
    """A `GameObject` presenting a saturation/value color panel for a fixed hue."""
    def __init__(
        self, position: Vector2, size: Vector2, color: Color = ...
    ) -> None:
        """Construct a new `ColorPanel`."""
        ...
    def set_color(self, color: Color) -> None:
        """Set the color."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def get_color(self) -> Color:
        """Return the color."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ColorPanel, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ColorBarAlpha(GameObject):
    """A `GameObject` presenting a draggable alpha channel bar."""
    def __init__(
        self, position: Vector2, size: Vector2, alpha: float = 1.0
    ) -> None:
        """Construct a new `ColorBarAlpha`."""
        ...
    def set_alpha(self, alpha: float) -> None:
        """Set the alpha."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def get_alpha(self) -> float:
        """Return the alpha."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(
        self, callback: Callable[[ColorBarAlpha, Manager], None]
    ) -> None:
        """Register a callback invoked when its value changes."""
        ...

class ColorBarHue(GameObject):
    """A `GameObject` presenting a draggable hue bar."""
    def __init__(self, position: Vector2, size: Vector2, hue: float = 0.0) -> None:
        """Construct a new `ColorBarHue`."""
        ...
    def set_hue(self, hue: float) -> None:
        """Set the hue."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_size(self, size: Vector2) -> None:
        """Set the size."""
        ...
    def get_hue(self) -> float:
        """Return the hue."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_size(self) -> Vector2:
        """Return the size."""
        ...
    def get_bounds(self) -> Rectangle:
        """Return the bounding rectangle used for layout and input hit-testing."""
        ...
    def on_change(self, callback: Callable[[ColorBarHue, Manager], None]) -> None:
        """Register a callback invoked when its value changes."""
        ...

class Sprite(GameObject):
    """A `GameObject` that draws a region of a named texture asset."""
    def __init__(
        self,
        manager: Manager,
        name: str,
        position: Vector2,
        bound: Rectangle,
        tint: Color = ...,
        bg: Color = ...,
    ) -> None:
        """Construct a new `Sprite`."""
        ...
    def set_position(self, position: Vector2) -> None:
        """Set the position."""
        ...
    def set_bound(self, bound: Rectangle) -> None:
        """Set the bound."""
        ...
    def set_tint(self, tint: Color) -> None:
        """Set the tint."""
        ...
    def set_background_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_rotation(self, rotation: float) -> None:
        """Set the rotation."""
        ...
    def set_scale(self, scale: float) -> None:
        """Set the scale."""
        ...
    def get_position(self) -> Vector2:
        """Return the position."""
        ...
    def get_bound(self) -> Rectangle:
        """Return the bound."""
        ...
    def get_tint(self) -> Color:
        """Return the tint."""
        ...
    def get_background_color(self) -> Color:
        """Return the background color."""
        ...
    def get_rotation(self) -> float:
        """Return the rotation."""
        ...
    def get_scale(self) -> float:
        """Return the scale."""
        ...
    def on_update(
        self, callback: Callable[[float, Sprite, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Sprite, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

class Frame(GameObject):
    """A `GameObject` container that clips and positions its children within a
    rectangular region."""
    def __init__(
        self,
        name: str,
        origin: Vector2,
        bound: Rectangle,
        bg: Color = ...,
    ) -> None:
        """Construct a new `Frame`."""
        ...
    def add(self, child: GameObject) -> Frame:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: GameObject) -> Frame:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...
    def set_origin(self, origin: Vector2) -> None:
        """Set the origin."""
        ...
    def set_bound(self, bound: Rectangle) -> None:
        """Set the bound."""
        ...
    def set_background_color(self, color: Color) -> None:
        """Set the background color."""
        ...
    def set_rotation(self, rotation: float) -> None:
        """Set the rotation."""
        ...
    def get_origin(self) -> Vector2:
        """Return the origin."""
        ...
    def get_bound(self) -> Rectangle:
        """Return the bound."""
        ...
    def get_background_color(self) -> Color:
        """Return the background color."""
        ...
    def get_rotation(self) -> float:
        """Return the rotation."""
        ...
    def on_update(
        self, callback: Callable[[float, Frame, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Frame, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

class TileMap(GameObject):
    """A `GameObject` that renders a grid of tiles from a tileset texture."""
    @overload
    def __init__(
        self,
        name: str,
        tiles: list[list[int]],
        tile_width: int,
        tile_height: int,
        tint: Color = ...,
    ) -> None:
        """Construct a new `TileMap`."""
        ...
    @overload
    def __init__(
        self,
        name: str,
        texture_path: str,
        tile_width: int,
        tile_height: int,
        map_width: int,
        map_height: int,
        world_x: float,
        world_y: float,
        randomizer: Callable[[int, int, float, float], int],
        tint: Color = ...,
    ) -> None:
        """Construct a new `TileMap`."""
        ...
    def generate_tiles(self) -> None:
        """(Re)generate the tile layout, e.g. after changing the randomizer function."""
        ...
    def load_texture(self, texture_path: str) -> bool:
        """Load the tileset texture from `texture_path`. Return True on success."""
        ...
    def set_randomizer_function(
        self, randomizer: Callable[[int, int, float, float], int]
    ) -> None:
        """Set the callback used to procedurally choose a tile index for each cell."""
        ...
    def get_tile_at(self, tile_x: int, tile_y: int) -> int:
        """Return the tile index at cell (`tile_x`, `tile_y`)."""
        ...
    def set_tile_at(self, tile_x: int, tile_y: int, tile_index: int) -> None:
        """Set the tile index at cell (`tile_x`, `tile_y`) to `tile_index`."""
        ...
    def get_world_position(self) -> Vector2:
        """Return the map's world-space origin."""
        ...
    def set_world_position(self, x: float, y: float) -> None:
        """Set the map's world-space origin to (`x`, `y`)."""
        ...
    def get_map_size(self) -> Vector2:
        """Return the map size in tiles as a `Vector2`."""
        ...
    def get_texture_tile_count(self) -> Vector2:
        """Return the number of tile columns/rows available in the tileset texture."""
        ...
    def get_total_tile_count(self) -> int:
        """Return the total number of tiles in the map."""
        ...
    def regenerate_area(
        self, start_x: int, start_y: int, width: int, height: int
    ) -> None:
        """Regenerate the tiles within the rectangular area starting at (`start_x`,
        `start_y`) with the given `width`/`height`."""
        ...

# -- 3D objects -----------------------------------------------------------

class Object3D(GameObject):
    """Base class for 3D scene objects with position, rotation, scale, and tint."""
    def __init__(
        self,
        name: str,
        position: Vector3,
        rotation_axis: Vector3 = ...,
        rotation_angle: float = 0.0,
        scale: Vector3 = ...,
        tint: Color = ...,
    ) -> None:
        """Construct a new `Object3D`."""
        ...
    def set_position(self, position: Vector3) -> None:
        """Set the position."""
        ...
    def set_rotation_axis(self, rotation_axis: Vector3) -> None:
        """Set the rotation axis."""
        ...
    def set_rotation_angle(self, rotation_angle: float) -> None:
        """Set the rotation angle."""
        ...
    def set_scale(self, scale: Vector3) -> None:
        """Set the scale."""
        ...
    def set_pivot(self, pivot: Vector3) -> None:
        """Set the local-space point that rotation and scale happen around, and
        that `set_position` places. Defaults to the origin.

        This is what makes jointed animation work without a skeleton: give a
        limb a pivot at its joint, parent it to the torso, and `set_euler`
        swings it about that joint the way a bone would.
        """
        ...
    def set_euler(self, pitch: float, yaw: float, roll: float) -> None:
        """Set the rotation as Euler angles in degrees - `pitch` around X, `yaw`
        around Y, `roll` around Z. Stored as the equivalent axis/angle, so
        `get_rotation_axis` and `get_rotation_angle` stay meaningful.
        """
        ...
    def set_cullable(self, cullable: bool) -> None:
        """Whether a View3D that does not see this object may leave it out. Turn
        it off for what a vertex shader puts somewhere else than its mesh says."""
        ...
    def set_tint(self, tint: Color) -> None:
        """Set the tint."""
        ...
    def get_position(self) -> Vector3:
        """Return the position, relative to the parent `Object3D` if there is
        one (see `get_world_matrix`)."""
        ...
    def get_rotation_axis(self) -> Vector3:
        """Return the rotation axis."""
        ...
    def get_rotation_angle(self) -> float:
        """Return the rotation angle."""
        ...
    def get_scale(self) -> Vector3:
        """Return the scale."""
        ...
    def get_pivot(self) -> Vector3:
        """Return the local-space point rotation and scale happen around."""
        ...
    def get_euler(self) -> Vector3:
        """Return the rotation as Euler angles in degrees (see `set_euler`)."""
        ...
    def get_tint(self) -> Color:
        """Return the tint."""
        ...
    def get_local_matrix(self) -> Matrix:
        """Return this object's own transform - pivot, then scale, then
        rotation, then position - without any parent's contribution."""
        ...
    def get_world_matrix(self) -> Matrix:
        """Return `get_local_matrix` composed with the local matrix of every
        `Object3D` above this one in the node tree. This is the matrix the
        object actually draws with.

        Parenting composes transforms but does not draw: `Node` keeps a parent
        pointer and no child list, so only container nodes (`Camera3D`,
        `Scene`, ...) render their children. Build a limb hierarchy by adding
        every part to the `Camera3D` and calling `set_parent` to say how the
        parts move together.
        """
        ...
    def get_world_position(self) -> Vector3:
        """Return the translation of `get_world_matrix` - where this object
        ends up once its parents are taken into account."""
        ...
    def get_bounding_box(self) -> BoundingBox:
        """Return the axis-aligned world-space box enclosing this object under
        `get_world_matrix`, so it accounts for rotation and any parent."""
        ...
    def check_ray_collision(self, ray: Ray) -> RayCollision:
        """Test `ray` against this object and return the collision result."""
        ...
    def collides_with(self, other: Object3D) -> bool:
        """Return whether this object's bounding box intersects `other`'s."""
        ...

class Cube3D(Object3D):
    """An `Object3D` that draws a solid or wireframe cuboid."""
    def __init__(
        self,
        name: str,
        position: Vector3,
        size: Vector3,
        tint: Color = ...,
        wireframe: bool = False,
        wire_color: Color = ...,
    ) -> None:
        """Construct a new `Cube3D`."""
        ...
    def set_size(self, size: Vector3) -> None:
        """Set the size."""
        ...
    def set_wireframe(self, wireframe: bool) -> None:
        """Set the wireframe."""
        ...
    def set_wire_color(self, wire_color: Color) -> None:
        """Set the wire color."""
        ...
    def get_size(self) -> Vector3:
        """Return the size."""
        ...
    def is_wireframe(self) -> bool:
        """Return True if wireframe, otherwise False."""
        ...
    def get_wire_color(self) -> Color:
        """Return the wire color."""
        ...
    def on_update(
        self, callback: Callable[[float, Cube3D, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Cube3D, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

class Mesh3D(Object3D):
    """An `Object3D` that draws an arbitrary `Mesh`."""
    def __init__(
        self,
        manager: Manager,
        name: str,
        cache_key: str,
        mesh: Mesh,
        position: Vector3,
        rotation_axis: Vector3 = ...,
        rotation_angle: float = 0.0,
        scale: Vector3 = ...,
        tint: Color = ...,
        wireframe: bool = False,
    ) -> None:
        """Construct a new `Mesh3D`."""
        ...
    def set_mesh(self, manager: Manager, cache_key: str, mesh: Mesh) -> None:
        """Replace this object's geometry, unloading whatever it drew before.

        The constructor keeps a cached mesh when its key is already taken, so
        several objects can share one upload. Rebuilding needs the opposite:
        this always replaces the asset under `cache_key` and unloads the mesh it
        displaced, so anything else still drawing that key would be left
        pointing at freed buffers.

        This is what makes editable geometry possible -- a voxel chunk that is
        dug into has to be remeshed.
        """
        ...
    def set_shader(self, shader: Shader) -> None:
        """Draw this object with `shader`. Only this object: the cached material
        it shares with others keeps the default. The node keeps `shader` alive."""
        ...
    def reset_shader(self) -> None:
        """Go back to raylib's default shader."""
        ...
    def set_texture(self, texture: Texture) -> None:
        """Draw this node with `texture`, placed by the mesh's texcoords."""
        ...
    def set_view(self, view: View3D | None) -> None:
        """Draw with the picture of `view` for a texture, like a lens; v = 0 is
        the bottom of the picture."""
        ...
    def reset_texture(self) -> None:
        """Go back to drawing without a texture."""
        ...
    def set_wireframe(self, wireframe: bool) -> None:
        """Set the wireframe."""
        ...
    def is_wireframe(self) -> bool:
        """Return True if wireframe, otherwise False."""
        ...
    def on_update(
        self, callback: Callable[[float, Mesh3D, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Mesh3D, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

class Model3D(Object3D):
    """An `Object3D` that draws a loaded `Model`, with optional skeletal animation
    playback."""
    def __init__(
        self,
        manager: Manager,
        name: str,
        model_path: str,
        position: Vector3,
        rotation_axis: Vector3 = ...,
        rotation_angle: float = 0.0,
        scale: Vector3 = ...,
        tint: Color = ...,
        wireframe: bool = False,
    ) -> None:
        """Construct a new `Model3D`."""
        ...
    def set_wireframe(self, wireframe: bool) -> None:
        """Set the wireframe."""
        ...
    def is_wireframe(self) -> bool:
        """Return True if wireframe, otherwise False."""
        ...
    def load_animations(self, manager: Manager, animation_path: str) -> None:
        """Load animation clips from `animation_path` for this model."""
        ...
    def get_animation_names(self) -> list[str]:
        """Return the names of all loaded animation clips."""
        ...
    def play_animation(
        self, name: str, loop: bool = True, speed: float = 1.0
    ) -> None:
        """Start playing the animation clip `name`."""
        ...
    def crossfade_to(
        self, name: str, duration: float, loop: bool = True, speed: float = 1.0
    ) -> None:
        """Smoothly blend from the current animation into `name` over `duration`
        seconds."""
        ...
    def pause_animation(self) -> None:
        """Pause the currently playing animation."""
        ...
    def resume_animation(self) -> None:
        """Resume a paused animation."""
        ...
    def get_current_animation(self) -> str:
        """Return the name of the currently playing animation."""
        ...
    def is_crossfading(self) -> bool:
        """Return True if crossfading, otherwise False."""
        ...
    def get_blend_factor(self) -> float:
        """Return the current crossfade blend factor, from 0.0 (old) to 1.0 (new)."""
        ...
    def set_animation_fps(self, fps: float) -> None:
        """Set the playback rate, in animation frames per second."""
        ...
    def get_bone_count(self) -> int:
        """Return the number of bones in the model's skeleton."""
        ...
    def get_bone_name(self, index: int) -> str:
        """Return the name of the bone at `index`."""
        ...
    def get_bone_parent(self, index: int) -> int:
        """Return the parent bone index for the bone at `index`, or -1 if it has none.
        Return the parent bone index for the bone at `index`, or -1 if it has none."""
        ...
    def on_update(
        self, callback: Callable[[float, Model3D, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Model3D, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

# raylib's CameraProjection values, for Camera3D's `projection` argument.
# Orthographic is the usual choice for an isometric-looking scene.
CAMERA_PERSPECTIVE: int
CAMERA_ORTHOGRAPHIC: int

# raylib's CameraMode values, for Camera3D's `mode` argument. CAMERA_CUSTOM
# leaves the camera entirely under the game's control; the others let raylib
# drive it from input each frame.
CAMERA_CUSTOM: int
CAMERA_FREE: int
CAMERA_ORBITAL: int
CAMERA_FIRST_PERSON: int
CAMERA_THIRD_PERSON: int

class View3D(GameObject):
    """A second view of the 3D world, from a camera of its own, into a small
    picture of its own: a scope's glass, a mirror, a screen on a wall.

    Add it to a scene, not to a camera, and before the camera that holds its
    lens. Set inactive it costs nothing and keeps its last picture.
    """
    def __init__(
        self, name: str, position: Vector3, target: Vector3, width: int, height: int
    ) -> None: ...
    def show(self, node: GameObject) -> None:
        """Show a Camera3D's children, or else the node itself; held weakly."""
        ...
    def clear_shown(self) -> None: ...
    def set_position(self, position: Vector3) -> None: ...
    def set_target(self, target: Vector3) -> None: ...
    def set_up(self, up: Vector3) -> None: ...
    def set_fovy(self, fovy: float) -> None:
        """The field of view from top to bottom, in degrees: small to enlarge."""
        ...
    def set_size(self, width: int, height: int) -> None: ...
    def set_interval(self, frames: int) -> None:
        """Take a new picture every `frames` frames only."""
        ...
    def set_area(self, area: Rectangle, roundness: float) -> None:
        """Draw the picture on the screen, in the virtual size's pixels; zero
        wide draws none. Roundness 1 is as round as can be."""
        ...
    def set_rim(self, width: float) -> None:
        """Darken the area towards its edge, over this part of its half size."""
        ...
    def set_shift(self, shift: Vector2) -> None:
        """Move the picture by this part of the area, for an eye not in line."""
        ...
    def set_fine(self, fine: bool) -> None: ...
    def get_position(self) -> Vector3: ...
    def get_target(self) -> Vector3: ...
    def get_up(self) -> Vector3: ...
    def get_fovy(self) -> float: ...
    def get_width(self) -> int: ...
    def get_height(self) -> int: ...
    def on_update(self, callback: Callable[[float, View3D, Manager], None]) -> None: ...
    def on_begin(self, callback: Callable[[View3D, Manager], None]) -> None:
        """Called before a picture is taken, to set what differs in it."""
        ...
    def on_end(self, callback: Callable[[View3D, Manager], None]) -> None:
        """Called after it, to set things back."""
        ...

class Camera3D(GameObject):
    """A `GameObject` that defines the 3D viewpoint used to render its children."""
    def __init__(
        self,
        name: str,
        position: Vector3,
        target: Vector3,
        up: Vector3 = ...,
        fovy: float = 45.0,
        projection: int = ...,
        mode: int = ...,
    ) -> None:
        """Construct a new `Camera3D`."""
        ...
    def add(self, child: GameObject) -> Camera3D:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: GameObject) -> Camera3D:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...
    def remove(self, child: GameObject) -> bool:
        """Detach `child` so it is no longer updated or drawn.

        Clears its parent link and drops the camera's reference. Safe to call
        from inside the camera's own update or draw. Returns whether `child`
        was a child of this camera.
        """
        ...
    def child_count(self) -> int:
        """Return how many children the camera holds."""
        ...
    def set_position(self, position: Vector3) -> None:
        """Set the position."""
        ...
    def set_target(self, target: Vector3) -> None:
        """Set the target."""
        ...
    def set_up(self, up: Vector3) -> None:
        """Set the up."""
        ...
    def set_fovy(self, fovy: float) -> None:
        """Set the fovy."""
        ...
    def set_projection(self, projection: int) -> None:
        """Set the projection."""
        ...
    def set_mode(self, mode: int) -> None:
        """Set the mode."""
        ...
    def set_clear_depth(self, clear: bool) -> None:
        """Draw in front of everything drawn earlier in the frame."""
        ...
    def set_fine(self, fine: bool) -> None:
        """Draw into the fine picture, see `Manager.set_fine_height`."""
        ...
    def get_position(self) -> Vector3:
        """Return the position."""
        ...
    def get_target(self) -> Vector3:
        """Return the target."""
        ...
    def get_up(self) -> Vector3:
        """Return the up."""
        ...
    def get_fovy(self) -> float:
        """Return the fovy."""
        ...
    def get_projection(self) -> int:
        """Return the projection."""
        ...
    def get_mode(self) -> int:
        """Return the mode."""
        ...
    def get_view_matrix(self) -> Matrix:
        """Return the camera's current view matrix."""
        ...
    def world_to_screen(self, point: Vector3) -> Vector2:
        """Project a world-space `point` to 2D screen coordinates."""
        ...
    def screen_to_world_ray(self, point: Vector2) -> Ray:
        """Unproject a screen-space `point` into a world-space `Ray`."""
        ...
    def on_update(
        self, callback: Callable[[float, Camera3D, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Camera3D, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

class Camera2D(GameObject):
    """A `GameObject` that defines the 2D viewpoint (offset/target/rotation/zoom) used
    to render its children."""
    def __init__(
        self,
        name: str,
        offset: Vector2,
        target: Vector2,
        rotation: float = 0.0,
        zoom: float = 1.0,
    ) -> None:
        """Construct a new `Camera2D`."""
        ...
    def add(self, child: GameObject) -> Camera2D:
        """Add `child` as a child node and return self for chaining."""
        ...
    def __lshift__(self, child: GameObject) -> Camera2D:
        """Operator alias for `add`; append `child` and return self for chaining."""
        ...
    def set_offset(self, offset: Vector2) -> None:
        """Set the offset."""
        ...
    def set_target(self, target: Vector2) -> None:
        """Set the target."""
        ...
    def set_rotation(self, rotation: float) -> None:
        """Set the rotation."""
        ...
    def set_zoom(self, zoom: float) -> None:
        """Set the zoom."""
        ...
    def get_offset(self) -> Vector2:
        """Return the offset."""
        ...
    def get_target(self) -> Vector2:
        """Return the target."""
        ...
    def get_rotation(self) -> float:
        """Return the rotation."""
        ...
    def get_zoom(self) -> float:
        """Return the zoom."""
        ...
    def get_view_matrix(self) -> Matrix:
        """Return the camera's current view matrix."""
        ...
    def world_to_screen(self, point: Vector2) -> Vector2:
        """Transform a world-space `point` to screen coordinates using this camera."""
        ...
    def screen_to_world(self, point: Vector2) -> Vector2:
        """Transform a screen-space `point` to world coordinates using this camera."""
        ...
    def on_update(
        self, callback: Callable[[float, Camera2D, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...
    def on_draw(self, callback: Callable[[Camera2D, Manager], None]) -> None:
        """Register a callback invoked after the object's default drawing."""
        ...

# -- audio ------------------------------------------------------------

class AudioSource(GameObject):
    """A `GameObject` that plays a one-shot or loopable sound effect."""
    def __init__(
        self,
        manager: Manager,
        name: str,
        sound_path: str,
        volume: float = 1.0,
        pitch: float = 1.0,
        pan: float = 0.0,
    ) -> None:
        """Construct a new `AudioSource`."""
        ...
    def set_voices(self, manager: Manager, count: int) -> None:
        """Let up to `count` plays overlap, apart from other sources of the file.

        0 goes back to sharing playback with them.
        """
        ...
    def play(self) -> None:
        """Start playback from the beginning."""
        ...
    def stop(self) -> None:
        """Stop playback and reset to the beginning."""
        ...
    def pause(self) -> None:
        """Pause playback."""
        ...
    def resume(self) -> None:
        """Resume playback from where it was paused."""
        ...
    def is_playing(self) -> bool:
        """Return True if playing, otherwise False."""
        ...
    def set_volume(self, volume: float) -> None:
        """Set the volume."""
        ...
    def set_pitch(self, pitch: float) -> None:
        """Set the pitch."""
        ...
    def set_pan(self, pan: float) -> None:
        """Set the pan: -1 is left, 0 the middle, 1 right."""
        ...
    def get_volume(self) -> float:
        """Return the volume."""
        ...
    def get_pitch(self) -> float:
        """Return the pitch."""
        ...
    def get_pan(self) -> float:
        """Return the pan."""
        ...
    def place(self, right: float, up: float, ahead: float) -> None:
        """Let the next plays come from a place, in metres from the listener.

        This is for headphones. What is already playing stays where it started,
        so with several voices one source can be heard from several places.
        """
        ...
    def move_to(self, right: float, up: float, ahead: float) -> None:
        """Like `place`, but take along what is playing from a place."""
        ...
    def unplace(self) -> None:
        """Let the next plays be plain stereo again, with the pan."""
        ...
    def is_placed(self) -> bool:
        """Return True if the next play comes from a place."""
        ...
    def set_reference_distance(self, metres: float) -> None:
        """Set up to which distance a placed sound has its full loudness.

        It is 1 by default. Beyond, the loudness halves with every doubling.
        """
        ...
    def get_reference_distance(self) -> float:
        """Return up to which distance a placed sound has its full loudness."""
        ...
    def on_update(
        self, callback: Callable[[float, AudioSource, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...

class MusicPlayer(GameObject):
    """A `GameObject` that streams and plays a music track."""
    def __init__(
        self,
        manager: Manager,
        name: str,
        music_path: str,
        looping: bool = True,
        volume: float = 1.0,
        pitch: float = 1.0,
        pan: float = 0.0,
    ) -> None:
        """Construct a new `MusicPlayer`."""
        ...
    def play(self) -> None:
        """Start playback from the beginning."""
        ...
    def stop(self) -> None:
        """Stop playback and reset to the beginning."""
        ...
    def pause(self) -> None:
        """Pause playback."""
        ...
    def resume(self) -> None:
        """Resume playback from where it was paused."""
        ...
    def is_playing(self) -> bool:
        """Return True if playing, otherwise False."""
        ...
    def set_looping(self, looping: bool) -> None:
        """Set whether the track restarts automatically when it ends."""
        ...
    def is_looping(self) -> bool:
        """Return True if looping, otherwise False."""
        ...
    def set_volume(self, volume: float) -> None:
        """Set the volume."""
        ...
    def set_pitch(self, pitch: float) -> None:
        """Set the pitch."""
        ...
    def set_pan(self, pan: float) -> None:
        """Set the pan: -1 is left, 0 the middle, 1 right."""
        ...
    def get_volume(self) -> float:
        """Return the volume."""
        ...
    def get_pitch(self) -> float:
        """Return the pitch."""
        ...
    def get_pan(self) -> float:
        """Return the pan."""
        ...
    def get_time_played(self) -> float:
        """Return the elapsed playback time, in seconds."""
        ...
    def get_time_length(self) -> float:
        """Return the total track length, in seconds."""
        ...
    def on_update(
        self, callback: Callable[[float, MusicPlayer, Manager], None]
    ) -> None:
        """Register a callback invoked every frame with the elapsed delta time."""
        ...

# -- app --------------------------------------------------------------

class App:
    """The application entry point; owns the window, main loop, event bus, and scene
    manager."""
    def __init__(
        self,
        title: str,
        width: int,
        height: int,
        fps: int,
        fullscreen: bool = False,
        resizable: bool = False,
    ) -> None:
        """Construct a new `App`."""
        ...
    def get_event(self) -> Event:
        """Return the root `Event` node used for global event handling."""
        ...
    def get_scene_manager(self) -> SceneManager:
        """Return the application's `SceneManager`."""
        ...
    def init(self) -> None:
        """Initialize the window and engine subsystems; call before `run`."""
        ...
    def run(self) -> None:
        """Run the main loop until the window is closed."""
        ...
    def get_manager(self) -> Manager:
        """Return the `Manager` instance used to interact with engine services."""
        ...

# -- logger --------------------------------------------------------------

def log_info(message: str) -> None:
    """Log an informational message."""
    ...
def log_warning(message: str) -> None:
    """Log a warning message."""
    ...
def log_error(message: str) -> None:
    """Log an error message."""
    ...
def log_debug(message: str) -> None:
    """Log a debug message."""
    ...

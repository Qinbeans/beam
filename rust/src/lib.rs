//! Rust bindings for the beam game engine.
//!
//! ```no_run
//! use beam::{App, Scene, Text};
//!
//! # fn main() -> Result<(), beam::Error> {
//! let app = App::new("my game", 640, 360, 60)?;
//!
//! let scene = Scene::new("hello");
//! scene.add(&Text::new("Hello from Rust", 20.0, 100.0));
//!
//! let scenes = app.get_scene_manager();
//! scenes.add(&scene);
//! scenes.switch_to_scene("hello", &app.get_manager());
//! app.init();
//! app.run();
//! # Ok(()) }
//! ```
//!
//! The names are those of the Python bindings, with these differences:
//!
//! - Python's subclasses of `Scene` and `Node` are implementations of
//!   [`SceneBehavior`] and [`NodeBehavior`].
//! - Constructors take only what is required. Optional settings have setters.
//! - Loading returns a [`Result`]. A mistake such as drawing without a window
//!   panics.
//! - Nodes are [handles](NodeClass), and cannot leave their thread.
//! - A panic in a callback passes through the engine and comes out of the call
//!   that led to it, usually [`App::run`].

mod app;
mod assets;
mod ffi;
mod manager;
mod node;
// The shim's function names contain those of the C++ classes.
#[allow(non_snake_case)]
mod objects;
mod types;
mod websocket;

pub use app::App;
pub use assets::{
    Asset, Font, Image, Material, Mesh, MeshData, Model, Music, Shader, Sound, Texture,
    gen_mesh_cone, gen_mesh_cube, gen_mesh_cylinder, gen_mesh_plane, gen_mesh_sphere,
    gen_mesh_torus, load_font, load_gui_style, load_image, load_image_from_screen,
    load_material_default, load_model, load_music, load_shader, load_shader_from_memory,
    load_sound, load_texture, load_texture_from_image, measure_text_ex, upload_mesh,
};
pub use ffi::Error;
pub use manager::{AssetRef, Manager};
pub use node::{Event, Node, NodeBehavior, NodeClass, Scene, SceneBehavior, SceneManager};
pub use objects::*;
pub use types::*;
pub use websocket::WebSocketClient;

/// For [`Camera3D::set_projection`].
pub const CAMERA_PERSPECTIVE: i32 = 0;
pub const CAMERA_ORTHOGRAPHIC: i32 = 1;

/// For [`Camera3D::set_mode`]: the camera only moves when told to.
pub const CAMERA_CUSTOM: i32 = 0;
pub const CAMERA_FREE: i32 = 1;
pub const CAMERA_ORBITAL: i32 = 2;
pub const CAMERA_FIRST_PERSON: i32 = 3;
pub const CAMERA_THIRD_PERSON: i32 = 4;

unsafe extern "C" {
    fn beam_log(level: i32, message: ffi::Str);
}

pub fn log_debug(message: &str) {
    unsafe { beam_log(0, ffi::Str::new(message)) }
}

pub fn log_info(message: &str) {
    unsafe { beam_log(1, ffi::Str::new(message)) }
}

pub fn log_warning(message: &str) {
    unsafe { beam_log(2, ffi::Str::new(message)) }
}

pub fn log_error(message: &str) {
    unsafe { beam_log(3, ffi::Str::new(message)) }
}

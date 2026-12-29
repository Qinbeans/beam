//! Images, textures, meshes and the like, and the functions that load them.

use crate::ffi::{CppString, Error, ManagerPtr, Str, attempt, fetch, take_bytes, try_fetch};
use crate::types::Vector2;

pub(crate) mod raw {
    use super::*;

    /// How an asset type gets in and out of a `Manager`.
    pub trait RawAsset: Sized {
        type Raw;
        fn raw(&self) -> *mut Self::Raw;
        unsafe fn from_raw(raw: *mut Self::Raw) -> Self;
        unsafe fn set(manager: *const ManagerPtr, name: Str, asset: *mut Self::Raw) -> bool;
        unsafe fn get(manager: *const ManagerPtr, name: Str, out: *mut *mut Self::Raw) -> bool;
    }
}
use raw::RawAsset;

/// The types a [`Manager`](crate::Manager) can hold.
pub trait Asset: RawAsset {}

macro_rules! assets {
    ($($(#[$meta:meta])* $name:ident($raw:ident, $free:ident, $set:ident, $get:ident) {
        $($(#[$getter_meta:meta])* $getter:ident => $ffi:ident -> $ret:ty;)*
    })*) => {
        unsafe extern "C" {$(
            fn $free(this: *mut $raw);
            fn $set(manager: *const ManagerPtr, name: Str, asset: *mut $raw) -> bool;
            fn $get(manager: *const ManagerPtr, name: Str, out: *mut *mut $raw) -> bool;
            $(fn $ffi(this: *const $raw) -> $ret;)*
        )*}
        $(
            #[repr(C)]
            #[doc(hidden)]
            pub struct $raw {
                _opaque: [u8; 0],
            }

            $(#[$meta])*
            #[derive(Debug)]
            pub struct $name(*mut $raw);

            impl $name {
                $($(#[$getter_meta])* pub fn $getter(&self) -> $ret {
                    unsafe { $ffi(self.0) }
                })*
            }

            impl Drop for $name {
                fn drop(&mut self) {
                    unsafe { $free(self.0) }
                }
            }

            impl Asset for $name {}
            impl RawAsset for $name {
                type Raw = $raw;
                fn raw(&self) -> *mut $raw {
                    self.0
                }
                unsafe fn from_raw(raw: *mut $raw) -> Self {
                    Self(raw)
                }
                unsafe fn set(manager: *const ManagerPtr, name: Str, asset: *mut $raw) -> bool {
                    unsafe { $set(manager, name, asset) }
                }
                unsafe fn get(manager: *const ManagerPtr, name: Str, out: *mut *mut $raw) -> bool {
                    unsafe { $get(manager, name, out) }
                }
            }
        )*
    };
}

assets! {
    /// Pixels in main memory.
    Image(RawImage, beam_image_free, beam_image_set, beam_image_get) {
        width => beam_image_width -> i32;
        height => beam_image_height -> i32;
    }
    /// Pixels on the GPU.
    Texture(RawTexture, beam_texture_free, beam_texture_set, beam_texture_get) {
        width => beam_texture_width -> i32;
        height => beam_texture_height -> i32;
    }
    /// A font. Text nodes look theirs up in the manager by name.
    Font(RawFont, beam_font_free, beam_font_set, beam_font_get) {
        base_size => beam_font_base_size -> i32;
        glyph_count => beam_font_glyph_count -> i32;
    }
    /// A sound held in memory.
    Sound(RawSound, beam_sound_free, beam_sound_set, beam_sound_get) {
        frame_count => beam_sound_frame_count -> u32;
    }
    /// Music streamed from its file.
    Music(RawMusic, beam_music_free, beam_music_set, beam_music_get) {
        frame_count => beam_music_frame_count -> u32;
        looping => beam_music_looping -> bool;
    }
    /// Geometry on the GPU.
    Mesh(RawMesh, beam_mesh_free, beam_mesh_set, beam_mesh_get) {
        vertex_count => beam_mesh_vertex_count -> i32;
        triangle_count => beam_mesh_triangle_count -> i32;
    }
    /// How a mesh is shaded.
    Material(RawMaterial, beam_material_free, beam_material_set, beam_material_get) {}
    /// A 3D model: meshes, materials and possibly a skeleton.
    Model(RawModel, beam_model_free, beam_model_set, beam_model_get) {
        mesh_count => beam_model_mesh_count -> i32;
        material_count => beam_model_material_count -> i32;
        bone_count => beam_model_bone_count -> i32;
    }
}

#[repr(C)]
pub struct RawShader {
    _opaque: [u8; 0],
}

unsafe extern "C" {
    fn beam_image_export(this: *const RawImage, path: Str) -> bool;
    fn beam_image_pixels(this: *const RawImage, out: *mut *mut CppString) -> bool;

    fn beam_load_image(path: Str, out: *mut *mut RawImage) -> bool;
    fn beam_load_image_from_screen(out: *mut *mut RawImage) -> bool;
    fn beam_load_texture(path: Str, out: *mut *mut RawTexture) -> bool;
    fn beam_load_texture_from_image(image: *const RawImage, out: *mut *mut RawTexture) -> bool;
    fn beam_load_font(path: Str, out: *mut *mut RawFont) -> bool;
    fn beam_load_sound(path: Str, out: *mut *mut RawSound) -> bool;
    fn beam_load_music(path: Str, out: *mut *mut RawMusic) -> bool;
    fn beam_load_model(path: Str, out: *mut *mut RawModel) -> bool;
    fn beam_load_material_default(out: *mut *mut RawMaterial) -> bool;
    fn beam_load_gui_style(path: Str) -> bool;
    fn beam_gen_mesh(
        shape: i32,
        a: f32,
        b: f32,
        c: f32,
        m: i32,
        n: i32,
        out: *mut *mut RawMesh,
    ) -> bool;
    fn beam_upload_mesh(
        vertex_count: i32,
        triangle_count: i32,
        vertices: *const f32,
        indices: *const u16,
        normals: *const f32,
        texcoords: *const f32,
        colors: *const u8,
        dynamic: bool,
        out: *mut *mut RawMesh,
    ) -> bool;
    fn beam_measure_text(
        text: Str,
        size: f32,
        spacing: f32,
        font: *const RawFont,
        out: *mut Vector2,
    ) -> bool;

    fn beam_shader_load(
        vertex: Str,
        fragment: Str,
        from_memory: bool,
        out: *mut *mut RawShader,
    ) -> bool;
    fn beam_shader_clone(this: *const RawShader) -> *mut RawShader;
    fn beam_shader_free(this: *mut RawShader);
    fn beam_shader_id(this: *const RawShader) -> u32;
    fn beam_shader_location(this: *const RawShader, name: Str, out: *mut i32) -> bool;
    fn beam_shader_set(
        this: *const RawShader,
        location: i32,
        floats: *const f32,
        count: i32,
        integer: i32,
    ) -> bool;
}

impl Image {
    /// The pixels as RGBA, four bytes each, row by row from the top.
    pub fn pixels(&self) -> Result<Vec<u8>, Error> {
        unsafe { Ok(take_bytes(try_fetch(|out| beam_image_pixels(self.0, out))?)) }
    }

    /// Writes the image to a file, in the format its extension names. Returns
    /// whether that worked.
    pub fn export(&self, path: &str) -> bool {
        unsafe { beam_image_export(self.0, Str::new(path)) }
    }
}

/// A compiled GLSL program, for [`Mesh3D::set_shader`](crate::Mesh3D::set_shader).
///
/// Clones are handles to the same program. Uniforms are state of the program:
/// set one and every mesh drawn with it sees the new value. Setting them needs
/// the window to be open and panics otherwise.
#[derive(Debug)]
pub struct Shader(*mut RawShader);

impl Clone for Shader {
    fn clone(&self) -> Self {
        Self(unsafe { beam_shader_clone(self.0) })
    }
}

impl Drop for Shader {
    fn drop(&mut self) {
        unsafe { beam_shader_free(self.0) }
    }
}

impl Shader {
    pub(crate) fn raw(&self) -> *const RawShader {
        self.0
    }

    pub fn id(&self) -> u32 {
        unsafe { beam_shader_id(self.0) }
    }

    /// The location of a uniform, or -1 if the program has none of that name.
    /// Setting location -1 does nothing.
    #[track_caller]
    pub fn get_location(&self, name: &str) -> i32 {
        unsafe { fetch(|out| beam_shader_location(self.0, Str::new(name), out)) }
    }

    #[track_caller]
    pub fn set_int(&self, location: i32, value: i32) {
        crate::ffi::check(unsafe { beam_shader_set(self.0, location, std::ptr::null(), 0, value) });
    }

    #[track_caller]
    fn set_floats(&self, location: i32, values: &[f32]) {
        crate::ffi::check(unsafe {
            beam_shader_set(self.0, location, values.as_ptr(), values.len() as i32, 0)
        });
    }

    #[track_caller]
    pub fn set_float(&self, location: i32, value: f32) {
        self.set_floats(location, &[value]);
    }

    #[track_caller]
    pub fn set_vec2(&self, location: i32, x: f32, y: f32) {
        self.set_floats(location, &[x, y]);
    }

    #[track_caller]
    pub fn set_vec3(&self, location: i32, x: f32, y: f32, z: f32) {
        self.set_floats(location, &[x, y, z]);
    }

    #[track_caller]
    pub fn set_vec4(&self, location: i32, x: f32, y: f32, z: f32, w: f32) {
        self.set_floats(location, &[x, y, z, w]);
    }
}

pub fn load_image(path: &str) -> Result<Image, Error> {
    unsafe { try_fetch(|out| beam_load_image(Str::new(path), out)).map(Image) }
}

/// Reads back what has been drawn so far this frame. Call it while drawing.
///
/// With a virtual size that is the small picture, before the screen shader, or as
/// large as the fine picture in a frame that has one. For
/// the finished frame, see [`Manager::save_screenshot`](crate::Manager::save_screenshot).
pub fn load_image_from_screen() -> Result<Image, Error> {
    unsafe { try_fetch(|out| beam_load_image_from_screen(out)).map(Image) }
}

pub fn load_texture(path: &str) -> Result<Texture, Error> {
    unsafe { try_fetch(|out| beam_load_texture(Str::new(path), out)).map(Texture) }
}

pub fn load_texture_from_image(image: &Image) -> Result<Texture, Error> {
    unsafe { try_fetch(|out| beam_load_texture_from_image(image.0, out)).map(Texture) }
}

pub fn load_font(path: &str) -> Result<Font, Error> {
    unsafe { try_fetch(|out| beam_load_font(Str::new(path), out)).map(Font) }
}

pub fn load_sound(path: &str) -> Result<Sound, Error> {
    unsafe { try_fetch(|out| beam_load_sound(Str::new(path), out)).map(Sound) }
}

pub fn load_music(path: &str) -> Result<Music, Error> {
    unsafe { try_fetch(|out| beam_load_music(Str::new(path), out)).map(Music) }
}

pub fn load_model(path: &str) -> Result<Model, Error> {
    unsafe { try_fetch(|out| beam_load_model(Str::new(path), out)).map(Model) }
}

pub fn load_material_default() -> Result<Material, Error> {
    unsafe { try_fetch(|out| beam_load_material_default(out)).map(Material) }
}

/// Compiles a program from files. raylib's own stage is used for a `None`.
pub fn load_shader(
    vertex_path: Option<&str>,
    fragment_path: Option<&str>,
) -> Result<Shader, Error> {
    let (vertex, fragment) = (Str::optional(vertex_path), Str::optional(fragment_path));
    unsafe { try_fetch(|out| beam_shader_load(vertex, fragment, false, out)).map(Shader) }
}

/// Compiles a program from source. raylib's own stage is used for a `None`.
pub fn load_shader_from_memory(
    vertex_code: Option<&str>,
    fragment_code: Option<&str>,
) -> Result<Shader, Error> {
    let (vertex, fragment) = (Str::optional(vertex_code), Str::optional(fragment_code));
    unsafe { try_fetch(|out| beam_shader_load(vertex, fragment, true, out)).map(Shader) }
}

/// Loads a raygui style file, which applies to every control.
pub fn load_gui_style(path: &str) -> Result<(), Error> {
    attempt(unsafe { beam_load_gui_style(Str::new(path)) })
}

/// The size of `text` when drawn with `font`, or with raylib's default font.
pub fn measure_text_ex(
    text: &str,
    font_size: f32,
    spacing: f32,
    font: Option<&Font>,
) -> Result<Vector2, Error> {
    let font = font.map_or(std::ptr::null(), |font| font.0.cast_const());
    unsafe { try_fetch(|out| beam_measure_text(Str::new(text), font_size, spacing, font, out)) }
}

fn gen_mesh(shape: i32, [a, b, c]: [f32; 3], [m, n]: [i32; 2]) -> Result<Mesh, Error> {
    if m < 1 || n < 1 {
        return Err(Error::new("a mesh needs a positive number of subdivisions"));
    }
    unsafe { try_fetch(|out| beam_gen_mesh(shape, a, b, c, m, n, out)).map(Mesh) }
}

pub fn gen_mesh_cube(width: f32, height: f32, length: f32) -> Result<Mesh, Error> {
    gen_mesh(0, [width, height, length], [1, 1])
}

pub fn gen_mesh_sphere(radius: f32, rings: i32, slices: i32) -> Result<Mesh, Error> {
    gen_mesh(1, [radius, 0.0, 0.0], [rings, slices])
}

pub fn gen_mesh_cylinder(radius: f32, height: f32, slices: i32) -> Result<Mesh, Error> {
    gen_mesh(2, [radius, height, 0.0], [slices, 1])
}

pub fn gen_mesh_cone(radius: f32, height: f32, slices: i32) -> Result<Mesh, Error> {
    gen_mesh(3, [radius, height, 0.0], [slices, 1])
}

pub fn gen_mesh_torus(radius: f32, size: f32, rad_seg: i32, sides: i32) -> Result<Mesh, Error> {
    gen_mesh(4, [radius, size, 0.0], [rad_seg, sides])
}

pub fn gen_mesh_plane(width: f32, length: f32, res_x: i32, res_z: i32) -> Result<Mesh, Error> {
    gen_mesh(5, [width, length, 0.0], [res_x, res_z])
}

/// Geometry for [`upload_mesh`].
#[derive(Clone, Copy, Debug, Default)]
pub struct MeshData<'a> {
    /// `x, y, z` of each vertex.
    pub vertices: &'a [f32],
    /// Three vertex indices per triangle. Without them, every three vertices in
    /// a row are a triangle.
    pub indices: Option<&'a [u16]>,
    /// `x, y, z` for each vertex.
    pub normals: Option<&'a [f32]>,
    /// `u, v` for each vertex.
    pub texcoords: Option<&'a [f32]>,
    /// `r, g, b, a` for each vertex.
    pub colors: Option<&'a [u8]>,
    /// Hint that the buffers will change often.
    pub dynamic: bool,
}

impl MeshData<'_> {
    /// The number of vertices and triangles, if the lengths fit together.
    /// raylib and the GPU would read out of bounds where they do not.
    fn counts(&self) -> Result<(i32, i32), Error> {
        let fail = |message: String| Err(Error::new(message));
        let length = self.vertices.len();
        if length == 0 || length % 3 != 0 {
            return fail(format!(
                "vertices must hold x, y and z for at least one vertex, got {length} values"
            ));
        }
        let vertices = length / 3;
        // raylib counts the bytes of a buffer in an int.
        if vertices > i32::MAX as usize / 12 {
            return fail(format!("{vertices} vertices are too many for one mesh"));
        }
        let attributes = [
            ("normals", self.normals.map(<[_]>::len), 3),
            ("texcoords", self.texcoords.map(<[_]>::len), 2),
            ("colors", self.colors.map(<[_]>::len), 4),
        ];
        for (name, length, components) in attributes {
            let expected = vertices * components;
            if let Some(length) = length.filter(|&length| length != expected) {
                return fail(format!(
                    "{name} must hold {expected} values for {vertices} vertices, got {length}"
                ));
            }
        }
        let Some(indices) = self.indices else {
            if vertices % 3 != 0 {
                return fail(format!(
                    "without indices the vertex count must be a multiple of 3, got {vertices}"
                ));
            }
            return Ok((vertices as i32, (vertices / 3) as i32));
        };
        if indices.is_empty() || indices.len() % 3 != 0 {
            return fail(format!(
                "indices must hold 3 values for at least one triangle, got {}",
                indices.len()
            ));
        }
        if indices.len() > i32::MAX as usize / 2 {
            return fail(format!(
                "{} indices are too many for one mesh",
                indices.len()
            ));
        }
        if vertices > 1 << 16 {
            return fail(format!(
                "an indexed mesh can have at most 65536 vertices, got {vertices}; split it up"
            ));
        }
        if let Some(index) = indices.iter().find(|&&index| index as usize >= vertices) {
            return fail(format!(
                "index {index} is past the last of {vertices} vertices"
            ));
        }
        Ok((vertices as i32, (indices.len() / 3) as i32))
    }
}

/// Uploads geometry of your own making to the GPU.
///
/// ```no_run
/// # fn main() -> Result<(), beam::Error> {
/// let triangle = beam::upload_mesh(&beam::MeshData {
///     vertices: &[0.0, 1.0, 0.0, -1.0, 0.0, 0.0, 1.0, 0.0, 0.0],
///     ..Default::default()
/// })?;
/// # Ok(()) }
/// ```
pub fn upload_mesh(data: &MeshData) -> Result<Mesh, Error> {
    let (vertex_count, triangle_count) = data.counts()?;
    fn pointer<T>(values: Option<&[T]>) -> *const T {
        values.map_or(std::ptr::null(), <[T]>::as_ptr)
    }
    unsafe {
        try_fetch(|out| {
            beam_upload_mesh(
                vertex_count,
                triangle_count,
                data.vertices.as_ptr(),
                pointer(data.indices),
                pointer(data.normals),
                pointer(data.texcoords),
                pointer(data.colors),
                data.dynamic,
                out,
            )
        })
        .map(Mesh)
    }
}

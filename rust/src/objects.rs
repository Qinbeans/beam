//! The object classes. Most of this is generated from objects.api by build.rs;
//! below it is what needs more care than a plain forward.

use crate::assets::raw::RawAsset;
use crate::assets::{Mesh, RawMesh, RawShader, Shader};
use crate::ffi::{
    CppString, CppStrings, Error, ManagerPtr, NodePtr, RawCallback, RawRandomizer, Str, attempt,
    check, fetch, take_string, take_strings, try_fetch,
};
use crate::manager::Manager;
use crate::node::{Node, NodeClass, node_class};
use crate::types::*;

include!(concat!(env!("OUT_DIR"), "/objects.rs"));

unsafe extern "C" {
    fn beam_Sprite_new(
        manager: *const ManagerPtr,
        name: Str,
        position: Vector2,
        bound: Rectangle,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_TileMap_new(
        name: Str,
        tiles: *const i32,
        columns: usize,
        rows: usize,
        tile_width: i32,
        tile_height: i32,
        tint: Color,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_TileMap_generate(
        name: Str,
        texture: Str,
        tile_width: i32,
        tile_height: i32,
        map_width: i32,
        map_height: i32,
        world_x: f32,
        world_y: f32,
        randomizer: RawRandomizer,
        tint: Color,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_TileMap_set_randomizer(this: *const NodePtr, randomizer: RawRandomizer) -> bool;
    fn beam_TileMap_load_texture(this: *const NodePtr, path: Str, out: *mut bool) -> bool;
    fn beam_Mesh3D_new(
        manager: *const ManagerPtr,
        name: Str,
        key: Str,
        mesh: *mut RawMesh,
        position: Vector3,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_Mesh3D_set_mesh(
        this: *const NodePtr,
        manager: *const ManagerPtr,
        key: Str,
        mesh: *mut RawMesh,
    ) -> bool;
    fn beam_Mesh3D_use_mesh(this: *const NodePtr, manager: *const ManagerPtr, key: Str) -> bool;
    fn beam_Mesh3D_set_texture(this: *const NodePtr, manager: *const ManagerPtr, name: Str)
    -> bool;
    fn beam_Mesh3D_reset_texture(this: *const NodePtr);
    fn beam_AudioSource_set_voices(
        this: *const NodePtr,
        manager: *const ManagerPtr,
        count: i32,
    ) -> bool;
    fn beam_Mesh3D_set_shader(this: *const NodePtr, shader: *const RawShader) -> bool;
    fn beam_Model3D_new(
        manager: *const ManagerPtr,
        name: Str,
        path: Str,
        position: Vector3,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_Model3D_load_animations(
        this: *const NodePtr,
        manager: *const ManagerPtr,
        path: Str,
    ) -> bool;
    fn beam_AudioSource_new(
        manager: *const ManagerPtr,
        name: Str,
        path: Str,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_MusicPlayer_new(
        manager: *const ManagerPtr,
        name: Str,
        path: Str,
        out: *mut *mut NodePtr,
    ) -> bool;
    fn beam_Mesh3D_set_view(this: *const NodePtr, view: *const NodePtr) -> bool;
    fn beam_View3D_show(this: *const NodePtr, node: *const NodePtr) -> bool;
    fn beam_View3D_clear_shown(this: *const NodePtr);
    fn beam_Camera3D_remove(this: *const NodePtr, child: *const NodePtr, out: *mut bool) -> bool;
}

impl Sprite {
    /// Cuts `bound` out of the [`Image`](crate::Image) asset named `textureMap`,
    /// which has to be there already. Sprites of the same name share one cut.
    pub fn new(
        manager: &Manager,
        name: &str,
        position: Vector2,
        bound: Rectangle,
    ) -> Result<Self, Error> {
        unsafe {
            try_fetch(|out| beam_Sprite_new(manager.raw(), Str::new(name), position, bound, out))
                .map(|raw| Self::from_raw(raw))
        }
    }
}

impl TileMap {
    /// A map with the given tile indices, row by row. It draws nothing until it
    /// has a texture, see [`load_texture`](Self::load_texture).
    ///
    /// # Panics
    /// If the rows are not all of the same length.
    #[track_caller]
    pub fn new(
        name: &str,
        tiles: &[impl AsRef<[i32]>],
        tile_width: i32,
        tile_height: i32,
        tint: Color,
    ) -> Self {
        let columns = tiles.first().map_or(0, |row| row.as_ref().len());
        assert!(
            tiles.iter().all(|row| row.as_ref().len() == columns),
            "the rows of a TileMap must all have the same length"
        );
        let flat: Vec<i32> = tiles.iter().flat_map(|row| row.as_ref()).copied().collect();
        unsafe {
            Self::from_raw(fetch(|out| {
                beam_TileMap_new(
                    Str::new(name),
                    flat.as_ptr(),
                    columns,
                    tiles.len(),
                    tile_width,
                    tile_height,
                    tint,
                    out,
                )
            }))
        }
    }

    /// A map whose tiles are chosen by `randomizer`, which is passed the tile's
    /// column and row and its position in the world.
    #[track_caller]
    #[allow(clippy::too_many_arguments)]
    pub fn generate(
        name: &str,
        texture_path: &str,
        tile_size: (i32, i32),
        map_size: (i32, i32),
        world_position: Vector2,
        randomizer: impl FnMut(i32, i32, f32, f32) -> i32 + 'static,
        tint: Color,
    ) -> Self {
        unsafe {
            Self::from_raw(fetch(|out| {
                beam_TileMap_generate(
                    Str::new(name),
                    Str::new(texture_path),
                    tile_size.0,
                    tile_size.1,
                    map_size.0,
                    map_size.1,
                    world_position.x,
                    world_position.y,
                    RawRandomizer::new(randomizer),
                    tint,
                    out,
                )
            }))
        }
    }

    /// Sets the function [`generate_tiles`](Self::generate_tiles) and
    /// [`regenerate_area`](Self::regenerate_area) use from now on.
    pub fn set_randomizer_function(
        &self,
        randomizer: impl FnMut(i32, i32, f32, f32) -> i32 + 'static,
    ) {
        check(unsafe { beam_TileMap_set_randomizer(self.raw(), RawRandomizer::new(randomizer)) });
    }

    /// Replaces the texture and returns whether it could be loaded.
    #[track_caller]
    pub fn load_texture(&self, texture_path: &str) -> bool {
        unsafe { fetch(|out| beam_TileMap_load_texture(self.raw(), Str::new(texture_path), out)) }
    }
}

impl Mesh3D {
    /// Places a mesh in the world.
    ///
    /// The manager caches meshes by `cache_key`. If the key is taken, the cached
    /// mesh is used and the given one dropped, so give different shapes
    /// different keys.
    #[track_caller]
    pub fn new(
        manager: &Manager,
        name: &str,
        cache_key: &str,
        mesh: Mesh,
        position: Vector3,
    ) -> Self {
        let (name, key) = (Str::new(name), Str::new(cache_key));
        unsafe {
            Self::from_raw(fetch(|out| {
                beam_Mesh3D_new(manager.raw(), name, key, mesh.raw(), position, out)
            }))
        }
    }

    /// Replaces the geometry: `mesh` takes the place of whatever is cached as
    /// `cache_key`, which is unloaded.
    ///
    /// Fails if another `Mesh3D` is still using that mesh. To rebuild a mesh
    /// again and again, give the node a key of its own.
    pub fn set_mesh(&self, manager: &Manager, cache_key: &str, mesh: Mesh) -> Result<(), Error> {
        attempt(unsafe {
            beam_Mesh3D_set_mesh(self.raw(), manager.raw(), Str::new(cache_key), mesh.raw())
        })
    }

    /// Switches to a mesh that is cached already, for example to cycle through
    /// the frames of an animation. Fails if there is none under that key.
    pub fn use_mesh(&self, manager: &Manager, cache_key: &str) -> Result<(), Error> {
        attempt(unsafe { beam_Mesh3D_use_mesh(self.raw(), manager.raw(), Str::new(cache_key)) })
    }

    /// Draws this node, and no other that shares its mesh, with `shader`. The
    /// node keeps the shader alive.
    #[track_caller]
    pub fn set_shader(&self, shader: &Shader) {
        check(unsafe { beam_Mesh3D_set_shader(self.raw(), shader.raw()) });
    }

    /// Draws this node, and no other that shares its mesh, with the texture the
    /// manager holds under `name`, placed by the mesh's texcoords. A custom
    /// shader sees it as `texture0`. Fails if there is no such texture.
    pub fn set_texture(&self, manager: &Manager, name: &str) -> Result<(), Error> {
        attempt(unsafe { beam_Mesh3D_set_texture(self.raw(), manager.raw(), Str::new(name)) })
    }

    /// Draws this node with the picture of `view` for a texture, like a lens,
    /// placed by the mesh's texcoords with v = 0 at the bottom of the picture.
    /// The node keeps the view; [`reset_texture`](Self::reset_texture) lets go.
    #[track_caller]
    pub fn set_view(&self, view: &View3D) {
        check(unsafe { beam_Mesh3D_set_view(self.raw(), view.raw()) });
    }

    pub fn reset_texture(&self) {
        unsafe { beam_Mesh3D_reset_texture(self.raw()) }
    }

    /// Goes back to raylib's default shader.
    #[track_caller]
    pub fn reset_shader(&self) {
        check(unsafe { beam_Mesh3D_set_shader(self.raw(), std::ptr::null()) });
    }
}

impl Model3D {
    /// Loads a model, or reuses it if this path has been loaded before.
    pub fn new(
        manager: &Manager,
        name: &str,
        model_path: &str,
        position: Vector3,
    ) -> Result<Self, Error> {
        let (name, path) = (Str::new(name), Str::new(model_path));
        unsafe {
            try_fetch(|out| beam_Model3D_new(manager.raw(), name, path, position, out))
                .map(|raw| Self::from_raw(raw))
        }
    }

    /// Loads animation clips, often from the model's own file.
    pub fn load_animations(&self, manager: &Manager, animation_path: &str) -> Result<(), Error> {
        attempt(unsafe {
            beam_Model3D_load_animations(self.raw(), manager.raw(), Str::new(animation_path))
        })
    }
}

impl View3D {
    /// Shows `node` in this view: a `Camera3D`'s children, or else the node
    /// itself. The view does not keep it alive.
    #[track_caller]
    pub fn show(&self, node: &impl AsRef<GameObject>) -> &Self {
        check(unsafe { beam_View3D_show(self.raw(), node.as_ref().raw()) });
        self
    }

    /// Shows nothing any more.
    pub fn clear_shown(&self) {
        unsafe { beam_View3D_clear_shown(self.raw()) }
    }
}

impl Camera3D {
    /// Takes a child out, and returns whether it was one.
    #[track_caller]
    pub fn remove(&self, child: &impl AsRef<GameObject>) -> bool {
        unsafe { fetch(|out| beam_Camera3D_remove(self.raw(), child.as_ref().raw(), out)) }
    }
}

impl AudioSource {
    /// Loads a sound, or reuses it if this path has been loaded before.
    pub fn new(manager: &Manager, name: &str, sound_path: &str) -> Result<Self, Error> {
        let (name, path) = (Str::new(name), Str::new(sound_path));
        unsafe {
            try_fetch(|out| beam_AudioSource_new(manager.raw(), name, path, out))
                .map(|raw| Self::from_raw(raw))
        }
    }

    /// Lets up to `count` plays overlap, instead of each cutting off the last:
    /// gunshots, footsteps. Past that, the oldest is cut off.
    ///
    /// This also stops sharing playback with other sources of the same file,
    /// which otherwise restart each other and share one volume, pitch and pan.
    /// 0 goes back to that. Fails if `manager` is not the one it was made with.
    pub fn set_voices(&self, manager: &Manager, count: i32) -> Result<(), Error> {
        attempt(unsafe { beam_AudioSource_set_voices(self.raw(), manager.raw(), count) })
    }
}

impl MusicPlayer {
    /// Opens a music file. It has to be in the tree to keep playing.
    pub fn new(manager: &Manager, name: &str, music_path: &str) -> Result<Self, Error> {
        let (name, path) = (Str::new(name), Str::new(music_path));
        unsafe {
            try_fetch(|out| beam_MusicPlayer_new(manager.raw(), name, path, out))
                .map(|raw| Self::from_raw(raw))
        }
    }
}

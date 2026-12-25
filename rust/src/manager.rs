//! `Manager`: assets, input and window state.

use std::marker::PhantomData;
use std::ops::Deref;

use crate::assets::Asset;
use crate::ffi::{Error, ManagerPtr, Str, attempt, try_fetch};
use crate::types::Color;

macro_rules! manager_functions {
    ($($(#[$meta:meta])* $name:ident => $ffi:ident($($arg:ident: $ty:ty),*) $(-> $ret:ty)?;)*) => {
        unsafe extern "C" {
            $(fn $ffi(this: *const ManagerPtr $(, $arg: $ty)*) $(-> $ret)?;)*
        }
        impl Manager {
            $($(#[$meta])* pub fn $name(&self $(, $arg: $ty)*) $(-> $ret)? {
                unsafe { $ffi(self.0 $(, $arg)*) }
            })*
        }
    };
}

unsafe extern "C" {
    fn beam_manager_clone(this: *const ManagerPtr) -> *mut ManagerPtr;
    fn beam_manager_free(this: *mut ManagerPtr);
    fn beam_manager_has_asset(this: *const ManagerPtr, name: Str) -> bool;
    fn beam_manager_remove_asset(this: *const ManagerPtr, name: Str) -> bool;
    fn beam_manager_get_char_pressed(this: *const ManagerPtr) -> i32;
}

/// Assets, input and window state. Every callback is passed one; outside of
/// them, get it from [`App::get_manager`](crate::App::get_manager).
///
/// Key and mouse button codes are raylib's.
#[repr(transparent)]
#[derive(Debug)]
pub struct Manager(*mut ManagerPtr);

impl Clone for Manager {
    fn clone(&self) -> Self {
        Self(unsafe { beam_manager_clone(self.0) })
    }
}

impl Drop for Manager {
    fn drop(&mut self) {
        unsafe { beam_manager_free(self.0) }
    }
}

manager_functions! {
    /// Ends the game loop after the current frame.
    close => beam_manager_close();
    closed => beam_manager_closed() -> bool;
    set_background_color => beam_manager_set_background_color(color: Color);
    get_background_color => beam_manager_get_background_color() -> Color;
    get_screen_width => beam_manager_get_screen_width() -> i32;
    get_screen_height => beam_manager_get_screen_height() -> i32;
    /// The width in physical pixels.
    get_window_width => beam_manager_get_window_width() -> i32;
    /// The height in physical pixels.
    get_window_height => beam_manager_get_window_height() -> i32;
    get_fps => beam_manager_get_fps() -> i32;
    is_window_resized => beam_manager_is_window_resized() -> bool;
    /// The next key press in the queue, or 0.
    get_key_pressed => beam_manager_get_key_pressed() -> i32;
    get_mouse_x => beam_manager_get_mouse_x() -> i32;
    get_mouse_y => beam_manager_get_mouse_y() -> i32;
    is_mouse_button_down => beam_manager_is_mouse_button_down(button: i32) -> bool;
    is_mouse_button_pressed => beam_manager_is_mouse_button_pressed(button: i32) -> bool;
    is_mouse_button_released => beam_manager_is_mouse_button_released(button: i32) -> bool;
    is_key_down => beam_manager_is_key_down(key: i32) -> bool;
    is_key_pressed => beam_manager_is_key_pressed(key: i32) -> bool;
    is_key_released => beam_manager_is_key_released(key: i32) -> bool;
}

impl Manager {
    /// # Safety
    /// `raw` must be a manager handle, which is taken over.
    pub(crate) unsafe fn from_raw(raw: *mut ManagerPtr) -> Self {
        Self(raw)
    }

    pub(crate) fn raw(&self) -> *const ManagerPtr {
        self.0
    }

    /// The next typed character in the queue.
    pub fn get_char_pressed(&self) -> Option<char> {
        let code = unsafe { beam_manager_get_char_pressed(self.0) };
        char::from_u32(code as u32).filter(|&c| c != '\0')
    }

    pub fn has_asset(&self, name: &str) -> bool {
        unsafe { beam_manager_has_asset(self.0, Str::new(name)) }
    }

    /// Hands an asset over to the manager. Fails if the name is taken: replacing
    /// an asset destroys the old one, which nodes may be using.
    pub fn set_asset<A: Asset>(&self, name: &str, asset: A) -> Result<(), Error> {
        attempt(unsafe { A::set(self.0, Str::new(name), asset.raw()) })
    }

    /// Looks up an asset, as in `manager.get_asset::<Texture>("player")`. Fails
    /// if there is none of that name, or it is of another type.
    pub fn get_asset<A: Asset>(&self, name: &str) -> Result<AssetRef<'_, A>, Error> {
        let raw = unsafe { try_fetch(|out| A::get(self.0, Str::new(name), out))? };
        Ok(AssetRef {
            asset: unsafe { A::from_raw(raw) },
            manager: PhantomData,
        })
    }

    /// Destroys an asset, and returns whether there was one.
    ///
    /// Nodes cache what they draw or play here as well: a [`Mesh3D`] under its
    /// cache key plus `Mesh` and `Material`, a [`Model3D`], [`AudioSource`] or
    /// [`MusicPlayer`] under its path plus `Model`, `Sound` or `Music`.
    ///
    /// # Safety
    /// Nothing may use the asset any more. That goes for nodes that were created
    /// from it, whether or not they are in the tree, and for every [`AssetRef`]
    /// to it.
    ///
    /// [`Mesh3D`]: crate::Mesh3D
    /// [`Model3D`]: crate::Model3D
    /// [`AudioSource`]: crate::AudioSource
    /// [`MusicPlayer`]: crate::MusicPlayer
    pub unsafe fn remove_asset(&self, name: &str) -> bool {
        unsafe { beam_manager_remove_asset(self.0, Str::new(name)) }
    }
}

/// An asset that belongs to a [`Manager`].
#[derive(Debug)]
pub struct AssetRef<'a, A> {
    asset: A,
    manager: PhantomData<&'a Manager>,
}

impl<A> Deref for AssetRef<'_, A> {
    type Target = A;
    fn deref(&self) -> &A {
        &self.asset
    }
}

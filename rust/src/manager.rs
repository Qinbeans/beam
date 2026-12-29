//! `Manager`: assets, input and window state.

use std::marker::PhantomData;
use std::ops::Deref;

use crate::assets::{Asset, RawShader, Shader};
use crate::ffi::{
    CppString, CppStrings, Error, ManagerPtr, Str, attempt, check, take_string, take_strings,
    try_fetch,
};
use crate::types::{Color, Vector2};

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
    fn beam_manager_get_graphics_card_name(this: *const ManagerPtr) -> *mut CppString;
    fn beam_manager_get_graphics_vendor(this: *const ManagerPtr) -> *mut CppString;
    fn beam_manager_get_opengl_version(this: *const ManagerPtr) -> *mut CppString;
    fn beam_manager_set_mouse_captured(this: *const ManagerPtr, captured: bool) -> bool;
    fn beam_manager_monitor_names(this: *const ManagerPtr) -> *mut CppStrings;
    fn beam_manager_set_target_fps(this: *const ManagerPtr, fps: i32) -> bool;
    fn beam_manager_set_monitor(this: *const ManagerPtr, monitor: i32) -> bool;
    fn beam_manager_set_borderless(this: *const ManagerPtr, borderless: bool) -> bool;
    fn beam_manager_set_fullscreen(this: *const ManagerPtr, fullscreen: bool) -> bool;
    fn beam_manager_set_virtual_size(this: *const ManagerPtr, width: i32, height: i32) -> bool;
    fn beam_manager_set_fine_height(this: *const ManagerPtr, lines: i32) -> bool;
    fn beam_manager_set_screen_shader(this: *const ManagerPtr, shader: *const RawShader) -> bool;
    fn beam_manager_save_screenshot(this: *const ManagerPtr, path: Str) -> bool;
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
    /// The width of what is drawn to: the virtual size if one is set, see
    /// [`set_virtual_size`](Self::set_virtual_size).
    get_screen_width => beam_manager_get_screen_width() -> i32;
    get_screen_height => beam_manager_get_screen_height() -> i32;
    /// The width in physical pixels.
    get_window_width => beam_manager_get_window_width() -> i32;
    /// The height in physical pixels.
    get_window_height => beam_manager_get_window_height() -> i32;
    get_fps => beam_manager_get_fps() -> i32;
    is_window_resized => beam_manager_is_window_resized() -> bool;
    is_window_focused => beam_manager_is_window_focused() -> bool;
    is_borderless => beam_manager_is_borderless() -> bool;
    is_fullscreen => beam_manager_is_fullscreen() -> bool;
    /// The next key press in the queue, or 0.
    get_key_pressed => beam_manager_get_key_pressed() -> i32;
    get_mouse_x => beam_manager_get_mouse_x() -> i32;
    get_mouse_y => beam_manager_get_mouse_y() -> i32;
    is_mouse_captured => beam_manager_is_mouse_captured() -> bool;
    /// How far the mouse moved since the last frame, in window pixels whatever
    /// the virtual size. Zero while the window is not focused.
    get_mouse_delta => beam_manager_get_mouse_delta() -> Vector2;
    /// Notches turned since the last frame; positive is away from the user.
    get_mouse_wheel => beam_manager_get_mouse_wheel() -> f32;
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

    /// The graphics card's name as the driver words it, for logs and crash
    /// reports. Empty once the window is closed, as are the two below.
    pub fn get_graphics_card_name(&self) -> String {
        unsafe { take_string(beam_manager_get_graphics_card_name(self.0)) }
    }

    pub fn get_graphics_vendor(&self) -> String {
        unsafe { take_string(beam_manager_get_graphics_vendor(self.0)) }
    }

    pub fn get_opengl_version(&self) -> String {
        unsafe { take_string(beam_manager_get_opengl_version(self.0)) }
    }

    /// Hides the mouse pointer and keeps it in the window, to look around with
    /// [`get_mouse_delta`](Self::get_mouse_delta).
    ///
    /// # Panics
    /// If the window is closed, as do the other functions that change it.
    #[track_caller]
    pub fn set_mouse_captured(&self, captured: bool) {
        check(unsafe { beam_manager_set_mouse_captured(self.0, captured) });
    }

    /// Limits the frames per second from now on; 0 is no limit.
    #[track_caller]
    pub fn set_target_fps(&self, fps: i32) {
        check(unsafe { beam_manager_set_target_fps(self.0, fps) });
    }

    /// The monitors' names; the index is what
    /// [`set_monitor`](Self::set_monitor) takes. Empty once the window is
    /// closed.
    pub fn monitor_names(&self) -> Vec<String> {
        unsafe { take_strings(beam_manager_monitor_names(self.0)) }
    }

    /// Chooses the monitor that borderless and fullscreen windows cover. A
    /// window that is one now moves at once; a windowed one is moved where the
    /// system allows it, and the choice applies to what comes later.
    ///
    /// With `None`, or an index there is no monitor for: under X11 the monitor
    /// the mouse is on and elsewhere the primary one at the start, later the one
    /// the window is on. Under Wayland, where a program cannot know either, the
    /// compositor chooses.
    #[track_caller]
    pub fn set_monitor(&self, monitor: Option<usize>) {
        let monitor = monitor.map_or(-1, |m| i32::try_from(m).unwrap_or(i32::MAX));
        check(unsafe { beam_manager_set_monitor(self.0, monitor) });
    }

    /// Covers the monitor with a window without borders, or goes back.
    #[track_caller]
    pub fn set_borderless(&self, borderless: bool) {
        check(unsafe { beam_manager_set_borderless(self.0, borderless) });
    }

    /// Takes the monitor over (exclusive fullscreen), or goes back.
    #[track_caller]
    pub fn set_fullscreen(&self, fullscreen: bool) {
        check(unsafe { beam_manager_set_fullscreen(self.0, fullscreen) });
    }

    /// Draws every frame at this small size and scales it up to the window
    /// without smoothing. Node positions, the mouse position and
    /// [`get_screen_width`](Self::get_screen_width) are in its pixels from then on.
    ///
    /// A width of 0 follows the shape of the window; any other gets black bars
    /// where the window has another shape. A height of 0 turns it off.
    #[track_caller]
    pub fn set_virtual_size(&self, width: i32, height: i32) {
        check(unsafe { beam_manager_set_virtual_size(self.0, width, height) });
    }

    /// Draws the cameras that are [`set_fine`](crate::Camera3D::set_fine) with
    /// this many lines instead of the virtual size's, in a picture of its own
    /// behind everything else. So a world can be sharper than the text and boxes
    /// in front of it. Positions and the mouse stay in the small picture's pixels.
    ///
    /// Whatever is drawn before the first of these cameras in a frame is lost
    /// behind them. 0 turns it off, and without a virtual size it does nothing.
    #[track_caller]
    pub fn set_fine_height(&self, lines: i32) {
        check(unsafe { beam_manager_set_fine_height(self.0, lines) });
    }

    /// Scales the small picture up through `shader`, which is kept alive.
    /// `textureSize(texture0, 0)` is the size of that picture. Does nothing
    /// without a virtual size.
    ///
    /// With a [fine picture](Self::set_fine_height), a `uniform sampler2D fine`
    /// is that and `uniform float fineDrawn` is 1 in frames that have one. The
    /// shader has to put the two together:
    /// `texture0.rgb + fine.rgb * (1.0 - texture0.a)`.
    #[track_caller]
    pub fn set_screen_shader(&self, shader: &Shader) {
        check(unsafe { beam_manager_set_screen_shader(self.0, shader.raw()) });
    }

    #[track_caller]
    pub fn reset_screen_shader(&self) {
        check(unsafe { beam_manager_set_screen_shader(self.0, std::ptr::null()) });
    }

    /// Saves the next finished frame as the window shows it, with everything
    /// drawn on it. The format follows the extension. A failure is only logged.
    #[track_caller]
    pub fn save_screenshot(&self, path: &str) {
        check(unsafe { beam_manager_save_screenshot(self.0, Str::new(path)) });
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

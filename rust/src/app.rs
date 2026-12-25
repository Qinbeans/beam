//! `App`: the window and the game loop.

use crate::ffi::{Error, ManagerPtr, NodePtr, Str, check, try_fetch};
use crate::manager::Manager;
use crate::node::{Event, NodeClass, SceneManager};

#[repr(C)]
struct RawApp {
    _opaque: [u8; 0],
}

unsafe extern "C" {
    fn beam_app_new(
        title: Str,
        width: i32,
        height: i32,
        fps: i32,
        fullscreen: bool,
        resizable: bool,
        out: *mut *mut RawApp,
    ) -> bool;
    fn beam_app_free(this: *mut RawApp);
    fn beam_app_init(this: *mut RawApp) -> bool;
    fn beam_app_run(this: *mut RawApp) -> bool;
    fn beam_app_release(this: *mut RawApp) -> bool;
    fn beam_app_event(this: *const RawApp) -> *mut NodePtr;
    fn beam_app_scenes(this: *const RawApp) -> *mut NodePtr;
    fn beam_app_manager(this: *const RawApp) -> *mut ManagerPtr;
}

/// The window, and the tree of nodes shown in it.
///
/// Everything that draws or loads onto the GPU needs one. There can only be one
/// at a time, and dropping it closes the window.
#[derive(Debug)]
pub struct App(*mut RawApp);

impl Drop for App {
    fn drop(&mut self) {
        unsafe { beam_app_free(self.0) }
    }
}

impl App {
    /// Opens a window. Fails if there is no display, or another `App`.
    pub fn new(title: &str, width: i32, height: i32, fps: i32) -> Result<Self, Error> {
        Self::with_options(title, width, height, fps, false, false)
    }

    /// Opens a window that can be fullscreen or resizable.
    pub fn with_options(
        title: &str,
        width: i32,
        height: i32,
        fps: i32,
        fullscreen: bool,
        resizable: bool,
    ) -> Result<Self, Error> {
        let title = Str::new(title);
        unsafe {
            try_fetch(|out| beam_app_new(title, width, height, fps, fullscreen, resizable, out))
                .map(Self)
        }
    }

    /// The root of the tree. Nodes added here are shown on top of the scenes.
    pub fn get_event(&self) -> Event {
        unsafe { Event::from_raw(beam_app_event(self.0)) }
    }

    pub fn get_scene_manager(&self) -> SceneManager {
        unsafe { SceneManager::from_raw(beam_app_scenes(self.0)) }
    }

    pub fn get_manager(&self) -> Manager {
        unsafe { Manager::from_raw(beam_app_manager(self.0)) }
    }

    /// Initializes every node in the tree.
    #[track_caller]
    pub fn init(&self) {
        check(unsafe { beam_app_init(self.0) });
    }

    /// Runs the game until the window or the [`Manager`] is closed, then empties
    /// the tree as [`release`](Self::release) does.
    ///
    /// A panic in a callback ends the loop and carries on from here.
    #[track_caller]
    pub fn run(&self) {
        check(unsafe { beam_app_run(self.0) });
    }

    /// Drops every node, callback and behavior in the tree. That also frees
    /// nodes whose callbacks hold a handle to the node itself or its parents,
    /// which would otherwise keep each other alive.
    ///
    /// # Panics
    /// If the app is running.
    #[track_caller]
    pub fn release(&self) {
        check(unsafe { beam_app_release(self.0) });
    }
}

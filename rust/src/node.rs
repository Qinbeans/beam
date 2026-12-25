//! `Node` and the nodes that organize others: `Event`, `Scene`, `SceneManager`.

use std::fmt;

use crate::ffi::{ManagerPtr, NodePtr, RawCallback, Str, check, fetch};
use crate::manager::Manager;
use crate::types::Vector2;

unsafe extern "C" {
    fn beam_node_clone(this: *const NodePtr) -> *mut NodePtr;
    fn beam_node_free(this: *mut NodePtr);
    fn beam_node_same(a: *const NodePtr, b: *const NodePtr) -> bool;
    fn beam_node_new(name: Str, behavior: *const RawCallback, out: *mut *mut NodePtr) -> bool;
    fn beam_node_init(this: *const NodePtr, manager: *const ManagerPtr) -> bool;
    fn beam_node_update(this: *const NodePtr, delta: f32, manager: *const ManagerPtr) -> bool;
    fn beam_node_draw(this: *const NodePtr, manager: *const ManagerPtr) -> bool;
    fn beam_node_set_position(this: *const NodePtr, x: f32, y: f32);
    fn beam_node_set_active(this: *const NodePtr, active: bool);
    fn beam_node_set_parent(this: *const NodePtr, parent: *const NodePtr);
    fn beam_node_get_position(this: *const NodePtr) -> Vector2;
    fn beam_node_is_active(this: *const NodePtr) -> bool;
    fn beam_node_get_name(this: *const NodePtr) -> Str;
    fn beam_node_get_parent(this: *const NodePtr) -> *mut NodePtr;

    fn beam_event_is(this: *const NodePtr) -> bool;
    fn beam_event_new(name: Str, out: *mut *mut NodePtr) -> bool;
    fn beam_event_add(this: *const NodePtr, child: *const NodePtr) -> bool;

    fn beam_scene_is(this: *const NodePtr) -> bool;
    fn beam_scene_new(name: Str, behavior: *const RawCallback, out: *mut *mut NodePtr) -> bool;
    fn beam_scene_add(this: *const NodePtr, child: *const NodePtr) -> bool;
    fn beam_scene_init_children(this: *const NodePtr, manager: *const ManagerPtr) -> bool;
    fn beam_scene_update_children(
        this: *const NodePtr,
        delta: f32,
        manager: *const ManagerPtr,
    ) -> bool;
    fn beam_scene_draw_children(this: *const NodePtr, manager: *const ManagerPtr) -> bool;
    fn beam_scene_on_enter(this: *const NodePtr, manager: *const ManagerPtr) -> bool;
    fn beam_scene_on_exit(this: *const NodePtr, manager: *const ManagerPtr) -> bool;

    fn beam_scene_manager_is(this: *const NodePtr) -> bool;
    fn beam_scene_manager_new(name: Str, out: *mut *mut NodePtr) -> bool;
    fn beam_scene_manager_add(this: *const NodePtr, scene: *const NodePtr) -> bool;
    fn beam_scene_manager_switch(
        this: *const NodePtr,
        name: Str,
        manager: *const ManagerPtr,
        out: *mut bool,
    ) -> bool;
    fn beam_scene_manager_current(this: *const NodePtr) -> *mut NodePtr;
    fn beam_scene_manager_find(this: *const NodePtr, name: Str) -> *mut NodePtr;
}

pub(crate) mod sealed {
    pub trait Sealed {}
}

/// Implemented by [`Node`] and every type derived from it.
///
/// A value of one of these types is a handle: cloning it gives another handle
/// to the same node, and the node lives as long as a handle or a parent does.
/// Each type dereferences to the one it is derived from, so a [`Button`] has
/// the methods of [`Node`] too.
///
/// [`Button`]: crate::Button
pub trait NodeClass: sealed::Sealed + AsRef<Node> + Clone + 'static {
    #[doc(hidden)]
    fn is_class_of(node: &Node) -> bool;
    /// # Safety
    /// `raw` must be a handle to a node of this class, which is taken over.
    #[doc(hidden)]
    unsafe fn from_raw(raw: *mut NodePtr) -> Self;
}

/// Declares a node type: a wrapper of its parent's handle.
macro_rules! node_class {
    ($doc:expr, $name:ident, $parent:ident, $is:ident, [$($ancestor:ident),*]) => {
        #[doc = $doc]
        #[derive(Clone, Debug)]
        #[repr(transparent)]
        pub struct $name($parent);

        impl std::ops::Deref for $name {
            type Target = $parent;
            fn deref(&self) -> &$parent {
                &self.0
            }
        }
        $(impl AsRef<$ancestor> for $name {
            fn as_ref(&self) -> &$ancestor {
                self
            }
        })*
        impl crate::node::sealed::Sealed for $name {}
        impl crate::node::NodeClass for $name {
            fn is_class_of(node: &crate::node::Node) -> bool {
                unsafe { $is(node.raw()) }
            }
            unsafe fn from_raw(raw: *mut crate::ffi::NodePtr) -> Self {
                Self(unsafe { <$parent as crate::node::NodeClass>::from_raw(raw) })
            }
        }
    };
}
pub(crate) use node_class;

/// The base of everything in the scene tree.
#[repr(transparent)]
pub struct Node(*mut NodePtr);

impl Clone for Node {
    fn clone(&self) -> Self {
        Self(unsafe { beam_node_clone(self.0) })
    }
}

impl Drop for Node {
    fn drop(&mut self) {
        unsafe { beam_node_free(self.0) }
    }
}

impl fmt::Debug for Node {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_tuple("Node").field(&self.get_name()).finish()
    }
}

/// Whether both are handles to the same node.
impl PartialEq for Node {
    fn eq(&self, other: &Self) -> bool {
        unsafe { beam_node_same(self.0, other.0) }
    }
}

impl Eq for Node {}

impl AsRef<Node> for Node {
    fn as_ref(&self) -> &Node {
        self
    }
}

impl sealed::Sealed for Node {}

impl NodeClass for Node {
    fn is_class_of(_: &Node) -> bool {
        true
    }
    unsafe fn from_raw(raw: *mut NodePtr) -> Self {
        Self(raw)
    }
}

/// What a [`Node`] made with [`Node::with_behavior`] does.
pub trait NodeBehavior: 'static {
    fn init(&mut self, _node: &Node, _manager: &Manager) {}
    fn update(&mut self, _node: &Node, _delta: f32, _manager: &Manager) {}
    fn draw(&mut self, _node: &Node, _manager: &Manager) {}
}

const HOOK_INIT: i32 = 0;
const HOOK_UPDATE: i32 = 1;
const HOOK_DRAW: i32 = 2;
const HOOK_ENTER: i32 = 3;
const HOOK_EXIT: i32 = 4;

impl Node {
    /// A node that does nothing.
    pub fn new(name: &str) -> Self {
        unsafe {
            Self(fetch(|out| {
                beam_node_new(Str::new(name), std::ptr::null(), out)
            }))
        }
    }

    /// A node implemented in Rust.
    pub fn with_behavior(name: &str, mut behavior: impl NodeBehavior) -> Self {
        let hooks = RawCallback::hooks(move |node: &Node, manager, delta, hook| match hook {
            HOOK_INIT => behavior.init(node, manager),
            HOOK_UPDATE => behavior.update(node, delta, manager),
            HOOK_DRAW => behavior.draw(node, manager),
            _ => unreachable!(),
        });
        unsafe { Self(fetch(|out| beam_node_new(Str::new(name), &hooks, out))) }
    }

    pub(crate) fn raw(&self) -> *const NodePtr {
        self.0
    }

    /// This node as a more derived type, if that is what it is.
    pub fn downcast<T: NodeClass>(&self) -> Option<T> {
        T::is_class_of(self).then(|| unsafe { T::from_raw(beam_node_clone(self.0)) })
    }

    /// Initializes the node and its children. [`App::init`](crate::App::init)
    /// does this for the whole tree.
    #[track_caller]
    pub fn init(&self, manager: &Manager) {
        check(unsafe { beam_node_init(self.0, manager.raw()) });
    }

    /// Advances the node by `delta` seconds. The game loop does this.
    #[track_caller]
    pub fn update(&self, delta: f32, manager: &Manager) {
        check(unsafe { beam_node_update(self.0, delta, manager.raw()) });
    }

    /// Draws the node. The game loop does this.
    #[track_caller]
    pub fn draw(&self, manager: &Manager) {
        check(unsafe { beam_node_draw(self.0, manager.raw()) });
    }

    pub fn set_position(&self, x: f32, y: f32) {
        unsafe { beam_node_set_position(self.0, x, y) }
    }

    pub fn set_active(&self, active: bool) {
        unsafe { beam_node_set_active(self.0, active) }
    }

    /// Sets the parent link that 3D transforms follow, without adding this node
    /// to `parent`'s children. The link is weak: it does not keep `parent`
    /// alive, so something else has to.
    pub fn set_parent(&self, parent: &impl AsRef<Node>) {
        unsafe { beam_node_set_parent(self.0, parent.as_ref().0) }
    }

    pub fn get_position(&self) -> Vector2 {
        unsafe { beam_node_get_position(self.0) }
    }

    pub fn is_active(&self) -> bool {
        unsafe { beam_node_is_active(self.0) }
    }

    pub fn get_name(&self) -> String {
        unsafe { beam_node_get_name(self.0).to_string() }
    }

    pub fn get_parent(&self) -> Option<Node> {
        let parent = unsafe { beam_node_get_parent(self.0) };
        (!parent.is_null()).then_some(Node(parent))
    }
}

node_class!(
    "A plain list of nodes, updated and drawn in order.",
    Event,
    Node,
    beam_event_is,
    [Event, Node]
);

impl Event {
    pub fn new(name: &str) -> Self {
        unsafe { Self(Node(fetch(|out| beam_event_new(Str::new(name), out)))) }
    }

    /// Adds a child and returns `self`, so calls can be chained. Added from a
    /// callback while this node is walking its children, the child joins at the
    /// end of that walk.
    #[track_caller]
    pub fn add(&self, child: &impl AsRef<Node>) -> &Self {
        check(unsafe { beam_event_add(self.raw(), child.as_ref().raw()) });
        self
    }
}

/// What a [`Scene`] made with [`Scene::with_behavior`] does.
///
/// `init`, `update` and `draw` replace the engine's versions, which pass the
/// call on to the scene's children. An override that still wants that has to
/// say so, as the default implementations do.
///
/// The behavior is borrowed while one of its methods runs, so calling back into
/// the same scene's `update` and the like from there panics. Switching scenes is
/// fine: that waits until the current update is over.
pub trait SceneBehavior: 'static {
    fn init(&mut self, scene: &Scene, manager: &Manager) {
        scene.init_children(manager);
    }
    fn update(&mut self, scene: &Scene, delta: f32, manager: &Manager) {
        scene.update_children(delta, manager);
    }
    fn draw(&mut self, scene: &Scene, manager: &Manager) {
        scene.draw_children(manager);
    }
    /// The scene has become the current one.
    fn on_enter(&mut self, _scene: &Scene, _manager: &Manager) {}
    /// Another scene is about to become the current one.
    fn on_exit(&mut self, _scene: &Scene, _manager: &Manager) {}
}

node_class!(
    "One screen of a game, shown by a [`SceneManager`].",
    Scene,
    Node,
    beam_scene_is,
    [Scene, Node]
);

impl Scene {
    pub fn new(name: &str) -> Self {
        unsafe {
            Self(Node(fetch(|out| {
                beam_scene_new(Str::new(name), std::ptr::null(), out)
            })))
        }
    }

    /// A scene with its own logic.
    pub fn with_behavior(name: &str, mut behavior: impl SceneBehavior) -> Self {
        let hooks = RawCallback::hooks(move |scene: &Scene, manager, delta, hook| match hook {
            HOOK_INIT => behavior.init(scene, manager),
            HOOK_UPDATE => behavior.update(scene, delta, manager),
            HOOK_DRAW => behavior.draw(scene, manager),
            HOOK_ENTER => behavior.on_enter(scene, manager),
            HOOK_EXIT => behavior.on_exit(scene, manager),
            _ => unreachable!(),
        });
        unsafe {
            Self(Node(fetch(|out| {
                beam_scene_new(Str::new(name), &hooks, out)
            })))
        }
    }

    /// Adds a child and returns `self`, so calls can be chained. Added from a
    /// callback while this node is walking its children, the child joins at the
    /// end of that walk.
    #[track_caller]
    pub fn add(&self, child: &impl AsRef<Node>) -> &Self {
        check(unsafe { beam_scene_add(self.raw(), child.as_ref().raw()) });
        self
    }

    /// Initializes the children, bypassing the scene's [`SceneBehavior`].
    #[track_caller]
    pub fn init_children(&self, manager: &Manager) {
        check(unsafe { beam_scene_init_children(self.raw(), manager.raw()) });
    }

    /// Updates the children, bypassing the scene's [`SceneBehavior`].
    #[track_caller]
    pub fn update_children(&self, delta: f32, manager: &Manager) {
        check(unsafe { beam_scene_update_children(self.raw(), delta, manager.raw()) });
    }

    /// Draws the children, bypassing the scene's [`SceneBehavior`].
    #[track_caller]
    pub fn draw_children(&self, manager: &Manager) {
        check(unsafe { beam_scene_draw_children(self.raw(), manager.raw()) });
    }

    /// Runs [`SceneBehavior::on_enter`]. Switching scenes does this.
    #[track_caller]
    pub fn on_enter(&self, manager: &Manager) {
        check(unsafe { beam_scene_on_enter(self.raw(), manager.raw()) });
    }

    /// Runs [`SceneBehavior::on_exit`]. Switching scenes does this.
    #[track_caller]
    pub fn on_exit(&self, manager: &Manager) {
        check(unsafe { beam_scene_on_exit(self.raw(), manager.raw()) });
    }
}

node_class!(
    "Holds scenes by name and runs the current one.",
    SceneManager,
    Node,
    beam_scene_manager_is,
    [SceneManager, Node]
);

impl SceneManager {
    pub fn new(name: &str) -> Self {
        unsafe {
            Self(Node(fetch(|out| {
                beam_scene_manager_new(Str::new(name), out)
            })))
        }
    }

    /// Adds a scene under its name, replacing any other of that name.
    #[track_caller]
    pub fn add(&self, scene: &Scene) -> &Self {
        check(unsafe { beam_scene_manager_add(self.raw(), scene.raw()) });
        self
    }

    /// Makes the scene called `name` the current one, and returns whether there
    /// is such a scene.
    ///
    /// Called while the scenes are being updated or drawn, the switch happens
    /// once that is done.
    #[track_caller]
    pub fn switch_to_scene(&self, name: &str, manager: &Manager) -> bool {
        unsafe {
            fetch(|out| beam_scene_manager_switch(self.raw(), Str::new(name), manager.raw(), out))
        }
    }

    pub fn get_current_scene(&self) -> Option<Scene> {
        let scene = unsafe { beam_scene_manager_current(self.raw()) };
        (!scene.is_null()).then_some(Scene(Node(scene)))
    }

    pub fn get_scene(&self, name: &str) -> Option<Scene> {
        let scene = unsafe { beam_scene_manager_find(self.raw(), Str::new(name)) };
        (!scene.is_null()).then_some(Scene(Node(scene)))
    }
}

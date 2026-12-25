//! What the C++ shim and the Rust side have in common: strings, errors and
//! callbacks. See shim.cpp for the conventions.

use std::any::Any;
use std::cell::{Cell, RefCell};
use std::ffi::c_void;
use std::fmt;
use std::mem::{ManuallyDrop, MaybeUninit};
use std::panic::{AssertUnwindSafe, catch_unwind, resume_unwind};

use crate::manager::Manager;
use crate::node::NodeClass;

macro_rules! opaque {
    ($($name:ident)*) => {$(
        #[repr(C)]
        pub struct $name {
            _opaque: [u8; 0],
        }
    )*};
}
opaque!(NodePtr ManagerPtr CppString CppStrings);

unsafe extern "C" {
    fn beam_last_error() -> Str;
    fn beam_string_get(string: *const CppString) -> Str;
    fn beam_string_free(string: *mut CppString);
    fn beam_strings_len(strings: *const CppStrings) -> usize;
    fn beam_strings_get(strings: *const CppStrings, index: usize) -> Str;
    fn beam_strings_free(strings: *mut CppStrings);
}

// -- strings ----------------------------------------------------------------

/// A borrowed string on its way through the C interface. The pointer must not
/// outlive the call it is passed to.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Str {
    data: *const u8,
    len: usize,
}

impl Str {
    pub fn new(text: &str) -> Self {
        Self {
            data: text.as_ptr(),
            len: text.len(),
        }
    }

    pub fn optional(text: Option<&str>) -> Self {
        text.map_or(
            Self {
                data: std::ptr::null(),
                len: 0,
            },
            Self::new,
        )
    }

    pub fn list(items: &[impl AsRef<str>]) -> Vec<Self> {
        items.iter().map(|item| Self::new(item.as_ref())).collect()
    }

    /// # Safety
    /// The string must still be alive.
    pub unsafe fn bytes<'a>(self) -> &'a [u8] {
        if self.len == 0 {
            return &[];
        }
        unsafe { std::slice::from_raw_parts(self.data, self.len) }
    }

    /// # Safety
    /// The string must still be alive.
    pub unsafe fn to_string(self) -> String {
        String::from_utf8_lossy(unsafe { self.bytes() }).into_owned()
    }
}

pub unsafe fn take_bytes(string: *mut CppString) -> Vec<u8> {
    unsafe {
        let out = beam_string_get(string).bytes().to_vec();
        beam_string_free(string);
        out
    }
}

pub unsafe fn take_string(string: *mut CppString) -> String {
    unsafe {
        let out = beam_string_get(string).to_string();
        beam_string_free(string);
        out
    }
}

pub unsafe fn take_strings(strings: *mut CppStrings) -> Vec<String> {
    unsafe {
        let out = (0..beam_strings_len(strings))
            .map(|i| beam_strings_get(strings, i).to_string())
            .collect();
        beam_strings_free(strings);
        out
    }
}

// -- errors -----------------------------------------------------------------

/// Something beam could not do, with its explanation.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Error(String);

impl Error {
    pub(crate) fn new(message: impl Into<String>) -> Self {
        Self(message.into())
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for Error {}

thread_local! {
    /// A panic on its way out of a callback, while C++ unwinds.
    static PANIC: Cell<Option<Box<dyn Any + Send>>> = const { Cell::new(None) };
}

/// Turns the result of a shim call into a `Result`, or resumes the panic of the
/// callback that made it fail.
pub fn attempt(ok: bool) -> Result<(), Error> {
    if ok {
        return Ok(());
    }
    if let Some(payload) = PANIC.take() {
        resume_unwind(payload);
    }
    Err(Error(unsafe { beam_last_error().to_string() }))
}

/// For calls that only fail when misused.
#[track_caller]
pub fn check(ok: bool) {
    if let Err(error) = attempt(ok) {
        panic!("beam: {error}");
    }
}

/// Runs a shim call that writes its result through a pointer.
///
/// # Safety
/// `call` must have written to the pointer if it returns true.
pub unsafe fn try_fetch<T>(call: impl FnOnce(*mut T) -> bool) -> Result<T, Error> {
    let mut out = MaybeUninit::uninit();
    attempt(call(out.as_mut_ptr()))?;
    Ok(unsafe { out.assume_init() })
}

/// # Safety
/// As for [`try_fetch`].
#[track_caller]
pub unsafe fn fetch<T>(call: impl FnOnce(*mut T) -> bool) -> T {
    match unsafe { try_fetch(call) } {
        Ok(value) => value,
        Err(error) => panic!("beam: {error}"),
    }
}

// -- callbacks --------------------------------------------------------------

type Call = unsafe extern "C" fn(*mut c_void, *const NodePtr, *const ManagerPtr, f32, i32) -> bool;

/// A boxed closure that C++ owns, calls and eventually drops.
#[repr(C)]
pub struct RawCallback {
    data: *mut c_void,
    call: Call,
    drop: unsafe extern "C" fn(*mut c_void),
}

pub unsafe extern "C" fn drop_box<T>(data: *mut c_void) {
    drop(unsafe { Box::from_raw(data.cast::<T>()) });
}

/// Runs the closure behind `data`. Unwinding into C++ is not allowed, so a panic
/// is put aside for [`attempt`] and reported as `false`.
///
/// # Safety
/// `data` must come from boxing a `RefCell<F>`.
unsafe fn run<F>(data: *mut c_void, body: impl FnOnce(&mut F)) -> bool {
    let cell = unsafe { &*data.cast::<RefCell<F>>() };
    let result = catch_unwind(AssertUnwindSafe(|| {
        body(
            &mut cell
                .try_borrow_mut()
                .expect("a beam callback was entered again while running"),
        );
    }));
    result.map_err(|payload| PANIC.set(Some(payload))).is_ok()
}

/// Lends the handles C++ passed in to `body`, without taking ownership.
unsafe fn lend<T: NodeClass>(
    node: *const NodePtr,
    manager: *const ManagerPtr,
    body: impl FnOnce(&T, &Manager),
) {
    let node = ManuallyDrop::new(unsafe { T::from_raw(node.cast_mut()) });
    let manager = ManuallyDrop::new(unsafe { Manager::from_raw(manager.cast_mut()) });
    body(&node, &manager);
}

impl RawCallback {
    fn boxed<F: 'static>(callback: F, call: Call) -> Self {
        Self {
            data: Box::into_raw(Box::new(RefCell::new(callback))).cast(),
            call,
            drop: drop_box::<RefCell<F>>,
        }
    }

    pub fn event<T: NodeClass, F: FnMut(&T, &Manager) + 'static>(callback: F) -> Self {
        unsafe extern "C" fn call<T: NodeClass, F: FnMut(&T, &Manager)>(
            data: *mut c_void,
            node: *const NodePtr,
            manager: *const ManagerPtr,
            _: f32,
            _: i32,
        ) -> bool {
            unsafe { run::<F>(data, |f| lend(node, manager, f)) }
        }
        Self::boxed(callback, call::<T, F>)
    }

    pub fn update<T: NodeClass, F: FnMut(f32, &T, &Manager) + 'static>(callback: F) -> Self {
        unsafe extern "C" fn call<T: NodeClass, F: FnMut(f32, &T, &Manager)>(
            data: *mut c_void,
            node: *const NodePtr,
            manager: *const ManagerPtr,
            delta: f32,
            _: i32,
        ) -> bool {
            unsafe { run::<F>(data, |f| lend(node, manager, |n, m| f(delta, n, m))) }
        }
        Self::boxed(callback, call::<T, F>)
    }

    pub fn button<T: NodeClass, F: FnMut(&T, &Manager, i32) + 'static>(callback: F) -> Self {
        unsafe extern "C" fn call<T: NodeClass, F: FnMut(&T, &Manager, i32)>(
            data: *mut c_void,
            node: *const NodePtr,
            manager: *const ManagerPtr,
            _: f32,
            index: i32,
        ) -> bool {
            unsafe { run::<F>(data, |f| lend(node, manager, |n, m| f(n, m, index))) }
        }
        Self::boxed(callback, call::<T, F>)
    }

    /// A callback given everything, for behaviors.
    pub fn hooks<T: NodeClass, F: FnMut(&T, &Manager, f32, i32) + 'static>(callback: F) -> Self {
        unsafe extern "C" fn call<T: NodeClass, F: FnMut(&T, &Manager, f32, i32)>(
            data: *mut c_void,
            node: *const NodePtr,
            manager: *const ManagerPtr,
            delta: f32,
            hook: i32,
        ) -> bool {
            unsafe { run::<F>(data, |f| lend(node, manager, |n, m| f(n, m, delta, hook))) }
        }
        Self::boxed(callback, call::<T, F>)
    }
}

/// The closure choosing a [`TileMap`](crate::TileMap)'s tiles.
#[repr(C)]
pub struct RawRandomizer {
    data: *mut c_void,
    call: unsafe extern "C" fn(*mut c_void, i32, i32, f32, f32, *mut i32) -> bool,
    drop: unsafe extern "C" fn(*mut c_void),
}

impl RawRandomizer {
    pub fn new<F: FnMut(i32, i32, f32, f32) -> i32 + 'static>(callback: F) -> Self {
        unsafe extern "C" fn call<F: FnMut(i32, i32, f32, f32) -> i32>(
            data: *mut c_void,
            x: i32,
            y: i32,
            world_x: f32,
            world_y: f32,
            out: *mut i32,
        ) -> bool {
            unsafe { run::<F>(data, |f| *out = f(x, y, world_x, world_y)) }
        }
        Self {
            data: Box::into_raw(Box::new(RefCell::new(callback))).cast(),
            call: call::<F>,
            drop: drop_box::<RefCell<F>>,
        }
    }
}

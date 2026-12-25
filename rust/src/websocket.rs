//! `WebSocketClient`.

use std::ffi::c_void;
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::sync::{Mutex, PoisonError};

use crate::ffi::{Error, Str, attempt, check, drop_box, fetch};

#[repr(C)]
struct RawClient {
    _opaque: [u8; 0],
}

#[repr(C)]
struct RawHandler {
    data: *mut c_void,
    call: unsafe extern "C" fn(*mut c_void, Str),
    drop: unsafe extern "C" fn(*mut c_void),
}

unsafe extern "C" {
    fn beam_websocket_new(out: *mut *mut RawClient) -> bool;
    fn beam_websocket_free(this: *mut RawClient);
    fn beam_websocket_connect(this: *mut RawClient, uri: Str) -> bool;
    fn beam_websocket_disconnect(this: *mut RawClient) -> bool;
    fn beam_websocket_send(this: *mut RawClient, message: Str) -> bool;
    fn beam_websocket_is_connected(this: *const RawClient) -> bool;
    fn beam_websocket_set_handler(this: *mut RawClient, which: i32, handler: RawHandler);
}

const MESSAGE: i32 = 0;
const OPEN: i32 = 1;
const CLOSE: i32 = 2;

/// A WebSocket connection to a server.
///
/// Handlers run on the connection's own thread, which is why they have to be
/// `Send` and cannot touch nodes. Pass what arrives to the game loop through a
/// [channel](std::sync::mpsc) and read that from an update callback.
#[derive(Debug)]
pub struct WebSocketClient(*mut RawClient);

impl Drop for WebSocketClient {
    /// Disconnects, waiting for a handler that is still running.
    fn drop(&mut self) {
        unsafe { beam_websocket_free(self.0) }
    }
}

impl Default for WebSocketClient {
    fn default() -> Self {
        Self::new()
    }
}

impl WebSocketClient {
    pub fn new() -> Self {
        Self(unsafe { fetch(|out| beam_websocket_new(out)) })
    }

    /// Starts connecting to a `ws://` address. `Ok` does not mean that there is
    /// a connection yet: see [`set_open_handler`](Self::set_open_handler) and
    /// [`is_connected`](Self::is_connected).
    ///
    /// A client can do this once. To reconnect, create a new one.
    pub fn connect(&self, uri: &str) -> Result<(), Error> {
        attempt(unsafe { beam_websocket_connect(self.0, Str::new(uri)) })
    }

    pub fn disconnect(&self) {
        check(unsafe { beam_websocket_disconnect(self.0) });
    }

    /// Sends a text message. Without a connection, that is logged and dropped.
    pub fn send_message(&self, message: &str) {
        check(unsafe { beam_websocket_send(self.0, Str::new(message)) });
    }

    pub fn is_connected(&self) -> bool {
        unsafe { beam_websocket_is_connected(self.0) }
    }

    pub fn set_message_handler(&self, handler: impl FnMut(&str) + Send + 'static) {
        self.set_handler(MESSAGE, handler);
    }

    pub fn set_open_handler(&self, mut handler: impl FnMut() + Send + 'static) {
        self.set_handler(OPEN, move |_: &str| handler());
    }

    pub fn set_close_handler(&self, mut handler: impl FnMut() + Send + 'static) {
        self.set_handler(CLOSE, move |_: &str| handler());
    }

    fn set_handler<F: FnMut(&str) + Send + 'static>(&self, which: i32, handler: F) {
        unsafe extern "C" fn call<F: FnMut(&str)>(data: *mut c_void, message: Str) {
            let handler = unsafe { &*data.cast::<Mutex<F>>() };
            // There is nobody on this thread to pass a panic on to. The panic
            // hook has reported it; keep the connection going.
            let _ = catch_unwind(AssertUnwindSafe(|| {
                let text = unsafe { message.to_string() };
                handler.lock().unwrap_or_else(PoisonError::into_inner)(&text);
            }));
        }
        let handler = RawHandler {
            data: Box::into_raw(Box::new(Mutex::new(handler))).cast(),
            call: call::<F>,
            drop: drop_box::<Mutex<F>>,
        };
        unsafe { beam_websocket_set_handler(self.0, which, handler) };
    }
}

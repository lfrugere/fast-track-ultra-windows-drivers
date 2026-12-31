//! Version 1 of the synchronous adapter ABI (see adapter/engine.h).
use std::ffi::c_void;

type Render = unsafe extern "C" fn(*mut c_void, *const u8, *mut u8, usize, u32, u32);

#[repr(C)]
pub struct Hooks {
    version: u32,
    size: u32,
    context: *mut c_void,
    ready: Option<unsafe extern "C" fn(*mut c_void)>,
    should_stop: Option<unsafe extern "C" fn(*mut c_void) -> i32>,
    render: Option<Render>,
}

#[cfg(any(windows, test))]
impl Hooks {
    fn valid(&self) -> bool {
        self.version == 1
            && self.size as usize == size_of::<Self>()
            && !self.context.is_null()
            && self.ready.is_some()
            && self.should_stop.is_some()
            && self.render.is_some()
    }
}

// ABI unit tests must run on clean hosts without libusbK.dll.
#[cfg(all(windows, not(test)))]
mod windows {
    use super::*;
    use std::ffi::c_char;
    use std::{ffi::OsString, os::windows::ffi::OsStringExt};

    /// # Safety
    /// The caller owns a valid UTF-16 path, a full Hooks table and a writable
    /// error buffer until return. Callbacks run on this thread and must not unwind.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn ftu_asio_run_v1(
        device_path: *const u16,
        path_length: usize,
        hooks: *const Hooks,
        error: *mut c_char,
        error_capacity: usize,
    ) -> i32 {
        if device_path.is_null()
            || path_length == 0
            || path_length > 32767
            || hooks.is_null()
            || error.is_null()
            || error_capacity == 0
        {
            return -1;
        }
        unsafe { *error = 0 };
        let result = std::panic::catch_unwind(|| {
            let hooks = unsafe { &*hooks };
            if !hooks.valid() {
                return Err(std::io::Error::other("Incompatible ASIO callback table"));
            }
            let path = OsString::from_wide(unsafe {
                std::slice::from_raw_parts(device_path, path_length)
            });
            let ctx = hooks.context;
            let (ready, stop, render) = (
                hooks.ready.unwrap(),
                hooks.should_stop.unwrap(),
                hooks.render.unwrap(),
            );
            ftu_usb::run(
                &path,
                || unsafe { ready(ctx) },
                || unsafe { stop(ctx) != 0 },
                |input, output, capture, playback| unsafe {
                    render(
                        ctx,
                        input.as_ptr(),
                        output.as_mut_ptr(),
                        output.len(),
                        capture,
                        playback,
                    )
                },
            )
        });
        let detail = match result {
            Ok(Ok(())) => return 0,
            Ok(Err(failure)) => failure.to_string(),
            Err(_) => String::from("Unexpected Rust engine failure"),
        };
        let count = detail.len().min(error_capacity - 1);
        unsafe {
            std::ptr::copy_nonoverlapping(detail.as_ptr(), error.cast(), count);
            *error.add(count) = 0;
        }
        -1
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::mem::offset_of;

    #[test]
    fn x64_callback_layout_matches_adapter() {
        assert_eq!(size_of::<Hooks>(), 40);
        assert_eq!(offset_of!(Hooks, context), 8);
        assert_eq!(offset_of!(Hooks, render), 32);
    }

    #[test]
    fn reject_unknown_version_wrong_size_and_missing_callbacks() {
        unsafe extern "C" fn ready(_: *mut c_void) {}
        unsafe extern "C" fn stop(_: *mut c_void) -> i32 {
            0
        }
        unsafe extern "C" fn render(
            _: *mut c_void,
            _: *const u8,
            _: *mut u8,
            _: usize,
            _: u32,
            _: u32,
        ) {
        }
        let mut hooks = Hooks {
            version: 1,
            size: 40,
            context: std::ptr::dangling_mut::<u8>().cast(),
            ready: Some(ready),
            should_stop: Some(stop),
            render: Some(render),
        };
        assert!(hooks.valid());
        hooks.version = 2;
        assert!(!hooks.valid());
        hooks.version = 1;
        hooks.size = 32;
        assert!(!hooks.valid());
        hooks.size = 40;
        hooks.render = None;
        assert!(!hooks.valid());
    }
}

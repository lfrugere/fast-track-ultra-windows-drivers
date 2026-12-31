//! Windows USB transport. All libusbK calls are confined to this crate.
#![cfg(windows)]
use ftu_audio::{BLOCK_MS, CAPACITY, OUTPUT_LEAD_MS, PACKETS, Packet, STRIDE, prepare_block};
use std::ffi::c_void;
use std::fs::OpenOptions;
use std::io;
use std::os::windows::{fs::OpenOptionsExt, io::AsRawHandle};
use std::ptr::null_mut;

type Handle = *mut c_void;
const IN: u8 = 0x81;
const OUT: u8 = 0x01;

#[repr(C)]
struct SetupPacket {
    kind: u8,
    request: u8,
    value: u16,
    index: u16,
    length: u16,
}

#[repr(C)]
#[derive(Default)]
struct Overlapped {
    status: usize,
    bytes: usize,
    offset: u64,
    event: Handle,
}

#[repr(C)]
struct IsoContext {
    flags: u32,
    start_frame: u32,
    error_count: i16,
    packet_count: i16,
    status: u32,
    packets: [Packet; PACKETS],
}

#[repr(C)]
#[derive(Default)]
struct PipeInfo {
    kind: u32,
    address: u8,
    max_packet_size: u16,
    interval: u8,
}

#[link(name = "libusbK", kind = "raw-dylib")]
unsafe extern "system" {
    fn UsbK_Initialize(file: Handle, interface: *mut Handle) -> i32;
    fn UsbK_GetAssociatedInterface(handle: Handle, index: u8, associated: *mut Handle) -> i32;
    fn UsbK_QueryInterfaceSettings(handle: Handle, alt_index: u8, descriptor: *mut u8) -> i32;
    fn UsbK_QueryPipe(handle: Handle, alternate: u8, index: u8, info: *mut PipeInfo) -> i32;
    fn UsbK_SetCurrentAlternateSetting(handle: Handle, alt: u8) -> i32;
    fn UsbK_ControlTransfer(
        handle: Handle,
        setup: SetupPacket,
        data: *mut u8,
        length: u32,
        transferred: *mut u32,
        overlap: *mut Overlapped,
    ) -> i32;
    fn UsbK_IsoReadPipe(
        handle: Handle,
        pipe: u8,
        buffer: *mut u8,
        length: u32,
        overlap: *mut Overlapped,
        context: *mut IsoContext,
    ) -> i32;
    fn UsbK_IsoWritePipe(
        handle: Handle,
        pipe: u8,
        buffer: *mut u8,
        length: u32,
        overlap: *mut Overlapped,
        context: *mut IsoContext,
    ) -> i32;
    fn UsbK_GetOverlappedResult(
        handle: Handle,
        overlap: *mut Overlapped,
        transferred: *mut u32,
        wait: i32,
    ) -> i32;
    fn UsbK_AbortPipe(handle: Handle, pipe: u8) -> i32;
    fn UsbK_GetCurrentFrameNumber(handle: Handle, frame: *mut u32) -> i32;
    fn UsbK_Free(handle: Handle) -> i32;
}

#[link(name = "kernel32")]
unsafe extern "system" {
    fn CreateEventW(attributes: Handle, manual: i32, initial: i32, name: *const u16) -> Handle;
    fn ResetEvent(event: Handle) -> i32;
    fn CloseHandle(handle: Handle) -> i32;
}

fn check(status: i32) -> io::Result<()> {
    if status == 0 {
        Err(io::Error::last_os_error())
    } else {
        Ok(())
    }
}

struct Interface(Handle);

impl Interface {
    fn associated(&self, index: u8) -> io::Result<Self> {
        let mut handle = null_mut();
        check(unsafe { UsbK_GetAssociatedInterface(self.0, index, &mut handle) })?;
        Ok(Self(handle))
    }

    // Associated index 0 is playback interface 1, index 1 is capture interface 2.
    // Validate both descriptors before changing either alternate setting.
    fn validate(&self, number: u8, endpoint: u8) -> io::Result<()> {
        let mut descriptor = [0u8; 9];
        check(unsafe { UsbK_QueryInterfaceSettings(self.0, 1, descriptor.as_mut_ptr()) })?;
        if descriptor[..4] != [9, 4, number, 1] {
            return Err(io::Error::other(
                "unexpected USB interface or alternate setting",
            ));
        }
        for index in 0..descriptor[4] {
            let mut pipe = PipeInfo::default();
            check(unsafe { UsbK_QueryPipe(self.0, 1, index, &mut pipe) })?;
            if pipe.kind == 1
                && pipe.address == endpoint
                && pipe.interval == 1
                && usize::from(pipe.max_packet_size) == STRIDE
            {
                return Ok(());
            }
        }
        Err(io::Error::other("unexpected isochronous audio endpoint"))
    }

    fn set_alt(&self, alt: u8) -> io::Result<()> {
        check(unsafe { UsbK_SetCurrentAlternateSetting(self.0, alt) })
    }

    fn control(&self, setup: SetupPacket, data: &mut [u8]) -> io::Result<usize> {
        let mut transferred = 0;
        check(unsafe {
            UsbK_ControlTransfer(
                self.0,
                setup,
                data.as_mut_ptr(),
                data.len() as u32,
                &mut transferred,
                null_mut(),
            )
        })?;
        Ok(transferred as usize)
    }

    fn configure_48k(&self, pipe: u8) -> io::Result<()> {
        let mut data = [0x80, 0xbb, 0];
        for (kind, request) in [(0x22, 1), (0xa2, 0x81)] {
            if kind == 0xa2 {
                data.fill(0);
            }
            let setup = SetupPacket {
                kind,
                request,
                value: 0x0100,
                index: pipe.into(),
                length: 3,
            };
            if self.control(setup, &mut data)? != 3 {
                return Err(io::Error::other("short frequency response"));
            }
        }
        if data != [0x80, 0xbb, 0] {
            return Err(io::Error::other("endpoint did not confirm 48 kHz"));
        }
        Ok(())
    }
}

impl Drop for Interface {
    fn drop(&mut self) {
        unsafe { UsbK_Free(self.0) };
    }
}

// Keep all driver-owned memory at stable addresses until completion, including
// on error or panic. Only the submitting thread accesses the request pool.
struct Transfer {
    context: IsoContext,
    overlap: Overlapped,
    buffer: [u8; CAPACITY],
}

struct Request<'a> {
    interface: &'a Interface,
    pipe: u8,
    data: Box<std::cell::UnsafeCell<Transfer>>,
    pending: bool,
}

impl<'a> Request<'a> {
    fn new(interface: &'a Interface, pipe: u8) -> io::Result<Self> {
        let event = unsafe { CreateEventW(null_mut(), 1, 0, std::ptr::null()) };
        if event.is_null() {
            return Err(io::Error::last_os_error());
        }
        let transfer = Transfer {
            context: IsoContext {
                flags: 0,
                start_frame: 0,
                error_count: 0,
                packet_count: PACKETS as i16,
                status: 0,
                packets: [Packet::default(); PACKETS],
            },
            overlap: Overlapped {
                event,
                ..Overlapped::default()
            },
            buffer: [0; CAPACITY],
        };
        Ok(Self {
            interface,
            pipe,
            data: Box::new(std::cell::UnsafeCell::new(transfer)),
            pending: false,
        })
    }

    fn idle(&mut self) -> &mut Transfer {
        assert!(!self.pending);
        self.data.get_mut()
    }

    fn submit(&mut self, length: usize, start: Option<u32>) -> io::Result<()> {
        let interface = self.interface.0;
        let pipe = self.pipe;
        let transfer = self.idle();
        let event = transfer.overlap.event;
        check(unsafe { ResetEvent(event) })?;
        transfer.overlap = Overlapped {
            event,
            ..Overlapped::default()
        };
        let ctx = &mut transfer.context;
        ctx.flags = u32::from(start.is_some());
        ctx.start_frame = start.unwrap_or(0);
        ctx.error_count = 0;
        ctx.status = 0;
        let submit = if pipe == IN {
            UsbK_IsoReadPipe
        } else {
            UsbK_IsoWritePipe
        };
        let success = unsafe {
            submit(
                interface,
                pipe,
                transfer.buffer.as_mut_ptr(),
                length as u32,
                &mut transfer.overlap,
                ctx,
            )
        };
        if success == 0 {
            let error = io::Error::last_os_error();
            if error.raw_os_error() != Some(997) {
                return Err(error);
            } // ERROR_IO_PENDING
        }
        self.pending = true;
        Ok(())
    }

    fn read(&mut self) -> io::Result<()> {
        for (index, packet) in self.idle().context.packets.iter_mut().enumerate() {
            *packet = Packet {
                offset: (index * STRIDE) as u32,
                ..Packet::default()
            };
        }
        self.submit(CAPACITY, None)
    }

    fn finish(&mut self) -> io::Result<()> {
        if !self.pending {
            return Ok(());
        }
        let mut transferred = 0;
        let result = check(unsafe {
            UsbK_GetOverlappedResult(
                self.interface.0,
                &raw mut (*self.data.get()).overlap,
                &mut transferred,
                1,
            )
        });
        self.pending = false;
        result?;
        let ctx = &self.idle().context;
        if ctx.status != 0 || ctx.error_count != 0 || ctx.packet_count != PACKETS as i16 {
            return Err(io::Error::other("invalid isochronous transfer completion"));
        }
        Ok(())
    }
}

impl Drop for Request<'_> {
    fn drop(&mut self) {
        if self.pending {
            unsafe { UsbK_AbortPipe(self.interface.0, self.pipe) };
            let _ = self.finish();
        }
        unsafe { CloseHandle(self.idle().overlap.event) };
    }
}

struct Active<'a>(&'a Interface);
impl<'a> Active<'a> {
    fn select(interface: &'a Interface) -> io::Result<Self> {
        interface.set_alt(1)?;
        Ok(Self(interface))
    }
}
impl Drop for Active<'_> {
    fn drop(&mut self) {
        let _ = self.0.set_alt(0);
    }
}

/// Open the single supported audio function and run synchronous host callbacks.
/// No interface or buffer reference escapes this call.
pub fn run(
    path: &std::ffi::OsStr,
    ready: impl FnOnce(),
    should_stop: impl Fn() -> bool,
    mut render: impl FnMut(&[u8], &mut [u8], u32, u32),
) -> io::Result<()> {
    let file = OpenOptions::new()
        .read(true)
        .write(true)
        .share_mode(3)
        .custom_flags(0x40000000)
        .open(path)?;
    let mut handle = null_mut();
    check(unsafe { UsbK_Initialize(file.as_raw_handle(), &mut handle) })?;
    let root = Interface(handle);
    let input = root.associated(1)?;
    let output = root.associated(0)?;
    input.validate(2, IN)?;
    output.validate(1, OUT)?;
    let _capture = Active::select(&input)?;
    let _playback = Active::select(&output)?;
    output.configure_48k(OUT)?;
    input.configure_48k(IN)?;

    const DEPTH: usize = 8;
    let mut reads: Vec<_> = (0..DEPTH)
        .map(|_| Request::new(&input, IN))
        .collect::<io::Result<_>>()?;
    let mut writes: Vec<_> = (0..DEPTH)
        .map(|_| Request::new(&output, OUT))
        .collect::<io::Result<_>>()?;
    let mut expected = [None; DEPTH];
    let mut pcm = [0; CAPACITY];
    for read in &mut reads {
        read.read()?;
    }
    ready();

    let mut slot = 0;
    let mut next = None;
    while !should_stop() {
        let read = &mut reads[slot];
        read.finish()?;
        if should_stop() {
            break;
        }
        let capture = read.idle();
        let start = match next {
            Some(frame) => frame,
            None => {
                let mut now = 0;
                check(unsafe { UsbK_GetCurrentFrameNumber(output.0, &mut now) })?;
                now.wrapping_add(OUTPUT_LEAD_MS)
            }
        };
        let write = &mut writes[slot];
        if let Some(frame) = expected[slot] {
            write.finish()?;
            let ctx = &write.idle().context;
            if ctx.start_frame != frame || ctx.packets.iter().any(|p| p.status != 0) {
                return Err(io::Error::other("playback timing or packet error"));
            }
        }
        let playback = write.idle();
        let length = prepare_block(
            &capture.context.packets,
            &capture.buffer,
            &mut playback.context.packets,
            &mut pcm,
        )
        .map_err(|bad| io::Error::other(format!("invalid capture packet {}", bad.0)))?;
        let data = &mut playback.buffer[..length];
        data.fill(0);
        render(&pcm[..length], data, capture.context.start_frame, start);
        if should_stop() {
            break;
        }
        write.submit(length, Some(start))?;
        expected[slot] = Some(start);
        next = Some(start.wrapping_add(BLOCK_MS));
        read.read()?;
        slot = (slot + 1) % DEPTH;
    }
    Ok(())
}

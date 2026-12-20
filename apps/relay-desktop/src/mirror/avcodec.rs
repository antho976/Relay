//! libavcodec's H.264 decoder, in process: one whole access unit in, its picture out of the same
//! call. v4's (`apps/relay-native/src/mirror/avcodec.rs`), with the picture read where libavcodec
//! wrote it rather than copied out for GTK: the window turns it into BGRA itself.
//!
//! The library is opened at run time, not linked: `ffmpeg-sys-next` gives the types and the major
//! version the headers describe, and `libavcodec.so.<major>` is `dlopen`ed when the first mirror
//! starts. A machine without it runs every other part of the window, and the Phone tab says what is
//! missing ([`MISSING`]). The soname carries the ABI: another major version has other layouts.
//!
//! The settings are v4's measured ones (`scripts/mirror-latency/`): low delay, one thread and never
//! frame threading (it holds a picture per thread), no parser (each packet is one access unit).
use ffmpeg_sys_next as ff;
use relay_client::mirror::decode::{BT709, BT2020_NCL, Color, RANGE_FULL, color};
use std::ffi::{CStr, CString, c_char, c_int, c_uint, c_void};
use std::sync::OnceLock;

/// How a failure to load the decoder begins, so the tab can say it plainly.
pub const MISSING: &str = "The H.264 decoder (libavcodec) could not be loaded";

/// Declares [`Lib`], the functions this file calls, and how each is found in
/// `libavcodec.so.<major>` and the libavutil it pulled in. Each type is ffmpeg-sys-next's.
macro_rules! functions {
    ($($field:ident = $symbol:literal: $type:ty;)*) => {
        struct Lib {
            $($field: $type,)*
        }

        fn resolve(symbol: &dyn Fn(&str) -> Result<*mut c_void, String>) -> Result<Lib, String> {
            // SAFETY: each symbol is the C function its field's type spells out.
            Ok(Lib { $($field: unsafe { std::mem::transmute::<*mut c_void, $type>(symbol($symbol)?) },)* })
        }
    };
}

functions! {
    codec_version = "avcodec_version": unsafe extern "C" fn() -> c_uint;
    util_version = "avutil_version": unsafe extern "C" fn() -> c_uint;
    log_level = "av_log_set_level": unsafe extern "C" fn(c_int);
    find_decoder = "avcodec_find_decoder": unsafe extern "C" fn(ff::AVCodecID) -> *const ff::AVCodec;
    alloc_context = "avcodec_alloc_context3": unsafe extern "C" fn(*const ff::AVCodec) -> *mut ff::AVCodecContext;
    open = "avcodec_open2": unsafe extern "C" fn(*mut ff::AVCodecContext, *const ff::AVCodec, *mut *mut ff::AVDictionary) -> c_int;
    free_context = "avcodec_free_context": unsafe extern "C" fn(*mut *mut ff::AVCodecContext);
    packet_alloc = "av_packet_alloc": unsafe extern "C" fn() -> *mut ff::AVPacket;
    packet_free = "av_packet_free": unsafe extern "C" fn(*mut *mut ff::AVPacket);
    new_packet = "av_new_packet": unsafe extern "C" fn(*mut ff::AVPacket, c_int) -> c_int;
    packet_unref = "av_packet_unref": unsafe extern "C" fn(*mut ff::AVPacket);
    send_packet = "avcodec_send_packet": unsafe extern "C" fn(*mut ff::AVCodecContext, *const ff::AVPacket) -> c_int;
    receive_frame = "avcodec_receive_frame": unsafe extern "C" fn(*mut ff::AVCodecContext, *mut ff::AVFrame) -> c_int;
    frame_alloc = "av_frame_alloc": unsafe extern "C" fn() -> *mut ff::AVFrame;
    frame_free = "av_frame_free": unsafe extern "C" fn(*mut *mut ff::AVFrame);
    frame_unref = "av_frame_unref": unsafe extern "C" fn(*mut ff::AVFrame);
}

fn soname() -> String {
    format!("libavcodec.so.{}", ff::LIBAVCODEC_VERSION_MAJOR)
}

fn dlerror() -> String {
    // SAFETY: dlerror returns null or a string that lives until the next dl call on this thread.
    let error = unsafe { libc::dlerror() };
    if error.is_null() { "unknown error".into() } else { unsafe { CStr::from_ptr(error) }.to_string_lossy().into_owned() }
}

fn open() -> Result<Lib, String> {
    let name = soname();
    let missing = |why: String| format!("{MISSING}: {why}. Install your distribution's FFmpeg libraries (the package that has {name}), then try again.");
    let path = CString::new(name.clone()).map_err(|e| e.to_string())?;
    // SAFETY: a valid C string; the handle is kept for the life of the process.
    let handle = unsafe { libc::dlopen(path.as_ptr(), libc::RTLD_NOW | libc::RTLD_LOCAL) };
    if handle.is_null() {
        return Err(missing(dlerror()));
    }
    // A handle's lookups cover the libraries it pulled in, which is where libavutil's are.
    let lib = resolve(&|symbol: &str| {
        let c = CString::new(symbol).map_err(|e| e.to_string())?;
        // SAFETY: a live handle and a valid C string.
        let found = unsafe { libc::dlsym(handle, c.as_ptr() as *const c_char) };
        if found.is_null() { Err(missing(format!("{symbol} is not in {}", soname()))) } else { Ok(found) }
    })?;
    // SAFETY: both take nothing and only read constants.
    let (codec_major, util_major) = unsafe { ((lib.codec_version)() >> 16, (lib.util_version)() >> 16) };
    if codec_major != ff::LIBAVCODEC_VERSION_MAJOR as c_uint || util_major != ff::LIBAVUTIL_VERSION_MAJOR as c_uint {
        return Err(missing(format!(
            "this build expects libavcodec {} with libavutil {}, and found {codec_major} with {util_major}",
            ff::LIBAVCODEC_VERSION_MAJOR,
            ff::LIBAVUTIL_VERSION_MAJOR
        )));
    }
    // A damaged packet's complaints would land on the window's standard error.
    // SAFETY: sets a global level.
    unsafe { (lib.log_level)(ff::AV_LOG_QUIET) };
    Ok(lib)
}

/// libavcodec, opened once a process: every later call has the same library or the same error.
fn lib() -> Result<&'static Lib, String> {
    static LIB: OnceLock<Result<Lib, String>> = OnceLock::new();
    LIB.get_or_init(open).as_ref().map_err(Clone::clone)
}

/// Whether the decoder can be loaded, with the reason when it cannot.
#[cfg(test)]
pub fn available() -> Result<(), String> {
    lib().map(|_| ())
}

/// A decoded picture as libavcodec holds it: 4:2:0, a plane of light and two of colour, each with
/// its stride. It lives until the next [`Decoder::decode`].
pub struct Picture<'a> {
    pub width: usize,
    pub height: usize,
    pub y: (&'a [u8], usize),
    pub u: (&'a [u8], usize),
    pub v: (&'a [u8], usize),
    pub color: Color,
}

impl Picture<'_> {
    /// The picture as the window draws it: BGRA, rows packed. Fixed point, 16 bits after the point.
    pub fn bgra(&self) -> Vec<u8> {
        let (w, h) = (self.width, self.height);
        // Light from its range to 0–255, and colour from its range to ±127.5, folded into the
        // matrix's own terms.
        let (light, chroma): (f64, f64) = if self.color.full_range { (1., 1.) } else { (255. / 219., 255. / 224.) };
        let (rv, gu, gv, bu) = match self.color.matrix {
            BT709 => (1.5748, 0.187324, 0.468124, 1.8556),
            BT2020_NCL => (1.4746, 0.164553, 0.571353, 1.8814),
            _ => (1.402, 0.344136, 0.714136, 1.772),
        };
        let fixed = |k: f64| (k * chroma * 65536.).round() as i32;
        let (yk, rv, gu, gv, bu) = ((light * 65536.).round() as i32, fixed(rv), fixed(gu), fixed(gv), fixed(bu));
        let floor = if self.color.full_range { 0 } else { 16 };
        let mut out = vec![0u8; w * h * 4];
        for (row, line) in out.chunks_exact_mut(w * 4).enumerate() {
            let ys = &self.y.0[row * self.y.1..][..w];
            let us = &self.u.0[row / 2 * self.u.1..];
            let vs = &self.v.0[row / 2 * self.v.1..];
            for (x, pixel) in line.as_chunks_mut::<4>().0.iter_mut().enumerate() {
                let l = (ys[x] as i32 - floor) * yk + 32768;
                let (u, v) = (us[x / 2] as i32 - 128, vs[x / 2] as i32 - 128);
                pixel[0] = ((l + bu * u) >> 16).clamp(0, 255) as u8;
                pixel[1] = ((l - gu * u - gv * v) >> 16).clamp(0, 255) as u8;
                pixel[2] = ((l + rv * v) >> 16).clamp(0, 255) as u8;
                pixel[3] = 255;
            }
        }
        out
    }
}

/// A decode that failed: libavcodec's error code. The stream is whole again at the next key frame.
#[derive(Debug)]
pub struct Damaged(pub c_int);

pub struct Decoder {
    lib: &'static Lib,
    context: *mut ff::AVCodecContext,
    packet: *mut ff::AVPacket,
    /// The newest picture, and the frame the next one is received into: a failed receive empties
    /// the frame it was given, so the one kept is never the one asked with.
    frame: *mut ff::AVFrame,
    next: *mut ff::AVFrame,
}

// SAFETY: a libavcodec context may move between threads; it is only never used from two at once,
// which `&mut self` on every call already sees to.
unsafe impl Send for Decoder {}

impl Decoder {
    pub fn new() -> Result<Self, String> {
        let lib = lib()?;
        // SAFETY: the library's own allocators; every pointer is checked before use.
        unsafe {
            let codec = (lib.find_decoder)(ff::AVCodecID::AV_CODEC_ID_H264);
            if codec.is_null() {
                return Err(format!("{MISSING}: this libavcodec was built without its H.264 decoder."));
            }
            let decoder = Self { lib, context: (lib.alloc_context)(codec), packet: (lib.packet_alloc)(), frame: (lib.frame_alloc)(), next: (lib.frame_alloc)() };
            if decoder.context.is_null() || decoder.packet.is_null() || decoder.frame.is_null() || decoder.next.is_null() {
                return Err("The video decoder could not have memory.".into());
            }
            let context = &mut *decoder.context;
            context.flags |= ff::AV_CODEC_FLAG_LOW_DELAY as c_int;
            context.thread_count = 1;
            context.thread_type = ff::FF_THREAD_SLICE;
            let opened = (lib.open)(decoder.context, codec, std::ptr::null_mut());
            if opened < 0 {
                return Err(format!("The H.264 decoder would not open (libavcodec error {opened})."));
            }
            Ok(decoder)
        }
    }

    /// Decodes one whole access unit. `Ok(None)` when it makes no picture (a damaged unit, or a
    /// stream with no key frame yet) or one in a layout the window does not convert.
    pub fn decode(&mut self, unit: &[u8]) -> Result<Option<Picture<'_>>, Damaged> {
        let lib = self.lib;
        let size = c_int::try_from(unit.len()).map_err(|_| Damaged(-libc::EINVAL))?;
        // SAFETY: the packet is the decoder's own; a fresh one is padded, as the decoder reads past
        // the end of its bytes by design.
        let got = unsafe {
            let made = (lib.new_packet)(self.packet, size);
            if made < 0 {
                return Err(Damaged(made));
            }
            std::ptr::copy_nonoverlapping(unit.as_ptr(), (*self.packet).data, unit.len());
            let sent = (lib.send_packet)(self.context, self.packet);
            (lib.packet_unref)(self.packet);
            if sent < 0 && sent != -libc::EAGAIN {
                return Err(Damaged(sent));
            }
            let mut got = false;
            while (lib.receive_frame)(self.context, self.next) >= 0 {
                (lib.frame_unref)(self.frame);
                std::mem::swap(&mut self.frame, &mut self.next);
                got = true;
            }
            got
        };
        // SAFETY: a frame libavcodec just filled; read until it is next written.
        Ok(if got { unsafe { picture(&*self.frame) } } else { None })
    }
}

impl Drop for Decoder {
    fn drop(&mut self) {
        // SAFETY: each was made by the library and is freed once.
        unsafe {
            (self.lib.frame_free)(&mut self.frame);
            (self.lib.frame_free)(&mut self.next);
            (self.lib.packet_free)(&mut self.packet);
            (self.lib.free_context)(&mut self.context);
        }
    }
}

/// The planes of a decoded 4:2:0 frame (what Android's encoders send), read in place. `None` for
/// any other layout.
///
/// # Safety
/// `frame` holds a picture libavcodec decoded, alive for `'a`.
unsafe fn picture<'a>(frame: &'a ff::AVFrame) -> Option<Picture<'a>> {
    use ff::AVPixelFormat as P;
    let full = match frame.format {
        f if f == P::AV_PIX_FMT_YUV420P as c_int => false,
        f if f == P::AV_PIX_FMT_YUVJ420P as c_int => true,
        _ => return None,
    };
    let (width, height) = (usize::try_from(frame.width).ok()?, usize::try_from(frame.height).ok()?);
    if width == 0 || height == 0 {
        return None;
    }
    let plane = |at: usize, row: usize, rows: usize| -> Option<(&'a [u8], usize)> {
        let stride = usize::try_from(frame.linesize[at]).ok()?;
        if stride < row || frame.data[at].is_null() {
            return None;
        }
        // Up to the end of the last row's pixels: the padding after it is not this picture's.
        // SAFETY: libavcodec's plane holds `rows` rows of `stride` bytes.
        Some((unsafe { std::slice::from_raw_parts(frame.data[at], stride * (rows - 1) + row) }, stride))
    };
    let (half_w, half_h) = (width.div_ceil(2), height.div_ceil(2));
    // Read as the C ints they are: a newer libavcodec may report a value the Rust enum lacks.
    // SAFETY: both fields are C enums, an int wide.
    let (matrix, range) = unsafe { (std::ptr::addr_of!(frame.colorspace).cast::<u32>().read(), std::ptr::addr_of!(frame.color_range).cast::<u32>().read()) };
    Some(Picture {
        width,
        height,
        y: plane(0, width, height)?,
        u: plane(1, half_w, half_h)?,
        v: plane(2, half_w, half_h)?,
        color: color(matrix, if full { RANGE_FULL } else { range }),
    })
}

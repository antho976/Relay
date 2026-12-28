//! `c/file/` against the Rust it was written from: the same input to both, and every bit of the answer compared. JSON against
//! serde_json, PNG against the crate png, .glb written against `gltf`, read against relay-solid. Files that are broken are
//! refused by both, in the same words where the Rust's words are its own.
//!
//! `cargo test --release --test c_file -- --ignored --nocapture speed` says how long each takes.

use relay_art::finish::Finished;
use relay_art::gltf::{self, Overlay};
use relay_art::tex::{Green, Kind, Maps, Out};
use relay_mesh::{Data, Domain, Mesh};
use relay_solid::file as solid;
use relay_solid::rig::{Between, Hangs, Moves};
use serde_json::{json, Value};
use std::ffi::{c_char, c_void, CStr, CString};
use std::sync::Arc;
use std::time::Instant;

// ---- the C's own types (c/base/safe.h, c/file/*.h)

#[repr(C)]
struct Mem([u64; 16]);
#[repr(C)]
struct List<T> { p: *mut T, n: usize, cap: usize }
impl<T> List<T> {
    const NONE: List<T> = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
    fn all(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } }
}
type Bytes = List<u8>;
#[repr(C)]
struct Wrong([c_char; 240]);
#[repr(C)]
struct JsonWrong { why: [c_char; 160], line: usize, column: usize }
#[repr(C)]
#[derive(Clone, Copy)]
struct Json { kind: u8, log: u8, n: usize, p: *const c_void }
#[repr(C)]
struct JsonPair { key: *const u8, len: usize, is: Json }      // c: JsonPair
#[repr(C)]
struct JsonOut { m: *mut Mem, to: Bytes, pretty: bool, first: bool, keyed: bool, deep: u32 }
#[repr(C)]
struct Png { wide: u32, high: u32, kind: u8, bits: u8, row: usize, px: Bytes }
#[repr(C)]
struct PngAsk { wide: u32, high: u32, kind: u8, bits: u8, how: u32, srgb: bool, key: *const c_char, text: *const c_char }
#[repr(C)]
struct GlbMesh { at: *const [f32; 3], corner: *const u32, many: usize, n: usize, normal: *const [f32; 3], uv: *const [f32; 2], uv2: *const [f32; 2], tangent: *const [f32; 3], tangent_w: *const f32, color: *const [u8; 4], mat: *const u32, part: *const u32 }
#[repr(C)]
struct GlbMaps { material: *const c_char, within: bool, file: [Name; 5], grained: bool, metres: f32, strength: f32 }
#[repr(C)]
struct GlbAsk { name: *const c_char, mesh: GlbMesh, mats: *const *const c_char, n_mats: usize, collision: *const GlbMesh, n_collision: usize, maps: *const GlbMaps, n_maps: usize }
#[repr(C)]
struct Name { p: *const u8, n: usize }
#[repr(C)]
struct Piece { name: Name, open: bool, texture: u32, until: usize, mesh: usize, surface: usize, from: usize }
#[repr(C)]
#[derive(Clone, Copy)]
struct Level { wide: usize, high: usize, px: *const [u8; 4] }
#[repr(C)]
struct Texture { level: [Level; 32], n: usize }
type Place = [[f32; 3]; 4];
#[repr(C)]
struct Bone { parent: u32, by: [f32; 3], turn: [f32; 4], size: [f32; 3], is_fixed: bool, fixed: Place }
#[repr(C)]
struct Track { bone: u16, moves: u8, between: u8, times: List<f32>, values: List<f32> }
#[repr(C)]
struct Clip { name: Name, length: f32, tracks: List<Track> }
#[repr(C)]
struct Skin { joint: *const u16, inverse: *const Place, n: usize }
#[repr(C)]
struct Run { skinned: bool, of: u16, first: usize, end: usize }
#[repr(C)]
struct Rig { is: bool, bones: List<Bone>, clips: List<Clip>, skins: List<Skin>, runs: List<Run>, at: List<[f32; 3]>, facing: List<[i16; 3]>, joints: List<[u16; 4]>, weights: List<[f32; 4]> }
#[repr(C)]
struct Glb { at: List<[f32; 3]>, facing: List<[i16; 3]>, color: List<[u8; 4]>, uv: List<[f32; 2]>, faces: List<[u32; 3]>, pieces: List<Piece>, textures: List<Texture>, rig: Rig, json: Json, bone_of: *const u32 }
#[repr(C)]
#[derive(Clone, Copy)]
struct Decode { read: Option<unsafe extern "C" fn(*mut c_void, *mut Mem, *const u8, usize, *mut u32, *mut u32, *mut Bytes) -> bool>, of: *mut c_void }

extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn json_read(m: *mut Mem, text: *const u8, n: usize, out: *mut Json, w: *mut JsonWrong) -> bool;
    fn json_put(o: *mut JsonOut, j: *const Json);
    fn json_get_n(j: *const Json, key: *const u8, n: usize) -> *const Json;
    fn json_u64(j: *const Json, out: *mut u64) -> bool;
    fn json_f64(j: *const Json, out: *mut f64) -> bool;
    fn real_text(x: f64, to: *mut u8) -> usize;
    fn real32_text(x: f32, to: *mut u8) -> usize;
    fn png_read(m: *mut Mem, p: *const u8, n: usize, as8: bool, out: *mut Png, w: *mut Wrong) -> bool;
    fn png_write(m: *mut Mem, ask: *const PngAsk, px: *const u8, n: usize, out: *mut Bytes, w: *mut Wrong) -> bool;
    fn glb_write(m: *mut Mem, ask: *const GlbAsk, look: u32, out: *mut Bytes, w: *mut Wrong) -> bool;
    fn glb_read(m: *mut Mem, p: *const u8, n: usize, bare: bool, decode: Decode, out: *mut Glb, w: *mut Wrong) -> bool;
    static DECODE_PNG: Decode;
}

/// Memory of the C's, let go at the end.
struct Own(Box<Mem>);
impl Own {
    fn new() -> Own { let mut m = Box::new(Mem([0; 16])); unsafe { mem_open(&mut *m) }; Own(m) }
    fn m(&mut self) -> *mut Mem { &mut *self.0 }
}
impl Drop for Own { fn drop(&mut self) { unsafe { mem_close(&mut *self.0) } } }

fn why(w: &[c_char]) -> String { unsafe { CStr::from_ptr(w.as_ptr()) }.to_string_lossy().into_owned() }

struct Dice(u64);
impl Dice {
    fn next(&mut self) -> u64 { self.0 ^= self.0 << 13; self.0 ^= self.0 >> 7; self.0 ^= self.0 << 17; self.0.wrapping_mul(0x9E37_79B9_7F4A_7C15) }
    fn of(&mut self, n: usize) -> usize { ((self.next() >> 33) as usize) % n.max(1) }
    fn one_in(&mut self, n: usize) -> bool { self.of(n) == 0 }
    fn pick<'a, T>(&mut self, all: &'a [T]) -> &'a T { &all[self.of(all.len())] }
    fn unit(&mut self) -> f32 { (self.next() >> 40) as f32 / (1u64 << 24) as f32 * 2. - 1. }
}

/// The same bytes with one to four things done to them.
fn spoilt(d: &mut Dice, good: &[u8]) -> Vec<u8> {
    let mut b = good.to_vec();
    for _ in 0..1 + d.of(4) {
        if b.is_empty() { break }
        let at = d.of(b.len());
        let len = (1 + d.of(64)).min(b.len() - at);
        match d.of(8) {
            0 if d.one_in(3) => b.truncate(at),
            1 => b[at] ^= 1 << d.of(8),
            2 => b[at] = d.next() as u8,
            3 => for i in 0..len.min(4) { b[at + i] = 0xFF - (i == 0) as u8 * d.of(9) as u8 },
            4 => { let part = b[at..at + len].to_vec(); b.splice(at..at, part); }
            5 => { b.drain(at..at + len); }
            6 => for i in 0..len.min(3) { b[at + i] = *d.pick(b"0123456789-+.eE[]{}\",: \n\\untf") },
            _ => { let more: Vec<u8> = (0..len).map(|_| d.next() as u8).collect(); b.splice(at..at, more); }
        }
    }
    b
}

/// Files of the repository that end so, no more than `most`.
fn tracked(end: &str, most: usize) -> Vec<std::path::PathBuf> {
    let root = concat!(env!("CARGO_MANIFEST_DIR"), "/../..");
    let out = std::process::Command::new("git").args(["-C", root, "ls-files"]).output().map(|o| String::from_utf8_lossy(&o.stdout).into_owned()).unwrap_or_default();
    out.lines().filter(|l| l.ends_with(end)).take(most).map(|l| std::path::Path::new(root).join(l)).collect()
}

// ---- JSON

fn same_json(c: &Json, r: &Value) {
    let text = |j: &Json| if j.n == 0 { &[][..] } else { unsafe { std::slice::from_raw_parts(j.p as *const u8, j.n) } };
    match r {
        Value::Null => assert_eq!(c.kind, 0),
        Value::Bool(b) => assert_eq!(c.kind, 1 + *b as u8),
        Value::Number(n) => {
            assert!(c.kind == 3 && text(c) == n.as_str().as_bytes(), "{n}");
            let (mut u, mut f) = (0u64, 0f64);
            assert_eq!(unsafe { json_u64(c, &mut u) }.then_some(u), n.as_u64(), "{n}");
            assert_eq!(unsafe { json_f64(c, &mut f) }.then_some(f.to_bits()), n.as_f64().map(f64::to_bits), "{n}");
        }
        Value::String(s) => assert!(c.kind == 4 && text(c) == s.as_bytes(), "{s:?}"),
        Value::Array(a) => {
            assert!(c.kind == 5 && c.n == a.len());
            for (i, r) in a.iter().enumerate() { same_json(unsafe { &*(c.p as *const Json).add(i) }, r) }
        }
        Value::Object(o) => {
            assert!(c.kind == 6 && c.n == o.len(), "{} keys of {}", c.n, o.len());
            for (i, (k, r)) in o.iter().enumerate() {
                let p = unsafe { &*(c.p as *const JsonPair).add(i) };
                assert_eq!(if p.len == 0 { &[][..] } else { unsafe { std::slice::from_raw_parts(p.key, p.len) } }, k.as_bytes());
                assert!(std::ptr::eq(unsafe { json_get_n(c, k.as_ptr(), k.len()) }, &p.is), "{k:?} is not found");
                same_json(&p.is, r);
            }
        }
    }
}

/// Whether it was read.
fn json_both(text: &[u8]) -> bool {
    let mut own = Own::new();
    let (mut c, mut w) = (Json { kind: 0, log: 0, n: 0, p: std::ptr::null() }, JsonWrong { why: [0; 160], line: 0, column: 0 });
    let good = unsafe { json_read(own.m(), text.as_ptr(), text.len(), &mut c, &mut w) };
    match serde_json::from_slice::<Value>(text) {
        Err(e) => {
            let ours = if good { "it was read".into() } else { format!("{} at line {} column {}", why(&w.why), w.line, w.column) };
            assert_eq!(ours, e.to_string(), "{:?}", String::from_utf8_lossy(&text[..text.len().min(3000)]));
            false
        }
        Ok(r) => {
            assert!(good, "{} at {}:{} of {:?}", why(&w.why), w.line, w.column, String::from_utf8_lossy(&text[..text.len().min(3000)]));
            same_json(&c, &r);
            for pretty in [false, true] {
                let mut o = JsonOut { m: own.m(), to: Bytes::NONE, pretty, first: true, keyed: false, deep: 0 };
                unsafe { json_put(&mut o, &c) };
                let theirs = if pretty { serde_json::to_vec_pretty(&r) } else { serde_json::to_vec(&r) }.unwrap();
                assert!(o.to.all() == theirs, "written otherwise: {}", String::from_utf8_lossy(o.to.all()));
            }
            true
        }
    }
}

fn some_json(d: &mut Dice, deep: usize, to: &mut String) {
    fn blank(d: &mut Dice, to: &mut String) { if d.one_in(4) { to.push_str(d.pick(&[" ", "\n", "\t", "\r\n", "  \n "])) } }
    fn text(d: &mut Dice, to: &mut String) {
        to.push('"');
        for _ in 0..d.of(14) {
            match d.of(9) {
                0 => to.push_str(d.pick(&["\\n", "\\\"", "\\\\", "\\/", "\\b", "\\f", "\\r", "\\t", "\\u0000", "\\u00e9", "\\uD83D\\uDE00", "\\u20AC", "\\u001f"])),
                1 => to.push_str(d.pick(&["é", "€", "😀", "\u{7f}", "\u{2028}"])),
                2 if d.one_in(20) => to.push_str(d.pick(&["\\ud800", "\\udc00", "\\u12", "\\x", "\\ud800\\n", "\\ud800\\u0041", "\u{1}", "\n"])),
                _ => to.push((b'a' + d.of(26) as u8) as char),
            }
        }
        to.push('"');
    }
    blank(d, to);
    match d.of(if deep == 0 { 6 } else { 10 }) {
        0 => to.push_str(d.pick(&["null", "true", "false"])),
        1 => text(d, to),
        2 => to.push_str(d.pick(&["0", "-0", "-0.0", "1E5", "1e5", "1e+05", "2.50e-3", "1e999", "-1e-999", "18446744073709551615", "18446744073709551616", "0.1", "123456789012345678901234567890.5", "9007199254740993", "4.35", "1e22", "1e23", "0.000001", "8.5"])),
        3 => to.push_str(&f64::from_bits(d.next()).to_string().replace("inf", "1").replace("NaN", "2")),
        4 => to.push_str(&format!("{:e}", d.unit())),
        5 => to.push_str(&d.of(100_000).to_string()),
        6 | 7 => {
            to.push('[');
            for i in 0..d.of(6) { if i > 0 { to.push(',') } some_json(d, deep - 1, to); }
            blank(d, to);
            to.push(']');
        }
        _ => {
            to.push('{');
            let many = if d.one_in(12) { d.of(60) } else { d.of(6) };
            for i in 0..many {
                if i > 0 { to.push(',') }
                blank(d, to);
                match d.of(60) { 0 => to.push_str("\"$serde_json::private::Number\""), 1..=20 => text(d, to), k => to.push_str(&format!("\"k{}\"", k % 40)) }
                blank(d, to);
                to.push(':');
                some_json(d, deep - 1, to);
            }
            blank(d, to);
            to.push('}');
        }
    }
    blank(d, to);
}

#[test]
fn json_is_read_and_written_as_serde_json_does() {
    let mut d = Dice(11);
    for t in ["", " ", "[", "{", "[1", "[1,", "[1,]", "{\"a\"", "{\"a\":", "{\"a\":1", "{\"a\":1,", "{\"a\":1,}", "{\"a\" 1}", "{1:2}", "{\"a\":1 \"b\"}", "{\"a\":1,2}", "[1 2]", "nul", "nulx", "tru", "-", "-a", "01", "-01", "1.", "1.x", "1e", "1e+", "1e+x", "1ex",
        "\"", "\"a", "\"\\", "\"\\u", "\"\\u12", "\"\\u12\"", "\"\\uZZZZ\"", "\"\\ud800\"", "\"\\ud800", "\"\\ud800\\", "\"\\ud800\\u", "\"\\ud800x\"", "\"\\ud800\\x\"", "\"\\ud800\\u0041\"", "\"\\udc00\"", "\n\n  x", "[\n1,\n2\nx", "1 2", "[] ]", "\u{feff}1", "\"\t\"", "x", "]", ",", ":",
        "{\"$serde_json::private::Number\":\"1.50\"}", "{\"$serde_json::private::Number\":\"\"}", "{\"$serde_json::private::Number\":\"1x\"}", "{\"$serde_json::private::Number\":\"x\"}", "{\"$serde_json::private::Number\":\" 1\"}", "{\"$serde_json::private::Number\":\"-\"}", "{\"$serde_json::private::Number\":\"1E5\"}",
        "{\"$serde_json::private::Number\":1}", "{\"$serde_json::private::Number\":-5}", "{\"$serde_json::private::Number\":1.5}", "{\"$serde_json::private::Number\":null}", "{\"$serde_json::private::Number\":true}", "{\"$serde_json::private::Number\":[1]}", "{\"$serde_json::private::Number\":{}}",
        "{\"$serde_json::private::Number\":\"1\",\"a\":2}", "{\"$serde_json::private::Number\":\"1\"", "{\"$serde_json::private::Number\":\"1\" x", "{\"$serde_json::private::Number\"", "{\"$serde_json::private::Number\":", "{\"$serde_json::private::Number\" 1", "{\"$serde_json::private::Number\":x}", "{\"$serde_json::private::Number\":18446744073709551616}", "{\"$serde_json::private::Number\":-9223372036854775809}", "{\"$serde_json::private::Number\":-0}",
        "{\"a\":1,\"$serde_json::private::Number\":\"1\"}", "[{\"$serde_json::private::Number\":\"1\"},\n{\"$serde_json::private::Number\":\"1\\u0030\"}]"] {
        json_both(t.as_bytes());
    }
    for deep in 120..135 { for (a, b) in [("[", "]"), ("{\"a\":", "}")] { json_both(format!("{}1{}", a.repeat(deep), b.repeat(deep)).as_bytes()); json_both(a.repeat(deep).as_bytes()); } }
    // UTF-8 good and not, at each length.
    for _ in 0..60_000 {
        let mut t = vec![b'"'];
        for _ in 0..d.of(12) { match d.of(5) { 0 => t.push(d.next() as u8 | 0x80), 1 => t.extend(d.pick(&["é", "€", "😀", "\u{d7ff}", "\u{e000}"]).as_bytes()), 2 => t.extend(d.pick(&[&[0xE0u8, 0x80, 0x80][..], &[0xED, 0xA0, 0x80], &[0xF4, 0x90, 0x80, 0x80], &[0xC0, 0x80], &[0xF0, 0x9F]]).iter()), 3 => t.extend(b"\\n"), _ => t.push(b'a') } }
        t.push(b'"');
        json_both(&t);
    }
    let (mut read, mut all) = (0, 0);
    for _ in 0..40_000 {
        let mut t = String::new();
        some_json(&mut d, 5, &mut t);
        read += json_both(t.as_bytes()) as usize;
        for _ in 0..3 { let b = spoilt(&mut d, t.as_bytes()); read += json_both(&b) as usize; }
        all += 4;
    }
    let files = tracked(".json", 400);
    for f in &files { json_both(&std::fs::read(f).unwrap()); }
    println!("{all} made up texts, {read} of them good; {} files", files.len());
}

#[test]
fn numbers_are_written_as_serde_json_does() {
    let mut d = Dice(5);
    let wide = |x: f64| { let mut t = [0u8; 64]; let n = unsafe { real_text(x, t.as_mut_ptr()) }; let theirs = serde_json::to_string(&x).unwrap(); assert_eq!(std::str::from_utf8(&t[..n]).unwrap(), theirs, "{:x}", x.to_bits()); };
    let small = |x: f32| { let mut t = [0u8; 64]; let n = unsafe { real32_text(x, t.as_mut_ptr()) }; let theirs = serde_json::to_string(&x).unwrap(); assert_eq!(std::str::from_utf8(&t[..n]).unwrap(), theirs, "{:x}", x.to_bits()); };
    for e in 0..2047u64 { for m in [0u64, 1, 2, (1 << 52) - 1, 1 << 51, 0x5_5555_5555_5555] { for s in [0, 1u64 << 63] { wide(f64::from_bits(s | e << 52 | m)); } } }
    for e in 0..255u32 { for m in 0..2000u32 { small(f32::from_bits(e << 23 | m)); small(f32::from_bits(1 << 31 | e << 23 | ((1 << 23) - 1 - m))); } }
    for e in -330..310 { for k in 1..100 { let x: f64 = format!("{k}e{e}").parse().unwrap(); if x.is_finite() { wide(x); wide(-x); }
        if (x as f32).is_finite() { small(x as f32) } } }
    for _ in 0..4_000_000 {
        let b = d.next();
        for x in [f64::from_bits(b), (b >> 20) as f64 / 1000., (b >> 50) as f64 / 100.] { if x.is_finite() { wide(x) } }
        for x in [f32::from_bits(b as u32), d.unit(), (d.of(1 << 20) as f32) * 0.001] { if x.is_finite() { small(x) } }
    }
}

// ---- PNG

type Picture = (u32, u32, u8, u8, Vec<u8>);

fn png_theirs(b: &[u8], as8: bool) -> Result<Picture, String> {
    let mut d = png::Decoder::new(std::io::Cursor::new(b));
    d.set_transformations(if as8 { png::Transformations::normalize_to_color8() } else { png::Transformations::IDENTITY });
    let mut r = d.read_info().map_err(|e| e.to_string())?;
    let size = r.output_buffer_size().filter(|n| *n <= 1 << 30).ok_or("too large")?;
    // The crate reads no more than the pixels hold; what a small file says of a large one is not made here.
    if size / 1100 > b.len() * 64 { return Err("too large for what it is".into()) }
    let mut buf = vec![0; size];
    let i = r.next_frame(&mut buf).map_err(|e| e.to_string())?;
    buf.truncate(i.buffer_size());
    Ok((i.width, i.height, i.color_type as u8, i.bit_depth as u8, buf))
}

fn png_ours(b: &[u8], as8: bool) -> Result<Picture, String> {
    let mut own = Own::new();
    let (mut p, mut w) = (Png { wide: 0, high: 0, kind: 0, bits: 0, row: 0, px: Bytes::NONE }, Wrong([0; 240]));
    if !unsafe { png_read(own.m(), b.as_ptr(), b.len(), as8, &mut p, &mut w) } { return Err(why(&w.0)) }
    Ok((p.wide, p.high, p.kind, p.bits, p.px.all().to_vec()))
}

/// The same file with its stream packed anew from what of it can be unpacked, or with some zeros after it: one that breaks after its
/// last pixel is whole again.
fn mended(b: &[u8], anew: bool) -> Vec<u8> {
    let (mut out, mut z, mut at) = (b[..8].to_vec(), Vec::new(), 8);
    while at + 12 <= b.len() {
        let n = u32::from_be_bytes([b[at], b[at + 1], b[at + 2], b[at + 3]]) as usize;
        let name = &b[at + 4..at + 8];
        if n > b.len() - at - 12 || (name != b"IDAT" && !z.is_empty()) { break }
        if name == b"IDAT" { z.extend(&b[at + 8..at + 8 + n]) } else { out.extend(&b[at..at + 12 + n]) }
        at += 12 + n;
    }
    if anew {
        let raw = miniz_oxide::inflate::decompress_to_vec_zlib(&z).unwrap_or_else(|e| e.output);
        z = miniz_oxide::deflate::compress_to_vec_zlib(&raw, 6);
    } else { z.extend([0; 40]) }
    chunk(&mut out, b"IDAT", &z);
    chunk(&mut out, b"IEND", b"");
    out
}

static AFTER_THE_LAST: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

/// Whether it was read.
fn png_both(b: &[u8], what: &str) -> bool {
    let mut read = false;
    for as8 in [true, false] {
        let theirs = std::panic::catch_unwind(|| png_theirs(b, as8)).unwrap_or(Err("the crate gave up".into()));
        match (png_ours(b, as8), theirs) {
            (Ok(a), Ok(b)) => { assert!(a == b, "{what}: {:?} is not {:?}", (a.0, a.1, a.2, a.3, a.4.len()), (b.0, b.1, b.2, b.3, b.4.len())); read = true; }
            (Err(_), Err(_)) => {}
            // Named: the crate refuses some streams that break after their last pixel, by how much it had unpacked of them when they
            // ended. The C reads them all, so what it says is held against the same pixels in a whole stream.
            (Ok(a), Err(t)) if t.contains("deflate stream") && [true, false].iter().any(|anew| png_theirs(&mended(b, *anew), as8).is_ok_and(|b| a == b)) => { AFTER_THE_LAST.fetch_add(1, std::sync::atomic::Ordering::Relaxed); }
            (a, t) => {
                std::fs::write(concat!(env!("CARGO_MANIFEST_DIR"), "/target/c_file-differs.png"), b).ok();
                panic!("{what}, as8 {as8}: ours {:?}, theirs {:?}", a.map(|_| "read"), t.map(|_| "read"));
            }
        }
    }
    read
}

fn chunk(to: &mut Vec<u8>, name: &[u8], data: &[u8]) {
    to.extend((data.len() as u32).to_be_bytes());
    let from = to.len();
    to.extend(name);
    to.extend(data);
    let sum = sum(&to[from..]);
    to.extend(sum.to_be_bytes());
}
fn sum(b: &[u8]) -> u32 { !b.iter().fold(!0u32, |mut c, b| { c ^= *b as u32; for _ in 0..8 { c = c >> 1 ^ if c & 1 == 1 { 0xEDB8_8320 } else { 0 } } c }) }

/// The sums of the parts put right, so that what is spoilt in them is read.
fn sums_right(b: &mut [u8]) {
    let mut at = 8;
    while at + 12 <= b.len() {
        let n = u32::from_be_bytes([b[at], b[at + 1], b[at + 2], b[at + 3]]) as usize;
        if n > b.len() - at - 12 { return }
        let s = sum(&b[at + 4..at + 8 + n]).to_be_bytes();
        b[at + 8 + n..at + 12 + n].copy_from_slice(&s);
        at += 12 + n;
    }
}

/// A stream no packer makes: codes that are not whole, ends said by words that mean nothing, distances of one word or none.
fn strange(d: &mut Dice, raw: &[u8]) -> Vec<u8> {
    struct Bits(Vec<u8>, u32);
    impl Bits {
        fn put(&mut self, v: usize, n: u32) { for i in 0..n { if self.1.is_multiple_of(8) { self.0.push(0) } *self.0.last_mut().unwrap() |= ((v >> i & 1) as u8) << (self.1 % 8); self.1 += 1; } }
        /// A code's word: its high bit first.
        fn word(&mut self, v: usize, n: u32) { for i in (0..n).rev() { self.put(v >> i & 1, 1) } }
    }
    let mut b = Bits(vec![0x78, 1], 16);
    let cut = d.of(raw.len());
    for (part, last) in [(&raw[..cut], 0), (&raw[cut..], 1)] {
        b.put(last, 1);
        if d.one_in(2) {
            b.put(1, 2);
            for x in part { let x = *x as usize; if x < 144 { b.word(0x30 + x, 8) } else { b.word(0x190 + x - 144, 9) } }
            if d.one_in(12) { b.word(1, 7); b.word(d.of(32), 5); }
            match d.of(8) { 0 => b.word(0xC6, 8), 1 => b.word(0xC7, 8), _ => b.word(0, 7) }
            continue;
        }
        b.put(2, 2);
        // Words of 9 bits, or 8 and 9: 512 places, all taken or not.
        let (lits, dists) = (257 + d.of(30), 1 + d.of(32));
        let mut long = vec![9usize; lits];
        let mut free = 512 - lits as isize;
        for l in long.iter_mut() { if free > 0 { *l = 8; free -= 1 } }
        if d.one_in(6) { let i = d.of(lits); long[i] = *d.pick(&[0, 7, 9, 10]) }
        let mut far = vec![0usize; dists];
        match d.of(6) { 0 => {} 1 => { let i = d.of(dists); far[i] = 1 } 2 => { let i = d.of(dists); far[i] = 2 } 3 => for i in 0..dists.min(2) { far[i] = 1 }, 4 => for i in 0..dists.min(4) { far[i] = 2 }, _ => far.fill(5) }
        b.put(lits - 257, 5);
        b.put(dists - 1, 5);
        b.put(15, 4);
        for s in [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15usize] { b.put(if s < 16 { 4 } else { 0 }, 3) }
        for l in long.iter().chain(&far) { b.word(*l, 4) }
        let (mut code, mut next) = (vec![0usize; lits], 0);
        for n in 1..=10 { for s in 0..lits { if long[s] == n { code[s] = next; next += 1 } } next <<= 1; }
        for x in part.iter().map(|x| *x as usize).chain([256]) { b.word(code[x], long[x] as u32) }
    }
    b.0.extend([0; 4]);
    b.0
}

/// A picture of any kind there is, filtered at random and packed by miniz_oxide.
fn some_png(d: &mut Dice) -> Vec<u8> {
    let kind = *d.pick(&[0u8, 2, 3, 4, 6]);
    let bits = match kind { 0 => *d.pick(&[1, 2, 4, 8, 16u8]), 3 => *d.pick(&[1, 2, 4, 8u8]), _ => *d.pick(&[8, 16u8]) };
    let (wide, high, laced) = (1 + d.of(40), 1 + d.of(24), d.one_in(2));
    let each = bits as usize * match kind { 2 => 3, 4 => 2, 6 => 4, _ => 1 };
    let passes: &[[usize; 4]] = if laced { &[[0, 0, 8, 8], [4, 0, 8, 8], [0, 4, 4, 8], [2, 0, 4, 4], [0, 2, 2, 4], [1, 0, 2, 2], [0, 1, 1, 2]] } else { &[[0, 0, 1, 1]] };
    let (mut raw, plain) = (Vec::new(), d.one_in(2));
    for p in passes {
        let (w, h) = ((wide + p[2] - 1 - p[0]) / p[2], (high + p[3] - 1 - p[1]) / p[3]);
        if w == 0 { continue }
        for _ in 0..h { raw.push(d.of(5) as u8); let v = d.next() as u8; raw.extend((0..(w * each).div_ceil(8)).map(|_| if plain { v } else { d.next() as u8 })); }
    }
    let mut z = if d.one_in(6) { strange(d, &raw) } else { miniz_oxide::deflate::compress_to_vec_zlib(&raw, d.of(10) as u8) };
    if d.one_in(12) { let n = d.of(z.len()); z.truncate(n) }
    let mut out = b"\x89PNG\r\n\x1a\n".to_vec();
    let mut head = Vec::new();
    head.extend((wide as u32).to_be_bytes());
    head.extend((high as u32).to_be_bytes());
    head.extend([bits, kind, 0, 0, laced as u8]);
    chunk(&mut out, b"IHDR", &head);
    let more = |d: &mut Dice, out: &mut Vec<u8>| for _ in 0..d.of(3) {
        let name = *d.pick(&[b"gAMA", b"cHRM", b"sRGB", b"pHYs", b"tEXt", b"zTXt", b"iTXt", b"bKGD", b"cICP", b"acTL", b"fcTL", b"tRNS", b"sBIT", b"eXIf", b"iCCP", b"mDCV", b"cLLI", b"tIME", b"abCD", b"fdAT", b"ABCD"]);
        if name == b"fdAT" && !d.one_in(10) || name == b"ABCD" && !d.one_in(10) { continue }
        let n = match name { b"gAMA" | b"cICP" => 4, b"cHRM" => 32, b"sRGB" => 1, b"pHYs" => 9, b"acTL" | b"cLLI" => 8, b"fcTL" => 26, b"tIME" => 7, _ => d.of(20) };
        let n = if d.one_in(12) { d.of(30) } else { n };
        let mut v: Vec<u8> = (0..n).map(|_| if d.one_in(3) { d.next() as u8 } else { d.of(2) as u8 }).collect();
        if name == b"fcTL" && n == 26 && !d.one_in(4) { v = [&[0u8; 4][..], &(wide as u32).to_be_bytes(), &(high as u32).to_be_bytes(), &[0; 8], &[0, 1, 0, 1, 0, 0]].concat(); }
        if name == b"tEXt" && n > 4 { v = [b"key\0", &v[4..]].concat(); }
        chunk(out, name, &v);
    };
    more(d, &mut out);
    let colors = match d.of(12) { 0 => 1 + d.of(256), _ => 1 << bits.min(8) };
    if kind == 3 && !d.one_in(30) || kind == 2 && d.one_in(8) { let p: Vec<u8> = (0..colors * 3).map(|_| d.next() as u8).collect(); chunk(&mut out, b"PLTE", &p); }
    if d.one_in(2) {
        let n = match kind { 0 => 2, 2 => 6, 3 => 1 + d.of(colors + 1), _ => 4 };
        // Of a colour that is there, where the picture is of one byte alone.
        let v = raw[1];
        let mask = if bits < 8 { (1 << bits) - 1 } else { 255 };
        let t: Vec<u8> = (0..n).map(|i| if kind == 3 { d.next() as u8 } else if bits < 16 { if i % 2 == 1 { v & mask } else { 0 } } else { v }).collect();
        chunk(&mut out, b"tRNS", &t);
    }
    more(d, &mut out);
    let mut rest = &z[..];
    while d.one_in(3) && rest.len() > 1 { let n = d.of(rest.len()); chunk(&mut out, b"IDAT", &rest[..n]); rest = &rest[n..]; }
    chunk(&mut out, b"IDAT", rest);
    if !d.one_in(20) { chunk(&mut out, b"IEND", b""); }
    out
}

#[test]
fn pngs_are_read_as_the_crate_does() {
    std::panic::set_hook(Box::new(|p| if !p.location().is_some_and(|l| l.file().contains("png-")) { eprintln!("{p}") }));
    let mut d = Dice(3);
    let (mut read, mut all) = (0, 0);
    for i in 0..30_000 {
        let good = some_png(&mut d);
        read += png_both(&good, &format!("made up {i}")) as usize;
        for k in 0..3 { let mut b = spoilt(&mut d, &good); if k > 0 { sums_right(&mut b) } read += png_both(&b, &format!("spoilt {i}.{k}")) as usize; }
        all += 4;
    }
    let files = tracked(".png", 400);
    // One of them says it is far larger than it is, and is there to be refused.
    for f in &files { assert!(png_both(&std::fs::read(f).unwrap(), &f.display().to_string()) != f.ends_with("huge-header.png"), "{} is not read", f.display()); }
    println!("{all} made up pictures, {read} of them good; {} files; {AFTER_THE_LAST:?} answers of the C alone, of streams that break after the last pixel", files.len());
}

fn written(px: &[u8], [wide, high]: [u32; 2], kind: u8, bits: u8, small: bool, srgb: bool, said: Option<&str>) -> (Vec<u8>, Vec<u8>) {
    let theirs = {
        let mut out = Vec::new();
        let mut e = png::Encoder::new(&mut out, wide, high);
        e.set_color(png::ColorType::from_u8(kind).unwrap());
        e.set_depth(png::BitDepth::from_u8(bits).unwrap());
        if srgb { e.set_source_srgb(png::SrgbRenderingIntent::Perceptual) }
        e.set_compression(if small { png::Compression::Balanced } else { png::Compression::Fast });
        if let Some(t) = said { e.add_text_chunk("relay_grain".into(), t.into()).unwrap() }
        e.write_header().and_then(|mut w| w.write_image_data(px)).unwrap();
        out
    };
    let text = said.map(|t| CString::new(t).unwrap());
    let ask = PngAsk { wide, high, kind, bits, how: small as u32, srgb, key: text.as_ref().map_or(std::ptr::null(), |_| c"relay_grain".as_ptr()), text: text.as_ref().map_or(std::ptr::null(), |t| t.as_ptr()) };
    let (mut own, mut out, mut w) = (Own::new(), Bytes::NONE, Wrong([0; 240]));
    assert!(unsafe { png_write(own.m(), &ask, px.as_ptr(), px.len(), &mut out, &mut w) }, "{}", why(&w.0));
    (out.all().to_vec(), theirs)
}

#[test]
fn pngs_are_written_as_the_crate_does() {
    let mut d = Dice(9);
    let (mut same, mut small) = (0, 0);
    let mut one = |d: &mut Dice, px: &[u8], wide: u32, high: u32, kind: u8, bits: u8| for how in [false, true] {
        let (a, b) = written(px, [wide, high], kind, bits, how, d.one_in(3), d.one_in(3).then_some("{\"metres\":1.5}"));
        // Packed by the fast way each byte is the same; by miniz the pixels and what is beside them are.
        if how { same += (a == b) as usize; small += 1 } else { if a != b { std::fs::write(concat!(env!("CARGO_MANIFEST_DIR"), "/target/c_file-ours.png"), &a).ok(); std::fs::write(concat!(env!("CARGO_MANIFEST_DIR"), "/target/c_file-theirs.png"), &b).ok(); } assert!(a == b, "{wide} x {high} of kind {kind}, {bits} bits: {} bytes, {} theirs, first at {:?}", a.len(), b.len(), a.iter().zip(&b).position(|(a, b)| a != b)) }
        let (a, b) = (png_theirs(&a, false).unwrap(), png_theirs(&b, false).unwrap());
        assert!(a == b && a.4 == px);
    };
    for _ in 0..4000 {
        let (kind, bits) = (*d.pick(&[0u8, 2, 4, 6]), *d.pick(&[8u8, 16]));
        let (wide, high) = (1 + d.of(70), 1 + d.of(30));
        let each = bits as usize / 8 * match kind { 2 => 3, 4 => 2, 6 => 4, _ => 1 };
        let how = d.of(4);
        let px: Vec<u8> = (0..wide * high * each).map(|i| match how { 0 => d.next() as u8, 1 => 0, 2 => (i / each % wide + i / each / wide * 3 + d.of(3)) as u8, _ => if d.one_in(30) { d.next() as u8 } else { 0 } }).collect();
        one(&mut d, &px, wide as u32, high as u32, kind, bits);
    }
    for f in tracked(".png", 400).iter().step_by(4) {
        let p = png_theirs(&std::fs::read(f).unwrap(), true).unwrap();
        one(&mut d, &p.4, p.0, p.1, p.2, p.3);
    }
    println!("packed small: {same} of {small} the same to the byte");
}

// ---- .glb, written

fn mesh_of(m: &Mesh) -> GlbMesh {
    fn p<T>(x: Option<&[T]>) -> *const T { x.map_or(std::ptr::null(), <[T]>::as_ptr) }
    GlbMesh { at: m.positions.as_ptr(), corner: m.corner_verts.as_ptr(), many: m.positions.len(), n: m.corners(), normal: p(m.v3s("normal")), uv: p(m.v2s("uv")), uv2: p(m.v2s("uv2")), tangent: p(m.v3s("tangent")), tangent_w: p(m.f32s("tangent_w")), color: p(m.rgba8s("color")), mat: p(m.u32s("mat")), part: p(m.u32s("part")) }
}

fn glb_ours(f: &Finished, look: u32) -> Vec<u8> {
    let text = |t: &str| CString::new(t).unwrap();
    let (name, mats) = (text(&f.name), f.mats.iter().map(|m| text(m)).collect::<Vec<_>>());
    let mats: Vec<_> = mats.iter().map(|m| m.as_ptr()).collect();
    let sets: Vec<&Maps> = f.maps.iter().flat_map(|m| m.all()).collect();
    let names: Vec<_> = sets.iter().map(|m| text(&m.material)).collect();
    let maps: Vec<GlbMaps> = sets.iter().zip(&names).map(|(m, n)| GlbMaps {
        material: n.as_ptr(), within: m.out.within(), file: [Kind::Color, Kind::Normal, Kind::Orm, Kind::Glow, Kind::Grain].map(|k| m.get(k).map_or(Name { p: std::ptr::null(), n: 0 }, |b| Name { p: b.as_ptr(), n: b.len() })),
        grained: m.grain.is_some(), metres: m.grain.map_or(0., |g| g[0]), strength: m.grain.map_or(0., |g| g[1]),
    }).collect();
    let hulls: Vec<_> = f.collision.iter().map(mesh_of).collect();
    let ask = GlbAsk { name: name.as_ptr(), mesh: mesh_of(&f.mesh), mats: mats.as_ptr(), n_mats: mats.len(), collision: hulls.as_ptr(), n_collision: hulls.len(), maps: maps.as_ptr(), n_maps: maps.len() };
    let (mut own, mut out, mut w) = (Own::new(), Bytes::NONE, Wrong([0; 240]));
    assert!(unsafe { glb_write(own.m(), &ask, look, &mut out, &mut w) }, "{}", why(&w.0));
    out.all().to_vec()
}

fn glb_theirs(f: &Finished, look: u32) -> Vec<u8> {
    match look { 0 => gltf::write_glb(f), 1 => gltf::write_preview(f, Overlay::Materials), 2 => gltf::write_preview(f, Overlay::Wear), 3 => gltf::write_preview(f, Overlay::Dirt), _ => gltf::write_preview(f, Overlay::Parts) }
}

fn written_both(f: &Finished) -> Vec<u8> {
    for look in 0..5 {
        let (a, b) = (glb_ours(f, look), glb_theirs(f, look));
        if a != b {
            let at = a.iter().zip(&b).skip(20).position(|(a, b)| a != b).map_or(a.len().min(b.len()), |i| i + 20);
            let near = |x: &[u8]| String::from_utf8_lossy(&x[at.saturating_sub(120).min(x.len())..(at + 120).min(x.len())]).into_owned();
            panic!("{} as {look}: {} bytes, {} theirs, first at {at}:\n{}\n{}", f.name, a.len(), b.len(), near(&a), near(&b));
        }
    }
    glb_theirs(f, 0)
}

/// A model of `n` triangles with whatever a model may have or not.
fn some_model(d: &mut Dice, n: usize) -> Finished {
    let many = (n / 2).max(3);
    let mut mesh = Mesh::new();
    let step = |d: &mut Dice| (d.unit() * 8.).round() / 8.;
    mesh.positions = Arc::new((0..many).map(|_| [d.unit() * 3., step(d), d.unit() * 1e-3]).collect());
    mesh.corner_verts = Arc::new((0..n * 3).map(|i| if d.one_in(3) { d.of(many) as u32 } else { (i / 6 + i % 3) as u32 % many as u32 }).collect());
    mesh.face_offsets = Arc::new((0..=n as u32).map(|i| i * 3).collect());
    let c = n * 3;
    let v3 = |d: &mut Dice| [step(d), if d.one_in(9) { -0. } else { 0. }, step(d)];
    if !d.one_in(8) { let v = (0..c).map(|_| if d.one_in(9) { [0.9, 0., 0.4] } else { v3(d) }).collect(); mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(v))) }
    if !d.one_in(8) { let v = (0..c).map(|_| [step(d), step(d)]).collect(); mesh.set_layer("uv", Domain::Corner, Data::V2(Arc::new(v))) }
    if d.one_in(3) { let v = (0..c).map(|_| [step(d), 0.5]).collect(); mesh.set_layer("uv2", Domain::Corner, Data::V2(Arc::new(v))) }
    if !d.one_in(4) { let v = (0..c).map(|_| [d.of(3) as u8 * 100, d.of(2) as u8 * 77, 9, 255]).collect(); mesh.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(v))) }
    if !d.one_in(2) {
        let v = (0..c).map(|_| match d.of(7) { 0 => [0.; 3], 1 => [1., 0., 0.], 2 => [1e-7, 0., 0.], 3 => [0., 1.0004, 0.], 4 => [0., 5e-7, 0.], 5 => [0., 0., 1e-6], _ => v3(d) }).collect();
        mesh.set_layer("tangent", Domain::Corner, Data::V3(Arc::new(v)));
        if !d.one_in(5) { let v = (0..c).map(|_| step(d)).collect(); mesh.set_layer("tangent_w", Domain::Corner, Data::F32(Arc::new(v))) }
    }
    let mats: Vec<String> = (0..d.of(5)).map(|i| d.pick(&["M_Stone", "Leaf_green", "M_\"quoted\"", "BaldReedTexture", "é\n", "Tufts OF GRASS", "M_Axe", "SM_x_y"]).to_string() + &"_b".repeat(i % 2)).collect();
    if !d.one_in(4) { let v = (0..n).map(|_| d.of(mats.len() + 1) as u32).collect(); mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(v))) }
    if !d.one_in(4) { let v = (0..n).map(|_| d.of(40) as u32).collect(); mesh.set_layer("part", Domain::Face, Data::U32(Arc::new(v))) }
    let file = |d: &mut Dice| Arc::new((0..20 + d.of(20)).map(|i| if i == 25 { *d.pick(&[2, 6u8]) } else { d.next() as u8 }).collect::<Vec<u8>>());
    let set = |d: &mut Dice, others| Arc::new(Maps {
        size: 4, material: mats.get(d.of(mats.len())).cloned().unwrap_or("Default".into()), green: Green::Unreal, out: *d.pick(&[Out::Glb, Out::Both, Out::Png, Out::Glb]),
        files: [Kind::Color, Kind::Normal, Kind::Orm, Kind::Glow, Kind::Grain, Kind::Height].into_iter().filter(|_| !d.one_in(4)).collect::<Vec<_>>().into_iter().map(|k| (k, file(d))).collect(),
        said: Default::default(), grain: (!d.one_in(3)).then(|| [d.unit() + 1., d.unit()]), others,
    });
    let maps = (!d.one_in(3)).then(|| { let others = (0..d.of(3)).map(|_| set(d, vec![])).collect(); set(d, others) });
    let collision = (0..d.of(3)).map(|_| Mesh::from_faces((0..4).map(|_| v3(d)).collect(), &[&[0, 1, 2], &[0, 2, 3]])).collect();
    Finished { name: d.pick(&["SM_Axe", "é \"x\"", "a"]).to_string(), mesh, mats, collision, timings: Default::default(), notes: vec![], maps, worn: vec![] }
}

// ---- .glb, read

fn bits<const N: usize>(v: &[[f32; N]]) -> Vec<[u32; N]> { v.iter().map(|v| v.map(f32::to_bits)).collect() }
fn number_bits(v: &[f32]) -> Vec<u32> { v.iter().map(|v| v.to_bits()).collect() }
fn place(p: &relay_solid::mesh::Place) -> Vec<[u32; 3]> { bits(&[p.x, p.y, p.z, p.by]) }
fn name(n: &Name) -> &str { if n.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(n.p, n.n) }).unwrap() } }

static GAVE_UP: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

/// Whether it was read, for its pictures; read bare, for whoever reads the rest, it is compared as well.
fn read_both(b: &[u8], what: &str) -> bool {
    if b.starts_with(b"glTF") { read_as(b, what, true); }
    read_as(b, what, false)
}

fn read_as(b: &[u8], what: &str, bare: bool) -> bool {
    let decode = |b: &[u8]| {
        // The same pictures to both: how they are read is compared elsewhere.
        let (w, h, kind, _, px) = png_ours(b, true).ok()?;
        Some((w, h, match kind { 6 => px, 2 => px.as_chunks::<3>().0.iter().flat_map(|p| [p[0], p[1], p[2], 255]).collect(), 4 => px.as_chunks::<2>().0.iter().flat_map(|p| [p[0], p[0], p[0], p[1]]).collect(), _ => px.iter().flat_map(|p| [*p, *p, *p, 255]).collect() }))
    };
    let theirs = std::panic::catch_unwind(|| if bare { solid::bare(b).map(|(_, f, bones)| (f, bones)) } else { solid::read(b, &decode).map(|f| (f, Default::default())) }).unwrap_or(Err("it gave up".into()));
    let mut own = Own::new();
    let (mut g, mut w) = (Box::new(std::mem::MaybeUninit::<Glb>::zeroed()), Wrong([0; 240]));
    let good = unsafe { glb_read(own.m(), b.as_ptr(), b.len(), bare, DECODE_PNG, g.as_mut_ptr(), &mut w) };
    let g = unsafe { g.assume_init_ref() };
    let (r, bones) = match theirs {
        Err(e) => {
            // Sums the Rust stops at where they are checked, as here: "mesh 18446744073709551616".
            if e == "it gave up" { GAVE_UP.fetch_add(1, std::sync::atomic::Ordering::Relaxed); return false }
            let ours = if good { "it was read".into() } else { why(&w.0) };
            let known = !b.starts_with(b"glTF") || e.contains("\\u{") || e.len() > 220;
            if !(known && !good) && ours != e { std::fs::write(concat!(env!("CARGO_MANIFEST_DIR"), "/target/c_file-differs.glb"), b).ok(); }
            assert!(if known { !good } else { ours == e }, "{what}: ours {ours:?}, theirs {e:?}");
            return false;
        }
        Ok(r) => r,
    };
    if !good { std::fs::write(concat!(env!("CARGO_MANIFEST_DIR"), "/target/c_file-differs.glb"), b).ok(); }
    assert!(good, "{what}: {}", why(&w.0));
    for (node, bone) in &bones { assert_eq!(unsafe { *g.bone_of.add(*node) }, *bone as u32, "{what}: the bone of node {node}") }
    assert!(bits(g.at.all()) == bits(&r.at), "{what}: corners");
    assert!(g.facing.all() == r.facing, "{what}: directions");
    assert!(g.color.all() == r.color, "{what}: colours");
    assert!(bits(g.uv.all()) == bits(&r.uv), "{what}: places on the picture");
    assert!(g.faces.all() == r.corners, "{what}: faces");
    assert_eq!(g.pieces.n, r.pieces.len(), "{what}");
    for (a, b) in g.pieces.all().iter().zip(&r.pieces) {
        assert_eq!((name(&a.name), a.open, (a.texture != 65536).then_some(a.texture as u16), a.until, (a.mesh, a.surface), a.from), (&*b.name, b.open, b.texture, b.until, b.of, b.from), "{what}");
    }
    assert_eq!(g.textures.n, r.textures.len(), "{what}");
    for (a, b) in g.textures.all().iter().zip(&r.textures) {
        assert_eq!(a.n, b.levels.len(), "{what}");
        for (a, (w, h, px)) in a.level.iter().zip(&b.levels) { assert!((a.wide, a.high) == (*w, *h) && unsafe { std::slice::from_raw_parts(a.px, w * h) } == &px[..], "{what}: a picture {w} x {h}"); }
    }
    assert_eq!(g.rig.is, r.rig.is_some(), "{what}");
    let Some(r) = &r.rig else { return true };
    let c = &g.rig;
    assert_eq!((c.bones.n, c.clips.n, c.skins.n, c.runs.n), (r.bones.len(), r.clips.len(), r.skins.len(), r.runs.len()), "{what}");
    assert!(bits(c.at.all()) == bits(&r.at) && c.facing.all() == r.facing && c.joints.all() == r.joints && bits(c.weights.all()) == bits(&r.weights), "{what}: a rig's corners");
    for (a, b) in c.bones.all().iter().zip(&r.bones) {
        assert!((a.parent != 65536).then_some(a.parent as u16) == b.parent && bits(&[a.by, a.size]) == bits(&[b.by, b.size]) && bits(&[a.turn]) == bits(&[b.turn]) && a.is_fixed == b.fixed.is_some(), "{what}: a bone");
        if let Some(p) = &b.fixed { assert!(bits(&a.fixed) == place(p), "{what}: a bone's place") }
    }
    for (a, b) in c.clips.all().iter().zip(&r.clips) {
        assert_eq!((name(&a.name), a.length.to_bits(), a.tracks.n), (&*b.name, b.length.to_bits(), b.tracks.len()), "{what}");
        for (a, b) in a.tracks.all().iter().zip(&b.tracks) {
            let moves = match b.moves { Moves::By => 0, Moves::Turn => 1, Moves::Size => 2 };
            let between = match b.between { Between::Step => 0, Between::Line => 1, Between::Curve => 2 };
            assert!((a.bone, a.moves, a.between) == (b.bone, moves, between) && number_bits(a.times.all()) == number_bits(&b.times) && number_bits(a.values.all()) == number_bits(&b.values), "{what}: a track");
        }
    }
    for (a, b) in c.skins.all().iter().zip(&r.skins) {
        assert_eq!(a.n, b.joints.len(), "{what}");
        for (i, (j, p)) in b.joints.iter().zip(&b.inverse).enumerate() { unsafe { assert!(*a.joint.add(i) == *j && bits(&*a.inverse.add(i)) == place(p), "{what}: a skin") } }
    }
    for (a, (hangs, end)) in c.runs.all().iter().zip(&r.runs) {
        assert_eq!((if a.skinned { (1, a.of, a.first) } else { (0, a.of, 0) }, a.end), (match hangs { Hangs::Bone(b) => (0, *b, 0), Hangs::Skin(s, first) => (1, *s, *first) }, *end), "{what}");
    }
    true
}

fn pack(doc: &Value, bin: &[u8]) -> Vec<u8> {
    let mut text = doc.to_string().into_bytes();
    while !text.len().is_multiple_of(4) { text.push(b' ') }
    let mut out = b"glTF".to_vec();
    for n in [2, (28 + text.len() + bin.len()) as u32, text.len() as u32, 0x4E4F_534A] { out.extend(n.to_le_bytes()) }
    out.extend(text);
    for n in [bin.len() as u32, 0x004E_4942] { out.extend(n.to_le_bytes()) }
    out.extend(bin);
    out
}

/// A file as other tools make them: numbers of every kind, nodes turned and hung on each other, skins, clips, older materials.
fn some_glb(d: &mut Dice) -> Vec<u8> {
    let (mut bin, mut views, mut says) = (Vec::new(), Vec::new(), Vec::new());
    let mut put = |d: &mut Dice, kind: &str, count: usize, whole: Option<usize>, v: &mut dyn FnMut(&mut Dice) -> f32| -> usize {
        let has = match kind { "SCALAR" => 1, "VEC2" => 2, "VEC3" => 3, "VEC4" => 4, _ => 16 };
        // Whole numbers below `whole`, or shares of one, in any of the kinds they may be of.
        let of = match whole { Some(_) => *d.pick(&[5121, 5123, 5125, 5126, 5122, 5120]), None => 5126 };
        while !bin.len().is_multiple_of(4) { bin.push(0) }
        let (from, apart) = (bin.len(), match of { 5120 | 5121 => 1, 5122 | 5123 => 2, _ => 4 } * has + if d.one_in(4) { 4 } else { 0 });
        let skip = d.of(2) * 4;
        bin.resize(from + skip + apart * count, 7);
        for i in 0..count { for k in 0..has {
            let x = v(d);
            let at = from + skip + i * apart;
            match of { 5120 | 5121 => bin[at + k] = x as u8, 5122 | 5123 => bin[at + k * 2..at + k * 2 + 2].copy_from_slice(&(x as u16).to_le_bytes()), 5125 => bin[at + k * 4..at + k * 4 + 4].copy_from_slice(&(x as u32).to_le_bytes()), _ => bin[at + k * 4..at + k * 4 + 4].copy_from_slice(&x.to_le_bytes()) }
        } }
        let mut view = json!({"buffer": 0, "byteOffset": from, "byteLength": bin.len() - from});
        if apart != has * match of { 5120 | 5121 => 1, 5122 | 5123 => 2, _ => 4 } { view["byteStride"] = json!(apart) }
        views.push(view);
        let mut say = json!({"bufferView": views.len() - 1, "componentType": of, "count": count, "type": kind});
        if skip > 0 { say["byteOffset"] = json!(skip) }
        if whole == Some(0) { say["normalized"] = json!(true) }
        says.push(say);
        says.len() - 1
    };
    let nodes = 1 + d.of(6);
    let skinned = d.one_in(2);
    let mut meshes = Vec::new();
    for m in 0..1 + d.of(3) {
        let mut parts = Vec::new();
        for _ in 0..1 + d.of(2) {
            let n = 3 + d.of(12);
            let mut with = json!({"POSITION": put(d, "VEC3", n, None, &mut |d| d.unit() * 2.)});
            if !d.one_in(3) { with["NORMAL"] = json!(put(d, "VEC3", n, None, &mut |d| d.unit())) }
            if !d.one_in(3) { let whole = d.one_in(2).then_some(0); with[format!("TEXCOORD_{}", d.of(2))] = json!(put(d, "VEC2", n, whole, &mut |d| if whole.is_some() { d.of(256) as f32 } else { d.unit() * 3. })) }
            if d.one_in(2) { let whole = d.one_in(2).then_some(0); with["COLOR_0"] = json!(put(d, ["VEC3", "VEC4"][m % 2], n, whole, &mut |d| if whole.is_some() { d.of(256) as f32 } else { *d.pick(&[0.003, 0.003_05, 0.003_130_8, 0.003_131, 0.0032, 0.5, 1., 1.5, -0.1, 0.02]) })) }
            if skinned && !d.one_in(4) { for set in 0..1 + d.of(2) {
                with[format!("JOINTS_{set}")] = json!(put(d, "VEC4", n, Some(nodes), &mut |d| d.of(nodes) as f32));
                with[format!("WEIGHTS_{set}")] = json!(put(d, "VEC4", n, None, &mut |d| *d.pick(&[0., 0.25, 0.25, 0.5, 1., -0., -0.5, 0.3])));
            } }
            let mut part = json!({"attributes": with, "mode": 4 + d.of(3)});
            if d.one_in(20) { part["mode"] = json!(1) }
            if !d.one_in(3) { let k = 3 * (1 + d.of(8)); part["indices"] = json!(put(d, "SCALAR", k, Some(n), &mut |d| d.of(n) as f32)) }
            if !d.one_in(3) { part["material"] = json!(d.of(4)) }
            parts.push(part);
        }
        meshes.push(if d.one_in(3) { json!({"primitives": parts}) } else { json!({"name": format!("part \"{m}\""), "primitives": parts}) });
    }
    let list = |d: &mut Dice, n: usize, by: f32| json!((0..n).map(|_| (d.unit() * by * 100.).round() / 100.).collect::<Vec<f32>>());
    let mut tree: Vec<Value> = (0..nodes).map(|_| {
        let mut n = json!({});
        if d.one_in(2) { n["translation"] = list(d, 3, 5.) }
        if d.one_in(2) { n["rotation"] = list(d, 4, 1.) }
        if d.one_in(3) { n["scale"] = list(d, 3, 2.) }
        if d.one_in(6) { let k = if d.one_in(5) { 15 } else { 16 }; n["matrix"] = list(d, k, 2.) }
        if !d.one_in(3) { n["mesh"] = json!(d.of(meshes.len())); if skinned { n["skin"] = json!(0) } }
        n
    }).collect();
    let mut roots = Vec::new();
    for i in 0..nodes { if i == 0 || d.one_in(3) { roots.push(i) } else { let up = d.of(i); tree[up]["children"].as_array_mut().map(|c| c.push(json!(i))).unwrap_or_else(|| tree[up]["children"] = json!([i])) } }
    let mut doc = json!({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": roots}], "nodes": tree, "meshes": meshes});
    if d.one_in(8) { doc["scenes"] = json!([]) }
    if skinned {
        doc["skins"] = json!([{"joints": (0..nodes).collect::<Vec<_>>()}]);
        if !d.one_in(3) { doc["skins"][0]["inverseBindMatrices"] = json!(put(d, "MAT4", nodes, None, &mut |d| d.unit())) }
    }
    if !d.one_in(3) {
        let mut clips = Vec::new();
        for c in 0..1 + d.of(2) {
            let (mut samplers, mut channels) = (Vec::new(), Vec::new());
            for _ in 0..1 + d.of(3) {
                let (path, wide) = *d.pick(&[("translation", "VEC3"), ("rotation", "VEC4"), ("scale", "VEC3"), ("weights", "VEC3")]);
                let (go, keys, mut t) = (*d.pick(&["STEP", "LINEAR", "CUBICSPLINE"]), 1 + d.of(4), 0.);
                let input = put(d, "SCALAR", keys, None, &mut |d| { t += d.unit().abs(); t });
                let output = put(d, wide, keys * if go == "CUBICSPLINE" { 3 } else { 1 }, None, &mut |d| d.unit());
                samplers.push(json!({"input": input, "output": output, "interpolation": go}));
                channels.push(json!({"sampler": samplers.len() - 1, "target": {"node": d.of(nodes + 1), "path": path}}));
            }
            clips.push(if c == 0 { json!({"name": "Walk", "samplers": samplers, "channels": channels}) } else { json!({"samplers": samplers, "channels": channels}) });
        }
        doc["animations"] = json!(clips);
    }
    let mut picture = Vec::new();
    for _ in 0..2 { let p = some_png(d); while !bin.len().is_multiple_of(4) { bin.push(0) } views.push(json!({"buffer": 0, "byteOffset": bin.len(), "byteLength": p.len()})); bin.extend(&p); picture.push(views.len() - 1); }
    doc["images"] = json!(picture.iter().map(|v| json!({"bufferView": v})).collect::<Vec<_>>());
    doc["textures"] = json!([{"source": 0}, {"source": 1}, {"extensions": {"EXT_texture_webp": {"source": 0}}}, {}]);
    doc["materials"] = json!([
        {"doubleSided": true, "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.2, 1, 1], "baseColorTexture": {"index": d.of(5), "extensions": {"KHR_texture_transform": {"scale": [2, 0.5], "offset": [*d.pick(&[0.1, 9.5e5]), *d.pick(&[0., 9.5e5, 999_999.5, 1e6])], "texCoord": d.of(2)}}}}},
        {"extensions": {"KHR_materials_pbrSpecularGlossiness": {"diffuseFactor": [0.003, 0.9, 0.1, 1], "diffuseTexture": {"index": 1, "texCoord": 1}}}},
        {"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}]);
    (doc["accessors"], doc["bufferViews"]) = (json!(says), json!(views));
    pack(&doc, &bin)
}

/// One thing of the JSON of a .glb said otherwise, its bytes left as they are.
fn said_otherwise(d: &mut Dice, b: &[u8]) -> Vec<u8> {
    let n = u32::from_le_bytes([b[12], b[13], b[14], b[15]]) as usize;
    let mut doc: Value = serde_json::from_slice(&b[20..20 + n]).unwrap();
    for _ in 0..1 + d.of(3) {
        let mut at = &mut doc;
        loop {
            let many = match at { Value::Array(a) => a.len(), Value::Object(o) => o.len(), _ => 0 };
            if many == 0 || d.one_in(8) { break }
            let i = d.of(many);
            at = match at { Value::Array(a) => &mut a[i], Value::Object(o) => o.values_mut().nth(i).unwrap(), _ => unreachable!() };
        }
        *at = d.pick(&[json!(null), json!(0), json!(1), json!(2), json!(-1), json!(5), json!(1e300), json!(1e39), json!(3_000_000), json!(3_000_001), json!(u64::MAX), json!("x"), json!([]), json!({}), json!([0, 1]), json!(true), json!(5123), json!("VEC3"), json!("VEC4"), json!(4_294_967_296u64)]).clone();
    }
    pack(&doc, &b[28 + n..])
}

#[test]
fn glbs_are_written_and_read_as_the_rust_does() {
    std::panic::set_hook(Box::new(|p| if !p.location().is_some_and(|l| l.file().contains("png-") || l.file().contains("relay-solid") && std::env::var_os("SHOW").is_none()) { eprintln!("{p}") }));
    let mut d = Dice(21);
    let (mut read, mut all) = (0, 0);
    let mut one = |b: &[u8], what: &str| { all += 1; read += read_both(b, what) as usize };
    for i in 0..1500 {
        let n = d.of(60);
        let f = some_model(&mut d, n);
        let b = written_both(&f);
        one(&b, &format!("model {i}"));
        for k in 0..3 { let s = spoilt(&mut d, &b); one(&s, &format!("model {i}, spoilt {k}")); }
    }
    // More than 65535 vertices: numbers of 32 bits.
    let f = some_model(&mut d, 60_000);
    one(&written_both(&f), "a large model");
    for i in 0..15_000 {
        let b = some_glb(&mut d);
        one(&b, &format!("file {i}"));
        for k in 0..2 { let s = spoilt(&mut d, &b); one(&s, &format!("file {i}, spoilt {k}")); let s = said_otherwise(&mut d, &b); one(&s, &format!("file {i}, said otherwise {k}")); }
    }
    println!("{all} .glb files, {read} of them good, {GAVE_UP:?} the Rust gave up at");
}

/// Real ones: recipes built and written, and every .glb that lies about in the repository and in `target`.
#[test]
fn real_models_are_the_same() {
    let mut built = 0;
    for recipe in ["recipes/textures.star", "recipes/modelling.star"] {
        // Painted small: it is the files that count.
        let source = std::fs::read_to_string(std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join(recipe)).unwrap().replace("size=2048", "size=256").replace("size=1024", "size=256");
        let (_, out, _) = relay_art::engine::Engine::default().build(recipe, &source, &[]).unwrap_or_else(|e| panic!("{recipe}: {e}"));
        for o in &out { let b = written_both(&o.built.finished); assert!(read_both(&b, recipe)); built += 1; }
    }
    assert!(built > 0);
    let mut files = tracked(".glb", 100);
    let mut dirs = vec![std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("target/head")];
    while let Some(d) = dirs.pop() { for e in std::fs::read_dir(d).into_iter().flatten().flatten() { let p = e.path(); if p.is_dir() { dirs.push(p) } else if p.extension().is_some_and(|x| x == "glb") { files.push(p) } } }
    let good = files.iter().filter(|f| read_both(&std::fs::read(f).unwrap(), &f.display().to_string())).count();
    println!("{built} models built, {} files, {good} read", files.len());
}

// ---- speed

fn best(what: &str, mut ours: impl FnMut(), mut theirs: impl FnMut()) {
    let time = |f: &mut dyn FnMut()| (0..7).map(|_| { let t = Instant::now(); f(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
    let (a, b) = (time(&mut ours), time(&mut theirs));
    println!("{what:<34} C {a:8.1} ms   Rust {b:8.1} ms   {:.2} times as fast", b / a);
}

#[test]
#[ignore = "a measurement"]
fn speed() {
    use std::hint::black_box;
    let mut d = Dice(77);
    let mut text = String::from("[");
    while text.len() < 20 << 20 { if text.len() > 1 { text.push(',') } let mut t = String::new(); some_json(&mut d, 6, &mut t); if serde_json::from_str::<Value>(&t).is_ok() { text.push_str(&t) } else { text.push('0') } }
    text.push(']');
    let r: Value = serde_json::from_str(&text).unwrap();
    let mut own = Own::new();
    let (mut c, mut w) = (Json { kind: 0, log: 0, n: 0, p: std::ptr::null() }, JsonWrong { why: [0; 160], line: 0, column: 0 });
    assert!(unsafe { json_read(own.m(), text.as_ptr(), text.len(), &mut c, &mut w) });
    best("JSON of 20 MB, read", || { let (mut own, mut c, mut w) = (Own::new(), Json { kind: 0, log: 0, n: 0, p: std::ptr::null() }, JsonWrong { why: [0; 160], line: 0, column: 0 }); assert!(unsafe { json_read(own.m(), text.as_ptr(), text.len(), &mut c, &mut w) }); }, || { black_box(serde_json::from_str::<Value>(&text).unwrap()); });
    for pretty in [false, true] {
        best(if pretty { "JSON of 20 MB, written pretty" } else { "JSON of 20 MB, written" }, || { let mut own = Own::new(); let mut o = JsonOut { m: own.m(), to: Bytes::NONE, pretty, first: true, keyed: false, deep: 0 }; unsafe { json_put(&mut o, &c) }; black_box(o.to.n); }, || { black_box(if pretty { serde_json::to_vec_pretty(&r) } else { serde_json::to_vec(&r) }.unwrap()); });
    }
    let nums: Vec<f32> = (0..1_000_000).map(|_| d.unit()).collect();
    best("a million f32 as text", || { let mut t = [0u8; 64]; for x in &nums { black_box(unsafe { real32_text(*x, t.as_mut_ptr()) }); } }, || { let mut t = Vec::with_capacity(64); for x in &nums { t.clear(); serde_json::to_writer(&mut t, x).unwrap(); black_box(&t); } });
    // A sheet, as models are: neighbours share their corners.
    let side = 388usize;
    let mut f = some_model(&mut Dice(4), 3);
    (f.name, f.mats, f.maps, f.collision) = ("SM_Sheet".into(), vec!["M_a".into(), "M_b".into()], None, vec![]);
    let at = |i: usize| [i % (side + 1), i / (side + 1)].map(|x| x as f32 * 0.01);
    let corner: Vec<u32> = (0..side * side).flat_map(|q| { let a = q / side * (side + 1) + q % side; [a, a + 1, a + side + 2, a, a + side + 2, a + side + 1].map(|x| x as u32) }).collect();
    let n = corner.len() / 3;
    let mut m = Mesh::new();
    m.positions = Arc::new((0..(side + 1) * (side + 1)).map(|i| { let [x, y] = at(i); [x, y, (x * 3.).sin() * y.cos()] }).collect());
    m.face_offsets = Arc::new((0..=n as u32).map(|i| i * 3).collect());
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(corner.iter().map(|c| { let [x, y] = at(*c as usize); let l = (1. + x * x + y * y).sqrt(); [x / l, y / l, 1. / l] }).collect())));
    m.corner_verts = Arc::new(corner.clone());
    m.set_layer("normal", Domain::Corner, m.layer("normal").unwrap().data.clone());
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(corner.iter().map(|c| at(*c as usize)).collect())));
    m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(corner.iter().map(|c| [(c % 200) as u8, 0, 9, 255]).collect())));
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..n as u32).map(|t| t / 1000 % 2).collect())));
    f.mesh = m;
    let b = glb_theirs(&f, 0);
    assert!(b == glb_ours(&f, 0));
    println!("({n} triangles, {} bytes)", b.len());
    best(".glb of 300k triangles, written", || { black_box(glb_ours(&f, 0)); }, || { black_box(glb_theirs(&f, 0)); });
    best(".glb of 300k triangles, read", || { let (mut own, mut g, mut w) = (Own::new(), Box::new(std::mem::MaybeUninit::<Glb>::zeroed()), Wrong([0; 240])); assert!(unsafe { glb_read(own.m(), b.as_ptr(), b.len(), false, DECODE_PNG, g.as_mut_ptr(), &mut w) }); }, || { black_box(solid::read(&b, &|_| None).unwrap()); });
    // Half of it smooth, half with grain on it.
    let px: Vec<u8> = (0..2048 * 2048 * 3).map(|i| { let (x, y) = (i / 3 % 2048, i / 3 / 2048); ((x + y * i % 3) / 9 + if x > 1024 { d.of(7) } else { 0 }) as u8 }).collect();
    for small in [false, true] {
        let ask = PngAsk { wide: 2048, high: 2048, kind: 2, bits: 8, how: small as u32, srgb: false, key: std::ptr::null(), text: std::ptr::null() };
        let (a, b) = written(&px, [2048, 2048], 2, 8, small, false, None);
        println!("({} bytes, {} theirs)", a.len(), b.len());
        best(if small { "PNG of 2048 x 2048, written small" } else { "PNG of 2048 x 2048, written fast" }, || { let (mut own, mut out, mut w) = (Own::new(), Bytes::NONE, Wrong([0; 240])); assert!(unsafe { png_write(own.m(), &ask, px.as_ptr(), px.len(), &mut out, &mut w) }); }, || {
            let mut out = Vec::new();
            let mut e = png::Encoder::new(&mut out, 2048, 2048);
            e.set_color(png::ColorType::Rgb);
            e.set_compression(if small { png::Compression::Balanced } else { png::Compression::Fast });
            e.write_header().and_then(|mut w| w.write_image_data(&px)).unwrap();
            black_box(out);
        });
        best(if small { "and read" } else { "and read (fast)" }, || { let (mut own, mut p, mut w) = (Own::new(), Png { wide: 0, high: 0, kind: 0, bits: 0, row: 0, px: Bytes::NONE }, Wrong([0; 240])); assert!(unsafe { png_read(own.m(), b.as_ptr(), b.len(), true, &mut p, &mut w) }); }, || { black_box(png_theirs(&b, true).unwrap()); });
    }
}

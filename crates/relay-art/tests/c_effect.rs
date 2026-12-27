//! `c/effect` beside `src/effect`: sheets drawn by both, pixel by pixel, what is said of them word by word, and the numbers a game's
//! shader reads. Run by `c/against.sh effect`.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod both;

use both::c::{List, Mem};
use relay_art::effect::{sheet, usual, Ask};
use relay_art::fluid::plume::KINDS;
use std::ffi::{c_char, c_void, CStr};

type V3 = [f32; 3];
#[repr(C)] #[derive(Clone, Copy)]
struct Text { p: *const c_char, n: usize }
#[repr(C)]
struct CAsk { kind: Text, size: u32, frames: u32, cols: u32, fps: f32, looped: bool, color: V3, fire: [V3; 2], glow: f32, thick: f32, wind: f32, seed: u32, pace: f32, sixway: bool, vectors: bool, normal: bool, video: bool }
impl CAsk {
    fn of(a: &Ask) -> CAsk { CAsk { kind: Text { p: a.kind.as_ptr().cast(), n: a.kind.len() }, size: a.size, frames: a.frames, cols: a.cols.unwrap_or(0), fps: a.fps, looped: a.looped, color: a.color, fire: a.fire, glow: a.glow, thick: a.thick, wind: a.wind, seed: a.seed, pace: a.pace, sixway: a.sixway, vectors: a.vectors, normal: a.normal, video: a.video } }
}
#[repr(C)] #[derive(Clone, Copy)]
struct Picture { end: *const c_char, png: List<u8> }
#[repr(C)]
struct CMade { pictures: List<Picture>, told: Text, preview: List<u8>, film: List<List<u8>>, film_size: [usize; 2] }
#[repr(C)]
struct CUsual { color: V3, fire: [V3; 2], pace: f32, looped: bool, thick: f32, glow: f32, fills: [f32; 3] }
extern "C" {
    fn effect_usual(kind: Text) -> CUsual;
    fn effect_draw(m: *mut Mem, a: *const CAsk, threads: u32, out: *mut CMade, w: *mut [c_char; 240]) -> bool;
    fn effect_numbers(m: *mut Mem, a: *const CAsk, steps: List<usize>, cols: usize, one: usize, goes: f32, on: extern "C" fn(*mut c_void, usize) -> f32, of: *mut c_void, threads: u32, out: *mut List<u8>) -> bool;
    fn effect_card(a: *const CAsk, out: *mut f32);
}
fn pixels(b: &[u8]) -> (u32, u32, Vec<u8>) {
    let mut r = png::Decoder::new(std::io::Cursor::new(b)).read_info().unwrap();
    let mut o = vec![0; r.output_buffer_size().unwrap()];
    let i = r.next_frame(&mut o).unwrap();
    (i.width, i.height, o)
}
fn text(t: &Text) -> &str { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast(), t.n) }).unwrap() }

fn both(ask: &Ask, name: &str) -> (usize, usize) {
    let from = std::time::Instant::now();
    let a = sheet::draw(ask);
    let rust = from.elapsed().as_secs_f32();
    let (mut n, mut same) = (0, 0);
    for threads in [1, 8] {
        let mut m = Mem::new();
        let (mut c, mut w) = (unsafe { std::mem::zeroed::<CMade>() }, [0 as c_char; 240]);
        let from = std::time::Instant::now();
        let is = unsafe { effect_draw(&mut *m, &CAsk::of(ask), threads, &mut c, &mut w) };
        let took = from.elapsed().as_secs_f32();
        match &a {
            Err(e) => assert_eq!((is, unsafe { CStr::from_ptr(w.as_ptr()) }.to_str().unwrap()), (false, e.as_str()), "{name}"),
            Ok(a) => {
                assert!(is, "{name}: {:?}", unsafe { CStr::from_ptr(w.as_ptr()) });
                assert_eq!(serde_json::to_string(&a.told).unwrap(), text(&c.told), "{name}");
                assert_eq!(a.pictures.len(), c.pictures.n);
                for ((end, b), p) in a.pictures.iter().map(|p| (p.0, &p.1)).chain([("preview", &a.preview)]).zip(c.pictures.get().iter().copied().chain([Picture { end: c"preview".as_ptr(), png: c.preview }])) {
                    assert_eq!(*end, *unsafe { CStr::from_ptr(p.end) }.to_str().unwrap());
                    let (x, y) = (pixels(b), pixels(p.png.get()));
                    assert_eq!((x.0, x.1), (y.0, y.1), "{name}{end}");
                    if let Some(i) = (0..x.2.len()).find(|i| x.2[*i] != y.2[*i]) { panic!("{name}{end}: byte {i} is {} in Rust and {} in C, {} in all", x.2[i], y.2[i], (0..x.2.len()).filter(|i| x.2[*i] != y.2[*i]).count()) }
                    n += x.2.len();
                    same += (b == p.png.get()) as usize;
                }
                match &a.film {
                    None => assert_eq!(c.film.n, 0),
                    Some((f, size)) => { assert_eq!((*size, f.len()), (c.film_size, c.film.n)); for (a, b) in f.iter().zip(c.film.get()) { assert!(a == b.get(), "{name}: its film"); n += a.len() } }
                }
            }
        }
        println!("{name}: C on {threads} in {took:.2} s, Rust in {rust:.2} s");
    }
    (n, same)
}

#[test]
fn sheets() {
    let (mut n, mut same, mut i) = (0, 0, 0);
    let one = std::env::var("KIND").ok();
    for k in KINDS.iter().copied().chain(["blast"]).filter(|k| one.as_ref().is_none_or(|o| o == k)) {
        let usual_ = Ask::read(&serde_json::json!({"kind": k})).unwrap();
        for (size, frames, more) in [(256, 8, false), (512, 13, true), (128, 1, false)] {
            let mut a = Ask { size, frames, seed: 3 + i, ..usual_.clone() };
            if more { a = Ask { normal: true, video: true, wind: if i % 2 == 0 { 0.6 } else { -0.9 }, thick: a.thick * 1.7, looped: !a.looped, fps: 23.976, cols: (i % 3 == 0).then_some(8), ..a } }
            if size == 128 { a = Ask { sixway: false, vectors: false, thick: 0.05, ..a } }
            let (x, y) = both(&a, &format!("{k} {size} {frames}"));
            (n, same, i) = (n + x, same + y, i + 1);
        }
    }
    let a = Ask::read(&serde_json::json!({"kind": "steam", "size": 128})).unwrap();
    both(&a, "too many frames");
    both(&Ask { frames: 4, pace: 0.1, ..a }, "too slow");
    println!("{n} bytes of pixels alike; {same} files alike to the byte");
}

#[test]
fn what_a_shader_reads() {
    extern "C" fn on(_: *mut c_void, i: usize) -> f32 { 1. - i as f32 * 0.1 }
    let mut n = 0;
    for k in KINDS.iter().copied().chain(["blast"]) {
        let ask = Ask::read(&serde_json::json!({"kind": k, "seed": 5, "wind": 0.2})).unwrap();
        let c = CAsk::of(&ask);
        let u = unsafe { effect_usual(c.kind) };
        let v = usual(k);
        assert_eq!((u.color, u.fire, u.pace, u.looped, u.thick, u.glow, u.fills), (v.color, v.fire, v.pace, v.looped, v.thick, v.glow, v.fills), "{k}");
        let mut card = [0f32; 3];
        unsafe { effect_card(&c, card.as_mut_ptr()) };
        assert_eq!(card, sheet::card(&ask));
        for (steps, cols, one) in [(vec![2, 9, 30], 2, 48), (vec![14], 1, 64), (vec![1, 3, 5, 20, 60], 4, 32)] {
            let a = sheet::numbers(&ask, &steps, cols, one, 0.16, |i| on(std::ptr::null_mut(), i));
            for threads in [1, 8] {
                let (mut m, mut out) = (Mem::new(), [List { p: std::ptr::null_mut(), n: 0, cap: 0 }; 3]);
                assert!(unsafe { effect_numbers(&mut *m, &c, List::of(&steps), cols, one, 0.16, on, std::ptr::null_mut(), threads, out.as_mut_ptr()) });
                for (a, b) in a.iter().zip(&out) { assert!(a == b.get(), "{k} {steps:?}, {} and {}", a.len(), b.n); n += a.len() }
            }
        }
    }
    println!("{n} bytes alike");
}

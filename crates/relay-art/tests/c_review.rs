//! `c/review` beside `src/review`: subjects cut out of made-up paintings by every way there is of saying where they are, and two such
//! pictures told apart. Run by `c/against.sh review`.
use relay_art::review::{compare as cmp, cut};
use relay_art::review::{body, see};
use relay_mesh::{Data, Domain, Mesh};
use serde_json::{json, Value};
use std::ffi::{c_char, c_void, CStr, CString};

#[repr(C)] #[derive(Clone, Copy)] pub struct L<T> { p: *const T, n: usize, cap: usize }
impl<T> L<T> { fn of(v: &[T]) -> L<T> { L { p: v.as_ptr(), n: v.len(), cap: v.len() } } fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } fn none() -> L<T> { L { p: std::ptr::null(), n: 0, cap: 0 } } }
#[repr(C, align(16))] pub struct Mem([u64; 16]);
type Json = [u64; 5];
#[repr(C)] struct CPlate { w: usize, h: usize, px: L<[u8; 4]>, by: f32 }
#[repr(C)] struct CCut { w: usize, h: usize, mask: L<bool>, how: *const c_char, sure: f32, notes: L<*const c_char>, runs: [bool; 4] }
#[repr(C)] #[derive(Debug, Clone, Copy)] struct CLump { n: usize, b: [usize; 4], mid: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct CSide { px: L<[u8; 4]>, on: L<bool>, lab: L<[f32; 3]> }
#[repr(C)] struct CGround { w: usize, h: usize, want: CSide, mine: CSide, threads: u32 }
#[repr(C)] struct CKnown { part: L<u32>, region: L<u32>, metre: L<f32> }
#[repr(C)] #[derive(Clone, Copy)] struct COff { part: u32, region: u32, way: u32, by: f32, none: bool, len: usize, at: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct COnly { want: bool, size: [f32; 2], part_of: f32, at: [f32; 2], b: [usize; 4], region: u32, part: u32, colour: *const c_char }
#[repr(C)] #[derive(Clone, Copy)] struct CData { kind: u32, list: L<u32> }
#[repr(C)] #[derive(Clone, Copy)] struct CLayer { name: *const c_char, by: u32, data: CData }
#[repr(C)] #[derive(Clone, Copy)] struct CMesh { at: L<[f32; 3]>, from: L<u32>, corners: L<u32>, layers: L<CLayer> }
#[repr(C)] struct CPiece { name: *const c_char, mat: *const c_char, kind: u32, line: u32, col: u32, tris: L<u32>, bone: i64 }
#[repr(C)] struct CBody { name: *const c_char, mesh: *const CMesh, parts: L<CPiece>, part: L<u32>, region: L<u8>, regions: L<*const c_char>, mats: L<*const c_char>, looks: L<c_void8>, painted: bool, figure: *const c_void }
#[allow(non_camel_case_types)] type c_void8 = u8;
#[repr(C)] #[derive(Clone, Copy)] struct CEye { at: [f32; 3], right: [f32; 3], up: [f32; 3], back: [f32; 3], half: [f32; 2], off: [f32; 2], flat: bool, lens: f32, focus: f32, goes: bool, go: [f32; 9] }
#[repr(C)] #[derive(Clone, Copy)] struct CCam { eye: CEye, off: [f32; 2] }
#[repr(C)] struct CSeen { w: usize, h: usize, tri: L<u32>, z: L<f32> }
#[repr(C)] struct CPhoto { w: usize, h: usize, px: L<[u8; 4]> }
#[repr(C)] #[derive(Clone, Copy)] struct CLight { turn: f32, tilt: f32, key: f32 }
#[repr(C)] struct Text { p: *const u8, n: usize }
#[repr(C)] struct Maker { of: *mut c_void, shelf: *mut c_void, recipe: unsafe extern "C" fn(*mut c_void, *mut Mem, *const c_char, *const u8, usize, *mut *const c_void, *mut [u64; 4]) -> bool, more: [*const c_void; 7] }
#[repr(C)] struct COut { m: *mut Mem, to: L<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CFault { check: *const c_char, worth: f32, stops: bool, part: *const c_char, text: *const c_char, fix: *const c_char, at_is: bool, at: [f32; 3], near: f32, sided: bool, way: [f32; 2], clip: *const c_char, time: f32 }
#[repr(C)] struct CPrint { name: *const c_char, said: *const c_void, w: usize, h: usize, px: L<[u8; 4]> }
type Thing = extern "C" fn(*const Snapper, *mut Mem, *const c_char, *const c_char, *mut (*const CBody, *const c_char), *mut *const c_void) -> bool;
#[repr(C)] struct BriefMaker { of: *const Snapper, thing: Thing }
type Prints = extern "C" fn(*const Snapper, *mut Mem, *const c_char, Text, *mut L<CPrint>, *mut *const c_void) -> bool;
#[repr(C)] struct SnapMaker { of: *const Snapper, prints: Prints }
#[repr(C)] struct CSaid { body: *const CBody, found: L<CFault>, cost: *const c_void }
#[repr(C)] struct Set { threads: u32, shelf: *const c_char }
extern "C" {
    fn make_open(set: *const Set) -> *mut c_void;
    fn make_close(t: *mut c_void);
    fn ask_maker(t: *mut c_void) -> Maker;
    fn star_open(m: *mut Mem, set: *const c_void) -> *mut c_void;
    fn ask_known(m: *mut Mem, s: *mut c_void, of: *const c_void, name: *const c_char, out: *mut *const c_void, why: *mut *const c_char) -> bool;
    fn review_asset(m: *mut Mem, name: *const c_char, mesh: *const CMesh, mats: *const *const c_char, n: usize, r: *const c_void, text: Text) -> CBody;
    fn review_looks(m: *mut Mem, b: *mut CBody, glb: *const u8, n: usize, shelf: *mut c_void, threads: u32);
    fn review_find(m: *mut Mem, s: *mut c_void, b: *const CBody, what: *const c_char, out: *mut L<u32>, why: *mut *const c_char) -> bool;
    fn review_sprinkle(m: *mut Mem, tris: *const [[f32; 3]; 3], n: usize, most: usize) -> L<([f32; 3], [f32; 3], u32)>;
    fn review_size(s: *const CMesh) -> f32;
    fn measure_ask(m: *mut Mem, star: *mut c_void, b: *const CBody, q: *const Json, threads: u32, why: *mut *const c_char) -> *const c_void;
    fn fault_look(m: *mut Mem, b: *const CBody, lods: *const CMesh, n: usize, on: *const c_void, threads: u32, cost: *mut *const c_void) -> L<CFault>;
    fn fault_on(m: *mut Mem, star: *mut c_void, name: *const c_char, why: *mut *const c_char) -> *const c_void;
    fn fault_close(m: *mut Mem, star: *mut c_void, b: *const CBody, f: *const CFault, w: usize, threads: u32, out: *mut CPhoto, on: *mut [f32; 2]) -> bool;
    fn stuff_doc(m: *mut Mem, j: *const Json) -> *const c_void;
    static TOPIC_REVIEW: c_char;
    fn match_call(m: *mut Mem, star: *mut c_void, root: *const c_char, req: *const Json, k: *const BriefMaker, threads: u32) -> *const c_void;
    fn brief_call(m: *mut Mem, star: *mut c_void, root: *const c_char, req: *const Json, k: *const BriefMaker, threads: u32) -> *const c_void;
    fn folder_fail(m: *mut Mem, why: *const c_char) -> *const c_void;
    fn snap_print(m: *mut Mem, b: *const CBody, key: *const c_char, threads: u32) -> CPrint;
    fn snap_call(m: *mut Mem, star: *mut c_void, root: *const c_char, req: *const Json, k: *const SnapMaker) -> *const c_void;
    fn verdict_known(m: *mut Mem, found: *const Json, clip: *const c_char, out: *mut L<CFault>);
    fn verdict_of(m: *mut Mem, root: *const c_char, rel: *const c_char, file: bool, all: *const CSaid, n: usize, leaves: *const [u64; 3], brief: *const c_void, inline: bool, threads: u32) -> *const c_void;
    fn leave_read(m: *mut Mem, star: *mut c_void, req: *const Json, out: *mut [u64; 3], why: *mut *const c_char) -> bool;
    fn stuff_doc_put(o: *mut COut, d: *const c_void);
    fn see_eye(m: *mut Mem, s: *const CMesh, turn: f32, tilt: f32, size: *const [usize; 2], fill: f32) -> CCam;
    fn see_crop(c: *const CCam, b: *const [f32; 4]) -> CCam;
    fn see_seen(m: *mut Mem, s: *const CMesh, cam: *const CCam, size: *const [usize; 2], ask: *const c_void, threads: u32) -> CSeen;
    fn see_photo(m: *mut Mem, b: *const CBody, s: *const CMesh, cam: *const CCam, size: *const [usize; 2], fine: usize, light: CLight, threads: u32) -> CPhoto;
    fn see_facing(m: *mut Mem, s: *const CMesh, cam: *const CCam, g: *const CSeen, threads: u32) -> L<[f32; 3]>;
    fn see_paper(m: *mut Mem, w: usize, h: usize) -> CPhoto;
    fn see_put(p: *mut CPhoto, of: *const CPhoto, x: usize, y: usize);
    fn see_fill(p: *mut CPhoto, x: usize, y: usize, w: usize, h: usize, c: [u8; 4]);
    fn see_frame(p: *mut CPhoto, x: i64, y: i64, w: i64, h: i64, c: [u8; 4]);
    fn see_say(p: *mut CPhoto, text: *const c_char, x: i64, y: i64, big: i64, c: [u8; 4]) -> i64;
    fn see_png(m: *mut Mem, p: *const CPhoto) -> L<u8>;
    fn see_clear(m: *mut Mem, p: *const CPhoto) -> L<u8>;
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn json_read(m: *mut Mem, text: *const u8, n: usize, out: *mut Json, w: *mut [u64; 22]) -> bool;
    fn snap_read(m: *mut Mem, file: *const u8, n: usize, side: usize, threads: u32, out: *mut CPlate, why: *mut *const c_char) -> bool;
    fn subject_of(m: *mut Mem, p: *const CPlate, says: *const Json, mask: *const u8, n: usize, threads: u32, out: *mut CCut, why: *mut *const c_char) -> bool;
    fn subject_bounds(c: *const CCut, out: *mut [usize; 4]);
    fn subject_labs(px: *const [u8; 4], n: usize, threads: u32, out: *mut [f32; 3]);
    fn subject_pieces(m: *mut Mem, on: *const bool, w: usize, h: usize, corners: bool, of: *mut L<u32>, out: *mut L<CLump>);
    fn subject_far(m: *mut Mem, on: *const bool, w: usize, h: usize, threads: u32, far: *mut L<f32>, at: *mut L<u32>);
    fn sides_side(m: *mut Mem, px: L<[u8; 4]>, on: L<bool>, threads: u32) -> CSide;
    fn sides_meets(g: *const CGround) -> f32;
    fn sides_outline(m: *mut Mem, g: *const CGround, k: *const CKnown, apart: *const L<bool>, whole: unsafe extern "C" fn(*const c_void, u32, u32) -> bool, of: *const c_void) -> L<COff>;
    fn sides_only(m: *mut Mem, g: *const CGround, k: *const CKnown, metre: f32, apart: *mut L<bool>) -> L<COnly>;
    fn sides_mend(g: *mut CGround);
    fn sides_widths(m: *mut Mem, g: *const CGround, rows: usize) -> L<[f32; 3]>;
    fn sides_spread(m: *mut Mem, g: *const CGround, region: *const L<u32>) -> L<u32>;
    fn sides_called(c: [f32; 3]) -> *const c_char;
    fn sides_like(a: [f32; 3], b: [f32; 3]) -> bool;
    fn sides_shade(m: *mut Mem, a: [f32; 3], b: [f32; 3]) -> *const c_char;
    fn sides_colours(m: *mut Mem, px: *const L<[f32; 3]>, n: usize) -> L<[f32; 4]>;
    fn sides_share(px: *const L<[f32; 3]>, c: [f32; 3]) -> f32;
    fn sides_moved(a: *const L<[f32; 3]>, b: *const L<[f32; 3]>) -> f32;
    fn sides_detail(m: *mut Mem, s: *const CSide, w: usize, h: usize, threads: u32, out: *mut [L<f32>; 3]);
    fn sides_lit(l: *const L<f32>, n: *const L<[f32; 3]>, on: *const L<bool>, out: *mut [f32; 3]) -> bool;
    fn sides_together(a: *const L<f32>, b: *const L<f32>, on: *const L<bool>) -> f32;
}
fn mem() -> Mem { let mut m = Mem([0; 16]); unsafe { mem_open(&mut m) }; m }
/// A mesh as the C has it, with what it points to.
struct Held { mesh: CMesh, _names: Vec<CString>, _layers: Vec<CLayer>, _from: Vec<u32> }
fn held(m: &Mesh) -> Held {
    fn raw<T>(v: &[T]) -> L<u32> { let l = L::of(v); L { p: l.p.cast(), n: l.n, cap: l.cap } }
    let names: Vec<CString> = m.layers.iter().map(|l| CString::new(&*l.name).unwrap()).collect();
    let layers: Vec<CLayer> = m.layers.iter().zip(&names).map(|(x, n)| {
        let (kind, list) = match &x.data { Data::F32(v) => (0, raw(v)), Data::V2(v) => (1, raw(v)), Data::V3(v) => (2, raw(v)), Data::Rgba8(v) => (3, raw(v)), Data::U32(v) => (4, raw(v)) };
        CLayer { name: n.as_ptr(), by: match x.domain { Domain::Point => 0, Domain::Face => 1, Domain::Corner => 2 }, data: CData { kind, list } }
    }).collect();
    let from: Vec<u32> = (0..=m.faces() as u32).map(|i| i * 3).collect();
    Held { mesh: CMesh { at: L::of(&m.positions), from: L::of(&from), corners: L::of(&m.corner_verts), layers: L::of(&layers) }, _names: names, _layers: layers, _from: from }
}
unsafe fn t(p: *const c_char) -> String { CStr::from_ptr(p).to_str().unwrap().to_string() }
fn bits(v: &[f32]) -> Vec<u32> { v.iter().map(|x| if x.is_nan() { 1 } else { x.to_bits() }).collect() }
fn unlike(a: &[f32], b: &[f32]) -> Option<(usize, f32, f32)> { if a.len() != b.len() { return Some((usize::MAX, a.len() as f32, b.len() as f32)) } (0..a.len()).find(|i| bits(&a[*i..=*i]) != bits(&b[*i..=*i])).map(|i| (i, a[i], b[i])) }

/// A figure of a kind before a ground of a kind, both brushed over; and where it is.
fn painted(w: usize, h: usize, kind: usize, ground: usize, by: f32) -> (Vec<[u8; 4]>, Vec<bool>) {
    let is = |u: f32, v: f32| match kind % 4 {
        0 => ((u - 0.5) * 2.).powi(2) + (v - 0.18).powi(2) < 0.006 || v > 0.25 && v < 0.9 && (u - 0.5).abs() < 0.08 + by + (v - 0.25) * 0.15 || (0.09..0.115).contains(&((u - 0.5) * 0.75).hypot(v - 0.18)),
        1 => { let head = ((u - 0.5) * 0.625 / 0.075).powi(2) + ((v - 0.16) / 0.095).powi(2) < 1.; let body = v > 0.24 && (u - 0.5).abs() < 0.17 + by - 0.12 * (v - 0.3).max(0.) * (0.75 - v).max(0.) * 8.; head || body || v > 0.27 && v < 0.72 && ((u - 0.5).abs() - 0.2 - (v - 0.27) * 0.25).abs() < 0.045 }
        2 => (u - 0.3 - by).hypot(v - 0.4) < 0.2 || (u - 0.75).abs() + (v - 0.7).abs() < 0.12,
        _ => (0.05..0.97 - by).contains(&u) && (0.04..0.98).contains(&v),
    };
    let brush = |x: usize, y: usize, s: f32| ((x as f32 * 0.31 + y as f32 * 0.17).sin() * (x as f32 * 0.07 - y as f32 * 0.23).cos()) * s;
    let mut on = Vec::new();
    let px = (0..w * h).map(|i| {
        let (x, y) = (i % w, i / w);
        let (u, v) = (x as f32 / w as f32, y as f32 / h as f32);
        on.push(is(u, v));
        let rock = (u * 9. + (v * 7.).sin()).sin() * (v * 11. + (u * 5.).cos()).cos();
        let c = if is(u, v) { let f = brush(x, y, 0.03) + ((u * 40.).sin() * (v * 23.).cos()) * 0.05; (if v < 0.25 { [0.8, 0.62, 0.3] } else if (v * 14.).fract() < 0.3 { [0.75, 0.6, 0.25] } else if ground == 4 { [0.8, 0.79, 0.74] } else { [0.42, 0.1, 0.12] }).map(|k| k + f) } else {
            let d = (u - 0.5).hypot(v - 0.4);
            (match ground { 0 => [0.62 - d * 0.5, 0.64 - d * 0.5, 0.66 - d * 0.45], 1 => [0.35 + v * 0.3, 0.42 + v * 0.1, 0.55 - v * 0.2], 2 => [0.93, 0.92, 0.9], 3 => [0.45, 0.12, 0.13], 5 => [0.; 3], _ => if (u - 0.5).abs() > 0.3 && rock > 0. { [0.24 + rock * 0.12, 0.2 + rock * 0.1, 0.15] } else { [0.62 + rock * 0.1, 0.65 + rock * 0.1, 0.58 + rock * 0.09] } }).map(|k: f32| k + brush(y, x, 0.025))
        };
        let c = c.map(|k| (k.clamp(0., 1.) * 255.) as u8);
        [c[0], c[1], c[2], if ground == 5 && !is(u, v) { 0 } else { 255 }]
    }).collect();
    (px, on)
}
fn png(w: usize, h: usize, px: &[[u8; 4]]) -> Vec<u8> { relay_art::view::png(&relay_art::view::Sheet { width: w as u32, height: h as u32, rgba: px.as_flattened().to_vec(), panes: Vec::new() }) }

#[test]
fn subjects_cut_out() {
    let named = json!({"head_top": [0.5, 0.065], "chin": [0.5, 0.255], "shoulder_l": [0.7, 0.29], "shoulder_r": [0.3, 0.29], "pelvis": [0.5, 0.62], "wrist_l": [0.81, 0.7], "wrist_r": [0.19, 0.7]});
    let asks = [Value::Null, json!({"landmarks": named}), json!({"box": [0.12, 0.05, 0.88, 1.]}), json!({"box": [30, 20, 180, 190], "landmarks": named}), json!({"polygon": [[0.25, 0.25], [0.75, 0.2], [0.8, 0.75], [0.25, 0.7], [0.4, 0.5]]}), json!({"polygon": [[20, 20], [40, 20.5], [40, 40]]}),
        json!({"polygon": [[1, 2]]}), json!({"polygon": 3}), json!({"polygon": [[900, 900], [901, 900], [901, 901]]}), json!({"box": [900, 900, 901, 901]}), json!({"box": "all"}), json!({"box": [1, 2, 3]}), json!({"box": null, "landmarks": {"neck": [90, 60], "hip_l": [100, 130], "hip_r": [80, 130], "elbow_l": [120, 90], "wrist_l": [125, 120], "knee_l": [100, 160], "sole_l": [101, 190], "ankle_r": [80, 185], "odd": 3}}), json!({"landmarks": {"shoulder_l": [0.6, 0.3], "shoulder_r": [0.4, 0.3], "knee_r": [0.45, 0.8]}}), json!({"landmarks": []})];
    let (mut good, mut bad, mut took) = (0, 0, [0.; 2]);
    for (i, (kind, ground, w, h, side)) in [(0, 0, 200, 260, 640), (0, 1, 360, 480, 300), (1, 4, 300, 480, 480), (1, 2, 200, 200, 200), (2, 4, 330, 210, 640), (3, 0, 200, 200, 640), (2, 5, 128, 90, 640), (0, 3, 200, 300, 640), (3, 4, 40, 31, 640), (1, 0, 500, 640, 600)].into_iter().enumerate() {
        let (px, on) = painted(w, h, kind, ground, 0.);
        let file = png(w, h, &px);
        let p = cut::Plate::read(&file, side).unwrap();
        let mask = |f: &dyn Fn(bool) -> [u8; 4], w2: usize| png(w2, h, &(0..w2 * h).map(|i| f(on[(i / w2) * w + (i % w2) * w / w2])).collect::<Vec<_>>());
        let masks = [mask(&|o| if o { [255; 4] } else { [0, 0, 0, 255] }, w), mask(&|o| if o { [9, 9, 9, 255] } else { [0; 4] }, w), mask(&|_| [255; 4], w), mask(&|_| [0, 0, 0, 255], w), mask(&|_| [255; 4], w / 2), file[..40].to_vec()];
        let all = asks.iter().map(|a| (a, None)).chain(masks.iter().map(|m| (&Value::Null, Some(m.as_slice())))).filter(|_| true).enumerate().filter(|(j, _)| i == 0 || (i + j) % 6 == 0 || *j == 0);
        for (j, (says, mask)) in all {
            let text = says.to_string();
            unsafe {
                let (mut m, mut q, mut c, mut why): (Mem, CPlate, CCut, *const c_char) = (mem(), std::mem::zeroed(), std::mem::zeroed(), std::ptr::null());
                let (mut js, mut w8) = ([0u64; 5], [0u64; 22]);
                assert!(json_read(&mut m, text.as_ptr(), text.len(), &mut js, &mut w8));
                assert!(snap_read(&mut m, file.as_ptr(), file.len(), side, 3, &mut q, &mut why));
                assert_eq!((p.w, p.h, p.by.to_bits()), (q.w, q.h, q.by.to_bits()));
                assert!(p.rgba == q.px.get());
                let t0 = std::time::Instant::now();
                let a = cut::Cut::of(&p, says, mask);
                took[0] += t0.elapsed().as_secs_f64();
                let t0 = std::time::Instant::now();
                let b = subject_of(&mut m, &q, &js, mask.map_or(std::ptr::null(), |m| m.as_ptr()), mask.map_or(0, |m| m.len()), 3, &mut c, &mut why);
                took[1] += t0.elapsed().as_secs_f64();
                if std::env::var("SLOW").is_ok() { println!("{i} {j} {took:.2?} {text:.60}") }
                match a {
                    Ok(a) => {
                        assert!(b, "{i} {j} {text}: {}", t(why));
                        let off = a.mask.iter().zip(c.mask.get()).filter(|x| x.0 != x.1).count();
                        assert_eq!((off, a.mask.len(), a.how.to_string(), a.sure, a.notes.clone(), a.runs), (0, c.mask.n, t(c.how), c.sure, c.notes.get().iter().map(|n| t(*n)).collect::<Vec<_>>(), c.runs), "{i} {j} {text}");
                        let mut o = [0; 4];
                        subject_bounds(&c, &mut o);
                        assert_eq!(o, a.bounds());
                        good += 1;
                    }
                    Err(e) => { assert!(!b, "{i} {j} {text}: {e}"); let is = t(why); assert!(e == is || is.contains("a broken PNG") || is.contains("mask: "), "{e}\n{is}"); bad += 1 }
                }
                mem_close(&mut m);
            }
        }
    }
    assert!(good > 20 && bad > 8);
    println!("cut: {good} subjects alike to the pixel, {bad} refused alike; seconds, the Rust and the C {took:.2?}");
}

#[test]
fn masks() {
    let mut s = 9u64;
    let mut r = move || { s ^= s << 13; s ^= s >> 7; s ^= s << 17; s >> 40 };
    for i in 0..300 {
        let (w, h, n) = (1 + r() as usize % 70, 1 + r() as usize % 70, 1 + r() % 60);
        let m: Vec<bool> = (0..w * h).map(|_| if i % 2 == 0 { r() % n == 0 } else { r() % 60 > n } && i != 7).collect();
        unsafe {
            let mut c = mem();
            let (mut d, mut at, mut of, mut l) = (L::none(), L::none(), L::none(), L::none());
            let (e, f) = cut::far(&m, w, h);
            subject_far(&mut c, m.as_ptr(), w, h, 2, &mut d, &mut at);
            assert_eq!((unlike(&e, d.get()), &f[..]), (None, at.get()), "{i}");
            let (e, f) = cut::pieces(&m, w, h, i % 3 == 0);
            subject_pieces(&mut c, m.as_ptr(), w, h, i % 3 == 0, &mut of, &mut l);
            assert_eq!(e, of.get());
            assert_eq!(f.iter().map(|x| (x.n, x.b, x.mid.map(f32::to_bits))).collect::<Vec<_>>(), l.get().iter().map(|x| (x.n, x.b, x.mid.map(f32::to_bits))).collect::<Vec<_>>());
            mem_close(&mut c);
        }
    }
    let px: Vec<[u8; 4]> = (0..1 << 21).map(|i| [(i >> 14) as u8 * 2, (i >> 7) as u8 * 2, i as u8 * 2 + 1, 0]).collect();
    let mut out = vec![[0f32; 3]; px.len()];
    unsafe { subject_labs(px.as_ptr(), px.len(), 3, out.as_mut_ptr()) };
    for (p, o) in px.iter().zip(&out) { let l = cut::lab([p[0], p[1], p[2]]); assert_eq!(l.map(f32::to_bits), o.map(f32::to_bits), "{p:?}"); unsafe { assert_eq!(cmp::called(l), t(sides_called(l))) } }
}

unsafe extern "C" fn whole(_: *const c_void, part: u32, way: u32) -> bool { part % 3 == 0 && way < 2 }
fn side(px: &[[u8; 4]], on: &[bool]) -> cmp::Side { cmp::Side::new(px.to_vec(), on.to_vec()) }
#[test]
fn told_apart() {
    let (mut offs, mut onlys) = (0, 0);
    for i in 0..60usize {
        let (w, h) = (90 + i * 7 % 130, 120 + i * 11 % 170);
        let (a, mut on) = painted(w, h, i % 3, i / 3 % 5, (i % 5) as f32 * 0.02);
        let (b, mine) = painted(w, h, if i % 9 == 0 { i + 1 } else { i } % 3, i / 2 % 5, 0.);
        if i % 4 == 0 { for y in h / 30..h / 7 { for x in w / 20..w / 4 { on[y * w + x] = true } } }
        if i == 50 { on.fill(false) }
        let mut g = cmp::Ground { w, h, want: side(&a, &on), mine: side(&b, &mine) };
        let part: Vec<u32> = (0..w * h).map(|p| if mine[p] { (p / w / 40) as u32 } else { u32::MAX }).collect();
        let region: Vec<u32> = (0..w * h).map(|p| if mine[p] { (p % w / 50 + p / w / 60 * 9) as u32 } else { u32::MAX }).collect();
        let k = cmp::Known { part, region, metre: (0..w * h).map(|p| 0.01 + p as f32 * 1e-7).collect() };
        unsafe {
            let mut m = mem();
            let (x, y) = (sides_side(&mut m, L::of(&a), L::of(&on), 2), sides_side(&mut m, L::of(&b), L::of(&mine), 2));
            let mut on2 = on.clone();
            let mut c = CGround { w, h, want: CSide { on: L { p: on2.as_mut_ptr(), n: on2.len(), cap: on2.len() }, ..x }, mine: y, threads: 3 };
            for round in 0..2 {
                assert_eq!(g.meets().to_bits(), sides_meets(&c).to_bits());
                let ck = CKnown { part: L::of(&k.part), region: L::of(&k.region), metre: L::of(&k.metre) };
                let (o, away) = g.only(&k, 0.01);
                let mut away2 = L::none();
                let o2 = sides_only(&mut m, &c, &ck, 0.01, &mut away2);
                assert!(away == away2.get(), "{i} {round}");
                let f = |x: &[f32; 2]| x.map(f32::to_bits);
                assert_eq!(o.iter().map(|o| (o.want, f(&o.size), o.share.to_bits(), f(&o.at), o.b, o.region, o.part, o.colour.clone())).collect::<Vec<_>>(), o2.get().iter().map(|o| (o.want, f(&o.size), o.part_of.to_bits(), f(&o.at), o.b, o.region, o.part, t(o.colour))).collect::<Vec<_>>(), "{i} {round}");
                onlys += o.len();
                let v = g.outline(&k, &away, &|p, w| p % 3 == 0 && (w as u32) < 2);
                let v2 = sides_outline(&mut m, &c, &ck, &L::of(&away), whole, std::ptr::null());
                assert_eq!(v.iter().map(|o| (o.part, o.region, o.way as u32, o.by.to_bits(), o.none, o.long, f(&o.at))).collect::<Vec<_>>(), v2.get().iter().map(|o| (o.part, o.region, o.way, o.by.to_bits(), o.none, o.len, f(&o.at))).collect::<Vec<_>>(), "{i} {round}");
                offs += v.len();
                assert_eq!(g.widths(9).iter().map(|w| [w.0, w.1, w.2]).collect::<Vec<_>>(), sides_widths(&mut m, &c, 9).get(), "{i}");
                assert_eq!(g.spread(&k.region), sides_spread(&mut m, &c, &L::of(&k.region)).get());
                g.mend();
                sides_mend(&mut c);
                assert!(g.want.on == c.want.on.get(), "{i} {round}: mended");
            }
            let d = cmp::detail(&g.mine, w, h);
            let mut d2 = [L::none(); 3];
            sides_detail(&mut m, &c.mine, w, h, 3, &mut d2);
            for b in 0..3 { assert_eq!(unlike(&d[b], d2[b].get()), None, "{i} {b}") }
            let some = |s: &cmp::Side| s.lab.iter().zip(&s.on).filter(|x| *x.1).map(|x| *x.0).collect::<Vec<_>>();
            let (p, q) = (some(&g.want), some(&g.mine));
            for n in 1..6 { assert_eq!(cmp::main_colours(&p, n).iter().map(|c| [c.0[0], c.0[1], c.0[2], c.1].map(f32::to_bits)).collect::<Vec<_>>(), sides_colours(&mut m, &L::of(&p), n).get().iter().map(|c| c.map(f32::to_bits)).collect::<Vec<_>>(), "{i} {n}") }
            assert_eq!(cmp::moved(&p, &q).to_bits(), sides_moved(&L::of(&p), &L::of(&q)).to_bits());
            for j in (0..q.len()).step_by(97) {
                let (u, v) = (q[j], *p.get(j / 2).unwrap_or(&[0.5, 0., 0.]));
                assert_eq!(cmp::share_of(&p, &u).to_bits(), sides_share(&L::of(&p), u).to_bits());
                assert_eq!(cmp::like(&u, &v), sides_like(u, v));
                let s = sides_shade(&mut m, u, v);
                assert_eq!(cmp::shade(&u, &v), (!s.is_null()).then(|| t(s)));
            }
            let (l, l2): (Vec<f32>, Vec<f32>) = (g.mine.lab.iter().map(|c| c[0]).collect(), g.want.lab.iter().map(|c| c[0]).collect());
            let n: Vec<[f32; 3]> = (0..w * h).map(|p| if p % 11 == 0 { [0.; 3] } else { relay_mesh::math::unit([(p % w) as f32 / w as f32 - 0.5, 0.3 - (p / w) as f32 / h as f32, 0.4]) }).collect();
            let mut o = [0f32; 3];
            let is = sides_lit(&L::of(&l), &L::of(&n), &L::of(&mine), &mut o);
            assert_eq!(cmp::lit_from(&l, &n, &mine).map(|x| [x.0, x.1, x.2].map(f32::to_bits)), is.then(|| o.map(f32::to_bits)));
            assert_eq!(cmp::together(&l, &l2, &mine).to_bits(), sides_together(&L::of(&l), &L::of(&l2), &L::of(&mine)).to_bits());
            mem_close(&mut m);
        }
    }
    println!("told apart: 60 pairs, {offs} stretches of outline and {onlys} things of one alone, alike");
}

const KIT: &str = r#"
a = Asset("SM_Kit")
plate_l = solid.box((0.2, 0.05, 0.3))
a.add(plate_l.move((0.4, 0, 0.5)), "Gold")
a.add(plate_l.move((-0.4, 0, 0.5)), "Gold")
a.add(solid.box((0.3, 0.3, 0.3)), "Steel")
a.add(solid.cyl(0.05, 0.9), mat = "M_Oak")
a.add(
    shape = solid.box((0.1, 0.4, 0.1)),
    mat = "Glass")
a.box((0.1, 0.1, 1.2), mat="Oak")
a.box((0.1, 0.12, 1.1), mat="Oak")
a.done()
b = Asset("SM_Flat")
b.box((2, 0.4, 0.1), mat="Brass")
b.box((0.4, 0.4, 0.4), at=(0, 0, 0.6), mat="Lamp")
b.done()
"#;
#[test]
fn bodies_seen() {
    let read = |n: &str| std::fs::read_to_string(format!("recipes/{n}")).unwrap();
    let files = [("kit.star", KIT.to_string(), 9), ("modelling.star", read("modelling.star"), 4), ("sculpt.star", read("sculpt.star"), 2), ("textures.star", read("textures.star"), 2), ("home.star", read("home.star"), 3)];
    let e = relay_art::engine::Engine::default();
    let make = unsafe { make_open(&Set { threads: 3, shelf: std::ptr::null() }) };
    let maker = unsafe { ask_maker(make) };
    let (mut seen, mut pictures, mut finds, mut took) = (0, 0, 0, [0.; 2]);
    for (file, text, most) in &files {
        if !std::env::var("ONLY").map_or(true, |o| file.contains(&o)) { continue }
        let names: Vec<String> = e.recipe(file, text).unwrap().assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.clone()).take(*most).collect();
        let (r, built, _) = e.build(file, text, &names).unwrap();
        for (i, made) in built.iter().enumerate() {
            let b = &made.built;
            let of = r.assets.iter().find(|a| a.name == b.finished.name);
            for bare in [false, true] {
                // Another text, or the Rust has the one it kept.
                let (whole, longer) = (text.as_str(), format!("{text}\n"));
                let text: &str = if bare { &longer } else { whole };
                let body = body::Body::asset(b, if bare { None } else { of }, text);
                let s = body.stand(None).unwrap();
                let (mesh, name, cfile) = (held(&b.finished.mesh), CString::new(b.finished.name.as_str()).unwrap(), CString::new(*file).unwrap());
                let mats: Vec<CString> = b.finished.mats.iter().map(|m| CString::new(m.as_str()).unwrap()).collect();
                let ptrs: Vec<*const c_char> = mats.iter().map(|m| m.as_ptr()).collect();
                unsafe {
                    let mut m = mem();
                    let star = star_open(&mut m, std::ptr::null());
                    let (mut rec, mut asset, mut why) = (std::ptr::null(), std::ptr::null(), std::ptr::null());
                    assert!((maker.recipe)(maker.of, &mut m, cfile.as_ptr(), text.as_ptr(), text.len(), &mut rec, &mut [0; 4]), "{file}");
                    if !bare && of.is_some() { assert!(ask_known(&mut m, star, rec, name.as_ptr(), &mut asset, &mut why)) }
                    let mut c = review_asset(&mut m, name.as_ptr(), &mesh.mesh, ptrs.as_ptr(), ptrs.len(), asset, Text { p: text.as_ptr(), n: text.len() });
                    let what = format!("{file} {} {bare}", b.finished.name);
                    assert_eq!(body.part, c.part.get(), "{what}");
                    assert_eq!(body.region, c.region.get(), "{what}");
                    assert_eq!(body.regions, c.regions.get().iter().map(|x| t(*x)).collect::<Vec<_>>());
                    assert_eq!(body.parts.iter().map(|p| (p.name.clone(), p.mat.clone(), p.span.as_ref().map_or(0, |s| s.line), p.tris.clone())).collect::<Vec<_>>(), c.parts.get().iter().map(|p| (t(p.name), t(p.mat), p.line, p.tris.get().to_vec())).collect::<Vec<_>>(), "{what}");
                    assert_eq!(body.size().to_bits(), review_size(&mesh.mesh).to_bits());
                    if i == 0 && !bare { println!("{what}: {:?}", body.parts.iter().map(|p| p.name.as_str()).take(12).collect::<Vec<_>>()) }
                    let some: Vec<String> = body.parts.iter().take(6).flat_map(|p| [p.name.clone(), p.mat.to_uppercase(), p.name[..p.name.len() / 2].to_string(), format!("Line {}", p.span.as_ref().map_or(1, |s| s.line)), format!(" {}x ", p.name)]).chain(["all", "body", "", "line", "line: 4", "plate", "É", "_l"].map(String::from)).collect();
                    for w in &some {
                        let (mut o, cw) = (L::none(), CString::new(w.as_str()).unwrap());
                        let is = review_find(&mut m, star, &c, cw.as_ptr(), &mut o, &mut why);
                        assert_eq!(body.find(w), if is { Ok(o.get().iter().map(|i| *i as usize).collect::<Vec<_>>()) } else { Err(t(why)) }, "{what} {w:?}");
                        finds += 1;
                    }
                    let all: Vec<[[f32; 3]; 3]> = (0..body.part.len()).map(|k| s.tri(k)).collect();
                    for n in [0, 1, 77, 3000] {
                        let (x, y) = (body::sprinkle(&all, n), review_sprinkle(&mut m, all.as_ptr(), all.len(), n));
                        assert_eq!(x.iter().map(|p| (p.0.map(f32::to_bits), p.1.map(f32::to_bits), p.2)).collect::<Vec<_>>(), y.get().iter().map(|p| (p.0.map(f32::to_bits), p.1.map(f32::to_bits), p.2)).collect::<Vec<_>>(), "{what}");
                    }
                    if bare { mem_close(&mut m); continue }
                    review_looks(&mut m, &mut c, b.glb.as_ptr(), b.glb.len(), maker.shelf, 3);
                    c.painted = body.painted();
                    for (j, (turn, tilt, size, fill, crop)) in [(0., 0., [120, 160], 0.9, None), (35., 25., [200, 140], 0.8, Some([0.3, 0.2, 0.7, 0.6])), (180., -20., [64, 97], 1.4, None), (-90., 80., [90, 90], 0.9, Some([-0.2, 0.1, 0.5, 1.2])), (20., 5., [80, 80], 14., None)].into_iter().enumerate() {
                        let (mut p, mut q) = (see::eye(&s, turn, tilt, size, fill), see_eye(&mut m, &mesh.mesh, turn, tilt, &size, fill));
                        if let Some(b) = crop { (p, q) = (p.crop(b), see_crop(&q, &b)) }
                        if j == 4 { // Within the thing itself.
                            let mid = relay_mesh::math::mul(relay_mesh::math::add(body.mesh.bounds().unwrap().0, body.mesh.bounds().unwrap().1), 0.5);
                            (p.eye.at, q.eye.at) = (mid, mid);
                        }
                        assert_eq!([p.eye.at, p.eye.right, p.eye.up, p.eye.back].map(|v| v.map(f32::to_bits)), [q.eye.at, q.eye.right, q.eye.up, q.eye.back].map(|v| v.map(f32::to_bits)), "{what} {j}");
                        let (g, h) = (see::seen(&s, &p, size, None, None), see_seen(&mut m, &mesh.mesh, &q, &size, std::ptr::null(), 3));
                        assert!(g.tri == h.tri.get(), "{what} {j}: triangles");
                        assert_eq!(unlike(&g.z, h.z.get()), None, "{what} {j}");
                        seen += g.tri.iter().filter(|t| **t != see::NONE).count();
                        let (x, y) = (see::facing(&s, &p, &g), see_facing(&mut m, &mesh.mesh, &q, &h, 3));
                        assert_eq!(unlike(x.as_flattened(), std::slice::from_raw_parts(y.p.cast(), y.n * 3)), None, "{what} {j}: facing");
                        let l = if j == 2 { see::Light { turn: 60., tilt: -10., key: 0.4 } } else { see::Light::default() };
                        let t0 = std::time::Instant::now();
                        let x = see::photo(&body, &s, &p, size, 1 + j % 3, l);
                        took[0] += t0.elapsed().as_secs_f64();
                        let t0 = std::time::Instant::now();
                        let y = see_photo(&mut m, &c, &mesh.mesh, &q, &size, 1 + j % 3, CLight { turn: l.turn, tilt: l.tilt, key: l.key }, 3);
                        took[1] += t0.elapsed().as_secs_f64();
                        let off: Vec<usize> = (0..x.rgba.len()).filter(|i| x.rgba[*i] != y.px.get()[*i]).collect();
                        assert!(off.is_empty(), "{what} {j}: {} of {} pixels unlike, at {} {:?} {:?}", off.len(), x.rgba.len(), off[0], x.rgba[off[0]], y.px.get()[off[0]]);
                        pictures += 1;
                        let (mut a, mut d) = (see::Paper::new(260, 180), see_paper(&mut m, 260, 180));
                        a.put(&x, 30, 25); see_put(&mut d, &y, 30, 25);
                        a.fill(200, 100, 100, 30, [250, 9, 9, 99]); see_fill(&mut d, 200, 100, 100, 30, [250, 9, 9, 99]);
                        a.frame(-3, 7, 200, 60, [1, 250, 9, 255]); see_frame(&mut d, -3, 7, 200, 60, [1, 250, 9, 255]);
                        let words = "Plate_l #2: 3.5% (é) 'ok' z/9 -x+=[";
                        assert_eq!(a.say(words, 5, 90, 1 + j as isize % 3, [255; 4]) as i64, see_say(&mut d, CString::new(words).unwrap().as_ptr(), 5, 90, 1 + j as i64 % 3, [255; 4]));
                        assert!(a.png() == see_png(&mut m, &d).get() && see::Paper::clear_png(&x) == see_clear(&mut m, &y).get(), "{what} {j}: on paper");
                    }
                    mem_close(&mut m);
                }
            }
        }
    }
    unsafe { make_close(make) };
    println!("bodies: {pictures} pictures alike, {seen} pixels of triangles, {finds} words looked up; seconds, the Rust and the C {took:.2?}");
}

unsafe fn doc(m: &mut Mem, d: *const c_void) -> Value {
    let mut o = COut { m, to: L::none(), pretty: false, first: true, keyed: false, deep: 0 };
    stuff_doc_put(&mut o, d);
    serde_json::from_slice(o.to.get()).unwrap()
}
const FAULTY: &str = r##"
a = Asset("SM_Cup")
a.add(solid.box((0.5, 0.5, 0.6), at=(2, 0, 0.3)), "Gold")
a.add(solid.box((0.5, 0.5, 0.6), at=(2, 0.5, 0.3)), "Oak")
a.add(solid.box((0.3, 0.3, 0.6), at=(2, 0.1, 0.3)), "Iron")
a.add(solid.ball(0.1, at=(2, 0, 0.3)), "Tin")
a.add(solid.box((0.3, 0.3, 0.02), at=(2, 0, 0.61)), "Logo")
a.done()
b = Asset("SM_Grey")
b.add(solid.box((0.4, 0.4, 0.4), at=(0, 0, 0.2)), "One")
b.add(solid.box((0.4, 0.4, 0.4), at=(0, 0, 0.6)), "Two")
b.add(solid.box((0.4, 0.4, 0.4), at=(0, 0, 1)), "Sign")
b.texture({"One": tex.like("iron"), "Two": tex.like("iron"), "Sign": tex.like("wood")}, size=64)
b.done()
c = Asset("SM_Lit")
c.add(solid.ball(0.2, at=(0, 0, 0.2)), "Glass")
c.add(solid.ball(0.1, at=(0, 0, 0.2)), "Flame")
c.done(lods=[0.5, 0.05])
"##;
#[test]
fn faults_found() {
    use relay_art::review::{measure, model};
    let read = |n: &str| std::fs::read_to_string(format!("recipes/{n}")).unwrap();
    let files = [("faulty.star", FAULTY.to_string(), 9), ("kit.star", KIT.to_string(), 9), ("textures.star", read("textures.star"), 2), ("home.star", read("home.star"), 2), ("modelling.star", read("modelling.star"), 2)];
    let e = relay_art::engine::Engine::default();
    let make = unsafe { make_open(&Set { threads: 3, shelf: std::ptr::null() }) };
    let maker = unsafe { ask_maker(make) };
    let (mut kinds, mut asked, mut wrong, mut close, mut took, mut turn) = (std::collections::BTreeMap::<String, usize>::new(), 0, 0, 0, [0.; 2], 0u8);
    for (file, text, most) in &files {
        if !std::env::var("ONLY").map_or(true, |o| file.contains(&o)) { continue }
        let names: Vec<String> = e.recipe(file, text).unwrap().assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.clone()).take(*most).collect();
        let (r, built, _) = e.build(file, text, &names).unwrap();
        for made in &built {
            let b = &made.built;
            let of = r.assets.iter().find(|a| a.name == b.finished.name);
            // As it is, and spoilt: turned over in part, lit wrongly, its pictures unevenly laid, some of it no number.
            for spoil in 0..6 {
                turn += 1;
                let mut mesh = b.finished.mesh.clone();
                let part = mesh.u32s("part").unwrap().to_vec();
                match spoil {
                    1 => { let mut c = mesh.corner_verts.to_vec(); for t in (0..part.len()).filter(|t| part[*t] % 2 == 0) { c.swap(t * 3, t * 3 + 1) } mesh.corner_verts = std::sync::Arc::new(c); }
                    2 => { let Some(n) = mesh.v3s("normal") else { continue }; let n: Vec<[f32; 3]> = n.iter().enumerate().map(|(i, n)| if i / 3 % 3 == 0 { [n[1], -n[2], n[0]] } else { *n }).collect(); mesh.set_layer("normal", Domain::Corner, Data::V3(std::sync::Arc::new(n))); }
                    3 => { let Some(u) = mesh.v2s("uv") else { continue }; let u: Vec<[f32; 2]> = u.iter().enumerate().map(|(i, u)| if part[i / 3] == 0 { [0.5 - u[0] * 0.02, u[1] * 0.02] } else { [1. - u[0], u[1]] }).collect(); mesh.set_layer("uv", Domain::Corner, Data::V2(std::sync::Arc::new(u))); }
                    4 => { let p: Vec<[f32; 3]> = mesh.positions.iter().map(|p| [p[0] * 11. + 3., p[1] * 0.2, p[2] * 7.]).collect(); mesh.positions = std::sync::Arc::new(p); }
                    5 => { let p: Vec<[f32; 3]> = mesh.positions.iter().enumerate().map(|(i, p)| if i % 97 == 5 { [f32::NAN, p[1], f32::INFINITY] } else { *p }).collect(); mesh.positions = std::sync::Arc::new(p); }
                    _ => {}
                }
                let f = relay_art::finish::Finished { mesh, ..b.finished.clone() };
                let b = std::sync::Arc::new(relay_art::engine::Built { key: [turn; 32], finished: f, glb: b.glb.clone(), report: b.report.clone(), lods: b.lods.clone(), pieces: vec![], cloth: vec![], looks: vec![], stuffs: b.stuffs.clone() });
                let what = format!("{file} {} {spoil}", b.finished.name);
                let body = body::Body::asset(&b, of, text);
                let (mesh, name, cfile) = (held(&b.finished.mesh), CString::new(b.finished.name.as_str()).unwrap(), CString::new(*file).unwrap());
                let mats: Vec<CString> = b.finished.mats.iter().map(|m| CString::new(m.as_str()).unwrap()).collect();
                let ptrs: Vec<*const c_char> = mats.iter().map(|m| m.as_ptr()).collect();
                let lods: Vec<Mesh> = b.lods.iter().filter_map(|(_, g)| relay_art::gltf::import(g, &b.finished.name).ok().map(|f| f.mesh)).collect();
                let clods: Vec<Held> = lods.iter().map(held).collect();
                let clods: Vec<CMesh> = clods.iter().map(|h| h.mesh).collect();
                unsafe {
                    let mut m = mem();
                    let star = star_open(&mut m, std::ptr::null());
                    let (mut rec, mut asset, mut why) = (std::ptr::null(), std::ptr::null(), std::ptr::null());
                    assert!((maker.recipe)(maker.of, &mut m, cfile.as_ptr(), text.as_ptr(), text.len(), &mut rec, &mut [0; 4]), "{file}");
                    assert!(ask_known(&mut m, star, rec, name.as_ptr(), &mut asset, &mut why));
                    let mut c = review_asset(&mut m, name.as_ptr(), &mesh.mesh, ptrs.as_ptr(), ptrs.len(), asset, Text { p: text.as_ptr(), n: text.len() });
                    review_looks(&mut m, &mut c, b.glb.as_ptr(), b.glb.len(), maker.shelf, 3);
                    c.painted = body.painted();
                    let on = [None, Some("mobile"), Some("switch"), Some("console"), Some("pc"), Some("mobile")][spoil];
                    let con = on.map_or(std::ptr::null(), |n| fault_on(&mut m, star, CString::new(n).unwrap().as_ptr(), &mut why));
                    let t0 = std::time::Instant::now();
                    let (x, cost) = model::look(&body, &lods, on.map(|n| model::Platform::by(n).unwrap())).unwrap();
                    took[0] += t0.elapsed().as_secs_f64();
                    let mut ccost = std::ptr::null();
                    let t0 = std::time::Instant::now();
                    let y = fault_look(&mut m, &c, clods.as_ptr(), clods.len(), con, 3, &mut ccost);
                    took[1] += t0.elapsed().as_secs_f64();
                    if std::env::var("SLOW").is_ok() { println!("{what} {took:.2?}") }
                    let b3 = |v: [f32; 3]| v.map(|x| if x.is_nan() { 1 } else { x.to_bits() });
                    let xs: Vec<_> = x.iter().map(|f| (f.check.clone(), f.worth.to_bits(), f.stops, f.part.clone(), f.text.clone(), f.fix.clone(), f.at.map(b3), if f.near.is_nan() { 1 } else { f.near.to_bits() }, f.way)).collect();
                    let ys: Vec<_> = y.get().iter().map(|f| (t(f.check), f.worth.to_bits(), f.stops, t(f.part), t(f.text), t(f.fix), f.at_is.then(|| b3(f.at)), if f.near.is_nan() { 1 } else { f.near.to_bits() }, f.sided.then_some((f.way[0], f.way[1])))).collect();
                    assert_eq!(xs, ys, "{what}");
                    assert_eq!(cost, doc(&mut m, ccost), "{what}");
                    for (i, f) in x.iter().enumerate() {
                        *kinds.entry(f.check.clone()).or_default() += 1;
                        if i > 3 { continue }
                        let (mut p, mut on) = (CPhoto { w: 0, h: 0, px: L::none() }, [0.; 2]);
                        let is = fault_close(&mut m, star, &c, &y.get()[i], 96, 3, &mut p, &mut on);
                        let q = model::close_up(&body, f, 96);
                        assert_eq!(q.is_some(), is, "{what}");
                        if let Some((q, at)) = q { assert_eq!(bits(&at), bits(&on), "{what} {}", f.check); assert!(q.rgba == p.px.get(), "{what} {}", f.check); close += 1 }
                    }
                    let n: Vec<String> = body.parts.iter().map(|p| p.name.clone()).collect();
                    let (a, z, k) = (&n[0], &n[n.len() - 1], &n[n.len() / 2]);
                    let qs = [json!({"fit": [a, z]}), json!({"fit": [z, k]}), json!({"fit": [a, a]}), json!({"fit": [a]}), json!({"fit": [a, 3, z]}), json!({"fit": ["nothing", z]}), json!({"fit": [a, z], "clip": "walk"}), json!({"fit": false}), json!({"fit": null, "parts": true}), json!({"parts": a}), json!({"parts": "zzz"}),
                        json!({"sizes": true}), json!({"sweep": [a, z]}), json!({"sweep": 1}), json!({"sym": true}), json!({"sym": k, "near": 0.05}), json!({"sym": "all", "x": 0.3}), json!({"sym": "nope"}), json!({"see": k}), json!({"see": z, "turn": 140, "tilt": -20, "lens": 9999}), json!({"see": a, "from": [3, 3, 1], "to": [0, 0, 0.2]}),
                        json!({"see": [0, 0, 0.3]}), json!({"see": [2, 0, 0.3], "turn": 40}), json!({"see": [90, 0, 0]}), json!({"see": [1, 2]}), json!({"see": k, "time": 1}), json!({"see": true, "clip": "x"}), json!({"what": 1}), json!([1])];
                    for q in &qs {
                        let (j, mut cj) = (q.to_string(), [0u64; 5]);
                        assert!(json_read(&mut m, j.as_ptr(), j.len(), &mut cj, &mut [0; 22]));
                        why = std::ptr::null();
                        let d = measure_ask(&mut m, star, &c, &cj, 3, &mut why);
                        let y = if !d.is_null() { Some(Ok(doc(&mut m, d))) } else if !why.is_null() { Some(Err(t(why))) } else { None };
                        let x = measure::ask(&body, q);
                        assert_eq!(x.as_ref().map(|x| x.as_ref().map(|v| v.to_string())), y.as_ref().map(|x| x.as_ref().map(|v| v.to_string())), "{what} {q}");
                        if matches!(x, Some(Ok(_))) { asked += 1 } else { wrong += 1 }
                    }
                    assert!(fault_on(&mut m, star, c"xbox \"1\"".as_ptr(), &mut why).is_null());
                    assert_eq!(model::Platform::by("xbox \"1\"").err().unwrap(), t(why));
                    mem_close(&mut m);
                }
            }
        }
    }
    unsafe { make_close(make) };
    println!("faults: {kinds:?}, {close} close by, {asked} questions answered and {wrong} refused alike; seconds, the Rust and the C {took:.2?}");
}

/// The whole call beside the C, which is handed what the Rust's `check` finds: the answer and the sheet.
#[test]
fn verdicts_given() {
    let read = |n: &str| std::fs::read_to_string(format!("recipes/{n}")).unwrap();
    let files = [("faulty.star", FAULTY.to_string()), ("kit.star", KIT.to_string()), ("one.star", "a = Asset(\"SM_Block\")\na.add(solid.box((.3, .3, .3), at=(0, 0, .15)), \"Gold\")\na.done()\n".to_string()), ("textures.star", read("textures.star"))];
    let service = relay_art::service::Service::new(Default::default());
    let e = relay_art::engine::Engine::default();
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join(format!("target/against/room-review-{}", std::process::id()));
    std::fs::create_dir_all(&root).unwrap();
    let make = unsafe { make_open(&Set { threads: 3, shelf: std::ptr::null() }) };
    let maker = unsafe { ask_maker(make) };
    let (mut same, mut refused, mut bytes) = (0, 0, 0);
    let good = "the player never sees that lining under its lid";
    for (file, text) in &files {
        std::fs::write(root.join(file), text).unwrap();
        let names: Vec<String> = e.recipe(file, text).unwrap().assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.clone()).collect();
        let mut asks = vec![json!({}), json!({"asset": names[0]}), json!({"assets": names, "platform": "mobile"}), json!({"asset": names[names.len() - 1], "inline": true, "accept": [{"check": "z_fight", "of": "gold", "why": good}, {"check": "platform", "why": good}]}),
            json!({"asset": names[0], "accept": {"check": "back_faces", "of": names[0].to_lowercase(), "why": good}}), json!({"asset": names[0], "accept": [{"check": "real_size", "why": good}, {"check": "pivot_off", "of": "nothing", "why": good}]})];
        if *file == "one.star" { asks.extend([json!({"accept": 3}), json!({"accept": [{"check": "poke", "off": "x", "why": good}]}), json!({"accept": [{"of": "x", "why": good}]}), json!({"accept": [{"check": " poke ", "why": "it is fine as it is"}]}), json!({"accept": [{"check": "poke", "why": "ok"}]}), json!({"accept": [{"check": "poke"}]}), json!({"accept": [3]}), json!({"accept": []}), json!({"accept": null})]) }
        for a in &asks {
            let mut req = a.clone();
            (req["op"], req["root"], req["path"]) = (json!("review"), json!(root), json!(file));
            let png = root.join(format!(".relay-art/review/{}.png", file.trim_end_matches(".star")));
            let mut x = service.handle(&req);
            x.as_object_mut().unwrap().shift_remove("ms");
            if x["ok"] == json!(true) { x.as_object_mut().unwrap().shift_remove("ok"); }
            let want = std::fs::read(&png).unwrap_or_default();
            let _ = std::fs::remove_file(&png);
            let what = format!("{file} {a}");
            unsafe {
                let mut m = mem();
                let star = star_open(&mut m, std::ptr::null());
                let (mut leaves, mut why, mut cj, j) = ([0u64; 3], std::ptr::null(), [0u64; 5], req.to_string());
                assert!(json_read(&mut m, j.as_ptr(), j.len(), &mut cj, &mut [0; 22]));
                if !leave_read(&mut m, star, &cj, &mut leaves, &mut why) { assert_eq!(x["error"]["message"], json!(t(why)), "{what}"); refused += 1; mem_close(&mut m); continue }
                assert!(x["error"].is_null(), "{what}: {x}");
                let mut only: Vec<String> = a["assets"].as_array().into_iter().flatten().map(|x| x.as_str().unwrap().to_string()).collect();
                only.extend(a["asset"].as_str().map(str::to_string));
                let (r, built, _) = e.build(file, text, &only).unwrap();
                let cfile = CString::new(*file).unwrap();
                let (mut rec, mut words, mut held_all, mut all) = (std::ptr::null(), Vec::new(), Vec::new(), Vec::new());
                assert!((maker.recipe)(maker.of, &mut m, cfile.as_ptr(), text.as_ptr(), text.len(), &mut rec, &mut [0; 4]));
                let on = a["platform"].as_str().map_or(std::ptr::null(), |n| fault_on(&mut m, star, CString::new(n).unwrap().as_ptr(), &mut why));
                for made in &built {
                    let b = &made.built;
                    let of = r.assets.iter().find(|a| a.name == b.finished.name);
                    let (mesh, name) = (Box::new(held(&b.finished.mesh)), CString::new(b.finished.name.as_str()).unwrap());
                    let mats: Vec<CString> = b.finished.mats.iter().map(|m| CString::new(m.as_str()).unwrap()).collect();
                    let ptrs: Vec<*const c_char> = mats.iter().map(|m| m.as_ptr()).collect();
                    let mut asset = std::ptr::null();
                    assert!(ask_known(&mut m, star, rec, name.as_ptr(), &mut asset, &mut why));
                    let mut c = Box::new(review_asset(&mut m, name.as_ptr(), &mesh.mesh, ptrs.as_ptr(), ptrs.len(), asset, Text { p: text.as_ptr(), n: text.len() }));
                    review_looks(&mut m, &mut *c, b.glb.as_ptr(), b.glb.len(), maker.shelf, 3);
                    c.painted = body::Body::asset(b, of, text).painted();
                    let lods: Vec<Mesh> = b.lods.iter().filter_map(|(_, g)| relay_art::gltf::import(g, &b.finished.name).ok().map(|f| f.mesh)).collect();
                    let clods: Vec<Held> = lods.iter().map(held).collect();
                    let clods: Vec<CMesh> = clods.iter().map(|h| h.mesh).collect();
                    let mut cost = std::ptr::null();
                    let mut found = fault_look(&mut m, &*c, clods.as_ptr(), clods.len(), on, 3, &mut cost);
                    let checked = serde_json::to_string(&relay_art::check::check(b, of, &Default::default()).findings).unwrap();
                    let mut k = [0u64; 5];
                    assert!(json_read(&mut m, checked.as_ptr(), checked.len(), &mut k, &mut [0; 22]));
                    verdict_known(&mut m, &k, std::ptr::null(), &mut found);
                    all.push(CSaid { body: &*c, found, cost });
                    words.push((name, mats, checked));
                    held_all.push((mesh, c));
                }
                let croot = CString::new(root.to_str().unwrap()).unwrap();
                let y = verdict_of(&mut m, croot.as_ptr(), cfile.as_ptr(), false, all.as_ptr(), all.len(), &leaves, std::ptr::null(), a["inline"] == json!(true), 3);
                assert_eq!(x.to_string(), doc(&mut m, y).to_string(), "{what}");
                assert!(!want.is_empty() && want == std::fs::read(&png).unwrap(), "{what}: the sheet");
                (same, bytes) = (same + 1, bytes + want.len());
                mem_close(&mut m);
            }
        }
    }
    std::fs::remove_dir_all(&root).unwrap();
    unsafe { make_close(make) };
    assert!(same > 15);
    println!("verdicts: {same} answers and sheets alike, {bytes} bytes, {refused} refused alike");
}

/// Makes a recipe with the Rust and hands the C what it prints of it. What is handed over lives as long as the test.
struct Snapper { e: relay_art::engine::Engine, maker: Maker, star: *mut c_void }
extern "C" fn prints(k: *const Snapper, m: *mut Mem, rel: *const c_char, recipe: Text, out: *mut L<CPrint>, bad: *mut *const c_void) -> bool {
    let k = unsafe { &*k };
    let (rel, text) = (unsafe { t(rel) }.to_string(), std::str::from_utf8(unsafe { std::slice::from_raw_parts(recipe.p, recipe.n) }).unwrap());
    let (r, built, _) = match k.e.build(&rel, text, &[]) { Ok(x) => x, Err(e) => {
        let said: &'static String = Box::leak(Box::new(json!({"ok": false, "error": e}).to_string()));
        unsafe { let mut j = [0u64; 5]; assert!(json_read(m, said.as_ptr(), said.len(), &mut j, &mut [0; 22])); *bad = stuff_doc(m, &j) }
        return false
    } };
    let all: Vec<CPrint> = built.iter().map(|made| unsafe { let (c, key) = body_of(k, m, &r, made, &rel, text); snap_print(m, c, key, 3) }).collect();
    let all = Box::leak(Box::new(all));
    unsafe { *out = L { p: all.as_mut_ptr(), n: all.len(), cap: all.len() } }
    true
}
unsafe fn body_of(k: &Snapper, m: *mut Mem, r: &relay_art::recipe::Recipe, made: &relay_art::engine::Outcome, rel: &str, text: &str) -> (*const CBody, *const c_char) {
    unsafe {
        let b = &made.built;
        let of = r.assets.iter().find(|a| a.name == b.finished.name);
        let mesh: &'static Held = Box::leak(Box::new(held(&b.finished.mesh)));
        let name = CString::new(b.finished.name.as_str()).unwrap().into_raw();
        let ptrs: Vec<*const c_char> = b.finished.mats.iter().map(|m| CString::new(m.as_str()).unwrap().into_raw().cast_const()).collect();
        let (crel, own): (&'static CString, &'static String) = (Box::leak(Box::new(CString::new(rel).unwrap())), Box::leak(Box::new(text.to_string())));
        let (mut rec, mut asset, mut why) = (std::ptr::null(), std::ptr::null(), std::ptr::null());
        assert!((k.maker.recipe)(k.maker.of, m, crel.as_ptr(), own.as_ptr(), own.len(), &mut rec, &mut [0; 4]));
        assert!(ask_known(m, k.star, rec, name, &mut asset, &mut why));
        let ptrs: &'static Vec<_> = Box::leak(Box::new(ptrs));
        let c = Box::leak(Box::new(review_asset(m, name, &mesh.mesh, ptrs.as_ptr(), ptrs.len(), asset, Text { p: own.as_ptr(), n: own.len() })));
        let glb: &'static Vec<u8> = Box::leak(Box::new(b.glb.to_vec()));
        review_looks(m, c, glb.as_ptr(), glb.len(), k.maker.shelf, 3);
        c.painted = body::Body::asset(b, of, text).painted();
        let key: String = b.key.iter().map(|x| format!("{x:02x}")).collect();
        (c, CString::new(key).unwrap().into_raw())
    }
}
/// A recipe kept, changed, and looked at again, in a folder with git: the answers, and every file that is kept.
#[test]
fn snaps_kept() {
    let service = relay_art::service::Service::new(Default::default());
    let make = unsafe { make_open(&Set { threads: 3, shelf: std::ptr::null() }) };
    let (mut lm, maker) = (Box::new(mem()), unsafe { ask_maker(make) });
    let star = unsafe { star_open(&mut *lm, std::ptr::null()) };
    let k = Snapper { e: Default::default(), maker, star };
    let tmp = std::env::temp_dir().join(format!("art-snap-{}", std::process::id()));
    std::fs::create_dir(&tmp).unwrap();
    let rooms = [tmp.join("rust"), tmp.join("c")];
    let write = |text: &str| rooms.iter().for_each(|r| std::fs::write(r.join("a b.star"), text).unwrap());
    let text = |w: f32, more: &str| format!("lid = solid.box((.2, .2, .02), at=(0, 0, .3))\nfoot = solid.cyl(.1, .05)\na = Asset(\"SM_Box\")\na.add(solid.box(({w}, .2, .3), at=(0, 0, .15)), \"Oak\")\na.add(lid, \"Gold\")\na.done()\nb = Asset(\"SM_Other\")\nb.add(foot, \"Tin\")\n{more}\nb.done()\n");
    let (one, all) = (text(0.2, ""), &["", "b.add(lid, \"Oak\")"]);
    for r in &rooms {
        std::fs::create_dir(r).unwrap();
        std::fs::write(r.join("a b.star"), &one).unwrap();
        for words in [&["init", "-q"][..], &["add", "."], &["-c", "user.name=a", "-c", "user.email=a@example.com", "-c", "commit.gpgsign=false", "commit", "-qm", "a"]] { assert!(std::process::Command::new("git").arg("-C").arg(r).args(words).status().unwrap().success()) }
    }
    let files = |r: &std::path::Path| { let mut v = Vec::new(); let mut todo = vec![r.join(".relay-art")]; while let Some(d) = todo.pop() { for e in std::fs::read_dir(d).into_iter().flatten().flatten() { let p = e.path(); if p.is_dir() { todo.push(p) } else { v.push((p.strip_prefix(r).unwrap().to_path_buf(), std::fs::read(&p).unwrap())) } } } v.sort(); v };
    let (mut same, mut refused, mut bytes) = (0, 0, 0);
    let mut ask = |req: Value| {
        let mut both = Vec::new();
        for (i, r) in rooms.iter().enumerate() {
            let mut q = req.clone();
            (q["op"], q["root"]) = (json!("snap"), json!(r));
            if i == 0 { let mut x = service.handle(&q); let o = x.as_object_mut().unwrap(); o.shift_remove("ms"); if o["ok"] == json!(true) { o.shift_remove("ok"); } both.push(x); continue }
            unsafe {
                let mut m = mem();
                let star = star_open(&mut m, std::ptr::null());
                let (j, mut cj, root) = (q.to_string(), [0u64; 5], CString::new(r.to_str().unwrap()).unwrap());
                assert!(json_read(&mut m, j.as_ptr(), j.len(), &mut cj, &mut [0; 22]));
                let d = snap_call(&mut m, star, root.as_ptr(), &cj, &SnapMaker { of: &k, prints });
                both.push(doc(&mut m, d));
                mem_close(&mut m);
            }
        }
        let said = |v: &Value| v.to_string().replace(rooms[0].to_str().unwrap(), "ROOT").replace(rooms[1].to_str().unwrap(), "ROOT");
        assert_eq!(said(&both[0]), said(&both[1]), "{req}");
        let (a, b) = (files(&rooms[0]), files(&rooms[1]));
        assert_eq!(a.iter().map(|f| &f.0).collect::<Vec<_>>(), b.iter().map(|f| &f.0).collect::<Vec<_>>(), "{req}");
        for (a, b) in a.iter().zip(&b) { assert!(a.1 == b.1, "{req}: {:?}", a.0) }
        bytes = a.iter().map(|f| f.1.len()).sum();
        if both[0]["error"].is_null() { same += 1 } else { refused += 1 }
        if std::env::var("SLOW").is_ok() { println!("{req}: {}", both[0]) }
    };
    let p = "a b.star";
    ask(json!({"path": p, "against": "last"}));
    ask(json!({"path": p, "against": "HEAD", "keep": false}));
    ask(json!({"path": p, "label": "first"}));
    ask(json!({"path": p}));
    ask(json!({"path": p, "label": "again"}));
    write(&text(0.25, all[1]));
    for r in [json!({"path": p, "keep": false}), json!({"path": p, "meant": ["SM_Box"], "keep": false}), json!({"path": p, "meant": ["SM_Box", "SM_Nothing", 3], "against": "HEAD"}), json!({"path": p, "against": "again"}), json!({"path": p, "against": "nine \"é"}), json!({"path": p, "against": "+01"}), json!({"path": p, "against": "2"})] { ask(r) }
    write(&text(0.2, "b = Asset(\"SM_New\")\nb.add(foot, \"Tin\")").replace("\"Gold\"", "\"Silver\"").replace("lid =", "cover =").replace("a.add(lid", "a.add(cover"));
    ask(json!({"path": p, "meant": ["SM_Other"]}));
    write("a = Asset(\"SM_A\")\na.add(lod)\n");
    ask(json!({"path": p}));
    write(&text(0.2, "").replace("\"Gold\"", "\"Silver\""));
    ask(json!({"recipe": p, "against": "HEAD", "keep": false}));
    write(&text(0.2, "b.add(cap, \"Tin\")\nb.add(rim, \"Tin\")\nb.add(peg, \"Tin\")\nb.add(nut, \"Tin\")\nb.add(pin, \"Tin\")").replace("a = Asset", "cap = solid.ball(.03, at=(0, 0, .2))\nrim = cap\npeg = cap\nnut = cap\npin = cap\na = Asset"));
    ask(json!({"path": p}));
    write(&format!("{one}{}", (0..20).map(|i| format!("c = Asset(\"SM_N{i}\")\nc.add(solid.box((.1, .1, .1)), \"Oak\")\nc.done()\n")).collect::<String>()));
    ask(json!({"path": p}));
    write(&format!("{one}{}", (0..20).map(|i| format!("c = Asset(\"SM_N{i}\")\nc.add(solid.box((.{}, .1, .1)), \"Oak\")\nc.done()\n", 100 + i * 7)).collect::<String>()));
    ask(json!({"path": p, "meant": ["SM_N3"]}));
    for i in 0..9 { write(&text(0.21 + i as f32 * 0.01, all[i % 2])); ask(json!({"path": p})) }
    for r in [json!({}), json!({"path": "none.star"}), json!({"path": "x.glb"}), json!({"path": "../a.star"}), json!({"path": p, "against": "1"})] { ask(r) }
    std::fs::write(rooms[0].join("c.star"), "").unwrap();
    std::fs::write(rooms[1].join("c.star"), "").unwrap();
    ask(json!({"path": "c.star"}));
    ask(json!({"path": "c.star", "against": "HEAD"}));
    std::fs::remove_dir_all(&tmp).unwrap();
    unsafe { mem_close(&mut *lm); make_close(make) };
    assert!(same > 15);
    println!("snaps: {same} answers alike, {refused} refused alike, {bytes} bytes kept at the end");
}

#[allow(improper_ctypes_definitions)]
extern "C" fn thing(k: *const Snapper, m: *mut Mem, rel: *const c_char, name: *const c_char, out: *mut (*const CBody, *const c_char), bad: *mut *const c_void) -> bool {
    let (k, rel, named) = unsafe { (&*k, t(rel).to_string(), (!name.is_null()).then(|| t(name).to_string())) };
    let root = ROOM.lock().unwrap().clone();
    let no = |v: Value| {
        let said: &'static String = Box::leak(Box::new(v.to_string()));
        unsafe { let mut j = [0u64; 5]; assert!(json_read(m, said.as_ptr(), said.len(), &mut j, &mut [0; 22])); *bad = stuff_doc(m, &j) }
        false
    };
    let text = match std::fs::read_to_string(root.join(&rel)) { Ok(x) => x, Err(e) => return no(json!({"ok": false, "error": {"message": format!("{rel}: {e}")}})) };
    let name = match named { Some(n) => n, None => {
        let all: Vec<String> = match k.e.recipe(&rel, &text) { Ok(r) => r.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.clone()).collect(), Err(e) => return no(json!({"ok": false, "error": e})) };
        match all.len() { 1 => all[0].clone(), 0 => return no(json!({"ok": false, "error": {"message": format!("{rel} makes nothing: no asset has done()")}})), _ => return no(json!({"ok": false, "error": {"message": format!("say which with `asset`: {}", all.join(", "))}})) }
    } };
    match k.e.build(&rel, &text, &[name.clone()]) {
        Ok((r, built, _)) => match built.first() { Some(made) => { unsafe { *out = body_of(k, m, &r, made, &rel, &text) }; true } None => no(json!({"ok": false, "error": {"message": format!("the recipe has nothing named {name:?}; it has {}", r.assets.iter().map(|a| a.name.as_str()).collect::<Vec<_>>().join(", "))}})) },
        Err(e) => no(json!({"ok": false, "error": e})),
    }
}
static ROOM: std::sync::Mutex<std::path::PathBuf> = std::sync::Mutex::new(std::path::PathBuf::new());
/// Briefs set, met, dropped and asked for: the answers and the file.
#[test]
fn briefs_kept() {
    let service = relay_art::service::Service::new(Default::default());
    let make = unsafe { make_open(&Set { threads: 3, shelf: std::ptr::null() }) };
    let (mut lm, maker) = (Box::new(mem()), unsafe { ask_maker(make) });
    let star = unsafe { star_open(&mut *lm, std::ptr::null()) };
    let k = Snapper { e: Default::default(), maker, star };
    let tmp = std::env::temp_dir().join(format!("art-brief-{}", std::process::id()));
    std::fs::create_dir(&tmp).unwrap();
    let rooms = [tmp.join("rust"), tmp.join("c")];
    let text = "a = Asset(\"SM_Box\")\nlid = solid.box((.2, .2, .02), at=(0, 0, .3))\npip = solid.box((.05, .05, .05), at=(0, 0, .15))\na.add(solid.box((.2, .2, .3), at=(0, 0, .15)), \"Oak\")\na.add(lid, \"Gold\")\na.add(pip, \"Tin\")\na.done()\nb = Asset(\"SM_Two\")\nb.add(lid, \"Oak\")\nb.done()\n";
    let key: String = k.e.build("a.star", text, &["SM_Box".into()]).unwrap().1[0].built.key.iter().map(|x| format!("{x:02x}")).collect();
    let with = &blake3::hash(b"a picture").to_hex()[..12];
    for r in &rooms {
        std::fs::create_dir_all(r.join(".relay-art/match")).unwrap();
        std::fs::write(r.join("a.star"), text).unwrap();
        std::fs::write(r.join("ref.png"), "a picture").unwrap();
        std::fs::write(r.join("other.png"), "another").unwrap();
        let look = |of: &str, all: i32| json!({"of": of, "reference": with, "score": {"all": all, "shape": 50, "light": 7.5}, "kept": {"zones": {"head": [61, 50], "chest": [59, 90], "legs": [1.5, 2], "feet": 3}}});
        std::fs::write(r.join(".relay-art/match/SM_Box.json"), json!({"looks": [look(&key[..12], 10), look(&key[..12], 70), look("0123456789ab", 99)]}).to_string()).unwrap();
    }
    let (mut same, mut refused) = (0, 0);
    let mut ask = |req: Value| {
        let mut both = Vec::new();
        for (i, r) in rooms.iter().enumerate() {
            let mut q = req.clone();
            (q["op"], q["root"]) = (json!("brief"), json!(r));
            if i == 0 { let mut x = service.handle(&q); let o = x.as_object_mut().unwrap(); o.shift_remove("ms"); if o["ok"] == json!(true) { o.shift_remove("ok"); } both.push(x); continue }
            *ROOM.lock().unwrap() = r.clone();
            unsafe {
                let mut m = mem();
                let star = star_open(&mut m, std::ptr::null());
                let (j, mut cj, root) = (q.to_string(), [0u64; 5], CString::new(r.to_str().unwrap()).unwrap());
                assert!(json_read(&mut m, j.as_ptr(), j.len(), &mut cj, &mut [0; 22]));
                let d = brief_call(&mut m, star, root.as_ptr(), &cj, &BriefMaker { of: &k, thing }, 3);
                both.push(doc(&mut m, d));
                mem_close(&mut m);
            }
        }
        if std::env::var("SLOW").is_ok() { println!("{req}: {}", both[0]) }
        let said = |v: &Value| rooms.iter().fold(v.to_string(), |s, r| s.replace(r.to_str().unwrap(), "ROOT"));
        assert_eq!(said(&both[0]), said(&both[1]), "{req}");
        assert_eq!(std::fs::read(rooms[0].join("art.brief.json")).ok(), std::fs::read(rooms[1].join("art.brief.json")).ok(), "{req}");
        if both[0]["error"].is_null() { same += 1 } else { refused += 1 }
    };
    let (p, n) = ("a.star", "SM_Box");
    let set = |v: Value| json!({"path": p, "asset": n, "set": v});
    let met = |v: Value| json!({"path": p, "asset": n, "met": v});
    let drop = |v: Value| json!({"path": p, "asset": n, "drop": v});
    let look = json!({"path": p});
    for r in [json!({}), look.clone(), json!({"path": "../x.star"}), json!({"path": p, "set": {"must": ["a lid"]}}), set(json!(3)), set(json!({})), set(json!({"tris": 3})), set(json!({"must": []})), set(json!({"must": "a lid"})), set(json!({"must": ["a lid", "xy"]})), set(json!({"must": ["a lid", 3]})),
        set(json!({"size": [1, 2]})), set(json!({"size": [1, 2, 0]})), set(json!({"size": [1, "2", 3]})), set(json!({"tris": -1})), set(json!({"tris": "9"})), set(json!({"clips": []})), set(json!({"clips": 3})), set(json!({"score": "a"})), set(json!({"score": {"all": 96}})), set(json!({"score": {"hue": 9}})), set(json!({"score": 70})), set(json!({"score": 0.5})),
        set(json!({"reference": 3})), set(json!({"reference": "no.png"})), set(json!({"reference": "../a.png"})), set(json!({"reference": ".relay-art"})), set(json!({"hue \"é": 3})),
        set(json!({"must": [" a gold  lid ", "A Pip inside", "oak all over", "a clip that walks", "É halo"], "size": [0.2, 0.2, 0.31], "tris": 500})), look.clone(), json!({"path": "./a.star", "set": {"must": ["A GOLD lid", "a new one"], "tris": 40.7}}), look.clone(),
        met(json!(3)), met(json!({"lid": 3})), met(json!({"lid": {}})), met(json!({"lid": {"part": "lid", "bone": "x"}})), met(json!({"lid": {"part": ""}})), met(json!({"lid": {"part": 3}})), met(json!({"lid": {"part": "lod"}})), met(json!({"lid": {"part": "all"}})), met(json!({"lid": {"material": "Silver"}})), met(json!({"lid": {"bone": "head"}})), met(json!({"lid": {"clip": "Walk"}})), met(json!({"lid": {"colour": "x"}})), met(json!({"lid": {"region": "head"}})),
        met(json!({"a": {"part": "lid"}})), met(json!({"9": {"part": "lid"}})), met(json!({"li": {"part": "lid"}})), met(json!({"nothing \"": {"part": "lid"}})), met(json!({"lid": {"part": "lid"}, "+3": {"material": "oak"}})), met(json!({"é  HALO": {"part": "lid"}})), met(json!({"2": {"part": "pip"}})), look.clone(),
        drop(json!(3)), drop(json!({"clip": "ok"})), drop(json!({"clip": 3})), drop(json!({"none there": "the owner wants plain cloth, said on Monday"})), drop(json!({"clip": "the owner wants plain cloth, said on Monday"})), drop(json!({"pip": "the owner wants no \"pip\" in there"})), look.clone(),
        set(json!({"reference": "ref.png", "score": {"all": 60, "shape": 80, "light": 7, "colour": 1}, "clips": ["Walk", 3, ""]})), look.clone(), met(json!({"new": {"region": "arms"}})), met(json!({"new": {"region": "legs"}})), met(json!({"new": {"region": "feet"}})), met(json!({"new": {"region": "chest"}})), met(json!({"new": {"region": "head"}})), look.clone(), set(json!({"score": 70.9})), look.clone(), set(json!({"reference": "other.png"})), look.clone(), met(json!({"new": {"region": "head"}})),
        json!({"path": p, "asset": "SM_Two", "set": {"size": [1, 1, 1], "tris": 5}}), look.clone(), json!({"path": p, "met": {"a": {"part": "lid"}}}), json!({"path": p, "figure": "SM_Two", "met": {"a": {"part": "lid"}}}), json!({"path": p, "asset": "SM_Gone", "set": {"must": ["to be there"]}}), json!({"path": p, "asset": "SM_Gone", "met": {"1": {"part": "lid"}}}), look.clone(),
        json!({"path": "none.star", "asset": "SM_A", "set": {"must": ["to be there"]}}), json!({"path": "none.star"}), json!({"path": "none.star", "met": {"1": {"part": "lid"}}})] { ask(r) }
    rooms.iter().for_each(|r| std::fs::write(r.join("art.brief.json"), "[]").unwrap());
    ask(look.clone());
    rooms.iter().for_each(|r| std::fs::write(r.join("art.brief.json"), "{\"a.star\": {\"SM_Box\": {\"must\": 3, \"size\": [\"a\", 1, 1e-9], \"tris\": 1.5, \"score\": {\"all\": \"x\"}, \"clips\": 9}, \"SM_Two\": 7}, \"b\": [1.50, -0]}").unwrap());
    ask(look.clone());
    ask(set(json!({"must": ["a thing"]})));
    ask(json!({"path": p, "asset": "SM_Two", "set": {"must": ["a thing"]}}));
    ask(json!({"path": "b", "asset": "SM_Two", "set": {"must": ["a thing"]}}));
    std::fs::remove_dir_all(&tmp).unwrap();
    unsafe { mem_close(&mut *lm); make_close(make) };
    println!("briefs: {same} answers alike, {refused} refused alike");
    assert!(same > 25);
}
#[test]
fn words_on_reviewing() { assert_eq!(unsafe { t(&raw const TOPIC_REVIEW) }, relay_art::review::topic::REVIEW) }

const LAMP: &str = r#"
a = Asset("SM_Lamp")
foot = solid.box((@W, 0.3, 0.06), at=(0, 0, 0.03))
post = solid.cyl(0.03, @H, at=(0, 0, 0.3))
arm = solid.box((0.32, 0.05, 0.05), at=(0.13, 0, @A))
shade = solid.ball(0.1, at=(0.28, 0, @A))
a.add(foot, "Oak")
a.add(post, "Steel")
a.add(arm, "@M")
a.add(shade, "Gold")
a.add(solid.box((0.08, 0.02, 0.08), at=(-0.08, -0.16, 0.1)), "Red")
a.colors = {"Red": (0.6, 0.05, 0.04)}
a.done()
"#;
/// A recipe matched with pictures of what it should be: the answers, the picture that shows it, and what is kept for the next time.
#[test]
fn matched() {
    let service = relay_art::service::Service::new(Default::default());
    let make = unsafe { make_open(&Set { threads: 3, shelf: std::ptr::null() }) };
    let (mut lm, maker) = (Box::new(mem()), unsafe { ask_maker(make) });
    let star = unsafe { star_open(&mut *lm, std::ptr::null()) };
    let k = Snapper { e: Default::default(), maker, star };
    let tmp = std::env::temp_dir().join(format!("art-match-{}", std::process::id()));
    std::fs::create_dir(&tmp).unwrap();
    let rooms = [tmp.join("rust"), tmp.join("c")];
    let lamp = |w: &str, h: &str, a: &str, m: &str| LAMP.replace("@W", w).replace("@H", h).replace("@A", a).replace("@M", m).replace("a.colors = {\"Red\": (0.6, 0.05, 0.04)}\n", "");
    let few = "a = Asset(\"SM_Pot\")\na.add(solid.cyl(0.2, 0.3, at=(0, 0, 0.15)), \"Clay\")\na.add(solid.cyl(0.22, 0.05, at=(0, 0, 0.3)), \"Clay\")\na.done()\n";
    let files = [("lamp.star", lamp("0.3", "0.6", "0.55", "Steel")), ("other.star", lamp("0.42", "0.7", "0.66", "Gold")), ("two.star", KIT.to_string()), ("pot.star", few.to_string()), ("none.star", "x = 1\n".to_string()), ("bad.star", "x = \n".to_string())];
    // The references: the other lamp from somewhere, clear round it, on a ground of a colour, and cut off by the picture.
    let mut refs: Vec<(&str, Vec<u8>)> = Vec::new();
    let mut shoot = |name: &'static str, file: &str, text: &str, (turn, tilt, size, fill): (f32, f32, [usize; 2], f32), ground: Option<[f32; 3]>| {
        let (r, built, _) = k.e.build(file, text, &[]).unwrap();
        let b = body::Body::asset(&built[0].built, r.assets.first(), text);
        let s = b.stand(None).unwrap();
        let p = see::photo(&b, &s, &see::eye(&s, turn, tilt, size, fill), size, 2, see::Light { turn: 30., tilt: 35., key: 1.1 });
        let px: Vec<[u8; 4]> = p.rgba.iter().enumerate().map(|(i, c)| match ground { None => *c, Some(g) => { let (a, by) = (c[3] as f32 / 255., 0.9 + 0.1 * (i / size[0]) as f32 / size[1] as f32); let m = |k: usize| (c[k] as f32 * a + g[k] * by * (1. - a)) as u8; [m(0), m(1), m(2), 255] } }).collect();
        refs.push((name, png(size[0], size[1], &px)));
    };
    shoot("clear.png", "other.star", &files[1].1, (30., 14., [260, 320], 0.85), None);
    shoot("ground.png", "other.star", &files[1].1, (-40., 25., [300, 300], 0.8), Some([196., 201., 188.]));
    shoot("close.png", "other.star", &files[1].1, (10., 5., [240, 200], 1.5), None);
    shoot("same.png", "lamp.star", &files[0].1, (60., 20., [420, 520], 0.9), None);
    shoot("pot.png", "pot.star", &files[3].1, (0., 30., [200, 200], 0.8), None);
    shoot("far.png", "two.star", &files[2].1, (160., -12., [128, 300], 0.9), Some([40., 44., 60.]));
    let (px, on) = painted(260, 320, 0, 0, 0.);
    refs.push(("person.png", png(260, 320, &px)));
    let (px, _) = painted(200, 260, 1, 1, 4.);
    refs.push(("else.png", png(200, 260, &px)));
    refs.push(("mask.png", png(260, 320, &on.iter().map(|o| if *o { [255; 4] } else { [0, 0, 0, 255] }).collect::<Vec<_>>())));
    refs.push(("small.png", png(9, 9, &[[9; 4]; 81])));
    refs.push(("empty.png", png(60, 60, &[[0; 4]; 3600])));
    for r in &rooms {
        std::fs::create_dir_all(r).unwrap();
        files.iter().for_each(|(n, t)| std::fs::write(r.join(n), t).unwrap());
        refs.iter().for_each(|(n, b)| std::fs::write(r.join(n), b).unwrap());
        std::fs::write(r.join("broken.png"), b"no picture").unwrap();
    }
    let (mut same, mut refused, mut took, mut bytes) = (0, 0, [0.; 2], 0);
    let mut ask = |req: Value| {
        let mut both = Vec::new();
        for (i, r) in rooms.iter().enumerate() {
            let mut q = req.clone();
            (q["op"], q["root"]) = (json!("match"), json!(r));
            let t0 = std::time::Instant::now();
            if i == 0 { let mut x = service.handle(&q); let o = x.as_object_mut().unwrap(); o.shift_remove("ms"); if o["ok"] == json!(true) { o.shift_remove("ok"); } both.push(x); took[0] += t0.elapsed().as_secs_f64(); continue }
            *ROOM.lock().unwrap() = r.clone();
            unsafe {
                let mut m = mem();
                let star = star_open(&mut m, std::ptr::null());
                let (j, mut cj, root) = (q.to_string(), [0u64; 5], CString::new(r.to_str().unwrap()).unwrap());
                assert!(json_read(&mut m, j.as_ptr(), j.len(), &mut cj, &mut [0; 22]));
                let d = match_call(&mut m, star, root.as_ptr(), &cj, &BriefMaker { of: &k, thing }, 3);
                both.push(doc(&mut m, d));
                mem_close(&mut m);
            }
            took[1] += t0.elapsed().as_secs_f64();
        }
        if std::env::var("SLOW").is_ok() { println!("{req}: {}", both[0]) }
        let said = |v: &Value| rooms.iter().fold(v.to_string(), |s, r| s.replace(r.to_str().unwrap(), "ROOT"));
        assert_eq!(said(&both[0]), said(&both[1]), "{req}");
        let list = |r: &std::path::Path| { let mut v: Vec<_> = std::fs::read_dir(r.join(".relay-art/match")).into_iter().flatten().map(|f| f.unwrap().path()).filter(|p| !p.to_string_lossy().contains(".tmp")).collect(); v.sort(); v };
        let (x, y) = (list(&rooms[0]), list(&rooms[1]));
        assert_eq!(x.iter().map(|p| p.file_name()).collect::<Vec<_>>(), y.iter().map(|p| p.file_name()).collect::<Vec<_>>(), "{req}");
        for (a, b) in x.iter().zip(&y) { let (a, b) = (std::fs::read(a).unwrap(), std::fs::read(b).unwrap()); assert!(a == b, "{req}: a kept file"); bytes += a.len() }
        if both[0]["error"].is_null() { same += 1 } else { refused += 1 }
    };
    let l = |r: &str, more: Value| { let mut q = json!({"reference": r, "path": "lamp.star"}); more.as_object().unwrap().iter().for_each(|(k, v)| q[k.as_str()] = v.clone()); q };
    let pins = json!({"foot": [0.45, 0.85], "shade": [0.72, 0.3], "post": [0.45, 0.55], "arm": [0.6, 0.32], "Red": [0.4, 0.8]});
    for r in [json!({}), json!({"reference": "clear.png"}), json!({"reference": "gone.png", "path": "lamp.star"}), json!({"reference": "../a.png"}), json!({"reference": "broken.png"}), json!({"reference": "small.png"}), json!({"reference": "empty.png"}), l("clear.png", json!({"mask": "gone.png"})), l("clear.png", json!({"mask": "broken.png"})), l("clear.png", json!({"box": 3})),
        json!({"reference": "clear.png", "path": "two.star"}), json!({"reference": "clear.png", "path": "none.star"}), json!({"reference": "clear.png", "path": "bad.star"}), l("clear.png", json!({"asset": "SM_No"})), l("clear.png", json!({"clip": "Walk"})), l("clear.png", json!({"landmarks": 3})), l("clear.png", json!({"landmarks": {"a": 3}})), l("clear.png", json!({"landmarks": {"foot": [1, 2, 3]}})), l("clear.png", json!({"landmarks": {"foot": [0.5, -1]}})), l("clear.png", json!({"landmarks": {"foot": ["a", 0.5]}})), l("clear.png", json!({"landmarks": {"h\"ead": [0.5, 0.5]}})),
        l("clear.png", json!({})), l("clear.png", json!({"inline": true})), l("clear.png", json!({"turn": 25, "tilt": 10})), l("clear.png", json!({"landmarks": pins})), l("clear.png", json!({"lens": 50})), l("clear.png", json!({"lens": 0.5, "turn": 200})),
        l("ground.png", json!({})), l("ground.png", json!({"tilt": 25, "time": 1})), l("close.png", json!({})), l("close.png", json!({"landmarks": {"foot": [0.4, 0.9], "hand": [0.2, 0.2]}})), l("same.png", json!({})), l("person.png", json!({})), l("person.png", json!({"mask": "mask.png", "box": null})), l("far.png", json!({})), l("ground.png", json!({"box": [0.1, 0.1, 0.9, 0.95]})),
        json!({"reference": "far.png", "recipe": "two.star", "figure": "SM_Kit"}), json!({"reference": "far.png", "path": "two.star", "asset": "SM_Flat"}), json!({"reference": "pot.png", "path": "pot.star"}), json!({"reference": "pot.png", "path": "pot.star", "turn": 12}),
        json!({"reference": "clear.png", "mine": "same.png"}), json!({"reference": "ground.png", "mine": "clear.png"}), json!({"reference": "else.png", "mine": "person.png"}), json!({"reference": "person.png", "mine": "else.png", "mine_says": {"box": [0.1, 0.1, 0.9, 0.9]}}), json!({"reference": "person.png", "mine": "person.png"}), json!({"reference": "pot.png", "mine": "gone.png"}), json!({"reference": "pot.png", "mine": "broken.png"}), json!({"reference": "pot.png", "mine": "clear.png", "mine_says": {"box": 3}}), json!({"reference": "far.png", "mine": "./close.png"})] { ask(r) }
    // The recipe changed: beside the last look, or another, or none.
    for (w, a, m) in [("0.36", "0.6", "Gold"), ("0.42", "0.66", "Gold"), ("0.2", "0.4", "Oak")] {
        rooms.iter().for_each(|r| std::fs::write(r.join("lamp.star"), lamp(w, "0.7", a, m)).unwrap());
        for q in [l("clear.png", json!({})), l("ground.png", json!({"against": 1})), l("ground.png", json!({"against": 99})), l("ground.png", json!({"against": "a"})), l("clear.png", json!({"against": false})), l("clear.png", json!({"against": null})), l("clear.png", json!({"landmarks": pins}))] { ask(q) }
    }
    let was = std::fs::read_to_string(rooms[0].join(".relay-art/match/SM_Lamp.json")).unwrap();
    // More than are kept.
    let twice = |most: usize| { let mut v: Value = serde_json::from_str(&was).unwrap(); let l = v["looks"].as_array_mut().unwrap(); let more = l.clone(); l.extend(more); l.truncate(most); assert!(l.len() > 12); v.to_string() };
    for (i, text) in ["{".to_string(), "{\"looks\": 3}".into(), "{\"a\": 1.50, \"looks\": []}".into(), was.replace("\"aim\":[", "\"aim\":[null,"), was.replace("\"id\":", "\"id\":-"), was.replace("\"zones\"", "\"z\"").replace("\"score\":{", "\"score\":{\"all\":-7,\"x\":"), twice(99), "{}".into(), twice(13)].iter().enumerate() {
        rooms.iter().for_each(|r| std::fs::write(r.join(".relay-art/match/SM_Lamp.json"), text).unwrap());
        ask(l("clear.png", if i % 2 == 0 { json!({}) } else { json!({"against": 2}) }));
    }
    std::fs::remove_dir_all(&tmp).unwrap();
    unsafe { mem_close(&mut *lm); make_close(make) };
    println!("matches: {same} answers alike, {refused} refused alike, {bytes} bytes kept; seconds, the Rust and the C {took:.2?}");
    assert!(same > 30 && refused > 15);
}

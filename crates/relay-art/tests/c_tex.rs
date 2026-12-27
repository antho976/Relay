//! The bottom of the textures in C (`c/tex`) beside the Rust it was written from: the same arguments to both, and every bit of
//! what comes back compared. What is no number counts as the same whatever its bits: which of two is handed on is the compiler's.
//! `cargo test --release --test c_tex -- --ignored --nocapture` measures how fast each is.
#![allow(clippy::too_many_arguments)]

use rayon::prelude::*;
use relay_art::recipe::Shape;
use relay_art::tex::bc::{self, Of};
use relay_art::tex::field::{Batch, Field, Frame, How, Kind, Lie, LineIs, Pattern, Relief, Scene, Small, Worked};
use relay_art::tex::noise::{self, Rich, Wrap};
use relay_art::tex::{courses, mats, paint, planks, scan, tone, way, Mat, Paint};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::any::Any;
use std::ffi::{c_char, c_void, CStr, CString};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::time::Instant;

// ------------------------------------------------------------------ the C's own words

#[repr(C)]
#[derive(Clone, Copy)]
struct L<T> { p: *mut T, n: usize, cap: usize }
impl<T> Default for L<T> { fn default() -> L<T> { L { p: std::ptr::null_mut(), n: 0, cap: 0 } } }
/// A list lent to the C, which only reads it (or writes within it, for one that is `mut` where it was made).
fn l<T>(v: &[T]) -> L<T> { L { p: v.as_ptr().cast_mut(), n: v.len(), cap: v.len() } }
fn lm<T>(v: &mut [T]) -> L<T> { L { p: v.as_mut_ptr(), n: v.len(), cap: v.len() } }

#[repr(C)] #[derive(Clone, Copy)] struct CRich { octaves: u32, gain: f32, warp: f32, seed: u32, px: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Two { a: f32, b: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CBrick { inside: f32, own: u32 }

#[repr(C)] #[derive(Clone, Copy)]
struct CPattern { kind: u32, size: f64, stretch: [f64; 3], octaves: u32, rough: f64, warp: f64, seed: u32, share: f64, wide: f64, shift: f64, fine: bool, boards: f64, laid: u32 }
#[repr(C)] #[derive(Clone, Copy, Default)] struct CStitch { length: f64, gap: f64, wide: f64, off: f64 }
#[repr(C)] struct CStamp { at: [f64; 3], up: [f64; 3], dir: [f64; 3], has: bool, size: [f64; 2], loops: L<L<[f64; 2]>>, ring: f64, soft: f64, deep: f64 }
#[repr(C)] #[derive(Clone, Copy)]
struct CField { is: u32, k: u32, a: f64, b: f64, p: [f64; 3], q: [f64; 3], noise: CPattern, stitch: CStitch, stamp: *const CStamp, line: *const c_void, what: *const c_void, mats: L<u32>, points: L<[f64; 3]>, curve: L<[f64; 2]>, name: *const c_char, of: L<CField> }
#[repr(C)] #[derive(Clone, Copy)] struct CFrame { at: V3, axes: [V3; 3], seed: u32, ends: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct CSmall { side: usize, v: L<f32> }
#[repr(C)] #[derive(Clone, Copy)] struct CProbe { f: CField, small: CSmall }
#[repr(C)] #[derive(Clone, Copy)] struct CKept { p: CPattern, w: *mut c_void }
#[repr(C)] #[derive(Clone, Copy)] struct CRelief { by: f32, v: L<i16> }
#[repr(C)] #[derive(Clone, Copy)] struct COver { wide: f64, r: CRelief }
#[repr(C)] #[derive(Clone, Copy)] struct CPut { f: CField, at: V3, ways: [V3; 3] }
#[repr(C)] #[derive(Clone, Copy)] struct CMark { name: *const c_char, v: L<f32> }
#[repr(C)] #[derive(Clone, Copy)] struct CBoard { p: V3, seed: u32, off: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CAbove {
    of: *const c_void,
    run: Option<extern "C" fn(*const c_void, *const c_void, *mut CBatch, *const CScene, L<f32>)>,
    line: Option<extern "C" fn(*const c_void, *const c_void) -> usize>,
    off: Option<extern "C" fn(*const c_void, usize, *const CBatch, L<[f32; 3]>)>,
    boards: Option<extern "C" fn(*const c_void, *const CBatch, f64, L<CBoard>) -> bool>,
    ends: Option<extern "C" fn(*const c_void, *const CBatch, L<f32>) -> bool>,
    course: Option<extern "C" fn(*const c_void, *const CBatch, f32, f32, L<[f32; 2]>) -> bool>,
}
#[repr(C)]
struct CScene { worked: L<CKept>, probes: L<CProbe>, frames: L<CFrame>, stamps: L<CPut>, marks: L<CMark>, relief: L<COver>, tiled: bool, tile: f32, above: CAbove }
/// The C's `Mem`: a lock and where its memory begins.
#[repr(C, align(8))] #[derive(Clone, Copy)] struct CMem([u8; std::mem::size_of::<std::ffi::c_long>() * 6]);
#[repr(C)]
struct CBatch { mem: CMem, px: f32, mat: u32, turned: bool, turn: [f32; 4], p: L<V3>, n: L<V3>, flat: L<[f32; 2]>, uv: L<[f32; 2]>, part: L<u32>, at: L<u32>, of: L<([u32; 3], V3)>, had: *mut c_void }
#[repr(C)] #[derive(Clone, Copy)] struct CPaint { is: u32, one: [f64; 3], field: CField, colours: L<[f64; 3]>, scan: *const c_void }
#[repr(C)] #[derive(Clone, Copy)]
struct CLayer { color: CPaint, glow: CPaint, rough: *const CField, metal: *const CField, height: *const CField, mask: *const CField, alpha: *const CField, lean: *const CField, level: f64, fill: f64, multiply: bool, grain: u8, grain_scale: f64, like: *const c_char }
#[repr(C)] struct CScans { of: *const c_void, color: Option<extern "C" fn(*const c_void, *const c_void, *const CBatch, *const CScene, L<V3>) -> bool> }

#[repr(C)] #[derive(Clone, Copy)] struct CBlock([[f32; 16]; 3]);
#[repr(C)] struct CPacked([u8; 16]);

#[allow(improper_ctypes)] // A pair of three numbers and three is laid out as C's (checked in `sizes_are_as_c_has_them`).
extern "C" {
    fn mem_open(m: *mut CMem);
    fn mem_close(m: *mut CMem);
    fn noise_smooth(p: V3C, seed: u32, w: WrapC) -> f32;
    fn noise_smooth_all(p: L<V3>, seed: u32, w: WrapC, out: L<f32>);
    fn noise_fbm(p: L<V3>, octaves: u32, seed: u32, w: WrapC, out: L<f32>);
    fn noise_rich(p: L<V3>, r: CRich, w: WrapC, out: L<f32>);
    fn noise_places(p: L<V3>, r: CRich, w: WrapC, out: L<V3>);
    fn noise_grit(p: L<V3>, share: f32, px: f32, seed: u32, w: WrapC, out: L<f32>);
    fn noise_crystals(p: L<V3>, px: f32, seed: u32, w: WrapC, out: L<f32>);
    fn noise_facets(p: L<V3>, seed: u32, w: WrapC, out: L<f32>);
    fn noise_cells(p: L<V3>, seed: u32, w: WrapC, out: L<f32>, second: L<f32>, own: L<u32>);
    fn noise_spots(p: L<V3>, share: f32, seed: u32, w: WrapC, out: L<f32>);
    fn noise_scratches(p: L<[f32; 2]>, wide: f32, px: f32, share: f32, seed: u32, w: WrapC, out: L<f32>);
    fn noise_strokes(p: L<V3>, n: L<V3>, layers: L<f32>, seed: u32, w: WrapC, out: L<f32>);
    fn noise_furrows(on: L<u8>, p: L<V3>, n: L<V3>, way: L<V3>, length: f32, wide: f32, seed: u32, out: L<f32>);
    fn noise_knit(p: L<[f32; 2]>, out: L<f32>);
    fn noise_weave(p: L<[f32; 2]>, over: i32, up: bool, out: L<f32>);
    fn noise_fallen(p: V2C, wide: f32, share: f32, seed: u32, w: WrapC) -> Two;
    fn noise_veins(p: V3C, push: f32, thick: f32, seed: u32, tile: bool) -> f32;
    fn noise_bricks(p: V2C, length: f32, shift: f32, seed: u32, w: WrapC) -> CBrick;
    fn noise_head(p: V2C, length: f32, shift: f32, seed: u32, rows: i32) -> f32;
    fn noise_wood(p: V3C, ring: f32, wild: f32, seed: u32) -> f32;
    fn noise_sheet(p: V3C, ring: f32, wild: f32, seed: u32, tile: f32) -> f32;
    fn noise_log(p: V3C, ring: f32, wild: f32, knots: f32, seed: u32, tile: f32) -> Two;
    fn batch_open(b: *mut CBatch);
    fn batch_clear(b: *mut CBatch);
    fn batch_close(b: *mut CBatch);
    fn field_wrong(f: *const CField, b: *const CBatch, s: *const CScene) -> *const c_char;
    fn field_run(f: *const CField, b: *mut CBatch, s: *const CScene, out: L<f32>);
    fn pattern_finest(p: *const CPattern) -> f64;
    fn small_at(s: *const CSmall, u: f32, v: f32) -> f32;
    fn worked_new(m: *mut CMem, side: usize) -> *mut c_void;
    fn worked_done(w: *mut c_void);
    fn worked_bytes(w: *mut c_void) -> usize;
    fn relief_new(m: *mut CMem, over: L<f32>, threads: u32) -> CRelief;
    fn tone_at(mat: L<CLayer>, frames: L<CFrame>, above: *const CAbove, scans: *const CScans, part: u32, p: L<V3>, n: L<V3>, threads: u32, out: L<V3>) -> *const c_char;
    fn bc_7(px: *const CBlock) -> CPacked;
    fn bc_5(px: *const CBlock) -> CPacked;
    fn tex_seen(x: f32) -> f32;
    fn bc_dds(m: *mut CMem, px: L<V3>, side: usize, of: u32, threads: u32, out: *mut L<u8>) -> bool;
}
#[repr(C)] #[derive(Clone, Copy)] struct V3C(V3);
#[repr(C)] #[derive(Clone, Copy)] struct V2C([f32; 2]);
#[repr(C)] #[derive(Clone, Copy)] struct WrapC(Wrap);
fn rich_c(r: Rich) -> CRich { CRich { octaves: r.octaves, gain: r.gain, warp: r.warp, seed: r.seed, px: r.px } }

// ------------------------------------------------------------------ comparing

static NUMBERS: AtomicUsize = AtomicUsize::new(0);
static NONE: AtomicUsize = AtomicUsize::new(0);
fn same(what: &dyn Fn() -> String, rust: &[f32], c: &[f32]) {
    assert_eq!(rust.len(), c.len(), "{}", what());
    let bad = |(a, b): (&f32, &f32)| a.to_bits() != b.to_bits() && !(a.is_nan() && b.is_nan());
    if let Some(i) = rust.iter().zip(c).position(bad) {
        let off = rust.iter().zip(c).filter(|(a, b)| bad((a, b))).count();
        panic!("{}: {off} of {} differ, the first at {i}: {:?} ({:08x}) in Rust, {:?} ({:08x}) in C", what(), rust.len(), rust[i], rust[i].to_bits(), c[i], c[i].to_bits());
    }
    NUMBERS.fetch_add(rust.len(), Ordering::Relaxed);
    NONE.fetch_add(rust.iter().filter(|x| x.is_nan()).count(), Ordering::Relaxed);
}
static REFUSED: AtomicUsize = AtomicUsize::new(0);
/// A build that checks whole numbers stops where the Rust lets them go round (40 octaves, say): there is nothing to compare then, and it is
/// counted. Any other panic goes on.
fn unless_refused<T>(f: impl FnOnce() -> T) -> Option<T> {
    if HUGE { return Some(f()) }
    match std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)) {
        Ok(t) => Some(t),
        Err(e) if e.downcast_ref::<&str>().is_some_and(|w| w.starts_with("attempt to ") && w.ends_with("with overflow")) || e.downcast_ref::<String>().is_some_and(|w| w.starts_with("attempt to ") && w.ends_with("with overflow")) => { REFUSED.fetch_add(1, Ordering::Relaxed); None }
        Err(e) => std::panic::resume_unwind(e),
    }
}
fn told(test: &str) { println!("{test}: {} numbers the same so far, {} of them no number; {} times the Rust itself stopped", NUMBERS.load(Ordering::Relaxed), NONE.load(Ordering::Relaxed), REFUSED.load(Ordering::Relaxed)) }

struct Dice(u64);
impl Dice {
    fn next(&mut self) -> u32 { self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407); let x = (self.0 >> 33) as u32; x ^ x >> 15 }
    fn below(&mut self, n: usize) -> usize { self.next() as usize % n }
    fn unit(&mut self) -> f32 { (self.next() >> 7) as f32 / (1 << 24) as f32 }
    fn between(&mut self, a: f32, b: f32) -> f32 { a + (b - a) * self.unit() }
    fn pick<T: Copy>(&mut self, of: &[T]) -> T { of[self.below(of.len())] }
}

/// Whether numbers may be so large that whole ones go round: with the Rust's checks on, that stops it.
const HUGE: bool = !cfg!(debug_assertions);
/// A number an axis may have: plain, on the border of a cell, nearly on one, far away, or none.
fn awkward(d: &mut Dice) -> f32 {
    match d.below(if HUGE { 12 } else { 9 }) {
        0..=3 => d.between(-9., 9.),
        4 => d.below(17) as f32 - 8.,
        5 => f32::from_bits(((d.below(17) as f32) - 8.).to_bits().wrapping_add(d.next() % 5).wrapping_sub(2)),
        6 => d.between(-3e4, 3e4),
        7 => d.pick(&[0., -0., 1e-30, -1e-30, 0.5, -0.5, 1e-42]),
        8 => d.between(-9., 9.).round() + 0.5,
        9 => d.pick(&[4_194_304., -4_194_304., 8_388_607., 2_147_483_648., -2_147_483_648., 2_147_483_520., 1e12, -1e12]),
        10 => d.pick(&[f32::NAN, f32::INFINITY, f32::NEG_INFINITY, 1e38, -1e38]),
        _ => d.between(-3e9, 3e9),
    }
}
fn wraps(d: &mut Dice) -> Wrap { d.pick(&[[0; 3], [0; 3], [4, 6, 0], [1, 1, 0], [3, 0, 0], [7, 5, 3], [0, 9, 0], [40, 40, 0], [-2, 3, 1]]) }
fn seeds(d: &mut Dice) -> u32 { d.pick(&[0, 1, 7, u32::MAX, 0x8000_0000, 12345]) ^ (d.next() * d.pick(&[0, 1])) }

/// Places for one call: strewn, awkward, or a row of a picture.
fn some_places(d: &mut Dice) -> Vec<V3> {
    let n = d.pick(&[1, 7, 8, 9, 61, 256, 300]);
    match d.below(3) {
        0 => (0..n).map(|_| [awkward(d), awkward(d), awkward(d)]).collect(),
        1 => { let (a, b, s) = (d.between(-5., 5.), d.between(-5., 5.), d.between(0.001, 0.4)); (0..n).map(|i| [a + i as f32 * s, b, 0.3]).collect() }
        _ => (0..n).map(|_| [d.between(-20., 20.), d.between(-20., 20.), d.between(-20., 20.)]).collect(),
    }
}
fn ways(d: &mut Dice, n: usize) -> Vec<V3> { (0..n).map(|_| if d.below(5) == 0 { [0., 0., 1.] } else { unit([d.between(-1., 1.), d.between(-1., 1.), d.between(-1., 1.)]) }).collect() }

#[test]
fn every_noise_is_the_same() {
    (0..4000u64).into_par_iter().for_each(|round| { unless_refused(|| {
        let d = &mut Dice(round * 977 + 3);
        let (p, w, seed) = (some_places(d), wraps(d), seeds(d));
        let (n, wc) = (p.len(), WrapC(w));
        let flat: Vec<[f32; 2]> = p.iter().map(|p| [p[0], p[1]]).collect();
        let face = ways(d, n);
        let (share, px) = (d.pick(&[0., 0.3, 0.5, 1., 2.]), d.pick(&[0., 1e-4, 0.01, 0.1, 0.3, 1., 5.]));
        let wide = d.pick(&[0., 0.02, 0.2, 0.6, 1.5]);
        let mut c = vec![9f32; n];
        let check = |what: &str, rust: &[f32], c: &[f32]| same(&|| format!("round {round}, {what}, wrap {w:?}, seed {seed}, share {share}, px {px}, wide {wide}"), rust, c);
        let one = |f: &dyn Fn(usize) -> f32| (0..n).map(f).collect::<Vec<f32>>();
        // SAFETY: every list lives through its call, and is as long as is said beside it.
        unsafe {
            let smooth = one(&|i| noise::smooth(p[i], seed, w));
            check("smooth", &smooth, &one(&|i| noise_smooth(V3C(p[i]), seed, wc)));
            noise_smooth_all(l(&p), seed, wc, lm(&mut c));
            check("smooth, all", &smooth, &c);
            let (octaves, mut r) = (d.pick(&[0, 1, 3, 5, 9]), vec![0f32; n]);
            noise::fbm(|i| p[i], octaves, seed, w, &mut r);
            noise_fbm(l(&p), octaves, seed, wc, lm(&mut c));
            check("fbm", &r, &c);
            let how = Rich { octaves: d.pick(&[0, 1, 3, 12, 40]), gain: d.pick(&[0., 0.5, 0.7, 1.]), warp: d.pick(&[0., 0.25, 1.5]), seed, px };
            noise::rich(|i| p[i], how, w, &mut r);
            noise_rich(l(&p), rich_c(how), wc, lm(&mut c));
            check(&format!("{how:?}"), &r, &c);
            let mut to = vec![[0f32; 3]; n];
            noise_places(l(&p), rich_c(how), wc, lm(&mut to));
            check("places", how.places(|i| p[i], n, w).as_flattened(), to.as_flattened());
            noise_grit(l(&p), share, px, seed, wc, lm(&mut c));
            check("grit", &one(&|i| noise::grit(p[i], share, px, seed, w)), &c);
            noise_crystals(l(&p), px, seed, wc, lm(&mut c));
            check("crystals", &one(&|i| noise::crystals(p[i], px, seed, w)), &c);
            noise_facets(l(&p), seed, wc, lm(&mut c));
            check("facets", &one(&|i| noise::facets(p[i], seed, w)), &c);
            let (mut second, mut own) = (vec![0f32; n], vec![0u32; n]);
            noise_cells(l(&p), seed, wc, lm(&mut c), lm(&mut second), lm(&mut own));
            let cells: Vec<_> = p.iter().map(|p| noise::cells(*p, seed, w)).collect();
            check("cells", &one(&|i| cells[i].0), &c);
            check("cells, the second", &one(&|i| cells[i].1), &second);
            assert!(cells.iter().zip(&own).all(|(a, b)| a.2 == *b), "whose cell it is");
            noise_spots(l(&p), share, seed, wc, lm(&mut c));
            check("spots", &one(&|i| noise::spots(p[i], share, seed, w)), &c);
            noise_scratches(l(&flat), wide, px, share, seed, wc, lm(&mut c));
            check("scratches", &one(&|i| noise::scratches(flat[i], wide, px, share, seed, w)), &c);
            let layers = [1f32, 0.6, 0.3, 0.1, 0.05, 0.01];
            let layers = &layers[..d.below(7)];
            noise::strokes(|i| (p[i], face[i]), layers, seed, w, &mut r);
            noise_strokes(l(&p), l(&face), l(layers), seed, wc, lm(&mut c));
            check("strokes", &r, &c);
            let on: Vec<u8> = (0..n).map(|_| u8::from(d.below(4) > 0)).collect();
            let run = ways(d, n);
            let long = d.pick(&[0.5, 2., 6.]);
            noise::furrows(|i| on[i] > 0, |i| (p[i], face[i], run[i]), [long, wide], seed, &mut r);
            noise_furrows(l(&on), l(&p), l(&face), l(&run), long, wide, seed, lm(&mut c));
            check("furrows", &r, &c);
            noise_knit(l(&flat), lm(&mut c));
            check("knit", &one(&|i| noise::knit(flat[i])), &c);
            let over = d.pick(&[-3, 0, 1, 2, 3, 7]);
            for up in [false, true] {
                noise_weave(l(&flat), over, up, lm(&mut c));
                // Of no thread at all nothing is asked in Rust: it would divide by nothing.
                let weave = one(&|i| { let (h, u) = noise::weave(flat[i], over); if up { f32::from(u) } else { h } });
                check(&format!("weave over {over}"), &weave, &c);
            }
            for tile in [false, true] {
                check("veins", &one(&|i| noise::veins(p[i], share, wide - 0.3, seed, tile)), &one(&|i| noise_veins(V3C(p[i]), share, wide - 0.3, seed, tile)));
            }
            check("fallen", &one(&|i| { let f = noise::fallen(flat[i], wide, share, seed, w); f.0 + f.1 * 3. }), &one(&|i| { let f = noise_fallen(V2C(flat[i]), wide, share, seed, wc); f.a + f.b * 3. }));
            let (long, shift) = (d.pick(&[1., 2.5, 4.]), d.pick(&[0., 0.5, -1.]));
            let rust: Vec<_> = flat.iter().map(|p| noise::bricks(*p, long, shift, seed, w)).collect();
            let is: Vec<_> = flat.iter().map(|p| noise_bricks(V2C(*p), long, shift, seed, wc)).collect();
            check("bricks", &one(&|i| rust[i].0), &one(&|i| is[i].inside));
            assert!(rust.iter().zip(&is).all(|(a, b)| a.1 == b.own), "which brick");
            check("heads", &one(&|i| noise::head(flat[i], long, shift, seed, w[1])), &one(&|i| noise_head(V2C(flat[i]), long, shift, seed, w[1])));
            let (ring, wild, knots, tile) = (d.pick(&[0.003, 0.1, 1.]), d.pick(&[0., 0.5, 2.]), d.pick(&[0., 0.5, 1.]), d.pick(&[0.5, 1., 2.7]));
            check("wood", &one(&|i| noise::wood(p[i], ring, wild, seed)), &one(&|i| noise_wood(V3C(p[i]), ring, wild, seed)));
            check("sheet", &one(&|i| noise::sheet(p[i], ring, wild, seed, tile)), &one(&|i| noise_sheet(V3C(p[i]), ring, wild, seed, tile)));
            for t in [0., tile] {
                let rust: Vec<_> = p.iter().map(|p| noise::log(*p, ring, wild, knots, seed, t)).collect();
                let is: Vec<_> = p.iter().map(|p| noise_log(V3C(*p), ring, wild, knots, seed, t)).collect();
                check("log", &one(&|i| rust[i].0), &one(&|i| is[i].a));
                check("knots", &one(&|i| rust[i].1), &one(&|i| is[i].b));
            }
        }
    }); });
    told("noise");
}

// ------------------------------------------------------------------ fields

/// Keeps what the C's words point at while they are used.
#[derive(Default)]
struct Kept(Vec<Box<dyn Any>>);
impl Kept {
    fn list<T: 'static>(&mut self, v: Vec<T>) -> L<T> { let o = l(&v); self.0.push(Box::new(v)); o }
    fn text(&mut self, s: &str) -> *const c_char { let c = CString::new(s).unwrap(); let p = c.as_ptr(); self.0.push(Box::new(c)); p }
}

fn pattern_c(p: &Pattern) -> CPattern {
    CPattern { kind: p.kind as u32, size: p.size, stretch: p.stretch, octaves: p.octaves, rough: p.rough, warp: p.warp, seed: p.seed, share: p.share, wide: p.wide, shift: p.shift, fine: p.fine, boards: p.boards, laid: match p.laid { Lie::Model => 0, Lie::Piece => 1, Lie::Combed => 2 } }
}
const ABOVE: u32 = 28;
fn field_c(f: &Field, k: &mut Kept) -> CField {
    let mut c = CField { is: 0, k: 0, a: 0., b: 0., p: [0.; 3], q: [0.; 3], noise: pattern_c(&Pattern::new(Kind::Smooth, 1.)), stitch: Default::default(), stamp: std::ptr::null(), line: std::ptr::null(), what: std::ptr::null(), mats: L::default(), points: L::default(), curve: L::default(), name: std::ptr::null(), of: L::default() };
    let mut one = |c: &mut CField, of: &Field| { let of = vec![field_c(of, k)]; c.of = k.list(of) };
    match f {
        Field::Num(x) => c.a = *x,
        Field::Noise(p) => { c.is = 1; c.noise = pattern_c(p) }
        Field::Ao(r) => (c.is, c.a) = (2, *r),
        Field::Edge(r) => (c.is, c.a) = (3, *r),
        Field::Cavity(r) => (c.is, c.a) = (4, *r),
        Field::Thin(r) => (c.is, c.a) = (5, *r),
        Field::Proud(r) => (c.is, c.a) = (6, *r),
        Field::Beside { r, of } => { (c.is, c.a) = (7, *r); c.mats = k.list(of.clone()) }
        Field::Raised { wide, by } => (c.is, c.a, c.b) = (8, *wide, *by),
        Field::Sunk { wide, by } => (c.is, c.a, c.b) = (9, *wide, *by),
        Field::Axis(a) => (c.is, c.k) = (10, *a as u32),
        Field::Flat(a) => (c.is, c.k) = (11, *a as u32),
        Field::Facing(p) => (c.is, c.p) = (12, *p),
        Field::Toward(p, q) => (c.is, c.p, c.q) = (13, *p, *q),
        Field::Ball { at, r } => (c.is, c.p, c.q) = (14, *at, *r),
        Field::Room(p, q) => (c.is, c.p, c.q) = (15, *p, *q),
        Field::Line { points, is } => { (c.is, c.line) = (16, std::ptr::from_ref(points).cast()); c.k = match is { LineIs::Off => 0, LineIs::Side => 1, LineIs::Along => 2 } }
        Field::Stitch { points, long, gap, wide, off } => { (c.is, c.line) = (17, std::ptr::from_ref(points).cast()); c.stitch = CStitch { length: *long, gap: *gap, wide: *wide, off: *off } }
        Field::Near { points, r } => { (c.is, c.a) = (18, *r); c.points = k.list(points.clone()) }
        Field::Stamp { at, up, dir, size, loops, ring, soft, deep } => {
            let loops: Vec<_> = loops.iter().map(|x| k.list(x.clone())).collect();
            let loops = k.list(loops);
            c.is = 19;
            c.stamp = k.list(vec![CStamp { at: *at, up: *up, dir: dir.unwrap_or_default(), has: dir.is_some(), size: *size, loops, ring: *ring, soft: *soft, deep: *deep }]).p;
        }
        Field::Part => c.is = 20,
        Field::Tall => c.is = 21,
        Field::Mark(name) => { c.is = 22; c.name = k.text(name) }
        Field::Op { how, of } => { c.is = 23; c.k = match how { How::Add => 0, How::Sub => 1, How::Mul => 2, How::Min => 3, How::Max => 4 }; let of = of.iter().map(|x| field_c(x, k)).collect(); c.of = k.list(of) }
        Field::Step { of, a, b } => { one(&mut c, of); (c.is, c.a, c.b) = (24, *a, *b) }
        Field::Curve { of, points } => { one(&mut c, of); c.is = 25; c.curve = k.list(points.clone()) }
        Field::Wave { of, period } => { one(&mut c, of); (c.is, c.a) = (26, *period) }
        Field::Pow { of, by } => { one(&mut c, of); (c.is, c.a) = (27, *by) }
        above => { (c.is, c.what) = (ABOVE, std::ptr::from_ref(above).cast()); c.k = if matches!(above, Field::Ornament { .. } | Field::Sewn { .. } | Field::Hide { .. } | Field::Pelt { .. } | Field::Visage(_) | Field::Face { .. } | Field::Hairs { .. }) { 12 } else { 1 } }
    }
    c
}

/// What the parts above answer, here from the Rust.
struct Host<'a> { s: &'a Scene, b: &'a Batch }
// SAFETY of all of them: `of` is the `Host` of the call at work, on the same thread, and the rest is of the C's own lists.
extern "C" fn above_run(of: *const c_void, what: *const c_void, _: *mut CBatch, _: *const CScene, out: L<f32>) {
    unsafe { let h = &*of.cast::<Host>(); (*what.cast::<Field>()).run(h.b, h.s, std::slice::from_raw_parts_mut(out.p, out.n)) }
}
extern "C" fn above_line(of: *const c_void, line: *const c_void) -> usize {
    unsafe { (*of.cast::<Host>()).s.lines.iter().position(|x| x.is(&*line.cast::<way::Way>())).unwrap_or(usize::MAX) }
}
extern "C" fn above_off(of: *const c_void, line: usize, _: *const CBatch, out: L<[f32; 3]>) {
    unsafe { let h = &*of.cast::<Host>(); std::slice::from_raw_parts_mut(out.p, out.n).copy_from_slice(&h.s.lines[line].at(h.b)) }
}
extern "C" fn above_boards(of: *const c_void, _: *const CBatch, wide: f64, out: L<CBoard>) -> bool {
    let h = unsafe { &*of.cast::<Host>() };
    if h.b.wood.is_empty() || h.s.planks.all.is_empty() { return false }
    let none = planks::At { off: f32::MAX, ..Default::default() };
    for (i, o) in unsafe { std::slice::from_raw_parts_mut(out.p, out.n) }.iter_mut().enumerate() {
        let a = h.s.planks.all.get(h.b.wood[i] as usize).map_or(none, |k| k.at(h.b.p[i], h.b.n[i], wide));
        *o = CBoard { p: a.p, seed: a.seed, off: a.off };
    }
    true
}
extern "C" fn above_ends(of: *const c_void, _: *const CBatch, out: L<f32>) -> bool {
    let h = unsafe { &*of.cast::<Host>() };
    if h.b.wood.is_empty() || h.s.planks.all.is_empty() { return false }
    unsafe { std::slice::from_raw_parts_mut(out.p, out.n) }.iter_mut().enumerate().for_each(|(i, o)| *o = h.s.planks.all.get(h.b.wood[i] as usize).map_or(0., |w| w.end(h.b.p[i], h.b.n[i])));
    true
}
extern "C" fn above_course(of: *const c_void, _: *const CBatch, long: f32, high: f32, out: L<[f32; 2]>) -> bool {
    let h = unsafe { &*of.cast::<Host>() };
    unsafe { std::slice::from_raw_parts_mut(out.p, out.n) }.iter_mut().enumerate().for_each(|(i, o)| if let Some(c) = h.s.courses.get(h.b.part[i] as usize) { *o = c.at(h.b.p[i], h.b.n[i], long, high) });
    true
}
fn above(h: &Host) -> CAbove { CAbove { of: std::ptr::from_ref(h).cast(), run: Some(above_run), line: Some(above_line), off: Some(above_off), boards: Some(above_boards), ends: Some(above_ends), course: Some(above_course) } }

fn frames_c(f: &[Frame]) -> Vec<CFrame> { f.iter().map(|f| CFrame { at: f.at, axes: f.axes, seed: f.seed, ends: f.ends }).collect() }

/// A place to paint: what a scene has, from a real mesh of three parts, and rows of places on it.
struct Stage { s: Scene, mesh: Mesh, tris: Vec<[u32; 3]>, relief: Vec<(f64, Vec<f32>)> }
fn line() -> way::Way { way::Way::from(&[[-0.2, 0.01, 0.31], [0.1, 0.05, 0.31], [0.24, -0.08, 0.31]][..]) }
fn other() -> way::Way { way::Way::from(&[[0., 0., 5.], [1., 0., 5.]][..]) }
fn stamps() -> Vec<Field> {
    let at = |loops, ring| Field::Stamp { at: [0.05, 0., 0.3], up: [0., 1., 0.], dir: None, size: [0.2, 0.14], loops, ring, soft: 0.002, deep: 0.05 };
    let star: Vec<[f64; 2]> = (0..10).map(|i| { let (a, r) = (i as f64 * 0.628, if i % 2 == 0 { 1. } else { 0.4 }); [a.cos() * r, a.sin() * r] }).collect();
    vec![at(vec![], 0.), at(vec![], 0.01), at(vec![star.clone(), vec![[-0.2, -0.2], [0.2, -0.2], [0.2, 0.2], [-0.2, 0.2]]], 0.), at(vec![star], 0.006)]
}
fn probed() -> Vec<Field> { vec![Field::Ao(0.1), Field::Edge(0.02), Field::Cavity(0.02), Field::Thin(0.03), Field::Proud(0.05), Field::Beside { r: 0.01, of: vec![1, 3] }] }

fn stage(tile: Option<f32>, side: usize) -> Stage {
    let of = |s: &Shape, by: V3| { let mut m = relay_art::shapes::shape_mesh(s, &Default::default()).unwrap().triangulate(); m.positions = std::sync::Arc::new(m.positions.iter().map(|p| add(*p, by)).collect()); m };
    let mut mesh = Mesh::new();
    let (mut part, mut tris) = (Vec::new(), Vec::new());
    for (k, m) in [of(&Shape::Box { size: [0.6, 0.3, 0.6], bev: 0.01, seg: 1 }, [0.; 3]), of(&Shape::Lathe { prof: vec![[0., 0.], [0.12, 0.], [0.1, 0.5], [0., 0.5]], seg: 24, rim: Vec::new(), inside: false }, [0.7, 0., 0.]), of(&Shape::Box { size: [0.05, 1.2, 0.03], bev: 0., seg: 1 }, [-0.6, 0.2, 0.1])].into_iter().enumerate() {
        part.extend(std::iter::repeat_n(k as u32, m.faces()));
        mesh.append(&m);
    }
    for f in 0..mesh.faces() { let v = mesh.face_verts(f); tris.push([v[0], v[1], v[2]]) }
    mesh.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(part.into()));
    let bvh = Bvh::of(&mesh);
    let d = &mut Dice(5);
    let mut s = Scene { tile, frames: paint::frames(&mesh), courses: courses::of(&mesh, 3), ..Default::default() };
    s.planks = std::sync::Arc::new(planks::Planks::new(&mesh, |_| true));
    s.lines = vec![way::Laid::new(&line(), &way::Ground { all: &bvh, own: None })];
    s.probes = probed().into_iter().take(5).enumerate().map(|(i, f)| { let side = [1, 2, 33, 64, 128][i]; (f, Small { side, v: (0..side * side).map(|_| d.unit()).collect() }) }).collect();
    s.stamps = stamps().into_iter().map(|f| (f, [0.05, 0., 0.3], [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]])).collect();
    s.marks = ["broken", "edge", "low", "use"].map(|n| (n.to_string(), (0..mesh.positions.len()).map(|_| d.between(-0.1, 1.1)).collect())).into();
    let relief: Vec<(f64, Vec<f32>)> = [(0.012, 0.002), (0.05, 0.)].map(|(w, by)| (w, (0..side * side).map(|_| d.between(-by, by)).collect())).into();
    s.relief = relief.iter().map(|(w, v)| (*w, Relief::new(v))).collect();
    Stage { s, mesh, tris, relief }
}

/// `n` places in a row over a face of it, the row's first pixel at `first`.
fn batch(st: &Stage, d: &mut Dice, n: usize, first: usize, px: f32) -> Batch {
    let mut b = Batch::default();
    (b.px, b.mat) = (px, 0);
    if d.below(2) == 0 { let a = d.between(0., 6.25); b.turn = Some([a.cos(), a.sin(), d.between(-3., 3.), d.between(-3., 3.)]) }
    let part = st.mesh.u32s("part").unwrap();
    let pos = &st.mesh.positions;
    let mut run = 0;
    let mut f = 0;
    for i in 0..n {
        if run == 0 { run = d.pick(&[5, 40, 200]); f = d.below(st.tris.len()) }
        run -= 1;
        let v = st.tris[f];
        let (x, y) = (d.unit(), d.unit());
        let (x, y) = if x + y > 1. { (1. - x, 1. - y) } else { (x, y) };
        let w = [1. - x - y, x, y];
        let c = v.map(|k| pos[k as usize]);
        let mut p = add(add(mul(c[0], w[0]), mul(c[1], w[1])), mul(c[2], w[2]));
        // Far past the tile too, where whole numbers go round; a build that checks them stays on it.
        if let Some(tile) = st.s.tile { p = if HUGE { [(first + i) as f32 * px, (first / 1024) as f32 * px, 0.] } else { [((first + i) % 1024) as f32 / 1024. * tile, (first / 1024) as f32 / 1024. * tile, 0.] } }
        b.p.push(p);
        b.n.push(if st.s.tile.is_some() { [0., 0., 1.] } else { unit(cross(sub(c[1], c[0]), sub(c[2], c[0]))) });
        b.flat.push([p[0] + 0.1, p[1] - p[2]]);
        b.uv.push([d.between(-0.1, 1.1), d.unit()]);
        b.part.push(part[f]);
        b.of.push((v, w));
        b.wood.push(st.s.planks.of.get(f).copied().unwrap_or(0));
        b.at.push((first + i) as u32);
    }
    b
}

struct SceneC { kept: Kept, s: CScene, mem: Box<CMem> }
impl SceneC {
    fn new(st: &Stage) -> SceneC {
        let mut kept = Kept::default();
        let mut mem = Box::new(CMem([0; 48]));
        unsafe { mem_open(&mut *mem) };
        let s = &st.s;
        let probes = s.probes.iter().map(|(f, p)| CProbe { f: field_c(f, &mut kept), small: CSmall { side: p.side, v: kept.list(p.v.clone()) } }).collect();
        let stamps = s.stamps.iter().map(|(f, at, ways)| CPut { f: field_c(f, &mut kept), at: *at, ways: *ways }).collect();
        let marks = s.marks.iter().map(|(n, v)| CMark { name: kept.text(n), v: kept.list(v.clone()) }).collect();
        let relief = st.relief.iter().enumerate().map(|(i, (wide, v))| COver { wide: *wide, r: unsafe { relief_new(&mut *mem, l(v), i as u32 * 7 + 1) } }).collect();
        let none = CAbove { of: std::ptr::null(), run: None, line: None, off: None, boards: None, ends: None, course: None };
        let c = CScene { worked: L::default(), probes: kept.list(probes), frames: kept.list(frames_c(&s.frames)), stamps: kept.list(stamps), marks: kept.list(marks), relief: kept.list(relief), tiled: s.tile.is_some(), tile: s.tile.unwrap_or(0.), above: none };
        SceneC { kept, s: c, mem }
    }
}
impl Drop for SceneC { fn drop(&mut self) { unsafe { mem_close(&mut *self.mem) }; self.kept.0.clear() } }

/// The C's own batch, which reads the lists of the Rust's.
struct BatchC(Box<CBatch>);
impl BatchC {
    fn new() -> BatchC { unsafe { let mut b: Box<CBatch> = Box::new(std::mem::zeroed()); batch_open(&mut *b); BatchC(b) } }
    fn of(&mut self, b: &Batch) {
        unsafe { batch_clear(&mut *self.0) };
        let c = &mut *self.0;
        (c.px, c.mat, c.turned, c.turn) = (b.px, b.mat, b.turn.is_some(), b.turn.unwrap_or_default());
        (c.p, c.n, c.flat, c.uv, c.part, c.at, c.of) = (l(&b.p), l(&b.n), l(&b.flat), l(&b.uv), l(&b.part), l(&b.at), l(&b.of));
    }
}
impl Drop for BatchC { fn drop(&mut self) { unsafe { batch_close(&mut *self.0) } } }

fn run_c(f: &CField, b: &mut BatchC, s: &CScene, out: &mut [f32]) {
    unsafe {
        let why = field_wrong(f, &*b.0, s);
        assert!(why.is_null(), "{}", CStr::from_ptr(why).to_string_lossy());
        field_run(f, &mut *b.0, s, lm(out));
    }
}

const KINDS: [Kind; 27] = [Kind::Smooth, Kind::Fbm, Kind::Ridge, Kind::Cells, Kind::Cracks, Kind::Spots, Kind::Fibres, Kind::Wood, Kind::Scratches, Kind::Strokes, Kind::Weave, Kind::Warp, Kind::Knit, Kind::Bricks, Kind::Brick, Kind::Heads, Kind::Leaves, Kind::Leaf, Kind::Grit, Kind::Crystals, Kind::Facets, Kind::Rings, Kind::Knots, Kind::End, Kind::Joint, Kind::Board, Kind::Veins];

#[test]
fn sizes_are_as_c_has_them() {
    assert_eq!(std::mem::size_of::<([u32; 3], V3)>(), 24);
    let x = ([1u32, 2, 3], [4f32, 5., 6.]);
    assert!(std::ptr::from_ref(&x.0).cast::<u8>() < std::ptr::from_ref(&x.1).cast::<u8>(), "the points first, then their shares");
    KINDS.iter().enumerate().for_each(|(i, k)| assert_eq!(*k as usize, i));
}

/// A pattern of every kind, told all that one can be told.
fn any_pattern(d: &mut Dice, kind: Kind, tiled: bool) -> Pattern {
    let mut p = Pattern::new(kind, d.pick(&[0.0005, 0.004, 0.03, 0.2, 1.5]));
    if d.below(3) == 0 { p.stretch = [d.pick(&[0.5, 1., 6., 20.]), d.pick(&[1., 2.]), d.pick(&[1., 0.3])] }
    p.octaves = d.pick(&[0, 1, 2, 5, 9]);
    p.rough = d.pick(&[0.5, 0.5, 0.7, 0.2]);
    p.warp = d.pick(&[0., 0., 0.4, 2.]);
    p.seed = seeds(d);
    p.share = d.pick(&[0., 0.3, 0.5, 1.]);
    p.wide = d.pick(&[0., 0.0004, 0.4, 0.9]);
    p.shift = d.pick(&[0., 0.5, -1.]);
    p.fine = d.below(12) == 0;
    p.boards = d.pick(&[0., 0., 0.12, 0.04]);
    p.laid = if tiled { Lie::Model } else { d.pick(&[Lie::Model, Lie::Model, Lie::Piece, Lie::Combed]) };
    p
}

#[test]
fn every_pattern_is_the_same() {
    for tile in [None, Some(1.), Some(0.37)] {
        let st = stage(tile, 1024);
        KINDS.par_iter().for_each(|kind| {
            let mut sc = SceneC::new(&st);
            let mut c = BatchC::new();
            let d = &mut Dice(*kind as u64 * 31 + 7);
            for round in 0..500 {
                let f = Field::Noise(any_pattern(d, *kind, tile.is_some()));
                let n = d.pick(&[1, 8, 61, 255, 256, 257, 400]);
                let (first, px) = (d.below(1 << 19), d.pick(&[1e-5, 0.0004, 0.001, 0.02]));
                let b = batch(&st, d, n, first, px);
                let (mut rust, mut is) = (vec![0f32; n], vec![7f32; n]);
                if unless_refused(|| f.run(&b, &st.s, &mut rust)).is_none() { continue }
                c.of(&b);
                let h = Host { s: &st.s, b: &b };
                sc.s.above = above(&h);
                let mut k = Kept::default();
                run_c(&field_c(&f, &mut k), &mut c, &sc.s, &mut is);
                same(&|| format!("{round}, tile {tile:?}, px {px}: {f:?}"), &rust, &is);
                if let Field::Noise(p) = &f { assert_eq!(p.finest(), unsafe { pattern_finest(&pattern_c(p)) }) }
            }
        });
    }
    told("patterns");
}

/// A field of any kind, with others in it.
fn any_field(d: &mut Dice, tiled: bool, deep: usize) -> Field {
    let p3 = |d: &mut Dice| [d.between(-0.5, 0.7) as f64, d.between(-0.3, 0.3) as f64, d.between(-0.1, 0.6) as f64];
    if deep > 0 && d.below(3) > 0 {
        let x = Box::new(any_field(d, tiled, deep - 1));
        return match d.below(9) {
            0 => Field::Step { of: x, a: d.unit() as f64, b: d.unit() as f64 },
            1 => { let n = 1 + d.below(5); Field::Curve { of: x, points: (0..n).map(|i| [i as f64 * 0.25, d.unit() as f64]).collect() } }
            2 => Field::Wave { of: x, period: d.pick(&[0.1, 1.]) },
            3 => Field::Pow { of: x, by: d.pick(&[0.5, 1., 2., 3.3]) },
            _ => { let n = d.pick(&[0, 1, 1, 1, 2]); let how = d.pick(&[How::Add, How::Sub, How::Mul, How::Mul, How::Min, How::Max]); let mut of = vec![*x]; of.extend((0..n).map(|_| any_field(d, tiled, deep - 1))); if d.below(20) == 0 { of.clear() } Field::Op { how, of } }
        };
    }
    match d.below(22) {
        0 | 1 => Field::Num(d.pick(&[0., -0., 1., 0.4, -2.])),
        2..=5 => { let k = d.pick(&KINDS); Field::Noise(any_pattern(d, k, tiled)) }
        6 | 7 => probed().swap_remove(d.below(6)),
        8 => { let (wide, by) = (d.pick(&[0.012, 0.05, 0.9]), d.pick(&[0.001, 0.])); if d.below(2) == 0 { Field::Raised { wide, by } } else { Field::Sunk { wide, by } } }
        9 => Field::Axis(d.below(3) as u8),
        10 => Field::Flat(d.below(2) as u8),
        11 => Field::Facing(d.pick(&[[0., 0., 1.], [1., 2., 0.], [0.; 3]])),
        12 => Field::Toward(p3(d), p3(d)),
        13 => Field::Ball { at: p3(d), r: [0.1, 0.2, 0.3] },
        14 => Field::Room(p3(d), p3(d)),
        15 => Field::Line { points: if d.below(4) == 0 { other() } else { line() }, is: d.pick(&[LineIs::Off, LineIs::Side, LineIs::Along]) },
        16 => Field::Stitch { points: if d.below(4) == 0 { other() } else { line() }, long: 0.02, gap: 0.007, wide: 0.004, off: d.pick(&[0., 0.01]) },
        17 => { let n = d.below(6); Field::Near { points: (0..n).map(|_| p3(d)).collect(), r: d.pick(&[0.05, 0.4]) } }
        18 => { let mut s = stamps(); if d.below(5) == 0 { if let Field::Stamp { ring, .. } = &mut s[0] { *ring = 0.5 } } let i = d.below(4); s.swap_remove(i) }
        19 => d.pick(&[Some(Field::Part), None].each_ref()).clone().unwrap_or(Field::Tall),
        20 => Field::mark(d.pick(&["broken", "edge", "use", "struck"])),
        _ => Field::Rim(0.002),
    }
}

#[test]
fn every_field_is_the_same() {
    for tile in [None, Some(0.8)] {
        let st = stage(tile, 1024);
        (0..16u64).into_par_iter().for_each(|lot| {
            let mut sc = SceneC::new(&st);
            let mut c = BatchC::new();
            let d = &mut Dice(lot * 1009 + 11);
            for round in 0..400 {
                let n = d.pick(&[1, 9, 128, 300]);
                let (first, px) = (d.below(1 << 19), d.pick(&[0.0004, 0.002, 0.02]));
                let b = batch(&st, d, n, first, px);
                c.of(&b);
                let h = Host { s: &st.s, b: &b };
                sc.s.above = above(&h);
                // Several on the same places, as coats are: what one worked out the next finds.
                for _ in 0..4 {
                    let f = any_field(d, tile.is_some(), 4);
                    let (mut rust, mut is) = (vec![0f32; n], vec![7f32; n]);
                    // What it had begun is left half worked out in its batch: the rest of this one is not to be trusted.
                    if unless_refused(|| f.run(&b, &st.s, &mut rust)).is_none() { break }
                    let mut k = Kept::default();
                    run_c(&field_c(&f, &mut k), &mut c, &sc.s, &mut is);
                    same(&|| format!("{lot}.{round}, tile {tile:?}, px {px}: {f:?}"), &rust, &is);
                }
            }
        });
        let v = &st.s.probes[2].1;
        let c = CSmall { side: v.side, v: l(&v.v) };
        let d = &mut Dice(1);
        for _ in 0..10_000 { let (x, y) = (awkward(d), d.between(-1., 2.)); same(&|| format!("small at {x} {y}"), &[v.at(x, y)], &[unsafe { small_at(&c, x, y) }]) }
    }
    told("fields");
}

/// Every ready material: name, kind, new and worn.
fn materials() -> Vec<(String, Mat)> {
    let mut out = Vec::new();
    for name in mats::NAMES {
        let kinds = mats::KINDS.iter().find(|k| k.0 == name).map_or(&[][..], |k| k.1);
        for kind in std::iter::once(None).chain(kinds.iter().map(|k| Some(k.to_string()))) {
            for (wear, seed) in [(0.4, 1), (1., 77)] {
                let look = mats::Look { kind: kind.clone(), wear, dirt: wear, age: wear, damp: if seed == 77 { 0.5 } else { 0. }, seed, boards: Some(0.12), ..Default::default() };
                if let Some(m) = mats::made(name, &look) { out.push((format!("{name} {kind:?} {wear}"), m)) }
            }
        }
    }
    for w in mats::WEAVES { if let Some(m) = mats::made("cloth", &mats::Look { weave: w.to_string(), ..Default::default() }) { out.push((format!("cloth {w}"), m)) } }
    out
}

#[test]
fn every_ready_material_is_the_same() {
    let all = materials();
    let fields: usize = all.iter().map(|m| m.1.layers.iter().map(|l| l.fields().count()).sum::<usize>()).sum();
    for tile in [None, Some(1.)] {
        let st = stage(tile, 1024);
        all.par_iter().enumerate().for_each(|(i, (name, mat))| {
            let mut sc = SceneC::new(&st);
            let mut c = BatchC::new();
            let d = &mut Dice(i as u64 + 1);
            for px in [0.0003, 0.002] {
                let first = d.below(1 << 19);
                let b = batch(&st, d, 256, first, px);
                c.of(&b);
                let h = Host { s: &st.s, b: &b };
                sc.s.above = above(&h);
                for (k, layer) in mat.layers.iter().enumerate() {
                    for f in layer.fields() {
                        let (mut rust, mut is) = (vec![0f32; 256], vec![7f32; 256]);
                        f.run(&b, &st.s, &mut rust);
                        let mut kept = Kept::default();
                        run_c(&field_c(f, &mut kept), &mut c, &sc.s, &mut is);
                        same(&|| format!("{name}, coat {k}, tile {tile:?}, px {px}: {f:?}"), &rust, &is);
                    }
                }
            }
        });
    }
    println!("{} materials of {fields} fields", all.len());
    told("materials");
}

#[test]
fn what_was_worked_out_is_found_again() {
    let mut st = stage(None, 256);
    let p = Pattern { octaves: 0, ..Pattern::new(Kind::Fbm, 0.03) };
    let w = std::sync::Arc::new(Worked::new(256));
    st.s.worked = vec![(p.clone(), w.clone())];
    let mut sc = SceneC::new(&st);
    let mut mem = CMem([0; 48]);
    unsafe {
        mem_open(&mut mem);
        let cw = worked_new(&mut mem, 256);
        let kept = [CKept { p: pattern_c(&p), w: cw }];
        sc.s.worked = l(&kept);
        let f = Field::Noise(p);
        for again in 0..2 {
            for row in 0..256usize {
                let b = batch(&st, &mut Dice(row as u64), 200, row * 256, 0.001);
                let mut c = BatchC::new();
                c.of(&b);
                let h = Host { s: &st.s, b: &b };
                sc.s.above = above(&h);
                let (mut rust, mut is) = (vec![0f32; 200], vec![0f32; 200]);
                f.run(&b, &st.s, &mut rust);
                run_c(&field_c(&f, &mut Kept::default()), &mut c, &sc.s, &mut is);
                same(&|| format!("time {again}, row {row}"), &rust, &is);
            }
            assert_eq!(w.bytes(), worked_bytes(cw));
        }
        worked_done(cw);
        mem_close(&mut mem);
    }
}

// ------------------------------------------------------------------ the colour of a few places

struct Tones<'a>(&'a Host<'a>);
extern "C" fn scan_color(_: *const c_void, what: *const c_void, b: *const CBatch, s: *const CScene, out: L<V3>) -> bool {
    unsafe {
        let (Paint::Scan { of, tint, scale }, b, s) = (&*what.cast::<Paint>(), &*b, &*s) else { return false };
        let Some(laid) = scan::Laid::new(of, *scale, s.tiled.then_some(s.tile), b.px) else { return false };
        for i in 0..b.p.n { *out.p.add(i) = laid.color(tint, *b.p.p.add(i), *b.n.p.add(i)) }
    }
    true
}
/// A field of the parts above for any batch at all: it is asked from many threads, each with places of its own.
extern "C" fn tone_above(of: *const c_void, what: *const c_void, b: *mut CBatch, _: *const CScene, out: L<f32>) {
    unsafe {
        let (h, c) = ((*of.cast::<Tones>()).0, &*b);
        let part = |x: &L<V3>| std::slice::from_raw_parts(x.p, x.n).to_vec();
        let mut b = Batch::default();
        (b.px, b.p, b.n) = (c.px, part(&c.p), part(&c.n));
        b.flat = std::slice::from_raw_parts(c.flat.p, c.flat.n).to_vec();
        b.uv = std::slice::from_raw_parts(c.uv.p, c.uv.n).to_vec();
        b.part = std::slice::from_raw_parts(c.part.p, c.part.n).to_vec();
        b.at = std::slice::from_raw_parts(c.at.p, c.at.n).to_vec();
        (*what.cast::<Field>()).run(&b, h.s, std::slice::from_raw_parts_mut(out.p, out.n));
    }
}
fn paint_c(p: &Option<Paint>, k: &mut Kept) -> CPaint {
    let mut c = CPaint { is: 0, one: [0.; 3], field: field_c(&Field::Num(0.), k), colours: L::default(), scan: std::ptr::null() };
    match p {
        None => {}
        Some(Paint::One(x)) => (c.is, c.one) = (1, *x),
        Some(Paint::Ramp(f, x)) => { (c.is, c.field) = (2, field_c(f, k)); c.colours = k.list(x.clone()) }
        Some(p) => (c.is, c.scan) = (3, std::ptr::from_ref(p).cast()),
    }
    c
}

#[test]
fn every_tone_is_the_same() {
    let st = stage(None, 64);
    let plain = Scene { frames: paint::frames(&st.mesh), ..Default::default() };
    let (h, frames) = (Host { s: &plain, b: &Batch::default() }, frames_c(&plain.frames));
    for (i, (name, mat)) in materials().iter().enumerate() {
        let n = [1000, 256, 255, 1, 0][i % 5];
        let b = batch(&st, &mut Dice(i as u64), n, 0, 0.001);
        let at: Vec<(V3, V3)> = b.p.iter().copied().zip(b.n.iter().copied()).collect();
        let rust = tone::at(mat, &st.mesh, 1, &at);
        let mut k = Kept::default();
        let mask = |f: &Option<Field>, k: &mut Kept| f.as_ref().map_or(std::ptr::null(), |f| { let v = vec![field_c(f, k)]; k.list(v).p.cast_const() });
        let nil = std::ptr::null();
        let layers: Vec<CLayer> = mat.layers.iter().map(|l| CLayer { color: paint_c(&l.color, &mut k), glow: paint_c(&None, &mut k), rough: nil, metal: nil, height: nil, mask: mask(&l.mask, &mut k), alpha: nil, lean: nil, level: l.level, fill: l.fill, multiply: l.multiply, grain: 0, grain_scale: 0., like: std::ptr::null() }).collect();
        let tones = Tones(&h);
        let up = CAbove { of: std::ptr::from_ref(&tones).cast(), run: Some(tone_above), line: None, off: None, boards: None, ends: None, course: None };
        let scans = CScans { of: std::ptr::null(), color: Some(scan_color) };
        for threads in [1, 8] {
            let mut out = vec![[0f32; 3]; n];
            let why = unsafe { tone_at(l(&layers), l(&frames), &up, &scans, 1, l(&b.p), l(&b.n), threads, lm(&mut out)) };
            assert!(why.is_null(), "{name}: {}", unsafe { CStr::from_ptr(why) }.to_string_lossy());
            same(&|| format!("the tone of {name}"), rust.as_flattened(), out.as_flattened());
        }
    }
    told("tones");
}

// ------------------------------------------------------------------ blocks and files

fn block(d: &mut Dice) -> [[f32; 16]; 3] {
    let c = |d: &mut Dice| [d.between(0., 255.), d.between(0., 255.), d.between(0., 255.)];
    let (a, b, e) = (c(d), c(d), c(d));
    let kind = d.below(if HUGE { 11 } else { 9 });
    let cut = d.next();
    let mut px = [[0f32; 16]; 3];
    let whole = d.below(2) == 0;
    for i in 0..16 {
        let t = i as f32 / 15.;
        for k in 0..3 {
            let v = match kind {
                0 => a[k],
                1 => a[k] + (b[k] - a[k]) * t,
                2 | 3 => (if cut >> i & 1 == 1 { a[k] } else { b[k] }) + d.between(-4., 4.),
                4 => d.between(0., 255.),
                5 => a[k] + d.between(-3., 3.),
                6 => if k == cut as usize % 3 { d.between(0., 255.) } else { a[k] + (b[k] - a[k]) * t },
                7 => if i % 4 < 2 { a[k] + t * 9. } else { b[k] + (e[k] - b[k]) * (i / 4) as f32 / 3. },
                8 => d.pick(&[0., 255.]),
                9 => d.between(-300., 700.),
                _ => d.pick(&[f32::NAN, 1e9, -1e9, 0., 255., f32::INFINITY, 12.]),
            };
            px[k][i] = if kind < 9 { let v = v.clamp(0., 255.); if whole { v.round() } else { v } } else { v };
        }
    }
    px
}

#[test]
fn every_block_is_the_same() {
    let ways: Vec<[usize; 8]> = (0..64u64).into_par_iter().map(|lot| {
        let (d, mut ways) = (&mut Dice(lot + 99), [0; 8]);
        for i in 0..5000 {
            let px = block(d);
            let (seven, five) = (bc::bc7(&px), bc::bc5(&px));
            assert_eq!(seven, unsafe { bc_7(&CBlock(px)) }.0, "BC7 {lot}.{i}: {px:?}");
            assert_eq!(five, unsafe { bc_5(&CBlock(px)) }.0, "BC5 {lot}.{i}: {px:?}");
            ways[seven[0].trailing_zeros().min(7) as usize] += 1;
        }
        ways
    }).collect();
    let all: Vec<usize> = (0..8).map(|k| ways.iter().map(|w| w[k]).sum()).collect();
    println!("blocks written each way: {all:?}");
    assert!([1, 3, 5, 6].iter().all(|w| all[*w] > 1000));
    let d = &mut Dice(4);
    for _ in 0..100_000 { let x = if d.below(3) == 0 { awkward(d) } else { d.between(-0.1, 1.1) }; same(&|| format!("seen {x}"), &[paint::seen(x)], &[unsafe { tex_seen(x) }]) }
}

/// The tiles of two recipes, small: their colour, normal and other pictures.
fn pictures(size: u32) -> Vec<(String, usize, Vec<V3>)> {
    let e = relay_art::engine::Engine::new(relay_art::cache::Cache::new(1 << 28, None));
    let mut out = Vec::new();
    for r in ["textures", "world"] {
        let text = std::fs::read_to_string(format!("recipes/{r}.star")).unwrap();
        for t in &e.recipe(&format!("{r}.star"), &text).unwrap().tiles {
            let maps = relay_art::tex::tile(&relay_art::tex::Tile { size, ..t.clone() });
            for (k, png) in &maps.files { let (side, px) = paint::pixels(png).unwrap(); out.push((format!("{} {k:?}", t.name), side, px.iter().map(|p| p.map(|x| x as f32)).collect())) }
        }
    }
    out
}

fn dds_c(px: &[V3], side: usize, of: Of, threads: u32) -> Option<Vec<u8>> {
    unsafe {
        let (mut m, mut out) = (CMem([0; 48]), L::default());
        mem_open(&mut m);
        let ok = bc_dds(&mut m, l(px), side, match of { Of::Color => 0, Of::Data => 1, Of::Normal => 2 }, threads, &mut out);
        let v = ok.then(|| std::slice::from_raw_parts(out.p, out.n).to_vec());
        mem_close(&mut m);
        v
    }
}

#[test]
fn every_file_is_the_same() {
    let mut all = pictures(256);
    let real = all.len();
    let d = &mut Dice(8);
    // Odd sides too: what comes out is no picture, and yet the same.
    for side in [1usize, 2, 3, 4, 5, 6, 7, 8, 13, 16, 31, 64, 100, 128] {
        all.push((format!("noise {side}"), side, (0..side * side).map(|_| [d.between(0., 255.), d.between(0., 255.), d.between(0., 255.)]).collect()));
        all.push((format!("flat {side}"), side, vec![[200., 13., 77.]; side * side]));
        all.push((format!("gradient {side}"), side, (0..side * side).map(|i| [(i % side) as f32 * 255. / side as f32, (i / side) as f32 * 255. / side as f32, 128.]).collect()));
    }
    all.par_iter().for_each(|(name, side, px)| for of in [Of::Color, Of::Data, Of::Normal] {
        let rust = bc::dds(px.clone(), *side, of);
        for threads in [1, 8] { assert!(dds_c(px, *side, of, threads).as_ref() == Some(&rust), "{name} as {of:?} on {threads}") }
    });
    assert!(dds_c(&[], 0, Of::Data, 1).is_none() && dds_c(&[[0.; 3]; 8], 3, Of::Data, 1).is_none());
    println!("{real} pictures of recipes and {} others, three ways each", all.len() - real);
}

// ------------------------------------------------------------------ how fast

/// The least of a few times each, by turns, in milliseconds.
fn race(mut rust: impl FnMut(), mut c: impl FnMut()) -> [f64; 2] {
    let mut best = [f64::MAX; 2];
    for _ in 0..5 {
        let t = Instant::now(); rust(); best[0] = best[0].min(t.elapsed().as_secs_f64() * 1e3);
        let t = Instant::now(); c(); best[1] = best[1].min(t.elapsed().as_secs_f64() * 1e3);
    }
    best
}
fn say(what: &str, one: [f64; 2], eight: [f64; 2]) {
    println!("{what:<26} {:8.2} {:8.2} {:5.0} %   {:8.2} {:8.2} {:5.0} %{}", one[0], one[1], one[1] / one[0] * 100., eight[0], eight[1], eight[1] / eight[0] * 100., if one[1] > one[0] * 1.02 { "   SLOWER" } else { "" });
}

#[test]
#[ignore]
fn how_fast() {
    const SIDE: usize = 1024;
    let only = std::env::var("ONLY").unwrap_or_default();
    let st = stage(None, SIDE);
    let pool = |n| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap();
    let pools = [pool(1), pool(8)];
    println!("{:<26} {:>8} {:>8} {:>7}   {:>8} {:>8}", "ms: one thread, eight", "Rust", "C", "", "Rust", "C");
    // A picture: rows of 256 places on a flat side, as `paint` cuts them. Only the field's own work is measured, batch by batch.
    let mut d = Dice(3);
    let batches: Vec<Batch> = (0..SIDE * SIDE / 256).map(|k| {
        let mut b = batch(&st, &mut d, 256, k * 256, 0.0005);
        for i in 0..256 { let (x, y) = ((k * 256 + i) % SIDE, (k * 256 + i) / SIDE); b.p[i] = [x as f32 * 0.0005 - 0.25, y as f32 * 0.0005 - 0.25, 0.3]; b.n[i] = [0., 0., 1.]; b.flat[i] = [b.p[i][0], b.p[i][1]]; b.part[i] = 0; b.uv[i] = [x as f32 / 1024., y as f32 / 1024.] }
        b
    }).collect();
    struct Many<'a>(&'a [Batch]);
    // SAFETY: each batch is given to one thread only.
    unsafe impl Sync for Many<'_> {}
    impl Many<'_> { fn at(&self, i: usize) -> &Batch { &self.0[i] } fn n(&self) -> usize { self.0.len() } }
    let many = Many(&batches);
    let many = &many;
    let sc = SceneC::new(&st);
    let scene = std::ptr::from_ref(&sc.s) as usize;
    let time = |name: String, f: &Field| {
        if !only.is_empty() && !only.split(',').any(|o| name.contains(o)) { return }
        let mut k = Kept::default();
        let cf = field_c(f, &mut k);
        let cfp = std::ptr::from_ref(&cf) as usize;
        let [one, eight] = pools.each_ref().map(|p| p.install(|| {
            let mut best = [f64::MAX; 2];
            for _ in 0..5 {
                // A batch keeps what it worked out: each time new ones, made before the clock runs.
                let new: Vec<Batch> = (0..many.n()).map(|i| many.at(i)).map(|b| {
                    let mut own = Batch::default();
                    (own.px, own.turn) = (b.px, b.turn);
                    (own.p, own.n, own.flat, own.uv, own.part, own.of, own.wood, own.at) = (b.p.clone(), b.n.clone(), b.flat.clone(), b.uv.clone(), b.part.clone(), b.of.clone(), b.wood.clone(), b.at.clone());
                    own
                }).collect();
                let new = &Many(&new);
                let t = Instant::now();
                (0..new.n()).into_par_iter().for_each_init(|| vec![0f32; 256], |out, i| { f.run(new.at(i), &st.s, out); std::hint::black_box(&out); });
                best[0] = best[0].min(t.elapsed().as_secs_f64() * 1e3);
                let t = Instant::now();
                (0..new.n()).into_par_iter().for_each_init(|| (vec![0f32; 256], BatchHeld(BatchC::new())), |(out, c), i| {
                    c.0.of(new.at(i));
                    let h = Host { s: &st.s, b: new.at(i) };
                    // SAFETY: the scene and the field live through this and are only read; the scene is copied to have its own host.
                    unsafe {
                        let mut s = std::ptr::read(scene as *const CScene);
                        s.above = above(&h);
                        field_run(cfp as *const CField, &mut *c.0.0, &s, lm(out));
                    }
                    std::hint::black_box(&out);
                });
                best[1] = best[1].min(t.elapsed().as_secs_f64() * 1e3);
            }
            best
        }));
        say(&name, one, eight);
    };
    for kind in KINDS {
        let p = Pattern { wide: 0.4, share: 0.5, shift: 0.5, ..Pattern::new(kind, 0.03) };
        time(format!("{kind:?}"), &Field::Noise(p.clone()));
        if matches!(kind, Kind::Smooth | Kind::Fbm | Kind::Ridge | Kind::Cells | Kind::Fibres | Kind::Strokes | Kind::Veins) { time(format!("{kind:?} rich"), &Field::Noise(Pattern { octaves: 0, rough: 0.6, warp: 0.4, ..p.clone() })) }
        if kind == Kind::Fbm { time("Fbm combed".into(), &Field::Noise(Pattern { octaves: 0, laid: Lie::Combed, ..p })) }
    }
    for f in [Field::Num(1.), Field::Ao(0.1), Field::Raised { wide: 0.012, by: 0.001 }, Field::Axis(2), Field::Flat(1), Field::Facing([1., 0., 2.]), Field::Toward([0.; 3], [1., 0., 1.]), Field::Ball { at: [0.; 3], r: [1.; 3] }, Field::Room([0.; 3], [1.; 3]), Field::Line { points: line(), is: LineIs::Side }, Field::Stitch { points: line(), long: 0.02, gap: 0.007, wide: 0.04, off: 0. }, Field::Near { points: vec![[0.; 3], [0.1, 0.1, 0.3], [0., 0.2, 0.3]], r: 0.2 }, stamps().swap_remove(0), stamps().swap_remove(2), Field::Part, Field::Tall, Field::mark("edge")] {
        let name = format!("{f:?}");
        time(name.split([' ', '(']).next().unwrap().to_string(), &f);
    }
    let x = || Field::Axis(0);
    for (n, f) in [("Op add", x() + Field::Axis(1)), ("Op mul", x() * Field::Axis(1)), ("Op max", x().max(Field::Axis(1))), ("Step", x().step(0.1, 0.4)), ("Curve", x().curve(&[[0., 0.], [0.1, 1.], [0.2, 0.3], [0.4, 0.]])), ("Wave", Field::Wave { of: Box::new(x()), period: 0.1 }), ("Pow", x().pow(1.7))] { time(n.into(), &f) }
    const LARGE: usize = 2048;
    for (name, of, px) in [
        ("color", Of::Color, (0..LARGE * LARGE).map(|i| { let p = [(i % LARGE) as f32 * 0.01, (i / LARGE) as f32 * 0.01, 0.]; let v = noise::smooth(p, 1, [0; 3]) * 90. + 128.; let c = noise::cells(p, 3, [0; 3]).0 * 100.; [v, v * 0.5 + c, c] }).collect::<Vec<V3>>()),
        ("data", Of::Data, (0..LARGE * LARGE).map(|i| { let p = [(i % LARGE) as f32 * 0.02, (i / LARGE) as f32 * 0.02, 0.]; [noise::smooth(p, 1, [0; 3]) * 90. + 128., noise::smooth(p, 2, [0; 3]) * 90. + 128., 0.] }).collect()),
        ("normal", Of::Normal, (0..LARGE * LARGE).map(|i| { let p = [(i % LARGE) as f32 * 0.02, (i / LARGE) as f32 * 0.02, 0.]; unit([noise::smooth(p, 1, [0; 3]), noise::smooth(p, 2, [0; 3]), 1.]).map(|x| x * 127.5 + 127.5) }).collect()),
    ] {
        let name = format!("dds {name} 2048");
        if !only.is_empty() && !only.split(',').any(|o| name.contains(o)) { continue }
        let [one, eight] = [0, 1].map(|k| { let mut px2 = None; race(|| { let p = px2.take().unwrap_or_else(|| px.clone()); pools[k].install(|| std::hint::black_box(bc::dds(p, LARGE, of))); }, || { std::hint::black_box(dds_c(&px, LARGE, of, [1, 8][k])); }) });
        say(&name, one, eight);
    }
}
/// A whole picture of each kind of pattern, row by row, once as it usually is and once with all it can have.
#[test]
fn whole_pictures_are_the_same() {
    const SIDE: usize = 1024;
    for tile in [None, Some(SIDE as f32 * 0.0005)] {
        let st = stage(tile, SIDE);
        KINDS.par_iter().for_each(|kind| {
            let (mut sc, mut c) = (SceneC::new(&st), BatchC::new());
            let usual = Pattern { wide: 0.4, shift: 0.5, ..Pattern::new(*kind, 0.03) };
            let fields = [Field::Noise(usual.clone()), Field::Noise(Pattern { octaves: 0, rough: 0.65, warp: 0.4, boards: 0.1, stretch: [3., 1., 1.], ..usual })];
            let mut b = batch(&st, &mut Dice(1), 256, 0, 0.0005);
            for k in 0..SIDE * SIDE / 256 {
                let mut new = Batch::default();
                (new.px, new.n, new.of, new.wood) = (b.px, b.n, b.of, b.wood);
                for i in 0..256 {
                    let (x, y) = ((k * 256 + i) % SIDE, (k * 256 + i) / SIDE);
                    let p = [x as f32 * 0.0005 - 0.25, y as f32 * 0.0005 - 0.25, 0.3];
                    new.p.push(p);
                    new.flat.push([p[0], p[1]]);
                    new.part.push((x / 400) as u32);
                    new.uv.push([x as f32 / 1024., y as f32 / 1024.]);
                    new.at.push((k * 256 + i) as u32);
                }
                b = new;
                c.of(&b);
                let h = Host { s: &st.s, b: &b };
                sc.s.above = above(&h);
                for f in &fields {
                    let (mut rust, mut is) = ([0f32; 256], [7f32; 256]);
                    f.run(&b, &st.s, &mut rust);
                    run_c(&field_c(f, &mut Kept::default()), &mut c, &sc.s, &mut is);
                    same(&|| format!("piece {k} of a picture, tile {tile:?}: {f:?}"), &rust, &is);
                }
            }
        });
    }
    told("whole pictures");
}

struct BatchHeld(BatchC);
// SAFETY: made and used by one thread at a time.
unsafe impl Send for BatchHeld {}

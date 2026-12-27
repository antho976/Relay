//! Ornament in C (`c/orn`) beside `relay_art::ornament`: every bit of what each step gives, on the panels of the repository's own
//! recipes and on made up ones. `speed` measures (`c/against.sh orn speed --ignored --nocapture`).
#![allow(clippy::too_many_arguments)]

#[path = "c_mesh/both.rs"]
mod both;

use both::c::{CMesh, List, Mem};
use both::{b, Rng};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::ornament::ink::{Dice, Drawn, Stroke, P};
use relay_art::ornament::{self, motif, open, panel, rank, vine, Design, Panel};
use relay_mesh::Mesh;
use std::ffi::{c_char, c_void, CStr, CString};
use std::sync::atomic::{AtomicUsize, Ordering};

// ------------------------------------------------------------------ the C's own words
#[repr(C)] #[derive(Clone, Copy)] struct P2(P);
#[repr(C)] #[derive(Clone, Copy)] struct Dab { p: P, r: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CStroke { at: List<Dab>, over: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CDrawn { lo: P, cell: f32, n: [usize; 2], off: List<f32>, crest: List<f32>, ground: List<f32>, reach: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPanel { lo: P, hi: P, cell: f32, n: [usize; 2], deep: List<f32>, ring: bool, even: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CLine { at: List<P>, shut: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CGrow { half: f32, gap: f32, most: f32, rim: f32, leaves: bool, kept: bool, free: P, round: f32, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CDesign { fill: *const c_char, centre: *const c_char, family: *const c_char, border: List<*const c_char>, line: f64, size: f64, wide: f64, gap: f64, round: f64, high: f64, seed: u32, field: *const c_char, spine: *const c_char, field_w: f64, field_h: f64, spine_wide: f64, every: bool }
#[repr(C)] struct CDice(u64);
#[repr(C)] struct Wrong([c_char; 200]);
type Thin = extern "C" fn(*mut c_void, *mut Mem, *const CMesh, usize, *mut CMesh, *mut Wrong) -> bool;
type Out = *mut List<CStroke>;
extern "C" {
    fn dice_new(seed: u32) -> CDice;
    fn dice_roll(d: *mut CDice) -> f32;
    fn ink_new(m: *mut Mem, lo: P2, hi: P2, cell: f32, reach: f32) -> CDrawn;
    fn ink_draw(d: *mut CDrawn, s: *const List<CStroke>, full: f32, gap: f32, threads: u32);
    fn ink_off(d: *const CDrawn, p: P2) -> f32;
    fn ink_crest(d: *const CDrawn, p: P2) -> f32;
    fn ink_ground(d: *const CDrawn, p: P2) -> f32;
    fn panel_sewn(m: *mut Mem, t: List<[P; 3]>, ring: bool, seams: List<[P; 2]>, out: *mut CPanel) -> bool;
    fn panel_outline(m: *mut Mem, l: List<List<P>>, out: *mut CPanel) -> bool;
    fn panel_rect(m: *mut Mem, w: f32, h: f32) -> CPanel;
    fn panel_round(m: *mut Mem, w: f32, h: f32) -> CPanel;
    fn panel_deep(p: *const CPanel, at: P2) -> f32;
    fn panel_heart(p: *const CPanel, deep: *mut f32) -> P2;
    fn panel_along(m: *mut Mem, p: *const CPanel, d: f32) -> List<CLine>;
    fn motif_band(m: *mut Mem, kind: *const c_char, l: List<P>, shut: bool, wide: f32, half: f32, seed: u32, out: Out);
    fn motif_round(m: *mut Mem, kind: *const c_char, c: P2, r: f32, half: f32, out: Out);
    fn motif_over(m: *mut Mem, kind: *const c_char, p: *const CPanel, size: f32, half: f32, from: P2, out: Out);
    fn vine_grow(m: *mut Mem, p: *const CPanel, g: *const CGrow, out: Out);
    fn vine_fill(m: *mut Mem, d: *mut CDrawn, p: *const CPanel, g: *const CGrow, out: Out, threads: u32);
    fn orn_draw(m: *mut Mem, d: *const CDesign, p: *const CPanel, cell: f32, lines: Out, whole: *mut bool, threads: u32) -> CDrawn;
    fn rank_of(m: *mut Mem, d: *const CDesign, p: *const CPanel, share: f32, room: f32, is: u32, out: *mut CDesign) -> bool;
    fn rank_which(all: List<(u32, f32)>, out: *mut u32);
    fn rank_field(m: *mut Mem, kind: *const c_char, at: P2, w: f32, h: f32) -> List<P>;
    fn rank_blade(m: *mut Mem, p: *const CPanel, gap: f32, share: f32, out: *mut List<P>, tip: *mut P2, wide: *mut f32) -> bool;
    fn openwork_made(m: *mut Mem, d: *const CDesign, p: *const CPanel, t: f32, tris: usize, thin: Thin, of: *mut c_void, threads: u32, out: *mut CMesh, w: *mut Wrong) -> bool;
}
fn none<T>() -> List<T> { List { p: std::ptr::null_mut(), n: 0, cap: 0 } }

/// How many numbers were held against each other.
static HELD: AtomicUsize = AtomicUsize::new(0);
fn bits(what: &str, x: &[f32], y: &[f32]) {
    assert_eq!(x.len(), y.len(), "{what}: how many");
    if let Some(i) = (0..x.len()).find(|i| b(x[*i]) != b(y[*i])) { panic!("{what}: number {i} of {}: {} and {}", x.len(), x[i], y[i]) }
    HELD.fetch_add(x.len(), Ordering::Relaxed);
}
fn points(what: &str, x: &[P], y: &[P]) { bits(what, x.as_flattened(), y.as_flattened()) }
fn strokes(what: &str, x: &[Stroke], y: &List<CStroke>) {
    assert_eq!(x.len(), y.n, "{what}: how many lines");
    for (i, (s, c)) in x.iter().zip(y.get()).enumerate() {
        assert_eq!((s.over, s.at.len()), (c.over, c.at.n), "{what}: line {i} of {}", x.len());
        for (k, (p, d)) in s.at.iter().zip(c.at.get()).enumerate() { assert!([b(p.0[0]), b(p.0[1]), b(p.1)] == [b(d.p[0]), b(d.p[1]), b(d.r)], "{what}: line {i} of {}, point {k} of {}: {p:?} and {:?} {}", x.len(), s.at.len(), d.p, d.r); }
        HELD.fetch_add(s.at.len() * 3, Ordering::Relaxed);
    }
}
fn drawn(what: &str, x: &Drawn, y: &CDrawn) {
    assert_eq!((x.lo.map(b), b(x.cell), x.n, b(x.reach)), (y.lo.map(b), b(y.cell), y.n, b(y.reach)), "{what}");
    for (k, l, r) in [("off", &x.off, &y.off), ("crest", &x.crest, &y.crest), ("ground", &x.ground, &y.ground)] { bits(&format!("{what}, {k}"), l, r.get()) }
}
fn same_panel(what: &str, x: &Panel, y: &CPanel) {
    assert_eq!((x.lo.map(b), x.hi.map(b), b(x.cell), x.n, x.ring, x.even), (y.lo.map(b), y.hi.map(b), b(y.cell), y.n, y.ring, y.even), "{what}");
    bits(&format!("{what}, deep"), &x.deep, y.deep.get());
}

/// A design as the C is handed it, with the words it points to.
struct Given { d: CDesign, _words: Vec<CString>, _border: Vec<*const c_char> }
fn give(d: &Design) -> Given {
    let mut words = Vec::new();
    let mut w = |s: Option<&str>| s.map_or(std::ptr::null(), |s| { let c = CString::new(s).unwrap(); let p = c.as_ptr(); words.push(c); p });
    let border: Vec<*const c_char> = d.border.iter().map(|b| w(Some(b))).collect();
    let (field, spine) = (d.field.clone(), d.spine.clone());
    let c = CDesign {
        fill: w(d.fill.as_deref()), centre: w(d.centre.as_deref()), family: w(d.family.as_deref()), border: List::of(&border), line: d.line, size: d.size, wide: d.wide, gap: d.gap, round: d.round, high: d.high, seed: d.seed,
        field: w(field.as_ref().map(|f| f.0.as_str())), spine: w(spine.as_ref().map(|f| f.0.as_str())), field_w: field.as_ref().map_or(0., |f| f.1), field_h: field.as_ref().map_or(0., |f| f.2), spine_wide: spine.as_ref().map_or(0., |s| s.1), every: d.every,
    };
    Given { d: c, _words: words, _border: border }
}
fn design(c: &CDesign) -> Design {
    let w = |p: *const c_char| (!p.is_null()).then(|| unsafe { CStr::from_ptr(p) }.to_str().unwrap().to_string());
    Design { fill: w(c.fill), centre: w(c.centre), family: w(c.family), border: c.border.get().iter().map(|p| w(*p).unwrap()).collect(), line: c.line, size: c.size, wide: c.wide, gap: c.gap, round: c.round, high: c.high, seed: c.seed, field: w(c.field).map(|k| (k, c.field_w, c.field_h)), spine: w(c.spine).map(|k| (k, c.spine_wide)), every: c.every }
}

// ------------------------------------------------------------------ one after the other
/// All a panel can be asked.
fn asked(what: &str, x: &Panel, y: &CPanel, r: &mut Rng) {
    let mut mem = Mem::new();
    let mut deep = 0.;
    let (h, d) = x.heart();
    let c = unsafe { panel_heart(y, &mut deep) };
    bits(&format!("{what}, heart"), &[h[0], h[1], d], &[c.0[0], c.0[1], deep]);
    let p: Vec<P> = (0..300).map(|_| [0, 1].map(|k| x.lo[k] + (x.hi[k] - x.lo[k]) * (r.f() * 1.1 - 0.05))).collect();
    bits(&format!("{what}, deep at"), &p.iter().map(|p| x.deep(*p)).collect::<Vec<_>>(), &p.iter().map(|p| unsafe { panel_deep(y, P2(*p)) }).collect::<Vec<_>>());
    for k in [0.02, 0.2, 0.45, 0.8, 1.2] {
        let (l, m) = (x.along(d * k), unsafe { panel_along(&mut *mem, y, d * k) });
        assert_eq!(l.iter().map(|l| (l.0.len(), l.1)).collect::<Vec<_>>(), m.get().iter().map(|l| (l.at.n, l.shut)).collect::<Vec<_>>(), "{what}, lines {k} in");
        for (a, b) in l.iter().zip(m.get()) { points(&format!("{what}, along {k}"), &a.0, b.at.get()) }
    }
    for gap in [0.0004, 0.002] { for share in [0.36, 0.8] {
        let (mut l, mut tip, mut wide) = (none(), P2([0.; 2]), 0.);
        let got = unsafe { rank_blade(&mut *mem, y, gap, share, &mut l, &mut tip, &mut wide) };
        let was = rank::blade(x, gap, share);
        assert_eq!(was.is_some(), got, "{what}, a blade");
        if let Some((a, t, w)) = was { points(&format!("{what}, a blade's field"), &a, l.get()); bits(what, &[t[0], t[1], w], &[tip.0[0], tip.0[1], wide]) }
    } }
}
fn sewn(what: &str, tris: &[[P; 3]], ring: bool, seams: &[[P; 2]], mem: &mut Mem) -> Option<(Panel, CPanel)> {
    let mut c = std::mem::MaybeUninit::<CPanel>::uninit();
    let ok = unsafe { panel_sewn(mem, List::of(tris), ring, List::of(seams), c.as_mut_ptr()) };
    let p = Panel::sewn(tris, ring, seams);
    assert_eq!(p.is_some(), ok, "{what}");
    let (p, c) = (p?, unsafe { c.assume_init() });
    same_panel(what, &p, &c);
    Some((p, c))
}
fn outline(what: &str, loops: &[Vec<P>], mem: &mut Mem) -> Option<(Panel, CPanel)> {
    let mut c = std::mem::MaybeUninit::<CPanel>::uninit();
    let l: Vec<List<P>> = loops.iter().map(|l| List::of(l)).collect();
    let ok = unsafe { panel_outline(mem, List::of(&l), c.as_mut_ptr()) };
    let p = Panel::outline(loops);
    assert_eq!(p.is_some(), ok, "{what}");
    let (p, c) = (p?, unsafe { c.assume_init() });
    same_panel(what, &p, &c);
    Some((p, c))
}
/// A design drawn on a panel, with its strokes.
fn both_draw(what: &str, d: &Design, x: &Panel, y: &CPanel, cell: f32, threads: u32) {
    let (mut mem, g) = (Mem::new(), give(d));
    let (mut l, mut whole) = (none(), false);
    let c = unsafe { orn_draw(&mut *mem, &g.d, y, cell, &mut l, &mut whole, threads) };
    let (r, s) = ornament::lines(d, x, cell);
    let what = format!("{what}, {d:?} at {cell}");
    drawn(&what, &r, &c);
    assert_eq!(s.is_some(), whole, "{what}");
    if let Some(s) = &s { strokes(&what, s, &l) }
    let mut rng = Rng(d.seed);
    for _ in 0..200 {
        let p = [0, 1].map(|k| x.lo[k] + (x.hi[k] - x.lo[k]) * (rng.f() * 1.2 - 0.1));
        bits(&what, &[r.off(p), r.crest(p), r.ground(p)], &unsafe { [ink_off(&c, P2(p)), ink_crest(&c, P2(p)), ink_ground(&c, P2(p))] });
    }
}

/// What makes fewer triangles is not this part's: the Rust's answer is handed in.
extern "C" fn thin(of: *mut c_void, mem: *mut Mem, m: *const CMesh, n: usize, out: *mut CMesh, w: *mut Wrong) -> bool {
    unsafe {
        *of.cast::<usize>() += 1;
        match relay_art::solid::fewer(&both::take(&*m), n, 0.) {
            Ok(m) => { *out = both::c::mesh_copy(mem, &both::give(&m.weld(1e-7)).m); true }
            Err(e) => { for (a, b) in (*w).0.iter_mut().zip(CString::new(e).unwrap().as_bytes_with_nul()) { *a = *b as c_char } false }
        }
    }
}
/// Openwork; how many faces, and whether triangles were made fewer.
fn both_open(what: &str, d: &Design, x: &Panel, y: &CPanel, t: f32, tris: usize, threads: u32) -> (usize, usize) {
    let (mut mem, g) = (Mem::new(), give(d));
    let mut c = std::mem::MaybeUninit::<CMesh>::uninit();
    let (mut w, mut thinned) = (Wrong([0; 200]), 0usize);
    let ok = unsafe { openwork_made(&mut *mem, &g.d, y, t, tris, thin, (&raw mut thinned).cast(), threads, c.as_mut_ptr(), &mut w) };
    let what = format!("{what}, {t} thick, {tris}: {d:?}");
    match open::made(d, x, t, tris, |m, n| Ok(relay_art::solid::fewer(m, n, 0.)?.weld(1e-7))) {
        Ok(m) => {
            assert!(ok, "{what}: {:?}", unsafe { CStr::from_ptr(w.0.as_ptr()) });
            let k = both::take(unsafe { &*c.as_ptr() });
            // Where the weld takes a face the Rust's strip is longer than its corners, and from there on another's (c/PLAN.md).
            let strip = |m: &Mesh| m.v3s(ornament::STRIP).map_or(0, <[_]>::len);
            if strip(&m) != 0 && strip(&m) != m.corner_verts.len() {
                assert_eq!(strip(&k), k.corner_verts.len(), "{what}");
                let bare = |m: &Mesh| { let mut m = m.clone(); m.layers.clear(); m };
                both::same(&what, &bare(&m), &bare(&k));
                LONGER.fetch_add(1, Ordering::Relaxed);
            } else { both::same(&what, &m, &k) }
            HELD.fetch_add(m.vertices() * 3 + m.corner_verts.len() * 4, Ordering::Relaxed);
            (m.faces(), thinned)
        }
        Err(e) => { assert!(!ok, "{what}: {e}"); assert_eq!(e, unsafe { CStr::from_ptr(w.0.as_ptr()) }.to_str().unwrap(), "{what}"); (0, thinned) }
    }
}
static LONGER: AtomicUsize = AtomicUsize::new(0);

/// A design by chance.
fn some_design(r: &mut Rng) -> Design {
    let one = |r: &mut Rng, l: &[&str]| l[r.next() as usize % l.len()].to_string();
    let n = r.next() as usize % 4;
    let mut d = Design {
        fill: (!r.next().is_multiple_of(5)).then(|| one(r, &motif::FILLS)), border: (0..n).map(|_| if r.next().is_multiple_of(2) { "line".into() } else { one(r, &motif::BANDS) }).collect(), centre: r.next().is_multiple_of(2).then(|| one(r, &motif::ROUNDS)),
        line: 0.0008 + f64::from(r.f()) * 0.0014, size: 0.02 + f64::from(r.f()) * 0.05, wide: 0.006 + f64::from(r.f()) * 0.01, gap: f64::from(r.f()) * 0.006, seed: r.next(), ..Default::default()
    };
    if r.next().is_multiple_of(4) { d.round = f64::from(r.f()) * 0.05 }
    if r.next().is_multiple_of(4) { d.high = f64::from(r.f()) * 1.2 }
    if r.next().is_multiple_of(4) { d.field = Some((one(r, &["drop", "ogee", "lozenge", "four", "round", "blade"]), 0.02 + f64::from(r.f()) * 0.04, 0.02 + f64::from(r.f()) * 0.05)) }
    if r.next().is_multiple_of(4) { d.spine = Some((one(r, &motif::BANDS), 0.006 + f64::from(r.f()) * 0.02)) }
    if r.next().is_multiple_of(3) { d.family = Some(one(r, &rank::names())) }
    d.every = r.next().is_multiple_of(6);
    d
}
/// Loops by chance: a star of so many points, holes in it.
fn some_loops(r: &mut Rng) -> Vec<Vec<P>> {
    let (w, h) = (0.02 + r.f() * 0.25, 0.02 + r.f() * 0.25);
    let turn = |n: u32, w: f32, h: f32, rough: f32, r: &mut Rng, c: P| (0..n).map(|i| { let a = i as f32 / n as f32 * std::f32::consts::TAU; let k = 1. - rough * r.f(); [c[0] + a.cos() * w * k, c[1] + a.sin() * h * k] }).collect::<Vec<P>>();
    let n = 3 + r.next() % 40;
    let mut l = vec![turn(n, w, h, 0.5, r, [0.; 2])];
    for _ in 0..r.next() % 3 { let c = [(r.f() - 0.5) * w * 0.6, (r.f() - 0.5) * h * 0.6]; let n = 3 + r.next() % 9; l.push(turn(n, w * 0.15, h * 0.15, 0.1, r, c)) }
    l
}

// ------------------------------------------------------------------ the tests
#[test]
fn chance_and_ink() {
    for seed in [0, 1, 7, u32::MAX, 99] {
        let (mut d, mut c) = (Dice::new(seed), unsafe { dice_new(seed) });
        for _ in 0..2000 { bits("dice", &[d.roll()], &[unsafe { dice_roll(&mut c) }]) }
    }
    let mut r = Rng(3);
    for i in 0..200 {
        let lines: Vec<Stroke> = (0..r.next() % 30).map(|_| Stroke { at: (0..1 + r.next() % 6).map(|_| ([r.f() * 0.3 - 0.05, r.f() * 0.2 - 0.05], r.f() * 0.006)).collect(), over: r.next().is_multiple_of(3) }).collect();
        let (lo, hi, cell, reach) = ([0., 0.01], [0.2, 0.02 + r.f() * 0.1], 0.0005 + r.f() * 0.002, 0.001 + r.f() * 0.02);
        let mut mem = Mem::new();
        let (mut x, mut y) = (Drawn::new(lo, hi, cell, reach), unsafe { ink_new(&mut *mem, P2(lo), P2(hi), cell, reach) });
        let at: Vec<Vec<Dab>> = lines.iter().map(|s| s.at.iter().map(|(p, r)| Dab { p: *p, r: *r }).collect()).collect();
        let given: Vec<CStroke> = lines.iter().zip(&at).map(|(s, a)| CStroke { at: List::of(a), over: s.over }).collect();
        for gap in [0., 0.002] {
            x.draw(&lines, 0.002, gap);
            unsafe { ink_draw(&mut y, &List::of(&given), 0.002, gap, [1, 6][i % 2]) };
            drawn(&format!("lines {i}"), &x, &y);
        }
    }
}

#[test]
fn panels_made_up() {
    let mut r = Rng(11);
    let mut mem = Mem::new();
    for (w, h) in [(0.4, 0.2), (0.05, 0.4), (0.014, 0.2), (2., 1.), (0.0002, 0.0002)] {
        let (a, c) = (Panel::rect(w, h), unsafe { panel_rect(&mut *mem, w, h) });
        same_panel("a rectangle", &a, &c);
        asked("a rectangle", &a, &c, &mut r);
        let (a, c) = (Panel::round(w, h), unsafe { panel_round(&mut *mem, w, h) });
        same_panel("a round one", &a, &c);
        asked("a round one", &a, &c, &mut r);
    }
    let mut had = 0;
    for i in 0..150 {
        let mut mem = Mem::new();
        // Outlines, and blades both ways up.
        let l = some_loops(&mut r);
        if let Some((p, c)) = outline(&format!("outline {i}"), &l, &mut mem) { asked(&format!("outline {i}"), &p, &c, &mut r); had += 1 }
        let up = [1f32, -1.][i % 2];
        let (a, b, h) = (0.01 + r.f() * 0.02, 0.004 + r.f() * 0.01, 0.3 + r.f() * 0.6);
        let l: Vec<P> = [[a, 0.], [b, h * 0.9], [0., h], [-b, h * 0.9], [-a, 0.]].map(|p| [p[0], p[1] * up]).to_vec();
        if let Some((p, c)) = outline(&format!("blade {i}"), &[l], &mut mem) { asked(&format!("blade {i}"), &p, &c, &mut r) }
        // A grid of squares, some left out, bent, sewn at one side, or going all the way round.
        let (nx, ny) = (2 + r.next() as usize % 12, 1 + r.next() as usize % 8);
        let s = 0.004 + r.f() * 0.03;
        let bend: Vec<P> = (0..(nx + 1) * (ny + 1)).map(|k| { let (x, y) = (k % (nx + 1), k / (nx + 1)); let e = if x == 0 || x == nx { 0. } else { 0.3 }; [(x as f32 + r.f() * e) * s, (y as f32 + r.f() * 0.3) * s] }).collect();
        let mut t = Vec::new();
        for k in 0..nx * ny {
            if i % 3 == 0 && r.next().is_multiple_of(6) { continue }
            let (x, y) = (k % nx, k / nx);
            let c = [y * (nx + 1) + x, y * (nx + 1) + x + 1, (y + 1) * (nx + 1) + x + 1, (y + 1) * (nx + 1) + x].map(|k| bend[k]);
            t.push([c[0], c[1], c[2]]); t.push([c[0], c[2], c[3]]);
        }
        let ring = i % 4 == 1;
        // One side alone: which of two seams as near as each other is found first is left to a hash in the Rust.
        let seams: Vec<[P; 2]> = if i % 5 == 0 { (0..nx).map(|x| [bend[x], bend[x + 1]]).collect() } else { vec![] };
        if let Some((p, c)) = sewn(&format!("squares {i}"), &t, ring, &seams, &mut mem) { asked(&format!("squares {i}"), &p, &c, &mut r); had += 1 }
    }
    println!("{had} panels");
    assert!(had > 200);
}

#[test]
fn bands_and_medallions_and_patterns() {
    let mut r = Rng(5);
    let w = |s: &str| CString::new(s).unwrap();
    for i in 0..60 {
        let l: Vec<P> = (0..2 + r.next() % 30).map(|k| [k as f32 * 0.01 + r.f() * 0.004, r.f() * 0.02]).collect();
        let (shut, wide, half, seed) = (i % 3 == 0, 0.004 + r.f() * 0.012, 0.0003 + r.f() * 0.0008, r.next());
        for k in motif::BANDS.iter().chain(&["none"]) {
            let (mut mem, mut o) = (Mem::new(), none());
            unsafe { motif_band(&mut *mem, w(k).as_ptr(), List::of(&l), shut, wide, half, seed, &mut o) };
            strokes(&format!("band {k} {i}"), &motif::band(k, &l, shut, wide, half, seed), &o);
        }
        for k in motif::ROUNDS {
            let (mut mem, mut o, c) = (Mem::new(), none(), [r.f(), r.f()]);
            unsafe { motif_round(&mut *mem, w(k).as_ptr(), P2(c), wide * 5., half, &mut o) };
            strokes(&format!("round {k} {i}"), &motif::round(k, c, wide * 5., half), &o);
        }
        let mut mem = Mem::new();
        let (a, h) = (0.03 + r.f() * 0.2, 0.03 + r.f() * 0.2);
        let (mut p, mut c) = (Panel::rect(a, h), unsafe { panel_rect(&mut *mem, a, h) });
        (p.ring, c.ring) = (i % 2 == 0, i % 2 == 0);
        for k in motif::FILLS {
            let (mut mem, mut o) = (Mem::new(), none());
            unsafe { motif_over(&mut *mem, w(k).as_ptr(), &c, wide * 3., half, P2([0.01, 0.02]), &mut o) };
            strokes(&format!("over {k} {i}"), &motif::over(k, &p, wide * 3., half, [0.01, 0.02]), &o);
        }
        for k in ["drop", "ogee", "lozenge", "four", "round"] { let l = unsafe { rank_field(&mut *mem, w(k).as_ptr(), P2([a, h]), a, h) }; points(k, &rank::field(k, [a, h], a, h), l.get()) }
        let all: Vec<(u32, f32)> = (0..r.next() % 7).map(|_| (r.next() % 5, (r.next() % 9) as f32)).collect();
        let mut is = vec![9u32; all.len()];
        unsafe { rank_which(List::of(&all), is.as_mut_ptr()) };
        assert_eq!(rank::which(&all).iter().map(|i| *i as u32).collect::<Vec<_>>(), is);
    }
}

#[test]
fn filigree() {
    let mut r = Rng(8);
    for i in 0..60 {
        let mut mem = Mem::new();
        let Some((mut p, mut c)) = outline(&format!("{i}"), &some_loops(&mut r), &mut mem) else { continue };
        (p.ring, c.ring) = (i % 5 == 0, i % 5 == 0);
        let half = 0.0004 + r.f() * 0.0008;
        let g = vine::Grow { half, gap: half * 1.3, most: half * (5. + r.f() * 40.), rim: r.f() * 0.004, leaves: i % 2 == 0, free: (i % 3 == 0).then_some((p.heart().0, 0.01)), seed: r.next() };
        let k = CGrow { half, gap: g.gap, most: g.most, rim: g.rim, leaves: g.leaves, kept: g.free.is_some(), free: g.free.map_or([0.; 2], |f| f.0), round: g.free.map_or(0., |f| f.1), seed: g.seed };
        let (mut o, x) = (none(), vine::vines(&p, &g));
        unsafe { vine_grow(&mut *mem, &c, &k, &mut o) };
        strokes(&format!("filigree {i}"), &x, &o);
        let (lo, hi, cell) = (p.lo, p.hi, half * 0.7);
        let (mut a, mut e) = (Drawn::new(lo, hi, cell, half * 8.), unsafe { ink_new(&mut *mem, P2(lo), P2(hi), cell, half * 8.) });
        a.draw(&x, half, g.gap);
        unsafe { ink_draw(&mut e, &o, half, g.gap, 6) };
        let (mut o, x) = (none(), vine::filled(&mut a, &p, &g));
        unsafe { vine_fill(&mut *mem, &mut e, &c, &k, &mut o, 6) };
        strokes(&format!("leaves {i}"), &x, &o);
        drawn(&format!("filled {i}"), &a, &e);
    }
}

/// A panel with designs by chance on it: as it is, by its rank, as openwork.
fn worked(what: &str, p: &Panel, c: &CPanel, r: &mut Rng, many: usize) -> usize {
    let mut n = 0;
    for i in 0..many {
        let d = some_design(r);
        both_draw(what, &d, p, c, d.line as f32 * (0.3 + r.f() * 0.6), [1, 6][i % 2]);
        let (share, room) = (r.f() * r.f() * 1.4, r.f() * 1.2);
        for is in [rank::Is::Main, rank::Is::Edge, rank::Is::Lame] {
            let mut mem = Mem::new();
            let g = give(&d);
            let mut o = std::mem::MaybeUninit::<CDesign>::uninit();
            let ok = unsafe { rank_of(&mut *mem, &g.d, c, share, room, is as u32, o.as_mut_ptr()) };
            let x = rank::of(&d, p, share, room, is);
            // A design with nothing on it is told as none, whatever else it says.
            assert_eq!(x, ok.then(|| design(unsafe { &*o.as_ptr() })), "{what}: {d:?} {share} {room} {is:?}");
            if let (Some(x), rank::Is::Main) = (x, is) { both_draw(&format!("{what}, ranked"), &x, p, c, d.line as f32 / 4., 6) }
        }
        n += 1;
    }
    n
}

#[test]
fn designs_by_chance() {
    let n: usize = (0..120u32).into_par_iter().map(|i| {
        let mut r = Rng(1000 + i * 77);
        let mut mem = Mem::new();
        let Some((mut p, mut c)) = outline("a panel", &some_loops(&mut r), &mut mem) else { return 0 };
        if i % 6 == 0 { (p.ring, c.ring) = (true, true) }
        worked(&format!("panel {i}"), &p, &c, &mut r, 3)
    }).sum();
    println!("{n} designs, {} numbers", HELD.load(Ordering::Relaxed));
}

#[test]
fn openwork() {
    let got: Vec<(usize, usize)> = (0..160u32).into_par_iter().map(|i| {
        let mut r = Rng(5000 + i * 13);
        let mut mem = Mem::new();
        let Some((p, c)) = outline("a panel", &some_loops(&mut r), &mut mem) else { return (0, 0) };
        let mut d = some_design(&mut r);
        if i % 20 == 0 { d.line = 0.0001 }
        both_open(&format!("openwork {i}"), &d, &p, &c, 0.001 + r.f() * 0.004, 200 + (r.next() % 60_000) as usize, 6)
    }).collect();
    let (made, thinned) = (got.iter().filter(|x| x.0 > 0).count(), got.iter().filter(|x| x.1 > 0).count());
    println!("{made} made, {thinned} of them of fewer triangles, {} whose strip the Rust has longer than its corners", LONGER.load(Ordering::Relaxed));
    assert!(made > 100 && thinned > 10);
}

/// The flat pieces of what the recipes make, as the textures find them, each with designs on it.
#[test]
fn the_recipes_panels() {
    let e = Engine::default();
    let (mut n, mut many) = (0, 0);
    let only = std::env::var("RECIPE").ok();
    for file in ["home.star", "modelling.star", "robots.star", "saint.star"].into_iter().filter(|f| only.as_deref().is_none_or(|o| o == *f)) {
        let text = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
        let mut r = (*e.recipe(file, &text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
        for a in &mut r.assets { a.texture = None }
        for f in &mut r.figures { f.texture = None }
        let mut meshes: Vec<(String, Mesh)> = e.make(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")).iter().map(|o| (o.name.clone(), o.built.finished.mesh.clone())).collect();
        meshes.extend(e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")).iter().map(|f| (f.figure.name.clone(), f.figure.mesh.clone())));
        for (name, m) in meshes {
            let layout = relay_art::tex::uv::Layout { uv: vec![[0.; 2]; m.corner_verts.len()], flat: vec![[0.; 2]; m.corner_verts.len()], piece: vec![0; m.faces()], said: Default::default() };
            let sheets = relay_art::tex::orn::Sheets::new(&relay_art::tex::bake::Model { mesh: &m, layout: &layout, tangent: &[], out: Vec::new(), normal: None, part: None, leaf: None, mat: None });
            let mut of: std::collections::BTreeMap<u32, Vec<[P; 3]>> = Default::default();
            for f in 0..m.faces() { if sheets.id[f] != u32::MAX { of.entry(sheets.id[f]).or_default().push([0, 1, 2].map(|k| sheets.at[f * 3 + k])) } }
            let mut all: Vec<_> = of.into_iter().filter(|(_, t)| { let area: f32 = t.iter().map(|[a, b, c]| ((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])).abs() / 2.).sum(); area > 0.0008 }).collect();
            all.sort_by_key(|x| std::cmp::Reverse(x.1.len()));
            all.truncate(24);
            many += all.len();
            n += all.into_par_iter().map(|(id, t)| {
                let what = format!("{file}, {name}, panel {id}");
                let (mut rng, mut mem) = (Rng(id * 31 + 7), Mem::new());
                let seams = sheets.seams.get(&id).map_or(&[][..], |s| s);
                let Some((p, c)) = sewn(&what, &t, sheets.ring.contains(&id), seams, &mut mem) else { return 0 };
                asked(&what, &p, &c, &mut rng);
                worked(&what, &p, &c, &mut rng, 1)
            }).sum::<usize>();
        }
    }
    println!("{many} panels, {n} designs, {} numbers in all", HELD.load(Ordering::Relaxed));
    assert!(n > 100);
}

#[test]
#[ignore = "a measurement"]
fn speed() {
    let mut mem = Mem::new();
    let (p, c) = (Panel::rect(0.24, 0.32), unsafe { panel_rect(&mut *mem, 0.24, 0.32) });
    let base = Design { border: vec!["line".into(), "vine".into(), "line".into()], centre: Some("sun".into()), ..Default::default() };
    for threads in [1usize, 8] {
        let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap();
        for (name, d) in [("filigree", base.clone()), ("damask", Design { fill: Some("damask".into()), ..base.clone() }), ("knot", Design { fill: Some("knot".into()), ..base.clone() })] {
            let g = give(&d);
            let best = |f: &mut dyn FnMut()| (0..9).map(|_| { let t = std::time::Instant::now(); f(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
            let r = best(&mut || { pool.install(|| std::hint::black_box(ornament::draw(&d, &p, 0.0004))); });
            let k = best(&mut || { let mut mem = Mem::new(); std::hint::black_box(unsafe { orn_draw(&mut *mem, &g.d, &c, 0.0004, std::ptr::null_mut(), std::ptr::null_mut(), threads as u32) }); });
            println!("{name}, {threads} threads: Rust {r:.1} ms, C {k:.1} ms, {:.0} %", k / r * 100.);
            let mut n = 0usize;
            let r = best(&mut || { pool.install(|| std::hint::black_box(open::made(&d, &p, 0.003, 60_000, |m, n| Ok(relay_art::solid::fewer(m, n, 0.)?.weld(1e-7))).unwrap())); });
            let k = best(&mut || { let mut mem = Mem::new(); let mut m = std::mem::MaybeUninit::<CMesh>::uninit(); let mut w = Wrong([0; 200]); assert!(unsafe { openwork_made(&mut *mem, &g.d, &c, 0.003, 60_000, thin, (&raw mut n).cast(), threads as u32, m.as_mut_ptr(), &mut w) }); });
            println!("{name} as openwork, {threads} threads: Rust {r:.1} ms, C {k:.1} ms, {:.0} %", k / r * 100.);
        }
        let l = p.along(0.01)[0].0.clone();
        std::hint::black_box(panel::long(&l, true));
    }
}

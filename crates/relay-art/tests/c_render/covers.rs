//! Covers: their tiles smaller and smaller, and what lies at a place; and skies told to an engine.
use crate::c::{self, *};
use crate::parts::Luck;
use relay_art::render::cover::{self as v, Tile};
use relay_art::render::material::Picture;
use relay_art::tex::cover::{Coat, Cover};
use relay_mesh::math::V3;
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: P, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct Opt<T> { is: bool, v: T }
#[repr(C)] #[derive(Clone, Copy)] struct CCoat { tile: Text, metres: f64, up: [f64; 2], height: Opt<[f64; 2]>, share: f64, patch: f64, ragged: f64, low: f64, bed: f64, path: f64, dry: f64, far: f64, mean: [f64; 4] }
#[repr(C)] #[derive(Clone, Copy)] struct Span { file: Text, line: u32, col: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Blocks { is: bool, a: Text, b: Opt<V3d> }
type V3d = [f64; 3];
#[repr(C)] struct CCover { name: Text, coats: List<CCoat>, along: bool, bands: f64, band: f64, streaks: f64, stain: V3d, uneven: f64, wear: f64, dirt: f64, wet: Opt<f64>, rain: Opt<f64>, seed: u32, blocks: Blocks, span: Span }
#[repr(C)] #[derive(Clone, Copy)] struct Level { side: usize, px: List<[u8; 8]> }
#[repr(C)] #[derive(Clone, Copy)] struct LieTile { levels: List<Level> }
#[repr(C)] #[derive(Clone, Copy)] struct LieCover { of: *const CCover, tiles: *const LieTile, open: List<f32>, wide: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Pic { wide: usize, high: usize, px: *const u8 }
#[allow(improper_ctypes)]
extern "C" {
    fn lie_tile(m: M, color: *const Pic, normal: *const Pic, orm: *const Pic, holes: bool) -> LieTile;
    fn lie_at(t: *const LieTile, u: f32, v: f32, foot: f32, out: *mut [f32; 7]);
    fn lie_cover(m: M, of: *const CCover, tiles: *const LieTile, n: usize) -> LieCover;
    fn lie_dry(of: *const CCover, p: V3_, out: *mut V2);
    fn lie_there(of: P, p: V3_, n: V3_, marks: *const [f32; 5], foot: f32, far: bool, uv: *const V2, ways: *const [V3; 2], out: *mut c::Lies);
}
const NO: Text = Text { p: std::ptr::null(), n: 0 };
fn opt<T: Default>(x: Option<T>) -> Opt<T> { Opt { is: x.is_some(), v: x.unwrap_or_default() } }
fn picture(r: &mut Luck, n: usize) -> Picture {
    // Slow and quick: a wave, and dust on it.
    let (a, b) = (r.by(1., 9.), r.by(1., 9.));
    Picture { wide: n, high: n, rgba: (0..n * n * 4).map(|i| { let (x, y, k) = ((i / 4 % n) as f32 / n as f32, (i / 4 / n) as f32 / n as f32, (i % 4) as f32); (128. + 90. * (x * a * 6.3 + k).sin() * (y * b * 6.3).cos() + r.by(-37., 37.)) as u8 }).collect() }
}
fn pic(p: &Picture) -> Pic { Pic { wide: p.wide, high: p.high, px: p.rgba.as_ptr() } }
fn cover(r: &mut Luck, n: usize, i: usize) -> Cover {
    let d = |r: &mut Luck, a: f32, b: f32| r.by(a, b) as f64;
    let coats = (0..n).map(|_| Coat {
        tile: "t".into(), metres: d(r, 0.3, 5.), up: [d(r, -1., 1.), d(r, -1., 1.)], height: r.odd(3).then(|| [d(r, -20., 20.), d(r, -20., 20.)]), share: if r.odd(2) { 1. } else { d(r, 0., 1.) }, patch: d(r, 0.3, 20.), ragged: d(r, 0., 1.5),
        low: r.part() as f64, bed: r.part() as f64, path: r.part() as f64, dry: r.part() as f64, far: r.part() as f64, mean: [d(r, 0., 0.7), d(r, 0., 0.7), d(r, 0., 0.7), d(r, 0.1, 1.)],
    }).collect();
    Cover { name: "c".into(), coats, along: i % 4 == 1, bands: r.part() as f64, band: d(r, 0.5, 9.), streaks: r.part() as f64, stain: [d(r, 0., 0.7), d(r, 0., 0.7), d(r, 0., 0.7)], uneven: r.part() as f64, wear: r.part() as f64, dirt: r.part() as f64, wet: r.odd(3).then(|| d(r, -9., 9.)), rain: if r.odd(2) { Some([0., 0.3, 0.8, 1.][r.of(4)]) } else { None }, seed: r.next() as u32, blocks: None, span: Default::default() }
}
fn c_cover(a: &Cover, coats: &mut Vec<CCoat>) -> CCover {
    *coats = a.coats.iter().map(|k| CCoat { tile: NO, metres: k.metres, up: k.up, height: opt(k.height), share: k.share, patch: k.patch, ragged: k.ragged, low: k.low, bed: k.bed, path: k.path, dry: k.dry, far: k.far, mean: k.mean }).collect();
    CCover { name: NO, coats: List::of(coats), along: a.along, bands: a.bands, band: a.band, streaks: a.streaks, stain: a.stain, uneven: a.uneven, wear: a.wear, dirt: a.dirt, wet: opt(a.wet), rain: opt(a.rain), seed: a.seed, blocks: Blocks { is: false, a: NO, b: opt(None) }, span: Span { file: NO, line: 0, col: 0 } }
}

pub fn covers() {
    let mut r = Luck(77);
    for i in 0..60 {
        let mut m = Mem::new();
        let n = 1 + r.of(4);
        let (mut tiles, mut ct) = (Vec::new(), Vec::new());
        for _ in 0..n {
            let side = [1, 2, 5, 16, 33, 64][r.of(6)];
            let color = picture(&mut r, side);
            let normal = r.odd(4).then(|| picture(&mut r, if side > 2 && i % 9 == 0 { side - 1 } else { side })).or_else(|| Some(picture(&mut r, side))).filter(|_| i % 7 != 3);
            let orm = r.odd(2).then(|| picture(&mut r, side));
            let holes = r.odd(5);
            let a = Tile::with(&color, normal.as_ref(), orm.as_ref(), holes);
            let (no, o) = (normal.as_ref().map(pic), orm.as_ref().map(pic));
            let b = unsafe { lie_tile(&mut *m, &pic(&color), no.as_ref().map_or(std::ptr::null(), |p| p), o.as_ref().map_or(std::ptr::null(), |p| p), holes) };
            same!(a.levels.iter().map(|l| (l.0, &l.1)).collect::<Vec<_>>(), b.levels.get().iter().map(|l| (l.side, l.px)).collect::<Vec<_>>(), "a tile of cover {i}");
            for j in 0..400 {
                let (u, w, foot) = (r.by(-9., 9.), [0., 1., r.by(-3., 3.)][r.of(3)], [0., r.one() * 0.1, r.by(0., 3.), f32::MAX][r.of(4)]);
                let mut o = [0.; 7];
                unsafe { lie_at(&b, u, w, foot, &mut o) };
                same!(a.at(u, w, foot), o, "a tile at {j}: {u} {w} {foot}");
            }
            tiles.push(Arc::new(a));
            ct.push(b);
        }
        let of = cover(&mut r, n, i);
        let mut hold = Vec::new();
        let cof = c_cover(&of, &mut hold);
        let a = v::Cover::new(&of, tiles);
        let b = unsafe { lie_cover(&mut *m, &cof, ct.as_ptr(), n) };
        for j in 0..6000 {
            let far = [1., 20., 900.][r.of(3)]; let p = r.v3(far);
            let w = [r.way(), [0., 0., 1.], [0., -1., 0.], relay_mesh::math::unit([r.by(-0.2, 0.2), r.by(-0.2, 0.2), 1.])][r.of(4)];
            let marks = [r.part(), r.part(), if r.odd(3) { r.one() } else { 0. }, if r.odd(3) { r.one() } else { 0. }, r.one()];
            let (foot, far) = ([0., r.one() * 0.01, r.by(0., 3.)][r.of(3)], r.odd(5));
            let own = of.along.then(|| (r.two(), [r.way(), r.way()]));
            let l = a.lies(p, w, marks, foot, far, own);
            let mut o = c::Lies { color: [0.; 3], rough: 0., ns: [0.; 3] };
            unsafe { lie_there((&raw const b).cast(), V3_(p), V3_(w), &marks, foot, far, own.as_ref().map_or(std::ptr::null(), |o| &o.0), own.as_ref().map_or(std::ptr::null(), |o| &o.1), &mut o) };
            same!((l.color, l.rough, l.ns), (o.color, o.rough, o.ns), "cover {i} at {j}: {p:?} {w:?} {marks:?} {foot} {far} {of:?}");
            let mut d = [0.; 2];
            unsafe { lie_dry(&cof, V3_(p), &mut d) };
            same!(v::dry_at(&of, p), d, "how dry {i} {j}");
        }
        if i % 20 == 7 {
            let at: Vec<V3> = (0..100_000).map(|_| r.v3(50.)).collect();
            let w_ = relay_mesh::math::unit([0.3, 0.2, 0.7]);
            let c = std::time::Instant::now();
            let x: f32 = at.iter().map(|p| a.lies(*p, w_, [0.1; 5], 0.002, false, None).rough).sum();
            let t = c.elapsed().as_secs_f64();
            let c = std::time::Instant::now();
            let y: f32 = at.iter().map(|p| { let mut o = c::Lies { color: [0.; 3], rough: 0., ns: [0.; 3] }; unsafe { lie_there((&raw const b).cast(), V3_(*p), V3_(w_), &[0.1; 5], 0.002, false, std::ptr::null(), std::ptr::null(), &mut o) }; o.rough }).sum();
            same!(x, y, "roughness");
            #[allow(improper_ctypes)] extern "C" { fn laid_tile(m: M, color: *const Pic, normal: *const Pic, orm: *const Pic, holes: bool) -> P; fn laid_cover(m: M, of: *const CCover, tiles: *const P, n: usize) -> *const c::Cover; }
            let some = picture(&mut r, 64);
            let mut mine = Vec::new(); let mut theirs = Vec::new();
            for _ in 0..n { unsafe { mine.push(lie_tile(&mut *m, &pic(&some), &pic(&some), &pic(&some), false)); theirs.push(laid_tile(&mut *m, &pic(&some), &pic(&some), &pic(&some), false)) } }
            let x = unsafe { lie_cover(&mut *m, &cof, mine.as_ptr(), n) }; let y = unsafe { &*laid_cover(&mut *m, &cof, theirs.as_ptr(), n) };
            for _ in 0..3 {
                let c = std::time::Instant::now();
                at.iter().for_each(|p| { let mut o = c::Lies { color: [0.; 3], rough: 0., ns: [0.; 3] }; unsafe { lie_there((&raw const x).cast(), V3_(*p), V3_(w_), &[0.1; 5], 0.002, false, std::ptr::null(), std::ptr::null(), &mut o) } });
                let t = c.elapsed().as_secs_f64();
                let c = std::time::Instant::now();
                at.iter().for_each(|p| { let mut o = c::Lies { color: [0.; 3], rough: 0., ns: [0.; 3] }; (y.lies)(y.of, V3_(*p), V3_(w_), &[0.1; 5], 0.002, false, std::ptr::null(), std::ptr::null(), &mut o) });
                println!("lie {:.0} laid {:.0}", t * 1e4, c.elapsed().as_secs_f64() * 1e4);
            }
            println!("cover of {} coats, ns a place: {:.0} and {:.0}", of.coats.len(), t * 1e4, c.elapsed().as_secs_f64() * 1e4);
        }
    }
}

#[repr(C, align(16))] struct Shelf([u64; 512]);
#[repr(C)] struct CLaid { side: usize, px: List<[u8; 4]>, metres: f32, strength: f32, tiles: [P; 64] }
#[repr(C)] struct Fine { laid: *const CLaid, coats: u64 }
#[allow(improper_ctypes)]
extern "C" {
    fn grain_open(s: *mut Shelf);
    fn grain_close(s: *mut Shelf);
    fn grain_laid(m: M, s: *mut Shelf, png: *const u8, n: usize, metres: f32, strength: f32, threads: u32, out: *mut CLaid) -> bool;
    fn fine_grain(g: *const Fine, by: f32) -> c::GrainAt;
}
/// Fine tiles as a material asks for them, by the C alone.
pub fn grains() {
    let mut r = Luck(83);
    let (mut m, mut shelf) = (Mem::new(), Box::new(Shelf([0; 512])));
    unsafe { grain_open(&mut *shelf) };
    let coats = relay_art::fx::char::tiles()[3];
    let mut there = 0;
    for i in 0..12 {
        let side = 32usize;
        let px: Vec<u8> = (0..side * side * 4).map(|k| if k % 4 < 2 { r.of(53) as u8 | (1 + r.of(3) as u8) << 6 } else { r.next() as u8 }).collect();
        let png = relay_art::tex::paint::png(&px, side, png::ColorType::Rgba);
        let (metres, strength) = (r.by(0.05, 2.), r.by(0.2, 1.5));
        let a = relay_art::tex::grain::Laid::new(&png, metres, strength).expect("tiles");
        let mut b: CLaid = unsafe { std::mem::zeroed() };
        assert!(unsafe { grain_laid(&mut *m, &mut *shelf, png.as_ptr(), png.len(), metres, strength, 4, &mut b) });
        let of = Fine { laid: &b, coats };
        let g = unsafe { fine_grain(&of, 2.) };
        for j in 0..20_000 {
            let (uv, wide, tile) = ([r.by(-3., 3.), r.by(-3., 3.)], r.one() * r.by(0., 0.007), r.of(53) as u8);
            let mut o = c::GrainAdds { lean: [0.; 2], tone: 0., rough: 0., share: 0. };
            let is = g.at.unwrap()(g.of, V2_(uv), wide, tile, &mut o);
            there += is as usize;
            same!(a.at(uv, wide).map(|f| (f.lean, f.tone, f.rough, f.share(tile))), is.then_some((o.lean, o.tone, o.rough, o.share)), "fine tiles {i} at {j}: {uv:?} {wide}");
            same!(a.number_at(uv, coats), g.number.unwrap()(g.of, V2_(uv)), "which tile {i} at {j}");
        }
    }
    unsafe { grain_close(&mut *shelf) };
    assert!(there > 100_000, "{there}");
}

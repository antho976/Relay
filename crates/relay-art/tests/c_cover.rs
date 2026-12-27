//! What lies on a surface (`c/render/cover.c`) and water (`c/render/water.c`) beside `src/render/cover.rs` and `water.rs`: tiles point by
//! point, then every number of what lies at a place, for the covers and waters of the repository's recipes and made-up ones.
#![allow(dead_code)]
#[path = "c_render/c.rs"]
#[macro_use]
mod c;
#[path = "c_gpu/lists.rs"]
mod lists;
#[path = "c_render/parts.rs"]
mod parts;

use c::{List, Mem, M, P, V2_, V3_};
use parts::Luck;
use relay_art::render::{cover::{dry_at, Cover, Tile}, material::Picture, water::Water};
use relay_art::tex::{cover as said, water};
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const u8, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct Span { file: Text, line: u32, col: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Opt<T> { is: bool, v: T }
#[repr(C)] #[derive(Clone, Copy)] struct CCoat { tile: Text, metres: f64, up: [f64; 2], height: Opt<[f64; 2]>, share: f64, patch: f64, ragged: f64, low: f64, bed: f64, path: f64, dry: f64, far: f64, mean: [f64; 4] }
#[repr(C)] #[derive(Clone, Copy)] struct CCover { name: Text, coats: List<CCoat>, along: bool, bands: f64, band: f64, streaks: f64, stain: [f64; 3], uneven: f64, wear: f64, dirt: f64, wet: Opt<f64>, rain: Opt<f64>, seed: u32, blocks: Opt<(Text, Opt<[f64; 3]>)>, span: Span }
#[repr(C)] #[derive(Clone, Copy)] struct CWater { name: Text, falls: bool, color: [f64; 3], clear: f64, murk: f64, ripple: f64, foam: f64, speed: f64, ripples: Text, white: Text, metres: [f64; 2], span: Span }
#[repr(C)] struct CTile { levels: usize, side: [usize; 34], px: [List<[u8; 8]>; 34] }
#[repr(C)] #[derive(Clone, Copy)] struct At([f32; 7]);
extern "C" {
    fn laid_tile(m: M, color: *const c::Picture, normal: *const c::Picture, orm: *const c::Picture, holes: bool) -> *mut CTile;
    fn laid_at(t: *const CTile, u: f32, v: f32, foot: f32) -> At;
    fn laid_bytes(t: *const CTile) -> usize;
    fn laid_cover(m: M, of: *const CCover, tiles: *const *const CTile, n: usize) -> *mut c::Cover;
    fn laid_dry(of: *const CCover, p: V3_, out: *mut [f32; 2]);
    fn laid_water(m: M, of: *const CWater, ripples: *const CTile, white: *const CTile) -> *mut c::Water;
}
const NONE: Text = Text { p: std::ptr::null(), n: 0 };
const NOWHERE: Span = Span { file: NONE, line: 0, col: 0 };
fn opt<T: Copy>(x: Option<T>, or: T) -> Opt<T> { Opt { is: x.is_some(), v: x.unwrap_or(or) } }

/// A picture of rough noise with some shape in it, `n` a side.
fn drawn(l: &mut Luck, n: usize, wild: bool) -> Picture {
    let (a, b) = (l.by(0.2, 3.), l.by(0.2, 3.));
    let rgba = (0..n * n * 4).map(|i| if wild { l.next() as u8 } else { let (x, y) = ((i / 4 % n) as f32 / n as f32, (i / 4 / n) as f32 / n as f32); ((x * a * 9. + (i % 4) as f32).sin() * (y * b * 9.).cos() * 90. + 128. + l.by(-30., 30.)) as u8 }).collect();
    Picture { wide: n, high: n, rgba }
}
fn pic(p: &Picture) -> c::Picture { let (wide, high, px) = p.whole(); c::Picture { wide, high, px: px.as_ptr() } }
/// The same tile from both, each point of it held.
fn tile(l: &mut Luck, mem: &mut Mem, most: usize) -> (Arc<Tile>, *const CTile) {
    let n = 1 + l.of(most);
    let wild = l.odd(2);
    let (other, another) = (n + l.odd(5) as usize, n + 2 * l.odd(5) as usize);
    let (color, normal, orm) = (drawn(l, n, wild), drawn(l, other, wild), drawn(l, another, wild));
    let (normal, orm, holes) = ((!l.odd(4)).then_some(normal), (!l.odd(4)).then_some(orm), l.odd(2));
    let r = Tile::with(&color, normal.as_ref(), orm.as_ref(), holes);
    let (pn, po) = (normal.as_ref().map(pic), orm.as_ref().map(pic));
    let ptr = |p: &Option<c::Picture>| p.as_ref().map_or(std::ptr::null(), |p| p as *const _);
    let t = unsafe { laid_tile(mem, &pic(&color), ptr(&pn), ptr(&po), holes) };
    let q = unsafe { &*t };
    same!(r.levels.iter().map(|x| (x.0, &x.1)).collect::<Vec<_>>(), (0..q.levels).map(|k| (q.side[k], q.px[k])).collect::<Vec<_>>(), "a tile of {n}");
    same!(r.bytes(), unsafe { laid_bytes(t) }, "how much a tile of {n} holds");
    for i in 0..200 {
        let (u, v, foot) = (l.by(-9., 9.), l.by(-9., 9.), if i % 7 == 0 { 0. } else { l.one().powi(4) * 3. });
        let (u, v) = match i % 20 { 0 => (0., 1.), 1 => (l.of(5) as f32, l.of(5) as f32 / n as f32), 2 => (f32::NAN, v), 3 => (u * 1e7, v * 1e6), 4 => (-1e-9, 1e-9), _ => (u, v) };
        let foot = if i % 41 == 40 { f32::INFINITY } else { foot };
        same!(r.at(u, v, foot), unsafe { laid_at(t, u, v, foot) }.0, "a tile of {n} at {u} {v}, {foot} wide");
    }
    (Arc::new(r), t)
}
/// What the recipes of the repository are covered with, and their waters.
fn theirs() -> (Vec<said::Cover>, Vec<water::Water>) {
    let (mut covers, mut waters) = (Vec::new(), Vec::new());
    for f in std::fs::read_dir("recipes").unwrap() {
        let f = f.unwrap().path();
        if f.extension().is_none_or(|e| e != "star") { continue }
        if let Ok(r) = relay_art::eval(&f.to_string_lossy(), &std::fs::read_to_string(&f).unwrap()) { covers.extend(r.covers); waters.extend(r.waters) }
    }
    (covers, waters)
}
fn made_up(l: &mut Luck) -> said::Cover {
    let some = |l: &mut Luck, a: f32, b: f32| if l.odd(3) { 0. } else { l.by(a, b) as f64 };
    let coats = (0..1 + l.of(4)).map(|_| said::Coat {
        up: [l.by(-1., 1.) as f64, l.by(-1., 1.) as f64], height: l.odd(3).then(|| [l.by(-3., 3.) as f64, l.by(-3., 3.) as f64]), share: if l.odd(2) { 1. } else { l.one() as f64 }, patch: l.by(0.2, 9.) as f64,
        ragged: some(l, 0., 1.), low: some(l, 0., 1.), bed: some(l, 0., 1.), path: some(l, 0., 1.), dry: some(l, 0., 1.), far: some(l, 0., 1.), mean: [0; 4].map(|_| l.by(0., 0.9) as f64), ..said::coat(l.by(0.1, 6.) as f64, [0., 1.])
    }).collect();
    said::Cover { name: "x".into(), coats, along: l.odd(2), bands: some(l, 0., 1.), band: l.by(0.05, 3.) as f64, streaks: some(l, 0., 1.), stain: [0; 3].map(|_| l.one() as f64), uneven: some(l, 0., 1.), wear: some(l, 0., 1.), dirt: some(l, 0., 1.),
        wet: l.odd(3).then(|| l.by(-2., 2.) as f64), rain: l.odd(2).then(|| if l.odd(5) { 0. } else { l.by(0.05, 1.1) as f64 }), seed: if l.odd(4) { u32::MAX - l.of(80) as u32 } else { l.of(999) as u32 }, blocks: None, span: Default::default() }
}
fn way(l: &mut Luck, i: usize) -> [f32; 3] { match i % 6 { 0 => [0., 0., 1.], 1 => [0., 0., -1.], 2 => [1., 0., 0.], 3 => { let w = l.way(); relay_mesh::math::unit([w[0] * 0.1, w[1] * 0.1, 1.]) } _ => l.way() } }

#[test]
fn what_lies_on_things() {
    let mut l = Luck(5);
    let (mut covers, _) = theirs();
    let known = covers.len();
    covers.extend((0..400).map(|_| made_up(&mut l)));
    for (n, r) in covers.iter().enumerate() {
        let mut mem = Mem::new();
        let tiles: Vec<_> = r.coats.iter().map(|_| tile(&mut l, &mut mem, if n % 9 == 0 { 256 } else { 40 })).collect();
        let coats: Vec<CCoat> = r.coats.iter().map(|k| CCoat { tile: NONE, metres: k.metres, up: k.up, height: opt(k.height, [0.; 2]), share: k.share, patch: k.patch, ragged: k.ragged, low: k.low, bed: k.bed, path: k.path, dry: k.dry, far: k.far, mean: k.mean }).collect();
        let q = CCover { name: NONE, coats: List::of(&coats), along: r.along, bands: r.bands, band: r.band, streaks: r.streaks, stain: r.stain, uneven: r.uneven, wear: r.wear, dirt: r.dirt, wet: opt(r.wet, 0.), rain: opt(r.rain, 0.), seed: r.seed, blocks: Opt { is: false, v: (NONE, Opt { is: false, v: [0.; 3] }) }, span: NOWHERE };
        let all: Vec<*const CTile> = tiles.iter().map(|t| t.1).collect();
        let a = Cover::new(r, tiles.iter().map(|t| t.0.clone()).collect());
        let b = unsafe { &*laid_cover(&mut *mem, &q, all.as_ptr(), all.len()) };
        same!(a.follows(), b.follows, "cover {n} follows");
        lists::told_cover(&format!("cover {n}"), &a, &raw mut *mem, (b as *const c::Cover).cast());
        for i in 0..1500 {
            let (p, w) = ([l.by(-40., 40.), l.by(-40., 40.), l.by(-4., 4.)], way(&mut l, i));
            let mut marks = [0; 5].map(|_| l.one());
            if l.odd(2) { (marks[2], marks[3]) = (0., 0.) }
            let (foot, far) = (l.one().powi(5) * 4., l.odd(5));
            let own = l.odd(3).then(|| ([l.by(-5., 5.), l.by(-5., 5.)], [l.way(), l.way()]));
            let x = a.lies(p, w, marks, foot, far, own);
            let mut y = c::Lies::default();
            let (uv, ways) = own.as_ref().map_or((std::ptr::null(), std::ptr::null()), |o| (&o.0 as *const _, &o.1 as *const _));
            (b.lies)(b.of, V3_(p), V3_(w), &marks, foot, far, uv, ways, &mut y);
            same!((x.color, x.rough, x.ns), (y.color, y.rough, y.ns), "cover {n} at {p:?} facing {w:?}, marks {marks:?}, {foot} wide, far {far}: {r:?}");
            if i % 10 == 0 { let mut d = [0f32; 2]; unsafe { laid_dry(&q, V3_(p), &mut d) }; same!(dry_at(r, p), d, "how dry cover {n} is") }
        }
    }
    println!("{} covers, {known} of them of recipes: {} numbers alike; {}", covers.len(), c::held(), lists::told());
}
#[test]
fn water_as_it_is_seen() {
    let mut l = Luck(8);
    let (_, mut waters) = theirs();
    let known = waters.len();
    waters.extend((0..300).map(|_| water::Water { name: "x".into(), falls: l.odd(4), color: [0; 3].map(|_| l.one() as f64), clear: l.by(0.1, 20.) as f64, murk: if l.odd(2) { 0. } else { l.one() as f64 }, ripple: l.by(0., 2.) as f64, foam: l.by(0., 2.) as f64, speed: 1., ripples: String::new(), white: String::new(), metres: [l.by(0.2, 9.) as f64, l.by(0.2, 9.) as f64], span: Default::default() }));
    for (n, r) in waters.iter().enumerate() {
        let mut mem = Mem::new();
        let (ripples, white) = (tile(&mut l, &mut mem, 80), tile(&mut l, &mut mem, 80));
        let q = CWater { name: NONE, falls: r.falls, color: r.color, clear: r.clear, murk: r.murk, ripple: r.ripple, foam: r.foam, speed: r.speed, ripples: NONE, white: NONE, metres: r.metres, span: NOWHERE };
        let (a, b) = (Water::new(r, ripples.0.clone(), white.0.clone()), unsafe { &*laid_water(&mut *mem, &q, ripples.1, white.1) });
        same!((a.falls, a.murk.map(|m| m.0), a.murk.map_or(0., |m| m.1)), (b.falls, b.murk, b.per), "water {n}: {r:?}");
        lists::told_water(&format!("water {n}"), &a, &raw mut *mem, (b as *const c::Water).cast());
        for i in 0..2000 {
            let (uv, foot) = ([l.by(-30., 30.), l.by(-30., 30.)], l.one().powi(4) * 5.);
            let marks = [0; 3].map(|_| if i % 5 == 0 { l.of(2) as f32 } else { l.one() });
            let (x, mut y) = (a.top(uv, marks, foot), c::WaterTop::default());
            (b.top)(b.of, V2_(uv), V3_(marks), foot, &mut y);
            same!((x.lean, x.white, x.rough, x.color), (y.lean, y.white, y.rough, y.color), "water {n} at {uv:?} {marks:?} {foot}: {r:?}");
            same!(a.there(uv, marks, foot), (b.there)(b.of, V2_(uv), V3_(marks), foot), "how much of water {n} is at {uv:?}");
        }
    }
    println!("{} waters, {known} of them of recipes: {} numbers alike; {}", waters.len(), c::held(), lists::told());
}

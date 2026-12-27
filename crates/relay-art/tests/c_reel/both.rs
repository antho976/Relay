use super::motion::*;
use relay_art::rig::film::{self, Ask, Paint};
use relay_solid::{Camera, Sight};

pub type Said = std::collections::BTreeMap<String, usize>;
#[repr(C)] #[derive(Clone, Copy)] struct CSight { is: u32, turn: f32, tilt: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CTip { is: bool, bone: usize, at: V3 }
#[repr(C)] struct CAsk { paint: u32, views: List<CSight>, cell: u32, times: List<f32>, trails: List<usize>, follow: bool, only: *const List<usize>, tips: List<CTip>, onion: bool, close: bool, near: usize, reach: f32, open: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPane { view: Text, flat: bool, across: f32, up: f32, area: [u32; 4] }
/// Seconds of the Rust's and of the C's, both on two threads, for one reading of each.
pub static TOOK: std::sync::Mutex<[f64; 2]> = std::sync::Mutex::new([0.; 2]);
fn timed<T>(k: usize, f: impl FnOnce() -> T) -> T { let t = std::time::Instant::now(); let x = f(); TOOK.lock().unwrap()[k] += t.elapsed().as_secs_f64(); x }
#[repr(C)] struct CSheet { wide: u32, high: u32, rgba: List<u8>, panes: List<CPane> }
extern "C" {
    fn reel_sight(name: Text, out: *mut CSight) -> bool;
    fn reel_strip(m: M, f: *const CFigure, c: *const CClip, ask: *const CAsk, threads: u32) -> CSheet;
}
fn c_sight(s: Sight) -> CSight {
    match s { Sight::Front => CSight { is: 0, turn: 0., tilt: 0. }, Sight::Side => CSight { is: 1, turn: 0., tilt: 0. }, Sight::Top => CSight { is: 2, turn: 0., tilt: 0. }, Sight::Solid(c) => CSight { is: 3, turn: c.turn, tilt: c.tilt }, Sight::Flat => unreachable!() }
}
pub fn sights(r: &mut Rng, times: usize) -> usize {
    let some = ["front", "side", "top", "solid", "three-quarter", "back", "", "30", " 30", "30 ", "1e2", "60/-30", " 60 / -30 ", "60/", "/", "60/nan", "inf", "-inf/200", "5/6/7", "+4", ".5", "5.", "Front", "0x10", "\u{a0}4", "\u{a0}4/3"];
    for i in 0..times {
        let t: String = if i < some.len() { some[i].into() } else { (0..1 + r.below(7)).map(|_| ['1', '9', '0', '.', '-', '/', 'e', ' ', '+', '5'][r.below(10)]).collect() };
        let mut keep = Keep::default();
        let mut o = CSight { is: 9, turn: 0., tilt: 0. };
        let ok = unsafe { reel_sight(keep.text(&t), &mut o) };
        assert_eq!(film::sight(&t).map(c_sight).map(|s| (s.is, b(s.turn), b(s.tilt))), ok.then(|| (o.is, b(o.turn), b(o.tilt))), "{t:?}");
    }
    times
}
pub fn strips(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut f = f.clone();
        let x = |r: &mut Rng, a: f32, z: f32| a + (z - a) * r.f();
        // Materials as a file has them, sound and not.
        f.look.materials = (0..r.below(4)).map(|_| match r.below(5) { 0 => serde_json::json!({}), 1 => serde_json::json!({"pbrMetallicRoughness": {"baseColorFactor": [r.f(), "x", 3]}}), 2 => serde_json::json!({"pbrMetallicRoughness": {"baseColorFactor": [r.f(), r.f(), r.f(), 1], "baseColorTexture": {"index": 0}}}), _ => serde_json::json!({"pbrMetallicRoughness": {"baseColorFactor": [r.f(), r.f(), r.f(), 1]}}) }).collect();
        if r.below(12) == 0 { f.mesh = Default::default(); f.skin.clear(); f.morphs.clear(); f.clips.iter_mut().for_each(|c| c.morphs.clear()) }
        let clip = match r.below(5) { 0 => None, 1 | 2 if !f.clips.is_empty() => Some(f.clips[r.below(f.clips.len())].clone()), _ => Some(any_clip(&f, r)) };
        let long = clip.as_ref().map_or(0., Clip::length);
        let any = |r: &mut Rng| r.below(f.joints.len());
        let trails: Vec<usize> = if r.below(2) == 0 { (0..r.below(3)).map(|_| any(r)).collect() } else { Vec::new() };
        let only: Vec<usize> = (0..6).map(|_| any(r)).collect();
        let views = ["front", "side", "top", "solid", "back", "70/-20"];
        let ask = Ask {
            paint: [Paint::Materials, Paint::Materials, Paint::Weights, Paint::Bones][r.below(4)], views: (0..1 + r.below(3)).map(|_| film::sight(views[r.below(6)]).unwrap()).collect(),
            cell: 24 + r.below(90) as u32, times: (0..if r.below(15) == 0 { 0 } else { 1 + r.below(4) }).map(|_| x(r, -0.1, long + 0.2)).collect(),
            tips: (0..r.below(trails.len() + 1)).map(|_| (r.below(3) > 0).then(|| (any(r), [x(r, -0.4, 0.4), 0.1, x(r, -0.4, 0.4)]))).collect(), trails, follow: r.below(3) == 0, only: (r.below(4) == 0).then_some(&only[..]),
            onion: r.below(4) == 0, near: (r.below(5) == 0).then(|| (any(r), if r.below(2) == 0 { 0. } else { x(r, 0.05, 0.5) })), open: if r.below(4) == 0 { x(r, 0., 0.08) } else { 0. },
        };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut cf = body(&mut keep, &f);
        let mats = f.look.materials.iter().map(|j| json_give(&mut keep, j)).collect();
        let l = keep.list(mats);
        cf.look[0] = List { p: l.p.cast(), n: l.n, cap: l.cap };
        let cc = clip.as_ref().map(|c| said_full(m, &mut keep, c));
        let own = keep.list(only.clone());
        let ca = CAsk {
            paint: ask.paint as u32, views: keep.list(ask.views.iter().map(|v| c_sight(*v)).collect()), cell: ask.cell, times: keep.list(ask.times.clone()), trails: keep.list(ask.trails.clone()), follow: ask.follow, only: if ask.only.is_some() { &own } else { null() },
            tips: keep.list(ask.tips.iter().map(|t| t.map_or(CTip { is: false, bone: 0, at: [0.; 3] }, |t| CTip { is: true, bone: t.0, at: t.1 })).collect()), onion: ask.onion, close: ask.near.is_some(), near: ask.near.map_or(0, |n| n.0), reach: ask.near.map_or(0., |n| n.1), open: ask.open,
        };
        let a = timed(0, || { let mut o = None; relay_art::threads::apart(2, || o = Some(film::strip(&f, clip.as_ref(), &ask))); o.unwrap() });
        let c = timed(1, || unsafe { reel_strip(m, &cf, cc.as_ref().map_or(null(), |c| c), &ca, 2) });
        let label = format!("{what}: {i}: {:?} views {:?} cell {} times {:?} trails {:?} tips {:?} follow {} onion {} near {:?} open {} clip {:?}", ask.paint, ask.views, ask.cell, ask.times, ask.trails, ask.tips, ask.follow, ask.onion, ask.near, ask.open, clip.as_ref().map(|c| &c.name));
        assert_eq!((a.width, a.height, a.panes.iter().map(|p| p.area).collect::<Vec<_>>()), (c.wide, c.high, c.panes.get().iter().map(|p| p.area).collect::<Vec<_>>()), "{label}");
        let px = c.rgba.get();
        if a.rgba != px { let all: Vec<usize> = (0..px.len() / 4).filter(|k| a.rgba[k * 4..k * 4 + 4] != px[k * 4..k * 4 + 4]).collect(); let k = all[0]; panic!("{label}: {} of {} pixels, first {} {} of {} {}: {:?} {:?}", all.len(), px.len() / 4, k % a.width as usize, k / a.width as usize, a.width, a.height, &a.rgba[k * 4..k * 4 + 4], &px[k * 4..k * 4 + 4]) }
        n += px.len() / 4;
        for (k, is) in [("no clip", clip.is_none()), ("onion", ask.onion && ask.times.len() > 1), ("near", ask.near.is_some()), ("open", ask.open > 0.), ("bones", ask.paint == Paint::Bones), ("weights", ask.paint == Paint::Weights), ("trails", !ask.trails.is_empty()), ("no mesh", f.mesh.faces() == 0), ("a scene", clip.as_ref().is_some_and(|c| !c.stage.things.is_empty())), ("no times", ask.times.is_empty())] { if is { *said.entry(k.into()).or_default() += 1 } }
    }
    n
}

#[repr(C)] struct CSolid { at: List<V3>, facing: List<[i16; 3]>, color: List<[u8; 4]>, tris: List<[u32; 3]>, piece: List<u32>, open: List<u8>, low: V3, high: V3, middle: V3, reach: f32, round: f32 }
#[repr(C)] struct CShade { near: List<u16>, across: V3, up: V3, middle: V3, reach: f32, dark: [f32; 4], floor: List<u8> }
extern "C" {
    fn view_draw(m: M, s: *const CSolid, d: *const CShade, sight: u32, turn: f32, tilt: f32, wide: u32, high: u32, threads: u32, across: *mut f32, up: *mut f32) -> List<u8>;
    fn view_shadows(m: M, s: *const CSolid, threads: u32, out: *mut CShade);
    fn view_pack(n: V3) -> [i16; 3];
}
/// Many small and thin triangles, large pictures: where an edge falls just on a sample shows in one of millions, and only so.
pub fn slivers(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let (mut at, mut tris) = (Vec::new(), Vec::new());
        let room = [0.2 + r.f() * 2., 0.2 + r.f() * 2., 0.2 + r.f() * 2.];
        for t in 0..20_000u32 {
            let p: V3 = std::array::from_fn(|k| (r.f() - 0.5) * room[k]);
            let (long, thin) = (mul(r.v(), 0.03), mul(r.v(), 0.002));
            at.extend([p, add(p, long), add(p, add(mul(long, r.f()), thin))]);
            tris.push([t * 3, t * 3 + 1, t * 3 + 2]);
        }
        let facing: Vec<V3> = at.iter().map(|_| unit(r.v())).collect();
        let color: Vec<[u8; 4]> = at.iter().map(|_| [r.below(256) as u8, r.below(256) as u8, 90, 255]).collect();
        let (lo, hi) = (mul(room, -0.55), mul(room, 0.55));
        let (w, h) = (100 + r.below(900) as u32, 100 + r.below(900) as u32);
        let sight = [Sight::Front, Sight::Side, Sight::Top, Sight::Solid(Camera { turn: r.f() * 360., tilt: r.f() * 160. - 80. })][i % 4];
        let mesh = relay_solid::Mesh::new(&Default::default(), Some(relay_solid::File::plain(at.clone(), &facing, color.clone(), tris.clone()))).framed(lo, hi);
        let a = relay_solid::draw(&mesh, &relay_solid::Shot { size: [w as f32, h as f32], part: [0, 0, w, h], sight, lit: None, bgra: false });
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let size = sub(hi, lo);
        let reach = (relay_mesh::math::dot(size, size).sqrt() / 2.).max(1e-6);
        let c = CSolid {
            facing: k.list(facing.iter().map(|n| unsafe { view_pack(*n) }).collect()), color: k.list(color), piece: k.list(vec![0; tris.len()]), tris: k.list(tris), at: k.list(at), open: k.list(vec![1]),
            low: lo, high: hi, middle: mul(add(lo, hi), 0.5), reach, round: (size[0].hypot(size[2]) / 2.).max(reach * 1e-3),
        };
        let s = c_sight(sight);
        let (mut shade, mut x, mut y) = (unsafe { std::mem::zeroed::<CShade>() }, 0., 0.);
        let b = unsafe { view_shadows(m, &c, 2, &mut shade); view_draw(m, &c, &shade, s.is, s.turn, s.tilt, w, h, 2, &mut x, &mut y) };
        let all: Vec<usize> = (0..a.pixels.len() / 4).filter(|i| a.pixels[i * 4..i * 4 + 4] != b.get()[i * 4..i * 4 + 4]).collect();
        assert!(all.is_empty(), "picture {i}, {w} by {h}, {:?}: {} pixels apart, first {} {}", s.is, all.len(), all[0] % w as usize, all[0] / w as usize);
        n += (0..a.pixels.len() / 4).filter(|i| a.pixels[i * 4 + 3] > 0).count();
    }
    n
}

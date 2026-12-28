//! What carries armour and what closes it: `c/dress/harness.c`, `strap.c` and `plate.c` beside their files of `src/rig`.

use super::both::{give, gives, same_weights, threads, Shares, F, M};
use super::mesh::c::{CMesh, List, Mem};
use super::mesh::b3;
use super::rigs::{none, text, trs, vs, CClip, CFigure, CJoint, CMorph, CSlide, CTrs, Keep, RigFinding, Rng, Text};
use super::swings::{lent, lent_figure};
use relay_art::recipe::PlateRecipe;
use relay_art::rig::{lap, mend, plate, plates, harness, harness::{Frame, Hung, Slide}, math, math::Trs, slip::Lap, Clip, Figure, Morph};
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::ptr::null;

#[repr(C)] #[derive(Clone, Copy)] pub struct CLap { up: usize, low: usize, over: List<V3>, pts: List<V3>, give: [f32; 2], has_from: bool, from: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CSoft { at: V3, out: V3, room: f32, on: Shares }      // c: Soft
#[repr(C)] #[derive(Clone, Copy)] struct CMore { laps: List<CLap>, soft: List<CSoft> }      // c: SlideMore
#[repr(C)] #[derive(Clone, Copy)] struct CLeaf { joint: usize, axis: V3, low: V3, inner: List<V3>, most: f32, lap: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CLeafLap { lap: CLap, at: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CHung { base: usize, leaves: List<CLeaf>, over: bool, laps: List<CLeafLap> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFrame { pub top: [V3; 2], pub sides: [V3; 2], pub low: V3, pub inner: List<V3>, pub rows: List<[V3; 4]>, pub over: List<V3>, pub under: List<V3>, pub off: f32, pub skin: List<Shares> }
type V = super::mesh::c::V3f;
extern "C" {
    fn harness_drive(m: M, f: F, c: *mut CClip, threads: u32);
    fn harness_lames(m: M, f: F) -> List<u8>;
    fn harness_strays(m: M, f: F, c: *const CClip, frames: List<List<CTrs>>, rest: List<CTrs>, threads: u32) -> List<RigFinding>;
    fn harness_add_to(m: M, f: *mut CFigure, name: Text, lames: List<Shares>, frames: List<CFrame>, hang: bool, on: usize) -> List<Shares>;
    fn harness_over_edge(m: M, f: *mut CFigure, joint: usize, frame: *const CFrame, low: usize, outer: List<[V3; 3]>);
    fn harness_plumb(m: M, joints: List<CJoint>, joint: usize, up: usize, at: V, side: V, pts: List<V3>) -> CHung;
}
fn f3(v: V3) -> V { super::mesh::c::V3f(v) }
fn give_lap(k: &mut Keep, l: &Lap) -> CLap { CLap { up: l.up, low: l.low, over: k.list(l.over.clone()), pts: k.list(l.pts.clone()), give: l.give, has_from: l.from.is_some(), from: l.from.unwrap_or_default() } }
fn slide(k: &mut Keep, s: &Slide) -> CSlide {
    let laps = s.laps.iter().map(|l| give_lap(k, l)).collect();
    let soft = s.soft.iter().map(|s| CSoft { at: s.at, out: s.out, room: s.room, on: give(k, &s.on) }).collect();
    let more = CMore { laps: k.list(laps), soft: k.list(soft) };
    CSlide { joint: s.joint, of: s.of, share: s.share, more: k.one(more).cast() }
}
fn hung(k: &mut Keep, h: &Hung) -> CHung {
    let leaves = h.leaves.iter().map(|l| CLeaf { joint: l.joint, axis: l.axis, low: l.low, inner: k.list(l.inner.clone()), most: l.most, lap: l.lap }).collect();
    let laps = h.laps.iter().map(|(l, at)| CLeafLap { lap: give_lap(k, l), at: *at }).collect();
    CHung { base: h.base, leaves: k.list(leaves), over: h.over, laps: k.list(laps) }
}
/// A figure with the bones of its armour.
pub fn armed(k: &mut Keep, f: &Figure) -> CFigure {
    let mut c = k.figure(f);
    let slides = f.slides.iter().map(|s| slide(k, s)).collect();
    let all: Vec<CHung> = f.hung.iter().map(|h| hung(k, h)).collect();
    c.slides = k.list(slides);
    let l = k.list(all);
    c.hung = List { p: l.p.cast(), n: l.n, cap: l.cap };
    c
}
fn b(x: f32) -> u32 { x.to_bits() }
fn told_lap(l: &Lap) -> String { format!("{} {} {:?} {:?} {:?} {:?}", l.up, l.low, vs(&l.over), vs(&l.pts), l.give.map(b), l.from.map(b3)) }
fn ctold_lap(l: &CLap) -> String { format!("{} {} {:?} {:?} {:?} {:?}", l.up, l.low, vs(l.over.get()), vs(l.pts.get()), l.give.map(b), l.has_from.then(|| b3(l.from))) }
fn w(w: &[(u16, f32)]) -> Vec<(u16, u32)> { w.iter().map(|x| (x.0, b(x.1))).collect() }
fn cw(w: &Shares) -> Vec<(u16, u32)> { w.get().iter().map(|x| (x.bone, b(x.by))).collect() }
fn told(f: &Figure) -> Vec<String> {
    let mut o: Vec<String> = f.joints.iter().map(|j| format!("{} {:?} {:?}", j.name, j.parent.unwrap_or(usize::MAX), bits(&trs(&j.rest)))).collect();
    o.extend(f.slides.iter().map(|s| format!("{} {:?} {} {:?} {:?}", s.joint, s.of, b(s.share), s.laps.iter().map(told_lap).collect::<Vec<_>>(), s.soft.iter().map(|s| (b3(s.at), b3(s.out), b(s.room), w(&s.on))).collect::<Vec<_>>())));
    o.extend(f.hung.iter().map(told_hung));
    o
}
fn told_hung(h: &Hung) -> String { format!("{} {} {:?} {:?}", h.base, h.over, h.leaves.iter().map(|l| (l.joint, b3(l.axis), b3(l.low), vs(&l.inner), b(l.most), b3(l.lap))).collect::<Vec<_>>(), h.laps.iter().map(|l| (told_lap(&l.0), b3(l.1))).collect::<Vec<_>>()) }
fn ctold_hung(h: &CHung) -> String { format!("{} {} {:?} {:?}", h.base, h.over, h.leaves.get().iter().map(|l| (l.joint, b3(l.axis), b3(l.low), vs(l.inner.get()), b(l.most), b3(l.lap))).collect::<Vec<_>>(), h.laps.get().iter().map(|l| (ctold_lap(&l.lap), b3(l.at))).collect::<Vec<_>>()) }
fn ctold(f: &CFigure) -> Vec<String> {
    let mut o: Vec<String> = f.joints.get().iter().map(|j| format!("{} {:?} {:?}", text(j.name), j.parent, bits(&j.rest))).collect();
    o.extend(f.slides.get().iter().map(|s| { let m = unsafe { &*s.more.cast::<CMore>() }; format!("{} {:?} {} {:?} {:?}", s.joint, s.of, b(s.share), m.laps.get().iter().map(ctold_lap).collect::<Vec<_>>(), m.soft.get().iter().map(|s| (b3(s.at), b3(s.out), b(s.room), cw(&s.on))).collect::<Vec<_>>()) }));
    let h: List<CHung> = List { p: f.hung.p.cast(), n: f.hung.n, cap: f.hung.cap };
    o.extend(h.get().iter().map(ctold_hung));
    o
}
fn bits(t: &CTrs) -> [u32; 10] { [t.t[0], t.t[1], t.t[2], t.r[0], t.r[1], t.r[2], t.r[3], t.s[0], t.s[1], t.s[2]].map(f32::to_bits) }
fn poses(what: &str, a: &[Vec<Trs>], c: &List<List<CTrs>>) -> usize {
    assert_eq!(a.len(), c.n, "{what}");
    for (i, (a, c)) in a.iter().zip(c.get()).enumerate() {
        assert_eq!(a.len(), c.n, "{what}: frame {i}");
        for (j, (a, c)) in a.iter().zip(c.get()).enumerate() { assert_eq!(bits(&trs(a)), bits(c), "{what}: frame {i}, bone {j}") }
    }
    a.iter().map(Vec::len).sum()
}
/// Its legs, its back and its feet bent this way and that, as few clips have them.
fn bent(f: &Figure, c: &Clip, r: &mut Rng) -> Clip {
    let mut c = c.clone();
    for (j, o) in f.joints.iter().enumerate() {
        let most = [("thigh_", 1.6f32), ("calf_", 1.8), ("ball_", 0.8), ("spine_", 0.25), ("pelvis", 0.5), ("lowerarm_", 1.5), ("foot_", 0.6)].iter().find(|x| o.name.starts_with(x.0)).map_or(0., |x| x.1);
        if most == 0. || r.f() < 0.3 { continue }
        let (way, by, pace) = (relay_mesh::math::unit(r.v()), most * r.s(), r.f() * 0.4);
        for (i, p) in c.frames.iter_mut().enumerate() { p[j].r = math::norm(math::qmul(p[j].r, math::axis(way, by * (i as f32 * pace).sin()))) }
    }
    if r.f() < 0.4 { c.looped = !c.looped }
    if r.f() < 0.3 { let n = f.joints.len() - r.below(6); c.frames.iter_mut().for_each(|p| p.truncate(n)) }
    c
}
pub fn moved(what: &str, f: &Figure, r: &mut Rng, times: &mut [f64; 2]) -> usize {
    let (mut k, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let cf = armed(&mut k, f);
    assert_eq!(harness::lames(f).into_iter().map(u8::from).collect::<Vec<_>>(), unsafe { harness_lames(m, &cf) }.get(), "{what}: lames");
    let rest = relay_art::rig::globals(&f.joints, &f.rest());
    let cr = k.pose(&rest);
    for c in &f.clips { for i in 0..3 {
        let mut a = if i == 0 { c.clone() } else { bent(f, c, r) };
        let mut cc = k.clip(&a);
        cc.frames = lent(m, cc.frames);
        for i in 0..cc.frames.n { unsafe { let p = &mut *cc.frames.p.add(i); *p = lent(m, *p) } }
        let t = std::time::Instant::now();
        relay_art::threads::apart(threads() as usize, || harness::drive(f, &mut a));
        times[0] += t.elapsed().as_secs_f64();
        let t = std::time::Instant::now();
        unsafe { harness_drive(m, &cf, &mut cc, threads()) }
        times[1] += t.elapsed().as_secs_f64();
        n += poses(&format!("{what}: {} {i}", a.name), &a.frames, &cc.frames);
        // Seen as it came out, and with a bone or two put wrong.
        for turn in 0..2 {
            let g: Vec<Vec<Trs>> = a.frames.iter().map(|p| relay_art::rig::globals(&f.joints, p)).collect();
            let mut g = g;
            if turn > 0 { for p in g.iter_mut().step_by(3) { let j = f.joints.len() - 1 - r.below(12.min(f.joints.len())); p[j].r = math::norm(math::qmul(p[j].r, math::axis([1., 0., 0.], r.s()))) } }
            let cg = g.iter().map(|p| k.pose(p)).collect();
            let (x, y) = (harness::strays(f, &a, &g, &rest), unsafe { harness_strays(m, &cf, &cc, k.list(cg), cr, threads()) });
            assert_eq!(x.iter().map(|w| (w.check.to_string(), w.message.clone(), w.fix.clone(), w.of.clone(), w.severity == relay_art::check::Severity::Error)).collect::<Vec<_>>(), y.get().iter().map(|w| (text(w.check), text(w.message), text(w.fix), w.of.get().iter().map(|t| text(*t)).collect(), w.error)).collect::<Vec<_>>(), "{what}: strays");
            n += x.len() + 1;
        }
    } }
    n
}
pub fn frames(k: &mut Keep, f: &[Frame]) -> List<CFrame> {
    let v = f.iter().map(|f| CFrame { top: f.top, sides: f.sides, low: f.low, inner: k.list(f.inner.clone()), rows: k.list(f.rows.clone()), over: k.list(f.over.clone()), under: k.list(f.under.clone()), off: f.off, skin: gives(k, &f.skin) }).collect();
    k.list(v)
}
#[repr(C)] #[derive(Clone, Copy)] struct Said { p: *const u8, n: usize }
#[repr(C)] pub struct Way { name: *const u8, is: u32, how: u32, size: usize, rest: [usize; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMade { mesh: CMesh, light: CMesh, has_light: bool, lames: List<Shares>, rim: List<V3>, outer: List<[V3; 3]>, through: f32, through_at: V3, frames: List<CFrame> }
#[repr(C)] #[derive(Clone, Copy)] struct CStraps { mesh: CMesh, other: List<[usize; 2]> }
#[repr(C)] #[derive(Clone, Copy)] struct Skins { p: *const F, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct PlaceAsk { of: *mut c_void, look: extern "C" fn(*mut c_void, M, Text, *mut [f64; 3], *mut [f64; 3], *mut Text) -> bool }
#[repr(C)] #[derive(Clone, Copy)] struct PlateAsk { near: [*const c_void; 2], place: *const PlaceAsk }
extern "C" {
    fn recipe_read(m: M, way: *const Way, from: Said, out: *mut c_void) -> bool;
    fn recipe_way_RPlateRecipe() -> *const Way;
    fn plate_place(m: M, f: F, g: List<CTrs>, s: Text, ask: *const PlateAsk, threads: u32, out: *mut V3, why: *mut Text) -> bool;
    fn plate_all(m: M, plates: List<u8>, f: F, g: List<CTrs>, skins: Skins, worn: *const [Skins; 2], slots: *const [u32; 2], few: bool, ask: *const PlateAsk, threads: u32, out: *mut List<CMade>, which: *mut usize, why: *mut Text) -> bool;
    fn plate_held(m: M, of: List<f32>, lames: List<Shares>) -> List<Shares>;
    fn strap_make(m: M, p: *const c_void, made: *const CMade, plates: *const (Text, *const CMade), many: usize, gorget: bool, under: List<[V3; 3]>, k: f32, mats: *const [u32; 2], threads: u32, out: *mut CStraps) -> bool;
}
extern "C" fn look(of: *mut c_void, _: M, place: Text, from: *mut [f64; 3], way: *mut [f64; 3], why: *mut Text) -> bool {
    let f = unsafe { &*of.cast::<Figure>() };
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    match relay_art::star_lines::look(&relay_art::rig::mount::bones(f, &g), &text(place)) { Ok(a) => { unsafe { *from = [a[0], a[1], a[2]]; *way = [a[3], a[4], a[5]] }; true } Err(e) => { unsafe { *why = std::ffi::CString::new(e.to_string()).unwrap().into_raw() }; false } }
}
/// Plates in C, read from the words the Rust prints of them; and how many bytes one is.
fn recipes(m: M, l: &[PlateRecipe]) -> (List<u8>, usize) {
    let way = unsafe { recipe_way_RPlateRecipe() };
    let size = unsafe { (*way).size };
    let room = Box::leak(vec![0u128; 1 + size * l.len() / 16].into_boxed_slice()).as_mut_ptr().cast::<u8>();
    for (i, p) in l.iter().enumerate() {
        let t: &'static str = Box::leak(format!("{p:?}").into_boxed_str());
        assert!(unsafe { recipe_read(m, way, Said { p: t.as_ptr(), n: t.len() }, room.add(i * size).cast()) }, "not read: {t}");
    }
    (List { p: room, n: l.len(), cap: l.len() }, size)
}
fn same_frames(what: &str, a: &[Frame], c: &List<CFrame>) -> usize {
    assert_eq!(a.len(), c.n, "{what}: frames");
    let mut n = 0;
    for (i, (a, c)) in a.iter().zip(c.get()).enumerate() {
        let all = |f: &Frame| -> Vec<V3> { f.top.iter().chain(&f.sides).chain([&f.low]).copied().collect() };
        assert_eq!(vs(&all(a)), vs(&c.top.iter().chain(&c.sides).chain([&c.low]).copied().collect::<Vec<_>>()), "{what}: frame {i}");
        assert_eq!((vs(&a.inner), vs(&a.over), vs(&a.under), b(a.off)), (vs(c.inner.get()), vs(c.over.get()), vs(c.under.get()), b(c.off)), "{what}: frame {i}");
        assert_eq!(a.rows.iter().map(|r| vs(r)).collect::<Vec<_>>(), c.rows.get().iter().map(|r| vs(r)).collect::<Vec<_>>(), "{what}: rows {i}");
        n += same_weights(what, &a.skin, &c.skin) + a.inner.len() + a.over.len() + a.under.len();
    }
    n
}
/// The plates of a figure over what it wears, and the straps of them. `few`: with a game's make of each.
pub fn plated(what: &str, plates: &[PlateRecipe], f: &Figure, skins: &[&Figure], worn: [&[Option<Figure>]; 2], few: bool, times: &mut [f64; 2]) -> usize {
    let r = relay_art::recipe::FigureRecipe { plates: plates.to_vec(), ..Default::default() };
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let slots: Vec<(u32, u32)> = (0..plates.len() as u32).map(|i| (i % 5, (i + 1) % 3)).collect();
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let t = std::time::Instant::now();
    let x = relay_art::threads::apart(threads() as usize, || plates::made(&r, f, &g, skins, worn, &slots, few)).unwrap();
    times[0] += t.elapsed().as_secs_f64();
    let (cp, size) = recipes(m, plates);
    let (cf, cg) = (k.figure(f), k.pose(&g));
    let at = PlaceAsk { of: (f as *const Figure).cast_mut().cast(), look };
    let ask = PlateAsk { near: [null(); 2], place: &at };
    let cskins: Vec<F> = skins.iter().map(|s| { let c = k.figure(s); k.one(c) }).collect();
    let cworn: Vec<Vec<F>> = worn.iter().map(|w| w.iter().map(|s| s.as_ref().map_or(null(), |s| { let c = k.figure(s); k.one(c) })).collect()).collect();
    let skins_of = |v: &Vec<F>| Skins { p: v.as_ptr(), n: v.len() };
    let (mut out, mut which, mut why): (List<CMade>, usize, Text) = (none(), 0, null());
    let slots2: Vec<[u32; 2]> = slots.iter().map(|s| [s.0, s.1]).collect();
    let t = std::time::Instant::now();
    let ok = unsafe { plate_all(m, cp, &cf, cg, skins_of(&cskins), &[skins_of(&cworn[0]), skins_of(&cworn[1])], slots2.as_ptr(), few, &ask, threads(), &mut out, &mut which, &mut why) };
    times[1] += t.elapsed().as_secs_f64();
    let x = match x { Err((i, e)) => { assert!(!ok, "{what}: only the Rust says {e}"); let e = e.split("; did you mean").next().unwrap(); assert_eq!((i, e), (which, text(why).as_str()), "{what}"); return 1 } Ok(x) => x };
    assert!(ok, "{what}: only the C says {}", text(why));
    let mut n = 0;
    assert_eq!(x.len(), out.n);
    for (p, (a, c)) in plates.iter().zip(x.iter().zip(out.get())) {
        let what = format!("{what}: {}", p.name);
        super::mesh::same(&what, &a.mesh, &super::mesh::take(&c.mesh));
        assert_eq!(a.light.is_some(), c.has_light, "{what}");
        if let Some(l) = &a.light { super::mesh::same(&format!("{what}, light"), l, &super::mesh::take(&c.light)); n += l.faces() }
        assert_eq!((vs(&a.rim), b(a.through.0), b3(a.through.1)), (vs(c.rim.get()), b(c.through), b3(c.through_at)), "{what}");
        let tri = |l: &[[V3; 3]]| l.iter().flat_map(|t| t.map(b3)).collect::<Vec<_>>();
        assert!(tri(&a.outer) == tri(c.outer.get()), "{what}: outer");
        n += a.mesh.faces() + a.outer.len() + same_weights(&what, &a.lames, &c.lames) + same_frames(&what, &a.frames, &c.frames);
        let of = a.mesh.f32s(relay_art::forge::sheet::HANG).unwrap();
        n += same_weights(&what, &relay_art::rig::plate::held(of, &a.lames), &unsafe { plate_held(m, k.list(of.to_vec()), c.lames) });
    }
    // And their straps, each over those before it.
    for (i, p) in plates.iter().enumerate().filter(|(_, p)| p.helm.is_none()) {
        let near: Vec<[V3; 3]> = skins.iter().copied().chain(worn[0].iter().flatten()).flat_map(|u| u.mesh.tris().map(|t| t.map(|v| u.mesh.positions[v as usize])).collect::<Vec<_>>()).collect();
        let before: Vec<(&str, &plate::Made)> = (0..i).map(|o| (plates[o].name.as_str(), &x[o])).collect();
        let cb: Vec<(Text, *const CMade)> = (0..i).map(|o| (k.text(&plates[o].name), &out.get()[o] as *const CMade)).collect();
        let size_of = if i % 2 == 0 { 1. } else { 1.1 };
        let gorget = plates.iter().any(|p| p.name == "gorget") && i % 3 > 0;
        let a = relay_art::rig::strap::make(p, &x[i], &before, gorget, near.clone(), size_of, [7, 8]);
        let mut c: CStraps = unsafe { std::mem::zeroed() };
        let is = unsafe { strap_make(m, cp.p.add(i * size).cast(), &out.get()[i], cb.as_ptr(), i, gorget, k.list(near), size_of, &[7, 8], threads(), &mut c) };
        assert_eq!(a.is_some(), is, "{what}: straps of {}", p.name);
        if let Some(a) = a {
            super::mesh::same(&format!("{what}: straps of {}", p.name), &a.mesh, &super::mesh::take(&c.mesh));
            assert_eq!(a.other.iter().map(|o| [o.0, o.1]).collect::<Vec<_>>(), c.other.get(), "{what}: straps of {}", p.name);
            n += a.mesh.faces();
        }
    }
    n
}
/// A plate with other numbers than anybody asks for.
pub fn odd(p: &PlateRecipe, r: &mut Rng) -> PlateRecipe {
    let mut p = p.clone();
    for _ in 0..1 + r.below(4) {
        let x = r.f() as f64;
        match r.below(24) {
            0 => p.arc = 60. + 300. * x, 1 => p.stiff = x * 1.2, 2 => p.lames = r.below(6) as u32, 3 => p.flutes = r.below(9) as u32, 4 => p.flute = x * 0.006,
            5 => p.keel = x * 0.02, 6 => p.bulge = x * 0.03, 7 => p.full = x, 8 => p.flare = [x * 0.03, -x * 0.01], 9 => p.dome = [x * 0.02, 0.01],
            10 => p.border = x * 0.02, 11 => p.step = x * 0.002, 12 => p.cusp = x * 0.02, 13 => p.wing = [x * 0.05, x * 0.04, x * 0.02], 14 => p.yoke = x * 0.7,
            15 => p.cap = x * 80., 16 => p.round = x * 0.05, 17 => p.rivets = r.below(12) as u32, 18 => p.head = ["dome", "flat", "rose"][r.below(3)].into(), 19 => p.lap = x * 0.6,
            20 => { p.every = !p.every; p.roped = x } 21 => p.hang = !p.hang, 22 => p.holes = (0..r.below(4)).map(|_| [r.s() as f64 * 0.6, 0.2 + 0.6 * r.f() as f64, 0.02 + 0.05 * r.f() as f64, 0.02 + 0.05 * r.f() as f64]).collect(),
            _ => { p.top = (0..r.below(5)).map(|_| r.s() as f64 * 0.02).collect(); p.low = (0..r.below(5)).map(|_| r.s() as f64 * 0.02).collect(); p.wide = (0..r.below(5)).map(|_| 0.6 + 0.4 * r.f() as f64).collect() }
        }
    }
    p.fine = p.fine.max(0.006);
    p.straps = Some(relay_art::recipe::Strapped { mat: "Leather".into(), many: r.below(4) as u32, alone: r.below(2) == 0 });
    p
}
/// Places in words, right ones and wrong ones.
pub fn places(f: &Figure, r: &mut Rng, times: usize) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let (cf, cg) = (k.figure(f), k.pose(&g));
    let at = PlaceAsk { of: (f as *const Figure).cast_mut().cast(), look };
    let ask = PlateAsk { near: [null(); 2], place: &at };
    let mut right = 0;
    for _ in 0..times {
        let mut s = match r.below(12) { 0 => "elbow".to_string(), 1 => String::new(), _ => f.joints[r.below(f.joints.len())].name.clone() };
        if r.f() < 0.6 { s += [":0.5", ":-.3", ":1", ":", ":x", ": .5", ":1e-1", ":.5 ", ":0", ":+.5", ":inf"][r.below(11)] }
        if r.f() < 0.4 { s += ["+0,0,.02", "+.1, -.2 ,0", "+1,2", "+", "+0,0,0,0", "+a,1,2,3", "+0,,1,2", "+1;2;3"][r.below(8)] }
        if r.f() < 0.03 { s += ["@30", "@x", "@"][r.below(3)] }
        if r.f() < 0.03 { s.insert(0, ['"', 'é', ' ', '\\'][r.below(4)]) }
        let x = plate::place(f, &g, &s);
        let (mut out, mut why) = ([0f32; 3], null());
        let ok = unsafe { plate_place(m, &cf, cg, k.text(&s), &ask, 1, &mut out, &mut why) };
        match x { Ok(p) => { assert!(ok, "{s}: {}", text(why)); assert_eq!(b3(p), b3(out), "{s}"); right += 1 } Err(e) => {
            assert!(!ok, "{s}: only the Rust says {e}");
            // Round a bone it is `look` that answers, here the Rust's, with the name that is nearest; the C's own words are without it.
            let e = if s.contains('@') { &e[..] } else { e.split("; did you mean").next().unwrap() };
            assert_eq!(e, text(why), "{s}")
        } }
    }
    println!("{right} of {times} places are right");
    times
}
/// The plates of a recipe put on a body: made by the Rust, their bones by both; and made-up shares of their lames.
pub fn put_on(what: &str, r: &relay_art::recipe::FigureRecipe, f: &Figure, rng: &mut Rng) -> usize {
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let slots = vec![(1, 2); r.plates.len()];
    let made = relay_art::rig::plates::made(r, f, &g, &[f], [&[], &[]], &slots, false).unwrap_or_else(|e| panic!("{what}: {e:?}"));
    let mut n = 0;
    for turn in 0..6 {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let mut a = f.clone();
        let mut c = lent_figure(m, &armed(&mut k, f));
        let mut last: Option<usize> = None;
        for (p, made) in r.plates.iter().zip(&made) {
            let mut lames = made.lames.clone();
            if turn > 0 { for l in &mut lames { if rng.f() < 0.5 { let j = rng.below(f.joints.len()); let u = f.joints[j].parent.unwrap_or(0); *l = vec![(u as u16, rng.f()), (j as u16, rng.f()), (rng.below(f.joints.len()) as u16, 0.2 * rng.f())]; if rng.f() < 0.2 { l.truncate(1) } } } }
            let hang = if turn > 2 && rng.f() < 0.3 { !p.hang } else { p.hang } && !lames.is_empty() && !made.frames.is_empty();
            let mut fr = made.frames.clone();
            if turn > 0 && rng.f() < 0.4 { for x in &mut fr { let v: Vec<Vec<(u16, f32)>> = x.inner.iter().map(|_| vec![(rng.below(f.joints.len()) as u16, rng.f()), (rng.below(f.joints.len()) as u16, rng.f())]).collect(); x.skin = v } }
            let (cl, cr, name) = (gives(&mut k, &lames), frames(&mut k, &fr), k.text(&p.name));
            let on = last.filter(|_| rng.f() < 0.6);
            let x = harness::add_to(&mut a, &p.name, &lames, &fr, hang, on);
            let y = unsafe { harness_add_to(m, &mut c, name, cl, cr, hang, on.unwrap_or(usize::MAX)) };
            n += same_weights(&format!("{what}: {}", p.name), &x, &y);
            if hang { last = Some(a.joints.len() - 1) }
            if let (Some(l), Some(fr), true) = (x.last(), fr.last(), rng.f() < 0.7) {
                let o = &made.outer;
                let shift = relay_mesh::math::mul(rng.v(), 0.02);
                let outer: Vec<[V3; 3]> = o.iter().map(|t| t.map(|p| relay_mesh::math::add(p, shift))).collect();
                let low = rng.below(a.joints.len());
                harness::over_edge(&mut a, l[0].0 as usize, fr, low, &outer);
                let cr = frames(&mut k, std::slice::from_ref(fr));
                unsafe { harness_over_edge(m, &mut c, l[0].0 as usize, cr.p, low, k.list(outer)) }
            }
        }
        // And a pouch from a belt.
        let j = a.joints.len() - 1;
        let (at, side) = (rng.v(), relay_mesh::math::unit(rng.v()));
        let pts: Vec<V3> = (0..rng.below(400)).map(|_| { let p = rng.v(); relay_mesh::math::add(at, [p[0] * 0.1, p[1] * 0.1, p[2] * 0.2 - 0.1]) }).collect();
        let up = rng.below(j);
        let x = harness::plumb(&mut a.joints, j, up, at, side, &pts);
        let y = unsafe { harness_plumb(m, c.joints, j, up, f3(at), f3(side), k.list(pts)) };
        assert_eq!(told_hung(&x), ctold_hung(&y), "{what}: plumb");
        let (x, y) = (told(&a), ctold(&c));
        for (x, y) in x.iter().zip(&y) { assert_eq!(x, y, "{what} {turn}") }
        assert_eq!(x.len(), y.len());
        n += x.iter().map(|x| x.len() / 10).sum::<usize>();
    }
    n
}

// ---- lap.c and mend.c
#[repr(C)] #[derive(Clone, Copy)] struct Laid { clip: usize, frames: List<List<CTrs>> }
#[repr(C)] #[derive(Clone, Copy)] struct CMended { shapes: List<CMorph>, lods: List<List<CMorph>>, amounts: List<List<List<f32>>>, gone: List<List<u32>> }
type Flexed = (Vec<Morph>, Vec<Vec<Vec<f32>>>);
struct Knows<'a> { k: Keep, flexed: &'a Flexed, whole: Vec<Figure>, at: usize }
#[repr(C)] struct MendAsk { of: *mut c_void, flexed: extern "C" fn(*mut c_void, M, F, *mut List<CMorph>, *mut List<List<List<f32>>>), never: extern "C" fn(*mut c_void, M, F, List<CClip>) -> List<u32> }
extern "C" {
    fn lap_flat(m: M, f: F, rest: List<CTrs>, frames: List<List<CTrs>>, arms: *const [usize; 3], many: usize, much: *const [List<f32>; 2]);
    fn lap_on_thighs(m: M, f: F, rest: List<CTrs>, frames: List<List<CTrs>>, arms: *const [usize; 3], many: usize, much: *const [List<f32>; 2], fell: bool, fps: f32, threads: u32);
    fn lap_calm(m: M, frames: List<List<CTrs>>, arms: *const [usize; 3], many: usize, held: *const [List<f32>; 2], most: f32);
    fn lap_lies(f: F) -> bool;
    fn lap_swung(m: M, f: F, threads: u32) -> List<Laid>;
    fn mend_of(m: M, f: F, lods: *const CFigure, n: usize, ask: *const MendAsk) -> CMended;
    fn mend_onto(m: M, d: *const CMended, f: *mut CFigure, lods: *mut CFigure, n: usize);
    fn mend_for(m: M, d: *const CMended, f: F, lods: *const CFigure, n: usize, ask: *const MendAsk) -> CMended;
    fn mend_takes(d: *const CMended) -> bool;
}
/// Hands on the thighs of a body whose clips say so, and of the same with made-up amounts and poses.
pub fn laps(what: &str, f: &Figure, r: &mut Rng, times: &mut [f64; 2]) -> usize {
    let (mut k, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let cf = armed(&mut k, f);
    let rest = relay_art::rig::globals(&f.joints, &f.rest());
    let cr = k.pose(&rest);
    let find = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
    let arms = [["upperarm_l", "lowerarm_l", "hand_l"].map(find), ["upperarm_r", "lowerarm_r", "hand_r"].map(find)];
    assert_eq!(lap::lies(f), unsafe { lap_lies(&cf) });
    for (i, c) in f.clips.iter().enumerate() { for turn in 0..3 {
        let says = c.lap.len() == c.frames.len() && turn == 0;
        let mut a = if turn < 2 { c.frames.clone() } else { bent(f, c, r).frames };
        a.iter_mut().for_each(|p| if p.len() < f.joints.len() { p.extend(f.rest()[p.len()..].iter().cloned()) });
        let much: [Vec<f32>; 2] = if says { [0, 1].map(|k| c.lap.iter().map(|x| x[k]).collect()) } else { let (from, long) = (r.f() * 0.6, 0.2 + r.f()); [0, 1].map(|_| (0..a.len()).map(|i| ((i as f32 / a.len() as f32 - from) / long * 3.).clamp(0., 1.)).collect()) };
        let cm = [k.list(much[0].clone()), k.list(much[1].clone())];
        let mut run = |name: &str, x: &mut dyn FnMut(&mut Vec<Vec<Trs>>), y: &mut dyn FnMut(List<List<CTrs>>)| {
            let v = a.iter().map(|p| k.pose(p)).collect();
            let cl = k.list(v);
            let was = a.clone();
            let t = std::time::Instant::now();
            x(&mut a);
            times[0] += t.elapsed().as_secs_f64();
            let t = std::time::Instant::now();
            y(cl);
            times[1] += t.elapsed().as_secs_f64();
            poses(&format!("{what}: {} {i} {turn} {name}", c.name), &a, &cl);
            n += was.iter().zip(&a).flat_map(|(x, y)| x.iter().zip(y)).filter(|(x, y)| bits(&trs(x)) != bits(&trs(y))).count();
        };
        let fell = turn == 1;
        run("thighs", &mut |a| { relay_art::threads::apart(threads() as usize, || lap::on_thighs(f, &rest, a, &arms, &much, fell, c.fps)).unwrap() }, &mut |c2| unsafe { lap_on_thighs(m, &cf, cr, c2, arms.as_ptr(), 2, &cm, fell, c.fps, threads()) });
        run("calm", &mut |a| lap::calm(a, &arms, &much, 2.), &mut |c| unsafe { lap_calm(m, c, arms.as_ptr(), 2, &cm, 2.) });
        run("flat", &mut |a| lap::flat(f, &rest, a, &arms, much.clone()), &mut |c| unsafe { lap_flat(m, &cf, cr, c, arms.as_ptr(), 2, &cm) });
    } }
    let mut a = f.clone();
    lap::swung(f).onto(&mut a);
    for l in unsafe { lap_swung(m, &cf, threads()) }.get() { n += poses(&format!("{what}: laid"), &a.clips[l.clip].frames, &l.frames); a.clips[l.clip].frames = f.clips[l.clip].frames.clone() }
    for (a, b) in a.clips.iter().zip(&f.clips) { assert!(a.frames.iter().flatten().zip(b.frames.iter().flatten()).all(|(a, b)| bits(&trs(a)) == bits(&trs(b))), "{what}: only the Rust lays {}", a.name) }
    super::swings::stays(what, f, &cf);
    n
}
extern "C" fn flexed(of: *mut c_void, _: M, _: F, shapes: *mut List<CMorph>, amounts: *mut List<List<List<f32>>>) {
    let w = unsafe { &mut *of.cast::<Knows>() };
    let v = w.flexed.1.iter().map(|c| { let l = c.iter().map(|a| w.k.list(a.clone())).collect(); w.k.list(l) }).collect();
    unsafe { *shapes = w.k.morphs(&w.flexed.0); *amounts = w.k.list(v) }
}
/// The Rust's answer for the figure it had at that turn; that the C asks of the same one is seen.
extern "C" fn never(of: *mut c_void, _: M, f: F, clips: List<CClip>) -> List<u32> {
    let w = unsafe { &mut *of.cast::<Knows>() };
    let (a, f) = (&w.whole[w.at % w.whole.len()], unsafe { &*f });
    super::mesh::same("what is asked of `never`", &a.mesh, &super::mesh::take(&f.mesh));
    same_morphs("what is asked of `never`", &a.morphs, &f.morphs);
    assert_eq!(w.whole[0].clips.len(), clips.n);
    for (a, c) in w.whole[0].clips.iter().zip(clips.get()) { same_amounts(&a.morphs, &c.morphs) }
    w.at += 1;
    let l = relay_art::rig::hide::never(a, &w.whole[0].clips).into_iter().map(|x| x as u32).collect();
    w.k.list(l)
}
fn same_amounts(a: &[Vec<f32>], c: &List<List<f32>>) { assert_eq!(a.iter().map(|x| x.iter().map(|x| b(*x)).collect::<Vec<_>>()).collect::<Vec<_>>(), c.get().iter().map(|x| x.get().iter().map(|x| b(*x)).collect::<Vec<_>>()).collect::<Vec<_>>()) }
fn same_morphs(what: &str, a: &[Morph], c: &List<CMorph>) -> usize {
    assert_eq!(a.len(), c.n, "{what}: morphs");
    for (a, c) in a.iter().zip(c.get()) { assert!(a.name == text(c.name) && a.moves.iter().map(|(v, d)| (*v, b3(*d))).eq(c.moves.get().iter().map(|x| (x.v, b3(x.by)))), "{what}: {}", a.name) }
    a.iter().map(|m| m.moves.len()).sum()
}
/// The shapes and what is cut away put on a figure and its sparser versions, as the Rust has them.
pub fn mended(what: &str, f: &Figure, lods: &[Figure]) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let bent = relay_art::rig::flex::flexed(f, &[]);
    let d = mend::mend(f, &[], lods);
    // Who is asked what is never seen of them: the figure with its shapes on, then each sparser one.
    let hollow = mend::mend(f, &[], &[]);
    let (mut a, mut al) = (f.clone(), lods.to_vec());
    d.onto(&mut a, &mut al);
    let (mut x, mut xl) = (f.clone(), lods.to_vec());
    x.morphs.extend(bent.0.iter().cloned());
    for (c, a) in x.clips.iter_mut().zip(&bent.1) { if bent.0.is_empty() { continue } if c.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] } c.morphs.iter_mut().zip(a).for_each(|(m, a)| m.extend(a)) }
    for (l, a) in xl.iter_mut().zip(&al) {
        // Before its faces went: the shapes by all of its points.
        l.morphs.extend(bent.0.iter().map(|s| { let at: std::collections::HashMap<[u32; 3], u32> = f.mesh.positions.iter().enumerate().map(|(i, p)| (b3(*p), i as u32)).collect(); let d: std::collections::HashMap<u32, V3> = s.moves.iter().copied().collect(); Morph { name: s.name.clone(), moves: l.mesh.positions.iter().enumerate().filter_map(|(i, p)| Some((i as u32, *d.get(at.get(&b3(*p))?)?))).collect() } }));
        assert_eq!(l.morphs.len(), a.morphs.len());
    }
    let mut knows = Knows { k: Keep::default(), flexed: &bent, whole: std::iter::once(x).chain(xl).collect(), at: 0 };
    let ask = MendAsk { of: (&mut knows as *mut Knows).cast(), flexed, never };
    let mut c = k.figure(f);
    let cl: Vec<CFigure> = lods.iter().map(|l| k.figure(l)).collect();
    let mut cl = lent(m, k.list(cl));
    let y = unsafe { mend_of(m, &c, cl.p, cl.n, &ask) };
    assert_eq!((d.takes(), hollow.takes()), (unsafe { mend_takes(&y) }, y.gone.get().first().is_some_and(|g| g.n > 0)), "{what}");
    // For the same versions again it is the same.
    knows.at = 1;
    let again = unsafe { mend_for(m, &y, &c, cl.p, cl.n, &ask) };
    assert_eq!(again.gone.get().iter().map(|g| g.get().to_vec()).collect::<Vec<_>>(), y.gone.get().iter().map(|g| g.get().to_vec()).collect::<Vec<_>>());
    unsafe { mend_onto(m, &y, &mut c, cl.p, cl.n) }
    let mut n = 0;
    for (i, (a, c)) in std::iter::once(&a).chain(&al).zip(std::iter::once(&c).chain(cl.get())).enumerate() {
        super::mesh::same(&format!("{what} {i}"), &a.mesh, &super::mesh::take(&c.mesh));
        super::swings::skins(what, a, &c.mesh, &c.skin);
        n += same_morphs(what, &a.morphs, &c.morphs) + a.skin.len();
    }
    for (a, c) in a.clips.iter().zip(c.clips.get()) { same_amounts(&a.morphs, &c.morphs); n += a.morphs.len() }
    println!("{what}: {} shapes, {} faces go of {}", bent.0.len(), f.mesh.faces() - a.mesh.faces(), f.mesh.faces());
    n
}

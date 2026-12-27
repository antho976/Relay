//! What carries armour and what closes it: `c/dress/harness.c`, `strap.c` and `plate.c` beside their files of `src/rig`.

use super::both::{give, gives, same_weights, threads, Shares, F, M};
use super::mesh::c::{List, Mem};
use super::mesh::b3;
use super::rigs::{none, text, trs, vs, CClip, CFigure, CJoint, CSlide, CTrs, Keep, RigFinding, Rng, Text};
use super::swings::{lent, lent_figure};
use relay_art::rig::{harness, harness::{Frame, Hung, Slide}, math, math::Trs, slip::Lap, Clip, Figure};
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::ptr::null;

#[repr(C)] #[derive(Clone, Copy)] pub struct CLap { up: usize, low: usize, over: List<V3>, pts: List<V3>, give: [f32; 2], has_from: bool, from: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CSoft { at: V3, out: V3, room: f32, on: Shares }
#[repr(C)] #[derive(Clone, Copy)] struct CMore { laps: List<CLap>, soft: List<CSoft> }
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
fn lap(k: &mut Keep, l: &Lap) -> CLap { CLap { up: l.up, low: l.low, over: k.list(l.over.clone()), pts: k.list(l.pts.clone()), give: l.give, has_from: l.from.is_some(), from: l.from.unwrap_or_default() } }
fn slide(k: &mut Keep, s: &Slide) -> CSlide {
    let laps = s.laps.iter().map(|l| lap(k, l)).collect();
    let soft = s.soft.iter().map(|s| CSoft { at: s.at, out: s.out, room: s.room, on: give(k, &s.on) }).collect();
    let more = CMore { laps: k.list(laps), soft: k.list(soft) };
    CSlide { joint: s.joint, of: s.of, share: s.share, more: k.one(more).cast() }
}
fn hung(k: &mut Keep, h: &Hung) -> CHung {
    let leaves = h.leaves.iter().map(|l| CLeaf { joint: l.joint, axis: l.axis, low: l.low, inner: k.list(l.inner.clone()), most: l.most, lap: l.lap }).collect();
    let laps = h.laps.iter().map(|(l, at)| CLeafLap { lap: lap(k, l), at: *at }).collect();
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
#[allow(dead_code)] fn unused() -> (*const c_void, List<u8>) { (null(), none()) }

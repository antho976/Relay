//! `c/motion` beside `src/rig`: the same figures, words and numbers given to both, and each bit of what they say.
#![allow(clippy::type_complexity)]

pub use super::mesh::c::{Bvh as CBvh, List, Mem, V3f};
pub use super::mesh::{b, b3};
pub use super::rig::*;
pub use relay_art::recipe::Ease;
pub use relay_art::rig::{self, act, hand, manner, math, palm, slip, taken, math::Trs, Clip, Figure};
pub use relay_mesh::math::{add, len, mul, sub, unit, V3};
pub use std::ffi::{c_char, c_void};
pub use std::ptr::{null, null_mut};

pub type M = *mut Mem;
pub type P = List<CTrs>;
#[repr(C)] #[derive(Clone, Copy)] pub struct RText { pub p: *const c_char, pub n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct Opt<T> { pub is: bool, pub v: T }
#[repr(C)] #[derive(Clone, Copy)] pub struct D3o(pub [f64; 3]);      // c: D3
#[repr(C)] #[derive(Clone, Copy)] pub struct Key { pub t: f64, pub ease: u32, pub c: [f32; 7] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CManner {
    long: f64, stand: Opt<f64>, a: [f64; 8], narrow: Opt<f64>, b: [f64; 3], lands: Opt<f64>, c: [f64; 14], has_arms: bool, arms: [[f32; 4]; 2], palms: bool, load: f64, before: bool,
}
#[repr(C)] pub struct Cycle { pub style: [u8; 17], pub kind: [u8; 17], pub n: [f32; 7], pub at: List<[f32; 38]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Sway { pub c: *const Cycle, pub n: [f64; 3], pub zero: [f32; 38] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Row([f32; 38]);
#[repr(C)] #[derive(Clone, Copy)] pub struct Digits(pub [[f32; 5]; 5]);
#[repr(C)] #[derive(Clone, Copy)] pub struct Finger { pub is: bool, pub joints: List<usize>, pub at: List<V3>, pub flex: V3, pub skin: [List<u32>; 3], pub pad: List<u32>, pub thick: f32, pub rest: [f32; 5] }
#[repr(C)] #[derive(Clone, Copy)] pub struct SlotBy { pub slot: u8, pub by: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct HandPoint { pub p: V3, pub out: V3, pub by: [SlotBy; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHand { pub side: usize, pub joint: usize, pub rest: CTrs, pub ahead: V3, pub palm: V3, pub thumb: V3, pub long: f32, pub wide: f32, pub k: f32, pub digits: [Finger; 5], pub skin: List<HandPoint>, pub tris: List<[u32; 3]>, pub inside: List<u32>, pub together: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Moves(pub [CTrs; 16]);
#[repr(C)] #[derive(Clone, Copy)] pub struct Side { pub tree: CBvh, pub rim: List<u8> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHeld { pub palm: Opt<[f64; 3]>, pub fingers: Opt<[f64; 3]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Lap { pub up: usize, pub low: usize, pub over: List<V3>, pub pts: List<V3>, pub give: [f32; 2], pub has_from: bool, pub from: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Under { pub lap: *const Lap, pub tree: CBvh, pub about: V3, pub gap: f32, pub tucked: List<Tucked> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Tucked { pub i: usize, pub low: V3, pub down: V3, pub far: f32 }

extern "C" {
    pub fn recipe_read(m: M, way: *const c_void, from: RText, out: *mut c_void) -> bool;
    pub fn recipe_way_RWalk() -> *const c_void;
    pub fn member_bend(f: *const CFigure, p: P, limb: *const usize, to: V3f, pole: *const V3, by: f32, soft: f32);
    pub fn member_curl(f: *const CFigure, p: P, chain: List<usize>, to: V3f, by: f32);
    pub fn member_turned(f: *const CFigure, p: P, j: usize, to: CQuat, by: f32);
    pub fn member_give(rest: P, p: P, j: usize, q: CQuat);
    pub fn member_at(f: *const CFigure, p: P, j: usize) -> CTrs;
    pub fn member_knee_back(limb: *const usize, rest: P) -> bool;
    pub fn member_hinged(f: *const CFigure, rest: P, o: P, arm: *const usize, thumb: V3f, pole: V3f);
    pub fn member_along(k: List<Key>, wide: usize, t: f64, round: f64, out: *mut f32);
    pub fn manner_of(w: RText) -> CManner;
    pub fn manner_by(w: *const c_void, long: f64) -> CManner;
    pub fn taken_all(out: *mut *const Cycle) -> usize;
    pub fn taken_smooth(m: M, at: List<[f32; 38]>) -> List<[f32; 38]>;
    pub fn taken_between(at: List<[f32; 38]>, u: f64) -> Row;
    pub fn taken_at_pace(m: M, style: Text, kind: Text, pace: f64, out: *mut Cycle) -> bool;
    pub fn taken_sway(style: Text, from: f32, long: f64, slow: f64) -> Sway;
    pub fn taken_sway_at(s: *const Sway, t: f64) -> Row;
    pub fn fingers_of(m: M, f: *const CFigure, name: Text, but: List<u32>, out: *mut CHand, why: *mut Text) -> bool;
    pub fn fingers_side(name: Text) -> i32;
    pub fn fingers_has_fingers(h: *const CHand) -> bool;
    pub fn fingers_straight(h: *const CHand) -> bool;
    pub fn fingers_moves(h: *const CHand, d: *const Digits) -> Moves;
    pub fn fingers_point(h: *const CHand, i: usize, m: *const Moves) -> V3f;
    pub fn fingers_tip(h: *const CHand, k: usize, m: *const Moves, at: *mut V3, feels: *mut V3) -> bool;
    pub fn fingers_onto(h: *const CHand, f: *const CFigure, rest: P, p: P, d: *const Digits, by: *const f32);
    pub fn fingers_ready(name: Text, out: *mut Digits) -> bool;
    pub fn fingers_resting(m: M, f: *const CFigure) -> Digits;
    pub fn fingers_mix(a: *const Digits, b: *const Digits, x: f32) -> Digits;
    pub fn fingers_held_in(d: *mut Digits);
    pub fn side_hand(m: M, h: *const CHand, by: *const Moves, slots: u32, to: *const CTrs) -> Side;
    pub fn side_new(m: M, t: List<[V3; 3]>) -> Side;
    pub fn side_over(s: *const Side, p: V3f, d: V3f, above: f32, most: f32, out: *mut f32) -> bool;
    pub fn side_far(s: *const Side, p: V3f, most: f32, out: *mut f32) -> bool;
    pub fn palm_way(word: Text, fingers: bool, left: bool, out: *mut [f64; 3]) -> bool;
    pub fn palm_eased(h: *const CHeld, arm: V3f) -> CHeld;
    pub fn palm_held(m: M, f: *const CFigure, rest: P, now: *const CTrs, j: usize, h: *const CHeld, out: *mut CQuat, why: *mut Text) -> bool;
    pub fn slip_new(m: M, lap: *const Lap, about: V3f, out: *mut Under) -> bool;
    pub fn slip_beneath(m: M, over: List<V3>, from: V3f, places: List<V3>) -> List<V3>;
    pub fn slip_lacks(u: *const Under, now: *const CTrs, above: *const CTrs, low: *const CTrs, up: *const CTrs) -> f32;
    pub fn slip_settle(l: List<Under>, g: P, rest: P);
}
pub fn d(x: f64) -> u64 { x.to_bits() }
pub fn os(x: Option<f64>) -> Opt<f64> { Opt { is: x.is_some(), v: x.unwrap_or(0.) } }
/// What the Rust writes with `{:?}` read as the C's own struct; `room`: more bytes than it has.
pub fn read<T: std::fmt::Debug>(m: M, keep: &mut Keep, way: *const c_void, x: &T) -> *const c_void {
    let s = format!("{x:?}");
    let (n, t) = (s.len(), keep.text(&s));
    let p = keep.one([0u128; 512]).cast_mut().cast::<c_void>();
    assert!(unsafe { recipe_read(m, way, RText { p: t, n }, p) }, "the C reads no {s}");
    p
}
pub fn walk(m: M, keep: &mut Keep, w: &relay_art::recipe::Walk) -> *const c_void { read(m, keep, unsafe { recipe_way_RWalk() }, w) }

/// A pose turned about here and there.
pub fn stirred(f: &Figure, r: &mut Rng, much: f32) -> Vec<Trs> {
    f.rest().iter().map(|t| { let q = r.trs(); Trs { r: math::norm(math::qmul(math::slerp(math::STILL, q.r, much * r.f()), t.r)), ..*t } }).collect()
}
pub fn arms(f: &Figure) -> Vec<[usize; 3]> {
    (0..f.joints.len()).filter_map(|j| { let mid = f.joints[j].parent?; Some([f.joints[mid].parent?, mid, j]) }).collect()
}

pub fn limbs(what: &str, f: &Figure, r: &mut Rng) -> usize {
    let mut n = 0;
    let mut keep = Keep::default();
    let cf = keep.figure(f);
    let rest = rig::globals(&f.joints, &f.rest());
    let cr = keep.pose(&rest);
    let all = arms(f);
    if all.is_empty() { return 0 }
    for i in 0..600 {
        let p = stirred(f, r, if i % 5 == 0 { 0. } else { 0.4 });
        let l = all[r.below(all.len())];
        let g = rig::globals(&f.joints, &p);
        let long = len(sub(rest[l[0]].t, rest[l[1]].t)) + len(sub(rest[l[1]].t, rest[l[2]].t));
        let to = if i % 7 == 0 { g[l[2]].t } else { add(g[l[0]].t, mul(r.v(), long * 1.2)) };
        let pole = (i % 3 != 0).then(|| if i % 11 == 0 { g[l[0]].t } else { add(g[l[1]].t, r.v()) });
        let (by, soft) = ([1., 0., r.f(), 1.][i % 4], [0., 0.1, r.f() * 0.3][i % 3]);
        let mut what = format!("{what}: {:?} {i}", f.joints[l[2]].name);
        let mut same = |a: &[Trs], k: &P, w: &str| { n += 1; assert!(pose_bits(a) == c_bits(k), "{what}: {w}"); };
        let (mut a, k) = (p.clone(), keep.pose(&p));
        act::bend(f, &mut a, l, to, pole, by, soft);
        unsafe { member_bend(&cf, k, l.as_ptr(), V3f(to), pole.as_ref().map_or(null(), |p| p), by, soft) };
        same(&a, &k, "bend");
        let q = r.trs().r;
        act::turned_to(f, &mut a, l[1], q, by);
        unsafe { member_turned(&cf, k, l[1], CQuat(q), by) };
        same(&a, &k, "turned");
        act::give(&rest, &mut a, l[0], q);
        unsafe { member_give(cr, k, l[0], CQuat(q)) };
        same(&a, &k, "given");
        let (thumb, pole) = (if i % 9 == 0 { unit(sub(rest[l[1]].t, rest[l[0]].t)) } else { unit(r.v()) }, add(g[l[1]].t, r.v()));
        rig::elbow::hinged(f, &rest, &mut a, l, thumb, pole);
        unsafe { member_hinged(&cf, cr, k, l.as_ptr(), V3f(thumb), V3f(pole)) };
        same(&a, &k, "hinged");
        let mut chain = vec![l[2]];
        while let Some(p) = f.joints[*chain.last().unwrap()].parent { if chain.len() > 1 + i % 6 { break } chain.push(p) }
        act::curl(f, &mut a, &chain, to, by);
        let ch = keep.list(chain);
        unsafe { member_curl(&cf, k, ch, V3f(to), by) };
        same(&a, &k, "curl");
        what.clear();
        assert_eq!(bits(&trs(&rig::globals(&f.joints, &a)[l[2]])), bits(&unsafe { member_at(&cf, k, l[2]) }));
        assert_eq!(act::knee_back(l, &rest), unsafe { member_knee_back(l.as_ptr(), cr) });
    }
    n
}

pub fn ease(e: Ease) -> u32 { match e { Ease::Smooth => 0, Ease::Stop => 1, Ease::Linear => 2, Ease::Hold => 3, Ease::In => 4, Ease::Out => 5 } }
pub fn keyed(r: &mut Rng, times: usize) -> usize {
    let mut keep = Keep::default();
    let mut n = 0;
    for i in 0..times {
        let many = 1 + r.below(7);
        let mut t = -r.f() as f64;
        let mut own: Vec<(f64, [f32; 7], Ease)> = Vec::new();
        for _ in 0..many {
            if r.below(6) > 0 { t += r.f() as f64 }
            let v: [f32; 7] = std::array::from_fn(|_| if r.below(4) == 0 { 1. } else { r.s() * 50. });
            own.push((t, v, [Ease::Smooth, Ease::Stop, Ease::Linear, Ease::Hold, Ease::In, Ease::Out, Ease::Smooth, Ease::Smooth][r.below(8)]));
        }
        let round = (i % 2 == 0).then_some(if i % 20 == 0 { 0. } else { t + 1.5 }).filter(|l| *l > 0. || many == 1);
        let k = keep.list(own.iter().map(|k| Key { t: k.0, ease: ease(k.2), c: k.1 }).collect());
        for _ in 0..40 {
            let at = if r.below(4) == 0 { own[r.below(many)].0 } else { (r.s() * 6.) as f64 };
            let mut o = [0f32; 7];
            unsafe { member_along(k, 7, at, round.unwrap_or(-1.), o.as_mut_ptr()) };
            let a = act::along(&own, at, round);
            assert_eq!(a.map(b), o.map(b), "{own:?} at {at}, round {round:?}");
            n += 1;
        }
    }
    n
}

pub fn manner_bits(a: &manner::Manner) -> Vec<u64> {
    let o = |x: Option<f64>| x.map_or([0, 0], |x| [1, d(x)]);
    let mut v = vec![d(a.long)];
    v.extend(o(a.stand));
    v.extend([a.lift, a.bob, a.sway, a.twist, a.list, a.turn, a.roll, a.swing].map(d));
    v.extend(o(a.narrow));
    v.extend([a.crouch, a.strike, a.push].map(d));
    v.extend(o(a.lands));
    v.extend([a.toes, a.lean, a.hunch, a.tilt, a.nod, a.up, a.fore, a.out, a.fold, a.wrist, a.wander, a.look, a.fist, a.behind].map(d));
    v.extend(a.arms.unwrap_or_default().as_flattened().iter().map(|x| b(*x) as u64));
    v.extend([a.arms.is_some() as u64, a.palms as u64, d(a.load), a.before as u64]);
    v
}
pub fn c_manner_bits(a: &CManner) -> Vec<u64> {
    let o = |x: Opt<f64>| if x.is { [1, d(x.v)] } else { [0, 0] };
    let mut v = vec![d(a.long)];
    v.extend(o(a.stand)); v.extend(a.a.map(d)); v.extend(o(a.narrow)); v.extend(a.b.map(d)); v.extend(o(a.lands)); v.extend(a.c.map(d));
    v.extend(a.arms.as_flattened().iter().map(|x| b(*x) as u64));
    v.extend([a.has_arms as u64, a.palms as u64, d(a.load), a.before as u64]);
    v
}
pub fn manners(r: &mut Rng) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m = &mut *mem as M;
    for s in manner::STYLES.iter().chain(&["nothing", "Old", "ol"]) {
        let t = keep.text(s);
        assert_eq!(manner_bits(&manner::Manner::of(Some(s))), c_manner_bits(&unsafe { manner_of(RText { p: t, n: s.len() }) }), "{s}");
        for stance in [None, Some("carry"), Some("shoulder"), Some("guard")] { for load in [None, Some(0.), Some(12.), Some(r.f() as f64 * 200.)] {
            let w = relay_art::recipe::Walk { style: (*s != "nothing").then(|| s.to_string()), stance: stance.map(String::from), load, ..a_walk() };
            let c = walk(m, &mut keep, &w);
            let long = 0.4 + r.f() as f64;
            assert_eq!(manner_bits(&manner::Manner::by(&w, long)), c_manner_bits(&unsafe { manner_by(c, long) }), "{w:?}");
            n += 1;
        } }
    }
    n
}
/// As `c.walk(1.4)` with nothing said.
pub fn a_walk() -> relay_art::recipe::Walk {
    let src = "f = Figure(\"A\")\nf.human(tris=4000)\nc = f.clip(\"w\", loop=True)\nc.walk(1.4)\nf.done()\n";
    static W: std::sync::OnceLock<relay_art::recipe::Walk> = std::sync::OnceLock::new();
    W.get_or_init(|| {
        let r = relay_art::engine::Engine::default().recipe("w.star", src).unwrap();
        r.figures[0].clips[0].acts.iter().find_map(|a| if let relay_art::recipe::Act::Walk(w) = &a.0 { Some((**w).clone()) } else { None }).unwrap()
    }).clone()
}

pub fn row(a: &[f32]) -> Vec<u32> { fs(a) }
pub fn word(a: &[u8; 17]) -> String { a.iter().take_while(|x| **x > 0).map(|x| *x as char).collect() }
pub fn same_cycle(a: &taken::Cycle, k: &Cycle) {
    assert_eq!((a.style.as_str(), a.kind.as_str()), (word(&k.style).as_str(), word(&k.kind).as_str()));
    assert_eq!([a.pace, a.long, a.stand, a.apart, a.toes, a.low, a.seconds].map(b), k.n.map(b), "{} {}", a.style, a.kind);
    assert!(a.at.iter().map(|r| row(r)).eq(k.at.get().iter().map(|r| row(r))), "{} {}", a.style, a.kind);
}
pub fn recordings(r: &mut Rng) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m = &mut *mem as M;
    unsafe {
        let mut p = null();
        let many = taken_all(&mut p);
        let all = std::slice::from_raw_parts(p, many);
        assert_eq!(many, taken::all().len());
        for (a, k) in taken::all().iter().zip(all) {
            same_cycle(a, k);
            assert!(taken::smooth(&a.at).iter().map(|r| row(r)).eq(taken_smooth(m, k.at).get().iter().map(|r| row(r))), "smooth");
            for i in 0..60 { let u = if i < 10 { i as f64 / 8. } else { (r.s() * 3.) as f64 }; assert_eq!(row(&a.get(u)), row(&taken_between(k.at, u).0)); n += 1 }
        }
        for s in manner::STYLES { for kind in ["walk", "run", "back", "stand", "crawl"] {
            let (cs, ck) = (keep.text(s), keep.text(kind));
            for _ in 0..8 {
                let pace = r.f() as f64 * 2.;
                let mut k = Cycle { style: [0; 17], kind: [0; 17], n: [0.; 7], at: none() };
                let ok = taken_at_pace(m, cs, ck, pace, &mut k);
                match taken::at_pace(s, kind, pace) { Some(a) => { assert!(ok); same_cycle(&a, &k) } None => assert!(!ok) }
                let (from, long, slow) = (r.f(), 0.5 + r.f() as f64 * 12., 0.5 + r.f() as f64);
                let (a, k) = (taken::Sway::new(s, from, long, slow), taken_sway(cs, from, long, slow));
                for t in [0., 0.1, long * 0.2, r.f() as f64 * long, long, long + 0.1] { assert_eq!(row(&a.at(t)), row(&taken_sway_at(&k, t).0), "{s} sways at {t}"); n += 1 }
            }
        } }
    }
    n
}

pub fn digits(r: &mut Rng) -> hand::Digits { std::array::from_fn(|d| std::array::from_fn(|k| hand::LEAST[d][k] + (hand::MOST[d][k] - hand::LEAST[d][k]) * (r.f() * 1.4 - 0.2))) }
pub fn same_hand(what: &str, a: &hand::Hand, k: &CHand) {
    let us = |v: &[usize]| v.iter().map(|x| *x as u32).collect::<Vec<_>>();
    assert_eq!((a.side, a.joint, bits(&trs(&a.rest)), b3(a.ahead), b3(a.palm), b3(a.thumb), [a.long, a.wide, a.k].map(b)), (k.side, k.joint, bits(&k.rest), b3(k.ahead), b3(k.palm), b3(k.thumb), [k.long, k.wide, k.k].map(b)), "{what}");
    assert_eq!((a.skin.len(), &a.tris[..], a.together), (k.skin.n, k.tris.get(), k.together), "{what}: skin");
    for (i, (a, k)) in a.skin.iter().zip(k.skin.get()).enumerate() { assert_eq!((b3(a.p), b3(a.out), a.by.map(|x| (x.0, b(x.1)))), (b3(k.p), b3(k.out), k.by.map(|x| (x.slot, b(x.by)))), "{what}: point {i}") }
    assert_eq!(us(&a.inside), k.inside.get(), "{what}: inside");
    for (d, (a, k)) in a.digits.iter().zip(&k.digits).enumerate() {
        let Some(a) = a else { assert!(!k.is); continue };
        assert_eq!((&a.joints[..], vs(&a.at), b3(a.flex), us(&a.pad), b(a.thick), a.rest.map(b)), (k.joints.get(), vs(k.at.get()), b3(k.flex), k.pad.get().to_vec(), b(k.thick), k.rest.map(b)), "{what}: finger {d}");
        for (i, s) in a.skin.iter().enumerate() { assert_eq!(us(s), k.skin[i].get(), "{what}: finger {d}, skin {i}") }
    }
}
pub fn same_side(what: &str, a: &hand::Side, k: &Side, r: &mut Rng, mid: V3, wide: f32) -> usize {
    assert!(a.rim.iter().flatten().map(|x| *x as u8).eq(k.rim.get().iter().copied()), "{what}: rim");
    for i in 0..60 {
        let (p, d, most) = (add(mid, mul(r.v(), wide)), unit(r.v()), wide * r.f());
        let mut o = 0.;
        let ok = unsafe { side_far(k, V3f(p), most, &mut o) };
        assert_eq!(a.far(p, most).map(b), ok.then(|| b(o)), "{what}: far {i}");
        let ok = unsafe { side_over(k, V3f(p), V3f(d), wide * 0.3, most, &mut o) };
        assert_eq!(a.over(p, d, wide * 0.3, most).map(b), ok.then(|| b(o)), "{what}: over {i}");
    }
    120
}
pub fn hands(what: &str, f: &Figure, r: &mut Rng) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m = &mut *mem as M;
    let cf = keep.figure(f);
    let rest = rig::globals(&f.joints, &f.rest());
    let cr = keep.pose(&rest);
    unsafe {
        assert_eq!(hand::resting(f).unwrap().map(|x| x.map(b)), fingers_resting(m, &cf).0.map(|x| x.map(b)), "{what}: resting");
        for name in ["hand_l", "hand_r", "l", "LEFT", "Hand_R", "LeftHand", "mixamorig:RightHand", "foot_l", "hand", "\"", ""] {
            let not: Vec<u32> = (0..r.below(3)).map(|_| r.below(4) as u32).collect();
            let (t, cn) = (keep.text(name), keep.list(not.clone()));
            assert_eq!(hand::side_of(name).map_or(-1, |x| x as i32), fingers_side(t), "{name}");
            let (mut k, mut why) = (std::mem::zeroed::<CHand>(), null());
            let ok = fingers_of(m, &cf, t, cn, &mut k, &mut why);
            let h = match hand::Hand::of(f, name, &not) { Ok(h) => { assert!(ok, "{}", text(why)); h } Err(e) => { assert!(!ok); assert_eq!(e, text(why)); continue } };
            same_hand(&format!("{what}: {name}"), &h, &k);
            assert_eq!((h.has_fingers(), h.straight()), (fingers_has_fingers(&k), fingers_straight(&k)));
            for i in 0..12 {
                let ds = if i < 12 && i % 2 == 0 { hand::ready(hand::READY[r.below(12)]).unwrap() } else { digits(r) };
                let (a, c) = (h.moves(&ds), fingers_moves(&k, &Digits(ds)));
                assert!(a.iter().map(|t| bits(&trs(t))).eq(c.0.iter().map(bits)), "{what}: {name} moves");
                for q in 0..h.skin.len() { assert_eq!(b3(h.point(q, &a)), b3(fingers_point(&k, q, &c).0)) }
                for q in 0..5 { let (mut x, mut y) = ([0.; 3], [0.; 3]); let ok = fingers_tip(&k, q, &c, &mut x, &mut y); assert_eq!(h.tip(q, &a).map(|t| (b3(t.0), b3(t.1))), ok.then(|| (b3(x), b3(y)))) }
                let p = stirred(f, r, 0.3);
                let (mut pa, pk) = (p.clone(), keep.pose(&p));
                let by: [f32; 5] = std::array::from_fn(|_| [0., 1., r.f()][r.below(3)]);
                h.onto(f, &rest, &mut pa, &ds, |q| by[q]);
                fingers_onto(&k, &cf, cr, pk, &Digits(ds), by.as_ptr());
                assert!(pose_bits(&pa) == c_bits(&pk), "{what}: {name} laid on");
                n += 7 + h.skin.len();
                if i > 3 || h.skin.is_empty() { continue }
                let mask = r.next();
                n += same_side(what, &h.wall(&a, |s| mask >> s & 1 == 1), &side_hand(m, &k, &c, mask, null()), r, mul(h.ahead, h.long), h.long * 1.5);
                let to = r.trs();
                n += same_side(what, &h.wall_in(&a, &to), &side_hand(m, &k, &c, u32::MAX, &trs(&to)), r, to.point(mul(h.ahead, h.long)), h.long * 1.5);
            }
        }
        // Palms and fingers told by ways.
        for _ in 0..200 {
            let j = if r.below(3) == 0 { r.below(f.joints.len()) } else { f.joint(["hand_l", "hand_r"][r.below(2)]).unwrap_or(0) };
            let one = |r: &mut Rng, all: &[&str]| -> Option<[f64; 3]> { match r.below(4) { 0 => None, 1 => Some(r.v().map(|x| x as f64)), _ => palm::way(all[r.below(all.len())], all, r.below(2) == 0) } };
            let how = palm::Held { palm: one(r, &palm::PALMS), fingers: one(r, &palm::FINGERS) };
            let o3 = |x: Option<[f64; 3]>| Opt { is: x.is_some(), v: x.unwrap_or([0.; 3]) };
            let c = CHeld { palm: o3(how.palm), fingers: o3(how.fingers) };
            let arm = r.v();
            let (e, ce) = (palm::eased(&how, arm), palm_eased(&c, V3f(arm)));
            let said = |x: &CHeld| [x.palm, x.fingers].map(|x| x.is.then(|| x.v.map(d)));
            assert_eq!([e.palm, e.fingers].map(|x| x.map(|x| x.map(d))), said(&ce));
            let (now, mut q, mut why) = (r.trs(), CQuat([0.; 4]), null());
            let ok = palm_held(m, &cf, cr, &trs(&now), j, &c, &mut q, &mut why);
            match palm::held(f, &rest, &now, j, &how) { Ok(a) => { assert!(ok); assert_eq!(a.map(b), q.0.map(b), "{what}: {how:?}") } Err(e) => { assert!(!ok); assert_eq!(e, text(why)) } }
            n += 2;
        }
    }
    n
}
pub fn hand_words(r: &mut Rng) -> usize {
    let mut keep = Keep::default();
    for w in ["up", "down", "in", "out", "front", "back", "", "ups"] { for fingers in [false, true] { for left in [false, true] {
        let (t, mut o) = (keep.text(w), [0.; 3]);
        let ok = unsafe { palm_way(t, fingers, left, &mut o) };
        assert_eq!(palm::way(w, if fingers { &palm::FINGERS } else { &palm::PALMS }, left).map(|x| x.map(|x| x + 0.)), ok.then_some(o.map(|x| x + 0.)), "{w}");
    } } }
    for w in hand::READY.iter().chain(&["none", ""]) {
        let (t, mut o) = (keep.text(w), Digits([[0.; 5]; 5]));
        let ok = unsafe { fingers_ready(t, &mut o) };
        assert_eq!(hand::ready(w).map(|x| x.map(|x| x.map(b))), ok.then(|| o.0.map(|x| x.map(b))), "{w}");
        let (a, x) = (digits(r), r.f());
        if ok { assert_eq!(hand::mix(&o.0, &a, x).map(|x| x.map(b)), unsafe { fingers_mix(&o, &Digits(a), x) }.0.map(|x| x.map(b))) }
        let (mut a, mut k) = (a, Digits(a));
        hand::held_in(&mut a);
        unsafe { fingers_held_in(&mut k) };
        assert_eq!(a.map(|x| x.map(b)), k.0.map(|x| x.map(b)));
    }
    60
}

pub fn a_lap(r: &mut Rng, of: usize) -> slip::Lap {
    let [w, h] = slip::OVER;
    let (round, wide, back) = (0.1 + r.f() * 0.05, 1.5 + r.f() * 1.5, r.below(5) == 0);
    let on = |x: f32, y: f32, out: f32, deep: f32| { let a = (x - 0.5) * wide; [a.sin() * (round + out), y * 0.09 - deep, a.cos() * (round + out) * (1. - 0.1 * y)] };
    let over = (0..w * h).map(|k| on((k % w) as f32 / (w - 1) as f32, (k / w) as f32 / (h - 1) as f32, 0., 0.)).collect();
    let [uw, uh] = slip::UNDER;
    let many = if r.below(6) == 0 { 7 } else { uw * uh };
    let close = r.f() * 0.004 - 0.0005;
    let pts = (0..many).map(|k| on((k % uw) as f32 / (uw - 1) as f32, (k / uw) as f32 / (uh - 1) as f32, -close - r.f() * 0.001, 0.04)).collect();
    slip::Lap { up: of, low: of + 1, over, pts, give: [[0., 1.], [0.5, 0.5], [1., 0.], [0., 0.]][r.below(4)], from: back.then(|| mul(r.v(), 0.01)) }
}
pub fn slips(r: &mut Rng, times: usize) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m = &mut *mem as M;
    let mut moved = 0;
    for i in 0..times {
        let many = 1 + r.below(4);
        let mut laps: Vec<slip::Lap> = (0..many).map(|k| a_lap(r, k)).collect();
        laps.sort_by_key(|l| l.from.is_some());
        let rest: Vec<Trs> = (0..=many).map(|_| Trs { t: mul(r.v(), 0.02), r: if i % 2 == 0 { math::STILL } else { r.trs().r }, s: [1.; 3] }).collect();
        let g: Vec<Trs> = rest.iter().map(|t| { let q = math::slerp(math::STILL, r.trs().r, r.f() * 0.15); Trs { t: add(math::turn(q, t.t), mul(r.v(), 0.004)), r: math::norm(math::qmul(q, t.r)), s: [1.; 3] } }).collect();
        let about = mul(r.v(), 0.01);
        let (mut ua, mut uk) = (Vec::new(), Vec::new());
        for l in &laps {
            let c = Lap { up: l.up, low: l.low, over: keep.list(l.over.clone()), pts: keep.list(l.pts.clone()), give: l.give, has_from: l.from.is_some(), from: l.from.unwrap_or_default() };
            let c = keep.one(c);
            unsafe {
                let mut u = std::mem::zeroed();
                let ok = slip_new(m, c, V3f(about), &mut u);
                let a = slip::Under::new(l, about);
                assert_eq!(a.is_some(), ok, "{i}: lies so");
                let Some(a) = a else { continue };
                assert_eq!((b(a.gap), a.tucked.iter().map(|t| (t.0, b3(t.1), b3(t.2), b(t.3))).collect::<Vec<_>>()), (b(u.gap), u.tucked.get().iter().map(|t| (t.i, b3(t.low), b3(t.down), b(t.far))).collect()), "{i}: tucked");
                assert_eq!(b(a.lacks(&g[l.low], &g[l.up], [&rest[l.low], &rest[l.up]])), b(slip_lacks(&u, &trs(&g[l.low]), &trs(&g[l.up]), &trs(&rest[l.low]), &trs(&rest[l.up]))), "{i}: lacks");
                let places: Vec<V3> = (0..500).map(|_| mul(r.v(), 0.16)).collect();
                let cp = keep.list(places.clone());
                let from = l.from.unwrap_or(about);
                assert_eq!(vs(&slip::Under::beneath(&l.over, from, places.into_iter())), vs(slip_beneath(m, (*c).over, V3f(from), cp).get()), "{i}: beneath");
                ua.push(a);
                uk.push(u);
                n += 3;
            }
        }
        let (mut ga, gk, cr, ck) = (g.clone(), keep.pose(&g), keep.pose(&rest), keep.list(uk));
        slip::Under::settle(&ua, &mut ga, &rest);
        unsafe { slip_settle(ck, gk, cr) };
        assert!(pose_bits(&ga) == c_bits(&gk), "{i}: settled");
        moved += usize::from(pose_bits(&ga) != pose_bits(&g));
        n += 1;
    }
    assert!(moved * 2 > times, "only {moved} of {times} moved");
    n
}

// ---- whole walks
#[repr(C)] #[derive(Clone, Copy)] pub struct CShape { pub at: V3, pub ways: [V3; 3], pub half: [f32; 3], pub whole: bool, pub long: f32, pub ends: [f32; 2] }      // c: GripShape
#[repr(C)] #[derive(Clone, Copy)] pub struct COff { pub is: bool, pub off: [f32; 2] }      // c: GripOff
#[repr(C)] #[derive(Clone, Copy)] pub struct CGrip { pub kind: u32, pub digits: Digits, pub open: Digits, pub held: CTrs, pub shape: CShape, pub off: [COff; 5] }      // c: Grip
#[repr(C)] #[derive(Clone, Copy)] pub struct CHold { pub hand: *const CHand, pub digits: Digits, pub has_on: bool, pub grip: CGrip, pub joint: usize, pub follows: bool, pub name: Text, pub always: bool }      // c: Hold
#[repr(C)] #[derive(Clone, Copy)] pub struct StandAsk { pub of: *mut c_void, pub stand: extern "C" fn(*mut c_void, M, *const CFigure, Text, *mut P, *mut Text) -> bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct WalkHelp { pub near: NearAsk, pub stand: StandAsk, pub threads: u32 }
extern "C" {
    pub fn tread_lay(m: M, f: *const CFigure, c: *mut CClip, w: *const c_void, h: *const WalkHelp, why: *mut Text) -> bool;
    pub fn tread_stride(m: M, f: *const CFigure, w: *const c_void, near: NearAsk, out: *mut f64, why: *mut Text) -> bool;
}
pub fn c_hand(keep: &mut Keep, h: &hand::Hand) -> CHand {
    let ids = |keep: &mut Keep, v: &[usize]| keep.list(v.iter().map(|x| *x as u32).collect::<Vec<_>>());
    CHand {
        side: h.side, joint: h.joint, rest: trs(&h.rest), ahead: h.ahead, palm: h.palm, thumb: h.thumb, long: h.long, wide: h.wide, k: h.k,
        digits: std::array::from_fn(|k| match &h.digits[k] {
            None => Finger { is: false, joints: none(), at: none(), flex: [0.; 3], skin: [none(); 3], pad: none(), thick: 0., rest: [0.; 5] },
            Some(d) => Finger { is: true, joints: keep.list(d.joints.clone()), at: keep.list(d.at.clone()), flex: d.flex, skin: std::array::from_fn(|i| d.skin.get(i).map_or(none(), |v| ids(keep, v))), pad: ids(keep, &d.pad), thick: d.thick, rest: d.rest },
        }),
        skin: keep.list(h.skin.iter().map(|p| HandPoint { p: p.p, out: p.out, by: p.by.map(|x| SlotBy { slot: x.0, by: x.1 }) }).collect()), tris: keep.list(h.tris.clone()), inside: ids(keep, &h.inside), together: h.together,
    }
}
pub fn c_grip(g: &rig::grip::Grip) -> CGrip {
    let s = &g.shape;
    CGrip { kind: g.kind as u32, digits: Digits(g.digits), open: Digits(g.open), held: trs(&g.held), shape: CShape { at: s.at, ways: s.ways, half: s.half, whole: s.whole, long: s.long, ends: s.ends }, off: g.off.map(|o| COff { is: o.is_some(), off: o.unwrap_or_default() }) }
}
/// A figure with all that a clip's making reads of it: what its hands hold too.
pub fn body(keep: &mut Keep, f: &Figure) -> CFigure {
    let mut c = keep.figure(f);
    let all: Vec<*const CHold> = f.holds.iter().map(|h| {
        let hand = c_hand(keep, &h.hand);
        let on = h.on.as_ref();
        let c = CHold {
            hand: keep.one(hand), digits: Digits(h.digits), has_on: on.is_some(), grip: on.map_or(unsafe { std::mem::zeroed() }, |o| c_grip(&o.grip)), joint: on.map_or(0, |o| o.joint), follows: on.is_some_and(|o| o.follows),
            name: on.map_or(null(), |o| keep.text(&o.name)), always: h.always,
        };
        keep.one(c)
    }).collect();
    let l = keep.list(all);
    c.holds = List { p: l.p.cast(), n: l.n, cap: l.cap };
    c
}
/// What the C asks for that is not in it: names near one, and how the Rust stands.
pub struct Helped<'a> { pub f: &'a Figure, pub keep: Keep }
pub extern "C" fn near(of: *mut c_void, name: Text, names: *const Text, n: usize) -> Text {
    let names: Vec<String> = (0..n).map(|i| text(unsafe { *names.add(i) })).collect();
    relay_art::nearest(&text(name), &names.iter().map(String::as_str).collect::<Vec<_>>()).map_or(null(), |s| unsafe { &mut *of.cast::<Helped<'_>>() }.keep.text(s))
}
pub extern "C" fn stand(of: *mut c_void, _: M, _: *const CFigure, s: Text, out: *mut P, why: *mut Text) -> bool {
    use rig::acting::{play, Play, What};
    let h = unsafe { &mut *of.cast::<Helped<'_>>() };
    let mut c = Clip { fps: 30., frames: vec![h.f.rest()], ..Clip::default() };
    match play(h.f, &mut c, &[Play { what: What::Stance, kind: text(s), seconds: Some(0.1), ..Default::default() }], true, false, None) {
        Ok(_) => { unsafe { *out = h.keep.pose(&c.frames[0]) }; true }
        Err(e) => { unsafe { *why = h.keep.text(&e) }; false }
    }
}
impl Helped<'_> {
    pub fn help(&mut self, threads: u32) -> WalkHelp { let of = (&raw mut *self).cast(); WalkHelp { near: NearAsk { of, near: Some(near) }, stand: StandAsk { of, stand }, threads } }
}
pub fn same_roam(what: &str, a: &rig::roam::Roamed, k: &CRoamed) {
    let mut keep = Keep::default();
    let a = keep.clip(&Clip { roam: a.clone(), ..Clip::default() }).roam;
    let said = |r: &CRoamed| (r.under, r.slope.map(b), b3(r.goes), r.has, if r.has[0] { b(r.water) } else { 0 }, if r.has[2] { b(r.stands) } else { 0 }, if r.has[3] { b(r.pit) } else { 0 }, if r.has[1] { b3(r.edge) } else { [0; 3] }, r.away.get().to_vec(), r.borne.get().iter().map(|x| (b(x.from), b(x.to), x.by)).collect::<Vec<_>>(), r.grips.get().iter().map(|x| (x.limb, b(x.from), b(x.to))).collect::<Vec<_>>());
    assert_eq!(said(&a), said(k), "{what}: the ground");
}
pub fn some<T>(r: &mut Rng, one: usize, x: T) -> Option<T> { (r.below(one) == 0).then_some(x) }
/// A walk of any kind.
pub fn any_walk(f: &Figure, r: &mut Rng, long: f64) -> relay_art::recipe::Walk {
    let four = f.joint("forefoot_l").is_some();
    let pace = [0.12, 0.3, 0.45, 0.6, 0.8, 1.1, 1.5, 2.2][r.below(if four { 8 } else { 7 })] * (0.9 + 0.2 * r.f() as f64);
    let x = |r: &mut Rng, a: f64, b: f64| a + (b - a) * r.f() as f64;
    let mut w = relay_art::recipe::Walk { speed: pace * (9.81 * long).sqrt(), cycles: 1 + r.below(2) as u32, ..a_walk() };
    if r.below(3) > 0 { w.style = Some(manner::STYLES[r.below(manner::STYLES.len())].into()) }
    if r.below(3) == 0 { w.stance = Some(["relaxed", "attention", "sword", "two_handed", "shield", "fists", "aim", "hips", "crossed", "carry", "crouch", "bow", "shoulder"][r.below(13)].into()) }
    if r.below(3) == 0 { w.way = [90., 180., -90., 45., -135., 30., 135., 77.][r.below(8)] }
    if r.below(3) == 0 { w.slope = [[10., 0.], [-12., 0.], [0., 8.], [20., 5.], [-25., -6.]][r.below(5)] }
    w.load = { let v = [2., 12., 30., 70.][r.below(4)]; some(r, 6, v) };
    w.stand = { let v = x(r, 0.3, 0.7); some(r, 12, v) };
    w.lift = { let v = x(r, 0., 0.3) * long; some(r, 10, v) };
    w.bob = { let v = x(r, 0., 0.05) * long; some(r, 10, v) };
    w.sway = { let v = x(r, 0., 0.05) * long; some(r, 10, v) };
    w.twist = { let v = x(r, 0., 12.); some(r, 10, v) };
    w.swing = { let v = x(r, 0., 45.); some(r, 10, v) };
    w.lean = { let v = x(r, -5., 15.); some(r, 10, v) };
    if r.below(8) == 0 { w.narrow = x(r, 0.3, 1.2) }
    if r.below(8) == 0 { w.crouch = x(r, 0., 0.12) * long }
    w.travel = r.below(2) == 0;
    if r.below(20) == 0 { w.legs = vec![("foot_l".into(), 0.), (if r.below(3) == 0 { "foot_x" } else { "foot_r" }.into(), 0.4)] }
    w
}
pub fn walks(what: &str, f: &Figure, r: &mut Rng, times: usize) -> [usize; 3] { walks_of(what, f, r, times, &any_walk) }
/// A beast on its hind legs alone, and those of other names than a person's: a stance is then laid on simple legs (`lay_stance` of c/motion/gaits.c).
pub fn on_guard(what: &str, f: &Figure, r: &mut Rng, times: usize) -> [usize; 3] {
    let mut f = f.clone();
    for j in &mut f.joints { if j.name.starts_with("calf_") { j.name = j.name.replace("calf_", "strut_") } }
    walks_of(what, &f, r, times, &|f, r, long| relay_art::recipe::Walk { legs: vec![("foot_l".into(), 0.), ("foot_r".into(), 0.5)], stance: Some("guard".into()), speed: (0.12 + 0.2 * r.f() as f64) * (9.81 * long).sqrt(), cycles: 2, ..any_walk(f, r, long) })
}
fn walks_of(what: &str, f: &Figure, r: &mut Rng, times: usize, some: &dyn Fn(&Figure, &mut Rng, f64) -> relay_art::recipe::Walk) -> [usize; 3] {
    let mut keep = Keep::default();
    let cf = body(&mut keep, f);
    let long = relay_art::rig::act::gait(f, &a_walk()).map_or(0.9, |g| g.2);
    let (mut fine, mut refused, mut frames) = (0, 0, 0);
    for i in 0..times {
        let w = some(f, r, long);
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut helped = Helped { f, keep: Keep::default() };
        let help = helped.help(1 + (i % 2) as u32);
        let cw = walk(m, &mut keep, &w);
        let said = format!("{what}: {i}: {w:?}");
        let (mut out, mut why) = (0., null());
        let ok = unsafe { tread_stride(m, &cf, cw, help.near, &mut out, &mut why) };
        let far = match act::stride(f, &w) { Ok(x) => { assert!(ok, "{said}: {}", text(why)); assert_eq!(d(x), d(out), "{said}: stride {x} {out}"); x } Err(e) => { assert!(!ok); assert_eq!(e, text(why), "{said}"); refused += 1; continue } };
        let seconds = (far / w.speed) * w.cycles as f64 * if r.below(10) == 0 { 1.3 } else { 1. };
        let fps = [30f32, 24., 60.][r.below(3)];
        let n = ((seconds * fps as f64).round() as usize).max(2) + 1;
        let mut a = Clip { fps, looped: r.below(4) > 0, frames: vec![f.rest(); n], ..Clip::default() };
        let mut c = keep.clip(&a);
        let ok = unsafe { tread_lay(m, &cf, &mut c, cw, &help, &mut why) };
        match act::walk(f, &mut a, &w) {
            Ok(()) => { assert!(ok, "{said}: {}", text(why)); same_clip(&said, &a, &c); same_roam(&said, &a.roam, &c.roam); assert_eq!(a.did.len(), c.did.n, "{said}"); fine += 1; frames += n }
            Err(e) => { assert!(!ok, "{said}: {e}"); assert_eq!(e, text(why), "{said}"); refused += 1 }
        }
    }
    [fine, refused, frames]
}

// ---- what stands round, ground that is no floor, feet put right
#[repr(C)] #[derive(Clone, Copy)] pub struct CStage { pub floored: bool, pub floor: f32, pub things: List<*const c_void>, pub loose: List<usize> }
#[repr(C)] #[derive(Clone, Copy)] pub struct COffAt { pub far: f32, pub out: V3, pub of: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLand { pub tilt: CQuat, pub scene: bool, pub things: List<*const c_void>, pub floored: bool, pub floor: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLay { pub at: V3, pub tilt: CQuat }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHeight { pub sloped: bool, pub scene: bool, pub back: CQuat, pub over: CLand }
#[repr(C)] #[derive(Clone, Copy)] pub struct Elsewhere { pub of: *const c_void, pub to: extern "C" fn(*const c_void, V3f) -> V3f }
#[repr(C)] #[derive(Clone, Copy)] pub struct OnAsk { pub of: *const c_void, pub on: Option<extern "C" fn(*const c_void, usize) -> f32> }
extern "C" {
    pub fn stage_put(m: M, s: *mut CStage, name: Text, mesh: *const super::mesh::c::CMesh, made: bool);
    pub fn stage_moved(m: M, s: *mut CStage, to: Elsewhere, over: bool);
    pub fn stage_cut(m: M, s: *mut CStage, at: V3f, to: Elsewhere);
    pub fn stage_name(s: *const CStage, of: usize) -> Text;
    pub fn stage_from(s: *const CStage, of: usize, p: V3f, most: f32, o: *mut COffAt) -> bool;
    pub fn stage_under(s: *const CStage, of: usize, p: V3f, z: *mut f32) -> bool;
    pub fn stage_off(s: *const CStage, p: V3f, most: f32, o: *mut COffAt) -> bool;
    pub fn ground_scene(m: M, s: *const CStage, names: List<RText>, near: NearAsk, out: *mut CLand, why: *mut Text) -> bool;
    pub fn ground_high(g: *const CLand, x: f32, y: f32, top: f32, out: *mut f32) -> bool;
    pub fn ground_lay(m: M, g: *const CLand, at: V3f, yaw: CQuat, sole: List<V3>, near: f32, step: f32, goes: bool) -> CLay;
    pub fn ground_height(m: M, r: *const CRoamed, s: *const CStage) -> CHeight;
    pub fn ground_flatten(h: *const c_void, p: V3f) -> V3f;
    pub fn sole_hold(m: M, f: *const CFigure, c: *mut CClip, stands: List<Stand>, way: V3f);
    pub fn sole_helpers(m: M, f: *const CFigure, c: *mut CClip);
    pub fn sole_eased(m: M, v: List<V3>, wide: usize) -> List<V3>;
    pub fn clear_over(f: *const CFigure, c: *mut CClip, line: *const usize, but: usize, on: OnAsk);
    pub fn clear_sunk(m: M, f: *const CFigure, p: List<P>, hand: usize, threads: u32, far: *mut f32, when: *mut usize, bone: *mut usize) -> bool;
}
pub fn at_of(k: &CStage) -> CStage { *k }
/// What stands about: boxes that lie so and so, a hill, a sheet and one with nothing in it.
pub fn things(r: &mut Rng, wide: f32) -> Vec<(String, relay_mesh::Mesh, bool)> {
    use relay_mesh::Mesh;
    let mut out = Vec::new();
    for i in 0..1 + r.below(5) {
        let t = Trs { t: [r.s() * wide, r.s() * wide, r.f() * 0.2 * wide], ..r.trs() };
        let q = if r.below(2) == 0 { math::axis([0., 0., 1.], r.s() * 3.) } else { math::slerp(math::STILL, t.r, 0.15) };
        let half = [0.1 + r.f() * wide * 0.5, 0.1 + r.f() * wide * 0.5, 0.02 + r.f() * 0.1 * wide];
        let mut m = match r.below(5) {
            0 => { let n = 12u32; Mesh::from_triangles((0..=n).flat_map(|a| (0..=n).map(move |b| (a, b))).map(|(a, b)| { let (x, y) = (a as f32 / n as f32 * 2. - 1., b as f32 / n as f32 * 2. - 1.); [x * half[0] * 2., y * half[1] * 2., half[2] * ((x * 3.).sin() * (y * 2.).cos()) + r.f() * 0.004] }).collect(), &(0..n).flat_map(|a| (0..n).flat_map(move |b| { let i = a * (n + 1) + b; [[i, i + n + 1, i + 1], [i + 1, i + n + 1, i + n + 2]] })).collect::<Vec<_>>()) }
            _ => relay_mesh::Mesh::from_faces((0..8u32).map(|k| std::array::from_fn(|a| if k >> a & 1 == 1 { half[a] } else { -half[a] })).collect(), &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]),
        };
        m.positions = std::sync::Arc::new(m.positions.iter().map(|p| add(math::turn(q, *p), t.t)).collect());
        out.push((format!("thing {i}"), m, r.below(3) == 0));
    }
    if r.below(3) == 0 { out.push(("nothing".into(), Mesh::new(), false)) }
    out
}
pub fn stages(keep: &mut Keep, m: M, r: &mut Rng, wide: f32) -> (rig::stage::Stage, *mut CStage) {
    let (mut a, mut k) = (rig::stage::Stage::default(), CStage { floored: true, floor: 0., things: none(), loose: none() });
    if r.below(4) == 0 { a.floor = some(r, 2, -0.05); k.floored = a.floor.is_some(); k.floor = a.floor.unwrap_or(0.) }
    for (name, mesh, made) in things(r, wide) {
        if made { a.make(name.clone(), mesh.clone()) } else { a.put(name.clone(), mesh.clone()) }
        let (t, g) = (keep.text(&name), keep.mesh(&mesh));
        unsafe { stage_put(m, &mut k, t, &g, made) };
    }
    if r.below(4) == 0 { a.loose = vec![1]; k.loose = keep.list(vec![1usize]) }
    (a, keep.one(k).cast_mut())
}
pub extern "C" fn shifted(_: *const c_void, p: V3f) -> V3f { V3f(shift(p.0)) }
pub fn shift(p: V3) -> V3 { [p[0] * 0.9 + 0.1, -p[1], p[2] - 0.03] }
pub fn same_stage(what: &str, a: &rig::stage::Stage, k: *const CStage, r: &mut Rng, wide: f32) -> usize {
    let s = at_of(unsafe { &*k });
    assert_eq!((a.floor.map(b), a.things.len(), &a.loose[..]), (s.floored.then(|| b(s.floor)), s.things.n, s.loose.get()), "{what}");
    let far = |o: Option<rig::stage::Off>| o.map(|o| (b(o.far), b3(o.out), o.of));
    for i in 0..60 {
        let p = [r.s() * wide * 1.5, r.s() * wide * 1.5, r.s() * wide * 0.5 + 0.2];
        // On a corner and an edge too.
        let p = if i % 5 == 0 && !a.things.is_empty() { let t = &a.things[r.below(a.things.len())]; let q = t.mesh.positions[r.below(t.mesh.positions.len())]; if i % 10 == 0 { q } else { add(q, mul(r.v(), 0.01)) } } else { p };
        let most = [0.01, 0.1, 1., 3.][r.below(4)];
        let mut o = COffAt { far: 0., out: [0.; 3], of: 0 };
        for of in 0..=a.things.len() + 1 {
            let ok = unsafe { stage_from(k, of, V3f(p), most, &mut o) };
            assert_eq!(far(a.from(of, p, most)), ok.then(|| (b(o.far), b3(o.out), o.of)), "{what}: {of} from {p:?}");
            let mut z = 0.;
            let ok = unsafe { stage_under(k, of, V3f(p), &mut z) };
            assert_eq!(a.under(of, p).map(b), ok.then(|| b(z)), "{what}: {of} under {p:?}");
            assert_eq!(a.name(of), text(unsafe { stage_name(k, of) }));
        }
        let ok = unsafe { stage_off(k, V3f(p), most, &mut o) };
        assert_eq!(far(a.off(p, most)), ok.then(|| (b(o.far), b3(o.out), o.of)), "{what}: off {p:?}");
    }
    60 * (2 + a.things.len())
}
pub fn grounds(f: &Figure, r: &mut Rng, times: usize) -> usize {
    use rig::roam::ground::{Ground, Height, Under};
    let mut n = 0;
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let (mut a, k) = stages(&mut keep, m, r, 1.);
        n += same_stage(&format!("{i}"), &a, k, r, 1.);
        let mut helped = Helped { f, keep: Keep::default() };
        let near = helped.help(1).near;
        let names: Vec<String> = (0..r.below(3)).map(|_| format!("thing {}", r.below(6))).collect();
        let cn = names.iter().map(|s| RText { p: keep.text(s), n: s.len() }).collect();
        let (cn, mut land, mut why) = (keep.list(cn), unsafe { std::mem::zeroed::<CLand>() }, null());
        let ok = unsafe { ground_scene(m, k, cn, near, &mut land, &mut why) };
        match Ground::scene(&a, &names) {
            Err(e) => { assert!(!ok); assert_eq!(e, text(why)) }
            Ok(g) => {
                assert!(ok);
                for _ in 0..40 {
                    let (x, y, top, mut z) = (r.s() * 1.5, r.s() * 1.5, r.f(), 0.);
                    let ok = unsafe { ground_high(&land, x, y, top, &mut z) };
                    assert_eq!(g.high(x, y, top).map(b), ok.then(|| b(z)));
                    let sole: Vec<V3> = (0..[9, 2, 20][r.below(3)]).map(|_| [r.s() * 0.05, r.s() * 0.13 - 0.05, 0.]).collect();
                    let cs = keep.list(sole.clone());
                    let (at, yaw, near, step, goes) = ([x, y, 0.], math::axis([0., 0., 1.], r.s() * 3.), r.f() * 0.4, 0.5 + r.f(), r.below(2) == 0);
                    let (l, c) = (g.lay(at, yaw, &sole, near, step, goes), unsafe { ground_lay(m, &land, V3f(at), CQuat(yaw), cs, near, step, goes) });
                    assert_eq!((b3(l.at), l.tilt.map(b)), (b3(c.at), c.tilt.0.map(b)), "{i}: laid");
                    n += 2;
                }
            }
        }
        let under = [None, Some(Under::Scene), Some(Under::Slope([r.s() * 0.4, r.s() * 0.2]))][r.below(3)];
        let cr = keep.clip(&Clip { roam: rig::roam::Roamed { under, ..Default::default() }, ..Clip::default() }).roam;
        let (h, ch) = (Height::of(under, &a), unsafe { ground_height(m, &cr, k) });
        assert_eq!(h.is_flat(), !ch.sloped && !ch.scene);
        for _ in 0..50 { let p = [r.s() * 1.5, r.s() * 1.5, r.s()]; assert_eq!(b3(h.flat(p)), b3(unsafe { ground_flatten((&raw const ch).cast(), V3f(p)) }.0), "{i}: flat"); n += 1 }
        let to = Elsewhere { of: null(), to: shifted };
        let over = r.below(2) == 0;
        a.moved(shift, over);
        unsafe { stage_moved(m, k, to, over) };
        n += same_stage(&format!("{i}: moved"), &a, k, r, 1.);
        let t = r.below(a.things.len());
        let at = a.things.get(t).map_or([0.; 3], |t| { let p = &t.mesh.positions; let s = p.iter().fold([0.; 3], |s, q| add(s, *q)); mul(s, 1. / p.len() as f32) });
        let at = [at[0], at[1], a.under(t + 1, [at[0], at[1], 5.]).unwrap_or(0.) + [0., 0.0015, 0.0025][r.below(3)]];
        a.cut(at, shift);
        unsafe { stage_cut(m, k, V3f(at), to) };
        n += same_stage(&format!("{i}: cut"), &a, k, r, 1.);
    }
    n
}
pub extern "C" fn half_on(_: *const c_void, i: usize) -> f32 { on(i) }
pub fn on(i: usize) -> f32 { [1., 1., 0.6, 0., 1.][i / 7 % 5] }
/// Feet that slide put right, helper bones, hands over what stands there, a hand in the body.
pub fn feet(what: &str, f: &Figure, r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    let mut own = f.clone();
    for name in ["foot_l", "foot_r", "hand_l", "hand_r"] { if own.joint(name).is_some() { let t = r.trs(); let parent = Some(r.below(own.joints.len())); own.joints.push(rig::Joint { name: format!("ik_{name}"), parent, rest: Trs { s: [1.; 3], ..t } }) } }
    let long = relay_art::rig::act::gait(f, &a_walk()).map_or(0.9, |g| g.2);
    for i in 0..times {
        let f = if i % 3 == 0 { &own } else { f };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let what = format!("{what}: {i}");
        let mut a = Clip { fps: 30., looped: r.below(2) == 0, frames: vec![f.rest(); 20 + r.below(20)], ..Clip::default() };
        let w = relay_art::recipe::Walk { speed: 1.2 * long, travel: r.below(2) == 0, ..a_walk() };
        if act::walk(f, &mut a, &w).is_err() { continue }
        // Put a little wrong, all of it evenly over the clip.
        let (turned, last) = (r.trs().r, a.frames.len() - 1);
        for (k, p) in a.frames.iter_mut().enumerate() { let u = (k as f32 / last as f32 * std::f32::consts::TAU).sin() * 0.05; let j = 1 + r.below(2) % (p.len() - 1); p[j].r = math::norm(math::qmul(math::slerp(math::STILL, turned, u.abs()), p[j].r)); p[1].t[2] += u * 0.2 }
        let c0 = keep.clip(&a);
        let (stands, way) = rig::motion::stands(f, &a, r.below(2) == 0);
        let high = r.below(2) == 0;
        let stands: Vec<_> = stands.into_iter().map(|s| rig::feet::Stand { high: if high { (0..a.frames.len()).map(|_| r.f() * 0.05).collect() } else { s.high }, ..s }).collect();
        let cs = stands.iter().map(|s| Stand { foot: s.foot, runs: keep.list(s.runs.iter().map(|r| [r.0, r.1]).collect()), high: keep.list(s.high.clone()) }).collect();
        let (cs, mut c) = (keep.list(cs), c0);
        rig::feet::hold(f, &mut a, &stands, way);
        unsafe { sole_hold(m, &cf, &mut c, cs, V3f(way)) };
        same_clip(&format!("{what}: held"), &a, &c);
        rig::feet::helpers(f, &mut a);
        unsafe { sole_helpers(m, &cf, &mut c) };
        same_clip(&format!("{what}: helpers"), &a, &c);
        let v: Vec<V3> = (0..1 + r.below(30)).map(|_| r.v()).collect();
        let wide = r.below(9);
        let cv = keep.list(v.clone());
        assert_eq!(vs(&rig::feet::eased(&v, wide)), vs(unsafe { sole_eased(m, cv, wide) }.get()), "{what}: eased");
        let (s, k) = stages(&mut keep, m, r, 0.7);
        a.stage = s;
        c.stage = k.cast_const().cast();
        let l = arms(f);
        let hands: Vec<[usize; 3]> = l.iter().copied().filter(|l| ["hand_l", "hand_r", "forefoot_l", "forefoot_r"].contains(&f.joints[l[2]].name.as_str())).collect();
        for l in &hands {
            let but = some(r, 2, r.0 as usize % 3);
            rig::acting::clear::over(f, &mut a, *l, but, on);
            unsafe { clear_over(&cf, &mut c, l.as_ptr(), but.unwrap_or(usize::MAX), OnAsk { of: null(), on: Some(half_on) }) };
            same_clip(&format!("{what}: over"), &a, &c);
            // Brought into the body.
            for p in &mut a.frames { let g = rig::globals(&f.joints, p); let t = g[1].t; act::bend(f, p, *l, add(t, mul(r.v(), 0.1)), None, 1., 0.) }
            let c2 = keep.clip(&a);
            let (mut far, mut when, mut bone) = (0., 0, 0);
            let ok = unsafe { clear_sunk(m, &cf, c2.frames, l[2], 1 + (i % 2) as u32, &mut far, &mut when, &mut bone) };
            assert_eq!(rig::acting::clear::sunk(f, &a.frames, l[2]).map(|x| (b(x.0), x.1, x.2)), ok.then(|| (b(far), when, bone)), "{what}: sunk");
            let s = c.stage;
            c = c2;
            c.stage = s;
            n += 2;
        }
        n += 3;
    }
    n
}

// ---- what is told of a clip
#[repr(C)] #[derive(Clone, Copy)] pub struct CJson { pub kind: u8, pub log: u8, pub n: usize, pub p: *const c_void }      // c: Json
#[repr(C)] #[derive(Clone, Copy)] pub struct CJsonPair { pub key: *const u8, pub len: usize, pub is: CJson }      // c: JsonPair
pub fn json(j: &CJson) -> serde_json::Value {
    use serde_json::Value as V;
    unsafe {
        let t = |p: *const u8, n: usize| String::from_utf8(std::slice::from_raw_parts(p, n).to_vec()).unwrap();
        match j.kind {
            0 => V::Null, 1 => V::Bool(false), 2 => V::Bool(true),
            3 => serde_json::from_str(&t(j.p.cast(), j.n)).unwrap(),
            4 => V::String(if j.n == 0 { String::new() } else { t(j.p.cast(), j.n) }),
            5 => V::Array((0..j.n).map(|i| json(&*j.p.cast::<CJson>().add(i))).collect()),
            _ => V::Object((0..j.n).map(|i| { let p = &*j.p.cast::<CJsonPair>().add(i); (t(p.key, p.len), json(&p.is)) }).collect()),
        }
    }
}
pub fn json_give(keep: &mut Keep, v: &serde_json::Value) -> CJson {
    use serde_json::Value as V;
    let t = |keep: &mut Keep, kind: u8, s: String| { let n = s.len(); CJson { kind, log: 0, n, p: keep.text(&s).cast() } };
    match v {
        V::Null => CJson { kind: 0, log: 0, n: 0, p: null() }, V::Bool(x) => CJson { kind: 1 + *x as u8, log: 0, n: 0, p: null() },
        V::Number(x) => t(keep, 3, x.to_string()), V::String(s) => t(keep, 4, s.clone()),
        V::Array(a) => { let v = a.iter().map(|x| json_give(keep, x)).collect(); let l = keep.list(v); CJson { kind: 5, log: 0, n: l.n, p: l.p.cast_const().cast() } }
        V::Object(a) => { let v = a.iter().map(|(k, x)| CJsonPair { key: keep.text(k).cast(), len: k.len(), is: json_give(keep, x) }).collect(); let l = keep.list(v); CJson { kind: 6, log: 0, n: l.n, p: l.p.cast_const().cast() } }
    }
}
/// Told in the very same letters.
pub fn same_did(what: &str, a: &Clip, k: &CClip) {
    let l = List::<CJson> { p: k.did.p.cast(), n: k.did.n, cap: k.did.cap };
    assert_eq!(a.did.iter().map(|d| d.to_string()).collect::<Vec<_>>(), l.get().iter().map(|j| json(j).to_string()).collect::<Vec<_>>(), "{what}: told");
}

// ---- steps that turn, start, stop, follow a path
#[repr(C)] #[derive(Clone, Copy)] pub struct TurnPlan { pub walk: *const c_void, pub turn: f64, pub start: P, pub stop: P, pub ground: *const CLand }
extern "C" {
    pub fn turning_needed(w: *const c_void) -> bool;
    pub fn turning_beats(w: *const c_void) -> f64;
    pub fn turning_length(path: List<[f64; 2]>, out: *mut f64, why: *mut Text) -> bool;
    pub fn turning_standing(m: M, f: *const CFigure, w: *const c_void, h: *const WalkHelp, out: *mut P, why: *mut Text) -> bool;
    pub fn turning_go(m: M, f: *const CFigure, c: *mut CClip, p: *const TurnPlan, h: *const WalkHelp, why: *mut Text) -> bool;
    pub fn turning_heading(m: M, f: *const CFigure, c: *mut CClip, out: bool, why: *mut Text) -> bool;
}
pub fn turns(what: &str, f: &Figure, r: &mut Rng, times: usize) -> [usize; 3] {
    use rig::{roam::ground::Ground, turning};
    let mut keep = Keep::default();
    let cf = body(&mut keep, f);
    let long = relay_art::rig::act::gait(f, &a_walk()).map_or(0.9, |g| g.2);
    let (mut fine, mut refused, mut frames) = (0, 0, 0);
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut helped = Helped { f, keep: Keep::default() };
        let help = helped.help(1 + (i % 2) as u32);
        let kind = r.below(5);
        let mut w = any_walk(f, r, long);
        w.legs.clear();
        if kind < 4 && r.below(3) > 0 { w.slope = [0.; 2] }
        w.cycles = 1 + r.below(3) as u32;
        let mut turn = 0.;
        if kind == 0 { let by = r.s() as f64 * 200.; w = relay_art::recipe::Walk { style: w.style, slope: w.slope, ..act::on_the_spot(by) }; turn = by }
        let start = r.below(2) == 0;
        let stop = r.below(2) == 0;
        if kind > 0 { w.start = start.then(String::new); w.stop = stop.then(String::new) }
        if kind == 1 { turn = r.s() as f64 * 90. }
        if kind == 2 { w.path = (0..1 + r.below(3)).map(|k| [r.s() as f64 * 1.5 * long, -(k as f64 * 2. + 1. + r.f() as f64) * long * 1.5]).collect() }
        w.turn = turn;
        let said = format!("{what}: {i}: {w:?}");
        let mut seconds = None;
        if kind == 2 {
            let cp = keep.list(w.path.clone());
            let (mut out, mut why) = (0., null());
            let ok = unsafe { turning_length(cp, &mut out, &mut why) };
            assert!(ok);
            assert_eq!(d(turning::length(&w.path).unwrap()), d(out), "{said}: length");
            if let Ok((v, s)) = act::along_path(f, &w) { w = v; seconds = Some(s) } else { refused += 1; continue }
        }
        let cw = walk(m, &mut keep, &w);
        assert_eq!((turning::Plan::needed(&w), d(turning::beats(&w))), unsafe { (turning_needed(cw), d(turning_beats(cw))) }, "{said}");
        let (mut p, mut why) = (none(), null());
        let ok = unsafe { turning_standing(m, &cf, cw, &help, &mut p, &mut why) };
        let stood = match turning::standing(f, &w) { Ok(a) => { assert!(ok, "{said}: {}", text(why)); assert!(pose_bits(&a) == c_bits(&p), "{said}: standing"); a } Err(e) => { assert!(!ok); assert_eq!(e, text(why)); refused += 1; continue } };
        let other = stirred(f, r, 0.05);
        let pose = |is: bool, r: &mut Rng| is.then(|| if r.below(4) == 0 { other.clone() } else { stood.clone() });
        let (start, stop) = (pose(w.start.is_some(), r), pose(w.stop.is_some(), r));
        let seconds = seconds.unwrap_or_else(|| if w.speed > 0. { act::stride(f, &w).unwrap_or(1.) / w.speed * turning::beats(&w) } else { turning::beats(&w) * (0.6 + r.f() as f64) }) * if r.below(12) == 0 { 1.2 } else { 1. };
        let fps = [30f32, 24., 60.][r.below(3)];
        let mut a = Clip { fps, looped: w.start.is_none() && w.stop.is_none() && r.below(2) == 0, frames: vec![f.rest(); ((seconds * fps as f64).round() as usize).max(2) + 1], ..Clip::default() };
        let mut c = keep.clip(&a);
        let (stage, cs) = stages(&mut keep, m, r, long as f32 * 3.);
        let scene = kind == 4;
        let (ground, mut land) = (if scene { Ground::scene(&stage, &[]).unwrap() } else { Ground::slope(w.slope) }, unsafe { std::mem::zeroed::<CLand>() });
        if scene { assert!(unsafe { ground_scene(m, cs, none(), help.near, &mut land, &mut why) }) } else { land.tilt = CQuat(ground.tilt) }
        let cp = TurnPlan { walk: cw, turn, start: start.as_ref().map_or(none(), |p| keep.pose(p)), stop: stop.as_ref().map_or(none(), |p| keep.pose(p)), ground: &land };
        let ok = unsafe { turning_go(m, &cf, &mut c, &cp, &help, &mut why) };
        match turning::go(f, &mut a, &turning::Plan { walk: &w, turn, start, stop, ground }) {
            Ok(()) => { assert!(ok, "{said}: {}", text(why)); same_clip(&said, &a, &c); same_roam(&said, &a.roam, &c.roam); same_did(&said, &a, &c); fine += 1; frames += a.frames.len() }
            Err(e) => { assert!(!ok, "{said}: {e}"); assert_eq!(e, text(why), "{said}"); refused += 1; continue }
        }
        let out = r.below(2) == 0;
        let ok = unsafe { turning_heading(m, &cf, &mut c, out, &mut why) };
        match turning::heading_to_root(f, &mut a, out) { Ok(()) => { assert!(ok); same_clip(&format!("{said}: heading"), &a, &c) } Err(e) => { assert!(!ok); assert_eq!(e, text(why)) } }
    }
    [fine, refused, frames]
}

// ---- a clip with all that is said of it
#[repr(C)] #[derive(Clone, Copy)] pub struct CBaked { pub has_from: bool, pub from: [f32; 2], pub more: *const c_void }      // c: Baked
#[repr(C)] #[derive(Clone, Copy)] pub struct CFree { pub side: usize, pub by: List<f32> }      // c: Free
pub fn full(m: M, keep: &mut Keep, a: &Clip) -> CClip {
    let mut c = keep.clip(a);
    let s = CStage { floored: a.stage.floor.is_some(), floor: a.stage.floor.unwrap_or(0.), things: none(), loose: keep.list(a.stage.loose.clone()) };
    let k = keep.one(s).cast_mut();
    for t in &a.stage.things { let (n, g) = (keep.text(&t.name), keep.mesh(&t.mesh)); unsafe { stage_put(m, k, n, &g, t.made) } }
    c.stage = k.cast_const().cast();
    c.physics = keep.one(CBaked { has_from: a.physics.from.is_some(), from: a.physics.from.unwrap_or([0.; 2]), more: null() }).cast();
    let free = a.free.iter().map(|(side, by)| CFree { side: *side, by: keep.list(by.clone()) }).collect();
    let l = keep.list(free);
    c.free = List { p: l.p.cast(), n: l.n, cap: l.cap };
    let did = a.did.iter().map(|d| json_give(keep, d)).collect();
    let l = keep.list(did);
    c.did = List { p: l.p.cast(), n: l.n, cap: l.cap };
    c
}
extern "C" { fn loose_lay(m: M, f: *const CFigure, c: *mut CClip, rest: P, fist: f32, late: bool); }
/// A clip of any kind: a walk of its own, kept still in part, thrown about, near the floor.
pub fn any_clip(f: &Figure, r: &mut Rng) -> Clip {
    let long = relay_art::rig::act::gait(f, &a_walk()).map_or(0.9, |g| g.2);
    let n = 12 + r.below(30);
    let mut a = Clip { name: "it".into(), fps: [30., 24., 60.][r.below(3)], looped: r.below(2) == 0, frames: vec![f.rest(); n], ..Clip::default() };
    if r.below(4) > 0 { let w = relay_art::recipe::Walk { speed: (0.5 + 2. * r.f() as f64) * long, travel: r.below(3) == 0, ..a_walk() }; let _ = act::walk(f, &mut a, &w); }
    let last = (n - 1) as f32;
    // Limbs that swing their own way, evenly over the clip.
    for _ in 0..r.below(6) {
        let (j, q, k, by) = (1 + r.below(f.joints.len() - 1), r.trs().r, 1. + r.below(3) as f32, r.f() * 0.25);
        for (i, p) in a.frames.iter_mut().enumerate() { let u = (i as f32 / last * k * std::f32::consts::TAU).sin() * by; p[j].r = math::norm(math::qmul(math::slerp(math::STILL, if u < 0. { math::inv(q) } else { q }, u.abs()), p[j].r)) }
    }
    a
}
pub fn loose(what: &str, f: &Figure, r: &mut Rng, times: usize) -> usize {
    let mut keep = Keep::default();
    let mut bare = f.clone();
    bare.holds.clear();
    let (cb, cf) = (body(&mut keep, &bare), body(&mut keep, f));
    let rest = rig::globals(&f.joints, &f.rest());
    let hands: Vec<usize> = ["hand_l", "hand_r"].iter().filter_map(|n| f.joint(n)).collect();
    let mut n = 0;
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut a = any_clip(f, r);
        let many = a.frames.len();
        // Fingers moved in a stretch of it, as one that starts from another clip has them; and hands at the floor.
        let kind = r.below(5);
        let (from, to) = match kind { 0 => (0, many), 1 => (0, r.below(many)), 2 => (r.below(many), many), 3 => { let x = r.below(many / 2); (x, x + r.below(many / 2)) } _ => (0, 0) };
        let q = r.trs().r;
        for j in 0..f.joints.len() { if hands.iter().any(|h| *h != j && rig::motion::under(f, j, *h)) { for k in from..to { let u = r.f() * 0.02 + 0.3 * if r.below(3) == 0 { 1. } else { (k - from) as f32 / (to - from) as f32 }; a.frames[k][j].r = math::norm(math::qmul(math::slerp(math::STILL, q, u), a.frames[k][j].r)) } } }
        if r.below(2) == 0 { for h in &hands { if let Some((up, mid)) = act::limb(f, *h) { for (k, p) in a.frames.iter_mut().enumerate() {
            let g = rig::globals(&f.joints, p)[*h];
            let u = (k as f32 / (many - 1) as f32 * std::f32::consts::PI).sin();
            act::bend(f, p, [up, mid, *h], [g.t[0], g.t[1] - 0.2 * u, g.t[2] * (1. - u) + 0.05 * u], None, 1., 0.);
        } } } a.stage.floor = Some(if r.below(2) == 0 { 0. } else { rest[*hands.first().unwrap_or(&0)].t[2] * r.f() * 1.05 }) }
        if r.below(3) == 0 { a.physics.from = Some([r.f() * a.length(), 9.]) }
        for side in 0..2 { if r.below(5) == 0 { a.free.push((side, (0..many).map(|_| r.f()).collect())) } }
        if r.below(8) == 0 { a.stage.floor = None }
        let mut c = full(m, &mut keep, &a);
        let (fist, late, held) = ([0., 0.3, -0.5, 1., r.f()][r.below(5)], r.below(3) > 0, r.below(3) == 0);
        let g = if held { f } else { &bare };
        rig::loose::lay(g, &mut a, &rest, fist, late);
        unsafe { loose_lay(m, if held { &cf } else { &cb }, &mut c, keep.pose(&rest), fist, late) };
        same_clip(&format!("{what}: {i}: fingers {kind} {from}..{to}, fist {fist}, late {late}, looped {}, fell {:?}, floor {:?}", a.looped, a.physics.from, a.stage.floor), &a, &c);
        n += many;
    }
    n
}

// ---- made livelier, retimed, led into another
#[repr(C)] #[derive(Clone, Copy)] pub struct EarlierAsk { pub of: *const c_void, pub get: extern "C" fn(*const c_void, M, Text, *mut Text) -> *const CClip }
#[repr(C)] #[derive(Clone, Copy)] pub struct PolishHelp { pub near: NearAsk, pub earlier: EarlierAsk, pub threads: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct AgainAsk { pub of: *const c_void, pub at: extern "C" fn(*const c_void, f64) -> f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CProp { pub name: Text, pub thing: usize, pub at: P, pub by: List<u8>, pub led: List<CLed> }      // c: Prop
#[repr(C)] #[derive(Clone, Copy)] pub struct CLed { pub limb: [usize; 3], pub by: List<f32> }      // c: PropLed
#[repr(C)] #[derive(Clone, Copy)] pub struct CWaves([[f32; 3]; 4]);
extern "C" {
    pub fn recipe_way_RPolish() -> *const c_void;
    pub fn polish_apply(m: M, f: *const CFigure, c: *mut CClip, p: *const c_void, h: *const PolishHelp, why: *mut Text) -> bool;
    pub fn polish_again(m: M, c: *mut CClip, seconds: f64, at: AgainAsk);
    pub fn polish_blend(m: M, f: *const CFigure, a: *const CClip, b: *const CClip, much: f32, fps: f32, looped: bool, threads: u32, out: *mut CClip, why: *mut Text) -> bool;
    pub fn roamed_back(m: M, r: *const CRoamed, long: f32) -> CRoamed;
    pub fn roamed_mirrored(m: M, r: *const CRoamed) -> CRoamed;
    pub fn roamed_shown(m: M, f: *const CFigure, c: *const CClip, out: *mut CClip) -> bool;
    pub fn roamed_bar(m: M, a: V3f, b: V3f, r: f32) -> super::mesh::c::CMesh;
    pub fn roamed_block(m: M, a: V3f, b: V3f) -> super::mesh::c::CMesh;
    pub fn chance_new(seed: u64) -> u64;
    pub fn chance_roll(d: *mut u64) -> f32;
    pub fn chance_waves(d: *mut u64, long: f64, slow: f64, fast: f64) -> CWaves;
    pub fn chance_wave(w: *const CWaves, u: f32) -> f32;
    pub fn member_num(m: M, x: f64) -> Text;
}
pub struct Before<'a>(&'a str, *const CClip, std::marker::PhantomData<&'a ()>);
pub extern "C" fn before(of: *const c_void, _: M, name: Text, _: *mut Text) -> *const CClip { let b = unsafe { &*of.cast::<Before<'_>>() }; assert_eq!(text(name), b.0); b.1 }
/// All of a clip and all that is said of it.
pub fn same_whole(what: &str, a: &Clip, k: &CClip) {
    same_clip(what, a, k);
    same_roam(what, &a.roam, &k.roam);
    same_did(what, a, k);
    let s = |v: &[[f32; 2]]| v.iter().map(|w| w.map(b)).collect::<Vec<_>>();
    assert_eq!((s(&a.tossed), s(&a.lap)), (s(k.tossed.get()), s(k.lap.get())), "{what}: tossed");
    assert_eq!(a.notes, k.notes.get().iter().map(|n| text(*n)).collect::<Vec<_>>(), "{what}: notes");
    assert_eq!(a.events.iter().map(|e| (e.name.clone(), b(e.t), e.long.map(|l| b(l + 0.)), e.bone.clone())).collect::<Vec<_>>(), k.events.get().iter().map(|e| (text(e.name), b(e.t), (e.long >= 0.).then(|| b(e.long + 0.)), (!e.bone.is_null()).then(|| text(e.bone)))).collect::<Vec<_>>(), "{what}: events");
    let free = List::<CFree> { p: k.free.p.cast(), n: k.free.n, cap: k.free.cap };
    assert_eq!(a.free.iter().map(|x| (x.0, fs(&x.1))).collect::<Vec<_>>(), free.get().iter().map(|x| (x.side, fs(x.by.get()))).collect::<Vec<_>>(), "{what}: free");
    let props = List::<CProp> { p: k.props.p.cast(), n: k.props.n, cap: k.props.cap };
    assert_eq!(a.props.iter().map(|x| (x.name.clone(), x.thing.unwrap_or(usize::MAX), pose_bits(&x.at))).collect::<Vec<_>>(), props.get().iter().map(|x| (text(x.name), x.thing, c_bits(&x.at))).collect::<Vec<_>>(), "{what}: props");
    let s = if k.stage.is_null() { CStage { floored: true, floor: 0., things: none(), loose: none() } } else { unsafe { *k.stage.cast::<CStage>() } };
    assert_eq!((a.stage.floor.map(b), a.stage.things.len(), &a.stage.loose[..]), (s.floored.then(|| b(s.floor)), s.things.n, s.loose.get()), "{what}: stage");
    let things = unsafe { std::slice::from_raw_parts(if s.things.n == 0 { std::ptr::NonNull::dangling().as_ptr() } else { s.things.p }, s.things.n) };
    for (t, k) in a.stage.things.iter().zip(things) { let (name, mesh, made) = unsafe { let p = k.cast::<(Text, super::mesh::c::CMesh)>(); let p: *const CThing = p.cast(); (text((*p).name), super::mesh::take(&(*p).mesh), (*p).made) }; assert_eq!((t.name.as_str(), t.made), (name.as_str(), made), "{what}"); super::mesh::same(&format!("{what}: {name}"), &t.mesh, &mesh) }
}
#[repr(C)] pub struct CThing { pub name: Text, pub mesh: super::mesh::c::CMesh, pub made: bool }      // c: StageThing, its head
/// A clip with every kind of thing said of it.
pub fn said_clip(f: &Figure, r: &mut Rng) -> Clip {
    use rig::roam::{ground::Under, Borne};
    let mut a = any_clip(f, r);
    let (n, l) = (a.frames.len(), a.length());
    let t = |r: &mut Rng| { let x = r.f() * l; [x, x + r.f() * (l - x)] };
    for side in 0..2 { if r.below(3) == 0 { a.free.push((side, (0..n).map(|_| r.f()).collect())) } }
    for k in 0..r.below(4) { let w = t(r); a.events.push(rig::acting::Event { name: ["hit", "footstep", "grab", "cue"][(k + r.below(4)) % 4].into(), t: w[0], long: (r.below(2) == 0).then_some(w[1] - w[0]), bone: (r.below(2) == 0).then(|| f.joints[r.below(f.joints.len())].name.clone()) }) }
    for _ in 0..r.below(3) { a.tossed.push(t(r)) }
    if r.below(3) == 0 { a.props.push(rig::grab::Prop { name: "cup".into(), thing: (r.below(2) == 0).then_some(0), at: (0..n).map(|_| r.trs()).collect(), by: Vec::new(), led: Vec::new() }) }
    if r.below(3) == 0 && !f.morphs.is_empty() { a.morphs = (0..n).map(|_| f.morphs.iter().map(|_| r.f()).collect()).collect() }
    if r.below(2) == 0 {
        let v = r.v();
        a.roam.goes = if r.below(2) == 0 { v } else { [0.; 3] };
        a.roam.under = [None, Some(Under::Slope([v[1] * 0.3, 0.1])), Some(Under::Scene)][r.below(3)];
        for _ in 0..r.below(3) { a.roam.borne.push((t(r), [Borne::Hands, Borne::Water, Borne::Air, Borne::Belly][r.below(4)])); a.roam.grips.push((r.below(4), t(r))) }
        a.roam.water = some(r, 2, 0.8); a.roam.edge = some(r, 2, v); a.roam.stands = some(r, 2, 0.3); a.roam.pit = some(r, 2, 0.4);
        if r.below(3) == 0 { a.roam.away.push(3) }
    }
    if r.below(3) == 0 { for (name, mesh, made) in things(r, 1.) { if made { a.stage.make(name, mesh) } else { a.stage.put(name, mesh) } } }
    if r.below(6) == 0 { a.stage.floor = None }
    a
}
/// One given to the C with that too.
pub fn said_full(m: M, keep: &mut Keep, a: &Clip) -> CClip {
    let mut c = full(m, keep, a);
    let props = a.props.iter().map(|p| CProp { name: keep.text(&p.name), thing: p.thing.unwrap_or(usize::MAX), at: keep.pose(&p.at), by: none(), led: { let v = p.led.iter().map(|(limb, by)| CLed { limb: *limb, by: keep.list(by.clone()) }).collect(); keep.list(v) } }).collect();
    let l = keep.list(props);
    c.props = List { p: l.p.cast(), n: l.n, cap: l.cap };
    c
}
pub extern "C" fn slower(_: *const c_void, t: f64) -> f64 { slow(t) }
pub fn slow(t: f64) -> f64 { t * 0.7 + 0.05 }
pub fn polishes(what: &str, f: &Figure, r: &mut Rng, times: usize) -> [usize; 3] {
    use rig::polish::{self, How, Polish};
    let mut keep = Keep::default();
    let cf = body(&mut keep, f);
    let (mut fine, mut refused, mut frames) = (0, 0, 0);
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut helped = Helped { f, keep: Keep::default() };
        let (mut a, next) = (said_clip(f, r), said_clip(f, r));
        let (mut c, cn) = (said_full(m, &mut keep, &a), said_full(m, &mut keep, &next));
        let was = Before("next", &cn, std::marker::PhantomData);
        let help = PolishHelp { near: helped.help(1).near, earlier: EarlierAsk { of: (&raw const was).cast(), get: before }, threads: 1 + (i % 2) as u32 };
        let how = [How::Overlap, How::Arcs, How::Exaggerate, How::Alive, How::Beat, How::Ease, How::Copy, How::Then, How::Then, How::Then, How::Cue, How::Blend][i % 12];
        let l = a.length() as f64;
        let mut p = Polish { how, much: [1., 1.5, 0.6, 0.][r.below(if how == How::Overlap { 3 } else { 4 })], seed: r.next() as u64, ..Polish::default() };
        if r.below(3) == 0 { p.start = r.f() as f64 * l * 0.5; p.end = (r.below(2) == 0).then(|| p.start + r.f() as f64 * l * 0.6) }
        p.fade = [0.15, 0.3, 0., 0.6][r.below(4)];
        p.at = { let v = r.f() as f64 * l * 1.05; some(r, 2, v) };
        p.seconds = r.f() as f64 * 0.2;
        if r.below(4) == 0 { p.bones = (0..1 + r.below(2)).map(|_| if r.below(8) == 0 { "elbo".into() } else { f.joints[r.below(f.joints.len())].name.clone() }).collect() }
        p.names = match how { How::Ease => some(r, 1 + usize::from(i % 24 > 11), ["in", "out", "both", "odd"][i / 12 % 4].into()).into_iter().collect(), How::Cue | How::Copy | How::Then => vec!["next".into()], _ => Vec::new() };
        let said = format!("{what}: {i}: {p:?}, {} frames, looped {}", a.frames.len(), a.looped);
        let cp = read(m, &mut keep, unsafe { recipe_way_RPolish() }, &p);
        let mut why = null();
        let ok = unsafe { polish_apply(m, &cf, &mut c, cp, &help, &mut why) };
        match polish::apply(f, &mut a, &p, &|_| Ok(next.clone())) {
            Ok(()) => { assert!(ok, "{said}: {}", text(why)); same_whole(&said, &a, &c); fine += 1; frames += a.frames.len() }
            Err(e) => { assert!(!ok, "{said}: {e}"); assert_eq!(e, text(why), "{said}"); refused += 1; continue }
        }
        // Played at another pace, two laid on each other, backwards, in a mirror, shown.
        let seconds = a.length() as f64 * [0.5, 1., 1.6][r.below(3)];
        let (mut a2, mut c2) = (a.clone(), c);
        polish::again(&mut a2, seconds, slow);
        unsafe { polish_again(m, &mut c2, seconds, AgainAsk { of: null(), at: slower }) };
        same_whole(&format!("{said}: again"), &a2, &c2);
        let (much, fps, looped) = (r.f(), [30f32, 60.][r.below(2)], r.below(4) > 0);
        let mut o = keep.clip(&Clip::default());
        let ok = unsafe { polish_blend(m, &cf, &c, &cn, much, fps, looped, help.threads, &mut o, &mut why) };
        match polish::blend(f, &a, &next, much, fps, looped) { Ok(a) => { assert!(ok); same_whole(&format!("{said}: blend"), &a, &o) } Err(e) => { assert!(!ok); assert_eq!(e, text(why)) } }
        same_roam(&said, &a.roam.clone().back(1.3), &unsafe { roamed_back(m, &c.roam, 1.3) });
        same_roam(&said, &a.roam.clone().mirrored(), &unsafe { roamed_mirrored(m, &c.roam) });
        let ok = unsafe { roamed_shown(m, &cf, &c, &mut o) };
        match rig::roam::shown(f, &a) { Some(a) => { assert!(ok); same_whole(&format!("{said}: shown"), &a, &o) } None => assert!(!ok) }
    }
    [fine, refused, frames]
}
pub fn dice(r: &mut Rng) -> usize {
    use rig::acting::{Dice, Waves};
    let mut mem = Mem::new();
    for i in 0..400u64 {
        let seed = if i < 3 { i } else { (r.next() as u64) << 32 | r.next() as u64 };
        let (mut a, mut k) = (Dice::new(seed), unsafe { chance_new(seed) });
        for _ in 0..20 { assert_eq!(b(a.roll()), b(unsafe { chance_roll(&mut k) })) }
        let (long, slow, fast) = (r.f() as f64 * 20., 0.5 + r.f() as f64 * 6., 0.2 + r.f() as f64);
        let (w, c) = (Waves::new(&mut a, long, slow, fast), unsafe { chance_waves(&mut k, long, slow, fast) });
        for _ in 0..10 { let u = r.f(); assert_eq!(b(w.at(u)), b(unsafe { chance_wave(&c, u) })) }
        let x = [r.f() as f64, (r.s() * 1000.) as f64, r.below(50) as f64, r.f() as f64 * 1e-3][i as usize % 4];
        assert_eq!(format!("{x}"), text(unsafe { member_num(&mut *mem, x) }));
        let (p, q, wide) = (r.v(), r.v(), 0.01 + r.f() * 0.05);
        super::mesh::same("bar", &rig::roam::build::bar(p, q, wide), &super::mesh::take(&unsafe { roamed_bar(&mut *mem, V3f(p), V3f(q), wide) }));
        super::mesh::same("block", &rig::roam::build::block(p, q), &super::mesh::take(&unsafe { roamed_block(&mut *mem, V3f(p), V3f(q)) }));
    }
    400
}

// ---- what rests on what
#[repr(C)] #[derive(Clone, Copy)] pub struct CKept { pub bone: usize, pub by: List<f32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTouch { pub parts: List<Text>, pub start: f32, pub end: f32, pub fade: f32, pub held: List<CKept> }
extern "C" {
    pub fn touch_lay(m: M, f: *const CFigure, c: *mut CClip, ask: *const CTouch, threads: u32, why: *mut Text) -> bool;
    pub fn touch_wrong(m: M, f: *const CFigure, c: *const CClip, threads: u32) -> List<super::rig::RigFinding>;
    pub fn touch_carriers(m: M, f: *const CFigure, c: *const CClip, near: f32, threads: u32) -> List<List<[f32; 2]>>;
}
/// A clip that lies, kneels or sits about for part of its time, on the floor and on what stands there.
pub fn low_clip(f: &Figure, r: &mut Rng) -> Clip {
    let mut a = said_clip(f, r);
    a.frames.truncate(26);
    let n = a.frames.len();
    a.free.clear(); a.props.clear(); a.morphs.clear();
    if r.below(3) == 0 { let hands: Vec<_> = f.joints.iter().enumerate().filter(|(_, j)| j.name.contains("hand_")).map(|(k, _)| k).collect(); let t = usize::from(!a.stage.things.is_empty()).checked_sub(1); a.props.push(rig::grab::Prop { name: "cup".into(), thing: t, at: vec![Trs::HERE; n], by: Vec::new(), led: hands.iter().map(|h| ([*h; 3], (0..n).map(|_| [0., 0.5][r.below(2)]).collect())).collect() }) }
    let one = if r.below(3) == 0 { f.rest() } else { stirred(f, r, 0.25) };
    let (lie, down) = (if r.below(2) == 0 { math::axis([1., 0., 0.], [1.5, -1.5, 0.8][r.below(3)]) } else { math::STILL }, r.f());
    // Still for a part of it, and moving in the rest.
    let (from, to) = (r.below(n), r.below(n));
    let still = |i: usize| if from < to { i >= from && i <= to } else { true };
    for (i, p) in a.frames.iter_mut().enumerate() {
        if still(i) { p.clone_from(&one); let k = 1 + i % (p.len() - 1); p[k].r = math::norm(math::qmul(math::axis([0., 1., 0.], 0.01), p[k].r)) }
        p[0].r = math::norm(math::qmul(lie, p[0].r));
    }
    // Down until the lowest of it is about on the floor.
    let low = a.frames.iter().map(|p| rig::globals(&f.joints, p).iter().map(|t| t.t[2]).fold(f32::MAX, f32::min)).fold(f32::MAX, f32::min);
    let size = rig::motion::scale_of(&rig::globals(&f.joints, &f.rest()));
    for p in &mut a.frames { p[0].t[2] -= low - 0.09 * down * size }
    a
}
pub fn findings(k: &[super::rig::RigFinding]) -> Vec<(String, bool, String, String)> { k.iter().map(|k| (text(k.check), k.error, text(k.message), text(k.fix))).collect() }
pub fn touches(what: &str, f: &Figure, r: &mut Rng, times: usize) -> [usize; 4] {
    use rig::touch;
    let mut keep = Keep::default();
    let cf = body(&mut keep, f);
    let (mut fine, mut refused, mut wrong, mut borne) = (0, 0, 0, 0);
    let names: Vec<String> = rig::parts::of(f).iter().map(|p| p.name.clone()).collect();
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut a = low_clip(f, r);
        let mut c = said_full(m, &mut keep, &a);
        let threads = 1 + (i % 3) as u32;
        let said = format!("{what}: {i}: {} frames, looped {}", a.frames.len(), a.looped);
        let look = |a: &Clip, c: &CClip, n: &mut [usize; 2]| {
            let mut own = Vec::new();
            touch::wrong(f, a, &mut |check, how, said, fix| own.push((check.to_string(), matches!(how, relay_art::check::Severity::Error), said, fix.to_string())));
            assert_eq!(own, findings(unsafe { touch_wrong(m, &cf, c, threads) }.get()), "{said}");
            n[0] += own.len();
            let (x, y) = (touch::carriers(f, a, 0.02), unsafe { touch_carriers(m, &cf, c, 0.02, threads) });
            let bits = |v: &[[f32; 2]]| v.iter().map(|p| p.map(b)).collect::<Vec<_>>();
            assert_eq!(x.iter().map(|v| bits(v)).collect::<Vec<_>>(), y.get().iter().map(|v| bits(v.get())).collect::<Vec<_>>(), "{said}: carriers");
            n[1] += x.iter().map(Vec::len).sum::<usize>();
        };
        let mut n = [0; 2];
        look(&a, &c, &mut n);
        let l = a.length();
        let parts: Vec<String> = if r.below(3) == 0 && !names.is_empty() { (0..1 + r.below(3)).map(|_| [names[r.below(names.len())].as_str(), "knees", "hand", "feet", "nose"][if r.below(4) == 0 { 1 + r.below(4) } else { 0 }].to_string()).collect() } else { Vec::new() };
        let (start, end) = if r.below(3) == 0 { (r.f() * l * 0.5, l * (0.4 + r.f() * 0.7)) } else { (0., l) };
        let held: Vec<(usize, Vec<f32>)> = if r.below(3) == 0 { vec![(r.below(f.joints.len()), (0..a.frames.len()).map(|_| r.f()).collect())] } else { Vec::new() };
        let ask = touch::Touch { parts: &parts, start, end, fade: [0.25, 0.1, 0.5][r.below(3)], held: held.clone() };
        let ck = CTouch { parts: keep.texts(&parts), start, end, fade: ask.fade, held: { let v = held.iter().map(|(b, v)| CKept { bone: *b, by: keep.list(v.clone()) }).collect(); keep.list(v) } };
        let mut why = null();
        let ok = unsafe { touch_lay(m, &cf, &mut c, &ck, threads, &mut why) };
        match touch::touch(f, &mut a, &ask) {
            Ok(()) => { assert!(ok, "{said}: {}", text(why)); same_whole(&format!("{said}: {parts:?} {start} {end}"), &a, &c); fine += 1; look(&a, &c, &mut n) }
            Err(e) => { assert!(!ok, "{said}: {e}"); assert_eq!(e, text(why), "{said}"); refused += 1 }
        }
        wrong += n[0]; borne += n[1];
    }
    [fine, refused, wrong, borne]
}

// ---- as an eye would have it
#[repr(C)] pub struct CSeen { pub f: *const CFigure, pub c: *const CClip, pub rest: P, pub frames: List<P>, pub walks: bool, pub near: NearAsk, pub threads: u32 }
extern "C" {
    pub fn sense_all(m: M, s: *const CSeen, out: *mut List<super::rig::RigFinding>);
    pub fn sense_weight(m: M, f: *const CFigure, rest: P, joint: usize) -> f32;
    pub fn sense_leans(m: M, f: *const CFigure, c: *const CClip, rest: P, threads: u32) -> List<CLeant>;
    pub fn sense_in_hand(m: M, f: *const CFigure) -> List<[usize; 2]>;
    pub fn watch_events(m: M, f: *const CFigure, c: *const CClip) -> List<CEvent>;
    pub fn watch_moments(m: M, f: *const CFigure, c: *const CClip, many: usize) -> List<f32>;
    pub fn watch_timing(m: M, f: *const CFigure, c: *const CClip) -> List<Text>;
    pub fn watch_tip(m: M, f: *const CFigure, j: usize, bone: *mut usize, at: *mut V3f) -> bool;
    pub fn recipe_way_RExpect() -> *const c_void;
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CLeant { pub is: bool, pub far: f32, pub way: [f32; 2] }
pub fn event_bits(v: &[rig::acting::Event]) -> Vec<(String, u32, Option<u32>, Option<String>)> { v.iter().map(|e| (e.name.clone(), b(e.t), e.long.map(|l| b(l + 0.)), e.bone.clone())).collect() }
pub fn c_event_bits(v: &List<CEvent>) -> Vec<(String, u32, Option<u32>, Option<String>)> { v.get().iter().map(|e| (text(e.name), b(e.t), (e.long >= 0.).then(|| b(e.long + 0.)), (!e.bone.is_null()).then(|| text(e.bone)))).collect() }
pub fn senses(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut std::collections::BTreeMap<String, usize>) -> usize {
    use rig::{sense, watch};
    let mut keep = Keep::default();
    let cf = body(&mut keep, f);
    let rest = rig::globals(&f.joints, &f.rest());
    let mut n = 0;
    { let mut mem = Mem::new(); let m = &mut *mem as M;
      assert_eq!(sense::in_hand(f), unsafe { sense_in_hand(m, &cf) }.get().iter().map(|p| (p[0], p[1])).collect::<Vec<_>>(), "{what}: held");
      for j in 0..f.joints.len() {
          assert_eq!(b(sense::weight_of(f, &rest, j)), b(unsafe { sense_weight(m, &cf, keep.pose(&rest), j) }), "{what}: weight of {j}");
          let (mut k, mut at) = (0, V3f([0.; 3]));
          let is = unsafe { watch_tip(m, &cf, j, &mut k, &mut at) };
          assert_eq!(watch::tip(f, j).map(|t| (t.0, b3(t.1))), is.then_some((k, b3(at.0))), "{what}: tip of {j}");
      } }
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut a = if i % 3 == 0 { low_clip(f, r) } else { said_clip(f, r) };
        a.free.clear(); a.props.clear();
        a.name = ["walk", "still", "a pose", "it"][r.below(4)].into();
        // Limbs thrown about in a frame or two, all at once or not; both alike; hands that hit.
        let size = rig::motion::scale_of(&rest);
        let limbs: Vec<usize> = f.joints.iter().enumerate().filter(|(_, j)| ["upperarm_", "thigh_", "spine_0", "tail"].iter().any(|n| j.name.contains(n))).map(|(k, _)| k).collect();
        if !limbs.is_empty() && r.below(2) == 0 {
            if r.below(2) == 0 { a.events.clear(); a.tossed.clear(); a.did.clear(); a.roam = Default::default(); a.looped = false; for p in &mut a.frames { *p = f.rest() } }
            let at = r.below(a.frames.len());
            for _ in 0..1 + r.below(5) {
                let (j, q, over) = (limbs[r.below(limbs.len())], math::axis([1., r.s(), r.s()], 0.5 + r.f() * 2.), 1. + r.below(4) as f32);
                for (k, p) in a.frames.iter_mut().enumerate() { let u = ((k as f32 - at as f32) / over).clamp(0., 1.); p[j].r = math::norm(math::qmul(math::slerp(math::STILL, q, u), p[j].r)) }
            }
            let hands: Vec<String> = f.joints.iter().filter(|j| j.name.starts_with("hand_")).map(|j| j.name.clone()).collect();
            if r.below(2) == 0 && !hands.is_empty() { a.events.push(rig::acting::Event { name: "hit".into(), t: at as f32 / a.fps, long: None, bone: Some(hands[r.below(hands.len())].clone()) }) }
        }
        let j = r.below(f.joints.len());
        let mut e = relay_art::recipe::Expect { bone: if r.below(8) == 0 { "nobody".into() } else { f.joints[j].name.clone() }, near: Vec::new(), still: r.below(3) == 0, above: some(r, 3, 0.5), below: some(r, 3, 0.75), within: 0.03, start: r.f() as f64 * 0.5, end: some(r, 2, 0.6) };
        if r.below(2) == 0 { for k in 0..1 + r.below(2) { let other = &f.joints[r.below(f.joints.len())].name; e.near.push((k as f64 * 0.4, match r.below(5) { 0 => relay_art::recipe::Spot::At([0.1, -0.3, 1.2]), 1 => relay_art::recipe::Spot::On(format!("{other}+0.1,x,0,-0.05")), 2 => relay_art::recipe::Spot::On(format!("{other}^0,0,.15")), 3 => relay_art::recipe::Spot::On(["hand_x", "pelvis+1,2", "pelvis^1,2"][r.below(3)].into()), _ => relay_art::recipe::Spot::On(other.clone()) })) } }
        a.expects = vec![e];
        let mut c = said_full(m, &mut keep, &a);
        c.expects = List { p: read(m, &mut keep, unsafe { recipe_way_RExpect() }, &a.expects[0]).cast_mut().cast(), n: 1, cap: 1 };
        let frames: Vec<Vec<Trs>> = a.frames.iter().map(|p| rig::globals(&f.joints, p)).collect();
        let walks = r.below(4) == 0;
        let mut own = Vec::new();
        sense::all(&sense::Seen { f, c: &a, rest: &rest, frames: &frames, walks }, &mut |check, how, said, fix| own.push((check.to_string(), matches!(how, relay_art::check::Severity::Error), said, fix.to_string())));
        let mut helped = Helped { f, keep: Keep::default() };
        let threads = 1 + (i % 3) as u32;
        let s = CSeen { f: &cf, c: &c, rest: keep.pose(&rest), frames: { let v = frames.iter().map(|p| keep.pose(p)).collect(); keep.list(v) }, walks, near: helped.help(1).near, threads };
        let mut out = none();
        unsafe { sense_all(m, &s, &mut out) };
        assert_eq!(own, findings(out.get()), "{what}: {i}: scale {size}");
        own.iter().for_each(|o| *said.entry(o.0.clone()).or_default() += 1);
        n += own.len();
        let leans = unsafe { sense_leans(m, &cf, &c, keep.pose(&rest), threads) };
        assert_eq!(sense::leans(f, &a, &rest).iter().map(|o| o.map(|(d, w)| (b(d), w.map(b)))).collect::<Vec<_>>(), leans.get().iter().map(|o| o.is.then(|| (b(o.far), o.way.map(b)))).collect::<Vec<_>>(), "{what}: {i}: leans");
        assert_eq!(event_bits(&watch::events(f, &a)), c_event_bits(&unsafe { watch_events(m, &cf, &c) }), "{what}: {i}: events");
        assert_eq!(watch::timing(f, &a), unsafe { watch_timing(m, &cf, &c) }.get().iter().map(|t| text(*t)).collect::<Vec<_>>(), "{what}: {i}: timing");
        for many in [1, 6, 12] { assert_eq!(fs(&watch::moments(f, &a, many)), fs(unsafe { watch_moments(m, &cf, &c, many) }.get()), "{what}: {i}: {many} moments") }
    }
    n
}

// ---- recordings put right
extern "C" {
    pub fn clean_apply(m: M, f: *const CFigure, c: *mut CClip, how: *const c_void, threads: u32, why: *mut Text) -> bool;
    pub fn meet_ends(m: M, c: *mut CClip, blend: f64);
    pub fn meet_in_place(m: M, f: *const CFigure, c: *mut CClip, why: *mut Text) -> bool;
    pub fn recipe_way_RClean() -> *const c_void;
}
pub fn cleans(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut std::collections::BTreeMap<String, usize>) -> usize {
    use rig::clean::{clean, Clean};
    let mut n = 0;
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let mut a = match i % 3 { 0 => any_clip(f, r), 1 => said_clip(f, r), _ => low_clip(f, r) };
        a.free.clear(); a.props.clear(); a.did.clear();
        if i % 7 == 5 { a.frames.truncate(3 + r.below(4)) }
        // A recording: it shakes, leaps now and then, and has bones that turn over for a while. Some of it goes round more than once.
        if r.below(3) == 0 { let more = a.frames.clone(); for _ in 0..1 + r.below(3) { a.frames.extend(more[1..].iter().cloned()) } }
        let len_ = a.frames.len();
        if !a.morphs.is_empty() { a.morphs = (0..len_).map(|_| (0..f.morphs.len()).map(|_| r.f()).collect()).collect() }
        let (shake, moves) = ([0., 0.002, 0.02][r.below(3)], [0., 0.0005, 0.004][r.below(3)]);
        for p in &mut a.frames { for (j, t) in p.iter_mut().enumerate() { if (j + i) % 5 > 0 { t.r = math::norm(t.r.map(|x| x + r.s() * shake)) } if j < 4 { t.t = t.t.map(|x| x + r.s() * moves) } } }
        for _ in 0..r.below(6) {
            let (j, at, long) = (r.below(f.joints.len()), r.below(len_), 1 + r.below(8));
            let q = math::axis([r.s(), r.s(), 1.], 0.3 + r.f() * 3.); let own = r.below(2) == 0; let far = r.below(3) == 0;
            for k in at..(at + long).min(len_) { let t = &mut a.frames[k][j]; t.r = math::norm(if own { math::qmul(t.r, q) } else { math::qmul(q, t.r) }); if far { t.t[1] += 0.2 } }
        }
        let how = Clean { pops: r.below(2) == 0, jitter: [0., 1., 0.5][r.below(3)], feet: r.below(2) == 0, drift: r.below(4) == 0, cycle: (r.below(4) == 0).then(|| [r.f() as f64, 0.5 + 2. * r.f() as f64]), thin: (r.below(3) == 0).then(|| [0.0005, 0.005, 0.03][r.below(3)]) };
        let mut c = said_full(m, &mut keep, &a);
        let own = { let mut o = a.clone(); clean(f, &mut o, &how).map(|_| o) };
        let mut why = std::ptr::null();
        let h = read(m, &mut keep, unsafe { recipe_way_RClean() }, &how);
        let ok = unsafe { clean_apply(m, &cf, &mut c, h.cast(), 1 + (i % 3) as u32, &mut why) };
        match own {
            Ok(o) => { assert!(ok, "{what}: {i}: {how:?}: {}", text(why)); same_whole(&format!("{what}: {i}: {how:?}"), &o, &c); n += 1;
                for k in o.did.last().unwrap()["clean"].as_object().unwrap().keys() { *said.entry(k.clone()).or_default() += 1 } if o.notes.len() > a.notes.len() { *said.entry("poor".into()).or_default() += 1 } }
            Err(e) => { assert!(!ok, "{what}: {i}: it went, {e}"); assert_eq!(e, text(why)); *said.entry(e[..12].into()).or_default() += 1 }
        }
        if a.frames.len() > 1 {
            let mut c = said_full(m, &mut keep, &a);
            let (mut o, mut got) = (a.clone(), a.clone());
            let ok = rig::act::in_place(f, &mut o);
            let mut why = std::ptr::null();
            assert_eq!(ok.is_ok(), unsafe { meet_in_place(m, &cf, &mut c, &mut why) });
            if ok.is_ok() { same_clip(&format!("{what}: {i}: in place"), &o, &c) }
            let blend = r.f() as f64 * 0.8;
            let mut c = said_full(m, &mut keep, &a);
            rig::act::meet(&mut got, blend);
            unsafe { meet_ends(m, &mut c, blend) };
            same_clip(&format!("{what}: {i}: met"), &got, &c);
        }
    }
    n
}
#[allow(unused)] fn unused(_: &Clip) { let _: *mut c_void = null_mut(); }

const BODIES: &str = include_str!("bodies.star");
/// Bodies of every kind, each made by the Rust: a few of the recipes', and some said here.
pub fn bodies() -> &'static Vec<(String, std::sync::Arc<Figure>)> {
    static ALL: std::sync::OnceLock<Vec<(String, std::sync::Arc<Figure>)>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        let e = relay_art::engine::Engine::default();
        let mut out = Vec::new();
        let mut take = |file: &str, text: &str| {
            let t = std::time::Instant::now();
            let mut r = (*e.recipe(file, text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
            for f in &mut r.figures { f.texture = None }
            for m in e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")) { out.push((format!("{file}, {}", m.figure.name), m.figure)) }
            println!("{file} in {:.1} s", t.elapsed().as_secs_f64());
        };
        take("made.star", BODIES);
        for f in std::env::var("RIG").unwrap_or("robots.star".into()).split(',').filter(|f| !f.is_empty()) { take(f, &std::fs::read_to_string(format!("recipes/{f}")).expect("a recipe")) }
        out
    })
}

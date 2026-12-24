//! Beasts that act, on four legs or on two with a tail behind: they stand and live, bite, pounce, claw, howl, sit, shake
//! themselves and fall. As with people a pose is told by a few numbers in the body's own size, keys
//! lie on one line of time, and the neck, the tail and the ears follow it later, joint by joint.

use super::super::act::{along, bend};
use super::super::math::{axis, inv, norm, qmul, turn, Trs, Q, STILL};
use super::super::moved::plain;
use super::super::{globals, Clip, Figure};
use super::{Dice, Event, Play, Waves, What};
use crate::recipe::{Ease, Spot};
use relay_mesh::math::{add, len, mul, sub, V3};
use serde_json::json;

pub const STRIKES: [&str; 3] = ["bite", "pounce", "claw"];
pub const GESTURES: [&str; 6] = ["howl", "roar", "sit", "lie", "shake_off", "sniff"];

/// A pose: how the body is moved (to its left, ahead, up, in lengths of a leg) and turned (nose down,
/// to its left, left side up), what the back, neck and head add to that, and what each foot does.
#[derive(Debug, Clone, Copy, PartialEq)]
struct Pose {
    at: [f32; 3],
    body: [f32; 3],
    /// The chest against the hips: down, to its left.
    back: [f32; 2],
    neck: [f32; 2],
    head: [f32; 3],
    jaw: f32,
    /// Up, to its left.
    tail: [f32; 2],
    /// Back against the skull.
    ears: f32,
    /// Fore left and right, hind left and right: out, ahead, up, tipped on its toes, and how far it goes with the body instead.
    feet: [[f32; 5]; 4],
}

const N: usize = 17 + 20;

impl Pose {
    const STANDS: Pose = Pose { at: [0.; 3], body: [0.; 3], back: [0.; 2], neck: [0.; 2], head: [0.; 3], jaw: 0., tail: [0.; 2], ears: 0., feet: [[0.; 5]; 4] };

    fn flat(&self) -> [f32; N] {
        let mut o = [0.; N];
        let all = self.at.iter().chain(&self.body).chain(&self.back).chain(&self.neck).chain(&self.head).chain([&self.jaw]).chain(&self.tail).chain([&self.ears]);
        for (a, b) in o.iter_mut().zip(all.chain(self.feet.iter().flatten())) { *a = *b }
        o
    }

    fn of(v: &[f32; N]) -> Pose {
        let f = |k: usize| -> [f32; 5] { std::array::from_fn(|i| v[17 + k * 5 + i]) };
        Pose { at: [v[0], v[1], v[2]], body: [v[3], v[4], v[5]], back: [v[6], v[7]], neck: [v[8], v[9]], head: [v[10], v[11], v[12]], jaw: v[13], tail: [v[14], v[15]], ears: v[16], feet: [f(0), f(1), f(2), f(3)] }
    }

    fn mix(&self, o: &Pose, x: f32) -> Pose {
        let (a, b) = (self.flat(), o.flat());
        Pose::of(&std::array::from_fn(|i| a[i] + (b[i] - a[i]) * x))
    }
}

struct Leg { limb: [usize; 3], toe: Option<usize>, sole: super::super::feet::Sole }

struct Beast<'a> {
    f: &'a Figure,
    rest: Vec<Trs>,
    pelvis: usize,
    spine: Vec<usize>,
    neck: Vec<usize>,
    head: usize,
    jaw: Option<usize>,
    ears: Vec<(usize, f32)>,
    tail: Vec<usize>,
    /// Fore left and right, hind left and right. Of one on two legs the first two are its arms, that never stand, or none.
    legs: [Option<Leg>; 4],
    two: bool,
    /// How long a hind leg is, and how much slower or quicker its size makes it than a large dog. A mouse's
    /// blow would be over between two frames: none is quicker than a cat's.
    leg: f32,
    slow: f64,
    /// Between its four feet, and how far the fore are from the hind.
    mid: V3,
    long: f32,
    /// How high it is on its belly, and on its side, against how it stands, in lengths of a leg.
    down: [f32; 2],
    gear: crate::rig::beast::motion::Gear,
    /// How far ahead a hind foot goes for its heel, laid down, to be under the hip.
    under: f32,
    /// How steep each foot stands, from its toes up to its wrist or hock, in degrees: a dog's nearly
    /// upright, a bear's hind ones flat.
    steep: [f32; 4],
}

/// Whether a body goes as a beast does.
pub fn is(f: &Figure) -> bool { four(f) || two(f) }

fn four(f: &Figure) -> bool { f.joints.iter().any(|j| plain(&j.name) == "forefoot_l") && f.joints.iter().any(|j| plain(&j.name) == "foot_l") }

/// Whether it does so on two legs: on its toes, its back level and a tail behind it.
pub fn two(f: &Figure) -> bool {
    let at = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let (Some(foot), Some(toe), Some(hips), Some(neck), Some(_), None) = (at("foot_l"), at("ball_l"), at("pelvis"), at("neck_01"), at("tail_01"), at("forefoot_l")) else { return false };
    let rest = globals(&f.joints, &f.rest());
    let (foot, back) = (sub(rest[foot].t, rest[toe].t), sub(rest[neck].t, rest[hips].t));
    foot[2] > foot[1].abs() && back[1].abs() > back[2].abs()
}

/// How far a foot that stands so steep is tipped back to lie at `at` degrees.
fn laid(steep: f32, at: f32) -> f32 { -(steep - at).clamp(0., 80.) }

impl Beast<'_> {
    fn new(f: &Figure) -> Result<Beast<'_>, String> {
        let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
        let need = |n: &str| find(n).ok_or_else(|| format!("a beast needs a bone {n} to act"));
        let all = |n: &str| (1..=30).filter_map(|i| find(&format!("{n}_{i:02}"))).collect::<Vec<_>>();
        let rest = globals(&f.joints, &f.rest());
        let leg = |n: &str| -> Result<Leg, String> {
            let j = need(n)?;
            let mid = f.joints[j].parent.ok_or("a foot needs a leg")?;
            let up = f.joints[mid].parent.ok_or("a foot needs a leg")?;
            let toe = (0..f.joints.len()).find(|k| f.joints[*k].parent == Some(j) && rest[*k].t[2] < rest[j].t[2]);
            Ok(Leg { limb: [up, mid, j], toe, sole: super::super::feet::Sole::new(f, &rest, j, toe) })
        };
        let two = !four(f);
        let legs = if two { [leg("hand_l").ok(), leg("hand_r").ok(), Some(leg("foot_l")?), Some(leg("foot_r")?)] } else { [Some(leg("forefoot_l")?), Some(leg("forefoot_r")?), Some(leg("foot_l")?), Some(leg("foot_r")?)] };
        let l = |a: &Leg| len(sub(rest[a.limb[0]].t, rest[a.limb[1]].t)) + len(sub(rest[a.limb[1]].t, rest[a.limb[2]].t));
        let at: Vec<V3> = legs.iter().skip(if two { 2 } else { 0 }).flatten().map(|l| rest[l.limb[2]].t).collect();
        let mid = mul(at.iter().fold([0f32; 3], |a, b| add(a, *b)), 1. / at.len() as f32);
        let head = need("head")?;
        let ears = f.joints.iter().enumerate().filter(|(_, j)| plain(&j.name).starts_with("ear")).map(|(k, _)| (k, (rest[k].t[0] - rest[head].t[0]).signum())).collect();
        let hind = legs[2].as_ref().ok_or("a beast needs hind legs")?;
        let size = l(hind);
        let pelvis = need("pelvis")?;
        let trunk: Vec<V3> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].0 as usize == pelvis || plain(&f.joints[h[0].0 as usize].name).starts_with("spine")).map(|(_, p)| *p).collect();
        let belly = trunk.iter().map(|p| p[2]).fold(f32::MAX, f32::min).min(rest[pelvis].t[2]);
        let side = trunk.iter().map(|p| p[0].abs()).fold(0f32, f32::max);
        let down = [(0.055 * size - belly) / size, (side - rest[pelvis].t[2]) / size].map(|x| x.clamp(-1.3, 0.));
        let steep = legs.each_ref().map(|l| l.as_ref().and_then(|l| l.toe.map(|t| (l, t))).map_or(70., |(l, t)| { let d = sub(rest[l.limb[2]].t, rest[t].t); d[2].atan2(d[1]).to_degrees() }));
        let under = { let l = hind; let a = rest[l.limb[2]].t; let v = l.toe.map_or([0.; 3], |t| sub(a, rest[t].t)); let back = sub(turn(axis([1., 0., 0.], laid(steep[2], 14.).to_radians()), v), v)[1]; (a[1] + back - rest[l.limb[0]].t[1]) / size };
        let tail = { let mut t = all("tail"); if t.is_empty() { t.extend(find("tail")) } t };
        Ok(Beast { steep, gear: crate::rig::beast::motion::Gear::new(f), down, under, pelvis, spine: all("spine"), neck: all("neck"), head, jaw: find("jaw"), ears, tail, leg: size, slow: (size as f64 / if two { 0.80 } else { 0.55 }).clamp(0.38, 20.).sqrt(), mid: [mid[0], mid[1], 0.], long: if two { 0.8 * size } else { ((at[2][1] + at[3][1]) - (at[0][1] + at[1][1])).abs() / 2. }, two, legs, rest, f })
    }

    /// What to say of a foot that is off the ground for it to be where it now stands on its toes, so that
    /// nothing jumps as it lets go.
    fn kept(&self, k: usize, s: &Pose) -> [f32; 5] {
        let Some(l) = &self.legs[k] else { return [0., 0., 0., 0., 1.] };
        let (a, hip) = (self.rest[l.limb[2]].t, self.rest[l.limb[0]].t);
        let [back, up] = l.sole.roll(f64::from(s.feet[k][3]));
        let on = add(a, [0., back, up - l.sole.roll(0.)[1]]);
        // Told from its body, that is turned and has moved.
        let pivot = [self.mid[0], self.mid[1], self.rest[self.pelvis].t[2]];
        let at = add(pivot, [s.at[0] * self.leg, -s.at[1] * self.leg, s.at[2] * self.leg]);
        let v = sub(add(pivot, turn(axis([1., 0., 0.], (-s.body[0]).to_radians()), sub(on, at))), hip);
        let was = sub(a, hip);
        let share = v[2] / was[2];
        [0., (was[1] * share - v[1]) / self.leg, (1. - share) / 0.16, s.feet[k][3] - s.body[0], 1.]
    }

    /// A head that goes down no further than the ground, however long its neck.
    fn off_ground(&self, q: &mut Pose) {
        let on = |b: u16| { let mut j = Some(b as usize); while let Some(k) = j { if k == self.head { return true } j = self.f.joints[k].parent } false };
        let on_it: Vec<(usize, V3)> = self.f.skin.iter().zip(self.f.mesh.positions.iter()).filter(|(h, _)| on(h[0].0)).map(|(_, p)| (self.head, turn(inv(self.rest[self.head].r), sub(*p, self.rest[self.head].t)))).collect();
        for _ in 0..24 {
            let p = self.pose(|_| *q, 0., |k, _| (self.legs[k].as_ref().map_or([0.; 3], |l| self.rest[l.limb[2]].t), 0., 1.), &Trs::HERE, |_| [0.; 2], 0.);
            let g = globals(&self.f.joints, &p);
            if on_it.iter().map(|(j, v)| g[*j].point(*v)[2]).fold(f32::MAX, f32::min) > 0.03 * self.leg { break }
            q.neck[0] -= 3.; q.head[0] += 1.; q.body[0] -= 0.8;
        }
    }

    /// Down no further than leaves its knees and elbows clear of the ground, its feet where they stand.
    fn off_knees(&self, q: &mut Pose) {
        for _ in 0..40 {
            let on = |k: usize, s: &Pose| {
                let Some(l) = &self.legs[k] else { return ([0.; 3], 0., 1.) };
                let (a, own) = (self.rest[l.limb[2]].t, s.feet[k]);
                let foot = l.toe.map_or([0.; 3], |t| sub(a, self.rest[t].t));
                let by = sub(turn(axis([1., 0., 0.], own[3].to_radians()), foot), foot);
                (add(a, [own[0] * self.leg * if k.is_multiple_of(2) { 1. } else { -1. }, by[1] - own[1] * self.leg, by[2]]), own[3], if k < 2 { 1. } else { 0. })
            };
            let g = globals(&self.f.joints, &self.pose(|_| *q, 0., on, &Trs::HERE, |_| [0.; 2], 0.));
            // Bone by bone, with the flesh there is about it.
            let low = self.legs.iter().enumerate().filter_map(|(k, l)| l.as_ref().map(|l| g[l.limb[1]].t[2] - if k < 2 { 0.05 } else { 0.09 } * self.leg)).fold(f32::MAX, f32::min);
            if low > 0. || q.at[2] > -0.1 { break }
            q.at[2] += 0.02;
        }
    }

    /// Of a chain, each joint's share of a turn, and how much later than the one before it.
    fn pose(&self, at: impl Fn(f64) -> Pose, t: f64, feet: impl Fn(usize, &Pose) -> (V3, f32, f32), from: &Trs, wave: impl Fn(usize) -> [f32; 2], floor: f32) -> Vec<Trs> {
        let f = self.f;
        let mut p = f.rest();
        let s = at(t);
        let deg = |a: f32, v: V3| axis(v, a.to_radians());
        // Nose down about its left, to its left about up, its left side up about ahead.
        let turned = |a: [f32; 3]| qmul(deg(a[1], [0., 0., 1.]), qmul(deg(a[0], [1., 0., 0.]), deg(a[2], [0., -1., 0.])));
        let q = turned(s.body);
        // It turns about the middle of its trunk.
        let pivot = [self.mid[0], self.mid[1], self.rest[self.pelvis].t[2]];
        let body = |v: V3| add(add(pivot, turn(q, sub(v, pivot))), [s.at[0] * self.leg, -s.at[1] * self.leg, s.at[2] * self.leg]);
        let whole = |v: V3| from.point(v);
        let place = |p: &mut [Trs], j: usize, to: Trs| { let g = globals(&f.joints, p); p[j] = to.from(&f.joints[j].parent.map_or(Trs::HERE, |k| g[k])); };
        place(&mut p, self.pelvis, Trs { t: whole(body(self.rest[self.pelvis].t)), r: norm(qmul(from.r, qmul(q, self.rest[self.pelvis].r))), s: [1.; 3] });
        // Each after it turned on its parent, about the model's axes as they lie on that.
        let on = |p: &mut [Trs], j: usize, q: Q| p[j].r = norm(qmul(f.joints[j].rest.r, qmul(inv(self.rest[j].r), qmul(q, self.rest[j].r))));
        let pace = self.slow;
        for (k, j) in self.spine.iter().enumerate() { let s = at(t - 0.012 * k as f64 * pace); let n = self.spine.len() as f32; on(&mut p, *j, turned([s.back[0] / n, s.back[1] / n, 0.])) }
        for (k, j) in self.neck.iter().enumerate() { let s = at(t - 0.02 * k as f64 * pace); let n = self.neck.len() as f32; on(&mut p, *j, turned([s.neck[0] / n, s.neck[1] / n, 0.])) }
        on(&mut p, self.head, turned(at(t - 0.035 * pace).head));
        if let Some(j) = self.jaw { on(&mut p, j, deg(s.jaw, [1., 0., 0.])) }
        for (j, side) in &self.ears { let e = at(t - 0.05 * pace).ears; on(&mut p, *j, qmul(deg(-e, [1., 0., 0.]), deg(e * 0.3 * side, [0., 0., 1.]))) }
        for (k, j) in self.tail.iter().enumerate() {
            // Down its length each joint does what the last did, later.
            let s = at(t - (0.05 + 0.06 * k as f64) * pace);
            let n = self.tail.len() as f32;
            let w = wave(k);
            on(&mut p, *j, qmul(deg((s.tail[1] + w[1]) * 1.3 / n, [0., 0., 1.]), deg((s.tail[0] + w[0]) * 1.3 / n, [1., 0., 0.])));
        }
        // Where its forefeet are to be, seen from the body: its blades go with them.
        let hung = [0, 1].map(|k| { let Some(l) = self.legs[k].as_ref().filter(|_| !self.two) else { return [0.; 2] }; let (to, _, loose) = feet(k, &s); let a = self.rest[l.limb[2]].t; let d = turn(inv(from.r), sub(to, whole(body(a)))); [d[1] * (1. - loose) - s.feet[k][1] * self.leg * loose, s.feet[k][2].max(0.) * self.leg + loose * self.leg] });
        self.gear.ride(f, &mut p, hung);
        for (k, l) in self.legs.iter().enumerate() {
            let Some(l) = l else { continue };
            let (ground, tip, loose) = feet(k, &s);
            // Off the ground it hangs under the body as it stood, drawn in or stretched.
            let a = self.rest[l.limb[2]].t;
            let hip = self.rest[l.limb[0]].t;
            let own = whole(body(add(hip, mul(sub(a, hip), 1. - 0.16 * s.feet[k][2].clamp(-1.5, 3.2)))));
            let own = add(own, turn(from.r, turn(q, [s.feet[k][0] * self.leg, -s.feet[k][1] * self.leg, 0.])));
            // As it bends where it stands, wherever it points: folded under it the elbow is down, the knee up.
            // Letting go, it goes from the one to the other by its joints: no knee snaps on the way.
            let mut hung = p.clone();
            if loose < 1. { hinged(f, &self.rest, &mut p, l.limb, ground) }
            if loose > 0. {
                hinged(f, &self.rest, &mut hung, l.limb, own);
                for j in l.limb { p[j].r = super::super::math::slerp(p[j].r, hung[j].r, loose) }
                // In the air or not, none of it is in the floor; what falls is lifted whole.
                let to = globals(&f.joints, &p)[l.limb[2]].t;
                let least = floor + l.sole.clear(f64::from(tip + s.body[0] * loose), f64::from(loose));
                if to[2] < least && s.body[2].abs() < 6. { hinged(f, &self.rest, &mut p, l.limb, [to[0], to[1], least]) }
            }
            if loose < 0.7 { off_floor(f, &mut p, l.limb, from.t[2] + 0.07 * self.leg, if k.is_multiple_of(2) { 1. } else { -1. }, from.r, super::quick((0.7 - loose) / 0.6)) }
            let flat = qmul(from.r, qmul(super::super::math::slerp(STILL, q, loose), deg(tip, [1., 0., 0.])));
            super::super::act::turned_to(f, &mut p, l.limb[2], norm(qmul(flat, self.rest[l.limb[2]].r)), 1.);
            if let (Some(t), true) = (l.toe, tip != 0.) { super::super::act::turned_to(f, &mut p, t, norm(qmul(qmul(from.r, super::super::math::slerp(STILL, q, loose)), self.rest[t].r)), 1. - loose) }
        }
        p
    }
}

/// A leg reaches for a place with its foot. Its elbow or knee turns about the one line it turns about
/// at rest and no other, whatever way up the body is: it cannot bend the wrong way.
fn hinged(f: &Figure, rest: &[Trs], p: &mut [Trs], [up, mid, end]: [usize; 3], to: V3) {
    use relay_mesh::math::{cross, dot, unit};
    let g = globals(&f.joints, p);
    let (a, b, c) = (g[up].t, g[mid].t, g[end].t);
    let (la, lb) = (len(sub(b, a)), len(sub(c, b)));
    // The line it turns about, at rest.
    let (u, v) = (unit(sub(rest[mid].t, rest[up].t)), unit(sub(rest[end].t, rest[mid].t)));
    let pin = cross(u, v);
    if la < 1e-5 || lb < 1e-5 || len(pin) < 1e-3 { return bend(f, p, [up, mid, end], to, None, 1., 0.) }
    let pin = unit(pin);
    let way = sub(to, a);
    let d = len(way).clamp((la - lb).abs() + 1e-4, (la + lb) * 0.9995);
    let dir = unit(way);
    // Which side the joint is on: that of the bone above it now, carried along with the line of the leg.
    let line = unit(sub(c, a));
    let now = turn(qmul(g[up].r, inv(rest[up].r)), pin);
    let side = cross(line, now);
    let out = turn(super::super::math::between(line, dir), side);
    let out = sub(out, mul(dir, dot(out, dir)));
    if len(out) < 1e-4 { return bend(f, p, [up, mid, end], to, None, 1., 0.) }
    let out = unit(out);
    let x = (la * la - lb * lb + d * d) / (2. * d);
    let h = (la * la - x * x).max(0.).sqrt();
    let thigh = unit(add(mul(dir, x), mul(out, h)));
    let shin = unit(sub(mul(dir, d - x), mul(out, h)));
    // Bone and pin go together from where they were at rest.
    let pinned = cross(out, dir);
    let onto = |from: V3, to: V3| {
        let q = super::super::math::between(from, to);
        let (s, t) = (turn(q, pin), pinned);
        norm(qmul(axis(to, dot(cross(s, t), to).atan2(dot(s, t))), q))
    };
    super::super::act::turned_to(f, p, up, norm(qmul(onto(u, thigh), rest[up].r)), 1.);
    super::super::act::turned_to(f, p, mid, norm(qmul(onto(v, shin), rest[mid].r)), 1.);
    // The foot keeps the way it had.
    super::super::act::turned_to(f, p, end, g[end].r, 1.);
}

/// A knee or an elbow that would be in the floor goes round to its own side, as far as it must.
fn off_floor(f: &Figure, p: &mut [Trs], [up, mid, end]: [usize; 3], floor: f32, side: f32, heading: Q, by: f32) {
    let g = globals(&f.joints, p);
    let (a, b, c) = (g[up].t, g[mid].t, g[end].t);
    if b[2] >= floor || len(sub(c, a)) < 1e-4 { return }
    let line = relay_mesh::math::unit(sub(c, a));
    let foot = add(a, mul(line, relay_mesh::math::dot(sub(b, a), line)));
    let out = turn(heading, [side, 0., 0.]);
    // Whichever way round is by its own side.
    let at = |d: f32| add(foot, turn(axis(line, d.to_radians()), sub(b, foot)));
    let way = if relay_mesh::math::dot(sub(at(60.), foot), out) >= relay_mesh::math::dot(sub(at(-60.), foot), out) { 1. } else { -1. };
    // No further than its own side: past that it would bend the wrong way.
    let d = (1..=32).map(|i| i as f32 * 3.).find(|d| at(way * d)[2] >= floor).unwrap_or(96.);
    let (mut lo, mut hi) = (d - 3., d);
    for _ in 0..6 { let m = (lo + hi) / 2.; if at(way * m)[2] >= floor { hi = m } else { lo = m } }
    // All of the leg swings, about the line from hip to foot: turned at the joint alone it would be wrung.
    super::super::act::turned_to(f, p, up, norm(qmul(axis(line, (way * hi * by).to_radians()), g[up].r)), 1.);
}

/// A performance of it: keys on a line, where the body has gone, and what is told of it.
struct Show { keys: Vec<(f64, [f32; N], Ease)>, now: f64, gone: Vec<(f64, [f32; 4], Ease)>, step: [Vec<(f64, [f32; 5], Ease)>; 4], events: Vec<Event>, tossed: Vec<[f64; 2]>, wings: Vec<(f64, [f32; 1], Ease)>, did: Vec<serde_json::Value> }

impl Show {
    fn key(&mut self, t: f64, p: &Pose, e: Ease) {
        self.keys.retain(|k| (k.0 - t).abs() > 1e-6);
        self.keys.push((t, p.flat(), e));
        self.keys.sort_by(|a, b| a.0.total_cmp(&b.0));
    }
    fn event(&mut self, name: &str, t: f64, long: Option<f64>, bone: Option<&str>) { self.events.push(Event { name: name.into(), t: t as f32, long: long.map(|l| l as f32), bone: bone.map(str::to_string) }) }
}

pub fn play(f: &Figure, c: &mut Clip, plays: &[Play], fresh: bool, long: bool, first: Option<Vec<Trs>>) -> Result<(), String> {
    let b = Beast::new(f)?;
    let pace = b.slow;
    let fps = c.fps as f64;
    let whole = c.length() as f64;
    let floor = c.stage.floor.unwrap_or(0.);
    // It goes on from where it stands and faces.
    let root = first.as_ref().map_or(Trs::at([0., 0., floor]), |p| {
        let g = globals(&f.joints, p)[b.pelvis];
        let q = super::super::whole::yaw_of(qmul(g.r, inv(b.rest[b.pelvis].r)));
        let d = sub(g.t, turn(q, b.rest[b.pelvis].t));
        Trs { t: [d[0], d[1], floor], r: q, s: [1.; 3] }
    });
    let mut s = Show { keys: vec![(0., Pose::STANDS.flat(), Ease::Smooth)], now: 0., gone: vec![(0., [0.; 4], Ease::Smooth)], step: Default::default(), events: Vec::new(), tossed: Vec::new(), wings: vec![(0., [0.], Ease::Smooth)], did: Vec::new() };
    for p in plays {
        let from = s.now;
        one(&b, &mut s, p, if fresh && long && plays.len() == 1 { Some(whole) } else { None })?;
        s.did.push(json!({"act": serde_json::to_value(p.what).unwrap_or_default(), "kind": p.kind, "from": super::round(from), "to": super::round(s.now)}));
    }
    if fresh && long && whole > s.now + 0.5 / fps { s.now = whole }
    if fresh && long && whole + 0.75 / fps < s.now { return Err(format!("its acts take {:.2} s and the clip is {whole:.2} s long: give the clip no length, or the acts their `seconds`", s.now)) }
    let n = (s.now * fps).round() as usize + 1;
    let end = s.now;
    // Life in all of it: breath, a tail that is never still, ears that turn to what they hear.
    let mut dice = Dice::new(plays[0].seed);
    let waves: Vec<Waves> = (0..5).map(|k| Waves::new(&mut dice, end, [5., 2.6, 3.4, 6., 1.7][k] * pace, [2.4, 1.1, 1.3, 2.8, 0.8][k] * pace)).collect();
    let breaths = (end / (2.6 * pace)).round().max(1.);
    let flicks: Vec<(f64, usize)> = (0..(end / 1.9).ceil() as usize).filter_map(|i| { let t = (i as f64 + dice.roll() as f64) * 1.9; (t > 0.25 && t < end - 0.3).then(|| (t, usize::from(dice.roll() < 0.5))) }).collect();
    let round = c.looped;
    // Thrown it does none of that; it leaves off a little before, and takes it up again after.
    let calm = |t: f64| s.tossed.iter().map(|w| (((w[0] - t).max(t - w[1]) / (0.25 * pace)).clamp(0., 1.)) as f32).fold(1f32, f32::min);
    let at = |t: f64| -> Pose {
        let t0 = if round { t.rem_euclid(end.max(1e-6)) } else { t.clamp(0., end) };
        let mut p = Pose::of(&along(&s.keys, t0, None));
        let u = (t0 / end.max(1e-6)) as f32;
        let k = calm(t0);
        let breath = ((t0 / end.max(1e-6) * breaths * std::f64::consts::TAU).sin()) as f32;
        p.back[0] += 0.9 * breath * k;
        p.neck[0] += -0.8 * breath * k + 1.6 * waves[0].at(u) * k;
        p.at[2] += 0.004 * breath * k;
        p.neck[1] += 1.8 * waves[3].at(u) * k;
        p.tail[1] += 13. * waves[1].at(u) * k;
        p.tail[0] += 5. * waves[2].at(u) * k;
        p
    };
    let gone = |t: f64| along(&s.gone, t.clamp(0., end), None);
    // The ground stays under what falls on it.
    let fell = s.tossed.iter().any(|w| w[1] > 1e5);
    let mut frames = Vec::with_capacity(n);
    for i in 0..n {
        let t = i as f64 / fps;
        let g = gone(t);
        let here = root.then(&Trs { t: [g[0], g[1], g[2]], r: axis([0., 0., 1.], g[3].to_radians()), s: [1.; 3] });
        let feet = |k: usize, p: &Pose| -> (V3, f32, f32) {
            let own = p.feet[k];
            let Some(l) = &b.legs[k] else { return ([0.; 3], 0., 1.) };
            let a = b.rest[l.limb[2]].t;
            // Where it stands on the ground: where it last stepped to.
            let v = if s.step[k].is_empty() { [0.; 5] } else { along(&s.step[k], t.clamp(0., end), None) };
            let side = if k.is_multiple_of(2) { 1. } else { -1. };
            // Letting go it is drawn in under the body, not lifted off the ground.
            let up = if fell { 0. } else { let x = own[2].max(0.) * (1. - own[4]); x / (1. + (x / 0.45).powi(2)).sqrt() };
            let on = root.point([a[0] + v[0] + own[0] * b.leg * side * (1. - own[4]), a[1] + v[1] - own[1] * b.leg * (1. - own[4]), a[2] + v[2] + up * b.leg]);
            // Tipped, it rolls over its toes and stays where it stands.
            let tip = own[3] + v[3];
            let of_toe = l.toe.map_or([0.; 3], |t| sub(a, b.rest[t].t));
            let by = if tip < 0. { let d = sub(turn(axis([1., 0., 0.], tip.to_radians()), of_toe), of_toe); [d[0], d[1], d[2].max(l.sole.clear(tip as f64, 0.) - a[2])] } else { let [back, up] = l.sole.roll(tip as f64); [0., back, up - l.sole.roll(0.)[1]] };
            let on = add(on, turn(root.r, by));
            (on, own[3] + v[3], if b.two && k < 2 { 1. } else { (own[4] + v[4]).clamp(0., 1.) })
        };
        let mut p = b.pose(at, t, feet, &here, |k| { let u = ((t - 0.07 * k as f64) / end.max(1e-6)).rem_euclid(1.) as f32; [0., 5. * waves[4].at(u) * calm(t)] }, floor);
        if b.gear.winged() {
            // Shut along it but where an act spreads them; they lift as it breathes.
            let open = along(&s.wings, t.clamp(0., end), None)[0];
            let breath = (t / end.max(1e-6) * breaths * std::f64::consts::TAU).sin() as f32;
            b.gear.fold(f, &mut p, (open + 0.012 * breath * calm(t) + 0.012).clamp(0., 1.));
        }
        for (when, side) in &flicks {
            let x = ((t - when) / 0.09) as f32;
            if let Some((j, d)) = b.ears.iter().find(|e| (e.1 > 0.) == (*side == 0)) { let v = (-x * x).exp() * 22. * calm(t); p[*j].r = norm(qmul(p[*j].r, qmul(inv(b.rest[*j].r), qmul(axis([0., 0., 1.], (v * d).to_radians()), b.rest[*j].r)))) }
        }
        // Fallen, nothing of it is in the floor.
        if s.tossed.iter().any(|w| w[1] > 1e5 && t > w[0]) {
            let low = f.posed(&p, &[]).iter().map(|v| v[2]).fold(f32::MAX, f32::min);
            if low < floor { let g = globals(&f.joints, &p); let up = Trs { t: add(g[b.pelvis].t, [0., 0., floor - low]), ..g[b.pelvis] }; p[b.pelvis] = up.from(&f.joints[b.pelvis].parent.map_or(Trs::HERE, |k| g[k])) }
        }
        frames.push(p);
    }
    if round { let a = frames[0].clone(); frames[n - 1] = a }
    let base = if fresh { 0 } else { c.frames.len() - 1 };
    let begin = base as f32 / c.fps;
    if let (Some(first), true) = (&first, base > 0 || first.is_some()) {
        // Led out of the pose it had.
        let k = ((0.25 * pace * fps) as usize).clamp(1, n);
        for (i, p) in frames.iter_mut().enumerate().take(k) { let x = super::quick(i as f32 / k as f32); *p = first.iter().zip(&*p).map(|(a, b)| a.mix(b, x)).collect() }
    }
    c.frames.truncate(base);
    c.frames.append(&mut frames);
    c.events.extend(s.events.iter().map(|e| Event { t: e.t + begin, ..e.clone() }));
    c.tossed.extend(s.tossed.iter().map(|w| w.map(|t| t as f32 + begin)));
    if !c.morphs.is_empty() { let last = c.morphs.last().cloned().unwrap_or_default(); c.morphs.resize(base + n, last) }
    super::super::face::lives(f, c, plays, &s.did, begin as f64);
    // Its lips go up off its teeth as its ears go back, and its nose works as it smells.
    let (snarl, sniff) = (super::super::face::shapes(f, "snarl"), super::super::face::shapes(f, "sniff"));
    if !c.morphs.is_empty() && !(snarl.is_empty() && sniff.is_empty()) {
        for i in 0..n {
            let t = i as f64 / fps;
            let angry = super::quick(((at(t).ears - 14.) / 18.).clamp(0., 1.)) * if s.tossed.iter().any(|w| w[1] > 1e5 && t > w[0] + 0.5) { 0. } else { 1. };
            snarl.iter().for_each(|k| super::super::face::raise(c, base + i, *k, angry));
            let nosing = plays.iter().zip(&s.did).any(|(p, d)| p.kind == "sniff" && (d["from"].as_f64().unwrap_or(0.) + 0.4 * pace..d["to"].as_f64().unwrap_or(0.) - 0.4 * pace).contains(&t));
            if nosing { sniff.iter().for_each(|k| super::super::face::raise(c, base + i, *k, (0.5 + 0.5 * (t * 17.).sin()) as f32)) }
        }
    }
    c.did.push(json!({"acts": s.did}));
    Ok(())
}

/// Off the ground at a moment, for so long and as fast up as that asks, `far` ahead; each foot down where it stood, on from there.
fn leap(b: &Beast, s: &mut Show, [off, air, v]: [f64; 3], far: f32, here: [f32; 4], downs: [f64; 4]) {
    let t = s.now;
    s.gone.push((off, here, Ease::Linear));
    let u = turn(axis([0., 0., 1.], here[3].to_radians()), [0., -far, 0.]);
    for i in 1..=8 { let x = i as f64 / 8.; let z = (v * x * air - 9.81 * (x * air).powi(2) / 2.) as f32; s.gone.push((off + x * air, [here[0] + u[0] * x as f32, here[1] + u[1] * x as f32, here[2] + z, here[3]], Ease::Linear)) }
    for (k, down) in downs.into_iter().enumerate().skip(if b.two { 2 } else { 0 }) {
        let own = along(&s.step[k].iter().copied().chain([(0., [0.; 5], Ease::Hold)]).collect::<Vec<_>>(), t, None);
        s.step[k].push((off, own, Ease::Hold));
        s.step[k].push((off + air * 0.45, [own[0] + u[0], own[1] + u[1], own[2], 0., 0.], Ease::Hold));
        let bone = b.legs[k].as_ref().map(|l| b.f.joints[l.limb[2]].name.clone());
        s.event("footstep", down, None, bone.as_deref());
    }
}

fn one(b: &Beast, s: &mut Show, p: &Play, whole: Option<f64>) -> Result<(), String> {
    let g = Pose::STANDS;
    let t = s.now;
    let f = p.power.clamp(0.3, 2.) as f32;
    let pace = b.slow;
    let at = |x: f64| t + x * pace;
    let kind = p.kind.as_str();
    let here = along(&s.gone, t, None);
    s.key(t, &g, Ease::Smooth);
    let head = b.f.joints[b.head].name.clone();
    let foot = |k: usize| b.legs[k].as_ref().map(|l| b.f.joints[l.limb[2]].name.clone());
    // Wings: shut, spread by so much between two moments, shut again.
    let spread = |s: &mut Show, from: f64, to: f64, much: f32| { let e = Ease::Smooth; s.wings.extend([(from, [0.], e), (from + 0.30 * pace, [much], e), (to.max(from + 0.32 * pace), [much * 0.92], e), (to.max(from + 0.32 * pace) + 0.55 * pace, [0.], e)]) };
    // With no kind told it bites.
    if p.what == What::Strike && !["", "slash"].contains(&kind) && !STRIKES.contains(&kind) { return Err(format!("strike({kind:?}) is for a person's body, on two legs with hands; a beast's has {}", STRIKES.join(", "))) }
    match p.what {
        What::Idle | What::Stance => {
            let long = p.seconds.or(whole).unwrap_or(6. * pace);
            // However large and slow, it looks about once in the time there is.
            let pace = pace.min(long / 3.4);
            let mut dice = Dice::new(p.seed);
            // Weight over to one side and back, and a look about, a sniff at the ground now and then.
            let mut x = t + 0.6 * pace;
            let mut side = if dice.roll() < 0.5 { 1. } else { -1. };
            while x < t + long - 1.6 * pace {
                let mut q = g;
                q.at = [0.035 * side, 0.01, -0.012];
                q.body = [0., 1.5 * side, 1.5 * side];
                let what = dice.roll();
                if what < 0.62 { q.neck = [dice.within(-10., 4.), side * dice.within(12., 30.)]; q.head = [dice.within(-6., 6.), side * dice.within(6., 16.), side * dice.within(-6., 8.)]; q.back[1] = side * 4. }
                else if what < 0.8 { q.neck = [dice.within(18., 34.), side * 8.]; q.head = [10., side * 6., 0.]; q.back[0] = 5. }
                s.key(x + 0.4 * pace, &q, Ease::Smooth);
                let hold = dice.within(0.5, 1.5) as f64 * pace;
                let mut r = q; r.neck[1] *= 0.93; r.neck[0] += 1.5; r.at[0] *= 1.05;
                s.key((x + 0.4 * pace + hold).min(t + long - 0.7 * pace), &r, Ease::Smooth);
                x += 0.4 * pace + hold + dice.within(0.5, 1.4) as f64 * pace;
                side = -side;
            }
            s.now = t + long;
            s.key(s.now, &g, Ease::Smooth);
        }
        What::Look => {
            let (yaw, up) = match &p.at {
                Some(Spot::At(v)) => { let h = add(b.rest[b.head].t, [here[0], here[1], here[2]]); let d = sub(v.map(|x| x as f32), h); (d[0].atan2(-d[1]).to_degrees() - here[3], d[2].atan2(d[0].hypot(d[1])).to_degrees()) }
                Some(Spot::On(_)) => return Err("a creature looks at a place, (x, y, z), or a `way`".into()),
                None => (p.way.unwrap_or(0.) as f32, p.high.unwrap_or(0.) as f32),
            };
            if yaw.abs() > 130. { return Err(format!("look() is {:.0} degrees round: a neck and a back go to 130", yaw.abs())) }
            let mut q = g;
            q.neck = [-up * 0.5 - 4., yaw * 0.55]; q.head = [-up * 0.45, yaw * 0.3, yaw * 0.06]; q.back[1] = yaw * 0.15; q.ears = -8.;
            let mut m = g.mix(&q, 0.5); m.neck[0] += 4.;
            s.key(at(0.12), &m, Ease::Smooth);
            s.key(at(0.30), &g.mix(&q, 1.04), Ease::Smooth);
            s.key(at(0.42), &q, Ease::Smooth);
            let z = at(0.42) + if p.hold > 0. { p.hold } else { 0.9 * pace };
            s.key(z, &q, Ease::Smooth);
            s.now = z + 0.6 * pace;
            s.key(s.now, &g, Ease::Smooth);
        }
        What::Strike => match kind {
            "claw" if b.two => {
                // Its weight on one foot, the other drawn up and raked out and down.
                let (k, m) = if p.side == Some(0) { (2, 1.) } else { (3, -1.) };
                let mut w = g; w.at = [-0.15 * m, -0.05, -0.04]; w.body = [-8., 0., 2. * m]; w.neck = [8., 6. * m]; w.ears = 24.; w.tail = [8., 8. * m]; w.feet[k] = [-0.04, 0.12, 0.38, 34., 0.];
                let mut h = g; h.at = [-0.15 * m, 0.02, -0.05]; h.body = [-17., -5. * m, 3. * m]; h.neck = [14., 0.]; h.head = [6., 0., 0.]; h.jaw = 24.; h.ears = 34.; h.tail = [-2., 12. * m]; h.feet[k] = [-0.06, 0.58, 0.50, -30., 0.];
                let mut o = h; o.at = [-0.13 * m, 0.08, -0.08]; o.body = [3., -7. * m, 0.]; o.neck = [2., 0.]; o.feet[k] = [-0.06, 0.42, 0.06, -4., 0.];
                s.key(at(0.28), &w, Ease::Smooth); s.key(at(0.35), &w.mix(&g, -0.05), Ease::Smooth); s.key(at(0.46), &h, Ease::Smooth); s.key(at(0.58), &o, Ease::Smooth);
                let mut up = o.mix(&g, 0.45); up.feet[k] = [-0.03, 0.20, 0.14, 14., 0.]; s.key(at(0.76), &up, Ease::Smooth);
                let mut e = g; e.at[0] = -0.05 * m; s.key(at(0.92), &e, Ease::Smooth);
                let bone = foot(k);
                s.event("hit", at(0.42), Some(0.14 * pace), bone.as_deref());
                s.event("footstep", at(0.92), None, bone.as_deref());
                s.now = at(1.15); s.key(s.now, &g, Ease::Stop);
            }
            "pounce" if b.two => {
                // Down on its haunches and up, its feet thrown out before it, and down on them with all it weighs.
                let far = p.far.map_or(3. * b.leg, |f| f as f32);
                let high = p.high.map_or(0.55 * b.leg, |h| h as f32).max(0.02);
                let v = (2. * 9.81 * high as f64).sqrt();
                let air = 2. * v / 9.81;
                let mut w = g; w.at = [0., -0.10, -0.24]; w.body = [14., 0., 0.]; w.neck = [-14., 0.]; w.head = [-2., 0., 0.]; w.ears = 22.; w.tail = [-8., 0.];
                for k in 2..4 { w.feet[k][3] = 8. }
                s.key(at(0.40), &w, Ease::Smooth); s.key(at(0.58), &w.mix(&g, -0.05), Ease::Smooth);
                let off = at(0.78);
                let mut o = g; o.at = [0., 0.20, 0.02]; o.body = [-6., 0., 0.]; o.neck = [-2., 0.]; o.jaw = 12.; o.ears = 30.; o.tail = [4., 0.];
                for k in 2..4 { o.feet[k][3] = 40. }
                s.key(off, &o, Ease::Smooth);
                let mut u = o; for k in 2..4 { u.feet[k] = b.kept(k, &o) }
                s.key(off + 0.13 * pace.max(0.4), &u, Ease::Linear);
                let mut m = g; m.body = [-20., 0., 0.]; m.neck = [18., 0.]; m.head = [4., 0., 0.]; m.jaw = 26.; m.ears = 34.; m.tail = [10., 0.]; m.feet = [[0., 0.10, 0.4, 0., 1.], [0., 0.10, 0.4, 0., 1.], [0.02, 0.36, 1.8, -24., 1.], [0.02, 0.30, 2.1, -24., 1.]];
                s.key(off + air * 0.52, &m, Ease::Smooth);
                let down = off + air;
                let mut l = g; l.at = [0., -0.12, -0.05]; l.body = [-8., 0., 0.]; l.neck = [12., 0.]; l.jaw = 30.; l.ears = 34.; l.tail = [6., 0.]; l.feet[2] = [0., 0.12, 0., 0., 0.];
                s.key(down, &l, Ease::Smooth);
                let mut q = g; q.at = [0., -0.02, -0.27]; q.body = [17., 0., 0.]; q.neck = [6., 0.]; q.head = [-6., 0., 0.]; q.jaw = 6.; q.ears = 30.; q.tail = [-14., 0.]; q.feet[2] = l.feet[2];
                s.key(down + 0.15 * pace, &q, Ease::Smooth);
                leap(b, s, [off, air, v], far, here, [down; 4]);
                spread(s, off - 0.30 * pace, down, 0.8);
                s.event("takeoff", off, None, None);
                s.event("hit", down - 0.05 * pace, Some(0.14 * pace), foot(3).as_deref());
                s.tossed.push([off - 0.03, down + 0.03]);
                let mut e = g; e.feet[2] = l.feet[2]; e.neck = [4., 0.]; e.ears = 8.;
                s.key(down + 0.55 * pace, &e, Ease::Smooth);
                let mut n = g; n.at[0] = -0.06; n.feet[2] = [0., 0.05, 0.10, 16., 0.];
                s.key(down + 0.70 * pace, &n, Ease::Smooth);
                s.now = down + 0.90 * pace;
                s.key(s.now, &g, Ease::Stop);
            }
            "claw" => {
                let k = match p.side { Some(0) => 0, _ => 1 };
                let m = if k == 0 { 1. } else { -1. };
                let mut w = g; w.at = [-0.07 * m, -0.10, -0.03]; w.body = [-6., 0., 0.]; w.neck = [-12., 8. * m]; w.ears = 24.; w.feet[k] = [0.10, 0.10, 0.36, 40., 0.];
                let mut h = g; h.at = [-0.05 * m, 0.10, -0.05]; h.body = [5., -5. * m, 0.]; h.back = [4., -8. * m]; h.neck = [2., -8. * m]; h.jaw = 12.; h.ears = 34.; h.feet[k] = [-0.16, 0.62, 0.34, -8., 0.];
                let mut o = h; o.feet[k] = [-0.34, 0.40, 0.14, 10., 0.]; o.body[1] = -9. * m; o.back[1] = -11. * m;
                s.key(at(0.26), &w, Ease::Smooth); s.key(at(0.32), &w.mix(&g, -0.05), Ease::Smooth); s.key(at(0.44), &h, Ease::Smooth); s.key(at(0.52), &o, Ease::Smooth);
                let mut e = g; e.feet[k][2] = 0.; s.key(at(0.80), &e, Ease::Smooth);
                let bone = foot(k);
                s.event("hit", at(0.40), Some(0.10 * pace), bone.as_deref());
                s.event("footstep", at(0.80), None, bone.as_deref());
                s.now = at(1.05); s.key(s.now, &g, Ease::Stop);
            }
            "pounce" => {
                // Down on its haunches, a leap as gravity has it, and down on its fore feet first.
                let far = p.far.map_or(1.5 * (b.long + b.leg), |f| f as f32);
                let high = p.high.map_or((0.42 * b.leg).max(0.10), |h| h as f32).max(0.02);
                let v = (2. * 9.81 * high as f64).sqrt();
                let air = 2. * v / 9.81;
                let mut w = g; w.at = [0., -0.20, -0.26]; w.body = [-3., 0., 0.]; w.back = [6., 0.]; w.neck = [18., 0.]; w.head = [-18., 0., 0.]; w.ears = 22.; w.tail = [6., 0.];
                for k in 2..4 { w.feet[k][3] = 10. }
                s.key(at(0.40), &w, Ease::Smooth);
                let mut wl = w; wl.at[0] = 0.03; wl.tail[1] = 26.; s.key(at(0.52), &wl, Ease::Smooth);
                wl.at[0] = -0.03; wl.tail[1] = -26.; s.key(at(0.64), &wl, Ease::Smooth);
                let off = at(0.80);
                let mut o = g; o.at = [0., 0.24, 0.02]; o.body = [-22., 0., 0.]; o.back = [-10., 0.]; o.neck = [6., 0.]; o.head = [8., 0., 0.]; o.jaw = 10.; o.ears = 30.; o.tail = [-10., 0.];
                o.feet[0] = [0., 0.22, 0.5, 30., 1.]; o.feet[1] = [0., 0.30, 0.4, 30., 1.];
                for k in 2..4 { o.feet[k][3] = 46. }
                s.key(off, &o, Ease::Smooth);
                // Stretched out it is off the ground: its hind feet go with it from there, not held till a leg snaps straight.
                let mut u = o; for k in 2..4 { u.feet[k] = b.kept(k, &o) }
                s.key(off + 0.06 * pace.max(0.4), &u, Ease::Linear);
                let mut m = o; m.at = [0., 0.10, 0.]; m.body = [-4., 0., 0.]; m.back = [-6., 0.]; m.feet[0] = [0., 0.34, 0.9, 6., 1.]; m.feet[1] = [0., 0.38, 0.8, 6., 1.]; m.feet[2] = [0., -0.34, 0.3, 40., 1.]; m.feet[3] = [0., -0.40, 0.2, 40., 1.];
                s.key(off + air * 0.45, &m, Ease::Smooth);
                let down = off + air;
                let mut l = g; l.at = [0., 0.05, 0.]; l.body = [11., 0., 0.]; l.back = [8., 0.]; l.neck = [-8., 0.]; l.head = [6., 0., 0.]; l.jaw = 30.; l.ears = 34.; l.tail = [-24., 0.];
                l.feet[0] = [0., 0.10, 0., 0., 0.]; l.feet[1] = [0., 0.16, 0., 0., 0.]; l.feet[2] = [0., 0.05, 0.7, 20., 1.]; l.feet[3] = [0., 0., 0.6, 20., 1.];
                s.key(down, &l, Ease::Smooth);
                let hind = down + 0.13 * pace;
                let mut q = g; q.at = [0., 0.08, -0.24]; q.body = [7., 0., 0.]; q.back = [10., 0.]; q.neck = [20., 0.]; q.head = [4., 0., 0.]; q.jaw = 4.; q.ears = 30.; q.feet[2] = [0., 0.06, 0., 8., 0.]; q.feet[3] = [0., 0., 0., 8., 0.]; q.feet[0] = [0., 0.10, 0., 0., 0.]; q.feet[1] = [0., 0.16, 0., 0., 0.];
                s.key(hind, &q.mix(&l, 0.25), Ease::Smooth);
                s.key(hind + 0.12 * pace, &q, Ease::Smooth);
                leap(b, s, [off, air, v], far, here, [down, down, hind, hind]);
                spread(s, off - 0.30 * pace, hind, 0.8);
                s.event("takeoff", off, None, None);
                s.event("hit", down - 0.05 * pace, Some(0.14 * pace), Some("forefoot_r"));
                s.tossed.push([off - 0.03, hind + 0.03]);
                s.now = hind + 0.75 * pace;
                let mut e = q; e.at = [0., 0.02, -0.05]; e.body = [2., 0., 0.]; e.neck = [4., 0.]; e.ears = 8.;
                s.key(hind + 0.42 * pace, &e, Ease::Smooth);
                s.key(s.now, &Pose { feet: q.feet, ..g }, Ease::Stop);
                // Small steps put its feet where they stand.
                let mut m = Pose { feet: q.feet, ..g }; m.feet[1] = [0., 0.08, 0.12, 16., 0.]; m.feet[2] = [0., 0.03, 0.10, 16., 0.];
                s.key(s.now + 0.12 * pace, &m, Ease::Smooth);
                let mut m2 = g; m2.feet[0] = [0., 0.05, 0.12, 16., 0.];
                s.key(s.now + 0.24 * pace, &m2, Ease::Smooth);
                s.now += 0.40 * pace;
                s.key(s.now, &g, Ease::Stop);
            }
            _ => {
                // Drawn back, mouth open late; the head goes first, the body after it, and shut on it.
                let m = if p.side == Some(0) { 1. } else { -1. };
                let mut w = g; w.at = [0., -0.16 * f, -0.07]; w.body = [-4., 0., 0.]; w.back = [-3., 4. * m]; w.neck = [-24., 6. * m]; w.head = [16., 0., 0.]; w.jaw = 6.; w.ears = 34.; w.tail = [-8., 0.];
                s.key(at(0.26), &w, Ease::Smooth);
                let mut w2 = w.mix(&g, -0.06); w2.jaw = 12.; s.key(at(0.33), &w2, Ease::Smooth);
                let mut o = g; o.at = [0., 0.14 * f, -0.05]; o.body = [4., 0., 0.]; o.back = [5., -3. * m]; o.neck = [16., -4. * m]; o.head = [-14., 0., 14. * m]; o.jaw = 36.; o.ears = 40.; o.tail = [-14., 0.];
                // On two legs all of it goes down and ahead over its hips.
                if b.two { o.body[0] = 14.; o.tail[0] = 6. }
                s.key(at(0.43), &o, Ease::Smooth);
                let mut h = o; h.at[1] = 0.22 * f; h.neck[0] = 22.; h.head = [-4., 0., 10. * m]; h.jaw = 3.;
                s.key(at(0.485), &h, Ease::Smooth);
                let mut r = h; r.neck[1] = 16. * m; r.head[1] = 14. * m; r.head[2] = -10. * m; r.jaw = 5.; s.key(at(0.60), &r, Ease::Smooth);
                r.neck[1] = -14. * m; r.head[1] = -12. * m; r.head[2] = 10. * m; r.at[1] = 0.10 * f; s.key(at(0.72), &r, Ease::Smooth);
                let mut e = g; e.at = [0., -0.03, -0.02]; e.neck = [-6., 0.]; e.ears = 16.; s.key(at(0.94), &e, Ease::Smooth);
                s.event("hit", at(0.44), Some(0.08 * pace), Some(&head));
                s.now = at(1.2); s.key(s.now, &g, Ease::Stop);
            }
        },
        What::Hit => {
            let way = (p.way.unwrap_or(0.) as f32).to_radians();
            // Thrown away from where it comes: to its left, and ahead.
            let (x, y) = (-way.sin() * f, -way.cos() * f);
            let mut h = g; h.at = [0.09 * x, 0.12 * y, -0.05 * f]; h.body = [-3. * y, 4. * x, -6. * x]; h.back = [-4. * y, 6. * x]; h.neck = [-14. * -y - 6., -16. * x]; h.head = [12., -10. * x, 12. * x]; h.jaw = 24.; h.ears = 44.; h.tail = [22., 0.];
            s.key(at(0.07), &h, Ease::Smooth);
            let mut l = h; l.at[2] = -0.12 * f; l.neck = [10., -8. * x]; l.head = [-4., -6. * x, 0.]; l.jaw = 10.; s.key(at(0.20), &l, Ease::Smooth);
            s.key(at(0.45), &l.mix(&g, 0.72), Ease::Smooth);
            s.event("hurt", at(0.), None, None);
            spread(s, t, at(0.20), 0.22);
            s.now = at(0.45 + 0.35 * f as f64); s.key(s.now, &g, Ease::Stop);
        }
        What::Fall => {
            // Its legs go, it comes down on its side and lies there.
            let m = if p.side == Some(0) { 1. } else { -1. };
            let lie = b.down[1];
            let mut a = g; a.at = [0.05 * m, 0.02, -0.10]; a.body = [8., 0., 8. * -m]; a.neck = [-14., 10. * m]; a.head = [8., 0., 14. * m]; a.jaw = 18.; a.ears = 34.;
            s.key(at(0.16), &a, Ease::Smooth);
            let mut k = g; k.at = [0.16 * m, 0., -0.45]; k.body = [6., 0., -34. * m]; k.back = [6., 6. * m]; k.neck = [8., 14. * m]; k.head = [4., 0., 0.]; k.jaw = 12.; k.ears = 26.;
            // They fold under it: what bore it gives way first.
            for i in 0..4 { k.feet[i] = [0., [0.10, 0.16, 0.05, -0.05][i], 2.2, 24., 0.9] }
            for i in 0..4 { a.feet[i] = [0., 0., 0., 0., 0.12] }
            s.key(at(0.42), &k, Ease::Smooth);
            let mut d = g; d.at = [0.42 * m, 0., lie]; d.body = [0., 4. * m, -86. * m]; d.back = [4., 0.]; d.neck = [6., 0.]; d.head = [4., 0., 0.]; d.jaw = 9.; d.tail = [0., 0.];
            for i in 0..4 { d.feet[i] = [0., [0.18, 0.02, -0.02, -0.16][i], [0.5, 0.9, 0.4, 0.8][i], 20., 1.] }
            let mut hit = d; hit.at[2] = lie - 0.01; hit.neck = [-6., -12. * m]; s.key(at(0.70), &hit, Ease::Smooth);
            let mut bounce = d; bounce.at[2] += 0.02; bounce.neck = [2., 6. * m]; s.key(at(0.82), &bounce, Ease::Smooth);
            s.key(at(0.98), &d, Ease::Smooth);
            s.event("fall", at(0.68), None, None);
            s.wings.extend([(t, [0.], Ease::Smooth), (at(0.45), [0.35], Ease::Smooth), (at(1.0), [0.16], Ease::Smooth)]);
            s.tossed.push([at(0.08), 1e6]);
            s.now = at(1.1) + p.hold.max(0.4);
            s.key(s.now, &d, Ease::Stop);
        }
        What::Gesture => {
            let hold = |usual: f64| if p.hold > 0. { p.hold } else { usual * pace };
            match kind {
                "howl" | "roar" => {
                    let howl = kind == "howl";
                    let mut w = g; w.at = [0., -0.04, -0.03]; w.neck = [14., 0.]; w.head = [12., 0., 0.]; w.ears = 10.;
                    s.key(at(0.32), &w, Ease::Smooth);
                    let mut h = g; h.at = [0., if howl { -0.05 } else { 0.05 }, 0.]; h.body = [if howl { -5. } else { -2. }, 0., 0.]; h.neck = [if howl { -46. } else { -10. }, 0.]; h.head = [if howl { -34. } else { -10. }, 0., 0.]; h.jaw = if howl { 20. } else { 38. }; h.ears = 30.; h.tail = [if howl { 4. } else { -16. }, 0.];
                    s.key(at(0.62), &h.mix(&w, -0.04), Ease::Smooth); s.key(at(0.74), &h, Ease::Smooth);
                    let long = hold(1.3);
                    let mut i = 1; while (i as f64) * 0.12 * pace < long && !howl { let mut q = h; q.neck[1] = if i % 2 == 0 { 7. } else { -7. }; q.head[2] = q.neck[1]; s.key(at(0.74) + i as f64 * 0.12 * pace, &q, Ease::Smooth); i += 1 }
                    let mut z = h; z.neck[0] += 4.; z.jaw *= 0.8; s.key(at(0.74) + long, &z, Ease::Smooth);
                    s.event(kind, at(0.60), Some(long), Some(&head));
                    if !howl { spread(s, at(0.30), at(0.74) + long, 0.75) }
                    s.now = at(1.35) + long; s.key(s.now, &g, Ease::Stop);
                }
                "sit" | "lie" => {
                    // Hips down first; a body that lies puts its elbows down after.
                    let mut q = g; q.at = [0., -0.10, -0.26]; q.body = [-24., 0., 0.]; q.back = [-6., 0.]; q.neck = [16., 0.]; q.head = [10., 0., 0.]; q.tail = [24., 0.];
                    for k in 2..4 { q.feet[k] = [0.07, 0.16, 0., laid(b.steep[k], 22.), 0.] }
                    if kind == "lie" { q.at = [0., 0.02, b.down[0]]; q.body = [-3., 0., 0.]; q.back = [2., 0.]; q.neck = [-4., 0.]; q.head = [4., 0., 0.]; for k in 0..4 { let tip = laid(b.steep[k], 14.); q.feet[k] = if k < 2 { [0.04, 0.50 - 0.05 * k as f32, 0., tip, 0.] } else { [0.10, b.under, 0., tip, 0.] } } }
                    // One on two legs has them folded under it either way, as a bird has.
                    if b.two { q = g; q.at = [0., 0.02, b.down[0] - 0.050]; q.body = [if kind == "sit" { -5. } else { 0. }, 0., 0.]; for k in 0..2 { q.feet[k] = [0., 0.12, 1.5, 0., 1.] } q.neck = [if kind == "sit" { 4. } else { 14. }, 0.]; q.tail = [-6., 0.]; for k in 2..4 { q.feet[k] = [0.08, b.under, 0., laid(b.steep[k], 12.), 0.] } b.off_knees(&mut q) }
                    // Its feet step to where they will be, one after another, and back again as it gets up.
                    let stepped = |x: f32, down: bool| -> Pose {
                        let mut p = g.mix(&q, super::quick(x));
                        for k in 0..4 {
                            // Getting up they are where they stand before it is.
                            let on = if down { (x - [0.45, 0.60, 0.05, 0.22][k]) / 0.36 } else { (x - [0.62, 0.52, 0.40, 0.28][k]) / 0.32 }.clamp(0., 1.);
                            let y = super::quick(on);
                            for i in 0..2 { p.feet[k][i] = q.feet[k][i] * y }
                            p.feet[k][2] = if b.two && k < 2 { q.feet[k][2] * y } else { (if down { 0.34 } else { 0.40 }) * (q.feet[k][1].abs() + q.feet[k][0].abs()).min(0.4) * (std::f32::consts::PI * on).sin() };
                        }
                        p
                    };
                    let mut w = g; w.at = [0., -0.03, 0.01]; w.neck = [-8., 0.]; s.key(at(0.16), &w, Ease::Smooth);
                    for i in 1..=8 { let x = i as f64 / 8.; s.key(at(0.16 + 0.54 * x), &stepped(x as f32, true), if i == 8 { Ease::Smooth } else { Ease::Linear }) }
                    let mut low = q; low.at[2] -= 0.012; low.neck[0] += 3.; s.key(at(0.78), &low, Ease::Smooth); s.key(at(0.94), &q, Ease::Smooth);
                    let z = at(0.94) + hold(2.);
                    s.key(z, &q, Ease::Smooth);
                    for i in 1..=8 { let x = i as f64 / 8.; let mut p = stepped(1. - x as f32, false); let y = (std::f64::consts::PI * x).sin() as f32; p.at[1] += 0.06 * y; p.neck[0] += 8. * y; s.key(z + 0.60 * pace * x, &p, if i == 8 { Ease::Smooth } else { Ease::Linear }) }
                    // Up, it goes a little past and comes back, its head last.
                    let mut o = g; o.at = [0., 0.012, 0.008]; o.neck = [-5., 0.]; o.back = [-1.5, 0.]; o.tail = [-4., 0.]; s.key(z + 0.76 * pace, &o, Ease::Smooth);
                    s.now = z + 1.10 * pace; s.key(s.now, &g, Ease::Stop);
                }
                "shake_off" => {
                    // From the nose back to the tail, quick.
                    let n = 9;
                    let mut w = g; w.at = [0., 0., -0.05]; w.neck = [14., 0.]; w.head = [4., 0., 0.]; w.ears = 12.; s.key(at(0.22), &w, Ease::Smooth);
                    for i in 0..n { let a = if i % 2 == 0 { 1. } else { -1. } * (1. - (i as f32 / n as f32 - 0.35).abs()); let mut q = w; q.head[2] = 30. * a; q.head[1] = 6. * a; q.neck[1] = 9. * a; q.body[2] = 8. * a; q.back[1] = 4. * a; q.tail[1] = 40. * a; q.ears = 24. * a; s.key(at(0.32 + 0.075 * i as f64), &q, Ease::Smooth) }
                    s.now = at(0.32 + 0.075 * n as f64 + 0.45); s.key(at(0.32 + 0.075 * n as f64 + 0.12), &g.mix(&w, 0.4), Ease::Smooth); s.key(s.now, &g, Ease::Stop);
                }
                "sniff" => {
                    let mut q = g; q.at = [0., 0.03, -0.07]; q.body = [5., 0., 0.]; q.back = [9., 0.]; q.neck = [44., 0.]; q.head = [-6., 0., 0.]; q.tail = [-6., 0.];
                    if b.two { q.at = [0., -0.08, -0.14]; q.body[0] = 28.; q.neck[0] = 52.; q.head[0] = 14.; q.tail[0] = 14.; b.off_ground(&mut q) }
                    s.key(at(0.55), &q, Ease::Smooth);
                    let long = hold(1.6);
                    let mut i = 1; while i as f64 * 0.26 * pace < long { let mut r = q; r.neck[1] = [10., -4., -13., 3.][i % 4]; r.neck[0] += [0., 3., 0., 3.][i % 4]; r.head[0] += [0., -5., 0., -5.][i % 4]; s.key(at(0.55) + i as f64 * 0.26 * pace, &r, Ease::Smooth); i += 1 }
                    s.now = at(1.15) + long; s.key(s.now, &g, Ease::Stop);
                }
                _ => return Err(format!("gesture({kind:?}) is for a person's body, on two legs with hands; a beast's has {}", GESTURES.join(", "))),
            }
        }
        _ => return Err("a beast has idle(), look(), strike(\"bite\", \"pounce\", \"claw\"), hurt(), fall(), gesture() and walk(), whose fast ones are a trot and a gallop".into()),
    }
    Ok(())
}

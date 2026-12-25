//! A foot stood up in a high heel. The ankle is turned down by the angle the heel and the foot's own
//! length ask, the toes lie flat on the ground, and between them the sole goes down in one curve:
//! less steep under the heel than under the instep, as a shoemaker's shank does.
//!
//! It is a map of places. A shoe, the skin in it and the cloth round it are all made on the flat
//! foot; what bends them is this, the same for all ([`Figure::raised`](crate::rig::Figure::raised)),
//! so nothing that lay beside something else lies in it afterwards. What stands upright on the floor,
//! a heel or a platform, is made as it stands and brought back ([`Arch::back`]) to be bent with the rest.
//!
//! No bone's axes turn: the foot's place for its toes is lower, that is all. So a clip that has a
//! foot flat on the floor, whoever made it, has the shoe flat on its heel and its ball.

use super::last::Foot;
use crate::rig::fitted::ease;
use relay_mesh::math::{add, dot, mul, sub, V3};

/// How steep a sole may be under the instep: a dancer on the tips of the toes is past it.
const STEEP: f32 = 62.;
/// How much of that it is under the heel.
const HEEL: f32 = 0.62;

#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Arch {
    o: V3,
    out: V3,
    ahead: V3,
    k: f32,
    long: f32,
    /// Ahead and up, from the back of the heel on the floor.
    ankle: [f32; 2],
    /// How far up from the heel its tendon is drawn along.
    tendon: f32,
    /// The sole of the foot, every [`STEP`] of its length from [`FROM`]: ahead, up, and how steep it goes down.
    line: Vec<[f32; 3]>,
    /// How far the foot is turned at the ankle, radians.
    pub turn: f32,
}

const STEP: f32 = 0.005;
const FROM: f32 = -1.5;
const TO: f32 = 3.;
/// How far under the ankle the tendon comes to the heel, of a foot of 26.5 cm.
const LOW: f32 = 0.045;

/// Turned down ahead by `a`.
fn down([y, z]: [f32; 2], a: f32) -> [f32; 2] {
    let (s, c) = a.sin_cos();
    [y * c + z * s, z * c - y * s]
}

/// How steep the sole is at a share of the foot's length, `b` that of its ball, of 1 at its steepest.
fn steep(t: f32, b: f32) -> f32 {
    (HEEL + (1. - HEEL) * ease((t - 0.10) / 0.32)) * (1. - ease((t - b + 0.145) / 0.26))
}

impl Arch {
    /// The foot with its heel `drop` higher than its ball, its toes `spring` radians up at their tips.
    pub fn new(f: &Foot, drop: f32, spring: f32) -> Result<Arch, f32> {
        let b = (f.ball[1] / f.long).clamp(0.62, 0.76);
        let line = |most: f32| -> Vec<[f32; 3]> {
            let step = STEP * f.long;
            let mut at = [FROM * f.long, 0.];
            (0..=((TO - FROM) / STEP).round() as usize).map(|i| {
                let t = FROM + i as f32 * STEP;
                let of = |t: f32| most * steep(t, b) - spring * ease((t - b - 0.07) / 0.24);
                let here = [at[0], at[1], of(t)];
                let (s, c) = of(t + STEP / 2.).sin_cos();
                at = [at[0] + step * c, at[1] - step * s];
                here
            }).collect()
        };
        let falls = |l: &[[f32; 3]]| -> f32 { let at = |t: f32| l[((t - FROM) / STEP).round() as usize][1]; at(0.12) - at(b + 0.10) };
        let (mut lo, mut hi) = (0f32, STEEP.to_radians());
        let most = falls(&line(hi));
        if drop > most { return Err(most) }
        for _ in 0..24 { let m = (lo + hi) / 2.; if falls(&line(m)) > drop { hi = m } else { lo = m } }
        let mut a = Arch { o: f.world([0.; 3]), out: f.way([1., 0., 0.]), ahead: f.way([0., 1., 0.]), k: f.k, long: f.long, ankle: [f.ankle[1], f.ankle[2]], tendon: (0.15 * f.k).min(0.6 * (f.knee[2] - f.ankle[2]) + LOW * f.k), line: line(hi), turn: 0. };
        // The leg stays: its ankle is where it was.
        let to = a.sole(a.ankle[0], a.ankle[1]);
        a.line.iter_mut().for_each(|l| { l[0] += a.ankle[0] - to[0]; l[1] += a.ankle[1] - to[1] });
        a.turn = a.on(a.ankle[0])[2];
        Ok(a)
    }

    /// The same for the other foot, where that is this one turned over.
    pub fn over(&self) -> Arch {
        let mut a = self.clone();
        for v in [&mut a.o, &mut a.out, &mut a.ahead] { v[0] = -v[0] }
        a
    }

    fn on(&self, y: f32) -> [f32; 3] {
        let x = ((y / self.long - FROM) / STEP).clamp(0., self.line.len() as f32 - 1.001);
        let (a, b) = (self.line[x as usize], self.line[x as usize + 1]);
        std::array::from_fn(|i| a[i] + (b[i] - a[i]) * x.fract())
    }

    /// Where a place `z` over the sole at `y` along it is, as if the leg went along with the foot.
    fn sole(&self, y: f32, z: f32) -> [f32; 2] {
        let [a, b, _] = self.on(y);
        // Higher up by how the sole goes over a longer way, or what is over the ball would be pinched.
        let off = 0.34 * z.max(0.);
        let turn = [(-2f32, 0.12f32), (-1., 0.24), (0., 0.28), (1., 0.24), (2., 0.12)].iter().map(|(i, w)| self.on(y + i * off)[2] * w).sum::<f32>();
        let (s, c) = turn.sin_cos();
        [a + z * s, b + z * c]
    }

    /// How much a place goes with the foot and not with the leg, by its way from the ankle: ahead
    /// and down it does, up it does not.
    fn with(&self, [y, z]: [f32; 2]) -> f32 {
        let (y, z) = (y - self.ankle[0], z - self.ankle[1]);
        let mut a = z.atan2(y).to_degrees();
        if a < -90. { a += 360. }
        let w = if a < 100. { 1. - ease((a + 18.) / 96.) } else { ease((a - 118.) / 100.) };
        let near = ease(y.hypot(z) / (0.034 * self.k));
        (0.5 + (w - 0.5) * near) * (1. - ease((z / self.k - 0.035) / 0.055))
    }

    /// Where a place beside the foot goes, ahead and up in its own axes.
    pub fn to(&self, p: [f32; 2]) -> [f32; 2] {
        let a = self.ankle;
        let from = [p[0] - a[0], p[1] - a[1]];
        let w = self.with(p);
        // About the ankle by its share, so that nothing gets nearer to the bone; then what the sole's own curve adds.
        let mut by = [0f32; 2];
        if w > 0. {
            let (own, all, sole) = (down(from, self.turn * w), down(from, self.turn), self.sole(p[0], p[1]));
            by = std::array::from_fn(|i| own[i] - from[i] + w * (sole[i] - a[i] - all[i]));
        }
        // Behind, what is over the heel is drawn back and up with it, less and less up the tendon.
        let back = ease((-from[0] / self.k - 0.004) / 0.026);
        let up = from[1] + LOW * self.k;
        if back > 0. && up < self.tendon {
            let soft = 0.012 * self.k;
            let z = a[1] - LOW * self.k + if up > 0. { soft * (1. - (-up / soft).exp()) } else { up };
            let (heel, s) = (self.sole(p[0], z), 1. - ease(up / self.tendon));
            let drawn = [(heel[0] - p[0]) * s, (heel[1] - z) * s];
            by = std::array::from_fn(|i| by[i] + (drawn[i] - by[i]) * back);
        }
        std::array::from_fn(|i| p[i] + by[i])
    }

    /// How that turns and stretches what is there.
    fn way(&self, p: [f32; 2]) -> [[f32; 2]; 2] {
        let e = 4e-4 * self.k;
        let d: [[f32; 2]; 2] = std::array::from_fn(|i| {
            let (mut a, mut b) = (p, p);
            a[i] += e;
            b[i] -= e;
            let (a, b) = (self.to(a), self.to(b));
            [(a[0] - b[0]) / (2. * e), (a[1] - b[1]) / (2. * e)]
        });
        [[d[0][0], d[1][0]], [d[0][1], d[1][1]]]
    }

    /// The place that goes to `q`.
    pub fn back(&self, q: [f32; 2]) -> [f32; 2] {
        // As the foot alone has it, then nearer by where that comes out.
        let from = down([q[0] - self.ankle[0], q[1] - self.ankle[1]], -self.turn);
        let mut p = [from[0] + self.ankle[0], from[1] + self.ankle[1]];
        for _ in 0..40 {
            let at = self.to(p);
            let d = [q[0] - at[0], q[1] - at[1]];
            if d[0].abs().max(d[1].abs()) < 2e-7 { break }
            let [[a, b], [c, e]] = self.way(p);
            let det = a * e - b * c;
            if det.abs() < 1e-3 { p = [p[0] + d[0] * 0.5, p[1] + d[1] * 0.5]; continue }
            let step = [(e * d[0] - b * d[1]) / det, (a * d[1] - c * d[0]) / det];
            let far = step[0].hypot(step[1]);
            let s = (0.03 * self.k / far.max(1e-9)).min(1.);
            p = [p[0] + step[0] * s, p[1] + step[1] * s];
        }
        p
    }

    /// The lowest the lower side of a sole `thick` under the foot is.
    pub fn lowest(&self, thick: f32) -> f32 {
        (0..=90).map(|i| self.to([self.long * (0.55 + 0.005 * i as f32), -thick])[1]).fold(f32::MAX, f32::min)
    }

    fn local(&self, p: V3) -> V3 {
        let d = sub(p, self.o);
        [dot(d, self.out), dot(d, self.ahead), d[2]]
    }

    /// How far a place on the body moves, `much` of the way.
    pub fn moves(&self, p: V3, much: f32) -> V3 {
        let [_, y, z] = self.local(p);
        let q = self.to([y, z]);
        mul(add(mul(self.ahead, q[0] - y), [0., 0., q[1] - z]), much)
    }

    /// How places beside one there move with it, `much` of the way.
    fn part(&self, p: V3, much: f32) -> [f32; 4] {
        let [_, y, z] = self.local(p);
        let [[a, b], [c, d]] = self.way([y, z]);
        [1. + (a - 1.) * much, b * much, c * much, 1. + (d - 1.) * much]
    }

    /// A line on the body there, turned along.
    pub fn along(&self, p: V3, v: V3, much: f32) -> V3 {
        let [a, b, c, d] = self.part(p, much);
        let m = [dot(v, self.out), dot(v, self.ahead), v[2]];
        relay_mesh::math::unit(add(mul(self.out, m[0]), add(mul(self.ahead, a * m[1] + b * m[2]), [0., 0., c * m[1] + d * m[2]])))
    }

    /// A normal there, turned along.
    pub fn turned(&self, p: V3, n: V3, much: f32) -> V3 {
        let [a, b, c, d] = self.part(p, much);
        let m = [dot(n, self.out), dot(n, self.ahead), n[2]];
        // By the inverse of how places move, turned over.
        let det = (a * d - b * c).max(1e-3);
        let (y, z) = ((d * m[1] - c * m[2]) / det, (a * m[2] - b * m[1]) / det);
        relay_mesh::math::unit(add(mul(self.out, m[0]), add(mul(self.ahead, y), [0., 0., z])))
    }

    /// Whether a place is on its side of the body.
    pub fn own(&self, p: V3) -> bool {
        p[0] * self.o[0] >= 0.
    }

    /// How much of the foot's own way what is loose there goes: all of it beside the foot, none a hand further off.
    pub fn near(&self, p: V3) -> f32 {
        let [x, y, z] = self.local(p);
        let k = self.k;
        let off = (x.abs() - 0.080 * k).max(-0.060 * k - y).max(y - self.long - 0.05 * k).max(0.);
        if z > self.ankle[1] + (0.09 * k).max(self.tendon) { 0. } else { 1. - ease(off / (0.09 * k)) }
    }
}

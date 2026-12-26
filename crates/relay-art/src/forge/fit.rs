//! Fittings as a smith makes them: hinges that turn on a pin, a hasp over its staple with a lock through it, handles
//! that swing in their eyes, plates round a keyhole. Each lies on a wall that looks along -Y, its back at y = 0, and
//! has the rivets or nails it is held by. All of one stuff, or two.

use super::join::{rivet, wire};
use super::loft::{curve, fair, Edge, Skin};
use relay_mesh::math::{add, cross, len, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

pub const HINGES: &[&str] = &["strap", "butt", "leaf"];
pub const LOCKS: &[&str] = &["padlock", "pin", "none"];
pub const HANDLES: &[&str] = &["drop", "ring", "bail", "bar", "leather"];
pub const HEADS: &[&str] = &["dome", "rose", "square", "slot", "hex", "flat", "beaten"];

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Fitting {
    Hinge { kind: String, long: f64, wide: f64, thick: f64, open: f64, knuckles: u32, head: String },
    Hasp { long: f64, wide: f64, thick: f64, open: f64, lock: String, head: String },
    Handle { kind: String, wide: f64, bar: f64, open: f64, head: String },
    Keyhole { wide: f64, tall: f64, thick: f64, head: String },
}

type P = [f32; 2];

/// Which way a flat thing is put: its x, its y, its way out, and where its middle is.
#[derive(Clone, Copy)]
pub struct Way { pub at: V3, pub x: V3, pub y: V3 }

impl Way {
    /// On the wall: x to the right seen from before it, y up, out along -Y.
    pub const WALL: Way = Way { at: [0.; 3], x: [1., 0., 0.], y: [0., 0., 1.] };
    fn out(&self) -> V3 { cross(self.x, self.y) }
    pub fn put(&self, p: P, h: f32) -> V3 { add(self.at, add(add(mul(self.x, p[0]), mul(self.y, p[1])), mul(self.out(), h))) }
}

fn area(l: &[P]) -> f32 { (0..l.len()).map(|i| { let (a, b) = (l[i], l[(i + 1) % l.len()]); a[0] * b[1] - b[0] * a[1] }).sum::<f32>() / 2. }

/// An outline drawn in (counter-clockwise) or out by so much, corner for corner.
fn within(l: &[P], by: f32) -> Vec<P> {
    let n = l.len();
    (0..n).map(|i| {
        let (a, b, c) = (l[(i + n - 1) % n], l[i], l[(i + 1) % n]);
        let side = |p: P, q: P| { let d = [q[0] - p[0], q[1] - p[1]]; let k = d[0].hypot(d[1]).max(1e-9); [-d[1] / k, d[0] / k] };
        let (u, v) = (side(a, b), side(b, c));
        let m = [u[0] + v[0], u[1] + v[1]];
        let k = (m[0] * m[0] + m[1] * m[1]).max(0.5);
        [b[0] + m[0] * by * 2. / k, b[1] + m[1] * by * 2. / k]
    }).collect()
}

/// A plate filed to an outline with holes in it, its upper edge eased by `ease`; it may be hollowed or domed by `high` of a place.
pub fn plate(m: &mut Skin, w: &Way, outline: &[P], holes: &[Vec<P>], thick: f32, ease: f32, high: impl Fn(P) -> f32) {
    let mut outer = outline.to_vec();
    if area(&outer) < 0. { outer.reverse() }
    let holes: Vec<Vec<P>> = holes.iter().map(|h| { let mut h = h.clone(); if area(&h) > 0. { h.reverse() } h }).collect();
    let up = w.out();
    let e = ease.min(thick * 0.6);
    // Its sides and the eased edge, round each outline; what is left is its face.
    let mut face: Vec<Vec<P>> = Vec::new();
    for l in std::iter::once(&outer).chain(&holes) {
        let rows: Vec<(f32, f32)> = vec![(0., 0.), (0., thick - e), (e * 0.293, thick - e * 0.293), (e, thick)];
        let rings: Vec<Vec<V3>> = rows.iter().map(|(i, h)| within(l, *i).iter().map(|p| { let z = if *h > 0. { high(*p) } else { 0. }; w.put(*p, h + z) }).collect()).collect();
        // A corner is one, a curve is none.
        m.rings(&rings, true, false, Edge::Plain);
        face.push(within(l, e));
    }
    let (mut flat, mut starts): (Vec<[f64; 2]>, Vec<usize>) = (Vec::new(), Vec::new());
    for (i, l) in face.iter().enumerate() { if i > 0 { starts.push(flat.len()) } flat.extend(l.iter().map(|p| [p[0] as f64, p[1] as f64])) }
    let pts: Vec<P> = face.concat();
    let tris: Vec<[u32; 3]> = relay_mesh::tri::polygon(&flat, &starts);
    m.flat(&pts.iter().map(|p| w.put(*p, thick + high(*p))).collect::<Vec<_>>(), &pts, &tris, up, true);
}

pub fn round(at: P, r: f32, n: usize) -> Vec<P> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [at[0] + c * r, at[1] + s * r] }).collect() }

/// How many sides a round line of this radius has to look round from near: none stands 0.03 mm off it.
pub fn steps(r: f32) -> usize { ((r / 0.00003).sqrt() * 2.2).clamp(24., 220.) as usize }

/// A rectangle with round corners.
pub fn slab(w: f32, h: f32, r: f32) -> Vec<P> {
    let r = r.min(w * 0.499).min(h * 0.499);
    let n = ((r / 0.0008).sqrt() * 4.).clamp(3., 14.) as usize;
    [(1., 1., 0f32), (-1., 1., 1.), (-1., -1., 2.), (1., -1., 3.)].iter().flat_map(|(x, y, q)| (0..=n).map(move |i| { let (s, c) = ((q + i as f32 / n as f32) * PI / 2.).sin_cos(); [x * (w / 2. - r) + c * r, y * (h / 2. - r) + s * r] })).collect()
}

/// A line of places mirrored left to right and joined to itself: from the lower middle up its right side.
fn both(right: &[P]) -> Vec<P> {
    let mut l = right.to_vec();
    l.extend(right.iter().rev().filter(|p| p[0].abs() > 1e-6).map(|p| [-p[0], p[1]]));
    l
}

/// Chance of the nail at a place, -0.5 to 0.5, by what is asked.
fn beat(at: V3) -> impl Fn(i32) -> f32 {
    move |k| { let h = (at[0] * 911.3 + at[1] * 577.7 + at[2] * 733.1 + k as f32 * 12.9898).sin() * 43758.547; h - h.floor() - 0.5 }
}

/// The head of a nail, a rivet, a screw or a bolt; `turn` in radians.
pub fn head(m: &mut Skin, at: V3, up: V3, x: V3, r: f32, kind: &str) {
    let x = unit(sub(x, mul(up, relay_mesh::math::dot(x, up))));
    let w = Way { at, x, y: cross(up, x) };
    match kind {
        "square" => {
            // Four blows of a hammer, no two alike: its point stands off the middle, and no side is as far out as the next. The
            // ridges between the blows are rolled over by the last of them: cut sharp they were a pyramid, and glass.
            let u = beat(at);
            const N: usize = 28;
            let tall = r * (0.60 + 0.12 * u(40));
            let q = |out: f32, h: f32| -> Vec<V3> {
                let off = 1. - out;
                (0..N).map(|i| {
                    let a = i as f32 / N as f32 * TAU;
                    let (s, c) = a.sin_cos();
                    // Between a round and a square, less square toward the top.
                    let p = 2.2 + 2.2 * out;
                    let k = r * out * (c.abs().powf(p) + s.abs().powf(p)).powf(-1. / p) * (1. + 0.07 * u(3) * (a * 2. + u(4) * 6.).cos() + 0.07 * u(5) * (a * 3. + u(6) * 6.).cos());
                    w.put([c * k + r * 0.16 * u(20) * off, s * k + r * 0.16 * u(21) * off], h)
                }).collect()
            };
            let rings: Vec<Vec<V3>> = [(1.0, -0.2 * r), (1.0, 0.10 * r), (0.95, 0.19 * r), (0.84, 0.19 * r + (tall - 0.19 * r) * 0.30), (0.58, 0.19 * r + (tall - 0.19 * r) * 0.72), (0.30, 0.19 * r + (tall - 0.19 * r) * 0.95), (0.12, tall)].map(|(o, h)| q(o, h)).to_vec();
            m.rings(&rings, true, false, Edge::Smooth);
            m.cap(&rings[6], up, Edge::Smooth);
        }
        "beaten" => {
            // Set by hand with a ball hammer: round, but no two quite, their tops a little flat on the side the blow came from.
            let u = beat(at);
            const N: usize = 28;
            let tall = r * (0.68 + 0.18 * u(40));
            let (way, lean) = (u(41) * TAU, 0.16 + 0.18 * u(42).abs());
            let q = |o: f32, h: f32| -> Vec<V3> {
                (0..N).map(|i| {
                    let a = i as f32 / N as f32 * TAU;
                    let (s, c) = a.sin_cos();
                    let k = r * o * (1. + 0.09 * u(3) * (a * 2. + u(4) * 6.).cos() + 0.06 * u(5) * (a * 3. + u(6) * 6.).cos());
                    w.put([c * k, s * k], if h > 0.14 * r { h * (1. - lean * o * (a - way).cos().max(0.) * (1. - o)) } else { h })
                }).collect()
            };
            let rings: Vec<Vec<V3>> = [(1.04, -0.2 * r), (1.04, 0.06 * r), (0.99, 0.16 * r), (0.90, 0.40 * tall + 0.10 * r), (0.74, 0.76 * tall), (0.50, 0.94 * tall), (0.24, 0.995 * tall), (0.08, tall)].map(|(o, h)| q(o, h)).to_vec();
            m.rings(&rings, true, false, Edge::Smooth);
            m.cap(&rings[7], up, Edge::Smooth);
        }
        "slot" | "hex" | "flat" => {
            let hex = kind == "hex";
            let n = if hex { 6 } else { 28 };
            if hex { m.turned(at, up, x, &[[r * 1.5, -r * 0.2], [r * 1.5, r * 0.14], [r * 1.4, r * 0.22], [r * 0.9, r * 0.22]], 28, 1., Edge::Plain) }
            let (z, h) = if hex { (r * 0.2, r * 0.75) } else { (0., r * 0.34) };
            let l = round([0., 0.], r, n);
            if kind == "slot" {
                // Its slot is a real one: two halves of a round head with a floor between.
                let half = r * 0.13;
                for s in [1f32, -1.] {
                    let a0 = (half / r).asin();
                    let l: Vec<P> = (0..=14).map(|i| { let a = a0 + (PI - 2. * a0) * i as f32 / 14.; [a.cos() * r, s * a.sin() * r] }).collect();
                    plate(m, &Way { at: add(at, mul(up, -r * 0.2)), ..w }, &l, &[], h + r * 0.2, r * 0.12, |_| 0.);
                }
                plate(m, &Way { at: add(at, mul(up, -r * 0.2)), ..w }, &slab(2. * r * 0.985, half * 2.1, 1e-4), &[], r * 0.24, r * 0.01, |_| 0.);
            } else { plate(m, &Way { at: add(at, mul(up, -r * 0.2)), ..w }, &l, &[], z + h + r * 0.2, r * 0.14, |_| 0.) }
            if hex { m.turned(at, up, x, &[[r * 0.52, z + h - r * 0.05], [r * 0.52, z + h + r * 0.24], [r * 0.44, z + h + r * 0.32]], 20, 1., Edge::Plain) }
        }
        "rose" => {
            let q = |s: f32, h: f32, deep: f32| -> Vec<V3> { (0..36).map(|i| { let a = i as f32 / 36. * TAU; let k = s * (1. - deep * (0.5 - 0.5 * (a * 6.).cos())); w.put([a.cos() * k, a.sin() * k], h) }).collect() };
            m.rings(&[q(r * 1.9, -r * 0.2, 0.2), q(r * 1.9, r * 0.10, 0.2), q(r * 1.72, r * 0.22, 0.2), q(r * 1.1, r * 0.12, 0.06), q(r * 0.8, r * 0.12, 0.)], true, false, Edge::Plain);
            rivet(m, add(at, mul(up, r * 0.1)), up, r * 0.9, false);
        }
        _ => rivet(m, at, up, r, false),
    }
}

/// The end of a strap hinge: a shaft that narrows, a waist, and three leaves.
fn spade(root: f32, long: f32) -> Vec<P> {
    let (a, b) = (root, root * 0.56);
    let e = (root * 1.7).min(long * 0.4);
    let n = long - e;
    let mut r: Vec<P> = vec![[a, 0.], [a, n * 0.04]];
    r.push([b, n * 0.93]);
    // A bead, then a leaf drawn to a point with a lobe at each side.
    let c = curve(&[[b, n * 0.93, 0.], [b * 1.7, n * 0.97, 0.], [b * 0.9, n + e * 0.05, 0.], [b * 1.5, n + e * 0.13, 0.], [a * 1.45, n + e * 0.22, 0.], [a * 1.25, n + e * 0.42, 0.], [a * 0.72, n + e * 0.52, 0.], [a * 0.40, n + e * 0.76, 0.], [0., long, 0.]], 6);
    r.extend(c.iter().skip(1).map(|p| [p[0].max(0.), p[1]]));
    both(&r)
}

/// The two leaves and the pin of a hinge whose pin runs along X at z = 0: one leaf goes down from it on the wall, the other up, turned by `open`.
#[allow(clippy::too_many_arguments)]
fn hinge(m: &mut Skin, pin: &mut Skin, kind: &str, long: f32, wide: f32, thick: f32, open: f32, knuckles: usize, nail: &str) {
    let r = thick * 1.7;
    let n = knuckles.clamp(3, 9) | 1;
    let gap = wide * 0.008;
    let each = (wide - gap * (n - 1) as f32) / n as f32;
    let c: V3 = [0., -r, 0.];
    let low = long.min(if kind == "strap" { wide * 1.35 } else { long });
    for (side, turn) in [(0usize, 0f32), (1, open)] {
        // The wall's own up for the upper leaf, down for the lower; turned out about the pin.
        let (s, k) = turn.sin_cos();
        let y: V3 = if side == 0 { [0., 0., -1.] } else { [0., -s, k] };
        let x: V3 = if side == 0 { [-1., 0., 0.] } else { [1., 0., 0.] };
        let out = cross(x, y);
        let w = Way { at: add(c, mul(out, -r)), x, y };
        let l = if side == 0 { low } else { long };
        let outline: Vec<P> = match kind {
            "strap" if side == 1 => { let mut o = spade(wide / 2., l - r); o.iter_mut().for_each(|p| p[1] += r); o }
            "leaf" => { let e = l - r; both(&[[wide / 2., r], [wide / 2., r + e * 0.5], [wide * 0.44, r + e * 0.72], [wide * 0.30, r + e * 0.88], [wide * 0.14, r + e * 0.97], [0., l]]) }
            _ => { let mut o = slab(wide, l, (wide * 0.08).min(0.004)); o.iter_mut().for_each(|p| p[1] = (p[1] + l / 2.).max(r)); o.dedup(); o }
        };
        plate(m, &w, &outline, &[], thick, thick * 0.35, |_| 0.);
        // Its knuckles, rolled round the pin from the plate.
        for i in (side..n).step_by(2) {
            let from = -wide / 2. + (each + gap) * i as f32;
            let at = |q: f32, rr: f32, a: f32| -> V3 { let (s, c0) = a.sin_cos(); add(c, add([q, 0., 0.], add(mul(out, c0 * rr), mul(y, -s * rr)))) };
            let ends = [(from, r - r * 0.12), (from + r * 0.12, r), (from + each - r * 0.12, r), (from + each, r - r * 0.12)];
            let rings: Vec<Vec<V3>> = ends.iter().map(|(q, rr)| (0..22).map(|j| at(*q, *rr, j as f32 / 22. * TAU)).collect()).collect();
            let rings = if side == 1 { rings } else { rings.into_iter().map(|mut r| { r.reverse(); r }).collect::<Vec<_>>() };
            m.rings(&rings, true, false, Edge::Plain);
            for (k, way) in [(0, -1f32), (3, 1.)] { m.cap(&rings[k], [way, 0., 0.], Edge::Plain) }
            // The tangent from the barrel to the leaf.
            let web = |q: f32| [add(c, add([q, 0., 0.], mul(out, -r))), add(c, add([q, 0., 0.], add(mul(out, -r), mul(y, r * 1.02)))), add(c, add([q, 0., 0.], add(mul(out, -r + thick), mul(y, r * 1.02)))), add(c, add([q, 0., 0.], add(mul(out, -r + thick), mul(y, r * 0.35))))];
            let (p, q) = (web(from + r * 0.1), web(from + each - r * 0.1));
            let rings = if side == 0 { [q.to_vec(), p.to_vec()] } else { [p.to_vec(), q.to_vec()] };
            m.rings(&rings, true, false, Edge::Plain);
        }
        // What holds it: two rows on a broad leaf, one down a strap.
        let rr = (wide * 0.075).clamp(0.0016, 0.0065);
        let spots: Vec<P> = if kind == "strap" && side == 1 {
            let e = (wide * 0.85).min(l * 0.4);
            let many = ((l - e - wide * 0.7) / (wide * 1.6)).round().clamp(1., 9.) as usize;
            (0..=many).map(|i| [0., r + wide * 0.45 + (l - e - r - wide * 0.8) * i as f32 / many as f32]).chain([[0., l - e * 0.72]]).collect()
        } else {
            let rows = ((l - r) / (wide * 0.6)).round().clamp(1., 6.) as usize;
            let y = |i: usize| if rows == 1 { r + (l - r) * 0.55 } else { r + wide * 0.18 + (l - r - wide * 0.36) * i as f32 / (rows - 1) as f32 };
            if kind == "leaf" { vec![[-wide * 0.3, r + (l - r) * 0.28], [wide * 0.3, r + (l - r) * 0.28], [0., r + (l - r) * 0.70]] } else { (0..rows).flat_map(|i| [[-wide * 0.32, y(i)], [wide * 0.32, y(i)]]).collect() }
        };
        for (i, p) in spots.iter().enumerate() { let a = i as f32 * 2.4 + 0.3; let up = out; head(m, w.put(*p, thick), up, add(mul(x, a.cos()), mul(y, a.sin())), rr, nail) }
    }
    // The pin, peened over at both ends.
    let p = r * 0.52;
    let e = wide / 2.;
    pin.turned([-e - p * 0.5, c[1], c[2]], [1., 0., 0.], [0., 0., 1.], &[[0., -p * 0.75], [p * 0.9, -p * 0.6], [p * 1.45, -p * 0.1], [p * 1.45, p * 0.35], [p, p * 0.5], [p, 2. * e + p * 0.5], [p * 1.45, 2. * e + p * 0.65], [p * 1.45, 2. * e + p * 1.1], [p * 0.9, 2. * e + p * 1.6], [0., 2. * e + p * 1.75]], 18, 1., Edge::Plain);
}

/// A padlock hung by its shackle from a point, its face to -Y.
fn padlock(m: &mut Skin, brass: &mut Skin, at: V3, wide: f32, bar: f32) {
    let r = bar;
    let w = wide / 2. - r * 1.6;
    let leg = wide * 0.42;
    let top = add(at, [0., 0., -r * 1.1]);
    let line: Vec<V3> = std::iter::once([-w, 0., -leg - w]).chain((0..=16).map(|i| { let a = PI - PI * i as f32 / 16.; [w * a.cos(), 0., -w + w * a.sin()] })).chain([[w, 0., -leg - w]]).map(|p| add(top, p)).collect();
    let line = curve(&line, 3);
    m.bar(&line, |_| r, 20);
    // Its body: two plates and a band round them.
    let (h, deep) = (wide * 0.92, wide * 0.34);
    let c = add(top, [0., 0., -w - leg - h / 2. + r * 0.6]);
    let mut o = slab(wide, h, wide * 0.10);
    // Round below.
    o.iter_mut().for_each(|p| if p[1] < 0. { let k = (p[0] / (wide / 2.)).abs(); p[1] -= wide * 0.10 * (1. - k * k).max(0.) });
    let back = Way { at: add(c, [0., deep / 2., 0.]), ..Way::WALL };
    let e = wide * 0.03;
    plate(m, &back, &within(&o, e), &[], deep, e * 0.7, |_| 0.);
    let mut l = o.clone();
    if area(&l) < 0. { l.reverse() }
    for y in [-deep / 2. + e, deep / 2. - e * 1.0] {
        let ring: Vec<V3> = l.iter().map(|p| add(c, [p[0], y, p[1]])).collect();
        m.hoop(&ring, [0., -1., 0.], &[[-e * 1.3, -e], [0., -e], [0., e], [-e * 1.3, e]], Edge::Plain);
    }
    // A plate that swings over its keyhole.
    let k = wide * 0.17;
    let face = Way { at: add(c, [0., -deep / 2., -h * 0.04]), ..Way::WALL };
    let mut key = round([0., k * 0.2], k * 0.34, 28).into_iter().filter(|p| !(p[1] < k * 0.2 && p[0].abs() < k * 0.14)).collect::<Vec<_>>();
    // Into its slot: from the left of the round hole's foot down and up again at the right.
    let cut = key.iter().position(|p| p[1] < k * 0.2 && p[0] > 0.).unwrap_or(key.len());
    for q in [[k * 0.2, -k * 0.75], [-k * 0.2, -k * 0.75]] { key.insert(cut, q) }
    plate(brass, &face, &round([0., 0.], k * 1.25, 40), &[key], wide * 0.02, wide * 0.008, |_| 0.);
    for a in [0.8f32, 2.4, 3.9, 5.5] { head(m, face.put([a.cos() * wide * 0.40, a.sin() * h * 0.38], 0.), [0., -1., 0.], [1., 0., 0.], wide * 0.028, "dome") }
}

/// An outline with a round hole over a slot that widens to its foot, as a key needs.
fn keyhole(k: f32) -> Vec<P> {
    let a0 = -PI / 2. + 0.42;
    let mut l: Vec<P> = (0..=36).map(|i| { let a = a0 + (TAU - 0.84) * i as f32 / 36.; [a.cos() * k * 0.36, k * 0.30 + a.sin() * k * 0.36] }).collect();
    l.extend([[-k * 0.24, -k * 0.72], [k * 0.24, -k * 0.72]]);
    l
}

/// A staple driven through: a bent bar whose two legs go into the wall, standing `high` out of it.
pub fn staple(m: &mut Skin, at: V3, x: V3, out: V3, wide: f32, high: f32, r: f32) {
    let w = wide / 2.;
    let mut l = vec![add(mul(x, -w), mul(out, -r * 2.))];
    for i in 0..=14 { let a = PI - PI * i as f32 / 14.; l.push(add(mul(x, w * a.cos()), mul(out, high - w - r + w * a.sin()))) }
    l.push(add(mul(x, w), mul(out, -r * 2.)));
    m.bar(&curve(&l.iter().map(|p| add(*p, at)).collect::<Vec<_>>(), 3), |_| r, 12);
}

#[allow(clippy::too_many_arguments)]
fn hasp(m: &mut Skin, pin: &mut Skin, long: f32, wide: f32, thick: f32, open: f32, lock: &str, nail: &str) {
    // Its hinge lies above, over a leaf of its own; its tongue comes down over the staple at the origin.
    let up = Way { at: [0., 0., long], ..Way::WALL };
    let r = thick * 1.7;
    let bar = (wide * 0.075).clamp(0.0018, 0.005);
    let leaf = wide * 1.15;
    // ---- the leaf above, and the staple's plate on the wall below
    let mut o = slab(wide, leaf, wide * 0.10);
    o.iter_mut().for_each(|p| p[1] += leaf / 2. + r * 0.9);
    plate(m, &up, &o, &[], thick, thick * 0.35, |_| 0.);
    let rr = (wide * 0.075).clamp(0.0016, 0.006);
    for (x, y) in [(-0.3, 0.35), (0.3, 0.35), (-0.3, 0.85), (0.3, 0.85)] { head(m, up.put([wide * x, r + leaf * y], thick), [0., -1., 0.], [0.8, 0., 0.6], rr, nail) }
    let foot = wide * 1.15;
    plate(m, &Way::WALL, &slab(wide * 0.98, foot, wide * 0.14), &[], thick, thick * 0.35, |_| 0.);
    // Let in flush where the shut tongue lies over them, as a smith does it: standing up they came out through it.
    if open > 0.3 { for (x, y) in [(-0.34, 0.38), (0.34, 0.38), (-0.34, -0.38), (0.34, -0.38)] { head(m, Way::WALL.put([wide * x, foot * y], thick), [0., -1., 0.], [0.6, 0., 0.8], rr * 0.8, nail) } }
    let high = thick * 2. + bar * 4.6;
    staple(m, [0., -thick, 0.], [0., 0., 1.], [0., -1., 0.], wide * 0.34, high, bar);
    // ---- the tongue, hung from the hinge, with a slot for the staple
    let c: V3 = [0., -r, long];
    let (s, k) = open.sin_cos();
    let y: V3 = [0., -s, -k];
    let x: V3 = [-1., 0., 0.];
    let out = cross(x, y);
    let l = long + wide * 0.62;
    // It lies on the staple's plate below, on the wall's face at its hinge.
    let w = Way { at: add(c, mul(out, -r + thick * 1.02)), x, y };
    let half = wide * 0.5;
    let right: Vec<P> = curve(&[[half * 0.98, r, 0.], [half * 0.72, long * 0.35, 0.], [half * 0.72, long * 0.55, 0.], [half * 0.98, long - wide * 0.42, 0.], [half * 0.98, long + wide * 0.12, 0.], [half * 0.62, l - wide * 0.12, 0.], [half * 0.22, l, 0.], [0., l + wide * 0.03, 0.]], 6).iter().map(|p| [p[0].max(0.), p[1]]).collect();
    let slot: Vec<P> = slab(bar * 3.4, wide * 0.34 + bar * 3.6, bar * 1.7).iter().map(|p| [p[0], p[1] + long]).collect();
    plate(m, &w, &both(&right), &[slot], thick, thick * 0.35, |_| 0.);
    // A lip to lift it by.
    m.touched(0.9);
    m.bar(&curve(&[w.put([-half * 0.26, l - wide * 0.05], thick * 0.7), w.put([0., l + wide * 0.015], thick * 1.5), w.put([half * 0.26, l - wide * 0.05], thick * 0.7)], 8), |_| bar * 0.8, 10);
    m.touched(0.);
    let n = 5usize;
    let gap = wide * 0.01;
    let each = (wide - gap * (n - 1) as f32) / n as f32;
    for i in 0..n {
        let from = -wide / 2. + (each + gap) * i as f32;
        m.turned([from, c[1], c[2]], [1., 0., 0.], [0., 0., 1.], &[[r * 0.86, 0.], [r, r * 0.12], [r, each - r * 0.12], [r * 0.86, each]], 22, 1., Edge::Plain);
        let (y0, o0) = if i % 2 == 0 { ([0f32, 0., 1.], [0f32, -1., 0.]) } else { (y, out) };
        let lift = if i % 2 == 0 { 0. } else { thick * 1.02 };
        let web = |q: f32| { let p = |a: f32, b: f32| add([q, c[1], c[2]], add(mul(o0, a), mul(y0, b))); vec![p(-r + lift, 0.), p(-r + lift, r * 1.05), p(-r + lift + thick, r * 1.05), p(-r + lift + thick, 0.)] };
        let (a, b) = (web(from + r * 0.1), web(from + each - r * 0.1));
        let turn = relay_mesh::math::dot(cross(sub(a[1], a[0]), sub(b[0], a[0])), mul(o0, -1.)) < 0.;
        m.rings(&if turn { [b, a] } else { [a, b] }, true, false, Edge::Plain);
    }
    let p = r * 0.5;
    pin.turned([-wide / 2. - p * 0.4, c[1], c[2]], [1., 0., 0.], [0., 0., 1.], &[[0., -p * 0.7], [p * 1.35, -p * 0.2], [p * 1.35, p * 0.3], [p, p * 0.4], [p, wide + p * 0.4], [p * 1.35, wide + p * 0.5], [p * 1.35, wide + p], [0., wide + p * 1.5]], 16, 1., Edge::Plain);
    // ---- what is through the staple
    let eye: V3 = [0., -thick - high + bar * 2.1 + wide * 0.05, 0.];
    match lock {
        "padlock" => padlock(m, pin, add(eye, [0., 0., 0.]), wide * 1.25, bar * 0.95),
        "pin" => {
            pin.bar(&curve(&[add(eye, [-wide * 0.42, 0., 0.]), add(eye, [0., 0., 0.]), add(eye, [wide * 0.34, 0., 0.]), add(eye, [wide * 0.44, 0., -wide * 0.10])], 6), |k| bar * (1.05 - 0.35 * k), 12);
            super::join::ring(pin, add(eye, [-wide * 0.42 - bar * 2.1, 0., -bar]), [0., 1., 0.], bar * 2.4, bar * 0.5);
        }
        _ => {}
    }
}

fn handle(m: &mut Skin, trim: &mut Skin, kind: &str, wide: f32, bar: f32, open: f32, nail: &str) {
    let w = wide / 2.;
    let eye = bar * 1.9;
    let stand = eye + bar * 0.35;
    let rr = bar * 0.42;
    // The roses its eyes are on, and the eyes: a cheek each side of the bar, with a pin.
    let hung = |m: &mut Skin, x: f32| {
        let o: Vec<P> = slab(bar * 6.0, bar * 7.8, bar * 2.6).iter().map(|p| [p[0] + x, p[1]]).collect();
        plate(m, &Way::WALL, &o, &[], bar * 0.34, bar * 0.14, |_| 0.);
        for y in [-1f32, 1.] { head(m, Way::WALL.put([x, y * bar * 2.75], bar * 0.34), [0., -1., 0.], [0.7, 0., 0.7], rr, nail) }
        for s in [-1f32, 1.] {
            // Round over the pin, square to the plate.
            let cheek: Vec<P> = (0..=20).map(|i| { let a = PI * i as f32 / 20.; [a.cos() * eye * 0.80, stand + a.sin() * eye * 0.80] }).chain([[-eye * 0.86, stand * 0.45], [-eye * 1.30, 0.], [eye * 1.30, 0.], [eye * 0.86, stand * 0.45]]).collect();
            let t = bar * 0.95;
            let at = x + s * bar * 1.62;
            // Its face looks along the bar's own axis.
            let way = Way { at: [at - t / 2., 0., 0.], x: [0., 0., 1.], y: [0., -1., 0.] };
            plate(m, &way, &cheek, &[], t, t * 0.25, |_| 0.);
        }
        // The end of the bow, forged into an eye round the pin: it fills the room between the cheeks, so the bow is seen to hang there.
        m.turned([x - bar * 1.1, -stand, 0.], [1., 0., 0.], [0., 0., 1.], &[[bar * 0.5, 0.], [bar * 1.30, 0.], [bar * 1.42, bar * 0.14], [bar * 1.42, bar * 2.06], [bar * 1.30, bar * 2.2], [bar * 0.5, bar * 2.2]], 28, 1., Edge::Plain);
    };
    match kind {
        "bar" => {
            // A bow fixed at both ends.
            let l = fair(&[[-w, 0., 0.], [-w, -bar * 3.4, 0.], [-w * 0.72, -bar * 5.0, 0.], [0., -bar * 5.4, 0.], [w * 0.72, -bar * 5.0, 0.], [w, -bar * 3.4, 0.], [w, 0., 0.]], 14);
            m.touched(0.85);
            m.bar(&l, |k| bar * (0.86 + 0.24 * (PI * k).sin()), 22);
            m.touched(0.);
            for x in [-w, w] {
                plate(m, &Way::WALL, &round([x, 0.], bar * 2.6, 40), &[], bar * 0.34, bar * 0.14, |_| 0.);
                trim.turned([x, 0., 0.], [0., -1., 0.], [1., 0., 0.], &[[bar * 1.5, bar * 0.3], [bar * 1.5, bar * 0.7], [bar * 1.25, bar * 1.0], [bar * 0.9, bar * 1.1]], 24, 1., Edge::Plain);
                for a in [0.8f32, 2.35, 3.93, 5.5] { head(m, Way::WALL.put([x + a.cos() * bar * 2.02, a.sin() * bar * 2.02], bar * 0.34), [0., -1., 0.], [0.7, 0., 0.7], rr * 0.8, nail) }
            }
        }
        "ring" => {
            hung(m, 0.);
            let (s, c) = open.sin_cos();
            let y: V3 = [0., -s, -c];
            let at: V3 = [0., -stand, 0.];
            let r = w - bar;
            let line: Vec<V3> = (0..steps(r)).map(|i| { let a = i as f32 / steps(r) as f32 * TAU; add(at, add([a.sin() * r, 0., 0.], mul(y, r - a.cos() * r))) }).collect();
            m.touched(0.85);
            m.hoop(&line, cross([1., 0., 0.], y), &wire(bar * 0.92, 22), Edge::Smooth);
            m.touched(0.);
            pin(trim, 0., bar, stand);
        }
        _ => {
            // Two eyes, and a bow that hangs down from them (a drop) or a deep one that stands over (a bail).
            let bail = kind == "bail";
            for x in [-w, w] { hung(m, x); pin(trim, x, bar, stand) }
            let (s, c) = open.sin_cos();
            let y: V3 = [0., -s, if bail { c } else { -c }];
            let at: V3 = [0., -stand, 0.];
            let deep = if bail { wide * 0.62 } else { wide * 0.36 };
            let p = |x: f32, d: f32| add(at, add([x, 0., 0.], mul(y, d)));
            // A bail's legs go up straight and are bent over in one bow; a drop's swell a little and come round.
            let l: Vec<V3> = if bail {
                let leg = deep - w * 0.98;
                std::iter::once(p(-w, 0.)).chain((0..=72).map(|i| { let (s, c) = (PI * i as f32 / 72.).sin_cos(); p(-w * c, leg + (deep - leg) * s) })).chain([p(w, 0.)]).collect()
            } else {
                fair(&[p(-w, 0.), p(-w * 1.03, deep * 0.38), p(-w * 0.84, deep * 0.78), p(-w * 0.42, deep * 0.97), p(0., deep), p(w * 0.42, deep * 0.97), p(w * 0.84, deep * 0.78), p(w * 1.03, deep * 0.38), p(w, 0.)], 12)
            };
            m.touched(0.85);
            m.bar(&l, |k| bar * (0.80 + 0.32 * (PI * k).sin().powi(2)), 22);
            m.touched(0.);
            // Where the hand takes it: thicker there, between two beads, all on the bow as it bends.
            let far: Vec<f32> = std::iter::once(0.).chain(l.windows(2).scan(0f32, |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
            let along = |d: f32| -> (V3, V3) {
                let i = far.partition_point(|f| *f < d).clamp(1, far.len() - 1);
                let (a, b) = (l[i - 1], l[i]);
                (add(a, mul(sub(b, a), ((d - far[i - 1]) / (far[i] - far[i - 1]).max(1e-9)).clamp(0., 1.))), unit(sub(b, a)))
            };
            let (whole, half) = (far[far.len() - 1], (w * 0.30).min(0.05));
            let hold: Vec<V3> = (0..=24).map(|i| along(whole / 2. + half * (i as f32 / 12. - 1.)).0).collect();
            m.touched(0.85);
            m.bar(&hold, |k| bar * (1.36 + 0.5 * (PI * k).sin().max(0.).sqrt()), 22);
            m.touched(0.);
            for x in [-1f32, 1.] { let (at, way) = along(whole / 2. + half * x); trim.turned(at, way, cross([1., 0., 0.], y), &[[bar * 0.9, -bar * 0.9], [bar * 1.62, -bar * 0.62], [bar * 1.9, 0.], [bar * 1.62, bar * 0.62], [bar * 0.9, bar * 0.9]], 32, 1., Edge::Plain) }
        }
    }
}

fn pin(m: &mut Skin, x: f32, bar: f32, stand: f32) {
    let (p, l) = (bar * 0.62, bar * 4.3);
    m.turned([x - l / 2., -stand, 0.], [1., 0., 0.], [0., 0., 1.], &[[0., -p * 0.5], [p * 1.3, -p * 0.2], [p * 1.3, p * 0.4], [p, p * 0.5], [p, l - p * 0.5], [p * 1.3, l - p * 0.4], [p * 1.3, l + p * 0.2], [0., l + p * 0.5]], 16, 1., Edge::Plain);
}

impl Fitting {
    /// By stuff: iron, and brass for pins, beads and what is let in.
    pub fn parts(&self) -> [Skin; 2] {
        let mut o: [Skin; 2] = Default::default();
        let [m, p] = &mut o;
        match self {
            Fitting::Hinge { kind, long, wide, thick, open, knuckles, head } => hinge(m, p, kind, *long as f32, *wide as f32, *thick as f32, (*open as f32).to_radians(), *knuckles as usize, head),
            Fitting::Hasp { long, wide, thick, open, lock, head } => hasp(m, p, *long as f32, *wide as f32, *thick as f32, (*open as f32).to_radians(), lock, head),
            Fitting::Handle { kind, wide, bar, open, head } => handle(m, p, kind, *wide as f32, *bar as f32, (*open as f32).to_radians(), head),
            Fitting::Keyhole { wide, tall, thick, head: nail } => {
                let (w, h, t) = (*wide as f32, *tall as f32, *thick as f32);
                // A shield whose sides are drawn in, a raised rim along it, and a boss round the hole.
                let right: Vec<P> = curve(&[[0., -h / 2., 0.], [w * 0.20, -h * 0.40, 0.], [w * 0.40, -h * 0.22, 0.], [w * 0.42, 0., 0.], [w * 0.38, h * 0.18, 0.], [w * 0.50, h * 0.40, 0.], [w * 0.34, h * 0.47, 0.], [w * 0.14, h * 0.43, 0.], [0., h * 0.50, 0.]], 7).iter().map(|p| [p[0].max(0.), p[1]]).collect();
                let k = w * 0.26;
                plate(m, &Way::WALL, &both(&right), &[keyhole(k)], t, t * 0.4, |_| 0.);
                let l: Vec<V3> = { let mut o = both(&right); if area(&o) < 0. { o.reverse() } let mut o = within(&o, w * 0.055); o.reverse(); o.iter().map(|p| Way::WALL.put(*p, t)).collect() };
                m.hoop(&l, [0., -1., 0.], &wire(w * 0.014, 8), Edge::Smooth);
                let l: Vec<V3> = { let mut o = within(&keyhole(k), -w * 0.035); o.reverse(); o.iter().map(|p| Way::WALL.put(*p, t)).collect() };
                p.hoop(&l, [0., -1., 0.], &wire(w * 0.020, 8), Edge::Smooth);
                for q in [[0., h * 0.385], [0., -h * 0.385], [-w * 0.37, h * 0.335], [w * 0.37, h * 0.335]] { head(m, Way::WALL.put(q, t), [0., -1., 0.], [0.8, 0., 0.6], (w * 0.035).clamp(0.0012, 0.005), nail) }
            }
        }
        o
    }
}

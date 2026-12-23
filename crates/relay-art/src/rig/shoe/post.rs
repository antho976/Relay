//! What a foot in a high heel stands on: a thin sole that goes down over its shank to the ball, a
//! heel of one shape or another under its back, a platform under the ball, or a wedge under all of
//! it. A sole lies along the foot and is made on the flat one; what goes down to the floor is made as
//! it stands there and brought back ([`Arch::back`]).

use super::arch::Arch;
use super::last::Last;
use super::sole::{shut, tread, under, walls, Outline};
use super::Design;
use crate::rig::fitted::{ease, Bits, Of};
use relay_mesh::math::{add, lerp, mul, sub, V3};

/// How a high heel is shaped.
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Shape {
    /// As wide as the foot's heel, or nearly.
    Block,
    /// The same of layers of leather.
    Stacked,
    /// Drawn in at once to a post no wider than a finger.
    Stiletto,
    /// Drawn in evenly, to a third.
    Cone,
    /// No heel of its own: all under the foot is filled.
    Wedge,
}

pub const SHAPES: &[(&str, Shape)] = &[("block", Shape::Block), ("stacked", Shape::Stacked), ("stiletto", Shape::Stiletto), ("cone", Shape::Cone), ("wedge", Shape::Wedge)];

/// How a shoe stands.
#[derive(Clone)]
pub struct Stand {
    pub shape: Shape,
    pub arch: Arch,
    /// How much lower the floor is than it was barefoot, and how thick what is under the ball is besides the sole.
    pub floor: f32,
    pub platform: f32,
    /// Its heel is of what the upper is of, and comes up to it.
    pub covered: bool,
}

impl Stand {
    /// A place on the shoe as it was made, `base` its sole's thickness, as it stands: up from the floor.
    fn stood(&self, base: f32, p: V3) -> V3 {
        let q = self.arch.to([p[1], p[2] - base]);
        [p[0], q[0], q[1] + self.floor]
    }

    fn laid(&self, base: f32, p: V3) -> V3 {
        let q = self.arch.back([p[1], p[2] - self.floor]);
        [p[0], q[0], q[1] + base]
    }
}

/// A thin sole that hardly shows: over the ball a hair wider than the upper, drawn in under the waist.
pub fn thin(o: &mut Bits, l: &Last, d: &Design, line: Vec<V3>) {
    let k = l.foot.k;
    let e = Outline::new(line);
    let e1 = 0.0006 * k;
    let seat = |y: f32| l.seat(y);
    let low = |y: f32| under(l, d, y);
    let out = |y: f32| { let t = l.share(y); (0.0006 - 0.0032 * ease((0.62 - t) / 0.14) + 0.0014 * ease((0.26 - t) / 0.1)) * k };
    let row = |by: f32, z: &dyn Fn(f32) -> f32| e.each(|p| (out(p[1]) + by, z(p[1])));
    walls(o, &[e.each(|p| (0.0002 * k, seat(p[1]) + 0.0004 * k)), row(-0.0002 * k, &|y| seat(y) - 0.0002 * k)], Of::Upper);
    let rows = walls(o, &[
        row(-0.0002 * k, &|y| seat(y) - 0.0002 * k), row(0., &|y| seat(y) - 0.0002 * k - e1), row(0., &|y| low(y) + e1), row(-1.4 * e1, &low),
    ], Of::Sole);
    shut(o, &rows[rows.len() - 1], Of::Sole);
}

/// The part of an outline behind `face`, or ahead of it, and its two corners there, going round as it does.
fn part(at: &[V3], face: f32, ahead: bool, near: f32) -> Vec<V3> {
    let n = at.len();
    let on = |p: &V3| (p[1] > face) == ahead;
    let first = (0..n).find(|i| on(&at[*i]) && !on(&at[(i + n - 1) % n])).unwrap_or(0);
    let many = (0..n).take_while(|i| on(&at[(first + i) % n])).count();
    let cross = |a: V3, b: V3| lerp(a, b, ((face - a[1]) / (b[1] - a[1])).clamp(0., 1.));
    let mut ring = vec![cross(at[(first + n - 1) % n], at[first % n])];
    ring.extend((0..many).map(|i| at[(first + i) % n]).filter(|p| (p[1] - face).abs() > near));
    ring.push(cross(at[(first + many) % n], at[(first + many - 1) % n]));
    ring
}

/// Shuts a ring that starts at one corner of its straight side, whose other is `back - 1`.
fn close(o: &mut Bits, r: &[u32], back: usize, across: usize, of: Of) {
    let turn = back + across / 2;
    let r: Vec<u32> = (0..r.len()).map(|i| r[(i + turn) % r.len()]).collect();
    shut(o, &r, of);
}

pub fn make(o: &mut Bits, l: &Last, d: &Design, s: &Stand, line: Vec<V3>) {
    let e = Outline::new(line);
    if s.shape == Shape::Wedge { return wedge(o, l, d, s, &e) }
    if s.platform > 0. { platform(o, l, d, s, &e) }
    heel(o, l, d, s, &e);
    if d.lugs > 0. { tread(o, l, d, &e, d.welt, &|y| under(l, d, y) - thick(l, s, y)) }
}

/// How thick a platform is there: all it is under the ball, nothing under the waist.
fn thick(l: &Last, s: &Stand, y: f32) -> f32 {
    s.platform * ease((l.share(y) - 0.43) / 0.20)
}

/// A block under the ball that goes along with the sole and thins away under the waist.
fn platform(o: &mut Bits, l: &Last, d: &Design, s: &Stand, e: &Outline) {
    let k = l.foot.k;
    let out = if s.covered { 0.0002 * k } else { d.welt - 0.0004 * k };
    let ring = part(&e.row(out, &|_| 0.), l.y0 + (l.y1 - l.y0) * 0.43, true, 0.002 * k);
    let back = ring.len();
    let (a, b) = (ring[back - 1], ring[0]);
    let mut ring = ring;
    (1..6).for_each(|i| ring.push(lerp(a, b, i as f32 / 6.)));
    let mid = mul(ring.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / ring.len() as f32);
    let row = |z: f32, by: f32| -> Vec<V3> { ring.iter().map(|p| {
        let c = sub(*p, mid);
        let m = 1. - by / (c[0].hypot(c[1])).max(0.01);
        [mid[0] + c[0] * m, mid[1] + c[1] * m, under(l, d, p[1]) + 0.0006 * k - (thick(l, s, p[1]) + 0.0006 * k) * z]
    }).collect() };
    let tread = (0.0030 * k / s.platform).min(0.4);
    let r = (0.0022 * k / s.platform).min(0.2);
    let of = if s.covered { Of::Upper } else { Of::Welt };
    walls(o, &[row(0., 0.), row(0.35, -0.0003 * k), row(1. - tread - r, 0.), row(1. - tread, 0.0006 * k)], of);
    let rows = walls(o, &[row(1. - tread, 0.0006 * k), row(1. - tread * 0.9, 0.0001 * k), row(1. - tread * 0.3, 0.0002 * k), row(1., 0.0013 * k)], Of::Sole);
    close(o, &rows[3], back, 5, Of::Sole);
}

/// The heel: its top is the back of the sole, its foot a small one of its own on the floor.
fn heel(o: &mut Bits, l: &Last, d: &Design, s: &Stand, e: &Outline) {
    let k = l.foot.k;
    let base = d.sole;
    let slim = s.shape == Shape::Stiletto;
    let face = l.y0 + (l.y1 - l.y0) * match s.shape { Shape::Stiletto => 0.235, Shape::Cone => 0.235, _ => 0.225 };
    let out = if s.covered { -0.0001 * k } else { d.welt - 0.0007 * k };
    let mut ring = part(&e.row(out, &|_| 0.), face, false, 0.002 * k);
    let back = ring.len();
    let (a, b) = (ring[back - 1], ring[0]);
    const ACROSS: usize = 7;
    for i in 1..=ACROSS { let t = i as f32 / (ACROSS + 1) as f32; let mut p = lerp(a, b, t); p[1] -= 0.0036 * k * (4. * t * (1. - t)); ring.push(p) }
    // Its upper side: under the sole, and where it is covered up over the sole's edge to the upper.
    let top: Vec<V3> = ring.iter().enumerate().map(|(i, p)| {
        let low = under(l, d, p[1]) + 0.0006 * k;
        let z = if s.covered && i < back { low + (l.seat(p[1]) - 0.0004 * k - low) * ease((face - p[1]) / (0.014 * k)) } else { low };
        s.stood(base, [p[0], p[1], z])
    }).collect();
    let (lo, hi) = top.iter().fold(([f32::MAX; 2], [f32::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    let (half, long) = ([(hi[0] - lo[0]) / 2., (hi[1] - lo[1]) / 2.], hi[1] - lo[1]);
    let mid = [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2.];
    // What it stands on: how wide and long, and how far ahead of its rearmost its middle is.
    let (wide, deep, ahead) = match s.shape {
        Shape::Stiletto => (0.0048 * k, 0.0050 * k, 0.40),
        Shape::Cone => (half[0] * 0.44, half[1] * 0.44, 0.42),
        _ => (half[0] * 0.82, half[1] * 0.82, 0.45),
    };
    let foot = [mid[0], lo[1] + long * ahead];
    let place = |i: usize, z: f32, by: f32| -> V3 {
        let p = top[i];
        let u = [(p[0] - mid[0]) / half[0], (p[1] - mid[1]) / half[1]];
        let to = [foot[0] + u[0] * wide, foot[1] + u[1] * deep];
        // Behind it comes in in a long curve, in front at once, so that the shank runs down into it.
        let pow = match s.shape {
            Shape::Stiletto => if u[1] > 0. { 3.3 + 2.6 * u[1] } else { 3.3 + 0.5 * u[1] },
            Shape::Cone => if u[1] > 0. { 1.35 + 1.1 * u[1] } else { 1.35 },
            _ => 1.,
        };
        let far = (z / p[2]).clamp(0., 1.).powf(pow);
        let q = [to[0] + (p[0] - to[0]) * far, to[1] + (p[1] - to[1]) * far];
        let c = [q[0] - foot[0], q[1] - foot[1]];
        let m = 1. + by / c[0].hypot(c[1]).max(0.002);
        [foot[0] + c[0] * m, foot[1] + c[1] * m, z]
    };
    let row = |z: &dyn Fn(f32) -> f32, by: f32| -> Vec<V3> { (0..top.len()).map(|i| s.laid(base, place(i, z(top[i][2]), by))).collect() };
    let flat = |z: f32, by: f32| row(&|top| z.min(top), by);
    let level = top.iter().map(|p| p[2]).fold(f32::MAX, f32::min) - 0.0012 * k;
    let tap = (if slim { 0.0062 } else { 0.0055 } * k).min(level * 0.4);
    let of = if !s.covered && d.lugs > 0. { Of::Sole } else { Of::Heel };
    let mut rows = vec![row(&|z| z, 0.)];
    match s.shape {
        Shape::Stacked => {
            // The first is cut to the foot, the rest lie level.
            let many = (((level - tap) / (0.0058 * k)).round() as usize).clamp(2, 24);
            let g = 0.0005 * k;
            rows.push(flat(level + g, 0.));
            for i in 0..many {
                let (a, b) = (level - (level - tap) * i as f32 / many as f32, level - (level - tap) * (i + 1) as f32 / many as f32);
                rows.extend([flat(a, -0.0004 * k), flat(a - g, 0.), flat(b + g, 0.)]);
            }
        }
        Shape::Stiletto | Shape::Cone => {
            // Closer together where it curves.
            const MANY: usize = 15;
            rows.extend((1..=MANY).map(|i| { let u = i as f32 / MANY as f32; let u = if slim { 0.35 * u + 0.65 * u * u } else { u }; row(&|z| tap + (z - tap) * (1. - u), 0.) }));
        }
        _ => rows.extend((0..4).map(|i| flat(level + (tap + 0.0005 * k - level) * i as f32 / 3., 0.))),
    }
    rows.push(flat(tap, -0.0004 * k));
    walls(o, &rows, of);
    let g = 0.0006 * k;
    let rows = walls(o, &[flat(tap, -0.0004 * k), flat(tap - g, 0.0003 * k), flat(g, 0.0003 * k), flat(0., -0.0005 * k)], Of::Sole);
    close(o, &rows[3], back, ACROSS, Of::Sole);
}

/// All that is under the sole filled, from the heel to the toes, on a tread of its own.
fn wedge(o: &mut Bits, l: &Last, d: &Design, s: &Stand, e: &Outline) {
    let k = l.foot.k;
    let base = d.sole;
    let out = d.welt.max(0.0006 * k) + 0.0004 * k;
    let ring = e.row(out, &|y| under(l, d, y) + 0.0006 * k);
    let top: Vec<V3> = ring.iter().map(|p| s.stood(base, *p)).collect();
    let (lo, hi) = top.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[1]), h.max(p[1])));
    let mid = [top.iter().map(|p| p[0]).sum::<f32>() / top.len() as f32, (lo + hi) / 2.];
    // `t` of the way from the foot down to `up` over the floor.
    let row = |t: f32, up: f32, by: f32| -> Vec<V3> {
        top.iter().zip(&ring).map(|(p, q)| {
            // Under the toes it goes up with them; behind them it is flat on the floor.
            let low = if l.share(q[1]) > 0.74 { (p[2] - s.platform - 0.0006 * k).max(0.) } else { 0. };
            let z = p[2] + (low + up - p[2]) * t;
            let c = [p[0] - mid[0], p[1] - mid[1]];
            let m = 1. - by / c[0].hypot(c[1]).max(0.01);
            // Its back leans in, the more the higher it is.
            let back = ease((mid[1] - p[1]) / (mid[1] - lo) * 1.6 - 0.6) * 0.16 * (p[2] - z);
            s.laid(base, [mid[0] + c[0] * m, mid[1] + c[1] * m + back, z])
        }).collect()
    };
    let tread = (0.004 * k).min(s.platform * 0.4);
    // Its layers follow the floor below and the foot above.
    walls(o, &[row(0., tread, 0.0002 * k), row(0.03, tread, 0.), row(0.35, tread, 0.0002 * k), row(0.7, tread, 0.0008 * k), row(1., tread + 0.001 * k, 0.0016 * k), row(1., tread, 0.0022 * k)], Of::Heel);
    let rows = walls(o, &[row(1., tread, 0.0022 * k), row(1., tread * 0.86, 0.0014 * k), row(1., tread * 0.2, 0.0014 * k), row(1., 0., 0.0026 * k)], Of::Sole);
    shut(o, &rows[3], Of::Sole);
}

//! What is put on an upper once it is made: laces and their tongue, straps, a cuff, a tab to pull it
//! on by. Each lies on the last's surface as high as what is under it stands.

use super::last::Last;
use super::sheet::Top;
use crate::rig::fitted::trim::{cord, eyelet, leaf, stitches, turn, Track, Way};
use crate::rig::fitted::{ease, Bits, Of};
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

/// The middle of the front from the toes up, on over its top edge.
pub fn front(l: &Last, to: f32) -> Way {
    Way::new(l.profile(false, to).into_iter().step_by(2).map(|p| { let (_, n) = l.on(p); (p, n) }).collect())
}

/// How far along a way it gets past a place `y` along the foot, going back.
fn past(w: &Way, y: f32) -> f32 {
    let (mut s, step) = (0., w.long() / 400.);
    while s < w.long() && w.at(s).0[1] > y { s += step }
    s
}

/// How high the front is `long` further up than a share of the shoe's length.
pub fn up(l: &Last, share: f32, long: f32) -> f32 {
    let w = front(l, l.foot.knee[2]);
    w.at(past(&w, l.y0 + (l.y1 - l.y0) * share) + long).0[2]
}

/// How far along it is as high as `z`.
fn high(w: &Way, z: f32) -> f32 {
    let (mut s, step) = (0., w.long() / 400.);
    while s < w.long() && w.at(s).0[2] < z { s += step }
    s
}

/// Laces from the throat at `y` to the top, through eyelets in facings `h` high whose opening is `gap` wide to a side.
pub fn laces(o: &mut Bits, l: &Last, top: Top, y: f32, gap: &dyn Fn(V3) -> f32, h: f32) {
    let k = l.foot.k;
    let w = front(l, top.front + 0.05 * k);
    let (s0, s1) = (past(&w, y) + 0.010 * k, high(&w, top.front) - 0.009 * k);
    if s1 - s0 < 0.012 * k { return }
    let rows = (((s1 - s0) / (0.0185 * k + 0.05 * (s1 - s0 - 0.05 * k).max(0.))).round() as usize).clamp(2, 12);
    let r = 0.0019 * k;
    let hole = |j: usize, side: f32| -> (V3, V3) {
        let (p, _) = w.at(s0 + (s1 - s0) * j as f32 / rows as f32);
        let q = l.on(add(p, [side * (gap(p) + 0.0070 * k), 0., 0.])).0;
        l.on([p[0] + side * (gap(p) + 0.0070 * k), q[1], q[2]])
    };
    for j in 0..=rows { for side in [1., -1.] { let (p, n) = hole(j, side); eyelet(o, add(p, mul(n, h)), n, 0.0034 * k) } }
    let over = |o: &mut Bits, a: V3, b: V3, up: f32| {
        const N: usize = 8;
        let at: Vec<V3> = (0..=N).map(|i| {
            let t = i as f32 / N as f32;
            let (p, n) = l.on(lerp(a, b, t));
            let x = (t - 0.5) / 0.22;
            // Down into its holes, and one over the other where they cross.
            let ends = ease(t.min(1. - t) / 0.12);
            add(p, mul(n, h + r * (0.1 + 0.9 * ends) + up * (-x * x).exp()))
        }).collect();
        cord(o, &at, r, 5, Of::Lace, None);
    };
    over(o, hole(0, 1.).0, hole(0, -1.).0, 0.);
    for j in 0..rows {
        over(o, hole(j, 1.).0, hole(j + 1, -1.).0, 0.);
        over(o, hole(j, -1.).0, hole(j + 1, 1.).0, 1.5 * r);
    }
    bow(o, l, &w, s1 + 0.001 * k, h + r, r);
    // ---- the tongue, from inside up over the edge
    let base = high(&w, top.front) - 0.016 * k;
    let long = 0.036 * k;
    leaf(o, &|u, v| {
        let (p, _) = w.at(base + long * v * (1. - 0.10 * u * u));
        let half = (gap(p) + 0.011 * k) * (1. - 0.16 * ease((v - 0.6) / 0.4));
        let (q, _) = l.on(add(p, [u * half, 0., 0.]));
        let (q, n) = l.on([p[0] + u * half, q[1], q[2]]);
        (add(q, mul(n, (-0.0020 + 0.0045 * v * v) * k)), n, q)
    }, [8, 7], 0.0030 * k, Of::Upper);
}

/// A bow where the laces end: a knot, two loops and two ends that hang.
fn bow(o: &mut Bits, l: &Last, w: &Way, s: f32, h: f32, r: f32) {
    let k = l.foot.k;
    let (c, n) = w.at(s);
    let up = unit(sub(w.at(s + 0.004 * k).0, w.at(s - 0.004 * k).0));
    let side = unit(cross(up, n));
    let lay = |x: f32, y: f32, z: f32| -> V3 { let (p, n) = l.on(add(c, add(mul(side, x * k), mul(up, y * k)))); add(p, mul(n, h + z * k)) };
    cord(o, &[lay(-0.0045, 0.0005, 0.0010), lay(-0.002, 0., 0.0028), lay(0.002, 0., 0.0028), lay(0.0045, 0.0005, 0.0010)], r * 1.55, 6, Of::Lace, Some(c));
    for (i, a) in [1f32, -1.].into_iter().enumerate() {
        // Not quite alike, as nobody ties them.
        let (long, fall, wide) = if i == 0 { (0.033f32, 0.50f32, 0.0068f32) } else { (0.030, 0.66, 0.0062) };
        let (dx, dy) = (a * fall.cos(), -fall.sin());
        let at: Vec<V3> = (0..=14).map(|i| {
            let t = i as f32 / 14.;
            let (out, off) = (long * (PI * t).sin().max(0.).powf(0.8), wide * (TAU * t).sin() * a);
            lay(dx * out - dy * off, dy * out + dx * off, 0.0012 + 0.0040 * (PI * t).sin())
        }).collect();
        cord(o, &at, r * 0.92, 5, Of::Lace, None);
        let (long, lean) = if i == 0 { (0.050, 0.30) } else { (0.044, 0.42) };
        let at: Vec<V3> = (0..=8).map(|i| { let t = i as f32 / 8.; lay(a * (0.003 + long * t * lean + 0.0025 * (3.4 * t).sin()), -long * t * (1. - lean * 0.2), 0.0016 * (1. - t) + 0.0004) }).collect();
        cord(o, &at, r * 0.92, 5, Of::Lace, None);
        cord(o, &[lerp(at[7], at[8], 0.55), at[8], add(at[8], sub(at[8], at[7]))], r * 1.02, 5, Of::Sole, None);
    }
}

/// A ring round the last through a place in front and one behind, by the angle from the front to its outer side.
pub struct Ring<'a> {
    l: &'a Last,
    mid: V3,
    ahead: V3,
    pub up: V3,
}

impl Ring<'_> {
    pub fn new(l: &Last, front: V3, back: V3) -> Ring<'_> {
        let ahead = unit(sub(front, back));
        Ring { l, mid: lerp(front, back, 0.5), ahead: unit([0., ahead[1], ahead[2]]), up: unit([0., -ahead[2], ahead[1]]) }
    }

    pub fn at(&self, a: f32) -> (V3, V3) {
        let d = add(mul([1., 0., 0.], a.sin()), mul(self.ahead, a.cos()));
        let p = self.l.meet(self.mid, |r| add(self.mid, mul(d, r)), 0.19 * self.l.foot.k);
        (p, self.l.on(p).1)
    }

    /// Angles evenly far apart along it, from `a` to `b`.
    fn even(&self, a: f32, b: f32) -> Vec<(f32, f32)> {
        const N: usize = 72;
        let mut out = vec![(0f32, a)];
        let mut was = self.at(a).0;
        for i in 1..=N { let x = a + (b - a) * i as f32 / N as f32; let p = self.at(x).0; out.push((out[i - 1].0 + len(sub(p, was)), x)); was = p }
        out
    }
}

impl Ring<'_> {
    /// The way of a strap round it: from one angle to another, or all round. The last's own surface.
    pub fn track(&self, part: Option<[f32; 2]>) -> Track<'_> {
        let (a, b) = part.map_or((0., TAU), |p| (p[0], p[1]));
        let e = self.even(a, b);
        let long = e[e.len() - 1].0;
        let own = 1.25f32.clamp(a + 0.25, b - 0.1);
        let shut = e.iter().find(|x| x.1 >= own).map_or(0.5, |x| x.0 / long);
        Track { on: Box::new(move |u, x| { let u = if part.is_none() { u.rem_euclid(1.) } else { u.clamp(0., 1.) }; self.l.on(add(self.at(turn(&e, u)).0, mul(self.up, x))) }), long, ring: part.is_none(), shut }
    }
}

/// Its top folded over and down by `long`, standing off as leather does.
pub fn cuff(o: &mut Bits, l: &Last, top: Top, ends: [f32; 2], long: f32, base: f32, stitch: bool) {
    let k = l.foot.k;
    let e: Vec<f32> = (0..64).map(|i| i as f32 / 64. * TAU).collect();
    let rows = (long / (0.009 * k)).ceil().max(3.) as usize;
    // Each column of it, down from the edge: where it is, and the way out there.
    let cols: Vec<Vec<(V3, V3, V3)>> = e.iter().map(|a| {
        let d = [a.sin(), a.cos(), 0.];
        let at = |z: f32| { let c = l.foot.axis(z); l.meet([c[0], c[1], z], |x| [c[0] + d[0] * x, c[1] + d[1] * x, z], 0.16 * k) };
        let edge = at(top.front);
        let z0 = top.at((edge[1] - ends[0]) / (ends[1] - ends[0]).max(1e-4));
        // Longer at the back and in front than at the sides, a little.
        let long = long * (1. + 0.08 * (2. * a).cos());
        let mut wide = 0f32;
        let mut out = Vec::new();
        for (j, (v, h)) in [(0f32, 0.2f32), (-0.0032, 0.55), (-0.0030, 1.0)].into_iter().map(|(z, h)| (z * k, h)).chain((1..=rows).map(|j| (long * j as f32 / rows as f32, 1.))).enumerate() {
            let q = at(z0 - v.max(0.));
            let c = l.foot.axis(q[2]);
            let far = (q[0] - c[0]).hypot(q[1] - c[1]);
            // Never narrower than it was above: what is folded over was wider still.
            wide = wide.max(far);
            let s = (v / long).clamp(0., 1.);
            let off = wide - far + base * h + (0.0035 + 0.0050 * s * s) * k * h * f32::from(u8::from(j > 1));
            out.push((add([q[0], q[1], z0 - v], mul(d, off)), d, q));
        }
        out
    }).collect();
    let n = cols.len();
    let t = 0.0028 * k;
    let rows = cols[0].len();
    let mut grid: Vec<Vec<u32>> = (0..rows).map(|j| cols.iter().map(|c| o.point(c[j].0, c[j].2, 0.)).collect()).collect();
    // Round its lower edge and up again behind.
    for (dz, back) in [(-0.35f32, 0.25f32), (-0.35, 0.75), (0., 1.), (5., 1.15)] {
        grid.push(cols.iter().map(|c| { let e = c[rows - 1]; o.point(add(add(e.0, mul(e.1, -t * back)), [0., 0., dz * t]), e.2, 0.) }).collect());
    }
    for w in grid.windows(2) {
        for i in 0..n {
            let (a, b, c, d) = (w[0][i], w[0][(i + 1) % n], w[1][i], w[1][(i + 1) % n]);
            o.tri([a, b, d], Of::Trim, false);
            o.tri([a, d, c], Of::Trim, false);
        }
    }
    if stitch {
        for s in [0.0035f32, 0.0068] {
            let j = rows - 1;
            let way: Vec<(V3, V3)> = cols.iter().chain(&cols[..1]).map(|c| (add(lerp(c[j].0, c[j - 1].0, s * k / len(sub(c[j].0, c[j - 1].0)).max(1e-5)), mul(c[j].1, 0.0001)), c[j].1)).collect();
            stitches(o, &way, 0.0034 * k, 0.0016 * k, 0.0005 * k, 0.);
        }
    }
}

/// A tab to pull a boot on by, up the back or the front of its top.
pub fn tab(o: &mut Bits, l: &Last, top: Top, ahead: bool, h: f32) {
    let k = l.foot.k;
    let z0 = if ahead { top.front } else { top.back };
    leaf(o, &|u, v| {
        let z = z0 + (-0.026 + 0.040 * v) * k;
        let c = l.foot.axis(z);
        let q = l.meet(c, |r| [c[0], c[1] + if ahead { r } else { -r }, z], 0.16 * k);
        let (q, _) = l.on([q[0] + u * 0.0085 * k, q[1], q[2]]);
        let n = l.on(q).1;
        (add(q, mul(n, h + (0.0008 + 0.002 * ease((v - 0.6) / 0.4)) * k)), n, [q[0], q[1], z.min(z0)])
    }, [4, 8], 0.0026 * k, Of::Trim);
}

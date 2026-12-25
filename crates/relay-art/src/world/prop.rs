//! Things that stand in rooms and yards: barrels, crates, chests, buckets, books, bottles, pots and
//! ladders. A seed makes the next of the family: no two barrels in a cellar are the same.

use super::kit::{Cut, Works, BOARD};
use crate::model::curve::{frames, small};
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f64::consts::{FRAC_PI_2, PI, TAU};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Prop {
    pub what: String,
    /// Which of its family, for a bottle or a pot.
    pub kind: String,
    pub size: D3,
    pub seed: u64,
    pub age: f64,
}

pub const ALL: [&str; 12] = ["barrel", "crate", "chest", "bucket", "book", "bottle", "pot", "ladder", "sack", "cart", "tent", "lamp"];
pub const BOTTLES: [&str; 4] = ["wine", "potion", "flask", "jug"];
pub const POTS: [&str; 5] = ["jar", "amphora", "bowl", "vase", "urn"];

pub fn mats(what: &str) -> &'static [&'static str] {
    match what {
        "book" => &["Leather", "Paper"],
        "bottle" => &["Glass", "Cork"],
        "pot" => &["Clay"],
        "ladder" => &["Wood"],
        "sack" => &["Sack", "Rope"],
        "tent" => &["Canvas", "Rope", "Wood"],
        "lamp" => &["Iron", "Glass", "Lamp"],
        _ => &["Wood", "Iron"],
    }
}

/// Staves round a middle, each as thick as `t`, `wide` round at a height; in rows so that they bend.
fn staves(w: &mut Works, n: usize, z0: f64, z1: f64, t: f64, wide: &dyn Fn(f64) -> f64, age: f64) {
    let rows = [8, 5, 3, 2][w.level.min(3) as usize];
    if w.level > 1 {
        // From afar one wall, hollow.
        let mut prof: Vec<[f64; 2]> = (0..=rows).map(|j| { let z = z0 + (z1 - z0) * j as f64 / rows as f64; [wide(z), z] }).collect();
        prof.insert(0, [0., z0]);
        prof.extend([[wide(z1) - t, z1], [wide(z0) - t, z0 + t], [0., z0 + t]]);
        w.turned(0, &prof, 64, &|_, _| 1., &|p| p);
        return;
    }
    for i in 0..n {
        let (a, b) = (TAU * i as f64 / n as f64, TAU * (i + 1) as f64 / n as f64);
        let (out, top) = (w.d.from(-0.001, 0.001) * (1. + 2. * age), w.d.from(-0.002, 0.002) * (0.5 + 5. * age));
        let gap = 0.0003 + 0.0016 * age;
        let bevel = t * 0.16;
        // Across it, from its left edge outside round to its left edge inside.
        let ring = |z: f64| -> Vec<V3> {
            let r = wide(z) + out;
            let g = gap / r;
            let e = bevel / r;
            [(a + g, r - t), (b - g, r - t), (b - g, r - bevel), (b - g - e, r), ((a + b) / 2., r + bevel * 0.25), (a + g + e, r), (a + g, r - bevel)].map(|(q, r)| small([r * q.cos(), r * q.sin(), z])).to_vec()
        };
        let zs: Vec<f64> = (0..=rows).map(|j| z0 + (z1 + top - z0) * j as f64 / rows as f64).collect();
        let rings: Vec<Vec<V3>> = zs.iter().map(|z| ring(*z)).collect();
        let wide_ = (b - a) * wide((z0 + z1) / 2.);
        let v0 = i as f64 * wide_ + w.cut.next();
        let vs: Vec<f32> = [0., 1., 1.15, 1.25, 1.65, 2.05, 2.15, 2.3].iter().map(|x| (v0 + x * wide_) as f32).collect();
        let u0 = w.cut.next();
        let us: Vec<f32> = zs.iter().map(|z| (u0 + z) as f32).collect();
        let k = &mut w.parts[0];
        // Closed at both ends.
        for (at, end) in [(0, false), (rings.len() - 1, true)] {
            let r = rings[at].clone();
            let flat: Vec<[f64; 2]> = r.iter().map(|p| [p[1] as f64, p[0] as f64]).collect();
            k.cap(&r, &flat, end);
        }
        k.rings(&rings, &us, &vs, false);
        w.one(0);
    }
}

/// An iron band round it at a height.
fn hoop(w: &mut Works, z: f64, high: f64, t: f64, wide: &dyn Fn(f64) -> f64, age: f64) {
    let seg = 64;
    // Over the stave that stands out the farthest, its straight sides too; from afar they are the wall's own.
    let flat = if w.level > 1 { 1. } else { 1. / (PI / (seg >> w.level) as f64).cos() };
    let wide = |z: f64| (wide(z) + 0.0012 + 0.002 * age) * flat;
    let (a, b) = (z - high / 2., z + high / 2.);
    let e = t * 0.3;
    let prof = [[wide(a) - t, a], [wide(a) + t - e, a], [wide(a) + t, a + e], [wide(b) + t, b - e], [wide(b) + t - e, b], [wide(b) - t, b]];
    w.turned(1, &prof, seg, &|_, _| 1., &|p| p);
    if w.level == 0 {
        // Where its ends are riveted.
        let q = w.cut.from(0., TAU);
        for d in [-1., 1.] {
            let a = q + d * high * 0.35 / wide(z);
            let r = wide(z) + t;
            nail(w, 1, [r * a.cos(), r * a.sin(), z], [a.cos(), a.sin(), 0.], high * 0.13);
        }
    }
}

/// A round head standing out of a face that looks to `way`.
fn nail(w: &mut Works, part: usize, at: D3, way: D3, r: f64) {
    if w.level > 0 { return }
    let y = crate::model::curve::upright(way);
    let x = crate::model::curve::outer(y, way);
    let map = move |p: D3| std::array::from_fn(|k| at[k] + x[k] * p[0] + y[k] * p[1] + way[k] * p[2]);
    w.turned(part, &[[r, -r * 0.1], [r * 0.85, r * 0.3], [r * 0.4, r * 0.55], [0., r * 0.62]], 8, &|_, _| 1., &map);
}

/// Boards that fill a round, side by side.
fn head(w: &mut Works, r: f64, z0: f64, z1: f64, n: usize) {
    let seg = (12 >> w.level).max(3);
    for i in 0..n {
        let (a, b) = (-r + 2. * r * i as f64 / n as f64 + 0.001, -r + 2. * r * (i + 1) as f64 / n as f64 - 0.001);
        let (p, q) = ((a / r).clamp(-1., 1.).acos(), (b / r).clamp(-1., 1.).acos());
        let arc = |s: f64, p: f64, q: f64| (0..=seg).map(move |j| { let t = p + (q - p) * j as f64 / seg as f64; [r * t.cos(), s * r * t.sin()] }).collect::<Vec<_>>();
        let mut v = arc(1., q, p);
        v.extend(arc(-1., p, q));
        v.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-7);
        if v.len() > 2 && (v[0][0] - v[v.len() - 1][0]).abs() + (v[0][1] - v[v.len() - 1][1]).abs() < 1e-7 { v.pop(); }
        let z = w.d.from(-0.0015, 0.0015);
        w.slab(0, &[v], z0, z1, &move |p| [p[2], p[0], p[1] + z]);
    }
}

fn barrel(w: &mut Works, s: &Prop) {
    let [d, _, h] = s.size;
    let belly = w.d.from(0.80, 0.87);
    let big = d / 2. - 0.004;
    let wide = move |z: f64| { let t = 2. * z / h - 1.; big * (1. - (1. - belly) * t.abs().powf(2.1)) };
    let n = ((TAU * big / 0.085).round() as usize).clamp(10, 30);
    let t = (d * 0.035).clamp(0.008, 0.03);
    staves(w, n, 0., h, t, &wide, s.age);
    let deep = h * 0.045;
    for (z0, z1) in [(deep, deep + t), (h - deep - t, h - deep)] { head(w, wide(z0) - t * 0.98, z0, z1, 5) }
    let band = (h * 0.045).clamp(0.012, 0.05);
    for z in [0.035, 0.17, 0.33] { for z in [h * z + band / 2., h - h * z - band / 2.] { if w.d.next() >= (s.age - 0.6) * 0.5 { hoop(w, z, band, (d * 0.004).max(0.0015), &wide, s.age) } } }
    if w.level < 2 {
        // Its bung, in its fattest stave.
        let r = d * 0.035;
        let x = wide(h / 2.);
        w.turned(0, &[[r, -r * 0.2], [r * 0.95, r * 0.35], [r * 0.8, r * 0.45], [0., r * 0.45]], 16, &|_, _| 1., &move |p| [x + p[2], p[0], h / 2. + p[1]]);
    }
}

fn bucket(w: &mut Works, s: &Prop) {
    let [d, _, h] = s.size;
    let r = d / 2. - 0.003;
    let body = h * 0.80;
    let wide = move |z: f64| r * (0.80 + 0.20 * (z / body).min(1.05));
    let t = (d * 0.04).clamp(0.006, 0.02);
    staves(w, ((TAU * r / 0.07).round() as usize).clamp(8, 24), 0., body, t, &wide, s.age);
    head(w, wide(0.) - t * 0.95, body * 0.06, body * 0.06 + t, 3);
    for z in [0.14, 0.80] { hoop(w, body * z, h * 0.07, (d * 0.004).max(0.0012), &wide, s.age) }
    if w.level < 2 {
        // Its handle, swung to one side.
        let tilt = w.d.from(0.2, 0.9);
        let (z, rr) = (body * 0.92, r * 1.02);
        let p: Vec<D3> = (0..=18).map(|i| { let a = PI * i as f64 / 18.; let up = a.sin() * rr * 0.98; [rr * a.cos(), up * tilt.sin(), z + up * tilt.cos()] }).collect();
        let f: Vec<(D3, D3, D3)> = frames(&p, false, None).iter().map(|f| (f.at, f.x, f.y)).collect();
        let m = f.len();
        w.parts[1].soft = true;
        crate::model::curve::bar(&mut w.parts[1], &f, &vec![d * 0.012; m], 8, &(0..m).map(|i| i as f32 * 0.02).collect::<Vec<_>>(), 0., true, false);
        w.parts[1].soft = false;
        w.one(1);
        for x in [-1., 1.] { nail(w, 1, [x * (rr + 0.002), 0., z], [x, 0., 0.], d * 0.03) }
    }
}

fn boards(w: &mut Works, n: usize, lo: D3, hi: D3, across: usize, c: &Cut) {
    // Side by side along `across`.
    for i in 0..n {
        let (mut a, mut b) = (lo, hi);
        let wide = (hi[across] - lo[across]) / n as f64;
        a[across] = lo[across] + wide * i as f64 + if i > 0 { 0.0015 } else { 0. };
        b[across] = lo[across] + wide * (i + 1) as f64 - if i + 1 < n { 0.0015 } else { 0. };
        w.block(0, a, b, c, &|p| p);
    }
}

fn crate_(w: &mut Works, s: &Prop) {
    let [x, y, z] = s.size.map(|v| v / 2.);
    let t = (s.size.iter().fold(f64::MAX, |a, b| a.min(*b)) * 0.035).clamp(0.006, 0.03);
    let frame = (s.size.iter().fold(0f64, |a, b| a.max(*b)) * 0.10).clamp(0.02, 0.14);
    let old = Cut { bevel: t * 0.18, rough: t * 0.08, knock: 0.04 + 0.3 * s.age, ..BOARD };
    let count = |l: f64| (l / 0.14).round().clamp(2., 9.) as usize;
    // Its boxes of boards, then a frame on every side.
    let put = |w: &mut Works, lo: D3, hi: D3, grain: usize| w.block(0, lo, hi, &Cut { grain, ..old }, &|p: D3| [p[0], p[1], p[2] + z]);
    let row = |w: &mut Works, n: usize, lo: D3, hi: D3, across: usize, grain: usize| {
        for i in 0..n {
            let (mut a, mut b) = (lo, hi);
            let wide = (hi[across] - lo[across]) / n as f64;
            a[across] = lo[across] + wide * i as f64 + 0.0015;
            b[across] = lo[across] + wide * (i + 1) as f64 - 0.0015;
            if w.d.next() >= (s.age - 0.55) * 0.3 { put(w, a, b, grain) }
        }
    };
    let i = t;
    row(w, count(2. * z), [-x + i, -y + i, -z + i], [x - i, -y + 2. * i, z - i], 2, 0);
    row(w, count(2. * z), [-x + i, y - 2. * i, -z + i], [x - i, y - i, z - i], 2, 0);
    row(w, count(2. * z), [-x + i, -y + 2. * i, -z + i], [-x + 2. * i, y - 2. * i, z - i], 2, 1);
    row(w, count(2. * z), [x - 2. * i, -y + 2. * i, -z + i], [x - i, y - 2. * i, z - i], 2, 1);
    row(w, count(2. * y), [-x + 2. * i, -y + 2. * i, -z + i], [x - 2. * i, y - 2. * i, -z + 2. * i], 1, 0);
    row(w, count(2. * y), [-x + 2. * i, -y + 2. * i, z - 2. * i], [x - 2. * i, y - 2. * i, z - i], 1, 0);
    if w.level >= 2 { return }
    let f = frame;
    for sy in [-1., 1.] {
        let (a, b) = if sy < 0. { (-y, -y + t) } else { (y - t, y) };
        for sx in [-1., 1.] { let (p, q) = if sx < 0. { (-x, -x + f) } else { (x - f, x) }; put(w, [p, a, -z], [q, b, z], 2) }
        for sz in [-1., 1.] { let (p, q) = if sz < 0. { (-z, -z + f) } else { (z - f, z) }; put(w, [-x + f + 0.001, a, p], [x - f - 0.001, b, q], 0) }
        // A board from corner to corner.
        let (dx, dz) = (2. * (x - f), 2. * (z - f));
        let l = dx.hypot(dz);
        let (ux, uz) = (dx / l, dz / l * sy);
        let c = Cut { grain: 0, ..old };
        // Its ends end at the frame.
        let half = f * 0.40;
        let short = half * (uz.abs() / ux).max(ux / uz.abs()).min(2.5);
        w.block(0, [-l / 2. + short, a + t * 0.12, -half], [l / 2. - short, b - t * 0.12, half], &c, &move |p: D3| [ux * p[0] - uz * p[2], p[1], uz * p[0] + ux * p[2] + z]);
    }
    for sx in [-1., 1.] {
        let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) };
        for sy in [-1., 1.] { let (p, q) = if sy < 0. { (-y + t + 0.001, -y + f) } else { (y - f, y - t - 0.001) }; put(w, [a, p, -z], [b, q, z], 2) }
        for sz in [-1., 1.] { let (p, q) = if sz < 0. { (-z, -z + f) } else { (z - f, z) }; put(w, [a, -y + f + 0.001, p], [b, y - f - 0.001, q], 1) }
    }
    for sz in [-1., 1.] {
        let (a, b) = if sz < 0. { (-z, -z + t) } else { (z - t, z) };
        for sx in [-1., 1.] { let (p, q) = if sx < 0. { (-x + t + 0.001, -x + f) } else { (x - f, x - t - 0.001) }; put(w, [p, -y + t + 0.001, a], [q, y - t - 0.001, b], 1) }
    }
    let r = (t * 0.22).max(0.0022);
    for sy in [-1., 1.] { for sx in [-1., 1.] { for sz in [-1., 1.] { for (dx, dz) in [(0.3, 0.3), (0.7, 0.3), (0.3, 0.7), (0.7, 0.7)] {
        let q = [sx * (x - f * dx), sy * y, sz * (z - f * dz) + z];
        nail(w, 1, q, [0., sy, 0.], r);
    } } } }
}

fn chest(w: &mut Works, s: &Prop) {
    let [x, y, h] = [s.size[0] / 2., s.size[1] / 2., s.size[2]];
    let t = (s.size[1] * 0.05).clamp(0.008, 0.035);
    let rise = (y * 0.72).min(h * 0.4);
    let body = h - rise;
    let old = Cut { bevel: t * 0.14, rough: t * 0.05, knock: 0.04 + 0.2 * s.age, ..BOARD };
    let n = (body / 0.13).round().clamp(2., 6.) as usize;
    let gap = 0.004;
    boards(w, n, [-x, -y, 0.], [x, -y + t, body - gap], 2, &old);
    boards(w, n, [-x, y - t, 0.], [x, y, body - gap], 2, &old);
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x + 0.003, -x + t) } else { (x - t, x - 0.003) }; boards(w, n, [a, -y + t, 0.], [b, y - t, body - gap], 2, &Cut { grain: 1, ..old }) }
    boards(w, 3, [-x + t, -y + t, 0.01], [x - t, y - t, 0.01 + t], 1, &old);
    // Its lid: staves over an arc, closed at its ends.
    let m = [9, 6, 4, 3][w.level.min(3) as usize];
    let arc = |a: f64, r: f64| [-(y - (1. - r) * y) * a.cos(), body + (rise - (1. - r) * y) * a.sin()];
    let inner_ = 1. - t / y;
    for i in 0..m {
        let (a, b) = (PI * i as f64 / m as f64, PI * (i + 1) as f64 / m as f64);
        let g = 0.0012 / y;
        let l = (y + rise) / 2. * (b - a);
        let map = |p: D3| { let q = arc(a + g + (b - a - 2. * g) * p[1] / l, inner_ + (1. - inner_) * p[2] / t); [p[0], q[0], q[1]] };
        w.block(0, [-x, 0., 0.], [x, l, t], &Cut { bevel: t * 0.14, rough: 0., bulge: 0., grain: 0, knock: 0. }, &map);
    }
    for sx in [-1., 1.] {
        let k = 16;
        let v: Vec<[f64; 2]> = (0..=k).map(|i| arc(PI * i as f64 / k as f64, inner_ * 0.999)).collect();
        let (a, b) = if sx < 0. { (-x + 0.004, -x + t) } else { (x - t, x - 0.004) };
        w.slab(0, &[v], a, b, &|p| [p[1], p[0], p[2]]);
    }
    // Iron: straps over it all, corners, a lock.
    let (e, wide) = ((t * 0.12).max(0.0015), (x * 0.09).clamp(0.012, 0.06));
    let iron = Cut { bevel: e * 0.4, rough: 0., bulge: 0., grain: 0, knock: 0. };
    for cx in [-x + wide * 0.5 + 0.001, -x * 0.42, x * 0.42, x - wide * 0.5 - 0.001] {
        for (a, b) in [(-y - e, -y), (y, y + e)] { w.block(1, [cx - wide / 2., a, 0.004], [cx + wide / 2., b, body - gap], &Cut { grain: 2, ..iron }, &|p| p) }
        let k = [16, 8, 6, 4][w.level.min(3) as usize];
        let at: Vec<[D3; 4]> = (0..=k).map(|i| {
            let on = |x: f64, up: f64| { let q = arc(PI * i as f64 / k as f64, 1. + up / y); [cx + x * wide / 2., q[0], q[1]] };
            [on(-1., -e * 0.5), on(1., -e * 0.5), on(1., e), on(-1., e)]
        }).collect();
        w.strap(1, &at, &(0..=k).map(|i| (y + rise) / 2. * PI * i as f64 / k as f64).collect::<Vec<_>>());
        for z in [0.12, 0.5, 0.86] { for sy in [-1., 1.] { nail(w, 1, [cx, sy * (y + e), body * z], [0., sy, 0.], wide * 0.17) } }
    }
    let (lw, lh) = (x * 0.13, body * 0.17);
    w.block(1, [-lw, -y - e * 2.2, body - lh * 2.], [lw, -y, body - gap], &Cut { bevel: e, ..iron }, &|p| p);
    w.block(1, [-lw * 0.45, -y - e * 5., body - lh * 1.25], [lw * 0.45, -y - e * 1.2, body + rise * 0.16], &Cut { bevel: e, ..iron }, &|p| p);
    for (a, b) in [(-1., -1.), (1., -1.), (-1., 1.), (1., 1.)] { nail(w, 1, [a * lw * 0.75, -y - e * 2.2, body - gap - lh + b * lh * 0.72], [0., -1., 0.], lw * 0.10) }
}

fn book(w: &mut Works, s: &Prop) {
    // Lying on its back cover, its spine along x = 0.
    let [x, y, h] = s.size;
    let t = (h * 0.10).clamp(0.0015, 0.006);
    let lip = (x * 0.025).clamp(0.002, 0.006);
    let c = Cut { bevel: t * 0.35, rough: t * 0.08, bulge: 0., grain: 1, knock: 0.25 * s.age };
    let r = h / 2.;
    for (a, b) in [(0., t), (h - t, h)] { w.block(0, [r * 0.42, 0., a], [x, y, b], &c, &|p| p) }
    let seg = [10, 6, 4, 3][w.level.min(3) as usize];
    // The spine: a round back with bands across it.
    let bands = 5;
    let ring = |yy: f64, out: f64| -> Vec<V3> {
        let mut v = Vec::new();
        for i in 0..=seg { let a = -FRAC_PI_2 + PI * i as f64 / seg as f64; v.push(small([r * 0.46 - (r * 0.46 + out) * a.cos(), yy, r + (r + out * 0.3 * a.cos()) * a.sin()])) }
        for i in (0..=seg).rev() { let a = -FRAC_PI_2 + PI * i as f64 / seg as f64; v.push(small([r * 0.46 - (r * 0.46 - t) * a.cos(), yy, r + (r - t) * a.sin()])) }
        v.reverse();
        v
    };
    let mut ys = vec![(0., -t * 0.3), (t * 0.5, 0.)];
    if w.level < 2 { for i in 0..bands { let m = y * (0.14 + 0.72 * i as f64 / (bands - 1) as f64); let e = (y * 0.012).max(0.0015); ys.extend([(m - e * 1.6, 0.), (m - e, t * 0.55), (m + e, t * 0.55), (m + e * 1.6, 0.)]) } }
    ys.extend([(y - t * 0.5, 0.), (y, -t * 0.3)]);
    let rings: Vec<Vec<V3>> = ys.iter().map(|(a, o)| ring(*a, *o)).collect();
    let around = PI * r * 2.;
    let m = rings[0].len();
    let vs: Vec<f32> = (0..=m).map(|j| (around * j as f64 / m as f64) as f32).collect();
    let k = &mut w.parts[0];
    k.soft = true;
    k.rings(&rings, &ys.iter().map(|q| q.0 as f32).collect::<Vec<_>>(), &vs, false);
    k.soft = false;
    for (at, end) in [(0, false), (rings.len() - 1, true)] { let flat: Vec<[f64; 2]> = rings[at].iter().map(|p| [p[0] as f64, p[2] as f64]).collect(); k.cap(&rings[at], &flat, end) }
    w.one(0);
    // Its leaves: hollow at the front as the back is round, thinner layers toward where it was opened.
    let layers = [7, 3, 1, 1][w.level.min(3) as usize];
    for i in 0..layers {
        let (a, b) = (t + (h - 2. * t) * i as f64 / layers as f64, t + (h - 2. * t) * (i + 1) as f64 / layers as f64);
        let j = w.d.from(-0.0009, 0.0009) * (1. + 2. * s.age);
        let map = |p: D3| { let q = (p[2] - r) / r; let hollow = if p[0] > x * 0.5 { -(1. - q * q) * r * 0.22 } else { -(1. - q * q).max(0.).sqrt() * r * 0.30 }; [p[0] + hollow, p[1], p[2]] };
        w.block(1, [r * 0.42, lip + j, a], [x - lip + j, y - lip + j, b], &Cut { bevel: 0.0003, rough: 0., bulge: 0., grain: 1, knock: 0. }, &map);
    }
}

fn round(v: &[[f64; 2]], each: usize) -> Vec<[f64; 2]> {
    crate::model::curve::spline(&v.iter().map(|p| [p[0], p[1], 0.]).collect::<Vec<_>>(), false, each).into_iter().map(|p| [p[0].max(0.), p[1]]).collect()
}

fn bottle(w: &mut Works, s: &Prop) {
    let (r, h) = (s.size[0] / 2., s.size[2]);
    let e = |w: &mut Works, x: f64| x * w.d.from(0.94, 1.06);
    // Outside, from the middle of its foot to its lip, as shares of its width and height.
    let (pts, lip): (Vec<[f64; 2]>, f64) = match s.kind.as_str() {
        "potion" => (vec![[0.45, 0.0], [0.62, 0.02], [0.92, 0.16], [1., 0.33], [0.86, 0.52], [0.52, 0.65], [e(w, 0.30), 0.72], [0.27, 0.86], [0.28, 0.93]], 0.36),
        "flask" => (vec![[0.86, 0.0], [0.98, 0.02], [0.98, 0.06], [0.66, 0.36], [0.38, 0.60], [e(w, 0.27), 0.70], [0.25, 0.85], [0.26, 0.94]], 0.36),
        "jug" => (vec![[0.72, 0.0], [0.80, 0.015], [0.97, 0.18], [1., 0.40], [0.93, 0.56], [0.62, 0.72], [e(w, 0.34), 0.79], [0.27, 0.86], [0.27, 0.94]], 0.36),
        _ => (vec![[0.90, 0.0], [0.99, 0.02], [1., 0.10], [1., 0.40], [e(w, 0.99), 0.56], [0.84, 0.66], [0.52, 0.735], [0.37, 0.79], [0.335, 0.90], [0.33, 0.955]], 0.42),
    };
    let seg = 56;
    let top = pts[pts.len() - 1];
    let t = (r * 0.07).clamp(0.0012, 0.006);
    let mut out: Vec<[f64; 2]> = round(&pts, if w.level == 0 { 5 } else { 3 }).into_iter().map(|p| [p[0] * r, p[1] * h]).collect();
    // The lip.
    out.extend([[lip * r, top[1] * h + h * 0.004], [lip * r * 1.03, top[1] * h + h * 0.018], [lip * r, h - h * 0.006], [lip * r * 0.9, h]]);
    // And inside, down again, over the dent in its foot.
    let mut inn: Vec<[f64; 2]> = round(&pts, 3).into_iter().map(|p| [(p[0] * r - t).max(r * 0.12), (p[1] * h).max(t * 1.6)]).collect();
    inn.push([(top[0] * r - t).max(r * 0.12), h - h * 0.004]);
    inn.reverse();
    let dent = h * 0.03;
    let foot = pts[0][0] * r;
    let mut prof = vec![[0., dent], [foot * 0.55, dent * 0.7], [foot * 0.92, 0.]];
    prof.extend(out);
    prof.extend(inn);
    prof.extend([[foot * 0.5, dent + t], [0., dent + t]]);
    prof.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-6);
    w.turned(0, &prof, seg, &|_, _| 1., &|p| p);
    if s.kind == "jug" && w.level < 2 {
        let p: Vec<D3> = crate::model::curve::spline(&[[0.28 * r, 0., 0.88 * h], [0.62 * r, 0., 0.93 * h], [0.95 * r, 0., 0.80 * h], [0.90 * r, 0., 0.60 * h]], false, 6);
        handle(w, 0, &p, r * 0.085);
    }
    // Its cork.
    let cr = (top[0] * r - t).max(r * 0.12) * 0.98;
    w.turned(1, &[[0., h * 0.90], [cr * 0.94, h * 0.90], [cr, h], [cr * 1.05, h * 1.02], [cr * 1.04, h * 1.035], [cr * 0.96, h * 1.04], [0., h * 1.04]], 24, &|_, _| 1., &|p| p);
}

fn handle(w: &mut Works, part: usize, p: &[D3], r: f64) {
    let f: Vec<(D3, D3, D3)> = frames(p, false, None).iter().map(|f| (f.at, f.x, f.y)).collect();
    let m = f.len();
    let k = &mut w.parts[part];
    k.soft = true;
    crate::model::curve::bar(k, &f, &(0..m).map(|i| r * (1. + 0.35 * (2. * i as f64 / (m - 1) as f64 - 1.).powi(4))).collect::<Vec<_>>(), if w.level == 0 { 10 } else { 5 }, &(0..m).map(|i| i as f32 * 0.02).collect::<Vec<_>>(), 0., true, false);
    k.soft = false;
    w.one(part);
}

fn pot(w: &mut Works, s: &Prop) {
    let (r, h) = (s.size[0] / 2., s.size[2]);
    let v = |w: &mut Works, x: f64| x * w.d.from(0.93, 1.07);
    let pts: Vec<[f64; 2]> = match s.kind.as_str() {
        "amphora" => vec![[0.20, 0.0], [0.24, 0.02], [0.22, 0.05], [0.55, 0.22], [0.96, 0.46], [1., 0.56], [0.84, 0.68], [v(w, 0.40), 0.76], [0.33, 0.86], [0.42, 0.97]],
        "bowl" => vec![[0.40, 0.0], [0.43, 0.03], [0.40, 0.10], [0.68, 0.30], [v(w, 0.90), 0.62], [0.99, 0.95]],
        "vase" => vec![[0.42, 0.0], [0.46, 0.02], [0.60, 0.14], [0.96, 0.44], [1., 0.56], [0.80, 0.74], [v(w, 0.42), 0.86], [0.44, 0.92], [0.62, 0.98]],
        "urn" => vec![[0.52, 0.0], [0.55, 0.03], [0.36, 0.08], [0.30, 0.13], [0.62, 0.26], [0.95, 0.52], [1., 0.66], [0.80, 0.80], [v(w, 0.60), 0.85], [0.66, 0.96]],
        _ => vec![[0.58, 0.0], [0.62, 0.02], [0.80, 0.16], [1., 0.46], [0.97, 0.62], [0.74, 0.80], [v(w, 0.60), 0.87], [0.62, 0.96]],
    };
    let t = (r * 0.06).clamp(0.002, 0.02);
    let own: Vec<[f64; 2]> = round(&pts, if w.level == 0 { 5 } else { 3 }).into_iter().map(|p| [p[0] * r, p[1] * h]).collect();
    let top = own[own.len() - 1];
    let mut prof = vec![[0., t * 0.4], [pts[0][0] * r * 0.85, t * 0.4], [pts[0][0] * r * 0.9, 0.]];
    prof.extend(&own);
    // A rolled lip.
    for i in 0..=5 { let a = -FRAC_PI_2 * 0.4 + (PI * 0.95) * i as f64 / 5.; prof.push([top[0] + t * 0.45 * a.cos(), h - t * 0.7 + t * 0.7 * a.sin()]) }
    prof.extend(own.iter().rev().map(|p| [(p[0] - t).max(0.), p[1].max(t * 1.4)]));
    prof.push([0., t * 1.4]);
    prof.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-6);
    let (seed, by) = (s.seed as u32, 0.006 + 0.014 * s.age);
    // Never quite round: a hand threw it.
    w.turned(0, &prof, 64, &move |a, i| 1. + by * crate::tex::noise::smooth([(a.cos() * 0.9) as f32, (a.sin() * 0.9) as f32, i as f32 * 0.05], seed, [0; 3]) as f64, &|p| p);
    if matches!(s.kind.as_str(), "amphora" | "urn") && w.level < 2 {
        for x in [-1., 1.] {
            let p: &[D3] = if s.kind == "amphora" { &[[x * 0.34 * r, 0., 0.88 * h], [x * 0.62 * r, 0., 0.91 * h], [x * 0.88 * r, 0., 0.80 * h], [x * 0.84 * r, 0., 0.66 * h]] } else { &[[x * 0.94 * r, 0., 0.70 * h], [x * 1.22 * r, 0., 0.74 * h], [x * 1.24 * r, 0., 0.56 * h], [x * 0.94 * r, 0., 0.50 * h]] };
            handle(w, 0, &crate::model::curve::spline(p, false, 6), r * 0.075);
        }
    }
}

fn ladder(w: &mut Works, s: &Prop) {
    let [x, y, h] = s.size;
    let n = (h / 0.28).round().max(2.) as usize;
    let t = (x * 0.11).clamp(0.02, 0.07);
    let old = Cut { bevel: t * 0.18, rough: t * 0.05, knock: 0.05 + 0.2 * s.age, grain: 2, ..BOARD };
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x / 2., -x / 2. + t) } else { (x / 2. - t, x / 2.) }; w.block(0, [a, -y / 2., 0.], [b, y / 2., h], &old, &|p| p) }
    let r = (y * 0.24).min(t * 0.5);
    for i in 0..n {
        if w.d.next() < (s.age - 0.5) * 0.4 { continue }
        let z = h * (i as f64 + 0.6) / n as f64;
        let bow = w.d.from(-0.006, 0.006);
        // Turned rungs, thicker in their middle, through both rails.
        w.turned(0, &[[0., -x / 2. - 0.012], [r * 0.8, -x / 2. - 0.012], [r * 0.85, -x / 2. + t], [r, 0.], [r * 0.85, x / 2. - t], [r * 0.8, x / 2. + 0.012], [0., x / 2. + 0.012]], 12, &|_, _| 1., &move |p| [p[2], p[0], z + p[1] + bow * (1. - (2. * p[2] / x).powi(2))]);
    }
}

/// A lamp on a post, as streets have: cast iron, fluted, a lantern of six panes that widens upward, and in it a small flame over its burner.
fn lamp(w: &mut Works, s: &Prop) {
    let [d, _, h] = s.size;
    let k = d / 0.46;
    let lamp = 0.86 * k;
    let z0 = h - lamp;
    let round = |p: D3| p;
    // The foot, stepped; the shaft with flutes in it, thinner to its top; rings where one casting ends in the next.
    w.turned(0, &[[0., 0.], [d * 0.44, 0.], [d * 0.44, 0.09 * k], [d * 0.40, 0.11 * k], [d * 0.36, 0.12 * k], [d * 0.35, 0.15 * k], [d * 0.27, 0.21 * k], [d * 0.245, 0.26 * k], [d * 0.24, 0.62 * k], [d * 0.27, 0.64 * k], [d * 0.27, 0.68 * k], [d * 0.19, 0.74 * k], [d * 0.155, 0.80 * k]], 48, &|_, _| 1., &round);
    let flute = |a: f64, i: usize| if (1..=4).contains(&i) { 1. - 0.10 * (0.5 + 0.5 * (a * 12.).cos()).powf(0.6) } else { 1. };
    w.turned(0, &[[d * 0.155, 0.79 * k], [d * 0.150, 0.81 * k], [d * 0.128, z0 * 0.45], [d * 0.108, z0 * 0.80], [d * 0.100, z0 - 0.13 * k], [d * 0.105, z0 - 0.12 * k]], 96, &flute, &round);
    w.turned(0, &[[d * 0.10, z0 - 0.13 * k], [d * 0.14, z0 - 0.115 * k], [d * 0.14, z0 - 0.09 * k], [d * 0.09, z0 - 0.07 * k], [d * 0.085, z0 - 0.04 * k], [d * 0.16, z0 - 0.01 * k], [d * 0.24, z0 + 0.005 * k], [d * 0.25, z0 + 0.025 * k], [0., z0 + 0.03 * k]], 32, &|_, _| 1., &round);
    // The bar a ladder leans on.
    let zb = z0 - 0.28 * k;
    w.turned(0, &[[0., -0.34 * k], [0.020 * k, -0.335 * k], [0.022 * k, -0.31 * k], [0.011 * k, -0.29 * k], [0.011 * k, 0.29 * k], [0.022 * k, 0.31 * k], [0.020 * k, 0.335 * k], [0., 0.34 * k]], 12, &|_, _| 1., &move |p| [p[2], p[0], zb + p[1]]);
    // The lantern: at each corner a bar, between them a pane that sits in the bars and does not cross them.
    let (lo, hi) = (z0 + 0.03 * k, z0 + 0.50 * k);
    let (r0, r1) = (d * 0.24, d * 0.43);
    let at = move |a: f64, z: f64, off: f64| -> D3 { let r = r0 + (r1 - r0) * (z - lo) / (hi - lo) + off; [r * a.cos(), r * a.sin(), z] };
    let bar = Cut { bevel: 0.002, rough: 0., bulge: 0., grain: 0, knock: 0. };
    for i in 0..6 {
        let (a, b) = (TAU * i as f64 / 6., TAU * (i + 1) as f64 / 6.);
        let (sn, cs) = a.sin_cos();
        let map = move |p: D3| { let q = at(a, lo + p[2], 0.); [q[0] + cs * p[0] - sn * p[1], q[1] + sn * p[0] + cs * p[1], q[2]] };
        w.block(0, [-0.009 * k, -0.009 * k, -0.012 * k], [0.009 * k, 0.009 * k, hi - lo + 0.012 * k], &bar, &map);
        let pane = move |p: D3| { let (u, z) = (0.03 + 0.94 * p[0], lo + (hi - lo) * p[2]); let (p, q) = (at(a, z, -0.004), at(b, z, -0.004)); [p[0] + (q[0] - p[0]) * u, p[1] + (q[1] - p[1]) * u, z] };
        w.pane(1, [0., 0.], [1., 1.], 0., &pane);
        // A bow of iron half way up, as the panes are two.
        if w.level < 2 {
            let mid = lo + (hi - lo) * 0.66;
            let (p, q) = (at(a, mid, 0.), at(b, mid, 0.));
            let l = (q[0] - p[0]).hypot(q[1] - p[1]);
            let e = [(q[0] - p[0]) / l, (q[1] - p[1]) / l];
            let map = move |v: D3| [p[0] + e[0] * v[0] - e[1] * v[1], p[1] + e[1] * v[0] + e[0] * v[1], mid + v[2]];
            w.block(0, [0., -0.005 * k, -0.005 * k], [l, 0.005 * k, 0.005 * k], &bar, &map);
        }
    }
    // Its roof, six sides as the lantern has, with a vent on it and a knob.
    w.turned(0, &[[0., hi - 0.004 * k], [r1 * 1.10, hi - 0.004 * k], [r1 * 1.16, hi + 0.012 * k], [r1 * 1.10, hi + 0.030 * k], [r1 * 0.80, hi + 0.10 * k], [r1 * 0.42, hi + 0.175 * k], [r1 * 0.40, hi + 0.19 * k]], 6, &|_, _| 1., &round);
    w.turned(0, &[[r1 * 0.36, hi + 0.17 * k], [r1 * 0.36, hi + 0.225 * k], [r1 * 0.46, hi + 0.235 * k], [r1 * 0.40, hi + 0.265 * k], [r1 * 0.12, hi + 0.29 * k], [r1 * 0.08, hi + 0.30 * k], [r1 * 0.13, hi + 0.318 * k], [r1 * 0.08, hi + 0.335 * k], [0., lamp - 0.50 * k + hi]], 24, &|_, _| 1., &round);
    // The burner, and over it the mantle: narrow at its foot, round, open at the top. It is the only thing that glows.
    w.turned(0, &[[0.014 * k, lo - 0.002], [0.012 * k, lo + 0.09 * k], [0.026 * k, lo + 0.10 * k], [0.026 * k, lo + 0.115 * k], [0., lo + 0.118 * k]], 16, &|_, _| 1., &round);
    w.turned(2, &[[0., lo + 0.121 * k], [0.016 * k, lo + 0.122 * k], [0.028 * k, lo + 0.145 * k], [0.030 * k, lo + 0.17 * k], [0.022 * k, lo + 0.215 * k], [0.010 * k, lo + 0.245 * k], [0., lo + 0.25 * k]], 20, &|_, _| 1., &round);
}

pub fn prop(s: &Prop, part: u8, level: u8) -> Result<Mesh, String> {
    let mut w = Works::new(s.seed, 0x920B, level, mats(&s.what).len());
    match s.what.as_str() {
        "barrel" => barrel(&mut w, s),
        "bucket" => bucket(&mut w, s),
        "crate" => crate_(&mut w, s),
        "chest" => chest(&mut w, s),
        "book" => book(&mut w, s),
        "bottle" => bottle(&mut w, s),
        "pot" => pot(&mut w, s),
        "sack" => super::yard::sack(&mut w, s),
        "cart" => super::yard::cart(&mut w, s),
        "tent" => super::tent::tent(&mut w, s),
        "lamp" => lamp(&mut w, s),
        _ => ladder(&mut w, s),
    }
    Ok(w.mesh(part as usize))
}

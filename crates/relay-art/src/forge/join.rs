//! What holds one part to another: straps with buckles whose tongue goes through a hole, rings, rivets, stitches.

use super::loft::{curve, even, Edge, Skin};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

/// A round section, as [`Skin::hoop`] takes it.
pub fn wire(r: f32, n: usize) -> Vec<[f32; 2]> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * r, s * r] }).collect() }

/// A ring that hangs flat across `up`.
pub fn ring(m: &mut Skin, at: V3, up: V3, r: f32, thick: f32) {
    let x = unit(cross(up, if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
    let y = cross(up, x);
    let line: Vec<V3> = (0..36).map(|i| { let (s, c) = (i as f32 / 36. * TAU).sin_cos(); add(at, add(mul(x, c * r), mul(y, s * r))) }).collect();
    m.hoop(&line, up, &wire(thick, 10), Edge::Smooth);
}

/// A domed rivet on a small washer, or bare.
pub fn rivet(m: &mut Skin, at: V3, up: V3, r: f32, washer: bool) {
    let side = unit(cross(up, if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
    if washer { m.turned(at, up, side, &[[r * 1.7, -r * 0.3], [r * 1.7, r * 0.12], [r * 1.55, r * 0.22], [r * 0.8, r * 0.22]], 20, 1., Edge::Plain) }
    let z = if washer { r * 0.2 } else { 0. };
    m.turned(at, up, side, &[[r, z - r * 0.2], [r, z + r * 0.12], [r * 0.93, z + r * 0.34], [r * 0.74, z + r * 0.56], [r * 0.46, z + r * 0.72], [r * 0.18, z + r * 0.79], [0., z + r * 0.8]], 16, 1., Edge::Plain);
}

/// Small stitches along a line, each a thread that comes out and goes in again; `up` is the way out there.
pub fn stitches(t: &mut Skin, line: &[V3], up: &[V3], every: f32, r: f32) {
    let long: f32 = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
    let n = (long / every).floor() as usize;
    if n < 1 || line.len() < 2 { return }
    let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
    let on = |x: f32| -> (V3, V3) { let k = far.partition_point(|f| *f <= x).clamp(1, line.len() - 1); let u = ((x - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)).clamp(0., 1.); (lerp(line[k - 1], line[k], u), unit(lerp(up[k - 1], up[k], u))) };
    for i in 0..n {
        let (a, b) = ((i as f32 + 0.16) * long / n as f32, (i as f32 + 0.84) * long / n as f32);
        let rings: Vec<Vec<V3>> = (0..=3).map(|j| {
            let u = j as f32 / 3.;
            let (p, o) = on(a + (b - a) * u);
            let (q, _) = on((a + (b - a) * u + 0.0005).min(long));
            let (p0, _) = on((a + (b - a) * u - 0.0005).max(0.));
            let w = unit(sub(q, p0));
            let s = cross(o, w);
            let c = add(p, mul(o, r * (1.6 * (PI * u).sin() - 0.75)));
            (0..4).map(|k| { let (s0, c0) = (k as f32 / 4. * TAU).sin_cos(); add(c, add(mul(s, c0 * r), mul(o, s0 * r))) }).collect()
        }).collect();
        t.rings(&rings, true, false, Edge::Smooth);
    }
}

/// A buckle as a smith bends it: a frame with round corners, a bar the strap is folded round, and a tongue over the frame.
/// It lies at `at`, `along` the way the strap runs through it, `up` out. `wide` is the strap's.
pub fn buckle(m: &mut Skin, at: V3, along: V3, up: V3, wide: f32) {
    let side = cross(up, along);
    let (w, h, r) = (wide / 2. + wide * 0.13, wide * 0.52, (wide * 0.075).clamp(0.0011, 0.0036));
    let c = h * 0.55;
    let put = |x: f32, y: f32, z: f32| add(at, add(mul(side, x), add(mul(along, y), mul(up, z))));
    let mut line = Vec::new();
    for (cx, cy, from) in [(w - c, h - c, 0f32), (-w + c, h - c, PI / 2.), (-w + c, -h + c, PI), (w - c, -h + c, PI * 1.5)] {
        for i in 0..=7 { let a = from + PI / 2. * i as f32 / 7.; line.push(put(cx + c * a.cos(), cy + c * a.sin(), r * 0.9)) }
    }
    // Flat below, round above.
    let shape = [[-r, -r * 0.7], [-r * 0.6, -r * 0.95], [r * 0.6, -r * 0.95], [r, -r * 0.7], [r, r * 0.1], [r * 0.72, r * 0.66], [r * 0.25, r * 0.95], [-r * 0.25, r * 0.95], [-r * 0.72, r * 0.66], [-r, r * 0.1]];
    m.hoop(&line, up, &shape, Edge::Smooth);
    m.bar(&[put(-w + r * 0.4, 0., r * 0.4), put(0., 0., r * 0.4), put(w - r * 0.4, 0., r * 0.4)], |_| r * 0.72, 10);
    // The tongue: an eye round the bar, then out over the frame.
    let t = r * 0.62;
    let l: Vec<V3> = curve(&[put(0., r * 0.2, -r * 0.45), put(0., -r * 0.95, r * 0.2), put(0., -r * 0.2, r * 1.35), put(0., h * 0.3, r * 1.2), put(0., h * 0.72, r * 1.75), put(0., h + r * 0.45, r * 1.95)], 5);
    m.bar(&l, |k| t * (1.12 - 0.3 * k), 9);
}

/// What a strap is asked for.
pub struct Strap<'a> {
    /// Its line, along the outer side of what it lies on, and the way out there.
    pub line: &'a [V3],
    pub up: &'a [V3],
    pub wide: f32,
    pub thick: f32,
    /// Where along it a buckle is, 0 to 1; none for one riveted at both ends.
    pub buckle: Option<f32>,
    pub rivets: bool,
    pub sewn: bool,
    /// Where the same piece goes on past its two ends, from there: the middle of its thickness, and its way out.
    pub on: [&'a [(V3, V3)]; 2],
}

/// A strap, riveted at its ends, with its buckle, the holes past it, a keeper and a pointed end that hangs over.
pub fn strap(s: &Strap, hide: &mut Skin, metal: &mut Skin, thread: &mut Skin) {
    let long: f32 = s.line.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
    if long < s.wide * 0.8 { return }
    let n = ((long / (s.wide * 0.22).clamp(0.002, 0.006)).ceil() as usize).clamp(6, 260);
    let line = even(s.line, n);
    // The ways out at those places.
    let far: Vec<f32> = std::iter::once(0.).chain(s.line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
    let up: Vec<V3> = (0..n).map(|i| { let x = long * i as f32 / (n - 1) as f32; let k = far.partition_point(|f| *f <= x).clamp(1, s.line.len() - 1); unit(lerp(s.up[k - 1], s.up[k], ((x - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)).clamp(0., 1.))) }).collect();
    let lift = |i: usize, h: f32| add(line[i], mul(up[i], h));
    let t = s.thick;
    let at = |k: f32| ((k * (n - 1) as f32).round() as usize).min(n - 1);
    let step = long / (n - 1) as f32;
    let way = |i: usize| unit(sub(line[(i + 1).min(n - 1)], line[i.saturating_sub(1)]));
    let before = |of: &dyn Fn(&(V3, V3)) -> V3| -> Vec<V3> { s.on[0].iter().rev().map(of).collect() };
    let after = |of: &dyn Fn(&(V3, V3)) -> V3| -> Vec<V3> { s.on[1].iter().map(of).collect() };
    let whole = |l: &[V3], u: &[V3], ends: [bool; 2]| -> [Vec<V3>; 2] {
        let put = |mid: &[V3], of: &dyn Fn(&(V3, V3)) -> V3| [if ends[0] { before(of) } else { Vec::new() }, mid.to_vec(), if ends[1] { after(of) } else { Vec::new() }].concat();
        [put(l, &|x| x.0), put(u, &|x| x.1)]
    };
    let sew = |thread: &mut Skin, l: &[V3], u: &[V3]| {
        for side in [-1f32, 1.] {
            let e: Vec<V3> = (0..l.len()).map(|i| { let w = unit(sub(l[(i + 1).min(l.len() - 1)], l[i.saturating_sub(1)])); add(l[i], add(mul(cross(u[i], w), side * (s.wide / 2. - (s.wide * 0.12).clamp(0.0016, 0.003))), mul(u[i], t / 2.))) }).collect();
            stitches(thread, &e, u, (s.wide * 0.18).clamp(0.0028, 0.0048), 0.00036);
        }
    };
    match s.buckle {
        None => {
            let l: Vec<V3> = (0..n).map(|i| lift(i, t / 2.)).collect();
            let [a, b] = whole(&l, &up, [true; 2]);
            hide.band(&a, &b, |_| s.wide, t, true);
            if s.sewn { sew(thread, &l, &up) }
        }
        Some(k) => {
            // From the one end to the buckle's bar; from the other through its frame and on, over the first.
            let b = at(k.clamp(0.12, 0.88));
            let h = s.wide * 0.52;
            let short: Vec<usize> = (0..=b).collect();
            let l: Vec<V3> = short.iter().map(|i| lift(*i, t / 2.)).collect();
            let u: Vec<V3> = short.iter().map(|i| up[*i]).collect();
            let [a, w] = whole(&l, &u, [true, false]);
            hide.band(&a, &w, |_| s.wide, t, true);
            if s.sewn { let m = l.len(); sew(thread, &l[..m.saturating_sub(1)], &u[..m.saturating_sub(1)]) }
            let over = ((s.wide * 2.1 / step) as usize).min(b.saturating_sub(1));
            let end = b - over;
            let tail: Vec<usize> = (end..n).collect();
            // It rises over the bar, lies on the first half and comes down past the buckle.
            let high = |i: usize| -> f32 {
                let d = (i as f32 - b as f32) * step;
                if d <= 0. { t * 1.55 + (s.wide * 0.05) * (1. - (-d / (h * 0.9)).min(1.)) } else { t / 2. + (t * 1.1 + s.wide * 0.05) * (1. - (d / (h * 1.5)).min(1.)).powi(2) }
            };
            let l: Vec<V3> = tail.iter().map(|i| lift(*i, high(*i))).collect();
            let u: Vec<V3> = tail.iter().map(|i| up[*i]).collect();
            let [a, w] = whole(&l, &u, [false, true]);
            let all: f32 = a.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
            // Its free end cut to a blunt point.
            hide.band(&a, &w, |k| s.wide * 0.94 * (0.30 + 0.70 * (k * all / (s.wide * 0.55)).min(1.).powf(0.7)), t, true);
            if s.sewn { let from = (s.wide * 0.6 / step).ceil() as usize; if l.len() > from + 3 { sew(thread, &l[from..], &u[from..]) } }
            // Its tongue points away from where the long end comes in.
            let to = mul(way(b), -1.);
            buckle(metal, lift(b, t * 0.9), to, up[b], s.wide);
            // The keeper that holds the end down, then the holes that are not in use.
            let kp = b.saturating_sub((s.wide * 1.25 / step) as usize).max(end + 1);
            let (c, w, o) = (lift(kp, high(kp) - t * 0.45), way(kp), up[kp]);
            let side = cross(o, w);
            let (x, y) = (s.wide / 2. + t * 0.55, t * 1.45);
            let loop_: Vec<V3> = [(-x, -y), (-x * 0.5, -y), (x * 0.5, -y), (x, -y), (x + t * 0.3, -y * 0.3), (x + t * 0.3, y * 0.4), (x, y), (x * 0.5, y + t * 0.25), (-x * 0.5, y + t * 0.25), (-x, y), (-x - t * 0.3, y * 0.4), (-x - t * 0.3, -y * 0.3)].iter().map(|(a, b)| add(c, add(mul(side, *a), mul(o, *b)))).collect();
            let kw = s.wide * 0.22;
            hide.hoop(&loop_, w, &[[-t * 0.4, -kw / 2.], [t * 0.4, -kw / 2.], [t * 0.4, kw / 2.], [-t * 0.4, kw / 2.]], Edge::Plain);
            for j in [-1i32, 1, 2] {
                let i = b as i32 - (h * 0.95 / step) as i32 + j * (s.wide * 0.62 / step).max(1.) as i32;
                if i <= end as i32 + 1 || i >= n as i32 - 2 { continue }
                let i = i as usize;
                let p = lift(i, high(i) + t / 2. - 0.0002);
                let r = (s.wide * 0.06).clamp(0.0009, 0.002);
                // An eyelet: a ring pressed round the hole, dark in its middle by its depth.
                let line: Vec<V3> = { let (x, y) = (cross(up[i], way(i)), way(i)); (0..14).map(|k| { let (s, c) = (k as f32 / 14. * TAU).sin_cos(); add(p, add(mul(x, c * r), mul(y, s * r))) }).collect() };
                metal.hoop(&line, up[i], &wire(r * 0.36, 6), Edge::Smooth);
            }
        }
    }
    if s.rivets {
        let r = (s.wide * 0.13).clamp(0.0014, 0.0032);
        for i in [at((s.wide * 0.38 / long).min(0.2)), at(1. - (s.wide * 0.38 / long).min(0.2))] { rivet(metal, lift(i, if hide.woven { t * 1.9 } else { t }), up[i], r, true) }
    }
}

/// A band that goes round a belt and hangs down in front of it: where its two ends meet, under the belt.
pub fn round_belt(hide: &mut Skin, x: f32, high: f32, deep: f32, wide: f32, thick: f32) {
    let (z, t) = (high / 2. + 0.0015, thick / 2.);
    let l = curve(&[[x, -t, -z - 0.008], [x, -t, -z * 0.5], [x, -t, z * 0.5], [x, deep * 0.35, z + thick], [x, deep * 0.65, z + thick], [x, deep + t, z * 0.5], [x, deep + t, -z * 0.5], [x, deep * 0.6, -z - thick], [x, 0.0004 + t, -z - 0.006]], 4);
    let up: Vec<V3> = (0..l.len()).map(|i| { let w = unit(sub(l[(i + 1).min(l.len() - 1)], l[i.saturating_sub(1)])); let s = [1., 0., 0.]; let o = cross(s, w); if dot(o, [0., -1., 0.]) >= 0. || i > 8 { o } else { mul(o, -1.) } }).collect();
    hide.band(&l, &up, |_| wide, thick, true);
}

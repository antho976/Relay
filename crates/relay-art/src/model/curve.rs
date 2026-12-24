//! Things that run along a line: a section swept, rope, plaits, chain and screw threads, and the
//! lines themselves. A line is a list of points; every maker here takes any of them.

use super::Skin;
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f64::consts::{PI, TAU};

pub fn plus(a: D3, b: D3) -> D3 { std::array::from_fn(|k| a[k] + b[k]) }
pub fn minus(a: D3, b: D3) -> D3 { std::array::from_fn(|k| a[k] - b[k]) }
pub fn times(a: D3, s: f64) -> D3 { a.map(|x| x * s) }
pub fn inner(a: D3, b: D3) -> f64 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
pub fn outer(a: D3, b: D3) -> D3 { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }
pub fn long(a: D3) -> f64 { inner(a, a).sqrt() }
pub fn way(a: D3) -> D3 { let l = long(a); if l > 1e-300 { times(a, 1. / l) } else { [0.; 3] } }
pub fn between(a: D3, b: D3, t: f64) -> D3 { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) }
pub fn small(a: D3) -> V3 { a.map(|x| x as f32) }
/// `v` turned by `a` radians round the unit axis `k`.
pub fn turned(v: D3, k: D3, a: f64) -> D3 {
    let (s, c) = a.sin_cos();
    plus(plus(times(v, c), times(outer(k, v), s)), times(k, inner(k, v) * (1. - c)))
}
/// Any way square to `t`, the most upright one there is.
pub fn upright(t: D3) -> D3 {
    let up = if t[2].abs() < 0.92 { [0., 0., 1.] } else { [0., 1., 0.] };
    way(minus(up, times(t, inner(up, t))))
}

// ------------------------------------------------------------------ lines

/// A line with no point on top of the one before.
pub fn clean(p: &[D3]) -> Vec<D3> {
    let mut out: Vec<D3> = Vec::with_capacity(p.len());
    for q in p {
        if out.last().is_none_or(|l| long(minus(*q, *l)) > 1e-7) { out.push(*q) }
    }
    out
}

pub fn length(p: &[D3], closed: bool) -> f64 {
    let open: f64 = p.windows(2).map(|w| long(minus(w[1], w[0]))).sum();
    if closed && p.len() > 1 { open + long(minus(p[0], p[p.len() - 1])) } else { open }
}

/// The same line in `n` equal steps: n + 1 points, or n when it is closed.
pub fn even(p: &[D3], n: usize, closed: bool) -> Vec<D3> {
    let p = clean(p);
    if p.len() < 2 || n == 0 { return p }
    let mut all = p.clone();
    if closed { all.push(p[0]) }
    let mut runs = vec![0.];
    for w in all.windows(2) { runs.push(runs[runs.len() - 1] + long(minus(w[1], w[0]))) }
    let total = runs[runs.len() - 1];
    let mut k = 0;
    (0..if closed { n } else { n + 1 }).map(|i| {
        let s = total * i as f64 / n as f64;
        while k + 2 < runs.len() && runs[k + 1] < s { k += 1 }
        between(all[k], all[k + 1], ((s - runs[k]) / (runs[k + 1] - runs[k]).max(1e-300)).clamp(0., 1.))
    }).collect()
}

/// A smooth line through points (Catmull and Rom's, even where they are not evenly set), `each` steps between two.
pub fn spline(p: &[D3], closed: bool, each: usize) -> Vec<D3> {
    let p = clean(p);
    let n = p.len();
    if n < 3 || each < 2 { return p }
    let at = |i: isize| -> D3 {
        if closed { return p[i.rem_euclid(n as isize) as usize] }
        // Past an end the line goes on as it came.
        if i < 0 { plus(p[0], minus(p[0], p[1])) } else if i as usize >= n { plus(p[n - 1], minus(p[n - 1], p[n - 2])) } else { p[i as usize] }
    };
    let mut out = Vec::with_capacity(n * each + 1);
    for i in 0..if closed { n } else { n - 1 } {
        let q: [D3; 4] = std::array::from_fn(|k| at(i as isize + k as isize - 1));
        let mut t = [0f64; 4];
        for k in 1..4 { t[k] = t[k - 1] + long(minus(q[k], q[k - 1])).sqrt().max(1e-9) }
        for j in 0..each {
            let x = t[1] + (t[2] - t[1]) * j as f64 / each as f64;
            let l = |a: D3, b: D3, ta: f64, tb: f64| between(a, b, (x - ta) / (tb - ta));
            let (a1, a2, a3) = (l(q[0], q[1], t[0], t[1]), l(q[1], q[2], t[1], t[2]), l(q[2], q[3], t[2], t[3]));
            let (b1, b2) = (l(a1, a2, t[0], t[2]), l(a2, a3, t[1], t[3]));
            out.push(l(b1, b2, t[1], t[2]));
        }
    }
    if !closed { out.push(p[n - 1]) }
    out
}

/// An outline whose gentle corners, up to `sharp` degrees, are taken for points of a curve: each goes round in an arc between the
/// middles of its two sides, or as near as leaves the form what it was. What is already fine or sharp stays as it is.
pub fn eased(p: &[[f64; 2]], sharp: f64) -> Vec<[f64; 2]> {
    /// What nobody sees as a corner, degrees, and how much of the outline's size an arc may take off.
    const FINE: f64 = 9.;
    const OFF: f64 = 0.012;
    /// What no picture shows, metres: a corner that stands out by less stays, for a bead on a small thing costs what one on a large does.
    const SEEN: f64 = 0.00025;
    if p.len() < 3 { return p.to_vec() }
    let (lo, hi) = p.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), q| ([l[0].min(q[0]), l[1].min(q[1])], [h[0].max(q[0]), h[1].max(q[1])]));
    let size = (hi[0] - lo[0]).hypot(hi[1] - lo[1]);
    let mut out = vec![p[0]];
    for w in p.windows(3) {
        let [a, b, c] = [w[0], w[1], w[2]];
        let (u, v) = ([b[0] - a[0], b[1] - a[1]], [c[0] - b[0], c[1] - b[1]]);
        let (l, m) = (u[0].hypot(u[1]), v[0].hypot(v[1]));
        let turn = (u[0] * v[1] - u[1] * v[0]).atan2(u[0] * v[0] + u[1] * v[1]);
        if l.min(m) < 1e-7 || !(FINE..=sharp).contains(&turn.abs().to_degrees()) { out.push(b); continue }
        let t = (l.min(m) * 0.5).min(size * OFF / (turn.abs() / 4.).tan());
        if t * (turn.abs() / 4.).tan() < SEEN { out.push(b); continue }
        let r = t / (turn.abs() / 2.).tan();
        // From where the arc begins, by how far round it is.
        let (d, n) = ([u[0] / l, u[1] / l], { let s = turn.signum(); [-u[1] / l * s, u[0] / l * s] });
        let from = [b[0] - d[0] * t, b[1] - d[1] * t];
        let steps = ((turn.abs().to_degrees() / FINE).ceil() as usize).max(2);
        for i in 0..=steps {
            let (s, c) = (turn.abs() * i as f64 / steps as f64).sin_cos();
            let q = [from[0] + (d[0] * s + n[0] * (1. - c)) * r, from[1] + (d[1] * s + n[1] * (1. - c)) * r];
            if out.last().is_none_or(|o| (o[0] - q[0]).hypot(o[1] - q[1]) > 1e-7) { out.push([q[0].max(0.), q[1]]) }
        }
    }
    out.push(p[p.len() - 1]);
    out
}

/// A line through points whose bend runs on through them as well as its way (a cubic in each step, by the length of the
/// steps): what shines shows a corner wherever the bend jumps, though its outline has none.
pub fn fair(p: &[D3], closed: bool, each: usize) -> Vec<D3> {
    let mut p = clean(p);
    if closed && p.len() > 2 && long(minus(p[0], p[p.len() - 1])) <= 1e-7 { p.pop(); }
    let n = p.len();
    if n < 3 || each < 2 { return p }
    // A closed one is a long one that goes round and round: far from its ends no end is felt.
    let past = if closed { 16 } else { 0 };
    let q: Vec<D3> = if closed { (0..n + 2 * past + 1).map(|i| p[(i + past * n - past) % n]).collect() } else { p.clone() };
    let m = q.len();
    let h: Vec<f64> = q.windows(2).map(|w| long(minus(w[1], w[0]))).collect();
    // The second derivative at each point, none at the ends: three to a row, solved down and up again.
    let (mut over, mut bend) = (vec![0f64; m], vec![[0f64; 3]; m]);
    for i in 1..m - 1 {
        let want = times(minus(times(minus(q[i + 1], q[i]), 1. / h[i]), times(minus(q[i], q[i - 1]), 1. / h[i - 1])), 6.);
        let d = 2. * (h[i - 1] + h[i]) - h[i - 1] * over[i - 1];
        over[i] = h[i] / d;
        bend[i] = times(minus(want, times(bend[i - 1], h[i - 1])), 1. / d);
    }
    for i in (1..m - 1).rev() { bend[i] = minus(bend[i], times(bend[i + 1], over[i])) }
    let mut out = Vec::with_capacity(n * each + 1);
    for i in past..past + if closed { n } else { n - 1 } {
        for j in 0..each {
            let b = j as f64 / each as f64;
            let a = 1. - b;
            let k = h[i] * h[i] / 6.;
            out.push(plus(between(q[i], q[i + 1], b), plus(times(bend[i], (a * a * a - a) * k), times(bend[i + 1], (b * b * b - b) * k))));
        }
    }
    if !closed { out.push(p[n - 1]) }
    out
}

/// What hangs between two points, `slack` longer than the way straight across, in `n` steps.
pub fn hang(a: D3, b: D3, slack: f64, n: usize) -> Vec<D3> {
    let d = minus(b, a);
    let (h, v) = (d[0].hypot(d[1]), d[2]);
    let l = long(d) * (1. + slack.max(1e-6));
    if h < long(d) * 1e-3 {
        // Straight down and up again.
        let low = a[2].min(b[2]) - (l - v.abs()) / 2.;
        return even(&[a, [a[0], a[1], low], b], n, false);
    }
    // The curve z = c cosh((x - m) / c) of that length.
    let want = (l * l - v * v).sqrt() / h;
    let (mut lo, mut hi) = (1e-6, 60.);
    for _ in 0..80 {
        let u: f64 = (lo + hi) / 2.;
        if u.sinh() / u < want { lo = u } else { hi = u }
    }
    let c = h / (lo + hi);
    let m = h / 2. - c * (v / l).atanh();
    let z = |x: f64| c * ((x - m) / c).cosh();
    let fine: Vec<D3> = (0..=n * 4).map(|i| {
        let x = h * i as f64 / (n * 4) as f64;
        [a[0] + d[0] * x / h, a[1] + d[1] * x / h, a[2] + z(x) - z(0.)]
    }).collect();
    even(&fine, n, false)
}

pub fn helix(r: f64, r2: f64, turns: f64, h: f64, each: usize) -> Vec<D3> {
    let n = ((turns.abs() * each as f64).ceil() as usize).clamp(2, 200_000);
    (0..=n).map(|i| {
        let t = i as f64 / n as f64;
        let (s, c) = (TAU * turns * t).sin_cos();
        let r = r + (r2 - r) * t;
        [r * c, r * s, h * t]
    }).collect()
}

/// A place on a line: which way it goes, what is right and what is up there, and how far along it is.
#[derive(Clone, Copy)]
pub struct Frame {
    pub at: D3,
    pub t: D3,
    pub x: D3,
    pub y: D3,
    pub run: f64,
    /// At a corner: which way it turns, and how much wider a section is that lies in the mitre.
    pub bend: (D3, f64),
}

impl Frame {
    /// Where a section's point is, `x` to the right and `y` up.
    pub fn put(&self, x: f64, y: f64) -> D3 {
        let s = plus(times(self.x, x), times(self.y, y));
        plus(self.at, plus(s, times(self.bend.0, inner(s, self.bend.0) * (self.bend.1 - 1.))))
    }
}

/// Frames down a line that turn no more than the line does. `up`: what is up all the way, or at the start.
pub fn frames(p: &[D3], closed: bool, up: Option<D3>) -> Vec<Frame> {
    let p = clean(p);
    let n = p.len();
    if n < 2 { return Vec::new() }
    let seg = |i: isize| -> D3 {
        let i = if closed { i.rem_euclid(n as isize) } else { i.clamp(0, n as isize - 2) } as usize;
        way(minus(p[(i + 1) % n], p[i]))
    };
    let square = |y: D3, t: D3| { let s = minus(y, times(t, inner(y, t))); if long(s) > 1e-6 { way(s) } else { upright(t) } };
    let mut out: Vec<Frame> = Vec::with_capacity(n);
    let mut run = 0.;
    for i in 0..n {
        let (a, b) = (seg(i as isize - 1), seg(i as isize));
        let t = if long(plus(a, b)) > 1e-6 { way(plus(a, b)) } else { b };
        let y = match (up, out.last()) {
            (Some(u), _) => square(u, t),
            (None, None) => upright(t),
            (None, Some(last)) => {
                // Wang's double reflection: no turn of its own.
                let v = minus(p[i], last.at);
                let c = inner(v, v).max(1e-300);
                let (y, w) = (minus(last.y, times(v, 2. / c * inner(v, last.y))), minus(last.t, times(v, 2. / c * inner(v, last.t))));
                let u = minus(t, w);
                let c = inner(u, u);
                square(if c > 1e-18 { minus(y, times(u, 2. / c * inner(u, y))) } else { y }, t)
            }
        };
        if i > 0 { run += long(minus(p[i], p[i - 1])) }
        let half = inner(a, t).clamp(0.3, 1.);
        let turn = minus(b, a);
        out.push(Frame { at: p[i], t, x: outer(t, y), y, run, bend: (if half < 0.999_999 { square(turn, t) } else { [0.; 3] }, 1. / half) });
    }
    if closed && up.is_none() && n > 2 {
        // What it has turned by once round is taken back a little at each step.
        let (f, l) = (out[0], out[n - 1]);
        let v = minus(f.at, l.at);
        let c = inner(v, v).max(1e-300);
        let (y, w) = (minus(l.y, times(v, 2. / c * inner(v, l.y))), minus(l.t, times(v, 2. / c * inner(v, l.t))));
        let u = minus(f.t, w);
        let c = inner(u, u);
        let y = square(if c > 1e-18 { minus(y, times(u, 2. / c * inner(u, y))) } else { y }, f.t);
        let off = inner(outer(f.y, y), f.t).atan2(inner(f.y, y));
        let whole = length(&p, true).max(1e-300);
        out.iter_mut().for_each(|f| {
            let a = -off * f.run / whole;
            (f.x, f.y) = (turned(f.x, f.t, a), turned(f.y, f.t, a));
        });
    }
    // A line that starts straight up says nothing of what is up along it: a strap over a box stood on its edge for
    // the hair by which its first step leaned. Up is then up where the line runs most level.
    if up.is_none() && out[0].t[2].abs() > STEEP {
        let level = out.iter().min_by(|a, b| (a.t[2].abs() + a.run * 1e-9).total_cmp(&(b.t[2].abs() + b.run * 1e-9))).expect("two points");
        if level.t[2].abs() < STEEP {
            let y = square([0., 0., 1.], level.t);
            let off = inner(outer(level.y, y), level.t).atan2(inner(level.y, y));
            out.iter_mut().for_each(|f| (f.x, f.y) = (turned(f.x, f.t, off), turned(f.y, f.t, off)));
        }
    }
    out
}

/// How near straight up a way is, by its z, for it not to say what is up beside it.
const STEEP: f64 = 0.8;

// ------------------------------------------------------------------ sections

/// Sections by name, counter-clockwise, `w` across and `h` high. Bars are round their middle; mouldings
/// have their back on the line and stand out to its left, which is into a room drawn counter-clockwise.
pub const SECTIONS: [&str; 21] = ["round", "square", "diamond", "hexagon", "half_round", "angle", "channel", "tee", "i_beam", "rail", "blade", "strap", "ogee", "cove", "ovolo", "bead", "skirting", "crown", "architrave", "step", "gutter"];

pub fn section(name: &str, w: f64, h: f64, seg: usize) -> Option<Vec<[f64; 2]>> {
    let (a, b) = (w / 2., h / 2.);
    let round = |cx: f64, cy: f64, rx: f64, ry: f64, from: f64, to: f64, n: usize| (0..=n).map(move |i| { let t = (from + (to - from) * i as f64 / n as f64).to_radians(); [cx + rx * t.cos(), cy + ry * t.sin()] });
    let q = (seg / 4).max(2);
    // Mouldings are drawn up from the foot by how far they stand out, then turned over to the left.
    let out = |p: Vec<[f64; 2]>| -> Vec<[f64; 2]> {
        let mut p: Vec<[f64; 2]> = std::iter::once([0., 0.]).chain(p.into_iter().map(|[x, y]| [-x * w, y * h])).chain([[0., h]]).collect();
        p.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-9);
        p.reverse();
        p
    };
    let t = w.min(h) * 0.16;
    Some(match name {
        "round" => round(0., 0., a, b, 0., 360., seg.max(3)).take(seg.max(3)).collect(),
        "square" => vec![[-a, -b], [a, -b], [a, b], [-a, b]],
        "strap" => { let c = (b * 0.7).min(a * 0.2); vec![[-a + c, -b], [a - c, -b], [a, -b + c], [a, b - c], [a - c, b], [-a + c, b], [-a, b - c], [-a, -b + c]] }
        "diamond" => vec![[0., -b], [a, 0.], [0., b], [-a, 0.]],
        "hexagon" => round(0., 0., a, b, 0., 360., 6).take(6).collect(),
        "half_round" => round(0., -b, a, h, 0., 180., seg.max(4)).collect(),
        "blade" => vec![[-a, 0.], [-a * 0.55, -b * 0.82], [-a * 0.16, -b], [-a * 0.1, -b * 0.55], [a * 0.1, -b * 0.55], [a * 0.16, -b], [a * 0.55, -b * 0.82], [a, 0.], [a * 0.55, b * 0.82], [a * 0.16, b], [a * 0.1, b * 0.55], [-a * 0.1, b * 0.55], [-a * 0.16, b], [-a * 0.55, b * 0.82]],
        "angle" => vec![[-a, -b], [a, -b], [a, -b + t], [-a + t, -b + t], [-a + t, b], [-a, b]],
        "channel" => vec![[-a, -b], [a, -b], [a, b], [a - t, b], [a - t, -b + t], [-a + t, -b + t], [-a + t, b], [-a, b]],
        "tee" => vec![[-t / 2., -b], [t / 2., -b], [t / 2., b - t], [a, b - t], [a, b], [-a, b], [-a, b - t], [-t / 2., b - t]],
        "i_beam" => vec![[-a, -b], [a, -b], [a, -b + t], [t / 2., -b + t], [t / 2., b - t], [a, b - t], [a, b], [-a, b], [-a, b - t], [-t / 2., b - t], [-t / 2., -b + t], [-a, -b + t]],
        // A hand rail: a flat foot, hollows for the fingers, a round top.
        "rail" => { let mut p = vec![[-a * 0.55, -b], [a * 0.55, -b], [a * 0.55, -b * 0.55]]; p.extend(round(a * 0.62, -b * 0.18, a * 0.2, b * 0.28, 250., 180., q)); p.extend(round(0., b * 0.12, a, b * 0.88, 0., 180., q * 4)); p.extend(round(-a * 0.62, -b * 0.18, a * 0.2, b * 0.28, 0., -70., q)); p.push([-a * 0.55, -b * 0.55]); p }
        "gutter" => { let mut p: Vec<[f64; 2]> = round(0., b, a, h, 180., 360., seg.max(6)).collect(); p.extend(round(0., b, a * 0.88, h * 0.88, 360., 180., seg.max(6))); p }
        "ogee" => { let mut p = vec![[1., 0.], [1., 0.14]]; p.extend((0..=q * 2).map(|i| { let t = i as f64 / (q * 2) as f64; [0.94 - 0.74 * (t - (TAU * t).sin() / TAU * 0.9), 0.18 + 0.68 * t] })); p.extend([[0.2, 0.9], [0.13, 0.9], [0.13, 1.]]); out(p) }
        "cove" => { let mut p = vec![[1., 0.], [1., 0.12]]; p.extend(round(1., 1. - 0.12, 0.84, 0.76, 270., 180., q * 2)); p.push([0.16, 1.]); out(p) }
        "ovolo" => { let mut p = vec![[1., 0.], [1., 0.12]]; p.extend(round(0.12, 0.16, 0.8, 0.72, 0., 90., q * 2)); p.push([0.12, 1.]); out(p) }
        "bead" => out(round(0., 0.5, 1., 0.5, -90., 90., q * 4).collect()),
        "step" => out(vec![[1., 0.], [1., 0.34], [0.66, 0.34], [0.66, 0.67], [0.33, 0.67], [0.33, 1.]]),
        "skirting" => { let mut p = vec![[1., 0.], [1., 0.62], [0.86, 0.64]]; p.extend((0..=q * 2).map(|i| { let t = i as f64 / (q * 2) as f64; [0.86 - 0.5 * (t - (TAU * t).sin() / TAU), 0.66 + 0.24 * t] })); p.extend(round(0.18, 0.95, 0.18, 0.05, -60., 90., q)); out(p) }
        "crown" => { let mut p = vec![[0.14, 0.], [0.16, 0.08], [0.24, 0.1]]; p.extend((0..=q * 3).map(|i| { let t = i as f64 / (q * 3) as f64; [0.24 + 0.6 * (t + (TAU * t).sin() / TAU * 0.8), 0.14 + 0.66 * t] })); p.extend([[0.88, 0.84], [1., 0.84], [1., 1.]]); out(p) }
        "architrave" => { let mut p = vec![[0.55, 0.], [0.55, 0.3], [0.68, 0.33], [0.68, 0.62], [0.8, 0.65]]; p.extend(round(0.8, 0.78, 0.2, 0.1, -90., 90., q * 2)); p.extend([[0.8, 0.9], [0.7, 0.92], [0.7, 1.]]); out(p) }
        _ => return None,
    })
}

/// A section run along a line.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Sweep {
    pub path: Vec<D3>,
    /// One for all of the way, or one for each point.
    pub sections: Vec<Vec<[f64; 2]>>,
    /// How large at each point, across and up; one for all, or one each.
    pub scale: Vec<[f64; 2]>,
    /// Degrees it is turned by at each point.
    pub twist: Vec<f64>,
    pub closed: bool,
    pub cap: [bool; 2],
    pub up: Option<D3>,
}

pub fn sweep(s: &Sweep) -> Result<Mesh, String> {
    let f = frames(&s.path, s.closed, s.up);
    if f.len() < 2 { return Err("sweep() needs a path of two points or more that differ".into()) }
    let pick = |i: usize, n: usize| if n == f.len() { i } else if n > 1 { (i * (n - 1)) / (f.len() - 1).max(1) } else { 0 };
    let rings: Vec<Vec<V3>> = f.iter().enumerate().map(|(i, f)| {
        let sec = &s.sections[pick(i, s.sections.len())];
        let [w, h] = s.scale.get(pick(i, s.scale.len())).copied().unwrap_or([1.; 2]);
        if w.abs().max(h.abs()) < 1e-5 { return vec![small(f.at)] }
        let (sn, cs) = s.twist.get(pick(i, s.twist.len())).copied().unwrap_or(0.).to_radians().sin_cos();
        sec.iter().map(|[x, y]| { let (x, y) = (x * w, y * h); small(f.put(x * cs - y * sn, x * sn + y * cs)) }).collect()
    }).collect();
    let sec = &s.sections[0];
    let mut round = vec![0.];
    for i in 0..sec.len() { let (a, b) = (sec[i], sec[(i + 1) % sec.len()]); round.push(round[i] + (a[0] - b[0]).hypot(a[1] - b[1])) }
    let mean = s.scale.iter().map(|s| (s[0].abs() + s[1].abs()) / 2.).sum::<f64>() / s.scale.len().max(1) as f64;
    let vs: Vec<f32> = round.iter().map(|r| (r * if s.scale.is_empty() { 1. } else { mean }) as f32).collect();
    let mut us: Vec<f32> = f.iter().map(|f| f.run as f32).collect();
    if s.closed { us.push(length(&s.path, true) as f32) }
    let mut k = Skin::default();
    k.rings(&rings, &us, &vs, s.closed);
    if !s.closed {
        if s.cap[0] { k.cap(&rings[0], &s.sections[0], false) }
        if s.cap[1] { k.cap(&rings[rings.len() - 1], &s.sections[s.sections.len() - 1], true) }
    }
    Ok(k.mesh())
}

/// A round bar's rings down frames, `r` thick at each.
#[allow(clippy::too_many_arguments)]
pub(crate) fn bar(k: &mut Skin, f: &[(D3, D3, D3)], r: &[f64], seg: usize, us: &[f32], v0: f32, caps: bool, closed: bool) {
    let rings: Vec<Vec<V3>> = f.iter().zip(r).map(|((at, x, y), r)| (0..seg).map(|j| { let (s, c) = (TAU * j as f64 / seg as f64).sin_cos(); small(plus(*at, plus(times(*x, c * r), times(*y, s * r)))) }).collect()).collect();
    let mid = r.iter().sum::<f64>() / r.len().max(1) as f64;
    let vs: Vec<f32> = (0..=seg).map(|j| v0 + (TAU * mid * j as f64 / seg as f64) as f32).collect();
    let was = std::mem::replace(&mut k.soft, true);
    k.rings(&rings, us, &vs, closed);
    k.soft = was;
    if caps && !closed {
        let flat: Vec<[f64; 2]> = (0..seg).map(|j| { let (s, c) = (TAU * j as f64 / seg as f64).sin_cos(); [c * mid, s * mid] }).collect();
        k.cap(&rings[0], &flat, false);
        k.cap(&rings[rings.len() - 1], &flat, true);
    }
}

// ------------------------------------------------------------------ rope

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Rope {
    pub path: Vec<D3>,
    /// Half as thick as the whole.
    pub r: f64,
    pub strands: u32,
    /// "laid" (strands round each other), "flat" (three plaited like hair) or "round" (a sleeve woven both ways).
    pub how: String,
    /// How far a strand goes along while it goes once round, in metres.
    pub pitch: f64,
    pub closed: bool,
    /// Sides of a strand.
    pub seg: u32,
    /// Its ends bound with twine.
    pub bound: bool,
}

pub fn rope(s: &Rope) -> Result<Mesh, String> {
    let whole = length(&clean(&s.path), s.closed);
    if whole < s.r * 0.1 { return Err("the rope's path has no length".into()) }
    let n = s.strands.max(2) as usize;
    let per = match s.how.as_str() { "laid" => 14, "flat" => 18, _ => 6 * (n / 2).max(2) } as f64;
    // A long one is seen whole, so its strands are plainer.
    let (per, seg) = if s.seg > 0 { (per, s.seg) } else {
        let at = |(k, seg): (f64, u32)| (per * k, seg);
        let many = |(per, seg): (f64, u32)| whole / s.pitch * per * (n as u32 * seg * 2) as f64;
        [(1., 8), (0.75, 6)].map(at).into_iter().find(|x| many(*x) < 9000.).unwrap_or(at((0.58, 5)))
    };
    let turns = if s.closed { (whole / s.pitch).round().max(1.) } else { whole / s.pitch };
    let steps = (turns * per).ceil().max(4.) as usize;
    if steps * n * seg as usize > 3_000_000 { return Err(format!("a rope {whole:.1} m long and {:.1} cm thick has {} million triangles in strands: make it thicker, or use solid.tube with a picture of rope for what is far", s.r * 200., steps * n * seg as usize * 2 / 1_000_000)) }
    // Smooth through the corners a path has, then even steps.
    let line = even(&if s.path.len() > 2 && s.path.len() < 64 { spline(&s.path, s.closed, 12) } else { s.path.clone() }, steps, s.closed);
    let f = frames(&line, s.closed, None);
    let total = length(&line, s.closed).max(1e-9);
    let mut k = Skin::default();
    let half = n / 2;
    // A strand's own thickness, and how far from the middle it runs.
    let core = s.how == "laid" && n >= 6;
    let round = if core { n - 1 } else { n } as f64;
    let (rs, rc) = match s.how.as_str() {
        "laid" => { let x = (PI / round).sin(); let rs = s.r * x / (1. + x); (rs * 1.06, s.r - rs) }
        "flat" => (s.r * 0.5, s.r * 0.5),
        _ => { let rs = s.r * (PI / half.max(2) as f64).sin() * 0.62; let rs = rs.min(s.r * 0.36); (rs, s.r - rs * 1.6) }
    };
    for i in 0..n {
        let place = |fr: &Frame| -> (f64, f64) {
            let t = turns * fr.run / total;
            match s.how.as_str() {
                "laid" if core && i == n - 1 => (0., 0.),
                "laid" => { let a = TAU * (t + i as f64 / round); (rc * a.cos(), rc * a.sin()) }
                "flat" => { let a = TAU * (t + i as f64 / n as f64); (s.r * 1.05 * a.sin(), rs * 0.92 * (2. * a).sin()) }
                _ => {
                    let h = half.max(1) as f64;
                    let (side, j) = if i < half { (1., i) } else { (-1., i - half) };
                    let a = TAU * (side * t + j as f64 / h);
                    let r = rc + side * rs * 0.62 * (PI * 2. * t * h).cos();
                    (r * a.cos(), r * a.sin())
                }
            }
        };
        let mid: Vec<D3> = f.iter().map(|f| { let (x, y) = place(f); plus(f.at, plus(times(f.x, x), times(f.y, y))) }).collect();
        let m = mid.len();
        let own: Vec<(D3, D3, D3)> = (0..m).map(|j| {
            let (a, b) = if s.closed { (mid[(j + m - 1) % m], mid[(j + 1) % m]) } else { (mid[j.saturating_sub(1)], mid[(j + 1).min(m - 1)]) };
            let t = way(minus(b, a));
            let out = minus(mid[j], f[j].at);
            // Flat side to the middle, so that nothing turns by itself.
            let y = if s.how == "flat" || long(out) < rs * 0.01 { f[j].y } else { way(out) };
            let y = way(minus(y, times(t, inner(y, t))));
            (mid[j], outer(t, y), y)
        }).collect();
        // Strands press each other flat a little.
        let wide = if s.how == "laid" { 1. } else { 1.08 };
        let own: Vec<(D3, D3, D3)> = own.into_iter().map(|(a, x, y)| (a, times(x, wide), y)).collect();
        let mut us: Vec<f32> = f.iter().map(|f| f.run as f32).collect();
        if s.closed { us.push(total as f32) }
        bar(&mut k, &own, &vec![rs; m], seg.max(3) as usize, &us, i as f32 * 0.37 * rs as f32, true, s.closed);
    }
    if s.bound && !s.closed {
        for end in [0, f.len() - 1] {
            let (c, dir) = (f[end], if end == 0 { 1. } else { -1. });
            let t = s.r * 0.16;
            let turns = 8usize;
            for j in 0..turns {
                let at = plus(c.at, times(c.t, dir * (t + j as f64 * t * 1.9)));
                let ring: Vec<(D3, D3, D3)> = (0..20).map(|q| { let (sn, cs) = (TAU * q as f64 / 20.).sin_cos(); let o = plus(times(c.x, cs), times(c.y, sn)); (plus(at, times(o, s.r * 0.99)), c.t, o) }).collect();
                bar(&mut k, &ring, &[t; 20], 6, &(0..=20).map(|q| (q as f64 / 20. * TAU * s.r) as f32).collect::<Vec<_>>(), 0., false, true);
            }
        }
    }
    Ok(k.mesh())
}

// ------------------------------------------------------------------ chain

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Chain {
    pub path: Vec<D3>,
    /// How thick the wire is.
    pub wire: f64,
    /// A link's own length and width over all.
    pub link: [f64; 2],
    /// "oval", "round", "square" or "stud".
    pub how: String,
    /// Degrees each link is turned against the one before.
    pub turn: f64,
    pub closed: bool,
    pub seg: u32,
}

/// A link lying along x, flat in xy.
fn link(s: &Chain, k: &mut Skin) {
    let (w, seg) = (s.wire / 2., s.seg.max(4) as usize);
    let (l, b) = (s.link[0] / 2. - w, s.link[1] / 2. - w);
    let bow = (seg * 3 / 4).max(5);
    let r = if s.how == "square" { b * 0.35 } else { b.min(l) };
    let mut p: Vec<D3> = Vec::new();
    for (sx, sy, a0) in [(1., 1., 0.), (-1., 1., 90.), (-1., -1., 180.), (1., -1., 270.)] {
        for i in 0..=bow { let a: f64 = f64::to_radians(a0 + 90. * i as f64 / bow as f64); p.push([sx * (l - r) + r * a.cos(), sy * (b - r) + r * a.sin(), 0.]) }
    }
    let mut p = clean(&p);
    while p.len() > 3 && long(minus(p[0], p[p.len() - 1])) < 1e-7 { p.pop(); }
    let f = frames(&p, true, Some([0., 0., 1.]));
    let own: Vec<(D3, D3, D3)> = f.iter().map(|f| (f.at, f.x, f.y)).collect();
    let mut us: Vec<f32> = f.iter().map(|f| f.run as f32).collect();
    us.push(length(&p, true) as f32);
    bar(k, &own, &vec![w; own.len()], seg, &us, 0., false, true);
    if s.how == "stud" {
        let y = |t: f64| [0., -b + 2. * b * t, 0.];
        let f: Vec<(D3, D3, D3)> = (0..=6).map(|i| (y(i as f64 / 6.), [1., 0., 0.], [0., 0., 1.])).collect();
        let r: Vec<f64> = (0..=6).map(|i| w * (0.72 + 0.5 * ((i as f64 / 3.) - 1.).abs().powi(2))).collect();
        bar(k, &f, &r, seg, &(0..=6).map(|i| (2. * b * i as f64 / 6.) as f32).collect::<Vec<_>>(), 0., true, false);
    }
}

pub fn chain(s: &Chain) -> Result<Mesh, String> {
    let line = clean(&if s.path.len() > 2 && s.path.len() < 64 { spline(&s.path, s.closed, 12) } else { s.path.clone() });
    let whole = length(&line, s.closed);
    // From where one link's inside ends to where the next one's does, with a hair of room.
    let step = s.link[0] - 2. * s.wire * 1.015;
    let n = (whole / step).round().max(1.) as usize;
    let n = if s.closed { (n / 2 * 2).max(4) } else { n };
    let s = &Chain { seg: if s.seg > 0 { s.seg } else { match n { 0..=30 => 8, 31..=90 => 6, _ => 5 } }, ..s.clone() };
    if n * s.seg as usize * s.seg as usize * 6 > 6_000_000 { return Err(format!("a chain of {n} links has too many triangles; use larger links")) }
    // The joints lie on the path, each one link's step from the last as the crow flies: the links are
    // made that hair longer or shorter with which the last joint is at the path's end.
    let march = |step: f64| -> (Vec<D3>, f64) {
        let mut all = line.clone();
        if s.closed { all.push(line[0]) }
        let (mut k, mut t, mut at, mut out) = (0, 0f64, all[0], vec![all[0]]);
        while out.len() <= n {
            // The next crossing of the ball round the last joint.
            let mut found = false;
            while k + 1 < all.len() {
                let (a, b) = (all[k], all[k + 1]);
                let (d, f) = (minus(b, a), minus(a, at));
                let (qa, qb, qc) = (inner(d, d), 2. * inner(f, d), inner(f, f) - step * step);
                let disc = qb * qb - 4. * qa * qc;
                if qa > 0. && disc >= 0. {
                    let x = (-qb + disc.sqrt()) / (2. * qa);
                    if x >= t - 1e-12 && x <= 1. { (at, t, found) = (between(a, b, x), x, true); break }
                }
                (k, t) = (k + 1, 0.);
            }
            if !found { break }
            out.push(at);
        }
        let left = if out.len() <= n { -1. } else { long(minus(all[all.len() - 1], at)) + 1e-9 };
        (out, left)
    };
    let (mut lo, mut hi) = (step * 0.5, step * 1.6);
    for _ in 0..40 { let x = (lo + hi) / 2.; if march(x).1 < 0. { hi = x } else { lo = x } }
    let by = lo / step;
    let joints = march(lo).0;
    let own = Chain { wire: s.wire * by, link: s.link.map(|x| x * by), ..s.clone() };
    let mut one = Skin::default();
    link(&own, &mut one);
    let mut k = Skin::default();
    let mids: Vec<D3> = joints.windows(2).map(|w| times(plus(w[0], w[1]), 0.5)).collect();
    if mids.is_empty() { return Err("the chain's path is shorter than one link".into()) }
    let f = if mids.len() > 1 { frames(&mids, s.closed, None) } else { let t = way(minus(joints[1], joints[0])); let y = upright(t); vec![Frame { at: mids[0], t, x: outer(t, y), y, run: 0., bend: ([0.; 3], 1.) }] };
    for (i, (w, f)) in joints.windows(2).zip(&f).enumerate() {
        let t = way(minus(w[1], w[0]));
        let a = (s.turn * i as f64 + 45.).to_radians();
        let y = way(minus(f.y, times(t, inner(f.y, t))));
        let y = turned(y, t, a);
        k.copy(&one, |p| { let p = p.map(f64::from); small(plus(f.at, plus(times(t, p[0]), plus(times(y, p[1]), times(outer(t, y), p[2]))))) });
    }
    Ok(k.mesh())
}

// ------------------------------------------------------------------ threads

/// A screw's thread along z from 0 to `h`: `r` its outside, or, `inside`, a nut's.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Thread {
    pub r: f64,
    pub h: f64,
    pub pitch: f64,
    pub deep: f64,
    pub seg: u32,
    pub inside: bool,
}

/// Rows of points from the thread's one end to the other, a row a place round it; the ends run out.
fn threaded(s: &Thread) -> Vec<Vec<D3>> {
    let seg = s.seg.max(8) as usize;
    // Foot, rise, top and fall of one turn, by share of the pitch.
    const TURN: [(f64, f64); 4] = [(0., 0.), (0.375, 1.), (0.5, 1.), (0.875, 0.)];
    let turns = (s.h / s.pitch).ceil() as i64 + 1;
    (0..seg).map(|i| {
        let a = i as f64 / seg as f64;
        let (sn, cs) = (TAU * a).sin_cos();
        let mut row: Vec<D3> = Vec::new();
        for t in -1..turns {
            for (z, up) in TURN {
                let z = (t as f64 + a + z) * s.pitch;
                let ends = (z / (s.pitch * 0.9)).min((s.h - z) / (s.pitch * 0.9)).clamp(0., 1.);
                let up = if s.inside { 1. - (1. - up) * ends } else { up * ends };
                let r = s.r - s.deep + s.deep * up;
                row.push([r * cs, r * sn, z.clamp(0., s.h)]);
            }
        }
        row
    }).collect()
}

pub fn thread(s: &Thread) -> Mesh {
    let rows = threaded(s);
    let (n, m) = (rows.len(), rows[0].len());
    let mut k = Skin::default();
    // Rings go up the axis, each a slanted loop: the seam meets the next turn of the row.
    let id: Vec<Vec<u32>> = rows.iter().map(|r| r.iter().map(|p| k.point(small(*p))).collect()).collect();
    let uv = |i: usize, j: usize| [(TAU * s.r * i as f64 / n as f64) as f32, (rows[i % n][j.min(m - 1)][2]) as f32];
    for i in 0..n {
        let i2 = (i + 1) % n;
        for j in 0..m - 1 {
            // Going past the seam the same height is one turn, four points, back.
            let to = |j: usize| if i2 == 0 { (j + 4).min(m - 1) } else { j };
            let v = [id[i][j], id[i2][to(j)], id[i2][to(j + 1)], id[i][j + 1]];
            let u = [uv(i, j), uv(i + 1, j), uv(i + 1, j + 1), uv(i, j + 1)];
            if s.inside { k.quad([v[3], v[2], v[1], v[0]], [u[3], u[2], u[1], u[0]]) } else { k.quad(v, u) }
        }
    }
    if !s.inside {
        for (z, up) in [(0., false), (s.h, true)] {
            let c = k.point([0., 0., z as f32]);
            for i in 0..n {
                let j = if up { m - 1 } else { 0 };
                let (a, b) = (id[i][j], id[(i + 1) % n][j]);
                k.tri(if up { [a, b, c] } else { [b, a, c] }, [[0.; 2]; 3]);
            }
        }
    }
    k.mesh().weld(1e-7)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_fair_line_bends_on_through_its_points() {
        // How much more it bends in one short step than in the one before, at worst.
        let jump = |p: &[D3], round: bool| {
            let p = even(p, 400, round);
            let step: Vec<D3> = p.windows(2).map(|w| minus(w[1], w[0])).collect();
            let bend: Vec<f64> = step.windows(2).map(|w| { let c = w[0][0] * w[1][2] - w[0][2] * w[1][0]; c / long(w[0]).powi(3) }).collect();
            // Over a few steps, as straight pieces lie unevenly under even ones.
            let soft: Vec<f64> = bend.as_chunks::<8>().0.iter().map(|b| b.iter().sum::<f64>() / 8.).collect();
            soft.windows(2).map(|w| (w[1] - w[0]).abs()).fold(0., f64::max)
        };
        let glass: Vec<D3> = [(0.041, 0.084), (0.043, 0.090), (0.052, 0.112), (0.0575, 0.140), (0.056, 0.165), (0.047, 0.195), (0.040, 0.212), (0.039, 0.222)].map(|(r, z)| [r, 0., z]).to_vec();
        let (as_ever, fair_one) = (jump(&spline(&glass, false, 64), false), jump(&fair(&glass, false, 64), false));
        assert!(fair_one < as_ever * 0.5, "{fair_one} and {as_ever}");
        // It goes through every point, and a closed one through a circle's is the circle, all the way round.
        let f = fair(&glass, false, 64);
        assert!(glass.iter().enumerate().all(|(i, g)| long(minus(f[i * 64], *g)) < 1e-9));
        let ring: Vec<D3> = (0..12).map(|i| { let a = TAU * i as f64 / 12.; [a.cos(), 0., a.sin()] }).collect();
        let round = fair(&ring, true, 16);
        assert!(round.len() == 12 * 16 && round.iter().all(|p| (long(*p) - 1.).abs() < 1e-3), "{:?}", round.iter().map(|p| (long(*p) - 1.).abs()).fold(0., f64::max));
    }

    #[test]
    fn what_hangs_is_as_long_as_it_should_be() {
        for (a, b, slack) in [([0., 0., 1.], [2., 0., 1.], 0.1), ([0., 0., 0.], [1., 2., 3.], 0.4), ([0., 0., 0.], [0., 0., 1.], 0.5), ([0., 0., 0.], [5., 0., 0.], 0.001)] {
            let p = hang(a, b, slack, 200);
            let want = long(minus(b, a)) * (1. + slack);
            assert!((length(&p, false) - want).abs() < want * 5e-3, "{a:?} {b:?}: {} for {want}", length(&p, false));
            assert!(long(minus(p[0], a)) < 1e-9 && long(minus(p[200], b)) < 1e-6);
        }
    }

    #[test]
    fn frames_do_not_turn_by_themselves_and_meet_when_closed() {
        let ring: Vec<D3> = (0..60).map(|i| { let a = TAU * i as f64 / 60.; [a.cos(), a.sin(), 0.3 * (2. * a).sin()] }).collect();
        let f = frames(&ring, true, None);
        let turn = |a: &Frame, b: &Frame| inner(a.y, b.y).acos();
        assert!((0..60).all(|i| turn(&f[i], &f[(i + 1) % 60]) < 0.12), "one turns more than the line does");
        assert!(f.iter().all(|f| inner(f.t, f.y).abs() < 1e-6 && (long(f.x) - 1.).abs() < 1e-6));
    }

    #[test]
    fn sections_go_round_the_right_way() {
        for s in SECTIONS {
            let p = section(s, 0.2, 0.1, 16).unwrap();
            assert!(relay_mesh::tri::signed_area2(&p) > 0., "{s}");
            let (lo, hi) = p.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
            // A hexagon stays a regular one's shape: flat to flat is less than point to point.
            let high = if s == "hexagon" { 0.1 * 0.75f64.sqrt() } else { 0.1 };
            assert!((hi[0] - lo[0] - 0.2).abs() < 2e-3 && (hi[1] - lo[1] - high).abs() < 2e-3, "{s}: {lo:?} {hi:?}");
        }
    }

    fn turns(p: &[[f64; 2]]) -> Vec<f64> {
        p.windows(3).map(|w| { let (u, v) = ([w[1][0] - w[0][0], w[1][1] - w[0][1]], [w[2][0] - w[1][0], w[2][1] - w[1][1]]); (u[0] * v[1] - u[1] * v[0]).atan2(u[0] * v[0] + u[1] * v[1]).to_degrees().abs() }).collect()
    }

    #[test]
    fn an_outline_of_few_points_is_a_curve_and_its_corners_stay() {
        // A tank: a flat foot, a shoulder told by five points, a neck.
        let tank = [[0., 0.], [0.074, 0.], [0.078, 0.020], [0.078, 0.044], [0.072, 0.056], [0.060, 0.063], [0.040, 0.067], [0.040, 0.080], [0., 0.080]];
        let l = eased(&tank, 40.);
        assert!(turns(&l).iter().all(|t| *t < 12. || *t > 40.), "{:.0?}", turns(&l));
        assert!([1usize, 6, 7].iter().all(|i| l.contains(&tank[*i])), "sharp corners are where they were");
        // Nothing of it goes out of the form it was given, nor far into it.
        assert!(l.iter().all(|p| p[0] <= 0.078 + 1e-9 && tank.windows(2).any(|w| { let (d, e) = ([w[1][0] - w[0][0], w[1][1] - w[0][1]], [p[0] - w[0][0], p[1] - w[0][1]]); let t = ((d[0] * e[0] + d[1] * e[1]) / (d[0] * d[0] + d[1] * d[1])).clamp(0., 1.); (e[0] - d[0] * t).hypot(e[1] - d[1] * t) < 0.002 })));
        assert_eq!(eased(&tank, 0.), tank.to_vec());
        // What is fine already has no more points than it had.
        let ball: Vec<[f64; 2]> = (0..=40).map(|i| { let a = (i as f64 / 40. - 0.5) * std::f64::consts::PI; [a.cos(), a.sin()] }).collect();
        assert_eq!(eased(&ball, 40.), ball);
    }
}

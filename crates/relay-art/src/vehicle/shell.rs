//! Bodywork: smooth surfaces told by a few rows of points, and panels cut out of them along drawn lines, each with a
//! rolled lip and a gap to the next. Every point of a panel has the surface's own way out, so light runs over it
//! unbroken whatever its triangles are.

use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Mesh};
use std::f64::consts::{FRAC_PI_2, PI, TAU};
use std::sync::Arc;

pub type P = [f64; 3];
pub type Q = [f64; 2];

pub fn add(a: P, b: P) -> P { [a[0] + b[0], a[1] + b[1], a[2] + b[2]] }
pub fn sub(a: P, b: P) -> P { [a[0] - b[0], a[1] - b[1], a[2] - b[2]] }
pub fn mul(a: P, k: f64) -> P { a.map(|x| x * k) }
pub fn mad(a: P, b: P, k: f64) -> P { [a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k] }
pub fn dot(a: P, b: P) -> f64 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
pub fn cross(a: P, b: P) -> P { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }
pub fn len(a: P) -> f64 { dot(a, a).sqrt() }
pub fn unit(a: P) -> P { let l = len(a); if l > 1e-12 { mul(a, 1. / l) } else { [0., 0., 1.] } }
pub fn lerp(a: P, b: P, t: f64) -> P { mad(a, sub(b, a), t) }
pub fn mix(a: f64, b: f64, t: f64) -> f64 { a + (b - a) * t }
/// 0 up to `a`, 1 from `b`, smooth between.
pub fn ease(a: f64, b: f64, x: f64) -> f64 { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) }

/// A place and three ways square to each other.
#[derive(Clone, Copy, Debug)]
pub struct Frame { pub o: P, pub x: P, pub y: P, pub z: P }

impl Frame {
    pub const HERE: Frame = Frame { o: [0.; 3], x: [1., 0., 0.], y: [0., 1., 0.], z: [0., 0., 1.] };
    pub fn at(o: P) -> Frame { Frame { o, ..Frame::HERE } }
    /// Its z along `z`, its x as near `x` as that allows.
    pub fn along(o: P, z: P, x: P) -> Frame {
        let z = unit(z);
        let mut x = sub(x, mul(z, dot(x, z)));
        if len(x) < 1e-6 { x = if z[0].abs() < 0.9 { [1., 0., 0.] } else { [0., 1., 0.] }; x = sub(x, mul(z, dot(x, z))) }
        let x = unit(x);
        Frame { o, x, y: cross(z, x), z }
    }
    /// An axle: its z out along +x.
    pub fn axle(o: P) -> Frame { Frame { o, x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] } }
    pub fn of(&self, p: P) -> P { add(self.o, self.dir(p)) }
    pub fn dir(&self, p: P) -> P { add(add(mul(self.x, p[0]), mul(self.y, p[1])), mul(self.z, p[2])) }
    /// Turned by degrees about its own axis `k`.
    pub fn turn(&self, k: usize, deg: f64) -> Frame {
        let (s, c) = deg.to_radians().sin_cos();
        let (a, b) = match k { 0 => (self.y, self.z), 1 => (self.z, self.x), _ => (self.x, self.y) };
        let (a, b) = (add(mul(a, c), mul(b, s)), sub(mul(b, c), mul(a, s)));
        match k { 0 => Frame { y: a, z: b, ..*self }, 1 => Frame { z: a, x: b, ..*self }, _ => Frame { x: a, y: b, ..*self } }
    }
    pub fn move_(&self, p: P) -> Frame { Frame { o: self.of(p), ..*self } }
}

// ------------------------------------------------------------------ outlines

pub fn area(l: &[Q]) -> f64 { (0..l.len()).map(|i| { let (a, b) = (l[i], l[(i + 1) % l.len()]); a[0] * b[1] - b[0] * a[1] }).sum::<f64>() / 2. }

/// An outline whose corners are rounded, each by its own radius, `n` steps a corner.
pub fn round(p: &[(f64, f64, f64)], n: usize) -> Vec<Q> {
    let m = p.len();
    let mut out = Vec::new();
    for i in 0..m {
        let (a, b, c) = (p[(i + m - 1) % m], p[i], p[(i + 1) % m]);
        let (u, v) = ([a.0 - b.0, a.1 - b.1], [c.0 - b.0, c.1 - b.1]);
        let (lu, lv) = (u[0].hypot(u[1]), v[0].hypot(v[1]));
        if b.2 <= 0. || lu < 1e-9 || lv < 1e-9 { out.push([b.0, b.1]); continue }
        let (u, v) = ([u[0] / lu, u[1] / lu], [v[0] / lv, v[1] / lv]);
        let half = (u[0] * v[0] + u[1] * v[1]).clamp(-1., 1.).acos() / 2.;
        if half > 1.55 { out.push([b.0, b.1]); continue }
        let back = (b.2 / half.tan()).min(lu * 0.49).min(lv * 0.49);
        let r = back * half.tan();
        let mid = [u[0] + v[0], u[1] + v[1]];
        let l = mid[0].hypot(mid[1]);
        let far = r / half.sin();
        let o = [b.0 + mid[0] / l * far, b.1 + mid[1] / l * far];
        let (s, e) = ([b.0 + u[0] * back - o[0], b.1 + u[1] * back - o[1]], [b.0 + v[0] * back - o[0], b.1 + v[1] * back - o[1]]);
        let a0 = s[1].atan2(s[0]);
        let mut d = e[1].atan2(e[0]) - a0;
        if d > PI { d -= TAU } else if d < -PI { d += TAU }
        for k in 0..=n { let t = a0 + d * k as f64 / n as f64; out.push([o[0] + r * t.cos(), o[1] + r * t.sin()]) }
    }
    out
}

pub fn boxed(x0: f64, y0: f64, x1: f64, y1: f64, r: f64) -> Vec<Q> { round(&[(x0, y0, r), (x1, y0, r), (x1, y1, r), (x0, y1, r)], 3) }
pub fn disc(x: f64, y: f64, r: f64, n: usize) -> Vec<Q> { (0..n).map(|i| { let a = TAU * i as f64 / n as f64; [x + r * a.cos(), y + r * a.sin()] }).collect() }
/// Part of a circle, from one angle to another in degrees.
pub fn arc(x: f64, y: f64, r: f64, a: f64, b: f64, n: usize) -> Vec<Q> { (0..=n).map(|i| { let t = (a + (b - a) * i as f64 / n as f64).to_radians(); [x + r * t.cos(), y + r * t.sin()] }).collect() }

/// Its long sides parted, each corner kept.
pub fn walked(o: &[Q], step: f64) -> Vec<Q> {
    let mut out = Vec::new();
    for i in 0..o.len() {
        let (a, b) = (o[i], o[(i + 1) % o.len()]);
        let l = (b[0] - a[0]).hypot(b[1] - a[1]);
        if l < 1e-7 { continue }
        let n = (l / step).round().max(1.) as usize;
        for k in 0..n { let t = k as f64 / n as f64; out.push([mix(a[0], b[0], t), mix(a[1], b[1], t)]) }
    }
    out
}

pub fn within(p: Q, loops: &[Vec<Q>]) -> bool {
    let mut odd = false;
    for l in loops { for i in 0..l.len() {
        let (a, b) = (l[i], l[(i + 1) % l.len()]);
        if (a[1] > p[1]) != (b[1] > p[1]) && p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0] { odd = !odd }
    } }
    odd
}

/// Outlines cut into triangles, all counter-clockwise, their own points first and others about `step` apart between
/// them: the loops as they came out (a side may have got points more), all points, the triangles.
fn parted(mut loops: Vec<Vec<Q>>, step: f64) -> (Vec<Vec<Q>>, Vec<Q>, Vec<[u32; 3]>) {
    let (lo, hi) = loops[0].iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    let mut inner: Vec<Q> = Vec::new();
    let (nx, ny) = (((hi[0] - lo[0]) / step).round().max(1.) as usize, ((hi[1] - lo[1]) / step).round().max(1.) as usize);
    if step.is_finite() {
        let far = |p: Q| loops.iter().flat_map(|l| (0..l.len()).map(move |i| (l[i], l[(i + 1) % l.len()]))).map(|(a, b)| {
            let d = [b[0] - a[0], b[1] - a[1]];
            let t = (((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-18)).clamp(0., 1.);
            (p[0] - a[0] - d[0] * t).hypot(p[1] - a[1] - d[1] * t)
        }).fold(f64::MAX, f64::min);
        for j in 1..ny { for i in 1..nx {
            let p = [lo[0] + (hi[0] - lo[0]) * i as f64 / nx as f64 + if j % 2 == 1 { step * 0.02 } else { 0. }, lo[1] + (hi[1] - lo[1]) * j as f64 / ny as f64];
            if within(p, &loops) && far(p) > step * 0.45 { inner.push(p) }
        } }
    }
    let mut tris = Vec::new();
    let mut pts = Vec::new();
    for round in 0..14 {
        pts = loops.concat();
        pts.extend(&inner);
        let d = delaunator::triangulate(&pts.iter().map(|p| delaunator::Point { x: p[0], y: p[1] }).collect::<Vec<_>>());
        tris = d.triangles.as_chunks::<3>().0.iter().map(|t| t.map(|v| v as u32)).collect::<Vec<_>>();
        // A side that is no side of a triangle is parted until it is.
        let sides: std::collections::HashSet<(u32, u32)> = tris.iter().flat_map(|t| [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])]).map(|(a, b)| (a.min(b), a.max(b))).collect();
        let mut first = 0u32;
        let mut more = false;
        for l in &mut loops {
            let n = l.len() as u32;
            let mut to = Vec::with_capacity(l.len());
            for i in 0..n {
                let (a, b) = (first + i, first + (i + 1) % n);
                to.push(l[i as usize]);
                if !sides.contains(&(a.min(b), a.max(b))) && round < 13 { let (p, q) = (l[i as usize], l[((i + 1) % n) as usize]); to.push([(p[0] + q[0]) / 2., (p[1] + q[1]) / 2.]); more = true }
            }
            first += n;
            *l = to;
        }
        if !more { break }
    }
    let keep = tris.into_iter().filter_map(|mut t| {
        let c = t.map(|v| pts[v as usize]);
        let two = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[1][1] - c[0][1]) * (c[2][0] - c[0][0]);
        if two.abs() < 1e-11 || !within([(c[0][0] + c[1][0] + c[2][0]) / 3., (c[0][1] + c[1][1] + c[2][1]) / 3.], &loops) { return None }
        if two < 0. { t.swap(1, 2) }
        Some(t)
    }).collect();
    (loops, pts, keep)
}

// ------------------------------------------------------------------ surfaces

/// A smooth surface through (near) a grid of points: `w` along, row after row.
#[derive(Clone)]
pub struct Net { w: usize, h: usize, p: Vec<P>, /** Its first and last column lie in the plane x = 0 and the other half is its mirror image. */ halves: [bool; 2] }

fn spline(t: f64) -> [f64; 4] { let (a, b) = (1. - t, t * t); [a * a * a / 6., (3. * b * t - 6. * b + 4.) / 6., (-3. * b * t + 3. * b + 3. * t + 1.) / 6., b * t / 6.] }

impl Net {
    pub fn new(rows: Vec<Vec<P>>, halves: [bool; 2]) -> Net { let (w, h) = (rows[0].len(), rows.len()); Net { w, h, p: rows.concat(), halves } }

    fn ctl(&self, i: i64, j: i64) -> P {
        let (w, h) = (self.w as i64, self.h as i64);
        if j < 0 { return sub(mul(self.ctl(i, 0), 2.), self.ctl(i, -j)) }
        if j >= h { return sub(mul(self.ctl(i, h - 1), 2.), self.ctl(i, 2 * (h - 1) - j)) }
        let flip = |p: P| [-p[0], p[1], p[2]];
        if i < 0 { return if self.halves[0] { flip(self.ctl(-i, j)) } else { sub(mul(self.ctl(0, j), 2.), self.ctl(-i, j)) } }
        if i >= w { return if self.halves[1] { flip(self.ctl(2 * (w - 1) - i, j)) } else { sub(mul(self.ctl(w - 1, j), 2.), self.ctl(2 * (w - 1) - i, j)) } }
        self.p[(j * w + i) as usize]
    }

    /// `u` from 0 to its columns less one, `v` to its rows less one.
    pub fn at(&self, u: f64, v: f64) -> P {
        let (i, j) = (u.floor().clamp(0., self.w as f64 - 2.), v.floor().clamp(0., self.h as f64 - 2.));
        let (a, b) = (spline(u - i), spline(v - j));
        let mut out = [0.; 3];
        for (y, b) in b.iter().enumerate() { for (x, a) in a.iter().enumerate() { out = mad(out, self.ctl(i as i64 + x as i64 - 1, j as i64 + y as i64 - 1), a * b) } }
        out
    }
}

/// A net unrolled: places on it are metres along it and metres up it, or found by where they are seen from a side.
#[derive(Clone)]
pub struct Wrap { pub net: Net, s: Vec<f64>, b: Vec<f64> }

const FINE: usize = 16;

impl Wrap {
    /// Measured along the row `v` and up the column `u`.
    pub fn new(net: Net, u: f64, v: f64) -> Wrap {
        let walk = |n: usize, at: &dyn Fn(f64) -> P| -> Vec<f64> {
            let mut far = vec![0.];
            for i in 1..=(n - 1) * FINE { let d = len(sub(at(i as f64 / FINE as f64), at((i - 1) as f64 / FINE as f64))); far.push(far[i - 1] + d.max(1e-6)) }
            far
        };
        Wrap { s: walk(net.w, &|x| net.at(x, v)), b: walk(net.h, &|x| net.at(u, x)), net }
    }
    fn inv(l: &[f64], x: f64) -> f64 { let k = l.partition_point(|f| *f <= x).clamp(1, l.len() - 1); (k as f64 - 1. + (x - l[k - 1]) / (l[k] - l[k - 1])) / FINE as f64 }
    fn fwd(l: &[f64], u: f64) -> f64 { let x = (u * FINE as f64).clamp(0., l.len() as f64 - 1.); let k = (x.floor() as usize).min(l.len() - 2); mix(l[k], l[k + 1], x - k as f64) }
    pub fn long(&self) -> f64 { self.s[self.s.len() - 1] }
    pub fn high(&self) -> f64 { self.b[self.b.len() - 1] }
    pub fn at(&self, q: Q) -> P { self.net.at(Wrap::inv(&self.s, q[0]), Wrap::inv(&self.b, q[1])) }
    /// Metres along it to column `u`, up it to row `v`.
    pub fn col(&self, u: f64) -> f64 { Wrap::fwd(&self.s, u) }
    pub fn row(&self, v: f64) -> f64 { Wrap::fwd(&self.b, v) }
    pub fn out(&self, q: Q) -> P { way(&|q| self.at(q), q) }

    /// Where on it one sees a place, looking along the axis that `is` leaves out: `is` = [1, 2] from the side. `on` says
    /// which part of it is meant, by a point of it.
    pub fn seen(&self, is: [usize; 2], to: Q, on: &dyn Fn(P) -> bool) -> Q {
        let off = |p: P| (p[is[0]] - to[0]).powi(2) + (p[is[1]] - to[1]).powi(2);
        let (w, h) = (self.net.w - 1, self.net.h - 1);
        let mut best = (f64::MAX, 0., 0.);
        for i in 0..=w * 4 { for j in 0..=h * 4 {
            let (u, v) = (i as f64 / 4., j as f64 / 4.);
            let p = self.net.at(u, v);
            let d = off(p) + if on(p) { 0. } else { 100. };
            if d < best.0 { best = (d, u, v) }
        } }
        let (mut u, mut v) = (best.1, best.2);
        for _ in 0..24 {
            let p = self.net.at(u, v);
            let e = 1e-4;
            let (a, b) = (self.net.at((u + e).min(w as f64), v), self.net.at(u, (v + e).min(h as f64)));
            let (a0, b0) = (self.net.at((u + e).min(w as f64) - e, v), self.net.at(u, (v + e).min(h as f64) - e));
            let j = [[(a[is[0]] - a0[is[0]]) / e, (b[is[0]] - b0[is[0]]) / e], [(a[is[1]] - a0[is[1]]) / e, (b[is[1]] - b0[is[1]]) / e]];
            let r = [to[0] - p[is[0]], to[1] - p[is[1]]];
            let k = 1e-7;
            let (aa, ab, bb) = (j[0][0] * j[0][0] + j[1][0] * j[1][0] + k, j[0][0] * j[0][1] + j[1][0] * j[1][1], j[0][1] * j[0][1] + j[1][1] * j[1][1] + k);
            let (x, y) = (j[0][0] * r[0] + j[1][0] * r[1], j[0][1] * r[0] + j[1][1] * r[1]);
            let d = aa * bb - ab * ab;
            let (du, dv) = ((x * bb - y * ab) / d, (y * aa - x * ab) / d);
            let most = (du.abs().max(dv.abs()) / 0.5).max(1.);
            u = (u + du / most).clamp(0., w as f64);
            v = (v + dv / most).clamp(0., h as f64);
            if du.abs() + dv.abs() < 1e-9 { break }
        }
        // Asked for a place just past its edge it is the nearest one on it, not one far along.
        let far = |u: f64, v: f64| { let p = self.net.at(u, v); off(p) + if on(p) { 0. } else { 100. } };
        if off(self.net.at(u, v)) > 1e-4 {
            let newton = (u, v);
            (u, v) = (best.1, best.2);
            let (mut d, mut step) = (best.0, 0.25);
            while step > 1e-5 {
                let near = [[1., 0.], [-1., 0.], [0., 1.], [0., -1.], [0.7, 0.7], [-0.7, 0.7], [0.7, -0.7], [-0.7, -0.7]].map(|k: Q| [(u + k[0] * step).clamp(0., w as f64), (v + k[1] * step).clamp(0., h as f64)]);
                let Some(q) = near.into_iter().min_by(|a, b| far(a[0], a[1]).total_cmp(&far(b[0], b[1]))).filter(|q| far(q[0], q[1]) < d) else { step /= 2.; continue };
                (u, v, d) = (q[0], q[1], far(q[0], q[1]));
            }
            if far(newton.0, newton.1) < d { (u, v) = newton }
        }
        [self.col(u), self.row(v)]
    }
    /// An outline drawn from the left side: (y, z), closed.
    pub fn side(&self, l: &[Q], step: f64) -> Vec<Q> { walked(l, step).into_iter().map(|q| self.seen([1, 2], q, &|p| p[0] > 0.02)).collect() }
}

/// The way out of a surface at a place, for one that is counter-clockwise seen from outside.
pub fn way(s: &dyn Fn(Q) -> P, q: Q) -> P {
    let e = 4e-4;
    unit(cross(sub(s([q[0] + e, q[1]]), s([q[0] - e, q[1]])), sub(s([q[0], q[1] + e]), s([q[0], q[1] - e]))))
}

/// How a panel is laid.
#[derive(Clone, Copy)]
pub struct Lay {
    /// Metres between its points; infinite for what is flat.
    pub step: f64,
    /// Half of what is left between it and the next, the radius its rim is rolled by, and how far that goes in.
    pub gap: f64,
    pub r: f64,
    pub deep: f64,
    /// So far out of the surface, less than 0 for in.
    pub out: f64,
    /// It has an inside too, `deep` behind its face.
    pub back: bool,
    /// The surface is drawn the other way round: its outside is where it is clockwise.
    pub flip: bool,
}

impl Default for Lay { fn default() -> Lay { Lay { step: 0.07, gap: 0.0022, r: 0.0025, deep: 0.018, out: 0., back: false, flip: false } } }

// ------------------------------------------------------------------ triangles

/// Where a point of a rim goes and its way out, from where it lies, the surface's way out there and its own.
type Rolled<'a> = &'a dyn Fn(&(P, P, P)) -> (P, P);

/// Triangles of one stuff.
#[derive(Clone, Default)]
pub struct Shell {
    pub p: Vec<P>,
    /// A point's own way out; none is nought, and its faces' angles say.
    pub n: Vec<P>,
    pub t: Vec<[u32; 3]>,
    pub soft: Vec<bool>,
}

impl Shell {
    pub fn pt(&mut self, p: P) -> u32 { self.p.push(p); self.n.push([0.; 3]); self.p.len() as u32 - 1 }
    pub fn own(&mut self, p: P, n: P) -> u32 { self.p.push(p); self.n.push(n); self.p.len() as u32 - 1 }
    fn tri(&mut self, t: [u32; 3], soft: bool) {
        let [a, b, c] = t.map(|v| self.p[v as usize]);
        if len(cross(sub(b, a), sub(c, a))) < 1e-12 { return }
        self.t.push(t);
        self.soft.push(soft);
    }
    fn quad(&mut self, q: [u32; 4], soft: bool) {
        let p = q.map(|v| self.p[v as usize]);
        if len(sub(p[0], p[2])) <= len(sub(p[1], p[3])) { self.tri([q[0], q[1], q[2]], soft); self.tri([q[0], q[2], q[3]], soft) } else { self.tri([q[0], q[1], q[3]], soft); self.tri([q[1], q[2], q[3]], soft) }
    }

    /// One flat sheet along a line, seen from where its first edge lies right of the way it goes: paint that needs sharp edges.
    pub fn ribbon(&mut self, rows: &[[P; 2]]) {
        let v: Vec<[u32; 2]> = rows.iter().map(|r| r.map(|p| self.pt(p))).collect();
        for w in v.windows(2) { self.quad([w[0][0], w[1][0], w[1][1], w[0][1]], false) }
    }

    pub fn add(&mut self, o: &Shell) {
        let first = self.p.len() as u32;
        self.p.extend(&o.p);
        self.n.extend(&o.n);
        self.t.extend(o.t.iter().map(|t| t.map(|v| v + first)));
        self.soft.extend(&o.soft);
    }
    /// The same where a frame puts it, `s` times as large along each of its ways.
    pub fn put(&self, f: &Frame, s: P) -> Shell {
        let mut out = self.clone();
        out.p.iter_mut().for_each(|p| *p = f.of([p[0] * s[0], p[1] * s[1], p[2] * s[2]]));
        out.n.iter_mut().filter(|n| **n != [0.; 3]).for_each(|n| *n = unit(f.dir([n[0] / s[0], n[1] / s[1], n[2] / s[2]])));
        if s[0] * s[1] * s[2] * dot(cross(f.x, f.y), f.z) < 0. { out.t.iter_mut().for_each(|t| t.swap(1, 2)); }
        out
    }
    pub fn other_side(&self) -> Shell { self.put(&Frame::HERE, [-1., 1., 1.]) }
    /// Every point moved by `f`, its way out with it.
    pub fn bent(&mut self, f: &dyn Fn(P) -> P) {
        for (p, n) in self.p.iter_mut().zip(&mut self.n) {
            let q = f(*p);
            if *n != [0.; 3] {
                let fr = Frame::along(*p, *n, [1., 0., 0.]);
                let e = 0.004;
                let (a, b) = (sub(f(mad(*p, fr.x, e)), f(mad(*p, fr.x, -e))), sub(f(mad(*p, fr.y, e)), f(mad(*p, fr.y, -e))));
                let m = cross(a, b);
                if len(m) > 1e-12 { *n = unit(m) }
            }
            *p = q;
        }
    }

    /// A piece of a surface inside an outline and round holes, its rims rolled in.
    pub fn panel(&mut self, s: &dyn Fn(Q) -> P, outer: &[Q], holes: &[Vec<Q>], l: &Lay) {
        let mut loops = vec![walked(outer, l.step)];
        loops.extend(holes.iter().map(|h| walked(h, l.step)));
        if area(&loops[0]) < 0. { loops[0].reverse() }
        loops[1..].iter_mut().for_each(|h| if area(h) > 0. { h.reverse() });
        let up = if l.flip { -1. } else { 1. };
        let at = |q: Q| if l.out == 0. { s(q) } else { mad(s(q), way(s, q), l.out * up) };
        // Each point's way out of the panel, along the surface.
        let rims = |loops: &[Vec<Q>]| -> Vec<Vec<(P, P, P)>> { loops.iter().map(|o| {
            let n = o.len();
            let p: Vec<P> = o.iter().map(|q| at(*q)).collect();
            (0..n).map(|i| {
                let w = way(s, o[i]);
                let side = |a: P, b: P| unit(cross(sub(b, a), w));
                let (a, b) = (side(p[(i + n - 1) % n], p[i]), side(p[i], p[(i + 1) % n]));
                (p[i], w, mul(add(a, b), 1. / (1. + dot(a, b)).max(0.35)))
            }).collect()
        }).collect() };
        let rim = l.gap + l.r;
        if rim > 0. {
            let all = rims(&loops);
            for (o, r) in loops.iter_mut().zip(&all) { for (q, (_, _, out)) in o.iter_mut().zip(r) {
                let e = 1e-3;
                let (a, b) = (mul(sub(s([q[0] + e, q[1]]), s([q[0] - e, q[1]])), 0.5 / e), mul(sub(s([q[0], q[1] + e]), s([q[0], q[1] - e])), 0.5 / e));
                let w = mul(*out, -rim);
                let (aa, ab, bb) = (dot(a, a) + 1e-9, dot(a, b), dot(b, b) + 1e-9);
                let (x, y) = (dot(a, w), dot(b, w));
                let d = aa * bb - ab * ab;
                *q = [q[0] + (x * bb - y * ab) / d, q[1] + (y * aa - x * ab) / d];
            } }
        }
        let (loops, pts, tris) = parted(loops, l.step);
        let first = self.p.len() as u32;
        let ways: Vec<P> = pts.iter().map(|q| mul(way(s, *q), up)).collect();
        let on: Vec<P> = pts.iter().map(|q| at(*q)).collect();
        for (p, n) in on.iter().zip(&ways) { self.own(*p, *n); }
        let turn = |t: [u32; 3]| if l.flip { [t[0], t[2], t[1]] } else { t };
        for t in &tris { self.tri(turn(*t).map(|v| v + first), true) }
        if l.deep <= 0. { return }
        for r in rims(&loops) {
            let n = r.len() as u32;
            // The rim hangs a hair under the sheet on points of its own: were it sewn on, a sparser version would pull the
            // sheet's triangles over the edge, and they would shine as the rim does.
            let mut last: Vec<u32> = r.iter().map(|(p, w, _)| { let w = mul(*w, up); self.own(mad(*p, w, -2e-5), w) }).collect();
            let mut ring = |me: &mut Shell, make: Rolled| {
                let next: Vec<u32> = r.iter().map(|x| { let (p, n) = make(x); me.own(p, n) }).collect();
                for i in 0..n as usize { let j = (i + 1) % n as usize; let q = [last[i], next[i], next[j], last[j]]; me.quad(if l.flip { [q[0], q[3], q[2], q[1]] } else { q }, true) }
                last = next;
            };
            if l.r > 0. { for a in [FRAC_PI_2 * 0.5, FRAC_PI_2] {
                let (sn, c) = a.sin_cos();
                ring(self, &|(p, w, o)| { let w = mul(*w, up); (mad(mad(*p, *o, l.r * sn), w, -l.r * (1. - c)), unit(add(mul(w, c), mul(unit(*o), sn)))) });
            } }
            ring(self, &|(p, w, o)| { let w = mul(*w, up); (mad(mad(*p, *o, l.r), w, -l.r - l.deep), unit(*o)) });
        }
        if l.back {
            let first = self.p.len() as u32;
            for (p, n) in on.iter().zip(&ways) { self.own(mad(*p, *n, -l.deep), mul(*n, -1.)); }
            for t in &tris { let t = turn(*t); self.tri([t[0], t[2], t[1]].map(|v| v + first), true) }
        }
    }

    /// A surface over a grid from (0, 0) to (1, 1), outward where that is counter-clockwise.
    pub fn grid(&mut self, s: &dyn Fn(f64, f64) -> P, nu: usize, nv: usize, soft: bool) {
        let first = self.p.len() as u32;
        for j in 0..=nv { for i in 0..=nu {
            let q = [i as f64 / nu as f64, j as f64 / nv as f64];
            let p = s(q[0], q[1]);
            if soft {
                let e = 1e-3;
                let c = |x: f64| x.clamp(0., 1.);
                let n = cross(sub(s(c(q[0] + e), q[1]), s(c(q[0] - e), q[1])), sub(s(q[0], c(q[1] + e)), s(q[0], c(q[1] - e))));
                self.own(p, if len(n) > 1e-14 { unit(n) } else { [0.; 3] });
            } else { self.pt(p); }
        } }
        let w = nu as u32 + 1;
        for j in 0..nv as u32 { for i in 0..nu as u32 { let a = first + j * w + i; self.quad([a, a + 1, a + 1 + w, a + w], soft) } }
    }

    /// Ring after ring of as many points each, counter-clockwise seen from where they go; closed at its ends if said.
    pub fn loft(&mut self, rings: &[Vec<P>], shut: bool, caps: [bool; 2]) {
        let n = rings[0].len();
        let first = self.p.len() as u32;
        rings.iter().flatten().for_each(|p| { self.pt(*p); });
        for j in 0..rings.len() as u32 - 1 { for i in 0..if shut { n as u32 } else { n as u32 - 1 } {
            let k = (i + 1) % n as u32;
            let a = first + j * n as u32;
            self.quad([a + i, a + k, a + k + n as u32, a + i + n as u32], false);
        } }
        for (at, end) in [(0, false), (rings.len() - 1, true)] { if caps[end as usize] {
            let a = first + (at * n) as u32;
            if let Some(ears) = hollow(&rings[at]) { for [i, j, k] in ears { self.tri(if end { [a + i, a + j, a + k] } else { [a + i, a + k, a + j] }, false) } continue }
            // Fanned by halves, which leaves no slivers of a round one.
            let mut span = vec![(0u32, n as u32 - 1)];
            while let Some((i, j)) = span.pop() { if j - i > 1 { let m = (i + j) / 2; self.tri(if end { [a + i, a + m, a + j] } else { [a + i, a + j, a + m] }, false); span.extend([(i, m), (m, j)]) } }
        } }
    }

    /// Turned on a lathe about a frame's z: (out, up) from the lower end to the upper, outward that way.
    pub fn turned(&mut self, f: &Frame, prof: &[Q], n: usize) { self.part_turned(f, prof, n, 0., 360.) }
    pub fn part_turned(&mut self, f: &Frame, prof: &[Q], n: usize, a: f64, b: f64) {
        let whole = (b - a).abs() >= 360. - 1e-9;
        let m = if whole { n } else { n + 1 };
        let ring = |[r, z]: Q| -> Vec<P> { (0..m).map(|i| { let (s, c) = (a + (b - a) * i as f64 / n as f64).to_radians().sin_cos(); f.of([r * c, r * s, z]) }).collect() };
        let ends = [prof[0][0] > 1e-6 && whole, prof[prof.len() - 1][0] > 1e-6 && whole];
        self.loft(&prof.iter().map(|q| ring(*q)).collect::<Vec<_>>(), whole, ends);
    }
    /// The same with nothing at its ends: a tyre, a rim, a ring.
    pub fn hoop(&mut self, f: &Frame, prof: &[Q], n: usize) {
        let ring = |[r, z]: Q| -> Vec<P> { (0..n).map(|i| { let (s, c) = (TAU * i as f64 / n as f64).sin_cos(); f.of([r * c, r * s, z]) }).collect() };
        self.loft(&prof.iter().map(|q| ring(*q)).collect::<Vec<_>>(), true, [false; 2]);
    }
    pub fn rod(&mut self, a: P, b: P, r: f64, n: usize) {
        let l = len(sub(b, a));
        let c = (r * 0.22).min(l * 0.2);
        self.turned(&Frame::along(a, sub(b, a), [1., 0., 0.]), &[[r - c, 0.], [r, c], [r, l - c], [r - c, l]], n);
    }
    /// A round bar along a line; its ends shut.
    pub fn tube(&mut self, line: &[P], r: &dyn Fn(f64) -> f64, n: usize) {
        let m = line.len();
        let way = |i: usize| unit(sub(line[(i + 1).min(m - 1)], line[i.saturating_sub(1)]));
        // Its sides go along with it from ring to ring, so that no bend twists it.
        let mut f = Frame::along(line[0], way(0), [0.62, 0.23, 0.75]);
        let rings: Vec<Vec<P>> = (0..m).map(|i| {
            f = Frame::along(line[i], way(i), f.x);
            disc(0., 0., r(i as f64 / (m - 1).max(1) as f64), n).iter().map(|q| f.of([q[0], q[1], 0.])).collect()
        }).collect();
        self.loft(&rings, true, [true; 2]);
    }
    /// An outline drawn (side, up) taken along a line, its up as near `up` as can be; `round`: it ends where it began.
    pub fn swept(&mut self, line: &[P], o: &dyn Fn(f64) -> Vec<Q>, up: P, round: bool) {
        let m = line.len();
        let mut rings = Vec::with_capacity(m + 1);
        for i in 0..m {
            let (a, b) = if round { (line[(i + m - 1) % m], line[(i + 1) % m]) } else { (line[i.saturating_sub(1)], line[(i + 1).min(m - 1)]) };
            let w = unit(sub(b, a));
            let mut y = sub(up, mul(w, dot(up, w)));
            if len(y) < 0.05 { let o = if w[0].abs() < 0.8 { [1., 0., 0.] } else { [0., 1., 0.] }; y = sub(o, mul(w, dot(o, w))) }
            let y = unit(y);
            let x = cross(y, w);
            // Thicker in a bend, as a mitre is.
            let k = { let (p, q) = (unit(sub(line[i], a)), unit(sub(b, line[i]))); if len(sub(line[i], a)) < 1e-9 || len(sub(b, line[i])) < 1e-9 { 1. } else { (1. / ((1. + dot(p, q)) / 2.).max(0.3).sqrt()).min(1.5) } };
            rings.push(o(i as f64 / (m - 1).max(1) as f64).iter().map(|q| add(line[i], add(mul(x, q[0] * k), mul(y, q[1])))).collect::<Vec<P>>());
        }
        if round { rings.push(rings[0].clone()) }
        self.loft(&rings, true, [!round; 2]);
    }

    /// A block between two corners of a frame, its edges cut by `c`.
    pub fn block(&mut self, f: &Frame, lo: P, hi: P, c: f64) {
        let c = c.min((hi[0] - lo[0]).min(hi[1] - lo[1]).min(hi[2] - lo[2]) * 0.45).max(0.);
        self.slab(f, &[[lo[0], lo[1]], [hi[0], lo[1]], [hi[0], hi[1]], [lo[0], hi[1]]], lo[2], hi[2], c);
    }
    /// A plate of any outline that bulges nowhere inward, from `z0` to `z1` of a frame, its edges cut by `c`.
    pub fn slab(&mut self, f: &Frame, o: &[Q], z0: f64, z1: f64, c: f64) {
        let mut o = o.to_vec();
        if area(&o) < 0. { o.reverse() }
        let n = o.len();
        let side = |a: Q, b: Q| { let l = (b[0] - a[0]).hypot(b[1] - a[1]).max(1e-12); [(b[1] - a[1]) / l, -(b[0] - a[0]) / l] };
        // Each corner cut too, by the same.
        let mut wide: Vec<Q> = Vec::new();
        let mut thin: Vec<Q> = Vec::new();
        for i in 0..n {
            let (a, b, d) = (o[(i + n - 1) % n], o[i], o[(i + 1) % n]);
            let (p, q) = (side(a, b), side(b, d));
            let k = 1. / (1. + p[0] * q[0] + p[1] * q[1]).max(0.3);
            let inn = [b[0] - (p[0] + q[0]) * k * c, b[1] - (p[1] + q[1]) * k * c];
            let sharp = p[0] * q[0] + p[1] * q[1] < 0.75 && c > 0.;
            if sharp { wide.extend([[inn[0] + p[0] * c, inn[1] + p[1] * c], [inn[0] + q[0] * c, inn[1] + q[1] * c]]); thin.extend([inn, inn]) } else { wide.push(b); thin.push(inn) }
        }
        let ring = |l: &[Q], z: f64| l.iter().map(|q| f.of([q[0], q[1], z])).collect::<Vec<P>>();
        let rings = if c > 0. { vec![ring(&thin, z0), ring(&wide, z0 + c), ring(&wide, z1 - c), ring(&thin, z1)] } else { vec![ring(&o, z0), ring(&o, z1)] };
        let n = rings[0].len();
        let first = self.p.len() as u32;
        self.loft(&rings, true, [false; 2]);
        let l = if c > 0. { &thin } else { &o };
        let tris = relay_mesh::tri::polygon(l, &[]);
        let mut top = first + ((rings.len() - 1) * n) as u32;
        let mut foot = first;
        // Large ones lie loose on their edges, as a panel does on its rim.
        if c > 0. && area(l).abs() > 0.02 {
            foot = self.p.len() as u32;
            for (z, up) in [(z0 + 2e-5, -1.), (z1 - 2e-5, 1.)] { for q in l { self.own(f.of([q[0], q[1], z]), mul(f.z, up)); } }
            top = foot + n as u32;
        }
        for t in tris {
            let [a, b, d] = t.map(|v| l[v as usize]);
            let two = (b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0]);
            if two.abs() < 1e-14 { continue }
            let t = if two < 0. { [t[0], t[2], t[1]] } else { t };
            self.tri(t.map(|v| v + top), false);
            self.tri([t[0], t[2], t[1]].map(|v| v + foot), false);
        }
    }
    /// A plate with holes through it, in a frame's plane, its rims rolled.
    pub fn plate(&mut self, f: &Frame, outer: &[Q], holes: &[Vec<Q>], t: f64, r: f64) {
        let s = |q: Q| f.of([q[0], q[1], 0.]);
        self.panel(&s, outer, holes, &Lay { step: f64::INFINITY, gap: 0., r, deep: t - r, out: 0., back: true, flip: false });
    }
    /// The head of what holds a sheet: `n` 6 for a bolt, more for a rivet.
    pub fn stud(&mut self, at: P, out: P, r: f64, n: usize) {
        let f = Frame::along(at, out, [0.3, 0.5, 0.8]);
        if n <= 6 { self.turned(&f, &[[r * 1.25, -r * 0.2], [r * 1.25, r * 0.12], [r, r * 0.14], [r, r * 0.62], [r * 0.84, r * 0.75]], 6) } else { self.turned(&f, &[[r, -r * 0.2], [r * 0.92, r * 0.25], [r * 0.6, r * 0.5], [0., r * 0.6]], n) }
    }

    /// What `mesh` made, or what was left of it.
    pub fn of(m: &Mesh) -> Shell {
        let far = |p: &V3| -> P { p.map(f64::from) };
        let t: Vec<[u32; 3]> = m.tris().collect();
        let soft = m.f32s("soft").map_or_else(|| vec![false; t.len()], |s| s.iter().map(|x| *x > 0.5).collect());
        Shell { p: m.positions.iter().map(far).collect(), n: m.v3s("normal").map_or_else(|| vec![[0.; 3]; m.positions.len()], |n| n.iter().map(far).collect()), t, soft }
    }

    pub fn mesh(&self) -> Mesh {
        let small = |p: &P| -> V3 { p.map(|x| x as f32) };
        let mut m = Mesh::from_triangles(self.p.iter().map(small).collect(), &self.t);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; self.t.len() * 3])));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; self.t.len()])));
        if self.soft.contains(&true) {
            m.set_layer("soft", Domain::Face, Data::F32(Arc::new(self.soft.iter().map(|s| *s as u8 as f32).collect())));
            m.set_layer("normal", Domain::Point, Data::V3(Arc::new(self.n.iter().map(small).collect())));
        }
        m
    }
}

/// The triangles of an outline that bulges inward somewhere, cut ear by ear; none of one that does not.
fn hollow(o: &[P]) -> Option<Vec<[u32; 3]>> {
    let n = o.len();
    let way = (0..n).fold([0.; 3], |s, i| add(s, cross(sub(o[i], o[0]), sub(o[(i + 1) % n], o[0]))));
    let size = len(way);
    if !(4..=64).contains(&n) || size < 1e-12 { return None }
    let way = unit(way);
    let bend = |a: usize, b: usize, c: usize| dot(cross(sub(o[b], o[a]), sub(o[c], o[b])), way);
    if (0..n).all(|i| bend(i, (i + 1) % n, (i + 2) % n) > -1e-3 * size) { return None }
    let mut left: Vec<usize> = (0..n).collect();
    let mut out = Vec::new();
    while left.len() > 3 {
        let m = left.len();
        let ear = (0..m).find(|i| {
            let (a, b, c) = (left[(i + m - 1) % m], left[*i], left[(i + 1) % m]);
            bend(a, b, c) > 1e-9 * size && left.iter().all(|p| *p == a || *p == b || *p == c || [(a, b), (b, c), (c, a)].iter().any(|(x, y)| bend(*x, *y, *p) <= 0.))
        })?;
        out.push([left[(ear + m - 1) % m] as u32, left[ear] as u32, left[(ear + 1) % m] as u32]);
        left.remove(ear);
    }
    out.push([left[0] as u32, left[1] as u32, left[2] as u32]);
    Some(out)
}

/// A line through places with no corners, `per` points between two.
pub fn curve(p: &[P], per: usize) -> Vec<P> {
    let n = p.len();
    let mut out = Vec::new();
    for i in 0..n - 1 {
        let (a, b, c, d) = (p[i.saturating_sub(1)], p[i], p[i + 1], p[(i + 2).min(n - 1)]);
        for k in 0..per { let t = k as f64 / per as f64; out.push(std::array::from_fn(|x| b[x] + 0.5 * t * (c[x] - a[x] + t * (2. * a[x] - 5. * b[x] + 4. * c[x] - d[x] + t * (3. * (b[x] - c[x]) + d[x] - a[x]))))) }
    }
    out.push(p[n - 1]);
    out
}

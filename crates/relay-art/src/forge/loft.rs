//! Skins drawn over rings of points, with every corner laid out flat as it is made: what blades, hilts, straps
//! and buckles are put together of.

use crate::ornament::STRIP;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// How much each point is held, dragged or rubbed.
pub const USED: &str = "mark:use";

/// What of a thing is its handle: 1 where the first hand goes, a half on the rest of it.
pub const HELD: &str = "mark:held";

/// How much of a handle one hand takes, metres.
const FIST: f32 = 0.09;

/// Triangles of one stuff.
#[derive(Default, Clone)]
pub struct Skin {
    pub pts: Vec<V3>,
    tris: Vec<[u32; 3]>,
    say: Vec<V3>,
    soft: Vec<f32>,
    wear: Vec<f32>,
    /// The number of the last strip laid out, and of the last panel an ornament may fit.
    strip: f32,
    panel: f32,
    /// How worn what is made next is, 0 to 1.
    pub rub: f32,
    /// Its bands are woven: a round selvedge along each side, a little prouder than what is between.
    pub woven: bool,
    /// From which point on it is held, dragged or rubbed, and how much.
    used: Vec<(u32, f32)>,
    /// From which point to which it is a break: what was inside is seen.
    torn: Vec<[u32; 2]>,
    /// The middle line of its handle, from where the first hand goes.
    held: Option<[V3; 2]>,
}

/// How a skin turns from face to face.
#[derive(Clone, Copy, PartialEq)]
pub enum Edge {
    /// By its angle, as everything is.
    Plain,
    /// Every turn of it is an edge: ground steel.
    Hard,
    /// None is.
    Smooth,
}

impl Skin {
    fn tri(&mut self, t: [u32; 3], say: [V3; 3], edge: Edge) {
        let p = t.map(|v| self.pts[v as usize]);
        if p[0] == p[1] || p[1] == p[2] || p[0] == p[2] { return }
        self.tris.push(t);
        self.say.extend(say);
        self.soft.push(match edge { Edge::Plain => 0., Edge::Hard => -1., Edge::Smooth => 1. });
        self.wear.push(self.rub);
    }

    pub fn next(&mut self, fits: bool) -> f32 { if fits { self.panel += 1.; -self.panel } else { self.strip += 1.; self.strip } }

    /// A skin from ring to ring, each with as many points as the first, outward when they turn to the left seen from
    /// where they go. `shut`: the last point of each is joined to its first. `fits`: a panel an ornament may fit.
    pub fn rings(&mut self, rings: &[Vec<V3>], shut: bool, fits: bool, edge: Edge) {
        let n = rings.first().map_or(0, Vec::len);
        if n < 2 || rings.len() < 2 { return }
        let first = self.pts.len();
        rings.iter().for_each(|r| self.pts.extend(r));
        let m = if shut { n } else { n - 1 };
        // Laid out about the middle of its columns, by how wide each ring is.
        let mut number = self.next(fits);
        let along: Vec<f32> = std::iter::once(0.).chain(rings.windows(2).scan(0f32, |a, w| { *a += (0..n).map(|i| len(sub(w[1][i], w[0][i]))).sum::<f32>() / n as f32; Some(*a) })).collect();
        let round = |r: &[V3]| -> Vec<f32> { let mut x = vec![0f32]; for i in 0..m { x.push(x[i] + len(sub(r[(i + 1) % n], r[i]))) } let half = x[m] / 2.; x.iter().map(|v| v - half).collect() };
        let mut was = round(&rings[0]);
        let mut start = 0.;
        for j in 1..rings.len() {
            let now = round(&rings[j]);
            for i in 0..m {
                let k = (i + 1) % n;
                let [a, b, c, d] = [first + (j - 1) * n + i, first + (j - 1) * n + k, first + j * n + i, first + j * n + k].map(|v| v as u32);
                let q = |x: f32, y: f32| [x, y - start, number];
                let (ua, ub, uc, ud) = (q(was[i], along[j - 1]), q(was[i + 1], along[j - 1]), q(now[i], along[j]), q(now[i + 1], along[j]));
                let p = [a, b, c, d].map(|v| self.pts[v as usize]);
                if len(sub(p[0], p[3])) <= len(sub(p[1], p[2])) * 1.002 { self.tri([a, b, d], [ua, ub, ud], edge); self.tri([a, d, c], [ua, ud, uc], edge) } else { self.tri([a, b, c], [ua, ub, uc], edge); self.tri([b, d, c], [ub, ud, uc], edge) }
            }
            was = now;
            // A long and narrow one that is only laid out goes on beside itself. A broad one stays whole: a board cut half way
            // along showed it, for its fine grain fades out at a cut.
            if !fits && along[j] - start > (4. * (was[m] - was[0])).max(0.5) && j + 1 < rings.len() { number = self.next(false); start = along[j] }
        }
    }

    /// Closes a ring that bulges nowhere inward, facing `out`.
    pub fn cap(&mut self, ring: &[V3], out: V3, edge: Edge) {
        let n = ring.len();
        if n < 3 { return }
        let (first, number) = (self.pts.len() as u32, self.next(false));
        self.pts.extend(ring);
        let x = unit(sub(ring[n / 2], ring[0]));
        let y = cross(out, x);
        let q = |i: usize| [dot(sub(ring[i], ring[0]), x), dot(sub(ring[i], ring[0]), y), number];
        let turn = (1..n - 1).map(|i| dot(cross(sub(ring[i], ring[0]), sub(ring[i + 1], ring[0])), out)).sum::<f32>() < 0.;
        for i in 1..n - 1 {
            let t = if turn { [0, i + 1, i] } else { [0, i, i + 1] };
            self.tri(t.map(|i| first + i as u32), t.map(q), edge);
        }
    }

    /// A flat face of any outline, cut into triangles by whoever knows it: `on` is where each point lies on it.
    pub fn flat(&mut self, pts: &[V3], on: &[[f32; 2]], tris: &[[u32; 3]], up: V3, fits: bool) {
        let (first, number) = (self.pts.len() as u32, self.next(fits));
        self.pts.extend(pts);
        for t in tris {
            let [a, b, c] = t.map(|v| pts[v as usize]);
            let area = dot(cross(sub(b, a), sub(c, a)), up);
            // A sliver of a letter is no face.
            if area.abs() < 3e-10 { continue }
            let t = if area < 0. { [t[0], t[2], t[1]] } else { *t };
            self.tri(t.map(|v| first + v), t.map(|v| [on[v as usize][0], on[v as usize][1], number]), Edge::Plain);
        }
    }

    /// Triangles somebody else worked out, laid out as `on` says; each is one already, however small.
    pub fn laid(&mut self, pts: &[V3], on: &[[f32; 2]], tris: &[[u32; 3]], edge: Edge) {
        let (first, number) = (self.pts.len() as u32, self.next(false));
        self.pts.extend(pts);
        for t in tris { self.tri(t.map(|v| first + v), t.map(|v| [on[v as usize][0], on[v as usize][1], number]), edge) }
    }

    /// Turned on a lathe about `up` from `at`: outline points (out, up) from the one end to the other, pressed flat by `flat` along `side`'s cross.
    #[allow(clippy::too_many_arguments)]
    pub fn turned(&mut self, at: V3, up: V3, side: V3, prof: &[[f32; 2]], n: usize, flat: f32, edge: Edge) {
        let side = unit(sub(side, mul(up, dot(side, up))));
        let fore = mul(cross(up, side), flat);
        let ring = |[r, z]: [f32; 2]| -> Vec<V3> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * std::f32::consts::TAU).sin_cos(); add(at, add(mul(up, z), add(mul(side, c * r), mul(fore, s * r)))) }).collect() };
        let rings: Vec<Vec<V3>> = prof.iter().map(|p| ring(*p)).collect();
        // Outward whichever way it was drawn.
        let grows = prof[prof.len() - 1][1] >= prof[0][1];
        let rings: Vec<Vec<V3>> = if grows { rings } else { rings.into_iter().rev().collect() };
        self.rings(&rings, true, false, edge);
        let ends = [rings.first().filter(|_| prof[if grows { 0 } else { prof.len() - 1 }][0] > 1e-6), rings.last().filter(|_| prof[if grows { prof.len() - 1 } else { 0 }][0] > 1e-6)];
        if let Some(r) = ends[0] { self.cap(r, mul(up, -1.), edge) }
        if let Some(r) = ends[1] { self.cap(r, up, edge) }
    }

    /// A round bar along a line, its radius by how far along it is; its ends rounded.
    pub fn bar(&mut self, line: &[V3], r: impl Fn(f32) -> f32, n: usize) {
        let m = line.len();
        if m < 2 { return }
        let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
        let whole = far[m - 1].max(1e-9);
        let mut side = { let w = unit(sub(line[1], line[0])); let s = if w[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }; unit(cross(w, s)) };
        let mut rings = Vec::new();
        for i in 0..m {
            let w = unit(sub(line[(i + 1).min(m - 1)], line[i.saturating_sub(1)]));
            side = unit(sub(side, mul(w, dot(side, w))));
            let fore = cross(w, side);
            let ring = |c: V3, r: f32| -> Vec<V3> { (0..n).map(|k| { let (s, o) = (k as f32 / n as f32 * std::f32::consts::TAU).sin_cos(); add(c, add(mul(side, o * r), mul(fore, s * r))) }).collect() };
            let r = r(far[i] / whole);
            if i == 0 { for a in [0.35f32, 0.75] { rings.push(ring(sub(line[0], mul(w, r * a.cos() * 0.8)), r * a.sin())) } }
            rings.push(ring(line[i], r));
            if i + 1 == m { for a in [0.75f32, 0.35] { rings.push(ring(add(line[i], mul(w, r * a.cos() * 0.8)), r * a.sin())) } }
        }
        self.rings(&rings, true, false, Edge::Smooth);
        let w = |a: usize, b: usize| unit(sub(line[a], line[b]));
        self.cap(&rings[0], w(0, 1), Edge::Smooth);
        self.cap(&rings[rings.len() - 1], w(m - 1, m - 2), Edge::Smooth);
    }

    /// A bar that comes back to where it began: a ring, a staple's eye, a buckle's frame. `shape`: its outline (out from the line's middle, up).
    pub fn hoop(&mut self, line: &[V3], up: V3, shape: &[[f32; 2]], edge: Edge) {
        let m = line.len();
        let mid = mul(line.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / m as f32);
        // Outward by which way the whole of it goes round, so that a line that bends in keeps its side.
        let turn = (0..m).fold([0f32; 3], |s, i| add(s, cross(sub(line[i], mid), sub(line[(i + 1) % m], mid))));
        let side = if dot(turn, up) < 0. { -1. } else { 1. };
        let mut rings: Vec<Vec<V3>> = (0..m).map(|i| {
            let w = unit(sub(line[(i + 1) % m], line[(i + m - 1) % m]));
            let out = mul(unit(cross(w, up)), side);
            shape.iter().map(|[o, u]| add(line[i], add(mul(out, *o), mul(up, *u)))).collect()
        }).collect();
        rings.push(rings[0].clone());
        // Outward: by the first of its faces.
        let (a, b, c) = (rings[0][0], rings[0][1], rings[1][0]);
        let n = cross(sub(b, a), sub(c, a));
        let to = sub(mul(add(a, b), 0.5), line[0]);
        if dot(n, to) < 0. { rings.reverse() }
        self.rings(&rings, true, false, edge);
    }

    /// A band laid along a line: `up` is the way its outer side looks there, `wide` and `thick` metres, its edges rounded.
    pub fn band(&mut self, line: &[V3], up: &[V3], wide: impl Fn(f32) -> f32, thick: f32, ends: bool) {
        let m = line.len();
        if m < 2 { return }
        let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
        let whole = far[m - 1].max(1e-9);
        let e = thick * 0.32;
        let rings: Vec<Vec<V3>> = (0..m).map(|i| {
            let w = unit(sub(line[(i + 1).min(m - 1)], line[i.saturating_sub(1)]));
            let u = unit(sub(up[i], mul(w, dot(up[i], w))));
            let s = cross(u, w);
            let h = wide(far[i] / whole) / 2.;
            // Thickest a little in from its edge, as leather is.
            if self.woven {
                let (t, r) = (thick / 2., (thick * 0.55).min(h * 0.2));
                let one: Vec<[f32; 2]> = vec![[-h, -t * 0.4], [-h + r * 0.35, -t * 0.95], [-h + r * 1.3, -t], [-h + r * 1.9, -t * 0.62], [h - r * 1.9, -t * 0.62], [h - r * 1.3, -t], [h - r * 0.35, -t * 0.95], [h, -t * 0.4]];
                return one.iter().map(|p| [p[0], p[1]]).chain(one.iter().rev().map(|p| [p[0], -p[1]])).map(|[x, y]| add(line[i], add(mul(s, x), mul(u, y)))).collect();
            }
            [[-h, -thick / 2. + e], [-h + e, -thick / 2.], [h - e, -thick / 2.], [h, -thick / 2. + e], [h, thick / 2. - e], [h - e, thick / 2.], [h * 0.5, thick / 2.], [0., thick / 2.], [-h * 0.5, thick / 2.], [-h + e, thick / 2.], [-h, thick / 2. - e]]
                .iter().map(|[x, y]| add(line[i], add(mul(s, *x), mul(u, *y)))).collect()
        }).collect();
        self.rings(&rings, true, false, Edge::Plain);
        if !ends { return }
        self.cap(&rings[0], unit(sub(line[0], line[1])), Edge::Plain);
        self.cap(&rings[m - 1], unit(sub(line[m - 1], line[m - 2])), Edge::Plain);
    }

    /// What is made from here on is gripped, dragged or rubbed so much, 0 to 1: it goes bright there, or dark, as its stuff does.
    pub fn touched(&mut self, how: f32) { self.used.push((self.pts.len() as u32, how)) }

    /// From this point on it is where it broke, until `whole()`.
    pub fn broken(&mut self, from: usize) { self.torn.push([from as u32, u32::MAX]) }

    pub fn whole(&mut self) { let n = self.pts.len() as u32; if let Some(l) = self.torn.last_mut() { l[1] = l[1].min(n) } }

    /// What of it lies between these two is a handle, taken by the first of them.
    pub fn hold(&mut self, from: V3, to: V3) { self.held = Some([from, to]) }

    /// All of another's, its points put where `to` says; the ways out of its faces stay if `to` turns nothing over.
    pub fn add(&mut self, o: &Skin, to: impl Fn(V3) -> V3) {
        let first = self.pts.len() as u32;
        self.torn.extend(o.torn.iter().map(|[a, b]| [a + first, b.saturating_add(first).min(first + o.pts.len() as u32)]));
        if let Some(h) = o.held { self.held = Some(h.map(&to)) }
        if !o.used.is_empty() {
            let now = self.used.last().map_or(0., |u| u.1);
            self.used.push((first, 0.));
            self.used.extend(o.used.iter().map(|(i, u)| (i + first, *u)));
            self.used.push((first + o.pts.len() as u32, now));
        }
        self.pts.extend(o.pts.iter().map(|p| to(*p)));
        self.tris.extend(o.tris.iter().map(|t| t.map(|v| v + first)));
        self.say.extend(o.say.iter().map(|s| [s[0], s[1], if s[2] > 0. { s[2] + self.strip } else { s[2] - self.panel }]));
        self.soft.extend(&o.soft);
        self.wear.extend(&o.wear);
        self.strip += o.strip;
        self.panel += o.panel;
    }

    /// Its mirror image, each point put by `to`, its faces turned to look out again.
    pub fn flipped(&self, to: impl Fn(V3) -> V3) -> Skin {
        let mut s = self.clone();
        s.pts.iter_mut().for_each(|p| *p = to(*p));
        s.tris.iter_mut().for_each(|t| t.swap(1, 2));
        s.say.as_chunks_mut::<3>().0.iter_mut().for_each(|c| c.swap(1, 2));
        s
    }

    pub fn is_empty(&self) -> bool { self.tris.is_empty() }

    pub fn mesh(self) -> Mesh {
        let n = self.pts.len();
        let mut m = Mesh::from_triangles(self.pts, &self.tris);
        if self.used.iter().any(|u| u.1 > 0.) {
            let mut on = vec![0f32; n];
            for (k, (from, how)) in self.used.iter().enumerate() { let to = self.used.get(k + 1).map_or(n, |u| u.0 as usize); on[*from as usize..to.max(*from as usize)].fill(*how) }
            m.set_layer(USED, Domain::Point, Data::F32(Arc::new(on)));
        }
        if !self.torn.is_empty() {
            let mut on = vec![0f32; n];
            self.torn.iter().for_each(|[a, b]| on[*a as usize..(*b as usize).min(n)].fill(1.));
            m.set_layer("mark:broken", Domain::Point, Data::F32(Arc::new(on)));
        }
        if let Some([a, b]) = self.held {
            let (way, long) = (unit(sub(b, a)), len(sub(b, a)));
            let on = m.positions.iter().map(|p| dot(sub(*p, a), way)).map(|x| if !(-1e-4..=long + 1e-4).contains(&x) { 0. } else if x <= FIST { 1. } else { 0.5 }).collect();
            m.set_layer(HELD, Domain::Point, Data::F32(Arc::new(on)));
        }
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(self.say.iter().map(|s| [s[0], s[1]]).collect())));
        m.set_layer(STRIP, Domain::Corner, Data::V3(Arc::new(self.say)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(self.wear)));
        if self.soft.iter().any(|s| *s != 0.) { m.set_layer("soft", Domain::Face, Data::F32(Arc::new(self.soft))) }
        m.weld(2e-7)
    }
}

/// A line through some places with no corners, `per` points between two.
pub fn curve(p: &[V3], per: usize) -> Vec<V3> {
    let n = p.len();
    let mut out = Vec::new();
    for i in 0..n - 1 {
        let (a, b, c, d) = (p[i.saturating_sub(1)], p[i], p[i + 1], p[(i + 2).min(n - 1)]);
        for k in 0..per {
            let t = k as f32 / per as f32;
            out.push(std::array::from_fn(|x| b[x] + 0.5 * t * (c[x] - a[x] + t * (2. * a[x] - 5. * b[x] + 4. * c[x] - d[x] + t * (3. * (b[x] - c[x]) + d[x] - a[x])))));
        }
    }
    out.push(p[n - 1]);
    out
}

/// A curve through every point whose bend never jumps, `per` steps from one to the next: polished metal shows it where it does.
/// For what bends one way; [`curve`] keeps closer to points that turn back on themselves.
pub fn fair(p: &[V3], per: usize) -> Vec<V3> {
    let n = p.len();
    if n < 3 { return p.to_vec() }
    let h: Vec<f32> = p.windows(2).map(|w| len(sub(w[1], w[0])).max(1e-7).powf(0.75)).collect();
    // How it bends at each point, none at its ends.
    let mut bend = vec![[0f32; 3]; n];
    let mut c = vec![0f32; n];
    for i in 1..n - 1 {
        let m = 2. * (h[i - 1] + h[i]) - h[i - 1] * c[i - 1];
        c[i] = h[i] / m;
        bend[i] = std::array::from_fn(|k| (6. * ((p[i + 1][k] - p[i][k]) / h[i] - (p[i][k] - p[i - 1][k]) / h[i - 1]) - h[i - 1] * bend[i - 1][k]) / m);
    }
    for i in (1..n - 1).rev() { bend[i] = std::array::from_fn(|k| bend[i][k] - c[i] * bend[i + 1][k]) }
    let mut out = Vec::with_capacity((n - 1) * per + 1);
    for i in 0..n - 1 {
        for j in 0..per {
            let (b, a) = (j as f32 / per as f32, 1. - j as f32 / per as f32);
            out.push(std::array::from_fn(|k| a * p[i][k] + b * p[i + 1][k] + ((a * a * a - a) * bend[i][k] + (b * b * b - b) * bend[i + 1][k]) * h[i] * h[i] / 6.));
        }
    }
    out.push(p[n - 1]);
    out
}

/// Evenly spaced along a line, `n` of them.
pub fn even(p: &[V3], n: usize) -> Vec<V3> {
    let far: Vec<f32> = std::iter::once(0.).chain(p.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
    let whole = far[far.len() - 1];
    (0..n).map(|i| { let x = whole * i as f32 / (n - 1) as f32; let k = far.partition_point(|f| *f <= x).clamp(1, p.len() - 1); lerp(p[k - 1], p[k], ((x - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)).clamp(0., 1.)) }).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Points of a circle, near here and far there: the bend of what goes through them is the same all along.
    #[test]
    fn a_fair_curve_bends_evenly_through_uneven_points() {
        let on = |a: f32| [a.cos(), 0., a.sin()];
        let p: Vec<V3> = [0f32, 0.3, 0.45, 1.0, 1.7, 1.9, 2.6, 3.1].iter().map(|a| on(*a)).collect();
        let l = fair(&p, 12);
        assert!(p.iter().all(|q| l.iter().any(|o| len(sub(*o, *q)) < 1e-5)), "it goes through them");
        let bend: Vec<f32> = l.windows(3).map(|w| { let (a, b) = (sub(w[1], w[0]), sub(w[2], w[1])); dot(unit(a), unit(b)).clamp(-1., 1.).acos() / ((len(a) + len(b)) / 2.) }).collect();
        let jump = bend.windows(2).map(|w| (w[1] - w[0]).abs()).fold(0f32, f32::max);
        let was: Vec<f32> = curve(&p, 12).windows(3).map(|w| { let (a, b) = (sub(w[1], w[0]), sub(w[2], w[1])); dot(unit(a), unit(b)).clamp(-1., 1.).acos() / ((len(a) + len(b)) / 2.) }).collect();
        let old = was.windows(2).map(|w| (w[1] - w[0]).abs()).fold(0f32, f32::max);
        assert!(jump < 0.4 && jump < old * 0.4, "its bend jumps by {jump} of 1, by {old} without");
    }
}

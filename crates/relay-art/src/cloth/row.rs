//! What is sewn on a cloth along one of its edges: flat shapes in a row, a ribbon, studs and beads.
//!
//! Each flat one is cut out of the cloth itself, by where the cloth's own flat pattern has it, and lifted off
//! that by its thickness: it goes over every fold the way the cloth does and never through one.

use super::pattern::Pattern;
use super::trim::Patch;
use crate::forge::{join, loft::Skin};
use crate::recipe::{Edging, Girth, Row};
use crate::shapes::shape_mesh;
use crate::solid::Files;
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::HashMap;
use std::sync::Arc;

type P = [f64; 2];

/// A cloth as it lies: its pattern, the sheet its sides are made from, how far each is from that, how thick it is.
pub struct On<'a> {
    pub pattern: &'a Pattern,
    pub sheet: &'a Mesh,
    pub half: &'a dyn Fn(usize) -> f32,
    pub t: f32,
}

/// The most of them there may be on one cloth.
const MOST: usize = 4000;

fn minus(a: P, b: P) -> P { [a[0] - b[0], a[1] - b[1]] }
fn plus(a: P, b: P, k: f64) -> P { [a[0] + b[0] * k, a[1] + b[1] * k] }
fn long(a: P) -> f64 { a[0].hypot(a[1]) }
fn one(a: P) -> P { let l = long(a).max(1e-12); [a[0] / l, a[1] / l] }
fn turn(a: P, b: P, c: P) -> f64 { (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) }

/// An edge of the cloth on the flat pattern: each run of it is on one piece, its points and which way the cloth is.
struct Run { at: Vec<P>, into: Vec<P>, far: Vec<f64>, closed: bool }

fn runs(p: &Pattern, name: &str) -> Result<Vec<Run>, String> {
    let mut of: HashMap<[u32; 2], (usize, usize)> = HashMap::new();
    for (t, v) in p.tris.iter().enumerate() { for k in 0..3 { of.insert([v[k], v[(k + 1) % 3]], (t, k)); } }
    let mut out: Vec<Run> = Vec::new();
    for (_, l, closed) in p.lines.iter().filter(|l| l.0 == name && l.1.len() > 1) {
        let n = l.len();
        // Each side of it, in the pattern: its two ends and into the cloth.
        let sides: Vec<Option<(P, P, P)>> = (0..if *closed { n } else { n - 1 }).map(|i| {
            let (a, b) = (l[i], l[(i + 1) % n]);
            let (t, k, back) = of.get(&[a, b]).map(|x| (x.0, x.1, false)).or_else(|| of.get(&[b, a]).map(|x| (x.0, x.1, true)))?;
            let f = p.flat[t];
            let (mut x, mut y, z) = (f[k], f[(k + 1) % 3], f[(k + 2) % 3]);
            if back { std::mem::swap(&mut x, &mut y) }
            let d = one(minus(y, x));
            let mut m = [-d[1], d[0]];
            if m[0] * (z[0] - x[0]) + m[1] * (z[1] - x[1]) < 0. { m = [-m[0], -m[1]] }
            Some((x, y, m))
        }).collect();
        let mut run: Option<Run> = None;
        for s in sides.iter().chain([&None]) {
            let ends = match (&run, s) { (Some(r), Some((x, ..))) => long(minus(r.at[r.at.len() - 1], *x)) > 1e-4, _ => true };
            if ends { out.extend(run.take()) }
            let Some((x, y, m)) = s else { continue };
            if long(minus(*y, *x)) < 1e-9 { continue }
            let r = run.get_or_insert_with(|| Run { at: vec![*x], into: vec![*m], far: vec![0.], closed: false });
            // At a corner, half way between the two.
            let k = r.into.len() - 1;
            if k > 0 || r.at.len() > 1 { let j = one(plus(r.into[k], *m, 1.)); let c = (j[0] * m[0] + j[1] * m[1]).max(0.35); r.into[k] = [j[0] / c, j[1] / c] }
            r.at.push(*y);
            r.into.push(*m);
            r.far.push(r.far[k] + long(minus(*y, *x)));
        }
    }
    if out.is_empty() { return Err(format!("this cloth has no edge named {name:?}; it has {}", super::names(p))) }
    for r in &mut out { r.closed = long(minus(r.at[0], r.at[r.at.len() - 1])) < 1e-4 }
    Ok(out)
}

impl Run {
    fn long(&self) -> f64 { self.far[self.far.len() - 1] }

    /// A place so far along it, and the way into the cloth there.
    fn on(&self, d: f64) -> (P, P) {
        let k = self.far.partition_point(|x| *x <= d).clamp(1, self.far.len() - 1);
        let t = ((d - self.far[k - 1]) / (self.far[k] - self.far[k - 1])).clamp(0., 1.);
        (plus(self.at[k - 1], minus(self.at[k], self.at[k - 1]), t), one(plus(self.into[k - 1], minus(self.into[k], self.into[k - 1]), t)))
    }
}

/// The flat cloth's triangles found by place.
struct Flat<'a> { on: &'a On<'a>, n: Vec<V3>, uv: &'a [[f32; 2]], tris: Vec<[u32; 3]>, by: HashMap<[i32; 2], Vec<u32>> }

const CELL: f64 = 0.02;

impl<'a> Flat<'a> {
    fn new(on: &'a On<'a>) -> Flat<'a> {
        let tris: Vec<[u32; 3]> = on.sheet.tris().collect();
        let uv = on.sheet.v2s("uv").unwrap_or_default();
        let mut by: HashMap<[i32; 2], Vec<u32>> = HashMap::new();
        for t in 0..tris.len() {
            let c: [P; 3] = std::array::from_fn(|k| uv[t * 3 + k].map(f64::from));
            for q in cells(&c) { by.entry(q).or_default().push(t as u32) }
        }
        Flat { on, n: crate::rig::smooth_normals(on.sheet), uv, tris, by }
    }

    fn corners(&self, t: u32) -> [P; 3] { std::array::from_fn(|k| self.uv[t as usize * 3 + k].map(f64::from)) }

    fn shares(&self, t: u32, q: P) -> [f64; 3] {
        let [a, b, c] = self.corners(t);
        let whole = turn(a, b, c);
        [turn(q, b, c) / whole, turn(a, q, c) / whole, turn(a, b, q) / whole]
    }

    fn find(&self, q: P) -> Option<u32> {
        self.by.get(&q.map(|x| (x / CELL).floor() as i32))?.iter().copied().find(|t| self.shares(*t, q).iter().all(|x| *x > -1e-4))
    }

    /// Where a flat place is, the way out there, and how far the cloth's own side is.
    fn place(&self, t: u32, q: P) -> (V3, V3, f32) {
        let by = self.shares(t, q).map(|x| x.clamp(0., 1.) as f32);
        let v = self.tris[t as usize];
        let mix = |of: &dyn Fn(usize) -> V3| (0..3).fold([0.; 3], |s, k| add(s, mul(of(v[k] as usize), by[k])));
        (mix(&|v| self.on.sheet.positions[v]), unit(mix(&|v| self.n[v])), (0..3).map(|k| (self.on.half)(v[k] as usize) * by[k]).sum())
    }

    /// Whether the pattern is seen from its outer side there: a thing's right is then its right.
    fn faces(&self, t: u32) -> bool { let [a, b, c] = self.corners(t); turn(a, b, c) > 0. }

    /// Flat triangles laid on it, each corner with how high it stands, as one patch.
    fn patch(&self, of: &[[(P, f64); 3]]) -> Patch {
        let mut p = Patch { at: Vec::new(), n: Vec::new(), base: Vec::new(), high: Vec::new(), rim: Vec::new(), tris: Vec::new(), uv: Vec::new() };
        let mut met: HashMap<[i64; 2], u32> = HashMap::new();
        for s in of {
            let c = s.map(|c| c.0);
            let whole = turn(c[0], c[1], c[2]);
            if whole.abs() < 1e-12 { continue }
            let mut near: Vec<u32> = cells(&c).into_iter().filter_map(|q| self.by.get(&q)).flatten().copied().collect();
            near.sort_unstable();
            near.dedup();
            for t in near {
                let cut = clipped(&c, &self.corners(t));
                if cut.len() < 3 { continue }
                let n: Vec<u32> = cut.iter().map(|q| *met.entry(q.map(|x| (x * 5e4).round() as i64)).or_insert_with(|| {
                    let (at, n, half) = self.place(t, *q);
                    let by = [turn(*q, c[1], c[2]) / whole, turn(c[0], *q, c[2]) / whole, turn(c[0], c[1], *q) / whole];
                    p.at.push(at);
                    p.n.push(n);
                    p.base.push(half);
                    p.high.push((0..3).map(|k| s[k].1 * by[k]).sum::<f64>() as f32);
                    p.rim.push(false);
                    p.at.len() as u32 - 1
                })).collect();
                let turned = !self.faces(t);
                for k in 2..n.len() {
                    let mut v = [n[0], n[k - 1], n[k]];
                    let mut u = [cut[0], cut[k - 1], cut[k]].map(|q| q.map(|x| x as f32));
                    if v[0] == v[1] || v[1] == v[2] || v[0] == v[2] { continue }
                    if turned { v.swap(1, 2); u.swap(1, 2) }
                    p.tris.push(v);
                    p.uv.push(u);
                }
            }
        }
        p
    }
}

fn cells(c: &[P; 3]) -> Vec<[i32; 2]> {
    let of = |k: usize, f: fn(f64, f64) -> f64| (f(f(c[0][k], c[1][k]), c[2][k]) / CELL).floor() as i32;
    let (a, b) = ([of(0, f64::min), of(1, f64::min)], [of(0, f64::max), of(1, f64::max)]);
    (a[0]..=b[0]).flat_map(|i| (a[1]..=b[1]).map(move |j| [i, j])).collect()
}

/// What two flat triangles have in common, the corners in turn the way the second goes (against the clock).
fn clipped(s: &[P; 3], by: &[P; 3]) -> Vec<P> {
    let against = |c: &[P; 3]| if turn(c[0], c[1], c[2]) < 0. { [c[0], c[2], c[1]] } else { *c };
    let (s, by) = (against(s), against(by));
    let mut o = s.to_vec();
    for k in 0..3 {
        let (a, b) = (by[k], by[(k + 1) % 3]);
        let l = long(minus(b, a)).max(1e-12);
        let was = std::mem::take(&mut o);
        for i in 0..was.len() {
            let (p, q) = (was[i], was[(i + 1) % was.len()]);
            let (d, e) = (turn(a, b, p) / l, turn(a, b, q) / l);
            let (d, e) = (if d.abs() < 1e-9 { 0. } else { d }, if e.abs() < 1e-9 { 0. } else { e });
            if d >= 0. { o.push(p) }
            if d * e < 0. { o.push(plus(p, minus(q, p), d / (d - e))) }
        }
        if o.len() < 3 { return Vec::new() }
    }
    o
}

/// A shape's outline in triangles, its rim lower than its middle: a turned edge.
fn filled(line: &[P], rim: f64) -> Vec<[(P, f64); 3]> {
    let mut l: Vec<P> = line.to_vec();
    if relay_mesh::tri::signed_area2(&l) < 0. { l.reverse() }
    let n = l.len();
    let inner: Vec<P> = (0..n).map(|i| {
        let (a, b, c) = (l[(i + n - 1) % n], l[i], l[(i + 1) % n]);
        let (d, e) = (one(minus(b, a)), one(minus(c, b)));
        let (m, k) = ([-d[1], d[0]], [-e[1], e[0]]);
        let j = one(plus(m, k, 1.));
        plus(b, j, rim / (j[0] * m[0] + j[1] * m[1]).max(0.3))
    }).collect();
    let mut o = Vec::new();
    // Too narrow for a rim: flat to its edge.
    let sound = relay_mesh::tri::signed_area2(&inner) > 0. && (0..n).all(|i| { let (a, b) = (minus(l[(i + 1) % n], l[i]), minus(inner[(i + 1) % n], inner[i])); a[0] * b[0] + a[1] * b[1] > 0. });
    if !sound { return relay_mesh::tri::polygon(&l, &[]).into_iter().map(|t| t.map(|v| (l[v as usize], 0.6))).collect() }
    for i in 0..n {
        let j = (i + 1) % n;
        o.push([(l[i], 0.45), (l[j], 0.45), (inner[j], 1.)]);
        o.push([(l[i], 0.45), (inner[j], 1.), (inner[i], 1.)]);
    }
    o.extend(relay_mesh::tri::polygon(&inner, &[]).into_iter().map(|t| t.map(|v| (inner[v as usize], 1.))));
    o
}

/// Things in a row along an edge.
pub fn row(r: &Row, on: &On, files: &Files) -> Result<Mesh, String> {
    let flat = Flat::new(on);
    let all = runs(on.pattern, &r.along)?;
    let size = r.size;
    // ---- where: on each pleat's own face when it is pressed in pleats, else evenly
    let mut at: Vec<(P, P)> = Vec::new();
    for run in &all {
        let faces: Vec<f64> = if r.n > 0 || r.every > 0. { Vec::new() } else {
            let mut f: Vec<f64> = on.pattern.faces.iter().filter_map(|[x, y]| {
                let (k, d) = (0..run.at.len() - 1).map(|k| { let e = minus(run.at[k + 1], run.at[k]); let t = (((x - run.at[k][0]) * e[0] + (y - run.at[k][1]) * e[1]) / (e[0] * e[0] + e[1] * e[1])).clamp(0., 1.); (run.far[k] + t * long(e), long(minus([*x, *y], plus(run.at[k], e, t)))) }).min_by(|a, b| a.1.total_cmp(&b.1))?;
                (d < 0.03).then_some(k)
            }).collect();
            f.sort_by(f64::total_cmp);
            f
        };
        let l = run.long();
        if !faces.is_empty() {
            let apart = l / faces.len() as f64;
            // Each other one, when they are wider than what shows of a pleat.
            let step = ((size * 1.05 / apart).ceil() as usize).max(1);
            at.extend(faces.iter().step_by(step).map(|d| run.on(*d)));
            continue;
        }
        let whole: f64 = all.iter().map(Run::long).sum();
        let n = if r.n > 0 { (r.n as f64 * l / whole).round() as usize } else { (l / if r.every > 0. { r.every } else { size * 2. }).round() as usize }.max(usize::from(l > size));
        if n * all.len() > MOST { return Err(format!("{n} in a row are more than there may be on one cloth ({MOST}): every={:.4} or wider", l / MOST as f64)) }
        at.extend((0..n).map(|i| run.on((i as f64 + 0.5) / n as f64 * l)));
    }
    let up = r.up + if r.solid.is_some() { 0. } else { size / 2. };
    let mut out: Option<Mesh> = None;
    let mut put = |m: Mesh| match &mut out { Some(a) => a.append(&m), None => out = Some(m) };
    let spin = |x: P, a: f64| { let (s, c) = a.to_radians().sin_cos(); [x[0] * c - x[1] * s, x[0] * s + x[1] * c] };
    let made = r.solid.as_ref().map(|s| shape_mesh(s, files)).transpose()?;
    for (p, into) in &at {
        let q = plus(*p, *into, up);
        let Some(t) = flat.find(q) else { continue };
        // Its own right and up on the flat cloth.
        let right = if flat.faces(t) { [into[1], -into[0]] } else { [-into[1], into[0]] };
        if let Some(m) = &made {
            let (o, z, half) = flat.place(t, q);
            // The cloth's way up there, from its own triangle.
            let y = flat.way(t, *into);
            let y = unit(sub(y, mul(z, dot(y, z))));
            let x = cross(y, z);
            let mut m = m.clone();
            let turned = |p: &V3| { let r = spin([p[0] as f64, p[1] as f64], r.turn); [r[0] as f32, r[1] as f32, p[2]] };
            m.positions = Arc::new(m.positions.iter().map(|p| { let p = turned(p); add(add(o, mul(z, half)), add(add(mul(x, p[0]), mul(y, p[1])), mul(z, p[2]))) }).collect());
            put(m);
            continue;
        }
        let laid: Vec<P> = r.outline.iter().map(|v| { let v = spin(*v, r.turn); plus(plus(q, right, v[0] * size / 2.), *into, v[1] * size / 2.) }).collect();
        let t = if r.t > 0. { r.t } else { (on.t as f64).max(0.0014) };
        let tris: Vec<_> = filled(&laid, (size * 0.05).clamp(0.0006, 0.0016)).into_iter().map(|c| c.map(|(p, h)| (p, h * t))).collect();
        let p = flat.patch(&tris);
        if p.tris.is_empty() { continue }
        put(p.mesh(t as f32));
    }
    out.ok_or_else(|| format!("there is no cloth {:.3} m up from its {} to sew them on", up, r.along))
}

impl Flat<'_> {
    /// Which way a way on the flat cloth goes in space, on one triangle.
    fn way(&self, t: u32, d: P) -> V3 {
        let c = self.corners(t);
        let mid = [(c[0][0] + c[1][0] + c[2][0]) / 3., (c[0][1] + c[1][1] + c[2][1]) / 3.];
        let (a, b) = (self.shares(t, mid), self.shares(t, plus(mid, d, 1.)));
        let v = self.tris[t as usize].map(|v| self.on.sheet.positions[v as usize]);
        (0..3).fold([0.; 3], |s, k| add(s, mul(v[k], (b[k] - a[k]) as f32)))
    }
}

/// A ribbon along an edge, from `up` above it to `w` more.
pub fn edging(e: &Edging, on: &On) -> Result<Mesh, String> {
    let flat = Flat::new(on);
    let t = if e.t > 0. { e.t } else { (on.t as f64).max(0.0012) * 0.8 };
    let soft = (e.w * 0.18).min(0.0016);
    let across = [(e.up, 0.45), (e.up + soft, 1.), (e.up + e.w - soft, 1.), (e.up + e.w, 0.45)];
    let mut out: Option<Mesh> = None;
    for r in runs(on.pattern, &e.along)? {
        let mut tris = Vec::new();
        let n = r.at.len();
        let into = |k: usize| if r.closed && (k == 0 || k == n - 1) { one(plus(r.into[0], r.into[n - 1], 1.)) } else { r.into[k] };
        for k in 0..n - 1 {
            for w in across.windows(2) {
                let c = |k: usize, (d, h): (f64, f64)| (plus(r.at[k], into(k), d), h * t);
                let q = [c(k, w[0]), c(k + 1, w[0]), c(k + 1, w[1]), c(k, w[1])];
                tris.push([q[0], q[1], q[2]]);
                tris.push([q[0], q[2], q[3]]);
            }
        }
        let p = flat.patch(&tris);
        if p.tris.is_empty() { continue }
        let m = p.mesh(t as f32);
        match &mut out { Some(a) => a.append(&m), None => out = Some(m) }
    }
    out.ok_or_else(|| format!("there is no cloth above its {} for a ribbon {} m wide", e.along, e.w))
}

/// A strap along the middle of a flat strip, with its buckle, keeper, holes and stitches: one of its stuffs.
pub fn strap(g: &Girth, on: &On) -> Result<Mesh, String> {
    let flat = Flat::new(on);
    let mut all: [Skin; 3] = Default::default();
    for r in runs(on.pattern, "hem")? {
        // Its line on the inner side of the strip, and the way out.
        let n = ((r.long() / 0.004) as usize).clamp(24, 900);
        let mut lift: Vec<f32> = Vec::new();
        let mut line: Vec<(V3, V3)> = (0..=n).filter_map(|i| {
            let (p, into) = r.on(r.long() * i as f64 / n as f64);
            let q = plus(p, into, g.w / 2.);
            let (at, out, half) = flat.place(flat.find(q)?, q);
            let mid = sub(at, mul(out, half));
            // Over the edge of a band it is as high as the strip is anywhere across it.
            let high = [0.06, 0.2, 0.35, 0.65, 0.8, 0.94].iter().filter_map(|x| { let q = plus(p, into, g.w * x); let (at, o, half) = flat.place(flat.find(q)?, q); Some(dot(sub(sub(at, mul(o, half)), mid), out)) }).fold(0f32, f32::max);
            lift.push(high.min(0.012));
            Some((mid, out))
        }).collect();
        if line.len() < n / 2 { return Err("there is no place for a strap along it".into()) }
        // The highest near by, evened out: it goes up to it and down again.
        let most: Vec<f32> = (0..lift.len()).map(|i| lift[i.saturating_sub(3)..(i + 4).min(lift.len())].iter().copied().fold(0., f32::max)).collect();
        for (i, l) in line.iter_mut().enumerate() { let near = &most[i.saturating_sub(3)..(i + 4).min(most.len())]; l.0 = add(l.0, mul(l.1, near.iter().sum::<f32>() / near.len() as f32)) }
        let mut at = 0.4;
        if r.closed {
            line.pop();
            let m = line.len();
            let mid = mul(line.iter().fold([0.; 3], |s, p| add(s, p.0)), 1. / m as f32);
            // The buckle on a limb a little to its outer side; the two ends meet across from it.
            let turn = g.buckle.unwrap_or(0.) as f32 * if mid[0] < -0.03 { -1. } else { 1. };
            let (s, c) = turn.to_radians().sin_cos();
            let far = |p: &V3| { let d = sub(*p, mid); d[0] * s - d[1] * c };
            let k = (0..m).max_by(|a, b| far(&line[*a].0).total_cmp(&far(&line[*b].0)).then(b.cmp(a))).unwrap_or(0);
            line.rotate_left((k + m / 2) % m);
            line.push(line[0]);
            at = 0.5;
        }
        // Drawn tight it lies straight over what is uneven under it: out over a hollow, never in; and turns no more sharply than leather does.
        for _ in 0..14 {
            let was = line.clone();
            for i in 1..line.len() - 1 {
                line[i].1 = unit(add(add(was[i - 1].1, was[i].1), was[i + 1].1));
                let to = dot(sub(mul(add(was[i - 1].0, was[i + 1].0), 0.5), was[i].0), was[i].1);
                line[i].0 = add(was[i].0, mul(was[i].1, to.max(0.)));
            }
        }
        let (p, up): (Vec<V3>, Vec<V3>) = line.into_iter().unzip();
        let [hide, metal, thread] = &mut all;
        join::strap(&join::Strap { line: &p, up: &up, wide: g.w as f32, thick: g.thick as f32, buckle: g.buckle.map(|_| at), rivets: !r.closed, sewn: g.sewn, on: [&[], &[]] }, hide, metal, thread);
    }
    let one = std::mem::take(&mut all[g.part as usize % 3]);
    if one.is_empty() { return Err("the strap is too short for its width".into()) }
    let mut m = one.mesh();
    let n = m.faces();
    m.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; n])));
    Ok(m)
}

/// Outlines by name, from -1 to 1, for what is sewn on: those of `tex.stamp`, and these.
pub const SHAPES: [&str; 5] = ["star4", "petal", "leaf", "scale", "drop"];

pub fn outline(name: &str) -> Option<Vec<P>> {
    let round = |n: usize, r: &dyn Fn(f64) -> P| -> Vec<P> { (0..n).map(|i| r(i as f64 / n as f64 * std::f64::consts::TAU)).collect() };
    let mirrored = |half: &[P]| -> Vec<P> { half.iter().copied().chain(half.iter().rev().filter(|p| p[0] != 0.).map(|p| [-p[0], p[1]])).collect() };
    Some(match name {
        "disc" => round(28, &|a| [a.cos(), a.sin()]),
        // Four long points, the sides between them drawn in.
        "star4" => round(40, &|a| { let (c, s) = (a.cos(), a.sin()); let k = (c.abs().powf(0.62) + s.abs().powf(0.62)).powf(-1. / 0.62); [c * k, s * k] }),
        "petal" => mirrored(&[[0., -1.], [0.3, -0.62], [0.55, -0.1], [0.56, 0.35], [0.4, 0.72], [0.18, 0.93], [0., 1.]]),
        "leaf" => mirrored(&[[0., -1.], [0.22, -0.7], [0.4, -0.25], [0.42, 0.1], [0.3, 0.48], [0.12, 0.8], [0., 1.]]),
        "scale" => mirrored(&[[0., -1.], [0.34, -0.86], [0.66, -0.5], [0.8, 0.], [0.8, 1.]]),
        "drop" => mirrored(&[[0., -1.], [0.35, -0.9], [0.58, -0.6], [0.6, -0.25], [0.42, 0.2], [0.16, 0.65], [0., 1.]]),
        _ => return None,
    })
}

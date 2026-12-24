//! Armour that fits: a plate is a sheet stood round a line along some bones (or round a point, as a
//! helm is), as near the skin under it as its thickness and room allow, and stiff: it spans hollows
//! as metal does, never dips into them. It ends in a rolled rim, may be cut into lames that slide
//! over each other, and hangs on the bones it is of, each lame by its own share, so it never bends.
//! Every corner of its outer side knows where on the plate it is ([`crate::ornament::STRIP`]), so an
//! ornament fits it.

use super::math::Trs;
use super::Figure;
use crate::ornament::STRIP;
use crate::recipe::PlateRecipe;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::{HashMap, HashSet};
use std::sync::Arc;

/// Points of the field a plate's shape is read from: round it, and along it.
const ROUND: usize = 72;
const LONG: usize = 48;
/// Farther than this from its line nothing is looked for.
const REACH: f32 = 0.6;

/// A plate made: its mesh, what each of its lames hangs on, and where its rims are.
pub struct Made {
    pub mesh: Mesh,
    pub lames: Vec<Vec<(u16, f32)>>,
    pub rim: Vec<V3>,
    /// The outer side alone, which later plates lie over.
    pub outer: Vec<[V3; 3]>,
    /// How far what is under it comes out through it, metres, and where.
    pub through: (f32, V3),
}

/// Where a place such as `clavicle_l:0.5+0,0,.02` is: a bone, how far along it, and how far from there. With degrees
/// round it, `pelvis:.2@30`, it is on the outermost of what is there.
pub fn place(f: &Figure, g: &[Trs], s: &str) -> Result<V3, String> {
    if s.contains('@') {
        let on = relay_mesh::bvh::Bvh::of(&f.mesh.triangulate());
        return super::mount::point(&super::mount::bones(f, g), &on, s).map(|p| p.0);
    }
    let (name, off) = s.split_once('+').map_or((s, None), |(a, b)| (a, Some(b)));
    let (bone, share) = match name.split_once(':') {
        Some((b, x)) => (b, x.parse::<f32>().map_err(|_| format!("{s:?}: after the : goes how far along the bone, such as 0.5"))?),
        None => (name, 0.),
    };
    let j = super::make::bone(f, bone)?;
    let mut p = g[j].t;
    if share != 0. {
        // In the middle of the body it goes on to the next in the middle.
        let middle = |k: usize| g[k].t[0].abs() < 1e-4;
        let on = |k: &usize| f.joints[*k].parent == Some(j);
        let mid = middle(j) && (0..f.joints.len()).any(|k| on(&k) && middle(k));
        let end = (0..f.joints.len()).filter(|k| on(k) && (!mid || middle(*k))).map(|k| g[k].t).max_by(|a, b| len(sub(*a, p)).total_cmp(&len(sub(*b, p))));
        let end = match end {
            Some(e) => e,
            // The last bone of a line goes on as the one before it did.
            None => f.joints[j].parent.map_or(add(p, [0., 0., 0.1]), |k| add(p, sub(p, g[k].t))),
        };
        p = lerp(p, end, share);
    }
    if let Some(off) = off {
        let v: Vec<f32> = off.split(',').filter_map(|x| x.trim().parse().ok()).collect();
        let [x, y, z] = v[..] else { return Err(format!("{s:?}: after the + go three numbers, in metres")) };
        p = add(p, [x, y, z]);
    }
    Ok(p)
}

/// What a plate stands round.
enum Axis {
    /// A line, evened out, with its length up to each of its points.
    Line { at: Vec<V3>, far: Vec<f32> },
    Ball { at: V3, up: V3 },
}

impl Axis {
    /// The line through some places, rounded where it bends.
    fn line(p: &[V3]) -> Axis {
        let n = p.len();
        let mut at = Vec::new();
        for i in 0..n - 1 {
            let (a, b, c, d) = (p[i.saturating_sub(1)], p[i], p[i + 1], p[(i + 2).min(n - 1)]);
            for k in 0..16 {
                let t = k as f32 / 16.;
                let f = |x: usize| { let (a, b, c, d) = (a[x], b[x], c[x], d[x]); b + 0.5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a))) };
                at.push([f(0), f(1), f(2)]);
            }
        }
        at.push(p[n - 1]);
        // Its bends eased, or the plate would fold on the inner side of them.
        if n > 2 {
            for _ in 0..24 {
                let was = at.clone();
                for i in 1..at.len() - 1 { at[i] = mul(add(add(was[i - 1], was[i + 1]), mul(was[i], 2.)), 0.25) }
            }
        }
        let mut far = vec![0.];
        for w in at.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
        Axis::Line { at, far }
    }

    /// Where a ray that looks for the skin starts from the inside, and its way: `a` round it in
    /// radians, `t` a share of the line, which goes on past its ends, or radians from the pole.
    fn ray(&self, face: V3, a: f32, t: f32) -> (V3, V3) {
        match self {
            Axis::Line { at, far } => {
                let whole = far[far.len() - 1];
                let want = t * whole;
                let i = far.partition_point(|x| *x < want).clamp(1, far.len() - 1);
                let k = (want - far[i - 1]) / (far[i] - far[i - 1]).max(1e-9);
                let p = lerp(at[i - 1], at[i], k);
                let last = at.len() - 1;
                let way = |i: usize| unit(sub(at[(i + 2).min(last)], at[i.saturating_sub(2)]));
                let w = unit(lerp(way(i - 1), way(i), k.clamp(0., 1.)));
                let e1 = unit(sub(face, mul(w, dot(face, w))));
                let e2 = cross(w, e1);
                (p, add(mul(e1, a.cos()), mul(e2, a.sin())))
            }
            Axis::Ball { at, up } => {
                let e1 = unit(sub(face, mul(*up, dot(face, *up))));
                let e2 = cross(*up, e1);
                let side = add(mul(e1, a.cos()), mul(e2, a.sin()));
                (*at, add(mul(*up, t.cos()), mul(side, t.sin())))
            }
        }
    }
}

/// How far out from the line the skin is, all round and all along, spanned and evened: a grid of it.
struct Field {
    r: Vec<f32>,
    /// The middle's angle to each side, and along from and to.
    half: f32,
    span: [f32; 2],
}

/// Where a plate has to end sooner than it is told, for what stands beside it: how far round to each
/// side by how far along, and from where to where along by how far round.
struct Edges {
    sides: [Vec<f32>; 2],
    ends: [Vec<f32>; 2],
    half: f32,
    span: [f32; 2],
}

impl Edges {
    /// Two steps clear of what stands there, then without corners; never less than a good part of it.
    fn even(&mut self, from: f32, to: f32) {
        let one = |v: &mut Vec<f32>, by: f32, least: f32| {
            let get = |v: &[f32], i: i64| v[i.clamp(0, v.len() as i64 - 1) as usize];
            let far: Vec<f32> = (0..v.len() as i64).map(|i| (-6..=6).map(|k| get(v, i + k)).fold(by * f32::MAX, |a, b| if by > 0. { a.min(b) } else { a.max(b) })).collect();
            let most = far.iter().fold(by * -f32::MAX, |a, b| if by > 0. { a.max(*b) } else { a.min(*b) });
            *v = (0..v.len() as i64).map(|i| (-4..=4).map(|k| get(&far, i + k)).sum::<f32>() / 9.).map(|x| if x == most { x } else if by > 0. { x.max(least) } else { x.min(least) }).collect();
        };
        let half = self.half;
        self.sides.iter_mut().for_each(|v| one(v, 1., half * 0.15));
        // One end may go most of the way when the other stays where it is.
        let both = self.ends[0].iter().any(|x| *x > from) && self.ends[1].iter().any(|x| *x < to);
        let most = if both { 0.45 } else { 0.75 };
        one(&mut self.ends[0], -1., from + (to - from) * most);
        one(&mut self.ends[1], 1., to - (to - from) * most);
    }

    fn along(&self, a: f32) -> (f32, f32) {
        let x = (a / self.half + 1.) / 2.;
        (line(&self.ends[0], x), line(&self.ends[1], x))
    }

    /// The share of the way round that is left of it there.
    fn round(&self, a: f32, t: f32) -> f32 {
        line(&self.sides[usize::from(a > 0.)], (t - self.span[0]) / (self.span[1] - self.span[0])) / self.half
    }
}

/// A list of numbers read at a share of its length.
fn line(l: &[f32], x: f32) -> f32 {
    let x = x.clamp(0., 1.) * (l.len() - 1) as f32;
    let i = (x as usize).min(l.len() - 2);
    l[i] + (l[i + 1] - l[i]) * (x - i as f32)
}

impl Field {
    /// Between the points of the grid, without corners (a cubic B-spline).
    fn at(&self, a: f32, t: f32) -> f32 {
        let x = ((a / self.half + 1.) / 2. * (ROUND - 1) as f32).clamp(0., (ROUND - 1) as f32);
        let y = ((t - self.span[0]) / (self.span[1] - self.span[0]) * (LONG - 1) as f32).clamp(0., (LONG - 1) as f32);
        let w = |f: f32| { let g = 1. - f; [g * g * g / 6., (3. * f * f * f - 6. * f * f + 4.) / 6., (3. * g * g * g - 6. * g * g + 4.) / 6., f * f * f / 6.] };
        let (i, j) = (x.floor(), y.floor());
        let (u, v) = (w(x - i), w(y - j));
        let mut s = 0.;
        for (m, v) in v.iter().enumerate() {
            for (n, u) in u.iter().enumerate() {
                let q = (i as i32 + n as i32 - 1).clamp(0, ROUND as i32 - 1) as usize;
                let p = (j as i32 + m as i32 - 1).clamp(0, LONG as i32 - 1) as usize;
                s += self.r[p * ROUND + q] * u * v;
            }
        }
        s
    }
}

/// Each value with those round it, `n` times.
fn eased(r: &mut Vec<f32>, n: usize, low: Option<&[f32]>) {
    let mut next = r.clone();
    for _ in 0..n {
        for j in 0..LONG {
            let (d, u) = (j.saturating_sub(1), (j + 1).min(LONG - 1));
            for i in 0..ROUND {
                let (a, b) = (i.saturating_sub(1), (i + 1).min(ROUND - 1));
                let v = (r[j * ROUND + a] + r[j * ROUND + b] + r[d * ROUND + i] + r[u * ROUND + i]) * 0.2 + r[j * ROUND + i] * 0.2;
                next[j * ROUND + i] = low.map_or(v, |l| v.max(l[j * ROUND + i]));
            }
        }
        std::mem::swap(r, &mut next);
    }
}

/// `x` eased from 0 to 1.
fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// A line of evenly spaced values read at `x`, 0 to 1, with no corners between them.
fn read(l: &[f64], x: f32) -> f32 {
    match l {
        [] => 0.,
        [a] => *a as f32,
        _ => {
            let x = x.clamp(0., 1.) * (l.len() - 1) as f32;
            let i = (x as usize).min(l.len() - 2);
            let at = |k: i32| l[(i as i32 + k).clamp(0, l.len() as i32 - 1) as usize] as f32;
            let t = x - i as f32;
            let (a, b, c, d) = (at(-1), at(0), at(1), at(2));
            // Never past the two values it lies between: what is said to be 1 is not 1.05.
            (b + 0.5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a)))).clamp(b.min(c), b.max(c))
        }
    }
}

/// Makes one plate over a body. `mat` and `trim`: the slots of its materials.
pub fn make(p: &PlateRecipe, f: &Figure, g: &[Trs], under: &[&Figure], over: &[[V3; 3]], mat: u32, trim: u32) -> Result<Made, String> {
    let axis = match &p.along[..] {
        [one] => Axis::Ball { at: place(f, g, one)?, up: unit(p.up.map(|x| x as f32)) },
        all => Axis::line(&all.iter().map(|s| place(f, g, s)).collect::<Result<Vec<_>, _>>()?),
    };
    let ball = matches!(axis, Axis::Ball { .. });
    // One that goes all the way round meets itself, rim to rim.
    let closed = p.arc >= 355.;
    let half = if closed { std::f32::consts::PI } else { (p.arc as f32 / 2.).to_radians() };
    let deg = |x: f64| if ball { (x as f32).to_radians() } else { x as f32 };
    let (from, to) = (deg(p.reach[0]), deg(p.reach[1]));
    let face = unit(p.face.map(|x| x as f32));
    let long = match &axis { Axis::Line { far, .. } => far[far.len() - 1], Axis::Ball { .. } => 0.1 };
    // Its ends go past its span where its edge does.
    let past = |l: &[f64]| l.iter().fold(0f64, |m, x| m.max(x.abs())) as f32 / long;
    let span = [from - past(&p.top) - 0.02, to + past(&p.low) + 0.02];
    let span = if ball { [span[0].max(0.), span[1].min(std::f32::consts::PI)] } else { span };
    // ---- the skin it goes over
    let on = super::wear::bones(f, &p.over)?;
    let mut tris: Vec<[V3; 3]> = over.to_vec();
    for u in under {
        let of = |v: u32| { let h = &u.skin[v as usize]; h.iter().max_by(|a, b| a.1.total_cmp(&b.1)).is_some_and(|x| x.1 > 0. && on[x.0 as usize].is_some()) };
        tris.extend(u.mesh.tris().filter(|t| t.iter().all(|v| of(*v))).map(|t| t.map(|v| u.mesh.positions[v as usize])));
    }
    if tris.is_empty() {
        return Err(format!("no skin hangs on {}", p.over.join(", ")));
    }
    let tree = Bvh::new(tris);
    let step = |i: usize, n: usize| i as f32 / (n - 1) as f32;
    let mut raw = vec![f32::NAN; ROUND * LONG];
    {
        use rayon::prelude::*;
        raw.par_iter_mut().enumerate().for_each(|(k, r)| {
            // From outside in: the outermost of what is there, about each point too, so that no ledge is between two.
            for (i, j) in [(-0.35, -0.35), (0.35, -0.35), (0.35, 0.35), (-0.35, 0.35)] {
                let (x, y) = (((k % ROUND) as f32 + i) / (ROUND - 1) as f32, ((k / ROUND) as f32 + j) / (LONG - 1) as f32);
                let (o, d) = axis.ray(face, (x * 2. - 1.) * half, span[0] + (span[1] - span[0]) * y);
                if let Some(h) = tree.ray(add(o, mul(d, REACH)), mul(d, -1.), REACH) { *r = r.max(REACH - h.t) }
            }
        });
    }
    // What is far farther out than most is no skin of this place: the shin over a foot, a chin over a neck.
    let mut sorted: Vec<f32> = raw.iter().copied().filter(|r| r.is_finite()).collect();
    sorted.sort_by(f32::total_cmp);
    // Its edges draw back from that: a hand's plate from the thumb, a gorget from a broad shoulder.
    let mut edges = Edges { sides: [vec![half; LONG], vec![half; LONG]], ends: [vec![from; ROUND], vec![to; ROUND]], half, span };
    if let Some(m) = sorted.get(sorted.len() / 2) {
        for (k, r) in raw.iter_mut().enumerate().filter(|(_, r)| **r > m * 2.4) {
            *r = f32::NAN;
            let (i, j) = (k % ROUND, k / ROUND);
            let (s, t) = (step(i, ROUND) * 2. - 1., span[0] + (span[1] - span[0]) * step(j, LONG));
            if t < from || t > to { continue }
            let (whole, clear) = ((t - from) / (to - from), 1.5 * (span[1] - span[0]) / LONG as f32);
            if !closed && s.abs() > 0.3 && s.abs() > (whole * 2. - 1.).abs() * 0.8 {
                let x = &mut edges.sides[usize::from(s > 0.)][j];
                *x = x.min((s.abs() - 5. / ROUND as f32) * half);
            } else if whole < 0.5 { edges.ends[0][i] = edges.ends[0][i].max(t + clear) } else { edges.ends[1][i] = edges.ends[1][i].min(t - clear) }
        }
    }
    edges.even(from, to);
    let found = raw.iter().filter(|r| r.is_finite()).count();
    if found * 12 < raw.len() {
        return Err(format!("it finds hardly any of {} round {}: its line should run inside the limb, and face= should be the way it looks out", p.over.join(", "), p.along.join(" > ")));
    }
    // Places with no skin take after those round them.
    let mean = raw.iter().filter(|r| r.is_finite()).sum::<f32>() / found as f32;
    let mut whole: Vec<f32> = raw.iter().map(|r| if r.is_finite() { *r } else { mean }).collect();
    for _ in 0..60 {
        let was = whole.clone();
        for j in 0..LONG {
            for i in (0..ROUND).filter(|i| !raw[j * ROUND + i].is_finite()) {
                let (a, b, d, u) = (i.saturating_sub(1), (i + 1).min(ROUND - 1), j.saturating_sub(1), (j + 1).min(LONG - 1));
                whole[j * ROUND + i] = (was[j * ROUND + a] + was[j * ROUND + b] + was[d * ROUND + i] + was[u * ROUND + i]) / 4.;
            }
        }
    }
    let skin = whole.clone();
    // Taut over what is there: as stiff as asked.
    let mut r = whole;
    eased(&mut r, 2, None);
    let low = r.clone();
    eased(&mut r, (p.stiff.clamp(0., 1.).powi(2) * 500.) as usize, Some(&low));
    eased(&mut r, 6, None);
    // What was evened away under the skin comes back as a broad swell, then what that leaves of it as smaller ones.
    for wide in [4, 2, 1, 1, 1] {
        // As it will be read: a spline cuts peaks a little.
        let mut read = r.clone();
        eased(&mut read, 1, None);
        let mut lack: Vec<f32> = read.iter().zip(&skin).zip(&raw).map(|((r, s), raw)| if raw.is_finite() { (s - r).max(0.) } else { 0. }).collect();
        if lack.iter().all(|l| *l < 5e-4) { break }
        for _ in 0..wide {
            let was = lack.clone();
            for j in 0..LONG { for i in 0..ROUND {
                let (a, b, d, u) = (i.saturating_sub(1), (i + 1).min(ROUND - 1), j.saturating_sub(1), (j + 1).min(LONG - 1));
                lack[j * ROUND + i] = was[j * ROUND + i].max(was[j * ROUND + a]).max(was[j * ROUND + b]).max(was[d * ROUND + i]).max(was[u * ROUND + i]);
            } }
        }
        eased(&mut lack, wide, None);
        r.iter_mut().zip(&lack).for_each(|(r, l)| *r += l);
    }
    let field = Field { r, half, span };
    // ---- its lames
    let lames = (p.lames as usize).max(1);
    let (thick, out, bead) = (p.thick as f32, p.out as f32, p.rim as f32);
    let mut mesh = Mesh::default();
    let mut rim = Vec::new();
    let mut outer = Vec::new();
    let mut through = (0f32, [0.; 3]);
    let mut strip = 0f32;
    for l in 0..lames {
        // Each reaches in under the one above it.
        let (v0, v1) = ((l as f32 - if l > 0 { p.lap as f32 } else { 0. }) / lames as f32, (l + 1) as f32 / lames as f32);
        let surface = |s: f32, v: f32| -> (V3, f32) {
            let whole = v0 + (v1 - v0) * v;
            let wide = if p.wide.is_empty() { 1. } else { read(&p.wide, whole) };
            let t0 = from + (to - from) * whole;
            // Its corners rounded off.
            let size = match &axis { Axis::Line { .. } => (to - from) * (v1 - v0) * long, Axis::Ball { .. } => (to - from) * (v1 - v0) * mean };
            let c = (p.round as f32).min(size * 0.5).max(1e-6);
            let near = |d: f32| if d < c { let x = 1. - d / c; c * (1. - (1. - x * x).max(0.).sqrt()) } else { 0. };
            let cut = if ball && from <= 1e-3 && l == 0 { near((1. - v) * size) } else { near(v * size) + near((1. - v) * size) };
            let shut = if closed { bead * 0.96 / mean.max(0.01) / if ball { t0.sin().max(0.3) } else { 1. } } else { 0. };
            let a = s * ((half - shut) * wide - cut / mean.max(0.02)).max(half * 0.05);
            let (from, to) = edges.along(a);
            // The ends of the whole follow their outline; the joints between lames the mean of the two.
            let (top, low) = (read(&p.top, s.abs()) / if ball { mean } else { long }, read(&p.low, s.abs()) / if ball { mean } else { long });
            let t = from + (to - from) * whole - top * (1. - whole) + low * whole;
            let a = a * edges.round(a, t);
            let (o, d) = axis.ray(face, a, t);
            let mut r = field.at(a, t);
            // Where the skin slopes, straight out is not as far off it.
            let e = 0.01;
            let (da, dt) = ((field.at(a + e, t) - field.at(a - e, t)) / (2. * e) / r.max(0.01), (field.at(a, t + e) - field.at(a, t - e)) / (2. * e) / if ball { r.max(0.01) } else { long });
            r += (out + thick) * (1. + da * da + dt * dt).sqrt().min(2.2) + if p.flutes > 0 { p.flute as f32 } else { 0. };
            // Out at its lower edge, over the next one.
            if lames > 1 { r += v * thick * 1.8 }
            // Its ends turned out.
            let edge = 0.3f32;
            r += p.flare[0] as f32 * (1. - whole / edge).max(0.).powi(2) + p.flare[1] as f32 * ((whole - 1. + edge) / edge).max(0.).powi(2);
            // A swell, fullest in its middle.
            r += p.bulge as f32 * (std::f32::consts::PI * whole.clamp(0., 1.)).sin().max(0.).powf(1.4) * (1. - 0.7 * ease(s.abs()));
            // A ridge down its middle, and flutes that spread from its lower end.
            r += p.keel as f32 * (1. - s.abs() / 0.4).max(0.) * ease(whole * 5.).min(1.);
            if p.flutes > 0 { r += p.flute as f32 * ((s * p.flutes as f32 * std::f32::consts::PI).cos().abs().powf(0.6) - 1.) * ease(whole * 4.) * ease((1. - s.abs()) * 6.) }
            (add(o, mul(d, r)), t)
        };
        // As fine as its size asks for, a point down its middle.
        let far = |pts: Vec<V3>| pts.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
        let across = far((0..=24).map(|i| surface(i as f32 / 12. - 1., 0.5).0).collect());
        let down = far((0..=12).map(|i| surface(0., i as f32 / 12.).0).collect());
        let fine = p.fine as f32;
        let nu = (((across / fine).ceil() as usize).max(p.flutes as usize * 6).clamp(4, 120)).next_multiple_of(2);
        let nv = ((down / fine).ceil() as usize).clamp(if lames > 1 { 2 } else { 3 }, 120);
        let pole = ball && from <= 1e-3 && l == 0;
        // Closer together at the ends, where its corners are.
        let place = |k: usize, n: usize| { let x = k as f32 / n as f32; if lames > 1 { x } else { x * 0.6 + 0.4 * (1. - (std::f32::consts::PI * x).cos()) / 2. } };
        let (w, h) = (nu + 1, nv + 1);
        let at: Vec<(V3, f32)> = (0..w * h).map(|k| surface(place(k % w, nu) * 2. - 1., place(k / w, nv))).collect();
        if at.iter().any(|p| p.0.iter().any(|x| !x.is_finite())) { return Err("its shape cannot be worked out: check along=, face= and reach=".into()) }
        // What is through it: on out from there one comes out of the skin, by a face that looks the same way.
        for (p, t) in &at {
            let d = unit(sub(*p, axis.ray(face, 0., *t).0));
            let Some(h) = tree.ray(*p, d, 0.05) else { continue };
            let [a, b, c] = tree.triangles()[h.tri as usize];
            if h.t > through.0 && dot(cross(sub(b, a), sub(c, a)), d) > 0. { through = (h.t, *p) }
        }
        let (at, t) = at.into_iter().unzip();
        let first = l == 0;
        let ball = match &axis { Axis::Ball { at, up } => Some((*at, *up)), Axis::Line { .. } => None };
        let sheet = Sheet { at, t, w, h, ball, two: p.arc > 200., turn: ball.is_none(), ends: [first, l + 1 == lames], lap: if first { 0. } else { p.lap as f32 / (1. + p.lap as f32) } };
        // ---- holes
        let holes: Vec<[f32; 4]> = if l == 0 && lames == 1 { p.holes.iter().map(|h| h.map(|x| x as f32)).collect() } else { Vec::new() };
        let (sheet, gone) = sheet.cut(&holes, &surface, &|k| (place(k % w, nu) * 2. - 1., place(k / w, nv)), fine)?;
        let one = sheet.solid(&gone, thick, bead, pole, l as f32 + 1., &mut strip, mat, trim, p, &mut rim);
        outer.extend(one.1);
        mesh.append(&one.0);
    }
    // ---- what it hangs on
    let hold = |of: &[(String, f64)]| -> Result<Vec<(u16, f32)>, String> { of.iter().map(|(b, w)| Ok((super::make::bone(f, b)? as u16, *w as f32))).collect() };
    let (first, last) = (hold(&p.hold[0])?, hold(&p.hold[1])?);
    let table = (0..lames).map(|l| {
        let k = if lames > 1 { l as f32 / (lames - 1) as f32 } else { 0. };
        let mut w: Vec<(u16, f32)> = Vec::new();
        for (of, by) in [(&first, 1. - k), (&last, k)] {
            for (b, x) in of.iter().filter(|_| by > 0.) { match w.iter_mut().find(|o| o.0 == *b) { Some(o) => o.1 += x * by, None => w.push((*b, x * by)) } }
        }
        w
    }).collect();
    Ok(Made { mesh, lames: table, rim, outer, through })
}

/// The outer side of a lame: rows of points.
struct Sheet {
    at: Vec<V3>,
    /// How far along its line each is.
    t: Vec<f32>,
    w: usize,
    h: usize,
    /// The middle and the pole of the ball it is on; and whether it goes so far round it that its
    /// ornament is laid in two halves.
    ball: Option<(V3, V3)>,
    two: bool,
    /// Its rows run the other way round what it stands round.
    turn: bool,
    /// Whether its upper and lower edges are the plate's own, and how much of it lies under the one above.
    ends: [bool; 2],
    lap: f32,
}

impl Sheet {
    /// Holes (middle across -1 to 1 and down 0 to 1, half sizes in the same) cut out of it, the
    /// points round each moved onto its edge; which cells are gone.
    fn cut(mut self, holes: &[[f32; 4]], surface: &dyn Fn(f32, f32) -> (V3, f32), place: &dyn Fn(usize) -> (f32, f32), fine: f32) -> Result<(Sheet, Vec<bool>), String> {
        let (w, h) = (self.w, self.h);
        let mut gone = vec![false; w * h];
        let mut edge = vec![false; w * h];
        for [x, y, a, b] in holes {
            let off = |s: f32, v: f32| (((s - x) / a).powi(2) + ((v - y) / b).powi(2)).sqrt();
            let mid = |c: usize| { let (p, q) = (place(c), place(c + w + 1)); off((p.0 + q.0) / 2., (p.1 + q.1) / 2.) };
            let cells: Vec<usize> = (0..h - 1).flat_map(|j| (0..w - 1).map(move |i| j * w + i)).collect();
            // This hole's own cells: one smaller than any is the cell it lies in, drawn in to its size.
            let mut own: Vec<usize> = cells.iter().copied().filter(|c| mid(*c) < 1.).collect();
            if own.is_empty() { own.extend(cells.iter().copied().min_by(|a, b| mid(*a).total_cmp(&mid(*b)))) }
            own.iter().for_each(|c| gone[*c] = true);
            for k in 0..w * h {
                let (i, j) = (k % w, k / w);
                let round = [(i, j), (i.wrapping_sub(1), j), (i, j.wrapping_sub(1)), (i.wrapping_sub(1), j.wrapping_sub(1))].map(|(i, j)| (i < w - 1 && j < h - 1).then(|| own.binary_search(&(j * w + i)).is_ok()));
                if round.contains(&Some(true)) && round.contains(&Some(false)) {
                    if std::mem::replace(&mut edge[k], true) {
                        return Err(format!("two of its holes= are nearer to each other, by ({x:.2}, {y:.2}), than its points are: smaller or fewer holes, or fine={:.4}", fine / 2.));
                    }
                    let (s, v) = place(k);
                    let d = off(s, v).max(1e-3);
                    (self.at[k], self.t[k]) = surface(x + (s - x) / d, y + (v - y) / d);
                }
            }
        }
        Ok((self, gone))
    }

    /// Given thickness, an inner side, and a rolled rim along every edge.
    #[allow(clippy::too_many_arguments)]
    fn solid(&self, gone: &[bool], thick: f32, bead: f32, pole: bool, number: f32, strip: &mut f32, mat: u32, trim: u32, p: &PlateRecipe, rim: &mut Vec<V3>) -> (Mesh, Vec<[V3; 3]>) {
        let (w, h) = (self.w, self.h);
        let at = &self.at;
        // Which points are one: at the pole all of the first row are.
        let own = |k: usize| if pole && k < w { 0 } else { k };
        let mut faces: Vec<[usize; 3]> = Vec::new();
        for j in 0..h - 1 {
            for i in 0..w - 1 {
                if gone[j * w + i] { continue }
                let [a, b, c, d] = [j * w + i, j * w + i + 1, (j + 1) * w + i, (j + 1) * w + i + 1].map(own);
                // Cut across the way it bends least.
                let across = len(sub(at[a], at[d])) <= len(sub(at[b], at[c]));
                let two = if across { [[a, c, d], [a, d, b]] } else { [[a, c, b], [b, c, d]] };
                faces.extend(two.into_iter().filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]).map(|t| if self.turn { [t[0], t[2], t[1]] } else { t }));
            }
        }
        let mut n = vec![[0f32; 3]; w * h];
        for t in &faces { let d = cross(sub(at[t[1]], at[t[0]]), sub(at[t[2]], at[t[0]])); t.iter().for_each(|v| n[*v] = add(n[*v], d)) }
        let n: Vec<V3> = n.into_iter().map(unit).collect();
        // How far across and down each point is on the plate, as it would lie flat.
        let mid = w / 2;
        let down = (1..h).map(|j| len(sub(at[j * w + mid], at[(j - 1) * w + mid]))).sum::<f32>();
        let per = down / (self.t[(h - 1) * w + mid] - self.t[mid]).abs().max(1e-6);
        let mut lay = vec![[0f32; 2]; w * h];
        for j in 0..h {
            for (step, side) in [(1i32, 1f32), (-1, -1.)] {
                let (mut x, mut i) = (0., mid as i32);
                while (0..w as i32).contains(&i) {
                    let k = j * w + i as usize;
                    if i != mid as i32 {
                        let was = (k as i32 - step) as usize;
                        // The part of the way that is not along the line.
                        x += (len(sub(at[k], at[was])).powi(2) - ((self.t[k] - self.t[was]) * per).powi(2)).max(0.).sqrt();
                    }
                    lay[k] = [x * if self.turn { -side } else { side }, -self.t[k] * per];
                    i += step;
                }
            }
        }
        // Round a ball, about the middle of each half: nothing is far from it, so little is drawn out.
        let halves = if self.two && self.ball.is_some() { 2 } else { 1 };
        let lays: Vec<Vec<[f32; 2]>> = match self.ball {
            None => vec![lay.clone()],
            Some((o, pole)) => (0..halves).map(|c| {
                let of = |k: usize| halves == 1 || (k % w <= mid) == (c == 0);
                let (sum, far, n) = (0..w * h).filter(|k| of(*k)).fold(([0f32; 3], 0f32, 0f32), |(s, r, n), k| { let d = sub(at[k], o); (add(s, unit(d)), r + len(d), n + 1.) });
                let (way, far) = (unit(sum), far / n.max(1.));
                let up = unit(sub(pole, mul(way, dot(pole, way))));
                let right = cross(up, way);
                (0..w * h).map(|k| {
                    let d = unit(sub(at[k], o));
                    let (x, y) = (dot(d, right), dot(d, up));
                    let a = x.hypot(y).atan2(dot(d, way));
                    let l = x.hypot(y).max(1e-6);
                    [x / l * a * far, y / l * a * far]
                }).collect()
            }).collect(),
        };
        // Which half a face is of: the one its middle column is in.
        let m0 = w * h;
        let half_of = |t: &[u32]| usize::from(halves == 2 && t.iter().map(|v| *v as usize % m0 % w).sum::<usize>() > mid * 3);
        let mut pts: Vec<V3> = at.clone();
        let m = pts.len();
        pts.extend(at.iter().zip(&n).map(|(p, n)| sub(*p, mul(*n, thick))));
        let mut tris: Vec<[u32; 3]> = faces.iter().map(|t| t.map(|v| v as u32)).collect();
        let front = tris.len();
        let outer = faces.iter().map(|t| t.map(|v| at[v])).collect();
        tris.extend(faces.iter().map(|t| [t[0], t[2], t[1]].map(|v| (v + m) as u32)));
        // Its edges, in order round it.
        let mut half: HashSet<(usize, usize)> = HashSet::new();
        for t in &faces { (0..3).for_each(|k| { half.insert((t[k], t[(k + 1) % 3])); }) }
        let mut next: HashMap<usize, Vec<usize>> = HashMap::new();
        let mut open: Vec<(usize, usize)> = half.iter().filter(|(a, b)| !half.contains(&(*b, *a))).copied().collect();
        open.sort_unstable();
        for (a, b) in &open { tris.push([*a, a + m, *b].map(|v| v as u32)); tris.push([*b, a + m, b + m].map(|v| v as u32)); next.entry(*a).or_default().push(*b) }
        let shell = tris.len();
        let mut mats = vec![mat; shell];
        let mut inner = vec![0u32; front];
        inner.resize(shell, 1);
        // The inner side and the edge are laid out by themselves, half as fine: hardly any of it is seen.
        *strip += 1.;
        let mut say: Vec<V3> = Vec::new();
        // Below nothing, a plate's number: an ornament is drawn on it.
        for t in &tris[..front] { let c = half_of(t); for v in t { let q = lays[c][if pole && (*v as usize) < w { 0 } else { *v as usize }]; say.push([q[0], q[1], -((number - 1.) * halves as f32 + c as f32 + 1.)]) } }
        for t in &tris[front..front * 2] { let c = half_of(t); for v in t { let q = lays[c][*v as usize - m]; say.push([q[0] * 0.5, q[1] * 0.5, *strip + c as f32]) } }
        *strip += (halves - 1) as f32;
        *strip += 1.;
        let mut past = 0.;
        for (a, b) in &open {
            let l = len(sub(at[*b], at[*a]));
            let q = |v: u32| { let v = v as usize; let on = v % m; [past + if on == *b { l } else { 0. }, if v < m { thick } else { 0. }, *strip] };
            for t in [[*a, a + m, *b], [*b, a + m, b + m]] { t.iter().for_each(|v| say.push(q(*v as u32))) }
            past += l + thick;
        }
        // ---- the rolled rim
        let mut left: HashSet<usize> = next.keys().copied().collect();
        let mut loops: Vec<Vec<usize>> = Vec::new();
        for (a, _) in &open {
            if !left.contains(a) { continue }
            let mut l = vec![*a];
            left.remove(a);
            let mut on = *a;
            while let Some(b) = next.get(&on).and_then(|n| n.iter().find(|b| left.contains(b))) { left.remove(b); l.push(*b); on = *b }
            if l.len() > 3 { loops.push(l) }
        }
        let mut hang = vec![number; pts.len()];
        for l in &loops {
            let c: Vec<V3> = l.iter().map(|v| sub(at[*v], mul(n[*v], thick * 0.5))).collect();
            // What lies under the lame above has no bead to come through it, and no edge to be seen.
            let hid = |v: usize| self.lap > 0. && ((v / w) as f32 / (h - 1) as f32) < self.lap * 1.1;
            rim.extend(l.iter().zip(&c).filter(|(v, _)| { let (i, j) = (**v % w, **v / w); !(hid(**v) || i > 0 && i < w - 1 && (j == h - 1 && !self.ends[1] || j == 0 && !self.ends[0])) }).map(|x| *x.1));
            if bead <= 0. { continue }
            const SIDES: usize = 6;
            let k = c.len();
            *strip += 1.;
            let mut far = 0.;
            let round = std::f32::consts::TAU * bead / SIDES as f32;
            let first = pts.len();
            for (i, v) in l.iter().enumerate() {
                let way = unit(sub(c[(i + 1) % k], c[(i + k - 1) % k]));
                let up = unit(sub(n[*v], mul(way, dot(n[*v], way))));
                let side = cross(way, up);
                for s in 0..SIDES {
                    let a = (s as f32 + 0.5) / SIDES as f32 * std::f32::consts::TAU;
                    let bead = if hid(*v) { thick * 0.45 } else { bead };
                    pts.push(add(c[i], add(mul(up, a.cos() * bead), mul(side, a.sin() * bead))));
                }
            }
            for i in 0..k {
                let j = (i + 1) % k;
                let long = len(sub(c[j], c[i]));
                for s in 0..SIDES {
                    let e = (s + 1) % SIDES;
                    let [a, b, d, f] = [(i, s), (j, s), (i, e), (j, e)].map(|(i, s)| (first + i * SIDES + s) as u32);
                    let q = |i: usize, s: usize| [far + i as f32 * long, s as f32 * round, *strip];
                    tris.push([a, b, f]);
                    say.extend([q(0, s), q(1, s), q(1, s + 1)]);
                    tris.push([a, f, d]);
                    say.extend([q(0, s), q(1, s + 1), q(0, s + 1)]);
                }
                far += long;
                // A long one is laid out in several strips.
                if far > 0.35 && i + 1 < k { *strip += 1.; far = 0. }
            }
        }
        // ---- rivets, along the upper edge and down the sides
        if p.rivets > 0 && w > 6 {
            let r = (bead * 1.5).max(0.0022);
            let many = p.rivets as usize;
            let row = lay.iter().skip((h / 2) * w).take(w).map(|q| q[0]).fold(0., f32::max);
            for i in 0..many {
                let s = if many > 1 { i as f32 / (many - 1) as f32 * 2. - 1. } else { 0. };
                let inset = (bead * 2. + r * 1.6).min(row * 0.4);
                // In from the edge: which two rows and columns it lies between.
                let j = (1..h - 1).find(|j| lay[mid][1] - lay[j * w + mid][1] >= inset + if self.ends[0] { 0. } else { down * self.lap }).unwrap_or(1);
                let want = s * (lay[j * w + w - 1][0] - inset * 1.2);
                let i = (1..w - 1).min_by(|a, b| (lay[j * w + a][0] - want).abs().total_cmp(&(lay[j * w + b][0] - want).abs())).unwrap_or(mid);
                let k = j * w + i;
                if gone[k] || gone[k - 1] { continue }
                *strip += 1.;
                let up = n[k];
                let side = unit(sub(at[k + 1], at[k - 1]));
                let (side, fore) = { let s = unit(sub(side, mul(up, dot(side, up)))); (s, cross(up, s)) };
                let first = pts.len() as u32;
                const N: usize = 8;
                for (up_by, wide) in [(-0.2f32, 1f32), (0.45, 0.85), (0.8, 0.45)] {
                    for a in 0..N { let a = a as f32 / N as f32 * std::f32::consts::TAU; pts.push(add(at[k], add(mul(up, r * up_by), add(mul(side, a.cos() * wide * r), mul(fore, a.sin() * wide * r))))) }
                }
                pts.push(add(at[k], mul(up, r * 0.88)));
                let top = first + 3 * N as u32;
                let q = |v: u32| { let v = (v - first) as usize; if v == 3 * N { return [0., 0., *strip] } let (a, wide) = ((v % N) as f32 / N as f32 * std::f32::consts::TAU, [1.5, 0.95, 0.45][v / N]); [a.cos() * wide * r, a.sin() * wide * r, *strip] };
                for a in 0..N as u32 {
                    let b = (a + 1) % N as u32;
                    for ring in 0..2u32 {
                        let o = first + ring * N as u32;
                        for t in [[o + a, o + b, o + N as u32 + b], [o + a, o + N as u32 + b, o + N as u32 + a]] { tris.push(t); say.extend(t.map(q)) }
                    }
                    let o = first + 2 * N as u32;
                    let t = [o + a, o + b, top];
                    tris.push(t);
                    say.extend(t.map(q));
                }
            }
        }
        mats.resize(tris.len(), trim);
        inner.resize(tris.len(), 0);
        hang.resize(pts.len(), number);
        let mut o = Mesh::from_triangles(pts, &tris);
        let faces = tris.len();
        o.set_layer(HANG, Domain::Point, Data::F32(Arc::new(hang)));
        o.set_layer(STRIP, Domain::Corner, Data::V3(Arc::new(say)));
        o.set_layer("mat", Domain::Face, Data::U32(Arc::new(mats)));
        o.set_layer("worn", Domain::Face, Data::U32(Arc::new(inner)));
        for l in ["wear", "rand"] { o.set_layer(l, Domain::Face, Data::F32(Arc::new(vec![0.; faces]))) }
        // The first row of a pole is one point: the rest of it is used by nothing.
        (o.compact(), outer)
    }
}

/// Which lame each point of a plate is of, from 1.
pub const HANG: &str = "mark:lame";

/// What each point of a plate hangs on, by its lame.
pub fn held(of: &[f32], lames: &[Vec<(u16, f32)>]) -> Vec<Vec<(u16, f32)>> {
    of.iter().map(|n| lames[(n.round() as usize).clamp(1, lames.len()) - 1].clone()).collect()
}

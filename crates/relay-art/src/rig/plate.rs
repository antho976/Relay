//! Armour that fits: a plate is a sheet stood round a line along some bones (or round a point, as a
//! helm is), as near the skin under it as its thickness and room allow, and stiff: it spans hollows
//! as metal does, never dips into them. It ends in a rolled rim, may be cut into lames that slide
//! over each other, and hangs on the bones it is of, each lame by its own share, so it never bends.
//! Every corner of its outer side knows where on the plate it is ([`crate::ornament::STRIP`]), so an
//! ornament fits it.

use super::math::Trs;
use super::Figure;
use crate::forge::light as lighter;
use crate::forge::sheet as forge;
use crate::recipe::PlateRecipe;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// Points of the field a plate's shape is read from: round it, and along it.
const ROUND: usize = 72;
const LONG: usize = 48;
/// Farther than this from its line nothing is looked for.
const REACH: f32 = 0.6;

/// A plate made: its mesh, what each of its lames hangs on, and where its rims are.
#[derive(Clone)]
pub struct Made {
    pub mesh: Mesh,
    /// The same by the few triangles a game gets, when that was asked for ([`crate::forge::light`]).
    pub light: Option<Mesh>,
    pub lames: Vec<Vec<(u16, f32)>>,
    pub rim: Vec<V3>,
    /// The outer side alone, which later plates lie over.
    pub outer: Vec<[V3; 3]>,
    /// How far what is under it comes out through it, metres, and where.
    pub through: (f32, V3),
    /// Each lame's own lines, for one that hangs.
    pub frames: Vec<super::harness::Frame>,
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
    /// A line, evened out, with its length up to each of its points, and which way what is round it there looks along it.
    Line { at: Vec<V3>, far: Vec<f32>, ways: Vec<V3> },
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
        let last = at.len() - 1;
        let ways = (0..=last).map(|i| unit(sub(at[(i + 2).min(last)], at[i.saturating_sub(2)]))).collect();
        Axis::Line { at, far, ways }
    }

    /// A slower turn from each of its ways to the next.
    fn ease(&mut self) {
        let Axis::Line { ways, .. } = self else { return };
        for _ in 0..12 {
            let was = ways.clone();
            let last = was.len() - 1;
            for (i, w) in ways.iter_mut().enumerate() { *w = unit(add(add(was[i.saturating_sub(1)], was[(i + 1).min(last)]), mul(was[i], 2.))) }
        }
    }

    /// Whether a sheet round it, `off` over a field, lies in folds within its edges: on the inner side of a bend the ways out from two
    /// places along it come together, and past there what is further along is further back.
    fn folds(&self, face: V3, on: &Field, edges: &Edges, [from, to]: [f32; 2], off: f32) -> bool {
        if matches!(self, Axis::Ball { .. }) { return false }
        let (half, span) = (on.half, on.span);
        let t = |j: usize| span[0] + (span[1] - span[0]) * j as f32 / (LONG - 1) as f32;
        (0..LONG - 1).filter(|j| t(*j) >= from && t(j + 1) <= to).any(|j| (0..ROUND).step_by(2).any(|i| {
            let a = (i as f32 / (ROUND - 1) as f32 * 2. - 1.) * half;
            let side = &edges.sides[usize::from(a > 0.)];
            if a.abs() > side[j].max(side[j + 1]) || t(j + 1) < edges.ends[0][i] || t(j) > edges.ends[1][i] { return false }
            let r = on.r[j * ROUND + i].max(on.r[(j + 1) * ROUND + i]) + off;
            let ((o, d), (p, e)) = (self.ray(face, a, t(j)), self.ray(face, a, t(j + 1)));
            let (line, out) = (sub(p, o), sub(add(p, mul(e, r)), add(o, mul(d, r))));
            dot(line, out) < 0.3 * dot(line, line)
        }))
    }

    /// Where a ray that looks for the skin starts from the inside, and its way: `a` round it in
    /// radians, `t` a share of the line, which goes on past its ends, or radians from the pole.
    fn ray(&self, face: V3, a: f32, t: f32) -> (V3, V3) {
        match self {
            Axis::Line { at, far, ways } => {
                let whole = far[far.len() - 1];
                let want = t * whole;
                let i = far.partition_point(|x| *x < want).clamp(1, far.len() - 1);
                let k = (want - far[i - 1]) / (far[i] - far[i - 1]).max(1e-9);
                let p = lerp(at[i - 1], at[i], k);
                let w = unit(lerp(ways[i - 1], ways[i], k.clamp(0., 1.)));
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
        // How far an end may go hangs on how far the other has gone at the same place: a chin cuts a gorget in front and shoulders cut it
        // at its sides, and each of them may have most of its length there.
        let long = to - from;
        let all = |v: &[f32], by: f32, end: f32| { let mut v = v.to_vec(); one(&mut v, by, by * -f32::MAX); v.iter().map(|x| ((x - end) / long).abs()).collect::<Vec<f32>>() };
        let gone = [all(&self.ends[0], -1., from), all(&self.ends[1], 1., to)];
        for (n, by, end) in [(0, -1., from), (1, 1., to)] {
            one(&mut self.ends[n], by, by * -f32::MAX);
            for (x, other) in self.ends[n].iter_mut().zip(&gone[1 - n]) {
                let most = (0.9 - other).max(0.45);
                *x = if by > 0. { x.max(end - long * most) } else { x.min(end + long * most) };
            }
        }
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

/// How far out a skin drawn tight round these places is at each of them: no place of it lies inside a line between two others.
/// `a`: the angles they are at, rising.
fn tight(a: &[f32], r: &[f32]) -> Vec<f32> {
    let at = |i: usize, r: f32| [a[i].cos() * r, a[i].sin() * r];
    let mut hull: Vec<(usize, [f32; 2])> = Vec::new();
    for (i, r) in r.iter().enumerate() {
        let p = at(i, *r);
        while let [.., (_, a), (_, b)] = hull[..] {
            if (b[0] - a[0]) * (p[1] - b[1]) - (b[1] - a[1]) * (p[0] - b[0]) > 0. { break }
            hull.pop();
        }
        hull.push((i, p));
    }
    (0..r.len()).map(|i| {
        let k = hull.partition_point(|h| h.0 <= i).clamp(1, hull.len() - 1);
        let (a, b, d) = (hull[k - 1].1, hull[k].1, at(i, 1.));
        let e = [b[0] - a[0], b[1] - a[1]];
        let x = d[0] * e[1] - d[1] * e[0];
        if x.abs() < 1e-6 { r[i] } else { ((a[0] * e[1] - a[1] * e[0]) / x).clamp(r[i], r[i] * 1.6) }
    }).collect()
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

/// What hangs on the other limb of the two, where this plate goes over one: the right thigh for the left one's.
fn twin(p: &PlateRecipe, f: &Figure, under: &[&Figure]) -> Option<Bvh> {
    let names: Vec<String> = p.over.iter().filter_map(|n| {
        let (name, part) = n.split_once(':').map_or((n.as_str(), None), |(a, b)| (a, Some(b)));
        let name = if let Some(x) = name.strip_suffix("_l") { format!("{x}_r") } else { format!("{}_l", name.strip_suffix("_r")?) };
        Some(part.map_or(name.clone(), |b| format!("{name}:{b}")))
    }).collect();
    if names.is_empty() { return None }
    let on = super::wear::bones(f, &names).ok()?;
    let mut tris: Vec<[V3; 3]> = Vec::new();
    for u in under {
        let of = |v: u32| u.skin[v as usize].iter().max_by(|a, b| a.1.total_cmp(&b.1)).is_some_and(|x| x.1 > 0. && on[x.0 as usize].is_some());
        tris.extend(u.mesh.tris().filter(|t| t.iter().all(|v| of(*v))).map(|t| t.map(|v| u.mesh.positions[v as usize])));
    }
    (!tris.is_empty()).then(|| Bvh::new(tris))
}

/// Halfway between the bone it goes over and that one's twin, and the way from there to its own.
fn middle(p: &PlateRecipe, f: &Figure, g: &[Trs]) -> Option<(V3, V3)> {
    let bone = |n: &str| f.joints.iter().position(|j| super::moved::plain(&j.name) == n);
    p.over.iter().find_map(|n| {
        let n = n.split(':').next().unwrap_or(n);
        let other = if let Some(x) = n.strip_suffix("_l") { format!("{x}_r") } else { format!("{}_l", n.strip_suffix("_r")?) };
        let (a, b) = (g[bone(n)?].t, g[bone(&other)?].t);
        (len(sub(a, b)) > 1e-4).then(|| (mul(add(a, b), 0.5), unit(sub(a, b))))
    })
}

/// What a rolled edge is said to be of until all of a piece's lames are made.
const EDGE: u32 = u32::MAX - 1;

/// Makes one plate over a body. `mat` and `trim`: the slots of its materials. `few`: a light one is made with it.
pub fn make(p: &PlateRecipe, f: &Figure, g: &[Trs], under: &[&Figure], over: &[[V3; 3]], (mat, trim): (u32, u32), few: bool) -> Result<Made, String> {
    if let Some(h) = &p.helm { return helmet(p, h, f, g, under, (mat, trim), few) }
    let mut axis = match &p.along[..] {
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
    let past = |l: &[f64]| (l.iter().fold(0f64, |m, x| m.max(x.abs())) + p.wing[0]) as f32 / long;
    let span = [from - past(&p.top) - 0.02, to + past(&p.low) + 0.02];
    let span = if ball { [span[0].max(0.), span[1].min(std::f32::consts::PI)] } else { span };
    // ---- the skin it goes over
    let on = super::wear::bones(f, &p.over)?;
    let mut tris: Vec<[V3; 3]> = over.to_vec();
    // And skin whose greatest share is another's while its own together are the most: in an armpit three bones of the back and the collar bone
    // share the half that is the trunk's. A plate takes its shape from the first, and only does not cut into the second.
    let (mut shared, mut others): (Vec<[V3; 3]>, Vec<[V3; 3]>) = Default::default();
    let mostly = |h: &super::Hang| { let own: f32 = h.iter().filter(|x| on[x.0 as usize].is_some()).map(|x| x.1).sum(); own > 0.5 };
    for u in under {
        let of = |v: u32| { let h = &u.skin[v as usize]; h.iter().max_by(|a, b| a.1.total_cmp(&b.1)).is_some_and(|x| x.1 > 0. && on[x.0 as usize].is_some()) };
        for t in u.mesh.tris() {
            let at = t.map(|v| u.mesh.positions[v as usize]);
            if t.iter().all(|v| of(*v)) { tris.push(at); continue }
            others.push(at);
            if t.iter().all(|v| of(*v) || mostly(&u.skin[*v as usize])) { shared.push(at) }
        }
    }
    if tris.is_empty() {
        return Err(format!("no skin hangs on {}", p.over.join(", ")));
    }
    let tree = Bvh::new(tris);
    // Of what lies round a trunk only: a limb's plate ends where the limb does.
    let trunk = !f.joints.iter().zip(&on).any(|(j, o)| o.is_some() && ["upperarm", "lowerarm", "hand", "thigh", "calf", "foot"].iter().any(|n| super::moved::plain(&j.name).starts_with(n)));
    let pits = f.joints.iter().zip(g).filter(|(j, _)| matches!(super::moved::plain(&j.name).as_str(), "upperarm_l" | "upperarm_r")).map(|(_, g)| g.t[2]).fold(f32::MAX, f32::min) - 0.045 * f.joints.iter().zip(g).find(|(j, _)| super::moved::plain(&j.name) == "head").map_or(1.6, |x| x.1.t[2]);
    let others = Some(Bvh::new(others)).filter(|s| trunk && !closed && !s.triangles().is_empty());
    let shared = Some(Bvh::new(shared)).filter(|s| trunk && !s.triangles().is_empty());
    // What goes all the way round a trunk or a neck ends before an arm: skin that goes with a limb its line does not run through
    // would leave it as that moves.
    let limb = closed.then(|| {
        let along: Vec<&str> = p.along.iter().map(|a| a.split([':', '+']).next().unwrap_or(a)).collect();
        let away: Vec<bool> = f.joints.iter().enumerate().map(|(j, b)| {
            let n = super::moved::plain(&b.name);
            on[j].is_none() && ["upperarm", "thigh"].iter().any(|l| n.starts_with(l)) && !along.iter().any(|a| *a == n)
        }).collect();
        let main = |h: &super::Hang| h.iter().max_by(|a, b| a.1.total_cmp(&b.1)).is_some_and(|x| x.1 > 0. && away[x.0 as usize]);
        Bvh::new(under.iter().flat_map(|u| u.mesh.tris().filter(|t| t.iter().all(|v| main(&u.skin[*v as usize]))).map(|t| t.map(|v| u.mesh.positions[v as usize]))).collect())
    }).filter(|t| !t.triangles().is_empty());
    let arms: Vec<V3> = f.joints.iter().enumerate().filter(|(j, b)| closed && on[*j].is_none() && super::moved::plain(&b.name).strip_prefix("upperarm").is_some_and(|x| x.len() < 3)).map(|(j, _)| g[j].t).collect();
    let step = |i: usize, n: usize| i as f32 / (n - 1) as f32;
    let measured = |axis: &Axis| {
        use rayon::prelude::*;
        let mut raw = vec![f32::NAN; ROUND * LONG];
        raw.par_iter_mut().enumerate().for_each(|(k, r)| {
            // From outside in: the outermost of what is there, about each point too, so that no ledge is between two.
            for (i, j) in [(-0.35, -0.35), (0.35, -0.35), (0.35, 0.35), (-0.35, 0.35)] {
                let (x, y) = (((k % ROUND) as f32 + i) / (ROUND - 1) as f32, ((k / ROUND) as f32 + j) / (LONG - 1) as f32);
                let (o, d) = axis.ray(face, (x * 2. - 1.) * half, span[0] + (span[1] - span[0]) * y);
                if let Some(h) = tree.ray(add(o, mul(d, REACH)), mul(d, -1.), REACH) { *r = r.max(REACH - h.t) }
            }
        });
        raw
    };
    // No faster round a bend than it can be without a fold, by the sheet as it is in the end: it spans hollows, so it stands further
    // out there than what is under it. The slowest turn of all is none.
    let mut turns = 0;
    let (field, mut edges, mean) = loop {
        let mut raw = measured(&axis);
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
        if let Some(limb) = &limb {
            for (k, r) in raw.iter().enumerate() {
                let (i, j) = (k % ROUND, k / ROUND);
                let t = span[0] + (span[1] - span[0]) * step(j, LONG);
                if t <= from || t > to || (t - from) / (to - from) < 0.35 { continue }
                let (o, d) = axis.ray(face, (step(i, ROUND) * 2. - 1.) * half, t);
                // Outermost there.
                let Some(h) = limb.ray(add(o, mul(d, REACH)), mul(d, -1.), REACH) else { continue };
                if !r.is_finite() || REACH - h.t > *r { edges.ends[1][i] = edges.ends[1][i].min(t - (span[1] - span[0]) / LONG as f32) }
            }
        }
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
        // Over what is shared it stands as far off as over the rest, in front of the armpits: higher up that is the shoulder's, and has a plate of its own.
        if let Some(shared) = &shared {
            for k in (0..raw.len()).filter(|k| !raw[*k].is_finite()) {
                let r = whole[k];
                let (o, d) = axis.ray(face, (step(k % ROUND, ROUND) * 2. - 1.) * half, span[0] + (span[1] - span[0]) * step(k / ROUND, LONG));
                if let Some(h) = shared.ray(add(o, mul(d, REACH)), mul(d, -1.), REACH) { if add(o, mul(d, REACH - h.t))[2] < pits { whole[k] = r.max(REACH - h.t) } }
            }
        }
        // Its sides end before they come to an arm's skin, which goes away from under them or into them.
        if let Some(others) = &others {
            for k in 0..raw.len() {
                let (i, j) = (k % ROUND, k / ROUND);
                let (s, t) = (step(i, ROUND) * 2. - 1., span[0] + (span[1] - span[0]) * step(j, LONG));
                if t < from || t > to || s.abs() < 0.75 { continue }
                let (o, d) = axis.ray(face, s * half, t);
                if others.nearest(add(o, mul(d, whole[k] + 0.006)), 0.005).is_some() {
                    let x = &mut edges.sides[usize::from(s > 0.)][j];
                    *x = x.min((s.abs() - 2.5 / ROUND as f32) * half);
                }
            }
        }
        let skin = whole.clone();
        // A sheet is beaten hollow, never dented: round the limb no part of it lies in. What hangs is straight down its length too.
        let mut r = whole;
        let k = ((p.stiff as f32 - 0.35) / 0.35).clamp(0., 1.);
        if k > 0. {
            for row in r.chunks_mut(ROUND) {
                let a = |i: i32| (i as f32 / (ROUND - 1) as f32 * 2. - 1.) * half;
                let new = if closed {
                    // Round and round, so that it has no beginning.
                    let n = ROUND as i32 - 1;
                    let l = tight(&(-n / 2..n + n / 2).map(a).collect::<Vec<_>>(), &(-n / 2..n + n / 2).map(|i| row[i.rem_euclid(n) as usize]).collect::<Vec<_>>());
                    (0..=n).map(|i| l[((i % n) + n / 2) as usize]).collect()
                } else { tight(&(0..ROUND as i32).map(a).collect::<Vec<_>>(), row) };
                row.iter_mut().zip(new).for_each(|(r, n)| *r += (n - *r) * k);
            }
            if p.hang {
                let on = |j: usize| { let t = span[0] + (span[1] - span[0]) * step(j, LONG); t >= from - 0.03 && t <= to + 0.03 };
                for i in 0..ROUND {
                    let mut hull: Vec<(f32, f32)> = Vec::new();
                    for j in (0..LONG).filter(|j| on(*j)) {
                        let q = (j as f32, r[j * ROUND + i]);
                        while let [.., a, b] = hull[..] { if (b.1 - a.1) * (q.0 - b.0) > (q.1 - b.1) * (b.0 - a.0) { break } hull.pop(); }
                        hull.push(q);
                    }
                    for w in hull.windows(2) { for j in w[0].0 as usize..=w[1].0 as usize { let x = (j as f32 - w[0].0) / (w[1].0 - w[0].0); let y = &mut r[j * ROUND + i]; *y = y.max(w[0].1 + (w[1].1 - w[0].1) * x) } }
                }
            }
        }
        // Taut over what is there: as stiff as asked.
        eased(&mut r, 2, None);
        let low = r.clone();
        if ball && !closed {
            // About a point what is flat gets farther off the more aslant it is looked at, and evened out by how far it is it would stand
            // off its middle as a bowl does. One by that is even all over it.
            let other = |r: &[f32]| r.iter().map(|x| -1. / x.max(1e-3)).collect::<Vec<f32>>();
            let mut q = other(&r);
            eased(&mut q, (p.stiff.clamp(0., 1.).powi(2) * 500.) as usize, Some(&other(&low)));
            r = q.iter().map(|x| -1. / x.min(-1e-3)).collect();
        } else { eased(&mut r, (p.stiff.clamp(0., 1.).powi(2) * 500.) as usize, Some(&low)) }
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
        if turns == 24 || !axis.folds(face, &field, &edges, [from, to], (p.out + p.thick + p.rim + p.bulge) as f32) { break (field, edges, mean) }
        axis.ease();
        turns += 1;
    };
    // A limb's plate ends where the other limb leaves it no room: a thigh's is open inside, high up, as it is worn. The other
    // may have one too, so each keeps to its half.
    if let Some(other) = (!closed).then(|| twin(p, f, under)).flatten() {
        let far = (p.out + p.thick + p.rim) as f32;
        for k in 0..ROUND * LONG {
            let (i, j) = (k % ROUND, k / ROUND);
            let (s, t) = (step(i, ROUND) * 2. - 1., span[0] + (span[1] - span[0]) * step(j, LONG));
            if s.abs() <= 0.3 { continue }
            let (o, d) = axis.ray(face, s * half, t);
            if other.nearest(add(o, mul(d, field.at(s * half, t) + far)), far + 0.003).is_none() { continue }
            let x = &mut edges.sides[usize::from(s > 0.)][j];
            *x = x.min((s.abs() - 1. / ROUND as f32) * half);
        }
    }
    // Two that hang side by side, one on each leg, meet in the middle and go no further.
    if let Some((mid, side)) = p.hang.then(|| middle(p, f, g)).flatten() {
        let far = (p.out + p.thick + p.rim) as f32;
        for k in 0..ROUND * LONG {
            let (i, j) = (k % ROUND, k / ROUND);
            let (s, t) = (step(i, ROUND) * 2. - 1., span[0] + (span[1] - span[0]) * step(j, LONG));
            if s.abs() <= 0.3 { continue }
            let (o, d) = axis.ray(face, s * half, t);
            if dot(sub(add(o, mul(d, field.at(s * half, t) + far)), mid), side) > 0.002 { continue }
            let x = &mut edges.sides[usize::from(s > 0.)][j];
            *x = x.min((s.abs() - 1. / ROUND as f32) * half);
        }
    }
    // A collar comes down from a neck onto shoulders, and ends short of where the arms begin, by the sheet as it is in the end.
    let (off, far, wing) = ((p.out + p.thick) as f32, (p.rim + p.flare[1].max(0.)) as f32, (span[1] - span[0]) / LONG as f32);
    // The broad plate of one lies nearly flat there: what its lower edge is let down goes out to the side.
    let short = if p.yoke > 0. { 0.020 } else { 0.015 };
    for (i, at) in (0..ROUND).flat_map(|i| arms.iter().map(move |a| (i, *a))) {
        let a = (step(i, ROUND) * 2. - 1.) * half;
        let mut neck = None;
        for j in 0..LONG {
            let t = span[0] + (span[1] - span[0]) * step(j, LONG);
            if t < from || t > to { continue }
            let r = field.at(a, t);
            let neck = *neck.get_or_insert(r);
            let (o, d) = axis.ray(face, a, t);
            // On a slope it stands off it by as much more, as its lames will.
            let steep = (field.at(a, t + 0.01) - field.at(a, t - 0.01)) / 0.02 / long;
            let far = off * (1. + steep * steep).sqrt().min(2.2) + far;
            let way = unit(sub(axis.ray(face, 0., (t + wing).min(span[1])).0, axis.ray(face, 0., (t - wing).max(span[0])).0));
            let u = sub(at, o);
            let past = dot(u, way);
            let u = sub(u, mul(way, past));
            // A belt goes round far below them, and something as wide as the shoulders from its start is no collar.
            if past.abs() > len(u) * 0.8 || neck > len(u) * 0.95 || dot(d, unit(u)) * (r + far) < len(u) - short { continue }
            edges.ends[1][i] = edges.ends[1][i].min(t - wing);
            break;
        }
    }
    edges.even(from, to);
    // ---- its lames
    let lames = (p.lames as usize).max(1);
    let (thick, out, bead) = (p.thick as f32, p.out as f32, p.rim as f32);
    let mut mesh = Mesh::default();
    let (mut few_of, mut laid) = (Vec::new(), 0f32);
    let (mut rim, mut large) = (Vec::new(), Vec::new());
    // The points of a foot and its shoe, where a plate goes over the toes: they say how each lame turns there.
    let foot: Vec<(usize, usize)> = if !p.over.iter().any(|b| b.starts_with("ball_")) { Vec::new() } else {
        let own: Vec<bool> = f.joints.iter().map(|j| ["foot_", "ball_", "toe"].iter().any(|n| super::moved::plain(&j.name).starts_with(n))).collect();
        under.iter().enumerate().flat_map(|(u, x)| { let own = &own; x.skin.iter().enumerate().filter(move |(_, w)| w.iter().map(|(j, k)| if own[*j as usize] { *k } else { 0. }).sum::<f32>() > 0.6).map(move |(v, _)| (u, v)) }).collect()
    };
    let mut outer = Vec::new();
    let mut frames = Vec::new();
    let mut through = (0f32, [0.; 3]);
    let mut strip = 0f32;
    // A band along its edges, beaten down by so much.
    let (band, sunk) = (p.border as f32, p.step as f32);
    const SLOPE: f32 = 0.0016;
    let [tall, reach, stand] = p.wing.map(|x| x as f32);
    // The side of it that looks away from the body has the wing.
    let away = match &axis { Axis::Line { .. } if tall > 0. => { let o = |a: f32| { let (o, d) = axis.ray(face, a, (from + to) / 2.); let v = add(o, d); v[0].abs() }; if o(1.2) >= o(-1.2) { 1. } else { -1. } } _ => 0. };
    // Lames that go all the way round, a gorget's, lap at the back and are pinned there: one end lies over the other.
    let lapped = closed && !ball && lames > 1;
    let yoke = if lames > 1 { p.yoke as f32 } else { 0. };
    let cap = if ball || from >= 0. { 0. } else { (p.cap as f32).to_radians() };
    for l in 0..lames {
        // Each reaches in under the one above it.
        let ends = |l: usize| if l == lames { 1. } else { l as f32 / if yoke > 0. { (lames - 1) as f32 / (1. - yoke) } else { lames as f32 } };
        let (v0, v1) = (ends(l) - if l > 0 { p.lap as f32 * (ends(l) - ends(l - 1)) } else { 0. }, ends(l + 1));
        // The share of it that is under there.
        let lap = (ends(l) - v0) / (v1 - v0);
        let last = l + 1 == lames;
        // As far round as it is itself: a collar's broad plate goes round twice what its narrow ones do, and what is drawn on it by the
        // mean of them all would be twice as wide there as it is high.
        let mean = match &axis { Axis::Line { .. } if lames > 1 => (0..32).map(|i| field.at((i as f32 / 31. * 2. - 1.) * half, from + (to - from) * (v0 + v1) / 2.)).sum::<f32>() / 32. + out, _ => mean };
        let size = match &axis { Axis::Line { .. } => (to - from) * (v1 - v0) * long, Axis::Ball { .. } => (to - from) * (v1 - v0) * mean };
        // What keeps to its edge keeps its breadth, whatever the width there: a border, corners.
        let keep = |d0: f32, w0: f32, w: f32| -> f32 { let k = (band + SLOPE * 2.).min(w0 * 0.45).min(w * 0.45); if d0 <= k { d0 } else { k + (d0 - k) * (w - k) / (w0 - k).max(1e-6) } };
        let half0 = half * mean;
        // Where its two sides meet it is as near to its axis as it gets anywhere: a cuff's at its waist, where they would run into each other
        // if they were kept apart by how wide it is as a whole.
        let meet = if closed && !ball { (0..16).flat_map(|i| [-half, half].map(|a| (a, i))).map(|(a, i)| field.at(a, from + (to - from) * (v0 + (v1 - v0) * i as f32 / 15.)) + out).filter(|r| r.is_finite()).fold(mean, f32::min).max(mean * 0.4) } else { mean };
        // No deeper than a fifth of how far apart they are: on a finger's scale they would be crumpled foil.
        let flute = (p.flute as f32).min(half0 * 2. / p.flutes.max(1) as f32 * 0.2);
        // One with a wing is waisted between its cop and that, and each half of it keeps its border.
        let fan = |s: f32| if away != 0. { ease((s * away - 0.34) / 0.58) } else { 0. };
        // The plane that leaf lies in: how far out its middle is, how that changes down it, and where that is.
        let at_leaf = away * (0.80 * half).min(1.5);
        let leaf = if away == 0. { [0f32; 3] } else {
            let (mid, d) = (from + (to - from) * (v0 + v1) / 2., (to - from) * (v1 - v0) * 0.42);
            let r = [-1f32, -0.5, 0., 0.5, 1.].map(|k| field.at(at_leaf, mid + d * k));
            let slope = (2. * (r[4] - r[0]) + r[3] - r[1]) / (5. * d);
            let c = r.iter().sum::<f32>() / 5.;
            // Clear of all of them.
            [c + r.iter().zip([-1f32, -0.5, 0., 0.5, 1.]).map(|(r, k)| r - c - slope * d * k).fold(0., f32::max), slope, mid]
        };
        let full = 0.5f32.ln() / (p.full as f32).clamp(0.05, 0.95).ln();
        // `on`: where on its outline that is. The waist is told by it: by `s` alone, whose lines draw in at the rounded corners, the sheet
        // would lie over its own edge wherever that runs aslant, and the roll there turn inside out. The wing begins by it too, and is all there by `s`.
        let tall_at = |s: f32, on: f32| if away != 0. { size * (1. - 0.22 * ease(on / 0.62)) + 2. * tall * fan(s.signum() * (on + (s.abs() - on) * ease((s.abs() - 0.34) / 0.4))) } else { size };
        // `plain`: without the step of its border, which is a game's pictures'.
        let shape = |s: f32, v: f32, plain: bool| -> (V3, f32) {
            let wing = fan(s);
            let laid = |high: f32| -> (f32, f32, f32, f32, f32) {
                let v = if away != 0. { let d = v * size; (if v < 0.5 { keep(d, size / 2., high / 2.) } else { high - keep(size - d, size / 2., high / 2.) }) / high } else { v };
                let whole = v0 + (v1 - v0) * v;
                let wide = if p.wide.is_empty() { 1. } else { read(&p.wide, whole) };
                let t0 = from + (to - from) * whole;
                // Its corners rounded off.
                let wide = wide + (1. - wide).max(0.) * wing;
                let c = if s * away > 0. { (high * 0.46).max(p.round as f32) } else { (p.round as f32).min(high * 0.5) }.max(1e-6);
                let near = |d: f32| if d < c { let x = 1. - d / c; c * (1. - (1. - x * x).max(0.).sqrt()) } else { 0. };
                let cut = if ball && from <= 1e-3 && l == 0 { near((1. - v) * size) } else { near(v * high) + near((1. - v) * high) + if s * away > 0. { tall * 0.30 * (-((v - 0.5) / 0.16).powi(2)).exp() } else { 0. } };
                let shut = if closed { bead * 1.9 / meet.max(0.01) / if ball { t0.sin().max(0.3) } else { 1. } } else { 0. };
                let shut = if !lapped { shut } else if s > 0. { -0.011 / mean.max(0.02) } else { shut * 0.4 };
                let all = ((half - shut) * wide).max(half * 0.05);
                let most = (all - cut / mean.max(0.02)).max(half * 0.05);
                // How far in from its side, metres, and round it.
                let side = keep((1. - s.abs()) * half0, half0, most * mean);
                let a = s.signum() * (most - side / mean).max(0.);
                // Where on its outline that is, told by the angle: by `s`, whose lines draw in at a rounded corner, a sheet whose edge runs
                // aslant would turn over there.
                (v, whole, a, (a.abs() / all).min(1.), side)
            };
            let mut high = tall_at(s, s.abs());
            if away != 0. { for _ in 0..2 { high = tall_at(s, laid(high).3) } }
            let (v, whole, a, on, side) = laid(high);
            let on = if wing > 0. { s.abs() } else { on };
            let a = a + away * wing * reach / mean.max(0.02);
            let whole_way = to - from;
            let (from, to) = edges.along(a.clamp(-half, half));
            // A collar cut short at a shoulder hangs down there by as much less.
            let left = if closed { ((to - from) / whole_way).clamp(0., 1.) } else { 1. };
            // The broad plate of one lies flat there: a little further down is far out over the arm.
            let left = if yoke > 0. { (1. - (1. - left) / (yoke * 0.6)).max(0.) } else { left };
            // The ends of the whole follow their outline; the joints between lames the mean of the two.
            let (top, low) = (read(&p.top, on) / if ball { mean } else { long }, read(&p.low, on) / if ball { mean } else { long });
            // A small point in the middle of each lame's lower edge, as a file leaves it.
            let cusp = if p.cusp > 0. { p.cusp as f32 * (1. - s.abs() * half0 / 0.035).max(0.).powf(1.5) / if ball { mean } else { long } * v * if last { 0. } else { 1. } } else { 0. };
            let fan = (v - 0.5) * (high - size) / long;
            // What a shoulder takes of a collar it takes of the broad plate that rests on it, and of the narrow ones above only what that lacks.
            let (to, give) = if yoke > 0. {
                let c = (whole_way - (to - from)).max(0.);
                // As much of it as leaves it still going down all the way: more, and it would turn back up under itself.
                let own = c.min((whole_way - c) * yoke / (1.5 - yoke));
                let x = ((whole - (1. - yoke)) / yoke).clamp(0., 1.);
                (from + whole_way - (c - own), own * x * x * (2. - x))
            } else { (to, 0.) };
            let t = from + (to - from) * whole - give - top * (1. - whole) + low * left * whole + cusp + fan;
            let a = if wing > 0. { a } else { a * edges.round(a, t) };
            // Its upper end is of a ball about the joint there: how far round that this is.
            let about = if cap > 0. && t < 0. { cap * (t / from).min(1.) } else { 0. };
            let t = if cap > 0. { t.max(0.) } else { t };
            // And narrower the further round, or its corners would stand out beside a finger that is bent.
            let a = a * (1. - 0.38 * ease(about / cap.max(1e-6)));
            let (o, d) = axis.ray(face, a, t);
            let inner = a.clamp(-half, half);
            let mut r = field.at(inner, t);
            // Where the skin slopes, straight out is not as far off it.
            let e = 0.01;
            let (da, dt) = ((field.at(inner + e, t) - field.at(inner - e, t)) / (2. * e) / r.max(0.01), (field.at(inner, t + e) - field.at(inner, t - e)) / (2. * e) / if ball { r.max(0.01) } else { long });
            r += (out + thick) * (1. + da * da + dt * dt).sqrt().min(2.2) + if p.flutes > 0 { flute } else { 0. };
            // Out at its lower edge, over the next one.
            if lames > 1 { r += v * thick * 1.8 }
            if lapped && s > 0. { r += (thick + bead * 1.4) * ease(((a - half) * mean + 0.022) / 0.013) }
            // Its ends turned out.
            // Over a length that lets it: a cuff opens as a bell does, not as a dish.
            let open = |by: f64, x: f32| -> f32 { let e = (by.abs() as f32 * 3.4 / long).clamp(0.3, 1.); by as f32 * (1. - x / e).max(0.).powi(2) };
            r += open(p.flare[0], whole) + open(p.flare[1], 1. - whole) * left.sqrt();
            // Round as a ball about a joint, towards that end.
            for (by, x) in [(p.dome[0], whole), (p.dome[1], 1. - whole)] { r += by as f32 * (1. - (x / 0.55).powi(2)).max(0.) * (1. - 0.7 * ease(s.abs())) }
            // A swell, fullest where it is said to be.
            r += p.bulge as f32 * (std::f32::consts::PI * whole.clamp(0., 1.).powf(full)).sin().max(0.).powf(1.4) * (1. - 0.7 * ease(s.abs()));
            // A ridge down its middle, and flutes that spread from its lower end.
            r += p.keel as f32 * (1. - s.abs() / 0.5).max(0.).powf(1.35) * ease(whole * 5.).min(1.);
            if p.flutes > 0 { r += flute * ((s * p.flutes as f32 * std::f32::consts::PI).cos().abs().powf(0.6) - 1.) * ease(whole * 4.) * ease((1. - s.abs()) * 6.) * ease((1. - v) * high / (band + 0.016)) }
            // What is under the lame above lies as low as its flutes do, or they would come through that one's edge.
            if p.flutes > 0 && l > 0 { r -= flute * 1.2 * (1. - ease((v - lap) * high / 0.014)) }
            if wing > 0. {
                // It leaves the limb as a flat leaf of its own, whatever the limb does under it, stands off it, and has a crease that
                // runs out to where its two lobes meet.
                let swell = p.bulge as f32 * 0.5 * (std::f32::consts::PI * v).sin().max(0.);
                let on = (leaf[0] + leaf[1] * (t - leaf[2]) + out + thick + swell) / (a - at_leaf).abs().min(0.95).cos();
                r += (on - r) * ease((s * away - 0.36) / 0.44) + stand * wing - tall * 0.20 * wing * (1. - (v - 0.5).abs() / 0.5).max(0.).powf(1.6);
            }
            if band > 0. && !plain {
                let mut d = side;
                if l == 0 && !(ball && from <= 1e-3) { d = d.min(v * high) }
                if last || lames > 1 { d = d.min((1. - v) * high) }
                r -= sunk * (1. - ease((d - band) / SLOPE));
            }
            if about > 0. {
                let t = -r * about.sin() / long;
                return (add(axis.ray(face, a, t).0, mul(d, r * about.cos())), t);
            }
            (add(o, mul(d, r)), t)
        };
        let surface = |s: f32, v: f32| shape(s, v, false);
        // As fine as its size asks for, a point down its middle.
        let far = |pts: Vec<V3>| pts.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
        let across = far((0..=24).map(|i| surface(i as f32 / 12. - 1., 0.5).0).collect());
        let down = far((0..=12).map(|i| surface(0., i as f32 / 12.).0).collect());
        let fine = p.fine as f32;
        let pole = ball && from <= 1e-3 && l == 0;
        // Closer together at the ends, where its corners are, and with a line at each side of a border's step.
        let c = (p.round as f32).min(size * 0.5);
        let corner = [0.04, 0.11, 0.21, 0.34, 0.5, 0.72, 1.].map(|k| k * c);
        let steps = if band > 0. { vec![band, band + SLOPE * 0.5, band + SLOPE] } else { Vec::new() };
        let sides = |long: f32, ends: [bool; 2]| -> Vec<f32> {
            let mut m = Vec::new();
            for x in steps.iter().chain(&corner) {
                if ends[0] { m.push(*x) }
                if ends[1] { m.push(long - x) }
            }
            if away != 0. { m.push(long / 2.) }
            m
        };
        let v = forge::steps(size, fine.max(down / 120.), &sides(size, [!pole, true]));
        let halfway = forge::steps(half0, fine.max(across / 160.).min(half0 / (p.flutes.max(1) as f32 * 3.)) * (half0 / (across / 2.).max(1e-4)).min(1.2), &steps.iter().map(|x| half0 - x).collect::<Vec<_>>());
        let s: Vec<f32> = halfway.iter().rev().map(|x| -x).chain(halfway.iter().skip(1).copied()).collect();
        // What is through it: on out from there one comes out of the skin, by a face that looks the same way.
        for y in &v { for x in s.iter().step_by(2) {
            let (p, t) = surface(*x, *y);
            if p.iter().any(|x| !x.is_finite()) { return Err("its shape cannot be worked out: check along=, face= and reach=".into()) }
            // The ball of a joint is inside the limb on its other side.
            if cap > 0. && t < 0. { continue }
            let d = unit(sub(p, axis.ray(face, 0., t).0));
            let Some(h) = tree.ray(p, d, 0.05) else { continue };
            let [a, b, c] = tree.triangles()[h.tri as usize];
            if h.t > through.0 && dot(cross(sub(b, a), sub(c, a)), d) > 0. { through = (h.t, p) }
        } }
        // ---- holes, and rivets along its upper edge, or down the sides of lames that slide
        let holes = if l == 0 && lames == 1 { p.holes.iter().map(|h| h.map(|x| x as f32)).map(|[x, y, a, b]| forge::round([x, y], a, b, ((a * half0).max(b * size) / 0.0016).clamp(12., 48.) as usize)).collect() } else { Vec::new() };
        let mut rivets = Vec::new();
        if p.rivets > 0 {
            let r = (bead * 1.15).clamp(0.0018, 0.0045).min(size * 0.12);
            let many = p.rivets as usize;
            let inset = if band > 0. { band * 0.5 } else { (bead * 2. + r * 2.).min(size * 0.3) };
            let y = if l == 0 { inset / size } else { (lap + inset / size).min(0.6) };
            let head = rivet(&p.head);
            for i in usize::from(lapped)..many {
                let x = if many > 1 { i as f32 / (many - 1) as f32 * 2. - 1. } else { 0. };
                rivets.push(([x * (1. - (inset + r * 0.5) * 1.6 / half0), y], r, head));
            }
        }
        let first = l == 0;
        // ---- what it turns about when it hangs
        let on = |s: f32, v: f32| surface(s, v).0;
        let inner: Vec<V3> = (0..45).map(|i| { let (s, v) = ((i % 9) as f32 / 4. - 1., (i / 9) as f32 / 4.); let (q, t) = surface(s * 0.97, v * 0.97 + 0.015); sub(q, mul(unit(sub(q, axis.ray(face, 0., t).0)), thick)) }).collect();
        let skin = inner.iter().filter(|_| !foot.is_empty()).map(|q| {
            let (u, v) = foot.iter().min_by(|(a, v), (b, w)| len(sub(under[*a].mesh.positions[*v], *q)).total_cmp(&len(sub(under[*b].mesh.positions[*w], *q)))).copied().unwrap_or_default();
            under[u].skin[v].iter().copied().filter(|w| w.1 > 0.).collect()
        }).collect();
        frames.push(super::harness::Frame {
            off: out,
            top: [on(-0.8, 0.02), on(0.8, 0.02)], sides: [on(-0.96, 0.35), on(0.96, 0.35)], low: on(0., 1.),
            inner, skin,
            rows: (0..9).map(|i| { let v = i as f32 / 8.; let (m, t) = surface(0., v); [axis.ray(face, 0., t).0, on(-0.93, v), m, on(0.93, v)] }).collect(),
            over: { let [w, h] = super::slip::OVER; (0..w * h).map(|k| { let (q, t) = surface((k % w) as f32 / (w - 1) as f32 * 2. - 1., (k / w) as f32 / (h - 1) as f32); sub(q, mul(unit(sub(q, axis.ray(face, 0., t).0)), thick)) }).collect() },
            under: { let [w, h] = super::slip::UNDER; (0..w * h).map(|k| {
                    let (q, t) = surface((k % w) as f32 / (w - 1) as f32 * 2. - 1., (k / w) as f32 / (h - 1) as f32);
                    // Between two places a flute may stand higher than at either.
                    if p.flutes > 0 && l > 0 { add(q, mul(unit(sub(q, axis.ray(face, 0., t).0)), flute * 0.8)) } else { q }
                })
                // Its rivets too go under the one above as it swings.
                .chain(rivets.iter().map(|([x, y], r, _)| { let (q, t) = surface(*x, *y); add(q, mul(unit(sub(q, axis.ray(face, 0., t).0)), r * 0.8)) })).collect() },
        });
        let ball_at = match &axis { Axis::Ball { at, up } => Some((*at, *up)), Axis::Line { .. } => None };
        let sheet = forge::Sheet {
            surface: &surface, across: s, down: v, holes, ball: ball_at, two: p.arc > 200., turn: ball_at.is_none(), pole, ends: [first, last], lap,
            thick, roll: bead, inner: bead * 0.5, roped: p.roped as f32, number: l as f32 + 1., mat, trim, edge: EDGE, rivets, plain: false, shown: !few, ways: Vec::new(),
        };
        let one = sheet.work(&mut strip, &mut rim)?;
        large.push((0..one.mesh.faces()).map(|f| one.mesh.face_area(f)).sum::<f32>());
        outer.extend(one.outer);
        mesh.append(&one.mesh);
        if few {
            let bare = |s: f32, v: f32| shape(s, v, true);
            let off = lighter::off(across, down).min(thick * 0.6);
            few_of.push((sheet.light(&bare, off).work(&mut laid, &mut Vec::new())?.mesh, off));
        }
    }
    // From the last up: each keeps clear of the one that lies under it.
    let mut light = Mesh::default();
    let mut thin: Vec<Mesh> = Vec::new();
    for (m, off) in few_of.iter().rev() { let one = lighter::sheet(m, *off, thick, thin.last()); thin.push(one) }
    thin.iter().rev().for_each(|m| light.append(m));
    // Where blows land: on what stands out of a body and looks up or ahead. A shoulder, a knee and a fist take them, a hollow and the back few.
    let up = super::smooth_normals(&mesh);
    let base = p.name.strip_suffix("_l").or(p.name.strip_suffix("_r")).unwrap_or(&p.name);
    let takes = match base { "pauldron" | "poleyn" | "couter" | "gauntlet" | "besagew" => 1f32, "backplate" | "gorget_back" | "gorget_neck" => 0.3, _ => 0.6 };
    mesh.set_layer("mark:struck", relay_mesh::Domain::Point, relay_mesh::Data::F32(std::sync::Arc::new(up.iter().map(|n| takes * ease((0.35 - n[1] * 0.5 + n[2] * 0.7).clamp(0., 1.))).collect())));
    // Of a piece in lames only the great one and the outermost have their edge of the other metal: where all have, none stands out.
    let great = (0..lames).max_by(|a, b| large[*a].total_cmp(&large[*b]).then(b.cmp(a))).unwrap_or(0);
    // Of a collar that is its upper edge.
    let seen = if lapped && yoke == 0. { 1 } else { lames };
    for m in [&mut mesh, &mut light] {
        let (Some(of), Some(l)) = (m.u32s("mat"), m.u32s(crate::tex::bake::LEAF)) else { continue };
        let of: Vec<u32> = of.iter().zip(l).map(|(k, l)| if *k != EDGE { *k } else if p.every || *l as usize == great + 1 || *l as usize == seen { trim } else { mat }).collect();
        m.set_layer("mat", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(of)));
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
    Ok(Made { mesh, light: few.then_some(light), lames: table, rim, outer, through, frames })
}

pub use forge::HANG;

/// A plate of a helmet, fitted to the head that wears it.
fn helmet(p: &PlateRecipe, (kind, plate, open): &(String, String, f64), f: &Figure, g: &[Trs], under: &[&Figure], (mat, trim): (u32, u32), few: bool) -> Result<Made, String> {
    use crate::forge::helm;
    let head = super::make::bone(f, "head")?;
    let on: Vec<usize> = (0..f.joints.len()).filter(|j| { let mut at = Some(*j); while let Some(k) = at { if k == head { return true } at = f.joints[k].parent } false }).collect();
    let u = under.first().ok_or("a helmet needs a head")?;
    let pts: Vec<V3> = u.skin.iter().zip(u.mesh.positions.iter()).filter(|(h, _)| on.contains(&(h[0].0 as usize)) && h[0].1 > 0.5).map(|x| *x.1).collect();
    let skull = helm::Skull::of(&pts, g[head].t)?;
    let ask = helm::Ask {
        kind, plate, open: *open as f32, thick: p.thick as f32, roll: p.rim as f32, roped: p.roped as f32, border: p.border as f32, step: p.step as f32, rivets: p.rivets,
        head: rivet(&p.head), fine: p.fine as f32, mat, trim, few,
    };
    let made = helm::make(&ask, &skull)?;
    // What comes through it, a brow or a chin that is far from the usual.
    let tree = Bvh::new(made.outer.clone());
    let through = pts.iter().filter_map(|q| {
        let d = sub(*q, skull.at);
        let h = tree.ray(skull.at, unit(d), len(d))?;
        Some((len(d) - h.t, *q))
    }).fold((0f32, [0.; 3]), |a, b| if b.0 > a.0 { b } else { a });
    Ok(Made { mesh: made.mesh, light: made.light, lames: vec![vec![(head as u16, 1.)]], rim: made.rim, outer: made.outer, through, frames: vec![made.frame] })
}

fn rivet(name: &str) -> forge::Head { match name { "rose" => forge::Head::Rose, "flat" => forge::Head::Flat, _ => forge::Head::Dome } }

/// How many steps there are from one lame to the next one a strap goes to, and how many lames there may be.
const SHARES: usize = 512;
const LAMES: usize = 128;

/// The number of a point that goes with two lames, as leather between them does: `share` of it with the second.
pub fn between(a: f32, b: f32, share: f32) -> f32 {
    match (share * SHARES as f32).round() as usize { 0 => a, SHARES => b, s => a + b * LAMES as f32 + (s * LAMES * LAMES) as f32 }
}

/// What each point of a plate hangs on, by its lame.
pub fn held(of: &[f32], lames: &[Vec<(u16, f32)>]) -> Vec<Vec<(u16, f32)>> {
    let one = |n: usize| &lames[n.clamp(1, lames.len()) - 1];
    of.iter().map(|n| {
        let n = n.round() as usize;
        if n < LAMES { return one(n).clone() }
        let share = (n / (LAMES * LAMES)) as f32 / SHARES as f32;
        let mut out: Vec<(u16, f32)> = one(n % LAMES).iter().map(|h| (h.0, h.1 * (1. - share))).collect();
        for h in one(n / LAMES % LAMES) { match out.iter_mut().find(|o| o.0 == h.0) { Some(o) => o.1 += h.1 * share, None => out.push((h.0, h.1 * share)) } }
        out
    }).collect()
}

//! A built asset as a body: its convex pieces, its weight from the stuff it is made of, and where
//! that weight has its middle.

use super::m::*;
use super::shape::{lumps, pieces, Convex};
use super::stuff::{self, Stuff, UNKNOWN};
use super::world::{Bonds, Body, Heft};
use crate::cache::Key;
use crate::engine::Built;
use relay_mesh::Mesh;
use std::sync::{Arc, Mutex};

#[derive(Debug)]
pub struct Thing {
    pub name: String,
    pub shapes: Vec<Convex>,
    /// Which broken piece each shape is of; empty for what does not break.
    pub piece: Vec<u32>,
    pub own: Vec<Heft>,
    /// The pieces themselves, with their materials and where each has its middle.
    pub looks: Vec<(Mesh, Vec<String>, V)>,
    pub heft: Heft,
    pub volume: f64,
    /// The stuff most of its weight is of, and what grips and springs as the whole of it does.
    pub stuff: Stuff,
    /// Materials whose name says no stuff.
    pub unknown: Vec<String>,
    pub lo: V,
    pub hi: V,
}

/// How a caller changes what a thing is taken to be.
#[derive(Debug, Clone, Default, PartialEq, serde::Serialize)]
pub struct Made {
    /// Kilograms, whatever it is made of.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub mass: Option<f64>,
    /// The stuff of all of it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub of: Option<String>,
}

/// What a mesh weighs, by its own triangles: closed lumps by what they hold, open ones as sheets.
pub fn weigh(m: &Mesh, mats: &[String], all: Option<Stuff>, or: Option<Stuff>) -> (Heft, f64, Vec<(String, f64)>) {
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let slot = m.u32s("mat");
    // Its materials are by face, and its faces are all triangles once it is finished.
    let of = |t: usize| slot.filter(|s| s.len() == tris.len()).and_then(|s| mats.get(s[t] as usize)).or(mats.first()).map_or("", String::as_str);
    let mut heft = Heft::NONE;
    let mut volume = 0.;
    let mut by: Vec<(String, f64)> = Vec::new();
    for l in lumps(&tris, m.u32s("part").filter(|p| p.len() == tris.len()), &m.positions) {
        let p = |t: usize| tris[t].map(|v| wide(m.positions[v as usize]));
        // The stuff most of its skin is of.
        let mut area: Vec<(&str, f64)> = Vec::new();
        let (mut sum, mut side) = (0., O);
        for &t in &l {
            let [a, b, c] = p(t);
            let n = mul(cross(sub(b, a), sub(c, a)), 0.5);
            sum += len(n);
            side = add(side, n);
            match area.iter_mut().find(|x| x.0 == of(t)) { Some(x) => x.1 += len(n), None => area.push((of(t), len(n))) }
        }
        if sum <= 0. { continue }
        let mat = area.iter().fold(("", -1.), |b, a| if a.1 > b.1 { *a } else { b }).0;
        let s = all.or_else(|| stuff::of(mat)).or(or).unwrap_or(UNKNOWN);
        let o = p(l[0])[0];
        let (mut v, mut at, mut cov) = (0., O, [[0.; 3]; 3]);
        for &t in &l {
            let q = p(t).map(|x| sub(x, o));
            let d = dot(q[0], cross(q[1], q[2]));
            v += d / 6.;
            let s = add(add(q[0], q[1]), q[2]);
            at = mad(at, s, d / 24.);
            for i in 0..3 { for j in 0..3 { cov[i][j] += d / 120. * (q[0][i] * q[0][j] + q[1][i] * q[1][j] + q[2][i] * q[2][j] + s[i] * s[j]) } }
        }
        let closed = len(side) < 1e-3 * sum && v > sum * 1e-5;
        let (mass, at, cov) = if closed {
            volume += v;
            (v * s.density, mul(at, 1. / v), cov.map(|r| mul(r, s.density)))
        } else {
            // A sheet, as thick as such sheets are.
            let k = s.density * s.thick;
            let (mut at, mut cov) = (O, [[0.; 3]; 3]);
            for &t in &l {
                let q = p(t).map(|x| sub(x, o));
                let a = len(cross(sub(q[1], q[0]), sub(q[2], q[0]))) / 2.;
                let s = add(add(q[0], q[1]), q[2]);
                at = mad(at, s, a / 3.);
                for i in 0..3 { for j in 0..3 { cov[i][j] += k * a / 12. * (q[0][i] * q[0][j] + q[1][i] * q[1][j] + q[2][i] * q[2][j] + s[i] * s[j]) } }
            }
            volume += sum * s.thick;
            (sum * k, mul(at, 1. / sum), cov)
        };
        if !(mass > 0. && mass.is_finite()) { continue }
        // About its own middle.
        let c: M = std::array::from_fn(|i| std::array::from_fn(|j| cov[i][j] - mass * at[i] * at[j]));
        let tr = c[0][0] + c[1][1] + c[2][2];
        let inertia = std::array::from_fn(|i| std::array::from_fn(|j| if i == j { tr - c[i][j] } else { -c[i][j] }));
        heft = heft.with(&Heft { mass, at: add(at, o), inertia });
        let name = if all.is_none() && or.is_none() && stuff::of(mat).is_none() { format!("?{mat}") } else { s.name.to_string() };
        match by.iter_mut().find(|x| x.0 == name) { Some(x) => x.1 += mass, None => by.push((name, mass)) }
    }
    by.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
    (heft, volume, by)
}

fn shapes_of(m: &Mesh, most: usize) -> Vec<Convex> {
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let l = lumps(&tris, m.u32s("part").filter(|p| p.len() == tris.len()), &m.positions);
    pieces(l.into_iter().map(|l| l.into_iter().map(|t| tris[t].map(|v| wide(m.positions[v as usize]))).collect()).collect(), most)
}

/// Never so light or so thin about any way that it cannot be simulated.
fn sound(mut h: Heft, lo: V, hi: V) -> Heft {
    let size = len(sub(hi, lo)).max(1e-3);
    if h.mass < 1e-5 || !h.mass.is_finite() { h = Heft { mass: 1e-3, at: mul(add(lo, hi), 0.5), inertia: [[0.; 3]; 3] } }
    let least = h.mass * (size * 0.05).powi(2);
    (0..3).for_each(|k| h.inertia[k][k] = h.inertia[k][k].max(0.) + least * 0.2);
    h
}

impl Thing {
    pub fn new(name: &str, m: &Mesh, mats: &[String], made: &Made, most: usize) -> Thing {
        let all = made.of.as_deref().and_then(stuff::named);
        let shapes = shapes_of(m, most);
        let (heft, volume, by) = weigh(m, mats, all, None);
        Thing::with(name, shapes, Vec::new(), Vec::new(), heft, volume, &by, made)
    }

    #[allow(clippy::too_many_arguments)]
    fn with(name: &str, shapes: Vec<Convex>, piece: Vec<u32>, own: Vec<Heft>, heft: Heft, volume: f64, by: &[(String, f64)], made: &Made) -> Thing {
        let (lo, hi) = shapes.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), s| (std::array::from_fn(|k| l[k].min(s.lo[k])), std::array::from_fn(|k| h[k].max(s.hi[k]))));
        let (lo, hi) = if shapes.is_empty() { (O, O) } else { (lo, hi) };
        let mut heft = sound(heft, lo, hi);
        let mut own: Vec<Heft> = own.into_iter().map(|h| sound(h, lo, hi)).collect();
        if let Some(mass) = made.mass.filter(|m| *m > 0. && m.is_finite()) {
            let k = mass / heft.mass;
            for h in own.iter_mut().chain([&mut heft]) { h.mass *= k; h.inertia = h.inertia.map(|r| mul(r, k)) }
        }
        let first = by.first().map_or("", |b| b.0.as_str());
        Thing {
            name: name.into(), shapes, piece, own, looks: Vec::new(), volume, lo, hi, heft,
            stuff: stuff::named(first).unwrap_or(UNKNOWN),
            unknown: by.iter().filter_map(|b| b.0.strip_prefix('?')).filter(|n| !n.is_empty()).map(str::to_string).collect(),
        }
    }

    /// An asset as built, whole.
    pub fn of(b: &Built, made: &Made) -> Arc<Thing> {
        keep(b, made, false, || Thing::new(&b.finished.name, &b.finished.mesh, &b.finished.mats, made, 32))
    }

    /// An asset as the pieces `shatter()` makes of it, still together; or as the parts it was made
    /// of, its planks and hoops.
    pub fn broken(b: &Built, made: &Made) -> Arc<Thing> {
        use rayon::prelude::*;
        keep(b, made, true, || {
            let all = made.of.as_deref().and_then(stuff::named);
            let looks: Vec<(Mesh, Vec<String>, V)> = if b.pieces.is_empty() { parts(&b.finished.mesh, &b.finished.mats) } else {
                b.pieces.iter().map(|(p, at)| (p.finished.mesh.clone(), p.finished.mats.clone(), wide(*at))).collect()
            };
            // The faces of a break are of the stuff that broke.
            let whole = weigh(&b.finished.mesh, &b.finished.mats, all, None).2.first().and_then(|w| stuff::named(&w.0));
            let each: Vec<_> = looks.par_iter().map(|(m, mats, at)| {
                let by = Pose::new(*at, STILL);
                let shapes: Vec<Convex> = shapes_of(m, 4).iter().map(|s| s.moved(&by)).collect();
                let (h, v, m) = weigh(m, mats, all, whole);
                (shapes, Heft { at: add(h.at, by.x), ..h }, v, m)
            }).collect();
            let (mut shapes, mut piece, mut own, mut volume, mut by) = (Vec::new(), Vec::new(), Vec::new(), 0., Vec::<(String, f64)>::new());
            for (i, (s, h, v, m)) in each.into_iter().enumerate() {
                piece.extend(s.iter().map(|_| i as u32));
                shapes.extend(s);
                own.push(h);
                volume += v;
                for (n, w) in m { match by.iter_mut().find(|x| x.0 == n) { Some(x) => x.1 += w, None => by.push((n, w)) } }
            }
            by.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
            let heft = own.iter().fold(Heft::NONE, |h, o| h.with(o));
            Thing { looks, ..Thing::with(&b.finished.name, shapes, piece, own, heft, volume, &by, made) }
        })
    }

    /// A body of it, standing at `at` as the asset would.
    pub fn body(&self, name: &str, at: Pose) -> Body {
        let mut b = Body::new(name, self.shapes.clone(), &self.heft, at);
        (b.friction, b.bounce) = (self.stuff.friction, self.stuff.bounce);
        let size = sub(self.hi, self.lo);
        // Round things of any size are stopped alike.
        b.roll = self.stuff.roll * size.iter().fold(f64::MAX, |a, b| a.min(*b)) / 2.;
        b
    }

    /// The same, held together until a fall at `breaks` metres a second.
    pub fn breakable(&self, name: &str, at: Pose, breaks: f64) -> Body {
        let mut b = self.body(name, at);
        if self.own.len() > 1 {
            let c = self.heft.at;
            let own: Vec<Heft> = self.own.iter().map(|h| Heft { at: sub(h.at, c), ..*h }).collect();
            b.bonds = Some(Arc::new(Bonds { piece: self.piece.clone(), held: bonds(&b.shapes, &self.piece, &own), own, breaks }));
        }
        b
    }
}

/// An asset's own parts, each with its middle at nothing: what is small goes with the larger one it
/// is on, a nail with its plank.
fn parts(m: &Mesh, mats: &[String]) -> Vec<(Mesh, Vec<String>, V)> {
    const MOST: usize = 160;
    let tris: Vec<[u32; 3]> = m.tris().collect();
    if m.faces() != tris.len() { return Vec::new() }
    let p = |t: usize| tris[t].map(|v| wide(m.positions[v as usize]));
    let mut all: Vec<(f64, V, V, Vec<usize>)> = lumps(&tris, m.u32s("part"), &m.positions).into_iter().map(|l| {
        let (lo, hi) = l.iter().flat_map(|t| p(*t)).fold(([f64::MAX; 3], [f64::MIN; 3]), |(a, b), q| (std::array::from_fn(|k| a[k].min(q[k])), std::array::from_fn(|k| b[k].max(q[k]))));
        (len(sub(hi, lo)), lo, hi, l)
    }).collect();
    all.sort_by(|a, b| b.0.total_cmp(&a.0).then(a.3[0].cmp(&b.3[0])));
    let size = all.first().map_or(0., |a| a.0);
    let mut out: Vec<(f64, V, V, Vec<usize>)> = Vec::new();
    for l in all {
        // How far apart the two boxes are, then the smaller host.
        let host = (l.0 < size * 0.15 || out.len() >= MOST).then(|| (0..out.len()).min_by(|a, b| {
            let d = |i: usize| (0..3).map(|k| (out[i].1[k] - l.2[k]).max(l.1[k] - out[i].2[k]).max(0.)).sum::<f64>();
            d(*a).total_cmp(&d(*b)).then(out[*a].0.total_cmp(&out[*b].0))
        })).flatten();
        match host { Some(h) => out[h].3.extend(l.3), None => out.push(l) }
    }
    if out.len() < 2 { return Vec::new() }
    out.into_iter().map(|(_, lo, hi, l)| {
        let own: std::collections::HashSet<usize> = l.into_iter().collect();
        let mut part = m.select_faces(|f| own.contains(&f));
        let c = mul(add(lo, hi), 0.5);
        part.transform(&Pose::new(mul(c, -1.), STILL).xf());
        (part, mats.to_vec(), wide(thin(c)))
    }).collect()
}

/// Which pieces touch, how much of them and where.
fn bonds(shapes: &[Convex], piece: &[u32], own: &[Heft]) -> Vec<(u32, u32, f64, V)> {
    use super::contact::{meet, Hint};
    let mut out: std::collections::BTreeMap<(u32, u32), (f64, V)> = Default::default();
    for i in 0..shapes.len() {
        for j in i + 1..shapes.len() {
            let (a, b) = (&shapes[i], &shapes[j]);
            if piece[i] == piece[j] || (0..3).any(|k| a.lo[k] > b.hi[k] + 0.002 || b.lo[k] > a.hi[k] + 0.002) { continue }
            let Some(m) = meet(a, b, &ONE, O, &mut Hint::default(), 0.002) else { continue };
            // As wide as the points it is held at spread.
            let c = mul(m.points.iter().fold(O, |s, p| add(s, p.at)), 1. / m.points.len().max(1) as f64);
            let r = m.points.iter().map(|p| len(sub(p.at, c))).fold(0., f64::max);
            let area = (r * r * 2.).max(a.reach.min(b.reach).powi(2) * 0.02);
            let e = out.entry((piece[i].min(piece[j]), piece[i].max(piece[j]))).or_insert((0., O));
            *e = (e.0 + area, mad(e.1, c, area));
        }
    }
    let mut held: Vec<_> = out.into_iter().map(|((a, b), (s, c))| (a, b, s, mul(c, 1. / s))).collect();
    // One that touches nothing goes with its nearest: whole until it is hit.
    let n = own.len();
    let mut up: Vec<usize> = (0..n).collect();
    fn root(up: &[usize], mut i: usize) -> usize { while up[i] != i { i = up[i] } i }
    for h in &held { let (a, b) = (root(&up, h.0 as usize), root(&up, h.1 as usize)); up[a.max(b)] = a.min(b) }
    let small = held.iter().map(|h| h.2).fold(f64::MAX, f64::min).min(1e-2);
    while (0..n).any(|i| root(&up, i) != 0) {
        let (a, b) = (0..n).filter(|i| root(&up, *i) != 0).flat_map(|i| (0..n).filter(|j| root(&up, *j) == 0).map(move |j| (i, j)).collect::<Vec<_>>())
            .min_by(|x, y| len(sub(own[x.0].at, own[x.1].at)).total_cmp(&len(sub(own[y.0].at, own[y.1].at)))).expect("two lots");
        held.push((a.min(b) as u32, a.max(b) as u32, small, mul(add(own[a].at, own[b].at), 0.5)));
        let (a, b) = (root(&up, a), root(&up, b));
        up[a.max(b)] = a.min(b);
    }
    held
}

type Kept = (Key, String, Arc<Thing>);

/// The last things weighed: a level asks for the same ones over and over.
fn keep(b: &Built, made: &Made, broken: bool, make: impl FnOnce() -> Thing) -> Arc<Thing> {
    static KEPT: Mutex<Vec<Kept>> = Mutex::new(Vec::new());
    let how = format!("{broken}{}", serde_json::to_string(made).unwrap_or_default());
    if let Some(k) = KEPT.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|k| k.0 == b.key && k.1 == how) { return k.2.clone() }
    let t = Arc::new(make());
    let mut kept = KEPT.lock().unwrap_or_else(|e| e.into_inner());
    kept.insert(0, (b.key, how, t.clone()));
    kept.truncate(128);
    t
}

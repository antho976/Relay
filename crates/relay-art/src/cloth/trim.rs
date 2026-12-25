//! What a tailor puts on a garment once it is sewn: cuffs, a waistband, a placket, pockets and their
//! flaps, a collar folded over, a hood let down; and beside it, of a material of their own, buttons,
//! a belt and its buckle. Each is worked out on the garment as it lies, after it fell, so a pocket
//! more does not let it fall again, and each lies on it exactly: a pocket is cut out of the garment's own triangles.

use super::pattern::Pattern;
use super::solve::V;
use crate::recipe::{Extra, Shape, Trim, Wear};
use crate::rig::moved::plain;
use crate::rig::globals;
use crate::shapes::shape_mesh;
use crate::solid::Files;
use relay_mesh::bvh::{closest_on_tri, Bvh};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::HashMap;
use std::f32::consts::{PI, TAU};
use std::sync::Arc;

pub mod dress;
mod lapel;
mod trousers;

/// How low lapels go on a front from `lo` up to `hi`.
pub(super) fn lapel_ends(lo: f64, hi: f64) -> f64 { lapel::ends(lo as f32, hi as f32) as f64 }

/// What a garment has sewn on it when nothing is said of that.
pub const USUAL: &[(&str, &[&str])] = &[
    ("shirt", &["collar", "cuffs", "placket"]),
    ("jacket", &["collar", "cuffs", "band", "placket"]),
    ("coat", &["collar", "lapels", "cuffs", "pockets", "flaps"]),
    ("trousers", &["band", "pockets", "fly", "yoke", "loops"]),
    ("shorts", &["band", "pockets", "fly", "yoke", "loops"]),
];

/// Where a pocket may be, by name.
pub const POCKETS: &[&str] = &["chest", "hip", "front", "back", "cargo"];

/// The width of a rounded edge, and of one that something else is to lie on: a step would catch it.
const EDGE: f32 = 0.0016;
const RAMP: f32 = 0.012;

/// A garment as it lies, and what the trims are put on by.
pub struct Laid<'a> {
    pub wear: &'a Wear,
    pub pattern: &'a Pattern,
    /// The sheet its two sides are made from, and how far each side is from it.
    pub sheet: &'a Mesh,
    pub half: &'a dyn Fn(usize) -> f32,
    pub t: f32,
}

/// The body's own measures, for where things go.
struct Body {
    at: HashMap<String, V3>,
}

impl Body {
    fn of(w: &Wear, files: &Files) -> Result<Body, String> {
        let f = super::wear::figure(&w.on, files)?.ok_or("pockets, a hood and a belt find their places by the body's bones, and what this is worn on has none")?;
        let g = globals(&f.joints, &f.rest());
        let mut at: HashMap<String, V3> = f.joints.iter().zip(&g).map(|(j, g)| (plain(&j.name), g.t)).collect();
        // A body with no bone for its neck has it where the garment was cut by.
        if let Some((n, _)) = super::wear::throat(|n| at.get(n).map(|p| p.map(f64::from))) {
            at.entry("neck_01".into()).or_insert(n.map(|x| x as f32));
        }
        Ok(Body { at })
    }

    fn bone(&self, n: &str) -> Result<V3, String> {
        self.at.get(n).copied().ok_or_else(|| format!("this needs the bone {n}, and the body has none by that name or a like one"))
    }

    /// How large it is beside a grown person.
    fn size(&self) -> Result<f32, String> {
        Ok(((self.bone("neck_01")?[2] - self.bone("foot_l")?[2]) / 1.4).clamp(0.2, 4.))
    }
}

/// Some of a garment's triangles, being cut to a shape and lifted off it.
pub(super) struct Patch {
    pub(super) at: Vec<V3>,
    pub(super) n: Vec<V3>,
    /// How far out the garment's own side is here, and how far this is lifted off that.
    pub(super) base: Vec<f32>,
    pub(super) high: Vec<f32>,
    /// Whether it is on the garment's own edge.
    pub(super) rim: Vec<bool>,
    pub(super) tris: Vec<[u32; 3]>,
    pub(super) uv: Vec<[[f32; 2]; 3]>,
}

/// What a patch is cut by: how far within a line a corner is, below zero outside.
type Within<'a> = &'a dyn Fn(V3, [f32; 2]) -> f32;

impl Patch {
    fn of(l: &Laid, n: &[V3], keep: &dyn Fn(usize) -> bool) -> Patch {
        let m = l.sheet;
        let e = relay_mesh::Edges::new(m);
        let mut rim = vec![false; m.vertices()];
        (0..e.len()).filter(|i| e.kind(m, *i) == relay_mesh::EdgeKind::Open).for_each(|i| e.verts[i].iter().for_each(|v| rim[*v as usize] = true));
        let uv = m.v2s("uv").unwrap_or_default();
        let mut to: HashMap<u32, u32> = HashMap::new();
        let mut p = Patch { at: Vec::new(), n: Vec::new(), base: Vec::new(), high: Vec::new(), rim: Vec::new(), tris: Vec::new(), uv: Vec::new() };
        for (t, v) in m.tris().enumerate().filter(|(t, _)| keep(*t)) {
            let own = v.map(|v| *to.entry(v).or_insert_with(|| {
                let i = v as usize;
                p.at.push(m.positions[i]);
                p.n.push(n[i]);
                p.base.push((l.half)(i));
                p.high.push(0.);
                p.rim.push(rim[i]);
                p.at.len() as u32 - 1
            }));
            p.tris.push(own);
            p.uv.push(std::array::from_fn(|k| uv[t * 3 + k]));
        }
        p
    }

    /// Split where `s` is zero; what is below goes when `drop`.
    fn cut(&mut self, s: Within, drop: bool) {
        let old = std::mem::take(&mut self.tris);
        let uvs = std::mem::take(&mut self.uv);
        let mut new: HashMap<[u32; 2], (u32, f32)> = HashMap::new();
        for (t, u) in old.iter().zip(&uvs) {
            let d: [f32; 3] = std::array::from_fn(|k| { let d = s(self.at[t[k] as usize], u[k]); if d.abs() < 2e-5 { 0. } else { d } });
            if d.iter().all(|d| *d >= 0.) || d.iter().all(|d| *d <= 0.) {
                if !drop || d.iter().any(|d| *d > 0.) {
                    self.tris.push(*t);
                    self.uv.push(*u);
                }
                continue;
            }
            let mut up: Vec<(u32, [f32; 2])> = Vec::new();
            let mut down = up.clone();
            for k in 0..3 {
                let j = (k + 1) % 3;
                if d[k] >= 0. { up.push((t[k], u[k])) }
                if d[k] <= 0. { down.push((t[k], u[k])) }
                if d[k] * d[j] < 0. {
                    let flip = t[k] > t[j];
                    let (a, b, ua, ub) = if flip { (t[j], t[k], u[j], u[k]) } else { (t[k], t[j], u[k], u[j]) };
                    let (v, x) = *new.entry([a, b]).or_insert_with(|| {
                        // Where along it: what is measured need not be straight.
                        let two = |x: f32| [ua[0] + (ub[0] - ua[0]) * x, ua[1] + (ub[1] - ua[1]) * x];
                        let (pa, pb) = (self.at[a as usize], self.at[b as usize]);
                        let low = s(pa, ua) < 0.;
                        let (mut lo, mut hi) = (0f32, 1f32);
                        for _ in 0..14 {
                            let x = (lo + hi) / 2.;
                            if (s(lerp(pa, pb, x), two(x)) < 0.) == low { lo = x } else { hi = x }
                        }
                        let x = (lo + hi) / 2.;
                        let mix = |v: &[f32]| v[a as usize] + (v[b as usize] - v[a as usize]) * x;
                        let (base, high) = (mix(&self.base), mix(&self.high));
                        self.at.push(lerp(pa, pb, x));
                        self.n.push(lerp(self.n[a as usize], self.n[b as usize], x));
                        self.base.push(base);
                        self.high.push(high);
                        self.rim.push(self.rim[a as usize] && self.rim[b as usize]);
                        (self.at.len() as u32 - 1, x)
                    });
                    let w = [ua[0] + (ub[0] - ua[0]) * x, ua[1] + (ub[1] - ua[1]) * x];
                    up.push((v, w));
                    down.push((v, w));
                }
            }
            for part in [Some(up), (!drop).then_some(down)].into_iter().flatten() {
                for k in 2..part.len() {
                    self.tris.push([part[0].0, part[k - 1].0, part[k].0]);
                    self.uv.push([part[0].1, part[k - 1].1, part[k].1]);
                }
            }
        }
    }

    /// Lifts every point by what `high` says of it, the most of what it was lifted by before.
    fn lift(&mut self, high: Within) {
        for (t, u) in self.tris.iter().zip(&self.uv) {
            for (v, u) in t.iter().zip(u) {
                self.high[*v as usize] = high(self.at[*v as usize], *u);
            }
        }
    }

    /// Its outer side and the wall round it, down into the garment, or over the garment's own edge.
    pub(super) fn mesh(&self, t: f32) -> Mesh {
        // An edge's ends, where they are on the flat cloth, and how many triangles have it.
        type Side = ([u32; 2], [[f32; 2]; 2], u32);
        let mut sides: HashMap<[u32; 2], Side> = HashMap::new();
        let mut order: Vec<[u32; 2]> = Vec::new();
        for (v, u) in self.tris.iter().zip(&self.uv) {
            for k in 0..3 {
                let j = (k + 1) % 3;
                let key = [v[k].min(v[j]), v[k].max(v[j])];
                sides.entry(key).or_insert_with(|| { order.push(key); ([v[k], v[j]], [u[k], u[j]], 0) }).2 += 1;
            }
        }
        let open: Vec<_> = order.iter().map(|k| &sides[k]).filter(|s| s.2 == 1).collect();
        // Past the garment's edge by a hair, so that the two do not flicker.
        let mut out = vec![[0f32; 3]; self.at.len()];
        for ([a, b], ..) in &open {
            let (i, j) = (*a as usize, *b as usize);
            if self.rim[i] && self.rim[j] {
                let d = cross(sub(self.at[j], self.at[i]), self.n[i]);
                out[i] = add(out[i], d);
                out[j] = add(out[j], d);
            }
        }
        let mut at: Vec<V3> = (0..self.at.len()).map(|v| add(add(self.at[v], mul(unit(self.n[v]), self.base[v] + self.high[v])), mul(unit(out[v]), if out[v] == [0.; 3] { 0. } else { 0.001 }))).collect();
        let mut tris = self.tris.clone();
        let mut uv: Vec<[f32; 2]> = self.uv.iter().flatten().copied().collect();
        let front = tris.len();
        let mut low: HashMap<u32, u32> = HashMap::new();
        for ([a, b], u, _) in open {
            let [c, d] = [*a, *b].map(|v| *low.entry(v).or_insert_with(|| {
                let i = v as usize;
                let edge = out[i] != [0.; 3];
                let deep = if edge { -self.base[i] - 0.0006 } else { self.base[i] - t * 0.4 };
                at.push(add(add(self.at[i], mul(unit(self.n[i]), deep)), mul(unit(out[i]), if edge { 0.001 } else { 0. })));
                at.len() as u32 - 1
            }));
            tris.extend([[*b, *a, c], [*b, c, d]]);
            uv.extend([u[1], u[0], u[0], u[1], u[0], u[1]]);
        }
        let faces = tris.len();
        let mut m = Mesh::from_triangles(at, &tris).compact();
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new((0..faces).map(|f| f32::from(f >= front)).collect())));
        m.set_layer("inner", Domain::Face, Data::F32(Arc::new(vec![0.; faces])));
        m.set_layer("soft", Domain::Face, Data::F32(Arc::new((0..faces).map(|f| if f < front { 1. } else { 2. }).collect())));
        m.set_layer(crate::tex::sewn::SEWN, Domain::Face, Data::F32(Arc::new((0..faces).map(|f| if f < front { crate::tex::sewn::PATCH + 0.0025 } else { 0. }).collect())));
        m.set_layer("worn", Domain::Face, Data::U32(Arc::new((0..faces).map(|f| u32::from(f >= front)).collect())));
        m
    }
}

/// From 0.3 at a patch's edge to 1 a rounded edge's width in; from nothing for a ramp.
fn rounded(within: f32, edge: f32) -> f32 {
    let x = (within / edge).clamp(0., 1.);
    if edge > EDGE { x } else { 0.3 + 0.7 * (x * (2. - x)) }
}

/// How far a point is from the nearest of some lines.
fn from_lines(lines: &[Vec<V3>], p: V3) -> f32 {
    lines.iter().flat_map(|l| l.windows(2)).map(|w| {
        let d = sub(w[1], w[0]);
        let x = (dot(sub(p, w[0]), d) / dot(d, d).max(1e-12)).clamp(0., 1.);
        len(sub(p, add(w[0], mul(d, x))))
    }).fold(f32::MAX, f32::min)
}

fn lines(p: &Pattern, name: &str) -> Vec<Vec<V3>> {
    p.lines.iter().filter(|l| l.0 == name && l.1.len() > 1).map(|l| l.1.iter().chain(l.1.first().filter(|_| l.2)).map(|v| p.at[*v as usize].map(|x| x as f32)).collect()).collect()
}

/// A place on the sheet: a triangle, where on it, and the cloth's own two ways there.
#[derive(Clone, Copy)]
struct Place {
    tri: usize,
    at: V3,
    uv: [f32; 2],
}

struct Sheet<'a> {
    l: &'a Laid<'a>,
    n: Vec<V3>,
    tree: Bvh,
    tris: Vec<[u32; 3]>,
    uv: Vec<[f32; 2]>,
    /// The piece of the pattern each triangle is of.
    piece: Vec<u32>,
    edge: f32,
}

impl<'a> Sheet<'a> {
    fn new(l: &'a Laid<'a>, edge: f32) -> Sheet<'a> {
        let tris: Vec<[u32; 3]> = l.sheet.tris().collect();
        let uv = l.sheet.v2s("uv").unwrap_or_default().to_vec();
        // Triangles that share a side in the flat pattern are of one piece.
        let mut up: Vec<u32> = (0..tris.len() as u32).collect();
        fn root(p: &mut [u32], mut x: u32) -> u32 {
            while p[x as usize] != x { p[x as usize] = p[p[x as usize] as usize]; x = p[x as usize] }
            x
        }
        let mut met: HashMap<[[i32; 2]; 2], u32> = HashMap::new();
        let near = |u: [f32; 2]| u.map(|x| (x * 1e4).round() as i32);
        for t in 0..tris.len() {
            for k in 0..3 {
                let (a, b) = (near(uv[t * 3 + k]), near(uv[t * 3 + (k + 1) % 3]));
                match met.get(&[b, a]) {
                    Some(o) => { let (x, y) = (root(&mut up, t as u32), root(&mut up, *o)); up[x.max(y) as usize] = x.min(y) }
                    None => { met.insert([a, b], t as u32); }
                }
            }
        }
        let piece = (0..tris.len() as u32).map(|t| root(&mut up, t)).collect();
        Sheet { l, n: crate::rig::smooth_normals(l.sheet), tree: Bvh::of(l.sheet), tris, uv, piece, edge }
    }

    fn place(&self, tri: usize, p: V3) -> Place {
        let v = self.tris[tri].map(|v| self.l.sheet.positions[v as usize]);
        let by = shares(&v, p);
        Place { tri, at: p, uv: std::array::from_fn(|k| (0..3).map(|c| self.uv[tri * 3 + c][k] * by[c]).sum()) }
    }

    /// Where a ray meets its outer side first.
    fn hit(&self, o: V3, d: V3) -> Option<Place> {
        let mut o = o;
        for _ in 0..8 {
            let h = self.tree.ray(o, d, 3.)?;
            let p = add(o, mul(d, h.t));
            let [a, b, c] = self.tree.triangles()[h.tri as usize];
            if dot(cross(sub(b, a), sub(c, a)), d) < 0. { return Some(self.place(h.tri as usize, p)) }
            o = add(p, mul(d, 1e-4));
        }
        None
    }

    fn nearest(&self, p: V3) -> Option<Place> {
        self.tree.nearest(p, 1.).map(|(_, q, t)| self.place(t as usize, q))
    }

    /// How the flat cloth lies about a place: the way that goes up in space, in its own two numbers.
    fn upright(&self, p: &Place) -> [f32; 2] {
        let mut sum = [0f32; 2];
        for (t, v) in self.tris.iter().enumerate() {
            if self.piece[t] != self.piece[p.tri] { continue }
            let [a, b, c] = v.map(|v| self.l.sheet.positions[v as usize]);
            if len(sub(mul(add(add(a, b), c), 1. / 3.), p.at)) > 0.07 { continue }
            let [i, j, k] = [0, 1, 2].map(|k| self.uv[t * 3 + k]);
            // The slope of the height over the flat cloth.
            let (e, f) = ([j[0] - i[0], j[1] - i[1]], [k[0] - i[0], k[1] - i[1]]);
            let area = e[0] * f[1] - e[1] * f[0];
            if area.abs() < 1e-10 { continue }
            let (x, y) = (b[2] - a[2], c[2] - a[2]);
            let slope = [(x * f[1] - y * e[1]) / area, (y * e[0] - x * f[0]) / area];
            sum = [sum[0] + slope[0] * area.abs(), sum[1] + slope[1] * area.abs()];
        }
        let l = sum[0].hypot(sum[1]);
        if l < 1e-9 { [0., 1.] } else { [sum[0] / l, sum[1] / l] }
    }

    /// The place of a flat point of a piece, when there is cloth there.
    fn flat(&self, piece: u32, q: [f32; 2]) -> Option<Place> {
        (0..self.tris.len()).filter(|t| self.piece[*t] == piece).find_map(|t| {
            let [a, b, c] = [0, 1, 2].map(|k| self.uv[t * 3 + k]);
            let area = |a: [f32; 2], b: [f32; 2], c: [f32; 2]| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            let whole = area(a, b, c);
            let by = [area(q, b, c) / whole, area(a, q, c) / whole, area(a, b, q) / whole];
            by.iter().all(|x| *x >= -1e-4).then(|| {
                let v = self.tris[t].map(|v| self.l.sheet.positions[v as usize]);
                Place { tri: t, at: add(add(mul(v[0], by[0]), mul(v[1], by[1])), mul(v[2], by[2])), uv: q }
            })
        })
    }

    /// Out from the cloth there, and how far its own side is.
    fn out(&self, p: &Place) -> (V3, f32) {
        let v = self.tris[p.tri];
        let by = shares(&v.map(|v| self.l.sheet.positions[v as usize]), p.at);
        let n = (0..3).fold([0.; 3], |s, k| add(s, mul(self.n[v[k] as usize], by[k])));
        (unit(n), (0..3).map(|k| (self.l.half)(v[k] as usize) * by[k]).sum())
    }

    /// Those of one piece whose middle is within `r` of a place.
    fn round(&self, p: &Place, r: f32) -> Vec<bool> {
        let (at, one) = (p.at, self.piece[p.tri]);
        (0..self.tris.len()).map(|t| self.piece[t] == one && len(sub(closest_on_tri(at, &self.tree.triangles()[t]), at)) < r).collect()
    }
}

fn shares(v: &[V3; 3], p: V3) -> [f32; 3] {
    let [a, b, c] = *v;
    let n = cross(sub(b, a), sub(c, a));
    let whole = dot(n, n).max(1e-20);
    let of = |x: V3, y: V3| dot(cross(sub(x, p), sub(y, p)), n) / whole;
    [of(b, c), of(c, a), of(a, b)]
}

/// Everything a garment's `trim` asks for, one mesh, each part closed down onto the garment.
pub fn add_all(trim: &Trim, l: &Laid, files: &Files) -> Result<Option<Mesh>, String> {
    let s = Sheet::new(l, if trim.under { RAMP } else { EDGE });
    let mut out: Vec<Mesh> = Vec::new();
    let high = l.t.max(0.0016) * 1.1;
    if trim.cuffs > 0. && !trim.faced {
        out.extend(if trim.rolled { rolled(&s, trim.cuffs as f32, high)? } else { band(&s, "cuff", trim.cuffs as f32, high)? });
    }
    if trim.band > 0. {
        let name = if l.pattern.lines.iter().any(|l| l.0 == "waist") { "waist" } else { "hem" };
        // A shirt over trousers is caught at the edge of their waist as it is, and more so by a thicker one.
        if !(trim.under && name == "waist") { out.extend(band(&s, name, trim.band as f32, high)?) }
    }
    if trim.placket > 0. {
        out.extend(placket(&s, trim.placket as f32, high)?);
        // What holds a shirt shut, in its own colour, where `c.buttons()` puts others over them.
        if l.wear.kind == "shirt" { out.push(plainly(&s, &buttons(&s, Some(trim), 6, 0.0054)?)) }
    }
    if !trim.pockets.is_empty() {
        let body = Body::of(l.wear, files)?;
        for p in &trim.pockets {
            if p == "front" { out.extend(trousers::pockets(&s, &trousers::Hips::new(&s, &body)?, high)?); continue }
            pocket(&s, &body, p, (trim.flaps, trim.yoke), high, &mut out)?;
        }
    }
    if trim.fly || trim.yoke || trim.loops {
        let body = Body::of(l.wear, files)?;
        let h = trousers::Hips::new(&s, &body)?;
        if trim.fly { out.extend(trousers::fly(&s, &h, high)?) }
        if trim.yoke { out.extend(trousers::yoke(&s, &h, high)?) }
        // Another cloth over it would hang on them.
        if trim.loops && !trim.under { out.extend(trousers::loops(&s, &body, &h, high)?) }
    }
    if trim.lapels > 0. && !trim.faced {
        out.extend(lapel::lapels(&s, trim.lapels as f32, high)?);
    }
    if trim.collar > 0. && !trim.faced {
        out.push(collar(&s, trim.collar as f32, None, if trim.lapels > 0. { high } else { 0. })?);
    }
    if trim.hood {
        out.push(collar(&s, 0., Some(Body::of(l.wear, files)?.size()?), 0.)?);
    }
    Ok((!out.is_empty()).then(|| {
        let mut m = out.remove(0);
        out.iter().for_each(|o| m.append(o));
        m
    }))
}

/// A solid of its own as one more thing sewn on, of the garment's material. It is cloth to the paint, with no edge and no seam: as
/// anything else it would get the grime of a corner all round it, and look like an eyelet.
fn plainly(s: &Sheet, m: &Mesh) -> Mesh {
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let (off, n) = (s.uv.iter().map(|u| u[0]).fold(f32::MIN, f32::max) + 2., tris.len());
    let mut o = Mesh::from_triangles(m.positions.to_vec(), &tris);
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(tris.iter().flatten().map(|v| { let p = m.positions[*v as usize]; [off + p[0], p[2]] }).collect())));
    for (name, x) in [("wear", 0.), ("inner", 0.), ("soft", 1.), (crate::tex::sewn::SEWN, crate::tex::sewn::WHOLE)] { o.set_layer(name, Domain::Face, Data::F32(Arc::new(vec![x; n]))) }
    o.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; n])));
    o
}

/// Cloth laid double along an edge.
fn band(s: &Sheet, name: &str, w: f32, high: f32) -> Result<Vec<Mesh>, String> {
    let of = lines(s.l.pattern, name);
    if of.is_empty() {
        return Err(format!("this garment has no {name} to put a band on; it has {}", super::names(s.l.pattern)));
    }
    Ok(of.into_iter().map(|line| {
        let line = [line];
        let mut p = Patch::of(s.l, &s.n, &|t| s.tris[t].iter().any(|v| from_lines(&line, s.l.sheet.positions[*v as usize]) < w * 1.6));
        let within = |at: V3, _: [f32; 2]| w - from_lines(&line, at);
        p.cut(&within, true);
        p.cut(&|at, u| within(at, u) - s.edge, false);
        p.lift(&|at, u| high * rounded(within(at, u), s.edge));
        p.mesh(s.l.t)
    }).collect())
}

/// A sleeve rolled up over itself three times: thick, round at both its edges, the last turn not quite over the one before it.
fn rolled(s: &Sheet, w: f32, high: f32) -> Result<Vec<Mesh>, String> {
    let of = lines(s.l.pattern, "cuff");
    if of.is_empty() { return Err(format!("this garment has no cuff to roll up; it has {}", super::names(s.l.pattern))) }
    let high = high.max(0.0019);
    Ok(of.into_iter().map(|line| {
        let line = [line];
        let mut p = Patch::of(s.l, &s.n, &|t| s.tris[t].iter().any(|v| from_lines(&line, s.l.sheet.positions[*v as usize]) < w * 1.6));
        let slant = |at: V3| 0.006 * (at[1] * 38. + at[2] * 9.).sin() + 0.003 * (at[1] * 90. + at[0] * 60.).sin();
        let within = |at: V3, _: [f32; 2]| w + slant(at) * 0.6 - from_lines(&line, at);
        let turn = |at: V3, _: [f32; 2]| w * 0.60 + slant(at) - from_lines(&line, at);
        p.cut(&within, true);
        for d in [0.002, 0.006] { p.cut(&|at, u| within(at, u) - d, false) }
        for d in [0., 0.0025] { p.cut(&|at, u| turn(at, u) - d, false) }
        p.cut(&|at, _| from_lines(&line, at) - 0.005, false);
        let fat = |x: f32, r: f32| { let x = 1. - (x / r).clamp(0., 1.); (1. - x * x).max(0.).sqrt() };
        p.lift(&|at, u| {
            let d = from_lines(&line, at);
            high * (0.55 + 1.45 * fat(within(at, u), 0.006) + 1.5 * (turn(at, u) / 0.0025).clamp(0., 1.)) * (0.45 + 0.55 * fat(d, 0.005)) + 0.0012 * (at[2] * 75. + at[1] * 60.).sin().max(0.) * fat(within(at, u), 0.006)
        });
        p.mesh(s.l.t)
    }).collect())
}

/// The strip down the front: along both edges of an open one, down the middle of a closed one.
fn placket(s: &Sheet, w: f32, high: f32) -> Result<Vec<Mesh>, String> {
    if s.l.wear.open.is_some() {
        return band(s, "front", w, high);
    }
    let (piece, u0, _) = front(s)?;
    let mut p = Patch::of(s.l, &s.n, &|t| s.piece[t] == piece && (0..3).any(|k| (s.uv[t * 3 + k][0] - u0).abs() < w * 1.5) || s.piece[t] == piece && { let u = [0, 1, 2].map(|k| s.uv[t * 3 + k][0] - u0); u.iter().any(|x| *x < 0.) && u.iter().any(|x| *x > 0.) });
    let within = |_: V3, u: [f32; 2]| w / 2. - (u[0] - u0).abs();
    // One side at a time: the middle of a wide triangle may be in it and no corner.
    for k in [1f32, -1.] { p.cut(&|_, u| w / 2. - (u[0] - u0) * k, true) }
    for k in [1f32, -1.] { p.cut(&|_, u| w / 2. - s.edge - (u[0] - u0) * k, false) }
    p.lift(&|at, u| high * rounded(within(at, u), s.edge));
    Ok(vec![p.mesh(s.l.t)])
}

/// The front piece of a closed garment, where its middle is on the flat cloth, and from where to where that goes.
fn front(s: &Sheet) -> Result<(u32, f32, [f32; 2]), String> {
    let neck = lines(s.l.pattern, "neck").into_iter().chain(lines(s.l.pattern, "waist")).flatten().collect::<Vec<_>>();
    let none = "a placket goes down the front from a neckline, and this garment has none";
    let x = (neck.iter().map(|p| p[0]).fold(f32::MAX, f32::min) + neck.iter().map(|p| p[0]).fold(f32::MIN, f32::max)) / 2.;
    let top = neck.iter().filter(|p| (p[0] - x).abs() < 0.03).min_by(|a, b| a[1].total_cmp(&b[1])).ok_or(none)?;
    let hits: Vec<Place> = (1..12).filter_map(|i| s.hit([x, top[1] - 1., top[2] - 0.04 * i as f32], [0., 1., 0.])).collect();
    let piece = s.piece[hits.first().ok_or(none)?.tri];
    let of: Vec<&Place> = hits.iter().filter(|h| s.piece[h.tri] == piece).collect();
    let u0 = of.iter().map(|h| h.uv[0]).sum::<f32>() / of.len() as f32;
    let mut ends = [f32::MAX, f32::MIN];
    for t in (0..s.tris.len()).filter(|t| s.piece[*t] == piece) {
        for k in 0..3 {
            let (a, b) = (s.uv[t * 3 + k], s.uv[t * 3 + (k + 1) % 3]);
            if (a[0] - u0) * (b[0] - u0) <= 0. && a[0] != b[0] {
                let v = a[1] + (b[1] - a[1]) * (u0 - a[0]) / (b[0] - a[0]);
                ends = [ends[0].min(v), ends[1].max(v)];
            }
        }
    }
    Ok((piece, u0, ends))
}

/// The two edges of an open front, each from the top down, the wearer's right first.
fn edges(s: &Sheet) -> Vec<Vec<V3>> {
    let mut all: Vec<Vec<V3>> = lines(s.l.pattern, "front").into_iter().flat_map(|l| {
        // One line down one edge and up the other is two.
        let z = |i: usize| l[i][2];
        let ends = (0..l.len()).fold((0, 0), |(a, b), i| (if z(i) < z(a) { i } else { a }, if z(i) > z(b) { i } else { b }));
        if (z(0) - z(l.len() - 1)).abs() > (z(ends.1) - z(ends.0)) * 0.5 { return vec![l] }
        let turn = if ends.0.min(l.len() - 1 - ends.0) > ends.1.min(l.len() - 1 - ends.1) { ends.0 } else { ends.1 };
        vec![l[..turn].to_vec(), l[turn..].to_vec()]
    }).filter(|l| l.len() > 4).map(|mut l| { if l[0][2] < l[l.len() - 1][2] { l.reverse() } l }).collect();
    let mid = |l: &[V3]| l.iter().map(|p| p[0]).sum::<f32>() / l.len() as f32;
    all.sort_by(|a, b| mid(a).total_cmp(&mid(b)));
    all
}

/// Where a pocket is looked at from and which way, and how wide and tall it is, metres.
fn place_of(s: &Sheet, body: &Body, name: &str, (flaps, yoke): (bool, bool)) -> Result<(V3, V3, f32, f32), String> {
    let size = body.size()?;
    let (hip, knee) = (body.bone("thigh_l")?, body.bone("calf_l")?);
    let legs = s.l.pattern.lines.iter().any(|l| l.0 == "waist");
    // Where to look at it from, and how wide and tall it is.
    let (p, way, w, h) = match name {
        "chest" => {
            let (neck, arm) = (body.bone("neck_01")?, body.bone("upperarm_l")?);
            ([(arm[0] - neck[0]) * if flaps { 0.66 } else { 0.58 } + neck[0], 0., neck[2] - (neck[2] - hip[2]) * 0.33], [0f32, 1., 0.], 0.105, 0.125)
        }
        "hip" if legs => ([hip[0] * 1.25, 0., hip[2] - 0.03 * size], [-0.35, 1., 0.], 0.12, 0.14),
        // Below the waist on a long garment, where a belt may go; a jacket's are higher.
        "hip" => ([hip[0] * 1.2, 0., hip[2] + if s.l.pattern.at.iter().any(|q| (q[2] as f32) < hip[2] - 0.25 * size) { -0.02 } else { 0.08 } * size], [-0.15, 1., 0.], 0.15, 0.16),
        "back" => ([hip[0], 0., hip[2] - if yoke { 0.045 } else { 0.01 } * size], [0., -1., 0.], 0.13, 0.145),
        _ => ([hip[0], (hip[1] + knee[1]) / 2., (hip[2] * 0.55 + knee[2] * 0.45)], [-1., 0., 0.], 0.16, 0.18),
    };
    Ok((p, way, w * size, h * size))
}

/// The pockets of one name, both sides of the body.
fn pocket(s: &Sheet, body: &Body, name: &str, (flaps, yoke): (bool, bool), high: f32, out: &mut Vec<Mesh>) -> Result<(), String> {
    let size = body.size()?;
    let (mut p, way, w, h) = place_of(s, body, name, (flaps, yoke))?;
    let middle = (body.bone("thigh_l")?[0] + body.bone("thigh_r")?[0]) / 2.;
    p = sub(p, mul(unit(way), 1.));
    // A chest has one, on the left, as a shirt does; with flaps it has two.
    for side in [1f32, -1.] {
        if side < 0. && name == "chest" && !flaps { continue }
        let m = |p: V3| if side > 0. { p } else { [2. * middle - p[0], p[1], p[2]] };
        let d = if side > 0. { unit(way) } else { let d = unit(way); [-d[0], d[1], d[2]] };
        let at = s.hit(m(p), d).ok_or_else(|| format!("there is nothing of the garment where its {name} pocket goes"))?;
        let up = s.upright(&at);
        let on = move |u: [f32; 2]| { let d = [u[0] - at.uv[0], u[1] - at.uv[1]]; [d[0] * up[1] - d[1] * up[0], d[0] * up[0] + d[1] * up[1]] };
        let near = s.round(&at, w.hypot(h) * 0.75);
        let drop = 0.022 * size;
        let corner = drop / 2f32.sqrt();
        // Its sides: two up and down, top, bottom, and the corners below cut off.
        let bag: [&dyn Fn([f32; 2]) -> f32; 6] = [&|q| w / 2. - q[0], &|q| w / 2. + q[0], &|q| h / 2. - q[1], &|q| h / 2. + q[1], &|q| (q[1] + h / 2. - q[0] + w / 2.) / 2f32.sqrt() - corner, &|q| (q[1] + h / 2. + q[0] + w / 2.) / 2f32.sqrt() - corner];
        let full = 0.004 * size;
        let bulge = |q: [f32; 2]| full * (1. - (2. * q[0] / w).powi(2)).max(0.) * (0.5 + q[1] / h).clamp(0., 1.);
        let mut one = Patch::of(s.l, &s.n, &|t| near[t]);
        for e in &bag { one.cut(&|_, u| e(on(u)), true) }
        for e in &bag { one.cut(&|_, u| e(on(u)) - s.edge, false) }
        // The opening is turned in and sewn.
        let sewn = h / 2. - 0.02 * size;
        one.cut(&|_, u| on(u)[1] - sewn, false);
        one.cut(&|_, u| on(u)[1] - sewn - s.edge, false);
        one.cut(&|_, u| on(u)[0], false);
        let within = |q: [f32; 2]| bag.iter().map(|e| e(q)).fold(f32::MAX, f32::min);
        one.lift(&|_, u| { let q = on(u); high * rounded(within(q), s.edge) + bulge(q) + high * 0.5 * ((q[1] - sewn) / s.edge).clamp(0., 1.) * rounded(within(q), s.edge) });
        if one.tris.is_empty() {
            return Err(format!("there is no room for a {name} pocket"));
        }
        out.push(one.mesh(s.l.t));
        if flaps {
            let (w, top, tall) = (w + 0.008 * size, h / 2. + 0.012 * size, 0.055 * size);
            let slope = 0.012 * size / (w / 2.);
            let flap: [&dyn Fn([f32; 2]) -> f32; 5] = [&|q| w / 2. - q[0], &|q| w / 2. + q[0], &|q| top - q[1], &|q| q[1] - top + tall - q[0] * slope, &|q| q[1] - top + tall + q[0] * slope];
            let within = |q: [f32; 2]| flap.iter().map(|e| e(q)).fold(f32::MAX, f32::min);
            let mut p = Patch::of(s.l, &s.n, &|t| near[t]);
            for e in &flap { p.cut(&|_, u| e(on(u)), true) }
            for e in &flap { p.cut(&|_, u| e(on(u)) - s.edge, false) }
            p.cut(&|_, u| on(u)[0], false);
            // Over what it covers, and down to the cloth at its seam.
            p.lift(&|_, u| { let q = on(u); high * (0.4 + 0.6 * rounded(within(q), s.edge)) + (high * 1.6 + bulge([q[0], h / 2.])) * ((top - q[1]) / (0.018 * size)).clamp(0., 1.) });
            out.push(p.mesh(s.l.t));
        }
    }
    Ok(())
}

/// Whether a step of a neckline is on the half it starts with.
fn a_side(i: usize, n: usize) -> bool { i * 2 < n }

/// Cloth from the neckline up, folded over and down again round it: a collar `w` wide, or a `hood` that is not up.
/// Over lapels `lapel` thick it is cut back at its ends, which leaves their notch.
fn collar(s: &Sheet, w: f32, hood: Option<f32>, lapel: f32) -> Result<Mesh, String> {
    let p = s.l.pattern;
    let own: Vec<_> = p.lines.iter().filter(|l| l.0 == "neck" && l.1.len() > 6).collect();
    let Some((_, line, closed)) = own.iter().max_by_key(|l| l.1.len()) else { return Err("a collar and a hood go on a neckline, and this garment has none".into()) };
    let whole = Mesh::from_triangles(p.at.iter().map(|q| q.map(|x| x as f32)).collect(), &p.tris);
    let normals = crate::rig::smooth_normals(&whole);
    let at = |v: u32| whole.positions[v as usize];
    // Away from the cloth, at each point of the line: from the middle of what is round it.
    let mut near: HashMap<u32, (V3, f32)> = line.iter().map(|v| (*v, ([0.; 3], 0.))).collect();
    for t in &p.tris {
        for k in 0..3 {
            if let Some(n) = near.get_mut(&t[k]) {
                *n = (add(n.0, add(at(t[(k + 1) % 3]), at(t[(k + 2) % 3]))), n.1 + 2.);
            }
        }
    }
    let mut pts: Vec<(V3, V3, V3)> = line.iter().map(|v| { let n = near[v]; (at(*v), sub(at(*v), mul(n.0, 1. / n.1.max(1.))), normals[*v as usize]) }).collect();
    if *closed {
        // From the front, all the way round.
        let i = (0..pts.len()).min_by(|a, b| pts[*a].0[1].total_cmp(&pts[*b].0[1])).unwrap_or(0);
        pts.rotate_left(i);
        pts.push(pts[0]);
    } else if pts[0].0[0] < pts[pts.len() - 1].0[0] {
        // The same way round as a closed one.
        let turns = { let c = mul(pts.iter().fold([0.; 3], |s, p| add(s, p.0)), 1. / pts.len() as f32); pts.windows(2).map(|w| { let (a, b) = (sub(w[0].0, c), sub(w[1].0, c)); a[0] * b[1] - a[1] * b[0] }).sum::<f32>() };
        if turns < 0. { pts.reverse() }
    }
    // Evenly along it.
    const N: usize = 56;
    let mut far = vec![0f32];
    pts.windows(2).for_each(|w| far.push(far[far.len() - 1] + len(sub(w[1].0, w[0].0))));
    let long = far[far.len() - 1];
    // Buttoned at the throat its two ends meet.
    let gap = if *closed && hood.is_some() { 0.004 / long } else if *closed { 0.0004 / long } else { 0. };
    let mut row: Vec<(V3, V3, V3)> = (0..=N).map(|i| {
        let d = long * (gap + (1. - 2. * gap) * i as f32 / N as f32);
        let k = far.partition_point(|f| *f < d).clamp(1, far.len() - 1);
        let x = ((d - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)).clamp(0., 1.);
        (lerp(pts[k - 1].0, pts[k].0, x), lerp(pts[k - 1].1, pts[k].1, x), lerp(pts[k - 1].2, pts[k].2, x))
    }).collect();
    // The corner a neckline ends in has cloth on one side only: it goes as the line beside it does.
    if !*closed { for (i, j) in [(0, 3), (1, 3), (2, 3), (N, N - 3), (N - 1, N - 3), (N - 2, N - 3)] { (row[i].1, row[i].2) = (row[j].1, row[j].2) } }
    for _ in 0..10 {
        row = (0..=N).map(|i| if i == 0 || i == N { row[i] } else {
            let m = |f: fn(&(V3, V3, V3)) -> V3| mul(add(add(f(&row[i - 1]), mul(f(&row[i]), 2.)), f(&row[i + 1])), 0.25);
            (lerp(row[i].0, m(|r| r.0), 0.5), m(|r| unit(r.1)), m(|r| unit(r.2)))
        }).collect();
    }
    let t = if hood.is_some() { s.l.t.max(0.0015) * 1.3 } else { s.l.t.max(0.0008) * 0.85 };
    const DOWN: usize = 9;
    // How far off the garment its middle lies.
    let lies = if hood.is_some() { 0.002 + t } else { 0.0009 + t * 0.6 };
    let mut grid: Vec<Vec<V3>> = Vec::new();
    for (i, (from, up, n)) in row.iter().enumerate() {
        let a = i as f32 / N as f32;
        // 0 at the front, 1 at the back; and how near an end.
        let back = 0.5 - 0.5 * (TAU * a).cos();
        let end = a.min(1. - a) * long;
        let n = unit(*n);
        let up = unit(sub(*up, mul(n, dot(*up, n))));
        // More upright than the cloth runs at the neck: a collar stands.
        let up = unit(add(up, [0., 0., 0.8]));
        // Over lapels it comes down to nothing where it is sewn to them.
        let low = if *closed || hood.is_some() { 1. } else { let x = (end / 0.07).min(1.); 0.12 + 0.88 * x * x * (3. - 2. * x) };
        let (stand, fall, loose) = match hood {
            None => ((0.020 + 0.010 * back) * low, w * (1. + if lapel > 0. { -0.45 } else { 0.32 } * (-(end / 0.045).powi(2)).exp()), 0.0),
            Some(k) => ((0.018 + 0.022 * back) * k, (0.06 + 0.17 * back.powi(2)) * k, (0.012 + 0.045 * back) * k),
        };
        let r = if hood.is_some() { 0.0035 + t + loose * 0.5 } else { (0.0012 + t * 0.9) * (0.5 + 0.5 * low) };
        // From the button at the throat its two points go apart, each its own way round.
        let round = { let (a, b) = (row[i.saturating_sub(1)].0, row[(i + 1).min(N)].0); mul(unit(sub(b, a)), if a_side(i, N) { 1. } else { -1. }) };
        // Over lapels it is cut slanting back from where it meets them: straight down it would end in a square flap.
        let part = if hood.is_some() { 0. } else if *closed { 0.34 * (-(end / 0.05).powi(2)).exp() } else if lapel > 0. { 0.55 * (-(end / 0.05).powi(2)).exp() } else { 0. };
        let mut l = vec![add(add(*from, mul(up, -0.004)), mul(n, s.l.t * 0.4)), add(*from, mul(up, stand * 0.5)), add(*from, mul(up, stand))];
        for k in 1..=3 {
            let x = PI * k as f32 / 4.;
            l.push(add(add(*from, mul(up, stand + r * x.sin())), mul(n, r * (1. - x.cos()))));
        }
        let mut q = add(add(*from, mul(up, stand)), mul(n, 2. * r));
        l.push(q);
        let mut way = mul(up, -1.);
        for k in 0..DOWN {
            q = add(q, add(mul(way, fall / DOWN as f32), mul(round, part * fall / DOWN as f32)));
            // It lies on the garment, or hangs off it where it is full.
            let x = (k + 1) as f32 / DOWN as f32;
            let off = lies + lapel * 1.4 * (1. - (end / 0.12).min(1.)) + loose * (PI * x).sin().max(0.) * 1.3;
            if let Some((_, c, tri)) = s.tree.nearest(q, 0.12) {
                let place = s.place(tri as usize, c);
                let (out, half) = s.out(&place);
                let deep = off + half - dot(sub(q, c), out);
                // The lower half of a hood that is down is a full bag, gathered back in to the garment.
                if deep > 0. {
                    q = add(q, mul(out, deep));
                }
                if deep < 0. && hood.is_some() && x > 0.5 {
                    q = add(q, mul(out, deep * (x * 2. - 1.)));
                }
                if deep > -0.01 { way = unit(sub(way, mul(out, dot(way, out)))) }
            }
            way = unit(add(way, [0., 0., -0.18]));
            l.push(q);
        }
        grid.push(l);
    }
    // What was put out of the garment point by point is smoothed, and put out again.
    let wide_of = grid[0].len();
    for _ in 0..6 {
        let was = grid.clone();
        for (i, l) in grid.iter_mut().enumerate().take(N).skip(1) {
            for (k, q) in l.iter_mut().enumerate().skip(1) {
                let along = mul(add(was[i - 1][k], was[i + 1][k]), 0.5);
                *q = lerp(*q, along, 0.5);
                if k + 1 < wide_of && k > 6 { *q = lerp(*q, mul(add(was[i][k - 1], was[i][k + 1]), 0.5), 0.25) }
                if k > 5 {
                    if let Some((_, c, tri)) = s.tree.nearest(*q, 0.03) {
                        let (out, half) = s.out(&s.place(tri as usize, c));
                        let end = i.min(N - i) as f32 / N as f32 * long;
                        let deep = lies + lapel * 1.4 * (1. - (end / 0.12).min(1.)) + half - dot(sub(*q, c), out);
                        if deep > 0. { *q = add(*q, mul(out, deep)) }
                    }
                }
            }
        }
    }
    let off = s.uv.iter().map(|u| u[0]).fold(f32::MIN, f32::max) + 0.03;
    let mut down = vec![0f32];
    let mid = &grid[N / 2];
    mid.windows(2).for_each(|w| down.push(down[down.len() - 1] + len(sub(w[1], w[0]))));
    let id = |i: usize, k: usize| (i * wide_of + k) as u32;
    let (mut tris, mut uv) = (Vec::new(), Vec::new());
    for i in 0..N {
        for k in 0..wide_of - 1 {
            let u = |i: usize, k: usize| [off + long * i as f32 / N as f32, down[k]];
            let q = [(i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k)];
            for c in [[0, 1, 2], [0, 2, 3]] {
                tris.push(c.map(|c| id(q[c].0, q[c].1)));
                uv.extend(c.map(|c| u(q[c].0, q[c].1)));
            }
        }
    }
    let mut m = Mesh::from_triangles(grid.into_iter().flatten().collect(), &tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    let mut o = super::thick(&m, t, &[], false, 0.);
    // Neither side of it is over the body: it is no part of what hides skin or lets it through.
    let faces = o.faces();
    o.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; faces])));
    Ok(o)
}

// ------------------------------------------------------------------ of other stuff

/// Buttons, a belt or a buckle for a garment as it lies.
pub fn extra(e: &Extra, trim: Option<&Trim>, l: &Laid, files: &Files) -> Result<Mesh, String> {
    let s = Sheet::new(l, EDGE);
    // Over a band at the waist, and a placket.
    let over = if trim.is_some_and(|t| t.placket > 0. || t.band > 0. && l.pattern.lines.iter().any(|l| l.0 == "waist")) { l.t.max(0.0016) * 1.1 } else { 0. };
    match e {
        Extra::Buttons { n, r } => rows(&s, trim, *n as usize, *r as f32, files),
        Extra::Zip { w } => zip(&s, *w as f32),
        Extra::Belt { w, t } => belt(&s, &Body::of(l.wear, files)?, *w as f32, *t as f32, over),
        Extra::Buckle { w } => buckle(&s, &Body::of(l.wear, files)?, *w as f32, over),
        Extra::Dress { what, w } => dress::make(what, *w as f32, &s, trim, files),
        Extra::Row(_) | Extra::Ribbon(_) | Extra::Strap(_) => Err("this goes on by the cloth's own flat pattern".into()),
    }
}

/// A shape made at the origin put where `x`, `y` and `z` point.
fn put(s: &Shape, at: V3, x: V3, y: V3, z: V3) -> Result<Mesh, String> {
    let mut m = shape_mesh(s, &Files::new())?;
    m.positions = Arc::new(m.positions.iter().map(|p| add(at, add(add(mul(x, p[0]), mul(y, p[1])), mul(z, p[2])))).collect());
    Ok(m)
}

/// Places down an edge of an open front, the wearer's right or the other, `inn` from it, where its buttons and their holes are.
fn down(s: &Sheet, trim: Option<&Trim>, n: usize, inn: f32, left: bool) -> Result<Vec<Place>, String> {
    let all = edges(s);
    let l = if left { all.last().filter(|_| all.len() > 1) } else { all.first() }.ok_or("this garment has no front edge for buttons")?;
    let (lo, hi) = l.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    // A coat is buttoned to a little under the hips, and from where its lapels end.
    let (lo, from) = (lo.max(hi - 0.62), if trim.is_some_and(|t| t.lapels > 0.) { lapel::ends(lo, hi) - 0.012 } else { hi - 0.025 });
    let step = (from - lo - 0.025) / n.max(1) as f32;
    (0..n).map(|i| {
        let z = from - step * i as f32;
        let p = *l.iter().min_by(|a, b| (a[2] - z).abs().total_cmp(&(b[2] - z).abs())).ok_or("this garment has no front edge for buttons")?;
        s.nearest([p[0] + if left { inn } else { -inn }, p[1] - 0.004, z]).ok_or_else(|| "no cloth for a button".into())
    }).collect()
}

/// Buttonholes in the edge across from a row of buttons: each a slit across the edge, sewn round with thread that stands up.
pub fn holes(trim: Option<&Trim>, l: &Laid, n: usize, r: f32) -> Result<Option<Mesh>, String> {
    if l.wear.open.is_none() { return Ok(None) }
    let s = Sheet::new(l, EDGE);
    let long = r * 1.15;
    let (wide, thread) = (0.0009f32, 0.0011f32);
    let Ok(at) = down(&s, trim, n, long + 0.010, true) else { return Ok(None) };
    const ROUND: usize = 20;
    const TUBE: usize = 6;
    let (mut p, mut tris) = (Vec::new(), Vec::new());
    for q in at {
        let (z, half) = s.out(&q);
        let y = unit(sub([0., 0., 1.], mul(z, z[2])));
        let x = cross(y, z);
        let from = p.len() as u32;
        for i in 0..ROUND {
            let a = std::f32::consts::TAU * (i as f32 + 0.5) / ROUND as f32;
            let end = if a.cos() > 0. { long } else { -long };
            for k in 0..TUBE {
                let b = std::f32::consts::TAU * k as f32 / TUBE as f32;
                let w = wide + thread + thread * b.cos();
                let o = add(mul(x, end + w * a.cos()), mul(y, w * a.sin()));
                p.push(add(add(q.at, o), mul(z, half + 0.0002 + thread * 0.8 * b.sin())));
                let at = |i: usize, k: usize| from + ((i % ROUND) * TUBE + k % TUBE) as u32;
                tris.push([at(i, k), at(i + 1, k), at(i + 1, k + 1)]);
                tris.push([at(i, k), at(i + 1, k + 1), at(i, k + 1)]);
            }
        }
    }
    Ok(Some(plainly(&s, &Mesh::from_triangles(p, &tris))))
}

fn buttons(s: &Sheet, trim: Option<&Trim>, n: usize, r: f32) -> Result<Mesh, String> {
    let w = trim.map_or(0., |t| t.placket as f32);
    let high = if w > 0. { s.l.t.max(0.0016) * 1.1 } else { 0. };
    let mut at: Vec<Place> = Vec::new();
    if s.l.wear.open.is_some() {
        // On the wearer's right edge, as far in as the middle of its band.
        at = down(s, trim, n, (w / 2.).max(r * 1.8), false)?;
    } else {
        let (piece, u0, [lo, hi]) = front(s)?;
        let step = (hi - lo - 0.06) / n.max(1) as f32;
        at.extend((0..n).filter_map(|i| s.flat(piece, [u0, hi - 0.022 - step * i as f32])));
    }
    if at.is_empty() {
        return Err("there is no cloth down the front for buttons".into());
    }
    sewn_on(s, at.into_iter().map(|p| (p, high)).collect(), r)
}

/// All the buttons a coat has when it has any: down its front, in two rows on one that is worn open and has many, down each cuff and
/// one on each pocket's flap. Of any other garment the row down its front.
fn rows(s: &Sheet, trim: Option<&Trim>, n: usize, r: f32, files: &Files) -> Result<Mesh, String> {
    let mut all = buttons(s, trim, n, r)?;
    let Some(t) = trim.filter(|t| t.lapels > 0.) else { return Ok(all) };
    let high = s.l.t.max(0.0016) * 1.1;
    let mut at: Vec<(Place, f32)> = Vec::new();
    if t.faced || n >= 6 && s.l.wear.open.is_some_and(|x| x > 0.08) {
        at.extend(down(s, trim, n, r * 1.8 + 0.028, true)?.into_iter().map(|p| (p, 0.)));
    }
    let mut small: Vec<(Place, f32)> = Vec::new();
    let body = Body::of(s.l.wear, files)?;
    if t.cuffs > 0.04 {
        for line in lines(s.l.pattern, "cuff") {
            let mid = mul(line.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / line.len().max(1) as f32);
            let side = if mid[0] > body.bone("pelvis")?[0] { "l" } else { "r" };
            let up = unit(sub(body.bone(&format!("lowerarm_{side}"))?, body.bone(&format!("hand_{side}"))?));
            // Down the outer side of it, behind, where the seam is.
            let out = unit(add(cross(up, [0., if side == "l" { 1. } else { -1. }, 0.]), [0., 0.9, 0.]));
            let Some(p) = line.iter().max_by(|a, b| dot(sub(**a, mid), out).total_cmp(&dot(sub(**b, mid), out))) else { continue };
            let many = ((t.cuffs as f32 - 0.02) / (r * 2.4)).floor().clamp(2., 3.) as usize;
            for i in 0..many {
                let q = add(*p, mul(up, t.cuffs as f32 * (i as f32 + 0.6) / many as f32));
                small.extend(s.nearest(q).map(|p| (p, high)));
            }
        }
    }
    if t.flaps {
        let size = body.size()?;
        for name in t.pockets.iter().filter(|p| *p != "front") {
            for side in [1f32, -1.] {
                let Some((at, h)) = pouch(s, &body, name, (true, t.yoke), side)? else { continue };
                let up = s.upright(&at);
                let low = h / 2. + (0.012 - 0.055 + 0.018) * size;
                small.extend(s.flat(s.piece[at.tri], [at.uv[0] + up[0] * low, at.uv[1] + up[1] * low]).map(|p| (p, high * 2.6 + 0.004 * size)));
            }
        }
    }
    if !at.is_empty() { all.append(&sewn_on(s, at, r)?) }
    // Lapels of another colour are buttoned back.
    if t.faced { all.append(&sewn_at(lapel::studs(s, t.lapels as f32, high)?, r * 0.85)?) }
    if !small.is_empty() { all.append(&sewn_on(s, small, (r * 0.78).max(0.0062))?) }
    Ok(all)
}

/// Where the middle of a pocket is, and how tall it is; none on a side that has none.
fn pouch(s: &Sheet, body: &Body, name: &str, (flaps, yoke): (bool, bool), side: f32) -> Result<Option<(Place, f32)>, String> {
    if side < 0. && name == "chest" && !flaps { return Ok(None) }
    let (p, way, _, h) = place_of(s, body, name, (flaps, yoke))?;
    let middle = (body.bone("thigh_l")?[0] + body.bone("thigh_r")?[0]) / 2.;
    let (p, d) = (sub(p, unit(way)), unit(way));
    let (p, d) = if side > 0. { (p, d) } else { ([2. * middle - p[0], p[1], p[2]], [-d[0], d[1], d[2]]) };
    Ok(s.hit(p, d).map(|at| (at, h)))
}

/// Buttons `r` in radius at places of the cloth, each so high above it.
fn sewn_on(s: &Sheet, at: Vec<(Place, f32)>, r: f32) -> Result<Mesh, String> {
    sewn_at(at.into_iter().map(|(p, high)| { let (z, half) = s.out(&p); (add(p.at, mul(z, half + high - 0.0004)), z) }).collect(), r)
}

/// The same where each is said by its place and the way out there.
fn sewn_at(at: Vec<(V3, V3)>, r: f32) -> Result<Mesh, String> {
    let r = r as f64;
    // A dish with a rounded rim, and in its floor the four holes it is sewn on by.
    let prof = vec![[0., 0.], [r, 0.], [r, r * 0.30], [r * 0.88, r * 0.42], [r * 0.63, r * 0.27], [0., r * 0.27]];
    // A small one has a floor high above the cloth: with a deep one only its rim is seen, as an eyelet.
    let prof = if r > 0.006 { prof } else { vec![[0., 0.], [r * 1.08, 0.], [r * 0.90, r * 0.30], [r * 0.55, r * 0.42], [0., r * 0.46]] };
    let round = |c: [f64; 2], r: f64, n: usize| -> Vec<[f64; 2]> { (0..n).map(|i| { let (s, k) = ((i as f64 + 0.5) / n as f64 * std::f64::consts::TAU).sin_cos(); [c[0] + r * k, c[1] + r * s] }).collect() };
    let holes = [[1., 1.], [-1., 1.], [-1., -1.], [1., -1.]].map(|c| round([c[0] * r * 0.21, c[1] * r * 0.21], r * 0.13, 5)).to_vec();
    let floor = Shape::Sheet { outer: round([0.; 2], r * 0.63, 12), holes, t: r * 0.22, bev: 0., seg: 1 };
    let mut out: Option<Mesh> = None;
    for (o, z) in at {
        let x = unit(cross([0., 0., 1.], z));
        let disc = Shape::Lathe { prof: prof.clone(), seg: 12, rim: if r > 0.006 { vec![2] } else { Vec::new() }, inside: false };
        let m = put(&disc, o, x, cross(z, x), z)?;
        // Of a small one the under side is as dark as it is hidden, and in a picture with a few pixels for all of it that is a black ring.
        // Of a large one neither its under side nor the middle of the dish, where the floor with its holes is: there are thirty on a uniform.
        let mid = |m: &Mesh, t: usize| { let v = m.face_verts(t); let c = mul(v.iter().fold([0.; 3], |a, v| add(a, sub(m.positions[*v as usize], o))), 1. / v.len() as f32); len(sub(c, mul(z, dot(c, z)))) };
        let m = if r > 0.006 { m.select_faces(|t| dot(m.face_normal(t), z) > -0.5 && !(dot(m.face_normal(t), z) > 0.98 && mid(&m, t) < r as f32 * 0.6)).compact() } else { m.select_faces(|t| dot(m.face_normal(t), z) > -0.5).compact() };
        match &mut out { Some(a) => a.append(&m), None => out = Some(m) }
        // The holes of a small one are finer than a thread of the cloth.
        if let Some(a) = out.as_mut().filter(|_| r > 0.006) { let m = put(&floor, add(o, mul(z, r as f32 * 0.05)), x, cross(z, x), z)?; a.append(&m.select_faces(|t| dot(m.face_normal(t), z) > -0.5 && mid(&m, t) < r as f32 * 0.55).compact()) }
    }
    out.ok_or_else(|| "no buttons".into())
}

/// A zip's teeth along a line of places, each way across them, and its pull at the top.
fn zip(s: &Sheet, w: f32) -> Result<Mesh, String> {
    // Each tooth: where, out from the cloth, and along the line down.
    let mut rows: Vec<Vec<(V3, V3, V3)>> = Vec::new();
    let along = |at: &[Place]| -> Vec<(V3, V3, V3)> {
        (0..at.len()).map(|i| {
            let (n, half) = s.out(&at[i]);
            let d = sub(at[(i + 1).min(at.len() - 1)].at, at[i.saturating_sub(1)].at);
            (add(at[i].at, mul(n, half)), n, unit(d))
        }).collect()
    };
    const STEP: f32 = 0.0034;
    let open = s.l.wear.open.is_some();
    if open {
        for line in edges(s) {
            let mut far = vec![0f32];
            line.windows(2).for_each(|p| far.push(far[far.len() - 1] + len(sub(p[1], p[0]))));
            let n = (far[far.len() - 1] / STEP) as usize;
            // Just in from the edge, on the cloth.
            let at: Vec<Place> = (0..n).filter_map(|i| {
                let d = i as f32 * STEP;
                let k = far.partition_point(|f| *f < d).clamp(1, far.len() - 1);
                let q = lerp(line[k - 1], line[k], ((d - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)).clamp(0., 1.));
                s.nearest(q)
            }).collect();
            rows.push(along(&at));
        }
    } else {
        let (piece, u0, [lo, hi]) = front(s)?;
        let n = ((hi - lo - 0.02) / STEP) as usize;
        let at: Vec<Place> = (0..n).filter_map(|i| s.flat(piece, [u0, hi - 0.01 - STEP * i as f32])).collect();
        rows.push(along(&at));
    }
    rows.retain(|r| r.len() > 3);
    if rows.is_empty() {
        return Err("a zip goes down a front, and this garment has no front edge or neckline to find one by".into());
    }
    let tooth = |w: f32| Shape::Box { size: [w as f64, STEP as f64 * 0.62, 0.0022], bev: 0.0004, seg: 1 };
    let mut out: Option<Mesh> = None;
    let mut add_one = |m: Mesh| match &mut out { Some(a) => a.append(&m), None => out = Some(m) };
    for (r, row) in rows.iter().enumerate() {
        for (i, (p, n, down)) in row.iter().enumerate() {
            let x = unit(cross(*down, *n));
            // Two rows that would close into each other: teeth by turns a little each way across.
            let side = if open { if r == 0 { 1. } else { -1. } } else if i % 2 == 0 { 1. } else { -1. };
            let at = add(add(*p, mul(*n, 0.0011)), mul(x, side * w * 0.22));
            add_one(put(&tooth(w * 0.7), at, x, mul(*down, -1.), *n)?);
        }
        // The pull at the top of one, or of the only one.
        if r == 0 {
            let (p, n, down) = row[0];
            let x = unit(cross(down, n));
            add_one(put(&Shape::Box { size: [w as f64 * 1.5, 0.016, 0.0045], bev: 0.0012, seg: 2 }, add(add(p, mul(n, 0.003)), mul(down, 0.01)), x, mul(down, -1.), n)?);
            add_one(put(&Shape::Box { size: [w as f64 * 0.9, 0.02, 0.0016], bev: 0.0006, seg: 1 }, add(add(p, mul(n, 0.0062)), mul(down, 0.028)), x, mul(down, -1.), n)?);
        }
    }
    out.ok_or_else(|| "no zip".into())
}

/// The way round a garment at the waist, `off` out from it, at three heights: tight, as leather is.
fn round(s: &Sheet, body: &Body, w: f32, off: f32) -> Result<Vec<[V3; 3]>, String> {
    let size = body.size()?;
    let waist = lines(s.l.pattern, "waist");
    let hips = mul(add(body.bone("thigh_l")?, body.bone("thigh_r")?), 0.5);
    let (z, tilt) = if waist.is_empty() {
        let spine = body.bone("spine_01").unwrap_or([hips[0], hips[1], hips[2] + 0.1 * size]);
        (spine[2] + 0.03 * size, 0.)
    } else {
        let all: Vec<V3> = waist.into_iter().flatten().collect();
        (all.iter().map(|p| p[2]).sum::<f32>() / all.len() as f32 - w * 0.5 - 0.004, 0.06)
    };
    let mut arm = vec![false; s.l.sheet.vertices()];
    // A sleeve beside the waist is not in it.
    let sleeves: Vec<V3> = s.l.pattern.arms.iter().map(|v| s.l.pattern.at[*v as usize].map(|x| x as f32)).collect();
    if !sleeves.is_empty() {
        let cell = |p: V3| p.map(|x| (x / 0.03).floor() as i32);
        let near: std::collections::HashSet<[i32; 3]> = sleeves.iter().map(|p| cell(*p)).collect();
        s.l.sheet.positions.iter().zip(&mut arm).for_each(|(p, a)| *a = near.contains(&cell(*p)));
    }
    let at = |p: V3| p[2] - z - tilt * (p[1] - hips[1]);
    let mut rings: Vec<Vec<V>> = Vec::new();
    for k in [-1f32, 0., 1.] {
        let h = k * w / 2.;
        let mut pts: Vec<[f64; 2]> = Vec::new();
        for (t, v) in s.tris.iter().enumerate() {
            if v.iter().any(|v| arm[*v as usize]) { continue }
            for i in 0..3 {
                let (a, b) = (v[i] as usize, v[(i + 1) % 3] as usize);
                let (p, q) = (s.l.sheet.positions[a], s.l.sheet.positions[b]);
                let (x, y) = (at(p) - h, at(q) - h);
                if (x > 0.) != (y > 0.) {
                    let c = lerp(p, q, x / (x - y));
                    let (n, half) = s.out(&s.place(t, c));
                    let c = add(c, mul(n, half));
                    pts.push([c[0] as f64, c[1] as f64]);
                }
            }
        }
        if pts.len() < 8 {
            return Err("there is nothing of the garment at the waist for a belt to go round".into());
        }
        let mut l = super::wear::hull(pts);
        // Evenly round it, from the middle of its front: from its foremost point a flat belly sends one of the three rounds off sideways.
        let x = hips[0] as f64;
        let front = (0..l.len()).filter_map(|i| {
            let (a, b) = (l[i], l[(i + 1) % l.len()]);
            ((a[0] > x) != (b[0] > x)).then(|| (i, a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0])))
        }).min_by(|a, b| a.1.total_cmp(&b.1));
        if let Some((i, y)) = front { l.rotate_left(i + 1); l.push([x, y]) }
        let n = l.len();
        let long: f64 = (0..n).map(|i| (l[(i + 1) % n][0] - l[i][0]).hypot(l[(i + 1) % n][1] - l[i][1])).sum();
        const M: usize = 60;
        let (mut i, mut d) = (n - 1, 0.);
        let mut ring = Vec::with_capacity(M);
        for k in 0..M {
            let to = long * k as f64 / M as f64;
            loop {
                let j = (i + 1) % n;
                let e = (l[j][0] - l[i][0]).hypot(l[j][1] - l[i][1]);
                if d + e >= to { let x = (to - d) / e.max(1e-12); ring.push([l[i][0] + (l[j][0] - l[i][0]) * x, l[i][1] + (l[j][1] - l[i][1]) * x, 0.]); break }
                d += e;
                i = j;
            }
        }
        for _ in 0..3 { ring = (0..M).map(|i| std::array::from_fn(|c| (ring[(i + M - 1) % M][c] + 2. * ring[i][c] + ring[(i + 1) % M][c]) / 4.)).collect() }
        // Rounding took it in at the corners: out again until all of the garment is within.
        for _ in 0..2 {
            let was = ring.clone();
            for (i, p) in ring.iter_mut().enumerate() {
                let (a, b) = (was[(i + M - 1) % M], was[(i + 1) % M]);
                let d = [b[0] - a[0], b[1] - a[1]];
                let k = d[0].hypot(d[1]).max(1e-12);
                let out = [d[1] / k, -d[0] / k];
                let past = l.iter().map(|q| (q[0] - p[0]) * out[0] + (q[1] - p[1]) * out[1]).fold(0., f64::max);
                (p[0], p[1]) = (p[0] + out[0] * past, p[1] + out[1] * past);
            }
        }
        rings.push(ring);
    }
    let m = rings[0].len();
    Ok((0..m).map(|i| {
        let (a, b) = (rings[1][(i + m - 1) % m], rings[1][(i + 1) % m]);
        let d = [b[0] - a[0], b[1] - a[1]];
        let l = d[0].hypot(d[1]).max(1e-12);
        let out = [(d[1] / l) as f32, (-d[0] / l) as f32, 0.];
        std::array::from_fn(|k| {
            let p = rings[k][i].map(|x| x as f32);
            let y = p[1] + out[1] * off;
            [p[0] + out[0] * off, y, z + (k as f32 - 1.) * w / 2. + tilt * (y - hips[1])]
        })
    }).collect())
}

fn belt(s: &Sheet, body: &Body, w: f32, t: f32, over: f32) -> Result<Mesh, String> {
    let (inner, outer) = (round(s, body, w, over + 0.0005)?, round(s, body, w - t * 0.5, over + 0.0012 + t)?);
    // Round its section: up the outside, down the inside.
    let loops: Vec<Vec<[f64; 3]>> = inner.iter().zip(&outer).map(|(i, o)| [o[0], o[1], o[2], i[2], i[1], i[0]].map(|p| p.map(|x| x as f64)).to_vec()).collect();
    let (n, k) = (loops.len(), 6);
    let at: Vec<V3> = loops.iter().flatten().map(|p| p.map(|x| x as f32)).collect();
    let id = |i: usize, j: usize| ((i % n) * k + j % k) as u32;
    let (mut tris, mut uv) = (Vec::new(), Vec::new());
    let mut run = 0f32;
    let high = [0., w / 2., w, w + t, w * 1.5 + t, w * 2. + t];
    for i in 0..n {
        let step = len(sub(at[id(i + 1, 1) as usize], at[id(i, 1) as usize]));
        for j in 0..k {
            let v = [high[j], if j + 1 < k { high[j + 1] } else { w * 2. + 2. * t }];
            let q = [(id(i, j), [run, v[0]]), (id(i + 1, j), [run + step, v[0]]), (id(i + 1, j + 1), [run + step, v[1]]), (id(i, j + 1), [run, v[1]])];
            for c in [[0, 1, 2], [0, 2, 3]] {
                tris.push(c.map(|c| q[c].0));
                uv.extend(c.map(|c| q[c].1));
            }
        }
        run += step;
    }
    let mut m = Mesh::from_triangles(at, &tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    Ok(m)
}

fn buckle(s: &Sheet, body: &Body, w: f32, over: f32) -> Result<Mesh, String> {
    let ring = round(s, body, w, over + 0.0055)?;
    let n = ring.len();
    let o = ring[0][1];
    let x = unit(sub(ring[2][1], ring[n - 2][1]));
    let z = unit(sub(ring[0][2], ring[0][0]));
    let y = unit(cross(z, x));
    let (a, b, r) = (w as f64 * 0.62, w as f64 * 0.5 + 0.005, 0.0026);
    let c = r * 2.;
    let pts = vec![[-a + c, -b, 0.], [a - c, -b, 0.], [a, -b + c, 0.], [a, b - c, 0.], [a - c, b, 0.], [-a + c, b, 0.], [-a, b - c, 0.], [-a, -b + c, 0.]];
    // x along the belt, y up it, out of it the third: seen from the front.
    let frame = Shape::Tube { radii: vec![r; pts.len()], pts, seg: 8, cap: true, closed: true };
    let prong = Shape::Tube { pts: vec![[-a, 0., 0.001], [0., 0., 0.0025], [a + 0.002, 0., 0.0022]], radii: vec![0.0016; 3], seg: 6, cap: true, closed: false };
    let out = mul(y, -1.);
    let out = if out[1] < 0. { out } else { mul(out, -1.) };
    let x = cross(z, out);
    let mut m = put(&frame, o, x, z, out)?;
    m.append(&put(&prong, o, x, z, out)?);
    Ok(m)
}

/// What is said of a pocket that is none.
pub fn no_pocket(name: &str) -> String {
    match crate::starlib::nearest(name, POCKETS) {
        Some(n) => format!("no pocket is called {name:?}; did you mean {n}?"),
        None => format!("no pocket is called {name:?}; there is {}", POCKETS.join(", ")),
    }
}


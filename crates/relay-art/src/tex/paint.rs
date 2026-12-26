//! Paint: the layers of a recipe worked out pixel by pixel. Heights first, for all of the
//! picture; then what stands over or under its neighbours is known, which the colours may ask
//! for (dirt in a groove, wear on a crest), and the heights' slopes become the normal map.

use super::again::{Found, Painted, Sum, NOTHING};
use super::bake::{High, Model, Under, NONE};
use super::field::{Batch, Field, Frame, How, Pattern, Probes, Relief, Scene, Small, Worked};
use super::grain::{self, Mark};
use super::orn::{self, Place};
use super::way::{Ground, Laid, Way};
use super::{Kind, Layer, Paint, Rgb};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

type P3 = [f64; 3];

pub struct Ask<'a> {
    pub model: &'a Model<'a>,
    pub high: Option<&'a High>,
    /// The face each pixel is on, two pixels past the pieces' edges too.
    pub faces: &'a [u32],
    /// What each pixel took from the detailed model; empty without one.
    pub hits: &'a [Under],
    pub side: usize,
    pub margin: usize,
    /// What each material slot is called, for what is said of it.
    pub names: Vec<String>,
    /// The coats of each material slot of the detailed model (of the light one without).
    pub layers: Vec<Option<Vec<&'a Layer>>>,
    pub over: Vec<&'a Layer>,
    /// Which field is the red of ORM.
    pub shade: Option<Field>,
    /// The side in metres of a picture that repeats.
    pub tile: Option<f32>,
    /// Patterns kept from an earlier painting of this layout (`Baked`); empty for none.
    pub worked: Vec<(Pattern, Arc<Worked>)>,
    /// The normal map in 16 bits a channel.
    pub deep: bool,
    /// With the fine tiles' picture: the whole set's pixels a metre.
    pub grain: Option<f32>,
    /// The last painting of this layout.
    pub last: Option<Arc<Painted>>,
}

pub struct Done {
    pub files: Vec<(Kind, Arc<Vec<u8>>)>,
    pub probes: Probes,
    pub mean: f32,
    pub dark: f32,
    pub light: f32,
    pub notes: Vec<String>,
    /// To paint it again from.
    pub painted: Option<Painted>,
}

/// Places worked out at once.
const RUN: usize = 256;

fn uses_relief(f: &Field) -> bool {
    let mut any = false;
    f.each(&mut |x| any |= matches!(x, Field::Raised { .. } | Field::Sunk { .. }));
    any
}

/// A layer for a flat picture, where no ray finds anything: near an edge is what stands out of
/// the painted height, and in shade what lies under it.
pub fn flat_layer(l: &Layer) -> Layer {
    fn flat(f: &Field) -> Field {
        let b = |f: &Field| Box::new(flat(f));
        match f {
            Field::Ao(r) => Field::Sunk { wide: r.min(0.05), by: r.min(0.05) * 0.3 }.turned(),
            Field::Cavity(r) => Field::Sunk { wide: *r, by: r * 0.25 },
            Field::Edge(r) => Field::Raised { wide: *r, by: r * 0.25 },
            Field::Thin(_) | Field::Beside { .. } => Field::Num(0.),
            Field::Rim(r) => Field::Raised { wide: *r, by: r * 0.25 },
            Field::Crease(r) => Field::Sunk { wide: *r, by: r * 0.25 },
            Field::Proud(r) => Field::Raised { wide: *r, by: r * 0.25 },
            Field::Op { how, of } => Field::Op { how: *how, of: of.iter().map(flat).collect() },
            Field::Step { of, a, b: to } => Field::Step { of: b(of), a: *a, b: *to },
            Field::Curve { of, points } => Field::Curve { of: b(of), points: points.clone() },
            Field::Wave { of, period } => Field::Wave { of: b(of), period: *period },
            Field::Pow { of, by } => Field::Pow { of: b(of), by: *by },
            f => f.clone(),
        }
    }
    let paint = |p: &Option<Paint>| p.as_ref().map(|p| match p { Paint::Ramp(f, c) => Paint::Ramp(flat(f), c.clone()), p => p.clone() });
    let of = |f: &Option<Field>| f.as_ref().map(flat);
    Layer { color: paint(&l.color), glow: paint(&l.glow), rough: of(&l.rough), metal: of(&l.metal), height: of(&l.height), mask: of(&l.mask), alpha: of(&l.alpha), lean: l.lean.as_ref().map(|l| Box::new(l.each_ref().map(flat))), ..l.clone() }
}

/// How each part of a mesh lies: its middle, and its three ways, the longest first.
pub(crate) fn frames(m: &Mesh) -> Vec<Frame> {
    let part = m.u32s("part");
    let count = part.and_then(|p| p.iter().max()).map_or(1, |x| *x as usize + 1);
    let mut sums = vec![(0f64, [0f64; 3], [0f64; 6]); count];
    let mut ends = vec![[f32::MAX, f32::MIN]; count];
    for f in 0..m.faces() {
        let v = m.face_verts(f);
        let a = m.face_area(f) as f64 / 3.;
        let of = part.map_or(0, |p| p[f] as usize);
        for c in v { let z = m.positions[*c as usize][2]; ends[of] = [ends[of][0].min(z), ends[of][1].max(z)] }
        let s = &mut sums[of];
        for k in 0..3 {
            // The middle of each edge: exact for a flat triangle.
            let (p, q) = (m.positions[v[k] as usize], m.positions[v[(k + 1) % 3] as usize]);
            let p: [f64; 3] = std::array::from_fn(|i| (p[i] as f64 + q[i] as f64) / 2.);
            s.0 += a;
            (0..3).for_each(|i| s.1[i] += a * p[i]);
            for (i, (x, y)) in [(0, 0), (1, 1), (2, 2), (0, 1), (0, 2), (1, 2)].into_iter().enumerate() {
                s.2[i] += a * p[x] * p[y];
            }
        }
    }
    sums.iter().enumerate().map(|(i, (w, p, c))| {
        let w = w.max(1e-12);
        let at = p.map(|x| x / w);
        let cov = |k: usize, x: usize, y: usize| c[k] / w - at[x] * at[y];
        let m = [[cov(0, 0, 0), cov(3, 0, 1), cov(4, 0, 2)], [cov(3, 0, 1), cov(1, 1, 1), cov(5, 1, 2)], [cov(4, 0, 2), cov(5, 1, 2), cov(2, 2, 2)]];
        Frame { at: at.map(|x| x as f32), axes: ways(m), seed: super::noise::hash(i as i32, 11, 5, 77), ends: ends[i] }
    }).collect()
}

/// The three ways of a symmetric matrix, the greatest first (Jacobi's turns).
pub(super) fn ways(mut a: [[f64; 3]; 3]) -> [V3; 3] {
    let mut v = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
    for _ in 0..12 {
        for (p, q) in [(0, 1), (0, 2), (1, 2)] {
            if a[p][q].abs() < 1e-15 {
                continue;
            }
            let t = 0.5 * (2. * a[p][q]).atan2(a[q][q] - a[p][p]);
            let (s, c) = t.sin_cos();
            for r in a.iter_mut() {
                (r[p], r[q]) = (c * r[p] - s * r[q], s * r[p] + c * r[q]);
            }
            let (rp, rq) = (a[p], a[q]);
            a[p] = std::array::from_fn(|k| c * rp[k] - s * rq[k]);
            a[q] = std::array::from_fn(|k| s * rp[k] + c * rq[k]);
            for r in v.iter_mut() {
                (r[p], r[q]) = (c * r[p] - s * r[q], s * r[p] + c * r[q]);
            }
        }
    }
    let mut by: Vec<(f64, V3)> = (0..3).map(|k| (a[k][k], std::array::from_fn(|i| v[i][k] as f32))).collect();
    by.sort_by(|x, y| y.0.total_cmp(&x.0));
    let up = |v: V3| if v.iter().copied().fold(0f32, |m, x| if x.abs() > m.abs() + 1e-4 { x } else { m }) < 0. { mul(v, -1.) } else { v };
    let (x, y) = (up(by[0].1), up(by[1].1));
    [x, y, cross(x, y)]
}

/// The mean of a picture over squares `r` pixels either way, of the places that have one, twice over.
fn blurred(h: &[f32], on: &[u32], side: usize, r: usize, wrap: bool) -> Vec<f32> {
    // Rows, laid down as columns, twice: which is rows and columns, the right way up again.
    let pass = |src: &[f32], w: &[f32]| -> (Vec<f32>, Vec<f32>) {
        let mut rows = vec![(0f32, 0f32); side * side];
        rows.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            let (s, w) = (&src[y * side..(y + 1) * side], &w[y * side..(y + 1) * side]);
            let at = |i: isize| -> Option<usize> { if wrap { Some(i.rem_euclid(side as isize) as usize) } else { (i >= 0 && i < side as isize).then_some(i as usize) } };
            let (mut sum, mut all) = (0f64, 0f64);
            let r = r as isize;
            for i in -r..=r {
                if let Some(i) = at(i) { sum += (s[i] * w[i]) as f64; all += w[i] as f64; }
            }
            for (x, o) in row.iter_mut().enumerate() {
                *o = (if all > 1e-6 { (sum / all) as f32 } else { 0. }, (all / (2 * r + 1) as f64) as f32);
                if let Some(i) = at(x as isize + r + 1) { sum += (s[i] * w[i]) as f64; all += w[i] as f64; }
                if let Some(i) = at(x as isize - r) { sum -= (s[i] * w[i]) as f64; all -= w[i] as f64; }
            }
        });
        let (mut a, mut b) = (vec![0f32; side * side], vec![0f32; side * side]);
        a.par_chunks_mut(side * 16).zip(b.par_chunks_mut(side * 16)).enumerate().for_each(|(k, (a, b))| {
            for y in 0..side {
                for (i, x) in (k * 16..(k * 16 + 16).min(side)).enumerate() {
                    (a[i * side + y], b[i * side + y]) = rows[y * side + x];
                }
            }
        });
        (a, b)
    };
    let w: Vec<f32> = on.par_iter().map(|f| f32::from(*f != NONE)).collect();
    let (a, wa) = pass(h, &w);
    let (b, wb) = pass(&a, &wa);
    let (c, wc) = pass(&b, &wb);
    pass(&c, &wc).0
}

struct Ctx<'a> {
    ask: &'a Ask<'a>,
    /// Metres a pixel on each face.
    metres: Vec<f32>,
    /// Whether any coat asks what the shape was marked with.
    marked: bool,
    /// The flat pieces of the light mesh, when an ornament asks.
    sheets: Option<orn::Sheets>,
    /// Where the cloth of the light mesh was sewn, when a coat asks.
    seams: Option<&'a super::sewn::Seams>,
    /// Which material each pixel is of, and which of them are painted: all without it.
    only: Option<(&'a [u8], &'a [bool])>,
    /// How the grain lies on each piece.
    turns: &'a [[f32; 4]],
    /// What each face of the light mesh is of, where it is wood.
    planks: std::sync::Arc<super::planks::Planks>,
}

impl Ctx<'_> {
    /// Walks a row in runs of one material and piece.
    fn row(&self, y: usize, mut each: impl FnMut(&Batch, &[&Layer], usize)) {
        let a = self.ask;
        let side = a.side;
        let slots = |m: u32| a.layers.get(m as usize).and_then(|l| l.as_ref());
        let mut b = Batch::default();
        let mut coats: Vec<&Layer> = Vec::new();
        crate::jobs::go_on();
        let (mut from, mut last) = (0, (NONE, NONE));
        for x in 0..=side {
            let face = if x < side { a.faces[y * side + x] } else { NONE };
            let face = match self.only { Some((of, some)) if face != NONE && !some.get(of[y * side + x] as usize).copied().unwrap_or(false) => NONE, _ => face };
            let (piece, spot) = if face == NONE {
                (NONE, None)
            } else {
                let (s, out) = a.model.spot(face, side, x as f32 + 0.5, y as f32 + 0.5, false);
                let s = match a.high { Some(h) => h.moved(s, out, &a.hits[y * side + x]), None => s };
                (a.model.layout.piece[face as usize], Some(s))
            };
            let kind = (piece, spot.map_or(NONE, |s| s.mat));
            if !b.p.is_empty() && (kind != last || b.p.len() == RUN) {
                each(&b, &coats, from);
                b.clear();
            }
            let Some(s) = spot else { last = kind; continue };
            if b.p.is_empty() {
                from = x;
                b.px = self.metres[face as usize];
                b.mat = s.mat;
                b.turn = self.turns.get(piece as usize).copied();
                if kind != last {
                    coats.clear();
                    coats.extend(slots(s.mat).into_iter().flatten().chain(&a.over));
                }
            }
            last = kind;
            b.p.push(s.p);
            b.n.push(s.n);
            b.flat.push(s.flat);
            b.uv.push([(x as f32 + 0.5) / side as f32, (y as f32 + 0.5) / side as f32]);
            b.part.push(s.part);
            if let Some(l) = &self.sheets {
                let (_, k) = a.model.points(face, side, x as f32 + 0.5, y as f32 + 0.5);
                let c = face as usize * 3;
                b.lay.push((l.id[face as usize], [0, 1].map(|i| (0..3).map(|j| l.at[c + j][i] * k[j]).sum())));
            }
            if let Some(l) = self.seams {
                let (_, k) = a.model.points(face, side, x as f32 + 0.5, y as f32 + 0.5);
                b.sewn.push(l.place(face as usize, k));
            }
            if let Some(w) = self.planks.of.get(face as usize) { b.wood.push(*w) }
            if self.marked {
                b.of.push(match a.high.zip(a.hits.get(y * side + x).filter(|u| u.face != NONE)) {
                    Some((h, u)) => h.points(u.face, s.p),
                    // What no ray found is the light surface, which has no marks of the detailed one.
                    None if a.high.is_some() => ([0; 3], [0.; 3]),
                    None => a.model.points(face, side, x as f32 + 0.5, y as f32 + 0.5),
                });
            }
            b.at.push((y * side + x) as u32);
        }
    }
}

fn run(f: &Field, b: &Batch, s: &Scene, out: &mut Vec<f32>) {
    out.clear();
    out.resize(b.p.len(), 0.);
    f.run(b, s, out);
}

/// A layer's cover at each place, 0 to 1; false when it is nowhere.
pub(super) fn cover(l: &Layer, b: &Batch, s: &Scene, out: &mut Vec<f32>) -> bool {
    match &l.mask {
        None => { out.clear(); out.resize(b.p.len(), 1.); true }
        Some(m) => {
            run(m, b, s, out);
            let mut any = false;
            out.iter_mut().for_each(|x| { *x = x.clamp(0., 1.); any |= *x > 1e-3; });
            any
        }
    }
}

pub(super) fn colour(p: &Paint, b: &Batch, s: &Scene, scratch: &mut Vec<f32>, out: &mut Vec<V3>) {
    out.clear();
    let one = |c: &Rgb| c.map(|x| x as f32);
    match p {
        Paint::One(c) => out.resize(b.p.len(), one(c)),
        Paint::Scan { of, tint, scale } => match super::scan::Laid::new(of, *scale, s.tile, b.px) {
            Some(l) => out.extend(b.p.iter().zip(&b.n).map(|(p, n)| l.color(tint, *p, *n))),
            None => out.resize(b.p.len(), [0.2; 3]),
        },
        Paint::Ramp(f, c) => {
            run(f, b, s, scratch);
            let c: Vec<V3> = c.iter().map(one).collect();
            out.extend(scratch.iter().map(|t| {
                let t = t.clamp(0., 1.) * (c.len() - 1) as f32;
                let i = (t as usize).min(c.len().saturating_sub(2));
                let (p, q) = (c[i], c[(i + 1).min(c.len() - 1)]);
                std::array::from_fn(|k| p[k] + (q[k] - p[k]) * (t - i as f32))
            }));
        }
    }
}

pub fn seen(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    if x <= 0.003_130_8 { x * 12.92 } else { 1.055 * x.powf(1. / 2.4) - 0.055 }
}

/// Linear light of a colour as it is written (`#8a6b4f` or 0 to 1).
pub fn light(x: f64) -> f64 {
    if x <= 0.040_45 { x / 12.92 } else { ((x + 0.055) / 1.055).powf(2.4) }
}

fn byte(x: f32) -> u8 {
    (x.clamp(0., 1.) * 255. + 0.5) as u8
}

/// Puts on a surface the lines, stitches and stamps that some fields name.
///
/// `worn`: whether each face of the body is of a material that asks for a line, None for all of them.
pub(crate) fn lay(named: &[&Field], px: f32, body: impl Fn() -> Bvh, worn: impl Fn(&Way) -> Option<Vec<bool>>, scene: &mut Scene) -> Vec<f32> {
    let has = |f: &Field| match f { Field::Ornament { of, .. } => of.place != Place::Panels, f => matches!(f, Field::Line { .. } | Field::Stitch { .. } | Field::Stamp { .. }) };
    if !named.iter().any(|f| has(f)) {
        return Vec::new();
    }
    let tree = body();
    // A tree for each set of materials that has lines of its own.
    let mut owns: Vec<(Vec<bool>, Bvh)> = Vec::new();
    let mut laid = |way: &Way| {
        let own = worn(way).map(|w| owns.iter().position(|o| o.0 == w).unwrap_or_else(|| {
            let some = tree.triangles().iter().zip(&w).filter(|(_, w)| **w).map(|(t, _)| *t).collect();
            owns.push((w, Bvh::new(some)));
            owns.len() - 1
        }));
        Laid::new(way, &Ground { all: &tree, own: own.map(|k| &owns[k].1) })
    };
    let (lo, hi) = tree.bounds();
    // The nearest of the surface to a point, and the ways across, up and out there.
    let stands = |at: &P3, up: &P3, dir: &Option<P3>| -> Option<(V3, [V3; 3])> {
        let at = at.map(|x| x as f32);
        let (_, on, t) = tree.nearest(at, len(sub(hi, lo)) * 2. + len(sub(at, lo)))?;
        let [a, b, c] = tree.triangles()[t as usize];
        let z = dir.map_or_else(|| unit(cross(sub(b, a), sub(c, a))), |d| unit(d.map(|x| -x as f32)));
        let up = up.map(|x| x as f32);
        let up = if cross(up, z).iter().all(|x| x.abs() < 1e-3) { [0., 1., 0.] } else { up };
        let x = unit(cross(up, z));
        Some((on, [x, cross(z, x), z]))
    };
    for f in named {
        match f {
            Field::Ornament { of, .. } if of.place != Place::Panels && !scene.sets.iter().any(|s| s.0 == **of) => {
                if let Place::Along(points) = &of.place {
                    if !scene.lines.iter().any(|l| l.is(points)) { scene.lines.push(laid(points)) }
                }
                let found = orn::placed(of, px, &scene.lines, stands);
                scene.sets.push(((**of).clone(), found));
            }
            Field::Line { points, .. } | Field::Stitch { points, .. } if !scene.lines.iter().any(|l| l.is(points)) => scene.lines.push(laid(points)),
            Field::Stamp { at, up, dir, .. } => scene.stamps.extend(stands(at, up, dir).map(|(on, ways)| ((*f).clone(), on, ways))),
            _ => {}
        }
    }
    scene.lines.iter().map(|l| l.lost).collect()
}

pub fn paint(ask: &Ask, probes: Probes) -> Done {
    let side = ask.side;
    let body = ask.high.map_or(ask.model.mesh, |h| &h.mesh);
    let layout = ask.model.layout;
    let mesh = ask.model.mesh;
    let metres: Vec<f32> = (0..mesh.faces()).map(|f| {
        let u = [0, 1, 2].map(|k| layout.uv[f * 3 + k]);
        let flat = ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[1][1] - u[0][1]) * (u[2][0] - u[0][0])).abs() / 2.;
        if flat > 1e-14 { (mesh.face_area(f) / flat).sqrt() / side as f32 } else { 0.001 }
    }).collect();
    let mut sorted: Vec<f32> = metres.iter().zip(&layout.piece).filter(|(_, p)| **p != NONE).map(|(m, _)| *m).collect();
    sorted.sort_unstable_by(f32::total_cmp);
    let px = sorted.get(sorted.len() / 2).copied().unwrap_or(0.001);

    let mut clock = crate::now::clock("painting");
    // Everything the coats name that has to be found on the model once: nothing when it is there from the last painting.
    let again = ask.last.as_ref().and_then(|l| l.again(ask).map(|(some, found)| (l, some, found)));
    // What is on the disk of one says nothing of that: it is found again, but no more is painted for it.
    let there = matches!(&again, Some((_, _, Some(_))));
    let mut scene = Scene { probes, tile: ask.tile, frames: if there { Vec::new() } else { frames(body) }, worked: ask.worked.clone(), ..Default::default() };
    let every: Vec<&Layer> = ask.layers.iter().flatten().flatten().chain(&ask.over).copied().collect();
    let coats: Vec<&Layer> = if there { Vec::new() } else { every.clone() };
    if ask.tile.is_none() && !there {
        let wood = |l: &Layer| l.fields().any(|x| { let mut any = false; x.each(&mut |x| any |= matches!(x, Field::Noise(p) if p.boards > 0.)); any });
        let over = ask.over.iter().any(|l| wood(l));
        let uses: Vec<bool> = ask.layers.iter().map(|l| l.as_ref().is_some_and(|l| over || l.iter().any(|l| wood(l)))).collect();
        let slot = mesh.u32s("mat");
        if uses.contains(&true) { scene.planks = super::planks::Planks::new(mesh, |f| uses.get(slot.map_or(0, |s| s[f] as usize)).copied().unwrap_or(false)).into() }
    }
    let laid = |l: &Layer| l.fields().any(|x| { let mut any = false; x.each(&mut |x| any |= matches!(x, Field::Noise(p) if p.laid == super::field::Lie::Piece)); any });
    if ask.tile.is_none() && coats.iter().any(|l| laid(l)) { scene.turns = super::way::turns(mesh, layout, &frames(mesh), &scene.planks) }
    let mut named: Vec<&Field> = Vec::new();
    for l in &coats {
        for f in l.fields() {
            f.each(&mut |x| if matches!(x, Field::Line { .. } | Field::Stitch { .. } | Field::Stamp { .. } | Field::Ornament { .. } | Field::Raised { .. } | Field::Sunk { .. } | Field::Noise(_)) && !named.contains(&x) { named.push(x) });
        }
    }
    // What the shape was marked with, off the mesh the pictures are made from.
    let marks: Vec<&str> = {
        let mut all: Vec<&str> = Vec::new();
        coats.iter().flat_map(|l| l.fields()).chain(&ask.shade).for_each(|f| f.each(&mut |x| match x {
            Field::Mark(n) if !all.contains(&n.as_str()) => all.push(n),
            Field::Visage(_) if !all.contains(&super::visage::MARKS[0]) => all.extend(super::visage::MARKS),
            _ => {}
        }));
        all
    };
    every.iter().flat_map(|l| l.fields()).chain(&ask.shade).for_each(|f| f.each(&mut |x| if let Field::Visage(v) = x { v.ready() }));
    scene.marks = marks.iter().filter_map(|n| match body.layer(&format!("mark:{n}")).filter(|l| l.domain == Domain::Point).map(|l| &l.data) { Some(Data::F32(v)) => Some((n.to_string(), v.to_vec())), _ => None }).collect();
    let skinned = { let mut any = false; coats.iter().flat_map(|l| l.fields()).for_each(|f| f.each(&mut |x| any |= matches!(x, Field::Hide { of: Some(_), .. }))); any };
    // A beast's locks and scales, strewn over the materials that show them.
    let mut strewn: Vec<(&super::hide::Beast, u8)> = Vec::new();
    let asked = |l: &'_ Layer, each: &mut dyn FnMut(&super::hide::Beast, u8)| l.fields().for_each(|f| f.each(&mut |x| if let Field::Pelt { of, is } = x { if let Some(r) = is.strewn() { each(of, r) } }));
    coats.iter().flat_map(|l| l.fields()).for_each(|f| f.each(&mut |x| if let Field::Pelt { of, is } = x { if let Some(r) = is.strewn() { if !strewn.contains(&(of, r)) { strewn.push((of, r)) } } }));
    // How wide a pixel is on a face of what the pictures are made from: as on the face of the model that lies there.
    let fine = |tris: &[[u32; 3]]| -> Vec<f32> {
        let laid: Vec<usize> = (0..mesh.faces()).filter(|f| layout.piece[*f] != NONE).collect();
        let near = Bvh::new(laid.iter().map(|f| [0, 1, 2].map(|k| mesh.positions[mesh.face_verts(*f)[k] as usize])).collect());
        tris.par_iter().map(|t| {
            let mid = mul(t.iter().fold([0.; 3], |s, v| add(s, body.positions[*v as usize])), 1. / 3.);
            near.nearest(mid, 0.1).map_or(px, |h| metres[laid[h.2 as usize]].clamp(0.2 * px, 5. * px))
        }).collect()
    };
    for (of, r) in strewn {
        let uses: Vec<bool> = ask.layers.iter().map(|l| l.as_ref().is_some_and(|l| l.iter().any(|l| { let mut any = false; asked(l, &mut |o, k| any |= k == r && o == of); any }))).collect();
        let slot = body.u32s("mat");
        let tris: Vec<[u32; 3]> = (0..body.faces()).filter(|f| slot.is_none_or(|s| uses.get(s[*f] as usize).copied().unwrap_or(false))).flat_map(|f| { let v = body.face_verts(f); (1..v.len().max(2) - 1).map(|k| [v[0], v[k], v[k + 1]]).collect::<Vec<_>>() }).collect();
        if r == super::hide::NAP { scene.naps.push((of.clone(), of.nap(&body.positions, &tris, &fine(&tris)))) } else { scene.strewn.push((of.clone(), r, of.strew(r, &body.positions, &tris))) }
    }
    let mut notes = Vec::new();
    // Which faces wear a line: those whose material's coats ask for it.
    let worn = |w: &Way| {
        let asks = |l: &Layer| l.fields().any(|x| { let mut any = false; x.each(&mut |x| any |= match x { Field::Line { points, .. } | Field::Stitch { points, .. } => points == w, Field::Ornament { of, .. } => matches!(&of.place, Place::Along(p) if p == w), _ => false }); any });
        let slot = body.u32s("mat").filter(|_| !ask.over.iter().any(|l| asks(l)))?;
        let uses: Vec<bool> = ask.layers.iter().map(|l| l.as_ref().is_some_and(|l| l.iter().any(|l| asks(l)))).collect();
        let on: Vec<bool> = slot.iter().map(|s| uses.get(*s as usize).copied().unwrap_or(false)).collect();
        (on.iter().any(|x| !x) && on.iter().any(|x| *x)).then_some(on)
    };
    if lay(&named, px, || Bvh::of(body), worn, &mut scene).iter().any(|l| *l > 0.4) {
        notes.push("a line has little of its material under it, and is mostly not there: put it on the material it runs over".into());
    }
    if named.iter().any(|f| matches!(f, Field::Ornament { of, .. } if matches!(&of.place, Place::Along(w) if scene.lines.iter().any(|l| l.inside && l.is(w))))) {
        notes.push("an ornament's along= runs through the inside of what it is on, so that it lies now on one side of it and now on the other: put its points a little outside the side that is meant".into());
    }
    let sheets = named.iter().any(|f| matches!(f, Field::Ornament { of, .. } if of.place == Place::Panels)).then(|| orn::Sheets::new(ask.model));
    for f in &named {
        let Field::Ornament { of, .. } = f else { continue };
        if let Some(sheets) = sheets.as_ref().filter(|_| of.place == Place::Panels && !scene.sets.iter().any(|s| s.0 == **of)) {
            let asks = |l: &Layer| l.fields().any(|x| { let mut any = false; x.each(&mut |x| any |= matches!(x, Field::Ornament { of: o, .. } if o == of)); any });
            let all = ask.over.iter().any(|l| asks(l));
            let uses: Vec<bool> = ask.layers.iter().map(|l| l.as_ref().is_some_and(|l| all || l.iter().any(|l| asks(l)))).collect();
            let found = orn::panels(of, mesh, sheets, &uses, px);
            if found.panels.is_empty() {
                let on: Vec<&str> = ask.names.iter().zip(&uses).filter(|x| *x.1).map(|x| x.0.as_str()).collect();
                notes.push(format!("an ornament on {} found no piece wide enough for it: along=[points] is a band down it, at= and across= one medallion, or a finer line=", if on.is_empty() { "all of it".to_string() } else { on.join(", ") }))
            }
            scene.sets.push(((**of).clone(), found));
        }
        if of.design.line < 2. * px as f64 {
            notes.push(format!("an ornament's lines are {:.1} mm and a pixel is {:.2} mm: too fine to be seen; a larger size= or line=", of.design.line * 1e3, px * 1e3));
        }
    }
    notes.dedup();
    let mut fine: Vec<String> = Vec::new();
    for f in &named {
        if let Field::Noise(p) = f {
            if scene.courses.is_empty() && ask.tile.is_none() && matches!(p.kind, super::field::Kind::Bricks | super::field::Kind::Brick | super::field::Kind::Heads) {
                scene.courses = super::courses::of(body, scene.frames.len());
            }
            if p.finest() < 2. * px as f64 && p.kind != super::field::Kind::Scratches {
                let kind = serde_json::to_value(p.kind).ok().and_then(|v| v.as_str().map(str::to_string)).unwrap_or_default();
                let n = format!("{kind} {:.1} mm", p.finest() * 1e3);
                if !fine.contains(&n) {
                    fine.push(n);
                }
            }
        }
    }
    if !fine.is_empty() {
        let more = if side < 4096 { format!("size={}", side * 2) } else { "dense={...}".to_string() };
        let rest = if fine.len() > 3 { format!(" and {} more", fine.len() - 3) } else { String::new() };
        notes.push(format!("finer than two pixels ({:.2} mm each) and so not to be seen: {}{rest}; larger, or {more}", px * 1e3, fine[..fine.len().min(3)].join(", ")));
    }

    clock.at("what lies on it");
    // Heights.
    let sews = coats.iter().any(|l| l.fields().any(|x| { let mut any = false; x.each(&mut |x| any |= matches!(x, Field::Sewn { .. })); any }));
    scene.seams = sews.then(|| super::sewn::Seams::new(mesh)).flatten();
    // Those of the shape the pictures are of: a sculpted one has creases of its own, and they are not where hands rub.
    let far = if ask.tile.is_none() { super::rim::asked(coats.iter().flat_map(|l| l.fields())) } else { 0. };
    scene.rims = (far > 0.).then(|| super::rim::Rims::new(mesh, far));
    let (mut sheets, mut marked) = (sheets, !scene.marks.is_empty() || skinned);
    let again = again.map(|(last, some, found)| {
        if let Some(found) = found {
            let own = std::mem::take(&mut scene);
            scene = Scene { probes: own.probes, worked: own.worked, ..found.scene };
            (sheets, marked) = (found.sheets, found.marked);
        }
        notes = last.notes.clone();
        (last, some)
    });
    let mut ctx = Ctx { ask, metres, marked, sheets, seams: scene.seams.as_ref(), only: None, turns: &scene.turns, planks: scene.planks.clone() };
    // How high it all stands, though only some of it is painted: what lies in the hollows goes by what is round it.
    let tall = coats.iter().any(|l| l.height.is_some()) && again.as_ref().is_none_or(|a| Painted::stands(ask, &a.1));
    let mut height = if tall { vec![0f32; side * side] } else { Vec::new() };
    if tall {
        height.par_chunks_mut(side).enumerate().for_each_init(|| (Vec::new(), Vec::new()), |(m, h), (y, row)| {
            ctx.row(y, |b, coats, from| {
                let row = &mut row[from..from + b.p.len()];
                for l in coats {
                    let Some(f) = &l.height else {
                        if l.fill > 0. && !l.mask.as_ref().is_some_and(uses_relief) && cover(l, b, &scene, m) {
                            row.iter_mut().zip(m.iter()).for_each(|(r, m)| *r *= 1. - m * l.fill as f32);
                        }
                        continue;
                    };
                    // What stands out is known only once all heights are: such a coat has none.
                    if l.mask.as_ref().is_some_and(uses_relief) || uses_relief(f) || !cover(l, b, &scene, m) {
                        continue;
                    }
                    run(f, b, &scene, h);
                    for ((r, h), m) in row.iter_mut().zip(h.iter()).zip(m.iter()) {
                        *r = *r * (1. - m * l.fill as f32) + h * m;
                    }
                }
            });
        });
        clock.at("heights");
        let fine = (6. * px as f64).max(0.002);
        let mut wides = vec![fine];
        for l in coats.iter().filter(|l| l.level > 0.) {
            if !wides.contains(&l.level) { wides.push(l.level) }
        }
        for f in &named {
            if let Field::Raised { wide, .. } | Field::Sunk { wide, .. } = f {
                if !wides.contains(wide) { wides.push(*wide) }
            }
        }
        scene.relief = wides.iter().map(|w| {
            let r = ((*w as f32 / px / 2.) as usize).clamp(1, side / 4);
            let mut b = blurred(&height, ask.faces, side, r, ask.tile.is_some());
            b.par_iter_mut().zip(&height).for_each(|(b, h)| *b = h - *b);
            (*w, Relief::new(&b))
        }).collect();
    }
    // Water, wax and thick varnish lie level over what they cover, in the hollows first.
    let mut under = None;
    if tall && again.is_none() && coats.iter().any(|l| l.level > 0.) {
        height.par_chunks_mut(side).enumerate().for_each_init(Vec::new, |m, (y, row)| {
            ctx.row(y, |b, coats, from| {
                for l in coats.iter().filter(|l| l.level > 0.) {
                    let Some((_, relief)) = scene.relief.iter().find(|(w, _)| *w == l.level).filter(|_| cover(l, b, &scene, m)) else { continue };
                    for ((h, at), m) in row[from..].iter_mut().zip(&b.at).zip(m.iter()) {
                        *h -= m * relief.at(*at as usize);
                    }
                }
            });
        });
        // And no shade is left in the hollows it filled.
        under = scene.relief.first().map(|(w, _)| {
            let mut b = blurred(&height, ask.faces, side, ((*w as f32 / px / 2.) as usize).clamp(1, side / 4), ask.tile.is_some());
            b.par_iter_mut().zip(&height).for_each(|(b, h)| *b = h - *b);
            (*w, Relief::new(&b))
        });
    }
    let fine = under.as_ref().or(scene.relief.first()).map(|(w, r)| (*w as f32, r));

    clock.at("relief");
    ctx.only = again.as_ref().map(|(l, some)| (&l.kinds[..], &some[..]));
    // Colours, and the ways the surface faces.
    let glows = every.iter().any(|l| l.glow.is_some());
    let clear = every.iter().any(|l| l.alpha.is_some());
    let mut color = vec![0u8; side * side * 3];
    let mut kinds = vec![NOTHING; if again.is_some() { side } else { side * side }];
    let mut there = vec![255u8; if clear { side * side } else { side }];
    let deep = 1 + usize::from(ask.deep);
    let mut normal = vec![128u8; side * side * 3 * deep];
    let mut orm = vec![0u8; side * side * 3];
    let mut glow = vec![0u8; if glows { side * side * 3 } else { side }];
    if let Some((last, _)) = &again {
        let flat = |k: Kind| last.file(k).and_then(|f| pixels(f).ok()).map(|(_, p)| p.into_flattened());
        let ((a, b), (c, d)) = rayon::join(|| rayon::join(|| flat(Kind::Color), || flat(Kind::Orm)), || rayon::join(|| if glows { flat(Kind::Glow) } else { None }, || if clear { last.file(Kind::Color).and_then(|f| holes(f)) } else { None }));
        (color, orm) = (a.expect("a picture of ours"), b.expect("a picture of ours"));
        if let Some(c) = c { glow = c }
        if let Some((_, d)) = d { there = d }
        // Where two stuffs meet, as each was before they were made to share their pixels.
        for (i, c, o) in last.raw.iter() { color[*i as usize * 3..][..3].copy_from_slice(c); orm[*i as usize * 3..][..3].copy_from_slice(o) }
    }
    let piece = |i: usize| -> u32 { match ask.faces[i] { NONE => NONE, f => layout.piece[f as usize] } };
    let slope = |i: usize, f: u32| -> [f32; 2] {
        if !tall {
            return [0.; 2];
        }
        let (x, y) = (i % side, i / side);
        let own = layout.piece[f as usize];
        let near = |dx: isize, dy: isize| -> Option<f32> {
            let (i, j) = (x as isize + dx, y as isize + dy);
            let n = side as isize;
            let j = if ask.tile.is_some() { j.rem_euclid(n) * n + i.rem_euclid(n) } else if i < 0 || j < 0 || i >= n || j >= n { return None } else { j * n + i };
            (piece(j as usize) == own).then(|| height[j as usize])
        };
        let m = ctx.metres[f as usize];
        let one = |a: Option<f32>, b: Option<f32>| match (a, b) {
            (Some(a), Some(b)) => (b - a) / (2. * m),
            (Some(a), None) => (height[i] - a) / m,
            (None, Some(b)) => (b - height[i]) / m,
            _ => 0.,
        };
        // Rows go down, green goes up.
        [one(near(-1, 0), near(1, 0)), one(near(0, 1), near(0, -1))]
    };
    // Which fine tile the coats leave where: looked at in every other pixel of every other row.
    let grain = ask.grain.filter(|_| again.is_none() && coats.iter().any(|l| l.grain.is_some_and(|g| g.0 > 0)));
    let many = ask.layers.len();
    let rows = kinds.par_chunks_mut(if again.is_some() { 1 } else { side }).zip(color.par_chunks_mut(side * 3)).zip(normal.par_chunks_mut(side * 3 * deep)).zip(orm.par_chunks_mut(side * 3)).zip(glow.par_chunks_mut(if glows { side * 3 } else { 1 })).zip(there.par_chunks_mut(if clear { side } else { 1 }));
    let sums: Vec<(Vec<Sum>, Vec<Mark>)> = rows.enumerate().map_init(|| (Vec::new(), Vec::new(), Vec::new()), |(m, v, c), (y, (((((kinds, color), normal), orm), glow), there))| {
        let mut sum = vec![Sum::default(); many + 1];
        let mut marks = if grain.is_some() && grain::looked(y) { vec![Mark::default(); side / 2] } else { Vec::new() };
        ctx.row(y, |b, coats, from| {
            let n = b.p.len();
            // How much of each tile is still to be seen: a coat hides what was under it.
            let mut lies: Vec<(u8, Vec<f32>)> = if marks.is_empty() { Vec::new() } else { vec![(0, vec![1.; n])] };
            let (mut col, mut rough, mut metal, mut lit) = (vec![[0.21f32; 3]; n], vec![0.6f32; n], vec![0f32; n], vec![[0f32; 3]; n]);
            let mut on = vec![1f32; if clear { n } else { 0 }];
            let mut lean: Vec<V3> = Vec::new();
            for l in coats {
                if l.color.is_none() && l.rough.is_none() && l.metal.is_none() && l.glow.is_none() && l.alpha.is_none() && l.lean.is_none() && (l.grain.is_none() || lies.is_empty()) || !cover(l, b, &scene, m) {
                    continue;
                }
                if let Some((tile, _)) = l.grain.filter(|_| !lies.is_empty()) {
                    lies.iter_mut().for_each(|(_, w)| w.iter_mut().zip(m.iter()).for_each(|(w, m)| *w *= 1. - m));
                    match lies.iter_mut().find(|l| l.0 == tile) {
                        Some((_, w)) => w.iter_mut().zip(m.iter()).for_each(|(w, m)| *w += m),
                        None => lies.push((tile, m.clone())),
                    }
                }
                if let Some(p) = &l.color {
                    colour(p, b, &scene, v, c);
                    for ((o, c), m) in col.iter_mut().zip(c.iter()).zip(m.iter()) {
                        *o = std::array::from_fn(|k| o[k] + (if l.multiply { o[k] * c[k] } else { c[k] } - o[k]) * m);
                    }
                }
                for (f, to) in [(&l.rough, &mut rough), (&l.metal, &mut metal)] {
                    if let Some(f) = f {
                        run(f, b, &scene, v);
                        to.iter_mut().zip(v.iter()).zip(m.iter()).for_each(|((o, v), m)| *o += (v - *o) * m);
                    }
                }
                if let Some(f) = &l.alpha {
                    run(f, b, &scene, v);
                    on.iter_mut().zip(v.iter()).zip(m.iter()).for_each(|((o, v), m)| *o += (v - *o) * m);
                }
                // A coat over a pile holds its hairs down.
                if again.is_none() && !lean.is_empty() && l.lean.is_none() && l.grain.is_some() { lean.iter_mut().zip(m.iter()).for_each(|(o, m)| *o = mul(*o, 1. - m)) }
                if let Some(ways) = l.lean.as_ref().filter(|_| again.is_none()) {
                    lean.resize(n, [0.; 3]);
                    for (k, f) in ways.iter().enumerate() {
                        run(f, b, &scene, v);
                        for i in 0..n {
                            let axis = scene.frames.get(b.part[i] as usize).filter(|_| ask.tile.is_none()).map_or(std::array::from_fn(|j| f32::from(j == k)), |f| f.axes[k]);
                            lean[i] = add(lean[i], mul(axis, v[i] * m[i]));
                        }
                    }
                }
                if let Some(p) = &l.glow {
                    colour(p, b, &scene, v, c);
                    for ((o, c), m) in lit.iter_mut().zip(c.iter()).zip(m.iter()) {
                        *o = std::array::from_fn(|k| o[k] + (c[k] - o[k]) * m);
                    }
                }
            }
            if !lies.is_empty() {
                for i in (0..n).filter(|i| grain::looked(from + i)) {
                    marks[(from + i) / 2] = Mark::of(lies.iter().map(|(t, w)| (*t, w[i])));
                }
            }
            match &ask.shade { Some(f) => run(f, b, &scene, v), None => { v.clear(); v.resize(n, 1.) } }
            for i in 0..n {
                let (at, x) = (b.at[i] as usize, (from + i) * 3);
                let c = col[i].map(seen);
                (0..3).for_each(|k| color[x + k] = byte(c[k]));
                let bright = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
                sum[(b.mat as usize).min(many)].add(bright);
                orm[x + 1] = byte(rough[i].clamp(0.03, 1.));
                orm[x + 2] = byte(metal[i]);
                if glows {
                    (0..3).for_each(|k| glow[x + k] = byte(seen(lit[i][k])));
                }
                // How it stands and what shades it is there from the last painting.
                if again.is_some() { continue }
                kinds[from + i] = b.mat.min(NOTHING as u32) as u8;
                // What the painted height itself hides from the sky.
                let small = fine.map_or(1., |(w, r)| 1. - (-r.at(at) / w * 2.5).clamp(0., 0.7));
                // Teeth and mouth are painted shut in behind lips that will part.
                let least = if ask.names.get(b.mat as usize).is_some_and(|n| n == "Teeth" || n == "Mouth") { 0.6 } else { 0. };
                orm[x] = byte((v[i] * small).max(least));
                if clear {
                    there[from + i] = byte(on[i]);
                }
                let base = ask.hits.get(at).map_or([0., 0.], |u| u.n);
                let up = (1. - base[0] * base[0] - base[1] * base[1]).max(0.0025).sqrt();
                let s = slope(at, ask.faces[at]);
                let mut w = unit([base[0] / up - s[0], base[1] / up - s[1], 1.]);
                if let Some(l) = lean.get(i).filter(|l| **l != [0.; 3]) {
                    let [t, k, _] = ask.model.frame(ask.faces[at], side, (at % side) as f32 + 0.5, (at / side) as f32 + 0.5);
                    let k = [dot(*l, t), dot(*l, k)];
                    w = unit([w[0] + k[0] * w[2], w[1] + k[1] * w[2], w[2]]);
                }
                if ask.deep {
                    (0..3).for_each(|k| normal[(x + k) * 2..][..2].copy_from_slice(&(((w[k] * 0.5 + 0.5).clamp(0., 1.) * 65535. + 0.5) as u16).to_be_bytes()));
                } else {
                    (0..3).for_each(|k| normal[x + k] = byte(w[k] * 0.5 + 0.5));
                }
            }
        });
        (sum, marks)
    }).collect();
    clock.at("colours");
    let mut each = vec![Sum::default(); many + 1];
    sums.iter().for_each(|s| each.iter_mut().zip(&s.0).for_each(|(a, b)| a.with(b)));
    // What was not painted again is as bright as it was.
    if let Some((last, some)) = &again { each.iter_mut().zip(&last.sums).enumerate().filter(|(k, _)| !some.get(*k).copied().unwrap_or(false)).for_each(|(_, (a, b))| *a = *b) }
    let mut sum = Sum::default();
    each.iter().for_each(|s| sum.with(s));
    let fine_tiles = grain.map(|density| {
        let marks: Vec<Mark> = sums.into_iter().flat_map(|s| s.1).collect();
        let runs = grain::runs(mesh, layout, &frames(mesh), &ctx.planks, density, &ctx.metres);
        // Of the light mesh; the detailed one's materials go by the same numbers.
        let slot = mesh.u32s("mat");
        let large: Vec<f32> = ask.layers.iter().map(|l| l.iter().flatten().find_map(|l| l.grain).map_or(1., |g| g.1 as f32)).collect();
        let of = |f: u32| { let k = slot.map_or(0, |s| s[f as usize] as usize); (k, large.get(k).copied().unwrap_or(1.)) };
        grain::compose(&marks, ask.faces, side, &runs, &layout.piece, of, ask.margin, ask.tile.is_some())
    });

    let raw = Arc::new(if ask.high.is_some() && ask.tile.is_none() { soften(&mut color, &mut orm, again.as_ref().map_or(&kinds, |(l, _)| &l.kinds), &piece, side) } else { Vec::new() });
    clock.at("fine tiles");

    // Between the pieces: the nearest one's colour, so that smaller copies do not bleed.
    let from = match &again { Some((l, _)) => l.from.clone(), None if ask.tile.is_none() => Arc::new(spread(ask.faces, side, ask.margin)), None => Default::default() };
    if ask.tile.is_none() {
        rayon::join(|| rayon::join(|| fill::<3>(&mut color, &from, None), || if ask.deep { fill(&mut normal, &from, Some([128, 0, 128, 0, 255, 255])) } else { fill(&mut normal, &from, Some([128, 128, 255])) }), || rayon::join(|| fill::<3>(&mut orm, &from, None), || if glows { fill(&mut glow, &from, Some([0; 3])) }));
    }
    // A set none of whose own coats cuts a hole is as solid as ever.
    let clear = clear && there.iter().any(|a| *a < 255);
    if clear {
        if ask.tile.is_none() {
            fill::<1>(&mut there, &from, Some([0]));
        }
        color = color.as_chunks::<3>().0.iter().zip(&there).flat_map(|(c, a)| [c[0], c[1], c[2], *a]).collect();
    }
    clock.at("between the pieces");
    let gray = |v: &[f32], n: usize, on: &dyn Fn(usize) -> bool, lo: f32, hi: f32| -> Vec<u8> {
        let step = n.div_ceil(1024);
        let m = n / step;
        let by = 1. / (hi - lo).max(1e-9);
        let g: Vec<u8> = (0..m * m).map(|i| { let at = (i / m * step) * n + i % m * step; if on(at) { byte((v[at] - lo) * by) } else { 0 } }).collect();
        png(&g, m, png::ColorType::Grayscale)
    };
    if let Some((last, _)) = &again {
        let (a, (b, c)) = rayon::join(|| png(&color, side, if clear { png::ColorType::Rgba } else { png::ColorType::Rgb }), || rayon::join(|| png(&orm, side, png::ColorType::Rgb), || glows.then(|| png(&glow, side, png::ColorType::Rgb))));
        let mut files = last.files.clone();
        // One that came out as it was is the one there was.
        for (k, new) in [(Kind::Color, Some(a)), (Kind::Orm, Some(b)), (Kind::Glow, c)] {
            if let Some((f, new)) = files.iter_mut().find(|f| f.0 == k).zip(new) { if *f.1 != new { f.1 = Arc::new(new) } }
        }
        let [mean, dark, light] = sum.said();
        let Ctx { sheets, marked, .. } = ctx;
        let probes = std::mem::take(&mut scene.probes);
        scene.worked.clear();
        let painted = Some(Painted::new(ask, Found { scene, sheets, marked }, last.kinds.clone(), raw, from, each, files.clone(), notes.clone()));
        return Done { files, probes, mean, dark, light, notes, painted };
    }
    let mut files: Vec<(Kind, Arc<Vec<u8>>)> = Vec::new();
    let ((a, b), (c, d)) = rayon::join(|| rayon::join(|| png(&color, side, if clear { png::ColorType::Rgba } else { png::ColorType::Rgb }), || if ask.deep { png_deep(&normal, side) } else { png(&normal, side, png::ColorType::Rgb) }), || rayon::join(|| png(&orm, side, png::ColorType::Rgb), || glows.then(|| png(&glow, side, png::ColorType::Rgb))));
    files.extend([(Kind::Color, Arc::new(a)), (Kind::Normal, Arc::new(b)), (Kind::Orm, Arc::new(c))]);
    files.extend(d.map(|d| (Kind::Glow, Arc::new(d))));
    if tall {
        let (lo, hi) = height.par_iter().fold(|| (0f32, 0f32), |a, h| (a.0.min(*h), a.1.max(*h))).reduce(|| (0., 0.), |a, b| (a.0.min(b.0), a.1.max(b.1)));
        files.push((Kind::Height, Arc::new(gray(&height, side, &|i| ask.faces[i] != NONE, lo, hi))));
    }
    if let Some((_, Small { side, v })) = scene.probes.iter().find(|(f, _)| matches!(f, Field::Edge(_))) {
        files.push((Kind::Edge, Arc::new(gray(v, *side, &|_| true, 0., 1.))));
    }
    files.extend(fine_tiles.map(|g| (Kind::Grain, Arc::new(g))));
    let [mean, dark, light] = sum.said();
    let Ctx { sheets, marked, .. } = ctx;
    let probes = std::mem::take(&mut scene.probes);
    scene.worked.clear();
    let painted = (ask.tile.is_none() && many < NOTHING as usize).then(|| Painted::new(ask, Found { scene, sheets, marked }, Arc::new(kinds), raw, from, each, files.clone(), notes.clone()));
    Done { files, probes, mean, dark, light, notes, painted }
}

/// A pixel is of one stuff alone, so what is printed on a side, or stands on it in the detailed shape only, would end in
/// steps. Where two stuffs meet on one piece, each pixel takes its share of those round it. Gives back what those pixels were.
fn soften(color: &mut [u8], orm: &mut [u8], kinds: &[u8], piece: &(impl Fn(usize) -> u32 + Sync), side: usize) -> Vec<super::again::Raw> {
    if side < 3 || kinds.len() != side * side { return Vec::new() }
    let raw: Vec<super::again::Raw> = (1..side - 1).into_par_iter().flat_map_iter(|y| (1..side - 1).map(move |x| y * side + x))
        .filter(|&i| kinds[i] != NOTHING && [i - 1, i + 1, i - side, i + side].iter().any(|&j| kinds[j] != NOTHING && kinds[j] != kinds[i] && piece(j) == piece(i)))
        .map(|i| (i as u32, [0, 1, 2].map(|k| color[i * 3 + k]), [0, 1, 2].map(|k| orm[i * 3 + k]))).collect();
    let mixed: Vec<[[u8; 3]; 2]> = raw.par_iter().map(|(i, _, _)| {
        let i = *i as usize;
        let (mut sums, mut all) = ([[0f32; 3]; 2], 0f32);
        for (dy, wy) in [(0, 1.), (1, 2.), (2, 1.)] { for (dx, wx) in [(0, 1.), (1, 2.), (2, 1.)] {
            let j = i + dy * side + dx - side - 1;
            if kinds[j] == NOTHING || piece(j) != piece(i) { continue }
            let w = wx * wy;
            all += w;
            for k in 0..3 { sums[0][k] += w * color[j * 3 + k] as f32; sums[1][k] += w * orm[j * 3 + k] as f32 }
        } }
        sums.map(|s| s.map(|x| (x / all + 0.5) as u8))
    }).collect();
    for ((i, _, _), [c, o]) in raw.iter().zip(&mixed) {
        color[*i as usize * 3..][..3].copy_from_slice(c);
        orm[*i as usize * 3..][..3].copy_from_slice(o);
    }
    raw
}

/// For each pixel, the nearest that is painted within `margin`, or none.
pub(super) fn spread(faces: &[u32], side: usize, margin: usize) -> Vec<u32> {
    let mut at: Vec<u32> = faces.par_iter().enumerate().map(|(i, f)| if *f == NONE { NONE } else { i as u32 }).collect();
    let mut had = at.clone();
    for step in 0..margin.saturating_sub(1) {
        had.par_iter_mut().zip(&at).for_each(|(h, a)| *h = *a);
        at.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            for (x, p) in row.iter_mut().enumerate().filter(|(_, p)| **p == NONE) {
                let look = |dx: i32, dy: i32| -> u32 {
                    let (i, j) = (x as i32 + dx, y as i32 + dy);
                    if i < 0 || j < 0 || i >= side as i32 || j >= side as i32 { NONE } else { had[j as usize * side + i as usize] }
                };
                // Straight, and across every other time: as round as steps get.
                let four = [(-1, 0), (1, 0), (0, -1), (0, 1)].into_iter();
                let more = [(-1, -1), (1, -1), (-1, 1), (1, 1)].into_iter().take(if step % 2 == 1 { 4 } else { 0 });
                *p = four.chain(more).map(|(a, b)| look(a, b)).find(|n| *n != NONE).unwrap_or(NONE);
            }
        });
    }
    at
}

fn fill<const N: usize>(img: &mut [u8], from: &[u32], rest: Option<[u8; N]>) {
    let rest = rest.unwrap_or_else(|| {
        let (n, s) = img.as_chunks::<N>().0.par_iter().zip(from).enumerate().filter(|(i, (_, f))| **f == *i as u32).fold(|| (0u64, [0u64; N]), |a, (_, (p, _))| (a.0 + 1, std::array::from_fn(|k| a.1[k] + p[k] as u64))).reduce(|| (0, [0; N]), |a, b| (a.0 + b.0, std::array::from_fn(|k| a.1[k] + b.1[k])));
        s.map(|x| (x / n.max(1)) as u8)
    });
    let had = img.to_vec();
    let had = had.as_chunks::<N>().0;
    img.as_chunks_mut::<N>().0.par_iter_mut().zip(from).enumerate().for_each(|(i, (p, f))| {
        if *f != i as u32 {
            *p = if *f == NONE { rest } else { had[*f as usize] };
        }
    });
}

pub fn png(data: &[u8], side: usize, color: png::ColorType) -> Vec<u8> {
    written(data, side, data.len() / side / color.samples(), color, png::BitDepth::Eight)
}

/// Three channels of 16 bits, the high byte first.
fn png_deep(data: &[u8], side: usize) -> Vec<u8> {
    written(data, side, data.len() / side / 6, png::ColorType::Rgb, png::BitDepth::Sixteen)
}

fn written(data: &[u8], wide: usize, tall: usize, color: png::ColorType, depth: png::BitDepth) -> Vec<u8> {
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, wide as u32, tall as u32);
    e.set_color(color);
    e.set_depth(depth);
    e.set_compression(png::Compression::Fast);
    e.write_header().and_then(|mut w| w.write_image_data(data)).expect("a picture in memory");
    out
}

/// A picture's pixels: width, and red, green and blue of each (a grey one three times over).
pub fn pixels(bytes: &[u8]) -> Result<(usize, Vec<[u8; 3]>), String> {
    let mut d = png::Decoder::new(std::io::Cursor::new(bytes));
    d.set_transformations(png::Transformations::normalize_to_color8());
    let mut r = d.read_info().map_err(|e| e.to_string())?;
    let mut buf = vec![0; r.output_buffer_size().ok_or("too large")?];
    let i = r.next_frame(&mut buf).map_err(|e| e.to_string())?;
    let n = i.color_type.samples();
    Ok((i.width as usize, buf[..i.buffer_size()].chunks_exact(n).map(|p| if n < 3 { [p[0]; 3] } else { [p[0], p[1], p[2]] }).collect()))
}

/// How much of each pixel of a picture is there, and its width; none where it does not say.
pub fn holes(bytes: &[u8]) -> Option<(usize, Vec<u8>)> {
    let mut r = png::Decoder::new(std::io::Cursor::new(bytes)).read_info().ok()?;
    let mut buf = vec![0; r.output_buffer_size()?];
    let i = r.next_frame(&mut buf).ok()?;
    (i.color_type == png::ColorType::Rgba).then(|| (i.width as usize, buf[..i.buffer_size()].as_chunks::<4>().0.iter().map(|p| p[3]).collect()))
}

/// The pixels of a colour picture of ours from 0 to 255, as fine as they are written.
pub fn fine_pixels(bytes: &[u8]) -> Vec<[f32; 3]> {
    match deep(bytes) {
        Some((_, v)) => v.as_chunks::<6>().0.iter().map(|p| std::array::from_fn(|k| u16::from_be_bytes([p[k * 2], p[k * 2 + 1]]) as f32 / 257.)).collect(),
        None => pixels(bytes).map(|(_, p)| p.iter().map(|p| p.map(f32::from)).collect()).unwrap_or_default(),
    }
}

/// The side and bytes of a picture with 16 bits a channel; none of any other.
fn deep(bytes: &[u8]) -> Option<(usize, Vec<u8>)> {
    let mut r = png::Decoder::new(std::io::Cursor::new(bytes)).read_info().ok()?;
    if r.info().bit_depth != png::BitDepth::Sixteen || r.info().color_type != png::ColorType::Rgb {
        return None;
    }
    let mut buf = vec![0; r.output_buffer_size()?];
    r.next_frame(&mut buf).ok()?;
    Some((r.info().width as usize, buf))
}

/// The same normal map with green down, as DirectX and Unreal have it.
pub fn green_down(bytes: &[u8]) -> Vec<u8> {
    if let Some((side, mut v)) = deep(bytes) {
        v.as_chunks_mut::<6>().0.iter_mut().for_each(|p| (p[2], p[3]) = (!p[2], !p[3]));
        return png_deep(&v, side);
    }
    let Ok((side, p)) = pixels(bytes) else { return bytes.to_vec() };
    let flat: Vec<u8> = p.iter().flat_map(|p| [p[0], 255 - p[1], p[2]]).collect();
    png(&flat, side, png::ColorType::Rgb)
}

/// What a sum of fields adds up to, for presets: `a` where `t` is 0 and `b` where it is 1.
pub fn between(t: Field, a: f64, b: f64) -> Field {
    Field::Op { how: How::Add, of: vec![Field::Num(a), t * (b - a)] }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_mesh::math::dot;

    #[test]
    fn a_long_thing_lies_along_its_grain() {
        let mut m = crate::shapes::part_mesh(&crate::recipe::Part { shape: crate::recipe::Shape::Box { size: [0.1, 1., 0.05], bev: 0., seg: 1 }, mat: "A".into(), inside: None, xf: relay_mesh::math::Xf::IDENTITY, grain: 0, uv: crate::recipe::Uv::Box, uvscale: 1., wear_all: 0., offset: false, span: Default::default() }, "A", 0, 0, 0, &Default::default()).unwrap();
        m = m.triangulate();
        let f = frames(&m);
        assert!(dot(f[0].axes[0], [0., 1., 0.]) > 0.999 && dot(f[0].axes[1], [1., 0., 0.]) > 0.999, "{:?}", f[0]);
        assert!(len(f[0].at) < 1e-5);
    }

    #[test]
    fn a_blur_keeps_a_flat_picture_flat_and_wraps() {
        let on = vec![0u32; 64 * 64];
        let h: Vec<f32> = (0..64 * 64).map(|i| (i % 64) as f32).collect();
        let b = blurred(&vec![2.; 64 * 64], &on, 64, 5, false);
        assert!(b.iter().all(|x| (x - 2.).abs() < 1e-4));
        let b = blurred(&h, &on, 64, 3, true);
        assert!((b[32 * 64 + 30] - 30.).abs() < 1e-3 && b[32 * 64] > 10.);
    }
}

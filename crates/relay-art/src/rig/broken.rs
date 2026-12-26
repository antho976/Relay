//! What is broken to the eye in a posed body: skin in shards, cloth drawn out between two legs, a layer that shows
//! through a hole in the one over it, a seam come open, a piece that hangs in the air. A bone's angle says none of it,
//! nor does how deep one thing is in another, so it is looked at: the body is drawn from round it, a face's number a
//! pixel, in the poses of a clip that differ, and what is counted is the area those pictures show.

use super::advice::{self, How};
use super::{Clip, Figure};
use crate::check::{Finding, Severity};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// A pixel, in metres of a person's body.
const PIXEL: f32 = 0.004;
/// From where it is looked at: degrees round it and down on it.
pub const VIEWS: [[f32; 2]; 10] = [[0., 8.], [45., 25.], [90., 8.], [135., 25.], [180., 8.], [225., 25.], [270., 8.], [315., 25.], [20., 62.], [200., -20.]];

/// What each is called, and how much of what is seen from there counts: few look from the ceiling, and nobody who stands from the floor.
const FROM: [(&str, f32); 10] = [("the front", 1.), ("its front left", 1.), ("its left", 1.), ("its back left", 1.), ("behind", 1.), ("its back right", 1.), ("its right", 1.), ("its front right", 1.), ("above", 0.4), ("below", 0.08)];

/// Drawn out so many times its length a face is a smear or a web; a limb lifted high draws the skin beside it out to three.
const DRAWN: f32 = 4.;

/// So many blades side by side are a crumple; fewer are where a crease ends.
const CRUMPLED: usize = 6;

/// So many square centimetres are told of, and so many a person sees at two metres.
const LEAST: f32 = 3.;
const MUCH: f32 = 5.;

/// What stays the same of a body in all its poses.
pub struct Whole<'a> {
    pub f: &'a Figure,
    /// How large it is, a person 1.
    pub k: f32,
    /// How wide a pixel of the pictures is, in metres.
    px: f32,
    pub tris: Vec<[u32; 3]>,
    pub part: Vec<u32>,
    /// Which garment or plate each face is of, 0 none.
    pub layer: Vec<u32>,
    /// Which layer lies over it at rest, well in from that one's edges.
    pub over: Vec<u32>,
    /// Its edges at rest: how long the first is, and where the third corner is beside it.
    flat: Vec<[f32; 3]>,
    /// Faces that meet in an edge and are nearly level at rest.
    level: Vec<[u32; 2]>,
    /// Of a piece that is all edge: a lock of hair, a leaf, whose back is seen as its front is.
    pub leafy: Vec<bool>,
    /// The piece each face is of: what hangs together, or lies edge on edge.
    pub piece: Vec<u32>,
    /// Faces on the inside of a garment, its lip with them; what is sewn on one has neither side, and is outside.
    pub inside: Vec<bool>,
    /// Pieces of one thickness, whose back is seen at rest already: a cape, a flag.
    thin: Vec<u32>,
    /// Pieces of which anything is seen at rest.
    shown: Vec<u32>,
    /// Edges that lie on another's at rest, as pairs of points: a seam that is no more than that.
    seams: Vec<[[u32; 2]; 2]>,
    /// Layers up to this one are garments, those after it plates.
    garments: u32,
    /// Faces of a plate at its own edge.
    hem: Vec<bool>,
    /// How each part was put on.
    hows: Vec<How>,
    /// Of each lock or tuft by its first face: its points, the first where it is measured from, and how long it is at rest.
    locks: Vec<(u32, Vec<u32>, f32)>,
}

fn side(t: &[u32; 3], i: usize) -> [u32; 2] { let (a, b) = (t[i], t[(i + 1) % 3]); [a.min(b), a.max(b)] }

/// How far the points of a piece go from its first one.
fn reach(l: &[u32], at: &[V3]) -> f32 { l.iter().map(|v| len(sub(at[*v as usize], at[l[0] as usize]))).fold(0., f32::max) }

fn normal(t: &[u32; 3], at: &[V3]) -> V3 { let [a, b, c] = t.map(|v| at[v as usize]); cross(sub(b, a), sub(c, a)) }

fn root(up: &mut [u32], mut x: u32) -> u32 {
    while up[x as usize] != x { up[x as usize] = up[up[x as usize] as usize]; x = up[x as usize] }
    x
}

/// How the faces hang together.
struct Joined {
    piece: Vec<u32>,
    leafy: Vec<bool>,
    seams: Vec<[[u32; 2]; 2]>,
}

fn joined(tris: &[[u32; 3]], sides: &[([u32; 2], u32)], at: &[V3], k: f32) -> Joined {
    let mut up: Vec<u32> = (0..tris.len() as u32).collect();
    let mut join = |a: u32, b: u32| { let (a, b) = (root(&mut up, a), root(&mut up, b)); up[a.max(b) as usize] = a.min(b) };
    let mut open: Vec<([u32; 2], u32)> = Vec::new();
    for c in sides.chunk_by(|a, b| a.0 == b.0) {
        if c.len() == 1 { open.push(c[0]) }
        c.windows(2).for_each(|w| join(w[0].1, w[1].1));
    }
    // Open edges that lie on one another, by the places of their ends.
    let cell = |v: u32| at[v as usize].map(|x| (x / (2e-4 * k)).round() as i32);
    let mut placed: Vec<([[i32; 3]; 2], [u32; 2], u32)> = open.iter().map(|(e, t)| { let [a, b] = e.map(cell); if a <= b { ([a, b], *e, *t) } else { ([b, a], [e[1], e[0]], *t) } }).filter(|x| x.0[0] != x.0[1]).collect();
    placed.sort_unstable();
    let mut seams = Vec::new();
    let mut shut = vec![0u32; tris.len()];
    for c in placed.chunk_by(|a, b| a.0 == b.0) {
        for w in c.windows(2) { seams.push([w[0].1, w[1].1]); join(w[0].2, w[1].2) }
        if c.len() > 1 { c.iter().for_each(|x| shut[x.2 as usize] += 1) }
    }
    let piece: Vec<u32> = (0..tris.len() as u32).map(|t| root(&mut up, t)).collect();
    let (mut all, mut edge) = (vec![0u32; tris.len()], vec![0u32; tris.len()]);
    piece.iter().for_each(|r| all[*r as usize] += 1);
    open.iter().for_each(|(_, t)| edge[piece[*t as usize] as usize] += 1);
    shut.iter().enumerate().for_each(|(t, n)| edge[piece[t] as usize] -= n);
    let leafy = piece.iter().map(|r| edge[*r as usize] * 6 > all[*r as usize]).collect();
    Joined { piece, leafy, seams }
}

impl<'a> Whole<'a> {
    pub fn new(f: &'a Figure) -> Whole<'a> {
        let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
        let at = &f.mesh.positions;
        // A door on two bones is as large as its mesh is, whatever is between them.
        let (mut lo, mut hi) = ([0f32; 3], [0f32; 3]);
        if let Some(p) = at.first() { (lo, hi) = at.iter().fold((*p, *p), |(l, h), p| (std::array::from_fn(|i| l[i].min(p[i])), std::array::from_fn(|i| h[i].max(p[i])))) }
        let long = (0..3).map(|i| hi[i] - lo[i]).fold(0., f32::max);
        let k = super::poke::size(f).max((long * 0.28).min(1.));
        let px = (PIXEL * k).max(long / 1500.);
        let of = |n: &str| f.mesh.u32s(n).map_or_else(|| vec![0; tris.len()], <[u32]>::to_vec);
        let (part, worn, plate) = (of("part"), of("worn"), of("plate"));
        // A garment by its number, a plate by its own after them.
        let most = worn.iter().map(|w| w / 2).max().unwrap_or(0);
        let mut plates: Vec<u32> = part.iter().zip(&plate).filter(|(_, p)| **p > 0).map(|(k, _)| *k).collect();
        plates.sort_unstable();
        plates.dedup();
        let layer: Vec<u32> = (0..tris.len()).map(|t| if plate[t] > 0 { most + 1 + plates.binary_search(&part[t]).unwrap_or(0) as u32 } else { worn[t] / 2 }).collect();
        let flat = tris.par_iter().map(|t| {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let (e, g) = (sub(b, a), sub(c, a));
            let l = len(e);
            let x = dot(e, g) / l.max(1e-9);
            [l.max(5e-4 * k), x, (dot(g, g) - x * x).max(0.).sqrt().max(5e-4 * k)]
        }).collect();
        // ---- which faces meet
        let mut sides: Vec<([u32; 2], u32)> = tris.iter().enumerate().flat_map(|(n, t)| (0..3).map(move |i| (side(t, i), n as u32))).collect();
        sides.par_sort_unstable();
        // A splinter of a face, as a thinned body has them, turns with the least move of a corner, and no one sees it.
        let sliver: Vec<bool> = tris.iter().map(|t| { let n = len(normal(t, at)); (0..3).any(|i| { let e = sub(at[t[(i + 1) % 3] as usize], at[t[i] as usize]); n < 0.12 * dot(e, e) }) }).collect();
        let level = sides.windows(2).filter(|w| w[0].0 == w[1].0).map(|w| [w[0].1, w[1].1]).filter(|p| p.iter().all(|t| !sliver[*t as usize])).filter(|[a, b]| dot(unit(normal(&tris[*a as usize], at)), unit(normal(&tris[*b as usize], at))) > 0.5).collect();
        let Joined { piece, leafy, seams } = joined(&tris, &sides, at, k);
        let outer: std::collections::HashSet<u32> = (0..tris.len()).filter(|t| worn[*t] > 0 && worn[*t].is_multiple_of(2)).map(|t| piece[t]).collect();
        let inside = (0..tris.len()).map(|t| worn[t] % 2 == 1 && outer.contains(&piece[t])).collect();
        let mut w = Whole { f, k, px, tris, part, layer, over: Vec::new(), flat, level, leafy, piece, inside, thin: Vec::new(), shown: Vec::new(), seams, garments: most, hem: Vec::new(), locks: Vec::new(), hows: advice::hows(f) };
        (w.over, w.hem) = w.covered(&worn, &plate, most + plates.len() as u32);
        (w.shown, w.thin) = w.thin();
        // Within a lock of hair is hair.
        let hair: Vec<u32> = (0..w.tris.len()).filter(|t| w.piece[*t] == *t as u32 && hairy(&w.name(*t))).map(|t| t as u32).collect();
        if !hair.is_empty() {
            let mut own: std::collections::BTreeMap<u32, Vec<u32>> = hair.iter().map(|p| (*p, w.tris[*p as usize].to_vec())).collect();
            for (t, p) in w.piece.iter().enumerate() { if let Some(l) = own.get_mut(p) { l.extend(w.tris[t]) } }
            w.locks = own.into_iter().map(|(p, l)| { let long = reach(&l, at); (p, l, long.max(1e-3 * k)) }).collect();
        }
        w.thin.extend(hair);
        w.thin.sort_unstable();
        w
    }

    /// Pieces that are seen at rest, and of them those whose back is a good part of it.
    fn thin(&self) -> (Vec<u32>, Vec<u32>) {
        let seen: Vec<Vec<(u32, bool)>> = VIEWS.par_iter().map(|v| {
            let p = picture(&self.tris, &self.f.mesh.positions, *v, self.px);
            p.id.iter().filter(|i| **i > 0).map(|i| (self.piece[(i / 2) as usize - 1], i % 2 == 1)).collect()
        }).collect();
        let mut sum: std::collections::BTreeMap<u32, [usize; 2]> = Default::default();
        seen.iter().flatten().for_each(|(p, back)| sum.entry(*p).or_default()[usize::from(*back)] += 1);
        (sum.keys().copied().collect(), sum.into_iter().filter(|(_, [front, back])| back * 12 > *front).map(|(p, _)| p).collect())
    }

    /// Whether a face's back should not be seen.
    pub fn shut(&self, t: usize) -> bool { !self.leafy[t] && self.thin.binary_search(&self.piece[t]).is_err() }

    /// Which layer is over each face at rest: straight out from it, near, and not by an edge of it. And which faces of
    /// the plates are by their own edge.
    fn covered(&self, worn: &[u32], plate: &[u32], layers: u32) -> (Vec<u32>, Vec<bool>) {
        let (at, k) = (&self.f.mesh.positions, self.k);
        let up = super::smooth_normals(&self.f.mesh);
        let mut over = vec![0u32; self.tris.len()];
        let mut hem = vec![false; self.tris.len()];
        let mid = |t: usize| { let [a, b, c] = self.tris[t].map(|v| at[v as usize]); mul(add(add(a, b), c), 1. / 3.) };
        for l in 1..=layers {
            let own: Vec<usize> = (0..self.tris.len()).filter(|t| self.layer[*t] == l && worn[*t].is_multiple_of(2) && plate[*t] != u32::MAX).collect();
            if own.is_empty() { continue }
            let mut sides: Vec<([u32; 2], u32)> = own.iter().flat_map(|t| (0..3).map(|i| (side(&self.tris[*t], i), *t as u32))).collect();
            sides.par_sort_unstable();
            // A hem goes up an arm by some; a plate stays as it is.
            let (iron, near) = if plate[own[0]] > 0 { (true, 0.012) } else { (false, 0.05) };
            let tree = Bvh::new(own.iter().map(|t| self.tris[*t].map(|v| at[v as usize])).collect());
            // Where a lame's edge lies on the next lame the plate goes on.
            let on = |[a, b]: [V3; 2], t: usize| iron && {
                let n = unit(normal(&self.tris[t], at));
                [n, mul(n, -1.)].iter().any(|n| tree.ray(add(mul(add(a, b), 0.5), mul(*n, 5e-4 * k)), *n, 0.015 * k).is_some_and(|h| plate[own[h.tri as usize]] != plate[t]))
            };
            let edge = Bvh::new(sides.chunk_by(|a, b| a.0 == b.0).filter(|c| c.len() == 1).map(|c| (c[0].0.map(|v| at[v as usize]), c[0].1 as usize)).filter(|(e, t)| !on(*e, *t)).map(|([a, b], _)| [a, b, b]).collect());
            if iron { (0..self.tris.len()).filter(|t| self.layer[*t] == l).for_each(|t| hem[t] = edge.nearest(mid(t), near * k).is_some()) }
            let hit: Vec<bool> = (0..self.tris.len()).into_par_iter().with_min_len(512).map(|t| {
                if self.layer[t] == l || worn[t] % 2 == 1 { return false }
                let p = mid(t);
                let out = unit(self.tris[t].iter().fold([0.; 3], |s, v| add(s, up[*v as usize])));
                tree.ray(sub(p, mul(out, 0.001 * k)), out, 0.08 * k).is_some_and(|h| {
                    let [a, b, c] = self.tris[own[h.tri as usize]].map(|v| at[v as usize]);
                    dot(out, cross(sub(b, a), sub(c, a))) > 0. && edge.nearest(add(p, mul(out, h.t)), near * k).is_none()
                })
            }).collect();
            hit.iter().zip(&mut over).filter(|(h, _)| **h).for_each(|(_, o)| *o = l);
        }
        (over, hem)
    }

    /// How many times as long as at rest each face is, along the way it is drawn out most. A tuft of fur is a blade a
    /// millimetre wide at its root, of which the least move makes ten: that is as long as all of it is.
    pub fn drawn(&self, at: &[V3]) -> Vec<f32> {
        let mut out = self.faces_drawn(at);
        if self.locks.is_empty() { return out }
        let of: std::collections::HashMap<u32, f32> = self.locks.par_iter().map(|(p, l, long)| (*p, reach(l, at) / long)).collect();
        out.iter_mut().zip(&self.piece).for_each(|(x, p)| if let Some(l) = of.get(p) { *x = *l });
        out
    }

    fn faces_drawn(&self, at: &[V3]) -> Vec<f32> {
        self.tris.par_iter().with_min_len(4096).zip(&self.flat).map(|(t, [l, x, y])| {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let (e, g) = (mul(sub(b, a), 1. / l), sub(c, a));
            let g = mul(sub(g, mul(e, *x)), 1. / y);
            let (p, q, r) = (dot(e, e), dot(g, g), dot(e, g));
            ((p + q) / 2. + ((p - q) / 2.).hypot(r)).sqrt()
        }).collect()
    }

    /// Faces that were level with one beside them and now make a blade with it, 1; or stand up from it, 2.
    pub fn folded(&self, at: &[V3]) -> Vec<u8> {
        let n: Vec<V3> = self.tris.par_iter().with_min_len(4096).map(|t| unit(normal(t, at))).collect();
        let mut out = vec![0; self.tris.len()];
        let mid = |t: u32| { let [a, b, c] = self.tris[t as usize].map(|v| at[v as usize]); mul(add(add(a, b), c), 1. / 3.) };
        // Outwards only: a crease, where skin meets skin at a bent elbow, is as it should be.
        for p in &self.level {
            let c = dot(n[p[0] as usize], n[p[1] as usize]);
            if c > 0.5 { continue }
            let blade = c < -0.34 && dot(n[p[0] as usize], sub(mid(p[1]), mid(p[0]))) < 0.;
            p.iter().for_each(|t| out[*t as usize] |= 2 | u8::from(blade));
        }
        out
    }
}

/// One picture: at each pixel the face there from 1, twice, and one more where its back is seen; and how far off it is.
pub struct Picture {
    pub w: usize,
    pub h: usize,
    pub px: f32,
    pub id: Vec<u32>,
    pub z: Vec<f32>,
}

/// The way to the eye, and to its right, of a turn and a tilt in degrees.
fn eye([turn, tilt]: [f32; 2]) -> (V3, V3) {
    let (ts, tc) = turn.to_radians().sin_cos();
    let (us, uc) = tilt.to_radians().sin_cos();
    ([ts * uc, -tc * uc, us], [tc, ts, 0.])
}

pub fn picture(tris: &[[u32; 3]], at: &[V3], view: [f32; 2], px: f32) -> Picture { picture_of(tris, at, view, px, |_, _| true) }

/// The same with only the faces that `keep` says, by which one it is and whether its back is seen; pixel for pixel as with all.
fn picture_of(tris: &[[u32; 3]], at: &[V3], view: [f32; 2], px: f32, keep: impl Fn(usize, bool) -> bool) -> Picture {
    // Where the eye is, to its right, and up.
    let (eye, right) = eye(view);
    let up = cross(eye, right);
    let q: Vec<V3> = at.iter().map(|p| [dot(*p, right) / px, dot(*p, up) / px, dot(*p, eye)]).collect();
    let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
    tris.iter().flatten().for_each(|v| (0..2).for_each(|k| { let x = q[*v as usize][k]; lo[k] = lo[k].min(x); hi[k] = hi[k].max(x) }));
    let [w, h] = [0, 1].map(|k| ((hi[k] - lo[k]).ceil().clamp(1., 4000.)) as usize + 3);
    let mut out = Picture { w, h, px, id: vec![0; w * h], z: vec![f32::MIN; w * h] };
    for (n, t) in tris.iter().enumerate() {
        let [a, b, c] = t.map(|v| { let p = q[v as usize]; [p[0] - lo[0] + 1., p[1] - lo[1] + 1., p[2]] });
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if area.abs() < 1e-9 || !keep(n, area < 0.) { continue }
        let one = 1. / area;
        let range = |k: usize, m: usize| { let (l, h) = (a[k].min(b[k]).min(c[k]), a[k].max(b[k]).max(c[k])); ((l - 0.5).ceil().max(0.) as usize, ((h - 0.5).floor().max(-1.) + 1.) as usize).min((m, m)) };
        let ((x0, x1), (y0, y1)) = (range(0, w), range(1, h));
        for y in y0..y1.min(h) {
            for x in x0..x1.min(w) {
                let (px, py) = (x as f32 + 0.5, y as f32 + 0.5);
                let u = ((px - a[0]) * (c[1] - a[1]) - (py - a[1]) * (c[0] - a[0])) * one;
                let v = ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) * one;
                if u < 0. || v < 0. || u + v > 1. { continue }
                let z = a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v;
                let i = y * w + x;
                if z > out.z[i] { (out.z[i], out.id[i]) = (z, (n as u32 + 1) * 2 + u32::from(area < 0.)) }
            }
        }
    }
    out
}

impl Picture {
    /// Pixels `on` says that touch, as heaps.
    pub fn heaps(&self, on: &dyn Fn(usize) -> bool) -> Vec<Vec<usize>> {
        let mut left: Vec<bool> = (0..self.id.len()).map(|i| self.id[i] > 0 && on(i)).collect();
        let mut out = Vec::new();
        for i in 0..left.len() {
            if !left[i] { continue }
            let (mut heap, mut n) = (vec![i], 0);
            left[i] = false;
            while n < heap.len() {
                for j in self.beside(heap[n]) { if left[j] { left[j] = false; heap.push(j) } }
                n += 1;
            }
            out.push(heap);
        }
        out
    }

    /// The four pixels beside one: there is always a rim of nothing round a picture.
    fn beside(&self, i: usize) -> impl Iterator<Item = usize> + use<> {
        let w = self.w as isize;
        let n = self.id.len();
        [-1, 1, -w, w].into_iter().filter_map(move |d| i.checked_add_signed(d)).filter(move |j| *j < n)
    }

    /// The share of what borders a heap that `own` says.
    pub fn border(&self, heap: &[usize], own: &dyn Fn(usize, usize) -> bool) -> f32 {
        let inside: std::collections::HashSet<usize> = heap.iter().copied().collect();
        let (mut a, mut n) = (0, 0);
        heap.iter().flat_map(|i| self.beside(*i).map(move |j| (*i, j))).filter(|(_, j)| !inside.contains(j)).for_each(|(i, j)| { n += 1; a += usize::from(own(i, j)) });
        a as f32 / n.max(1) as f32
    }
}

/// How near behind a fold's inside its own outside lies when the two went through each other, in metres.
const FOLD: f32 = 0.05;

/// So much of the border of what came through a cloth is that cloth's outside, at the least.
const OUTSIDE: f32 = 0.2;

/// What is wrong with what is seen.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum Kind { Through, Drawn, Folded, Back, Crossed, Open, Loose, End, Limb }

/// One thing seen: how much of it, square centimetres on a person, the face in the middle of it, and where from.
#[derive(Debug, Clone, Copy)]
pub struct Spot {
    pub kind: Kind,
    pub cm2: f32,
    pub face: usize,
    pub layer: u32,
    /// From where it is seen, of [`VIEWS`]; what is measured and not seen has none.
    pub view: Option<usize>,
    pub frame: usize,
    /// In how many of the poses looked at.
    pub often: usize,
    /// How many times its length a drawn one has, the middle one of its faces.
    pub times: f32,
}

/// What each face is in a pose: 1 drawn out, 2 folded back, 4 seen from behind counts, 8 standing up from one beside it.
pub fn marks(w: &Whole, at: &[V3], drawn: &[f32]) -> Vec<u8> {
    let folded = w.folded(at);
    // Fur bends as cloth does not: only how long it is counts.
    let fur = |t: usize| !w.locks.is_empty() && w.locks.binary_search_by_key(&w.piece[t], |l| l.0).is_ok();
    (0..w.tris.len()).map(|t| if w.leafy[t] { 0 } else if fur(t) { u8::from(drawn[t] > DRAWN) } else { u8::from(drawn[t] > DRAWN) | (folded[t] & 1) << 1 | u8::from(w.shut(t)) << 2 | (folded[t] & 2) << 2 }).collect()
}

/// All that is seen in a pose.
pub fn seen(w: &Whole, at: &[V3], frame: usize) -> Vec<Spot> {
    let worn = w.f.mesh.u32s("worn");
    let drawn = w.drawn(at);
    let marks = marks(w, at, &drawn);
    let px = w.px;
    let cm2 = |n: usize| n as f32 * (px / w.k).powi(2) * 1e4;
    let all: Vec<Vec<Spot>> = VIEWS.par_iter().enumerate().map(|(view, v)| {
        let p = picture(&w.tris, at, *v, px);
        let face = |i: usize| (p.id[i] / 2) as usize - 1;
        let spot = |h: &Vec<usize>, kind, layer: u32| Spot { kind, cm2: cm2(h.len()) * FROM[view].1, face: face(h[h.len() / 2]), layer, view: Some(view), frame, often: 1, times: 1. };
        let mut layers: Vec<u32> = (0..p.id.len()).filter(|i| p.id[*i] > 0).map(|i| w.over[face(i)]).filter(|l| *l > 0).collect();
        layers.sort_unstable();
        layers.dedup();
        let mut out: Vec<Spot> = layers.iter().flat_map(|l| {
            // A plate that lies over another with its own edge goes through nothing.
            let own = |i: usize, j: usize| p.id[j] > 0 && w.layer[face(j)] == *l && !(*l > w.garments && w.hem[face(i)]);
            // What comes through is as near as what it comes through: what lies deeper is seen past an edge, as through a slit.
            // And it has the outside of that beside it: a thigh under a lifted hem lies amid the inside of the skirt and its lip, all of it farther back.
            let through = |h: &Vec<usize>| h.len() > 3 && {
                let all = p.border(h, &own);
                all > 0.7 && p.border(h, &|i, j| own(i, j) && p.z[i] > p.z[j] - 1.25 * px) > 0.3 * all && p.border(h, &|i, j| own(i, j) && !w.inside[face(j)]) > OUTSIDE
            };
            // Skin well in from every edge of what covers it is seen past none of them: what shows of it amid clothes, of whichever of them,
            // shows through a slit or a gap, however deep in it lies.
            let swings = w.layer.iter().position(|x| x == l).is_some_and(|t| matches!(w.hows.get(w.part[t] as usize), Some(How::Skirt | How::Swings)));
            // Beside the inside of a cuff it is seen up that, as it may be.
            let dressed = |_: usize, j: usize| p.id[j] > 0 && p.id[j].is_multiple_of(2) && worn.is_some_and(|x| { let x = x[face(j)]; x > 1 && x.is_multiple_of(2) });
            let gap = |h: &Vec<usize>| h.len() > 3 && !swings && *l <= w.garments && w.layer[face(h[h.len() / 2])] == 0 && p.border(h, &dressed) > 0.85;
            p.heaps(&|i| w.over[face(i)] == *l && p.id[i].is_multiple_of(2)).into_iter().filter(|h| through(h) || gap(h)).map(|h| spot(&h, Kind::Through, *l)).collect::<Vec<_>>()
        }).collect();
        let mark = |i: usize| { let m = marks[face(i)] & 7; if p.id[i] % 2 == 1 { m } else { m & 3 } };
        for h in p.heaps(&|i| mark(i) > 0).into_iter().filter(|h| h.len() > 3) {
            // By what most of it is.
            let many = [4u8, 1, 2].map(|b| h.iter().filter(|i| mark(**i) & b > 0).count());
            let most = (0..3).max_by_key(|k| (many[*k], 3 - k)).unwrap_or(0);
            let mut far: Vec<f32> = h.iter().map(|i| drawn[face(*i)]).collect();
            far.sort_by(f32::total_cmp);
            // Skin that lies smooth however far it is drawn is no shard, and two faces at an armpit no crumpled cloth.
            let rough = || h.iter().filter(|i| { let t = face(**i); marks[t] & 1 > 0 && (marks[t] & 8 > 0 && drawn[t] > 1.25 * DRAWN || drawn[t] > 2. * DRAWN || w.both(t)) }).count() * 4 >= many[1];
            let many_faces = || { let mut f: Vec<usize> = h.iter().map(|i| face(*i)).filter(|t| marks[*t] & 2 > 0).collect(); f.sort_unstable(); f.dedup(); f.len() >= CRUMPLED };
            if match most { 1 => !rough(), 2 => !many_faces(), _ => false } { continue }
            // The inside of a cloth that swings, with its own outside close behind: a fold went through the next one, and there is no hole.
            let part = w.part[face(h[h.len() / 2])];
            let crossed = most == 0 && matches!(w.hows.get(part as usize), Some(How::Skirt | How::Swings)) && {
                let own = picture_of(&w.tris, at, *v, px, |t, back| !back && w.part[t] == part);
                h.iter().filter(|i| own.id[**i] > 0 && p.z[**i] - own.z[**i] < FOLD * w.k).count() * 3 >= h.len() * 2
            };
            out.push(Spot { times: far[far.len() * 9 / 10], ..spot(&h, if crossed { Kind::Crossed } else { [Kind::Back, Kind::Drawn, Kind::Folded][most] }, 0) });
        }
        out
    }).collect();
    let mut out: Vec<Spot> = all.into_iter().flatten().collect();
    out.extend(opened(w, at, frame));
    out
}

/// Seams that only lay edge on edge and have come apart: how large the gap is, a hand's breadth of it at a time.
fn opened(w: &Whole, at: &[V3], frame: usize) -> Vec<Spot> {
    let rest = &w.f.mesh.positions;
    let mut sum: std::collections::BTreeMap<[i32; 3], (f32, u32)> = Default::default();
    for [a, b] in &w.seams {
        let gap = (0..2).map(|i| len(sub(at[a[i] as usize], at[b[i] as usize]))).sum::<f32>() / 2.;
        if gap < 0.003 * w.k { continue }
        let s = sum.entry(rest[a[0] as usize].map(|x| (x / (0.1 * w.k)).floor() as i32)).or_insert((0., a[0]));
        s.0 += gap * len(sub(at[a[0] as usize], at[a[1] as usize]));
    }
    let of: std::collections::HashMap<u32, usize> = if sum.is_empty() { Default::default() } else { w.tris.iter().enumerate().flat_map(|(t, c)| c.map(|v| (v, t))).collect() };
    sum.into_values().map(|(area, v)| Spot { kind: Kind::Open, cm2: area / (w.k * w.k) * 1e4, face: of[&v], layer: 0, view: None, frame, often: 1, times: 1. }).collect()
}

/// A limb's bones by their side: of each joint, the same one of the other side and where it goes.
fn limbs(f: &Figure) -> Vec<Option<[[V3; 2]; 2]>> {
    let at: Vec<V3> = super::globals(&f.joints, &f.rest()).iter().map(|g| g.t).collect();
    // The last of a limb goes on the way it came.
    let line = |j: usize| { let next = (0..f.joints.len()).find(|c| f.joints[*c].parent == Some(j) && len(sub(at[*c], at[j])) > 1e-4); [at[j], next.map_or_else(|| f.joints[j].parent.map_or(at[j], |p| add(at[j], mul(sub(at[j], at[p]), 0.5))), |c| at[c])] };
    f.joints.iter().enumerate().map(|(j, b)| {
        let n = b.name.to_lowercase();
        if !["thigh", "calf", "foot", "ball", "upperarm", "lowerarm", "hand"].iter().any(|w| n.starts_with(w)) { return None }
        let other = super::check::twin(&b.name)?;
        let o = f.joints.iter().position(|b| b.name == other)?;
        Some([line(j), line(o)])
    }).collect()
}

/// How far a point is from a line between two.
fn off(p: V3, [a, b]: [V3; 2]) -> f32 {
    let (d, g) = (sub(b, a), sub(p, a));
    let t = (dot(d, g) / dot(d, d).max(1e-12)).clamp(0., 1.);
    len(sub(g, mul(d, t)))
}

/// What needs no pose: weights that go to the other limb, pieces with nothing near them, straps that end in the air.
pub fn still(w: &Whole) -> Vec<Spot> {
    let (f, at, k) = (w.f, &w.f.mesh.positions, w.k);
    let spot = |kind, cm2: f32, face: usize| Spot { kind, cm2, face, layer: 0, view: None, frame: 0, often: 1, times: 1. };
    let area = |t: usize| len(normal(&w.tris[t], at)) / 2. / (k * k) * 1e4;
    let mut out = Vec::new();
    // ---- weights
    let limbs = limbs(f);
    let wrong: Vec<bool> = (0..at.len()).into_par_iter().with_min_len(1024).map(|v| f.skin[v].iter().any(|(j, x)| *x > 0.25 && limbs[*j as usize].is_some_and(|[own, other]| { let (a, b) = (off(at[v], own), off(at[v], other)); a > 0.08 * k && a > 2.5 * b }))).collect();
    let mut sum: std::collections::BTreeMap<u32, (f32, usize)> = Default::default();
    for t in (0..w.tris.len()).filter(|t| w.tris[*t].iter().any(|v| wrong[*v as usize])) { let s = sum.entry(w.part[t]).or_insert((0., t)); s.0 += area(t) }
    out.extend(sum.into_values().map(|(cm2, t)| spot(Kind::Limb, cm2, t)));
    // ---- pieces
    let mut own: std::collections::BTreeMap<u32, Vec<usize>> = Default::default();
    (0..w.tris.len()).for_each(|t| own.entry(w.piece[t]).or_default().push(t));
    if own.len() < 2 { return out }
    // A hand out of a wide sleeve is on its arm, though that was left out under the cloth.
    let body = |t: usize| w.garments > 0 && w.part[t] == 0 && w.layer[t] == 0 && f.parts.first().is_none_or(|n| n.is_empty());
    let found: Vec<Spot> = own.par_iter().filter(|(_, ts)| ts.len() * 2 < w.tris.len() && !w.leafy[ts[0]] && !body(ts[0])).flat_map_iter(|(_, ts)| {
        let mut out = Vec::new();
        let mut points: Vec<u32> = ts.iter().flat_map(|t| w.tris[*t]).collect();
        points.sort_unstable();
        points.dedup();
        let (lo, hi) = points.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), v| (std::array::from_fn(|i| at[*v as usize][i].min(lo[i])), std::array::from_fn(|i| at[*v as usize][i].max(hi[i]))));
        // What else there is about it.
        let reach = 0.03 * k;
        let beside: Vec<[V3; 3]> = (0..w.tris.len()).filter(|t| w.piece[*t] != w.piece[ts[0]]).map(|t| w.tris[t].map(|v| at[v as usize])).filter(|c| (0..3).all(|i| c.iter().any(|p| p[i] > lo[i] - reach) && c.iter().any(|p| p[i] < hi[i] + reach))).collect();
        let near = Bvh::new(beside);
        let gap = |v: u32| near.nearest(at[v as usize], reach).map_or(f32::MAX, |h| h.0);
        let least = points.iter().map(|v| gap(*v)).fold(f32::MAX, f32::min);
        let size = len(sub(hi, lo));
        // Nor do its sides go through anything where no point of it is; and what no one sees may lie as it likes.
        let through = |t: &usize| (0..3).any(|i| { let [a, b] = [0, 1].map(|n| at[w.tris[*t][(i + n) % 3] as usize]); near.segment_hits(a, b).is_some() });
        if least > 0.01 * k && size < 0.6 * k && w.shown.binary_search(&w.piece[ts[0]]).is_ok() && !ts.iter().any(through) { out.push(spot(Kind::Loose, ts.iter().map(|t| area(*t)).sum(), ts[0])) }
        else if strap(&w.name(ts[0])) {
            // Nor is one in the air that nobody sees: it is in the body, or under a coat.
            let bare = |end: &[u32]| { let p = at[end[0] as usize]; let all = Bvh::new((0..w.tris.len()).filter(|t| w.piece[*t] != w.piece[ts[0]]).map(|t| w.tris[t].map(|v| at[v as usize])).collect()); VIEWS.iter().any(|v| all.ray(p, eye(*v).0, 1e3).is_none()) };
            let free: Vec<usize> = ends(w, ts, &points).into_iter().filter(|end| end.iter().map(|v| gap(*v)).fold(f32::MAX, f32::min) > 0.012 * k && bare(end)).map(|end| ts.iter().copied().find(|t| w.tris[*t].contains(&end[0])).unwrap_or(ts[0])).collect();
            // One end may hang; with both in the air it holds nothing.
            if let Some(t) = free.first() { out.push(spot(Kind::End, if free.len() > 1 { 2. * MUCH } else { LEAST }, *t)) }
        }
        out
    }).collect();
    out.extend(found);
    out
}

fn hairy(name: &str) -> bool { let n = name.to_lowercase(); ["hair", "beard", "mane", "fur", "brow", "lash", "moustache"].iter().any(|w| n.contains(w)) }

/// By its name it holds something, so both its ends are on something.
fn strap(name: &str) -> bool { let n = name.to_lowercase(); ["strap", "belt", "sling", "harness", "thong", "suspender", "brace", "tether"].iter().any(|w| n.contains(w)) }

/// The points at each end of a long thin piece, by how far they are along it; none of one that goes round.
fn ends(w: &Whole, ts: &[usize], points: &[u32]) -> Vec<Vec<u32>> {
    let at = &w.f.mesh.positions;
    // Sides that only lie edge on edge are one all the same.
    let mut same: std::collections::HashMap<[i64; 3], usize> = Default::default();
    let first: Vec<usize> = points.iter().enumerate().map(|(i, v)| *same.entry(at[*v as usize].map(|x| (x as f64 * 1e5).round() as i64)).or_insert(i)).collect();
    let id = |v: u32| first[points.binary_search(&v).expect("a point of it")];
    let mut next: Vec<Vec<u32>> = vec![Vec::new(); points.len()];
    ts.iter().for_each(|t| (0..3).for_each(|i| { let [a, b] = [w.tris[*t][i], w.tris[*t][(i + 1) % 3]].map(id); next[a].push(b as u32); next[b].push(a as u32) }));
    let walk = |from: usize| {
        let mut far = vec![f32::MAX; points.len()];
        let mut heap = std::collections::BinaryHeap::from([(std::cmp::Reverse(0u64), from)]);
        far[from] = 0.;
        while let Some((_, v)) = heap.pop() {
            for n in &next[v] {
                let n = *n as usize;
                let d = far[v] + len(sub(at[points[v] as usize], at[points[n] as usize]));
                if d < far[n] - 1e-7 { far[n] = d; heap.push((std::cmp::Reverse((d * 1e6) as u64), n)) }
            }
        }
        far
    };
    let most = |far: &[f32]| (0..far.len()).filter(|i| far[*i] < f32::MAX).max_by(|a, b| far[*a].total_cmp(&far[*b]).then(b.cmp(a))).unwrap_or(0);
    let a = most(&walk(0));
    let from = walk(a);
    let b = most(&from);
    let back = walk(b);
    let long = from[b];
    // One that goes round has no end: a point half way is as far from both by either way, and what lies past the ends is wide.
    let near = |far: &[f32]| -> Vec<u32> { (0..points.len()).filter(|i| far[*i] < 0.01 * w.k + long * 0.01).map(|i| points[i]).collect() };
    let wide = |set: &[u32]| { let c = mul(set.iter().fold([0.; 3], |s, v| add(s, at[*v as usize])), 1. / set.len().max(1) as f32); set.iter().map(|v| len(sub(at[*v as usize], c))).fold(0., f32::max) };
    let (a, b) = (near(&from), near(&back));
    let middle: Vec<u32> = (0..points.len()).filter(|i| (from[*i] - long / 2.).abs() < 0.01 * w.k).map(|i| points[i]).collect();
    if long < 0.05 * w.k || middle.is_empty() || wide(&middle) > 0.25 * long || wide(&a) > 0.25 * long { return Vec::new() }
    vec![a, b]
}

/// Poses of a clip that are looked at: evenly apart, and those where most joints are bent furthest.
pub fn times(f: &Figure, c: &Clip) -> Vec<usize> {
    let step = c.frames.len().div_ceil(16).max(1);
    let mut out: Vec<usize> = (0..c.frames.len()).step_by(step).collect();
    if step > 1 {
        let mut votes = vec![0u32; c.frames.len()];
        for (j, b) in f.joints.iter().enumerate() {
            let bent = |k: usize| 1. - c.frames[k][j].r.iter().zip(&b.rest.r).map(|(a, b)| a * b).sum::<f32>().abs();
            let k = (0..c.frames.len()).max_by(|x, y| bent(*x).total_cmp(&bent(*y)).then(y.cmp(x))).unwrap_or(0);
            if bent(k) > 0.03 { votes[k] += 1 }
        }
        let mut most: Vec<usize> = (0..votes.len()).filter(|k| votes[*k] > 0 && k % step != 0).collect();
        most.sort_by_key(|k| (std::cmp::Reverse(votes[*k]), *k));
        out.extend(most.into_iter().take(4));
        out.sort_unstable();
    }
    out
}

impl Whole<'_> {
    fn bone(&self, t: usize) -> usize { self.f.skin[self.tris[t][0] as usize].iter().max_by(|a, b| a.1.total_cmp(&b.1)).map_or(0, |h| h.0 as usize) }

    pub fn name(&self, t: usize) -> String {
        let f = self.f;
        f.parts.get(self.part[t] as usize).filter(|p| !p.is_empty()).cloned().or_else(|| f.mesh.u32s("named").and_then(|n| f.named.get(n[t] as usize)).cloned()).or_else(|| f.mesh.u32s("mat").and_then(|n| f.mats.get(n[t] as usize)).cloned()).unwrap_or_default()
    }

    /// Whether a person sees it at two metres; what no picture was needed for is as wrong as one finds it.
    fn bad(&self, s: &Spot) -> bool {
        match s.kind { Kind::Loose => false, Kind::Crossed => s.cm2 >= 40. * MUCH, Kind::Limb => s.cm2 >= 4. * MUCH, Kind::Drawn if self.both(s.face) => s.cm2 >= MUCH && s.times > 2. * DRAWN, _ => s.cm2 >= MUCH }
    }

    /// The bones a face hangs on are of both sides of the body.
    fn both(&self, t: usize) -> bool {
        let on = |left: bool| self.tris[t].iter().any(|v| self.f.skin[*v as usize].iter().any(|(j, x)| *x > 0.08 && { let n = &self.f.joints[*j as usize].name; super::check::twin(n).is_some() && super::check::is_left(n) == left }));
        on(true) && on(false)
    }

    /// The finding, with where, when, seen from where, why, and what to do.
    pub fn finding(&self, s: &Spot, c: Option<&Clip>, poses: usize) -> Finding {
        let f = self.f;
        let (name, bone) = (self.name(s.face), f.joints.get(self.bone(s.face)).map_or(String::new(), |j| j.name.clone()));
        let over = self.layer.iter().position(|l| s.layer > 0 && *l == s.layer).map(|t| self.name(t));
        let v = self.tris[s.face][0] as usize;
        let p = c.and_then(|c| c.frames.get(s.frame)).map_or(f.mesh.positions[v], |pose| f.there(pose, v));
        let place = format!("near {bone} at ({:.2}, {:.2}, {:.2})", p[0], p[1], p[2]);
        let when = c.map_or("standing".to_string(), |c| format!("at {:.2} s", s.frame as f32 / c.fps));
        let often = if poses > 1 && s.often * 2 >= poses { ", and most of the time" } else { "" };
        let from = s.view.map_or(String::new(), |v| format!(", seen from {}", FROM[v].0));
        let cm2 = format!("{:.0} cm2", s.cm2 / s.view.map_or(1., |v| FROM[v].1));
        let skin = self.layer[s.face] == 0;
        let (how, twisted) = (self.hows.get(self.part[s.face] as usize).copied().unwrap_or(How::Other), !f.driven.is_empty());
        let wide = self.layer.iter().position(|l| s.layer > 0 && *l == s.layer).and_then(|t| self.hows.get(self.part[t] as usize)).copied().unwrap_or(How::Other);
        let hand = ["hand", "thumb", "index", "middle", "ring", "pinky"].iter().any(|w| bone.starts_with(w));
        let (what, fix): (String, String) = match s.kind {
            Kind::Through => (format!("{name} shows through {}, {cm2} of it", over.as_deref().unwrap_or("what is over it")), advice::room(wide, over.as_deref().unwrap_or(""))),
            Kind::Drawn if self.both(s.face) => (format!("{name} is one web from one side of the body to the other, drawn out {:.0} times, {cm2}", s.times), if how == How::Skirt { advice::torn(how, twisted) } else { "the two legs or arms are one piece there: more room between them (legs further apart, plates that stand out less, a narrower wide=), then see it again".into() }),
            Kind::Drawn if hand => (format!("{name} is torn out in shards, {:.0} times its length, {cm2}", s.times), "the hand is bent further than its skin goes: a thicker or thinner thing to hold, roll= or seat= of the grip, or fingers less closed".into()),
            Kind::Drawn => (format!("{name} is drawn out to {:.0} times its length, {cm2}", s.times), if skin { advice::skin(twisted, "") } else { advice::torn(how, twisted) }),
            Kind::Folded => (format!("{name} lies folded in blades, {cm2}"), if skin { advice::skin(twisted, "more tris=, ") } else { "the cloth lies crumpled into itself: less wide= or long=, fewer things under it, or a smaller step=".into() }),
            Kind::Back => (format!("one sees into {name}, its wrong side out or a hole in it, {cm2}"), match how {
                _ if skin => "what covers it left out more of it than it hides: hide=False on that one, or a longer one".into(),
                How::Skirt | How::Swings => advice::torn(how, twisted),
                _ => "it is turned inside out there or crosses itself: more ease=, less in its way, or bend that joint less".into(),
            }),
            Kind::Crossed => (format!("a fold of {name} goes through the next one, {cm2} of its inside seen"), advice::torn(how, twisted)),
            Kind::Open => (format!("a seam of {name} has come open, {cm2} of gap"), "its two edges hang on different bones: weld them (mend()), or make it one piece".into()),
            Kind::Loose => (format!("a piece of {name} hangs in the air, a centimetre or more from anything"), "sink it into what holds it, or add what it hangs by; one meant to float is an asset of its own, or accept it".into()),
            Kind::End => (if s.cm2 > MUCH { format!("both ends of {name} stop in the air") } else { format!("an end of {name} stops in the air") }, "carry its last point into what it is fixed to: a buckle, a seam, a belt, or join both ends to a ring".into()),
            Kind::Limb => (format!("{name} hangs on a bone of the other limb, {cm2} of it"), "bone= on that part, or more room between the limbs where it is made".into()),
        };
        let still = matches!(s.kind, Kind::Loose | Kind::End | Kind::Limb);
        let message = if still { format!("{what}, {place}") } else { format!("{what}, {place}, {when}{often}{from}") };
        let bad = self.bad(s);
        let check = match s.kind { Kind::Through => "shows", Kind::Loose | Kind::End => "loose", _ => "torn" };
        let mut of: Vec<String> = over.into_iter().chain([name, bone]).filter(|n| !n.is_empty()).collect();
        of.dedup();
        Finding { check, severity: if bad { Severity::Error } else { Severity::Warning }, message, fix, of, at: None }
    }
}

/// Of so many findings of a clip the worst are told.
const TOLD: usize = 4;

fn told(w: &Whole, c: Option<&Clip>) -> Vec<Finding> {
    let poses = c.map_or(1, |c| times(w.f, c).len());
    let mut out: Vec<Spot> = check(w, c).into_iter().filter(|s| s.cm2 >= LEAST).collect();
    // As seen: a kind of fault once for each thing it is in.
    let mut have: Vec<(Kind, u32, u32)> = Vec::new();
    out.retain(|s| { let k = (if matches!(s.kind, Kind::Folded | Kind::Back) { Kind::Drawn } else { s.kind }, w.part[s.face], s.layer); let new = !have.contains(&k); if new { have.push(k) } new });
    out.truncate(TOLD);
    out.iter().map(|s| w.finding(s, c, poses)).collect()
}

/// What is broken in a body as it stands, and in each of its clips.
pub fn all(f: &Figure) -> (Vec<Finding>, Vec<Vec<Finding>>) {
    // Things let go are no body, and what is not seen is not looked at.
    if f.mesh.faces() == 0 || f.joints.is_empty() || f.clips.iter().any(|c| c.physics.whole()) { return (Vec::new(), vec![Vec::new(); f.clips.len()]) }
    // Strips of hair are open sheets in the air, and are looked at as hair.
    let f = &*f.unhaired();
    let w = Whole::new(f);
    (told(&w, None), f.clips.par_iter().map(|c| told(&w, Some(c))).collect())
}

/// What is found is put with what else was: of one thing through another the worse word stands, not both.
pub fn with(own: &mut Vec<Finding>, found: Vec<Finding>) {
    let mut new = Vec::new();
    for f in found {
        if f.check == "shows" || f.check == "torn" {
            // A garment that is drawn out is measured there too: `super::tear`.
            let same = |o: &Finding| if f.check == "torn" { o.check == "torn" && !o.of.is_empty() && o.of.first() == f.of.first() } else { o.check == "poke" && o.of.len() > 1 && f.of.len() > 1 && o.of[..2] == f.of[..2] };
            if own.iter().any(|o| same(o) && o.severity == Severity::Error) { continue }
            own.retain(|o| !same(o));
        }
        new.push(f);
    }
    own.extend(new);
    crate::accept::sort(own);
}

/// What is broken in one clip alone.
pub fn one(f: &Figure, c: &Clip) -> Vec<Finding> {
    if f.mesh.faces() == 0 || c.physics.whole() { return Vec::new() }
    told(&Whole::new(&f.unhaired()), Some(c))
}

/// What a person would see broken in one pose, as a picture's answer says it.
pub fn posed(f: &Figure, c: Option<&Clip>, time: f32) -> Vec<String> {
    if f.mesh.faces() == 0 || f.joints.len() < 2 || c.is_some_and(|c| c.physics.whole() || c.frames.is_empty()) { return Vec::new() }
    let f = &*f.unhaired();
    let w = Whole::new(f);
    let i = c.map_or(0, |c| ((time * c.fps).round().max(0.) as usize).min(c.frames.len() - 1));
    let mut all = seen(&w, &c.map_or_else(|| f.mesh.positions.to_vec(), |c| f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], Vec::as_slice))), i);
    all.sort_by(|a, b| b.cm2.total_cmp(&a.cm2));
    let mut have = Vec::new();
    all.retain(|s| w.bad(s) && { let k = (w.part[s.face], s.layer); let new = !have.contains(&k); have.push(k); new });
    all.iter().take(2).map(|s| { let f = w.finding(s, c, 1); format!("{}: {}: {}", w.f.name, f.message, f.fix) }).collect()
}

/// What is wrong in a clip, or at rest: of what is wrong in the same place, its worst.
pub fn check(w: &Whole, c: Option<&Clip>) -> Vec<Spot> {
    let all: Vec<Vec<Spot>> = match c {
        None => vec![seen(w, &w.f.mesh.positions, 0), still(w)],
        Some(c) => times(w.f, c).into_par_iter().map(|i| seen(w, &w.f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], Vec::as_slice)), i)).collect(),
    };
    let mut out: Vec<Spot> = Vec::new();
    let near = |a: &Spot, b: &Spot| a.kind == b.kind && a.layer == b.layer && w.part[a.face] == w.part[b.face] && len(sub(w.f.mesh.positions[w.tris[a.face][0] as usize], w.f.mesh.positions[w.tris[b.face][0] as usize])) < 0.12 * w.k;
    for pose in all {
        let first = out.len();
        let mut hit = vec![false; first];
        for s in pose {
            match (0..out.len()).find(|i| near(&out[*i], &s)) {
                Some(i) => {
                    let often = out[i].often + usize::from(i < first && !std::mem::replace(&mut hit[i], true));
                    if s.cm2 > out[i].cm2 { out[i] = s }
                    out[i].often = often;
                }
                None => out.push(s),
            }
        }
    }
    out.sort_by(|a, b| b.cm2.total_cmp(&a.cm2));
    out
}

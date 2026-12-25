//! Where cloth was sewn, told by the cloth itself. What makes a garment of a coloured shell is its
//! work: a seam lies in a groove between two ridges and draws the cloth into puckers, a hem is
//! turned in and stitched, a pocket is sewn down along its edge. Each side of a cloth's faces knows
//! what it is ([`SEWN`]); here every place of the picture is told how far it is from the nearest
//! seam, hem and edge on the flat cloth, and [`coats`] makes the work of it for any cloth or leather.

use super::field::{Batch, Field};
use super::{Layer, Paint, Rgb};
use relay_mesh::Mesh;
use serde::Serialize;
use std::collections::HashMap;

/// A layer of a mesh by face: what a side of a cloth is, and to it how far in it is stitched, in
/// metres. 0 on all else, its rim too. Which of its sides are seams and which are hems is told by
/// what lies there, so it holds however much a model was thinned.
pub const SEWN: &str = "sewn";
/// A garment or a sheet: where it ends it is turned in and stitched.
pub const SHEET: f32 = 1.;
/// A piece sewn on another along its edge: a pocket, a cuff, a placket.
pub const PATCH: f32 = 2.;
/// Cloth all round, with no edge to stitch: a covered button, the thread of its hole.
pub const WHOLE: f32 = 3.;

/// Sides of faces: the end of a cloth, where two pieces are joined, the edge of one sewn on another.
const HEM: f32 = 1.;
const SEAM: f32 = 2.;
const EDGE: f32 = 3.;

/// Nothing further off than this is beside a seam.
const FAR: f32 = 0.06;
const CELL: f32 = 0.02;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Kind { Hem, Seam, Edge }

/// What of it a field tells.
#[derive(Debug, Clone, Copy, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Is {
    /// 1 on what is made of pieces of cloth, 0 on all else.
    Cloth,
    /// Metres from it; 1 where there is none near.
    Off,
    /// How far within its row of stitches a place is, in metres; -1 where there is none near.
    In,
    /// Thread: how high it stands, 0 to 1, in stitches `long` metres long and `gap` apart, `wide` across, `by` metres in from where it is stitched.
    Thread { by: f64, long: f64, gap: f64, wide: f64 },
    /// Folds drawn together by the thread: 0 to 1, .5 where it is flat, `size` metres each, gone `by` metres off.
    Pucker { size: f64, by: f64 },
}

struct Seg {
    a: [f32; 2],
    b: [f32; 2],
    /// Metres along the seam at its ends.
    from: f32,
    to: f32,
    kind: u8,
    /// How far in it is stitched.
    deep: f32,
    /// Of two pieces at a seam the one that is stitched down.
    lead: bool,
}

/// Every seam and edge of a model, on the flat pieces they are of.
pub struct Seams {
    /// The piece each face is of; `u32::MAX` for none.
    piece: Vec<u32>,
    flat: Vec<[f32; 2]>,
    segs: Vec<Seg>,
    cells: HashMap<(u32, i32, i32), Vec<u32>>,
}

/// For a place: its three kinds, each how far off, how far along, how far in it is stitched, and whether on the side that is.
pub type Near = [(f32, f32, f32, bool); 3];

impl Seams {
    /// None of a model with nothing sewn.
    pub fn new(m: &Mesh) -> Option<Seams> {
        let (side_of, uv) = (m.f32s(SEWN)?, m.v2s("uv")?);
        if side_of.iter().all(|c| *c == 0.) { return None }
        let n = m.faces();
        let key = |v: u32| m.positions[v as usize].map(|x| (x as f64 * 2e4).round() as i64);
        let next = |c: usize| c / 3 * 3 + (c + 1) % 3;
        let part = m.u32s("part");
        // Sides that lie on each other, by where they are.
        type Side = ([i64; 3], [i64; 3], u32);
        let side = |c: usize| -> (Side, bool) {
            let (a, b) = (key(m.corner_verts[c]), key(m.corner_verts[next(c)]));
            let p = part.map_or(0, |p| p[c / 3]);
            if a <= b { ((a, b, p), true) } else { ((b, a, p), false) }
        };
        let mut at: HashMap<Side, Vec<u32>> = HashMap::with_capacity(n * 2);
        (0..n * 3).filter(|c| side_of[c / 3] != 0.).for_each(|c| at.entry(side(c).0).or_default().push(c as u32));
        let mut whose: Vec<u32> = (0..n as u32).collect();
        fn root(w: &mut [u32], mut i: u32) -> u32 { while w[i as usize] != i { w[i as usize] = w[w[i as usize] as usize]; i = w[i as usize] } i }
        let near = |p: [f32; 2], q: [f32; 2]| (p[0] - q[0]).abs() < 2e-4 && (p[1] - q[1]).abs() < 2e-4;
        // The same faces in the same order make the same pieces.
        let twin = |c: usize, same: bool| -> Option<u32> {
            at.get(&side(c).0)?.iter().copied().find(|d| *d as usize / 3 != c / 3 && {
                let (e, own) = (*d as usize, side(c).1 != side(*d as usize).1);
                own && (near(uv[c], uv[next(e)]) && near(uv[next(c)], uv[e])) == same
            })
        };
        for c in 0..n * 3 {
            if let Some(d) = twin(c, true) {
                let (p, q) = (root(&mut whose, c as u32 / 3), root(&mut whose, d / 3));
                whose[p.max(q) as usize] = p.min(q);
            }
        }
        let code: Vec<f32> = (0..n * 3).map(|c| match side_of[c / 3] {
            k if k == 0. || k == WHOLE || twin(c, true).is_some() => 0.,
            k => k.fract() + if twin(c, false).is_some() { SEAM } else if k >= PATCH { EDGE } else { HEM },
        }).collect();
        let of: Vec<u32> = (0..n as u32).map(|f| root(&mut whose, f)).collect();
        let sewn: std::collections::BTreeSet<u32> = (0..n * 3).filter(|c| code[*c] != 0.).map(|c| of[c / 3]).collect();
        let piece: Vec<u32> = of.iter().zip(side_of).map(|(p, k)| if *k == WHOLE || sewn.contains(p) { *p } else { u32::MAX }).collect();
        // Along each line, from one side to the next; both pieces at a seam count it the same way.
        let marked: Vec<usize> = (0..n * 3).filter(|c| code[*c] != 0.).collect();
        let mut starts: HashMap<([i64; 3], u32, u8), Vec<usize>> = HashMap::new();
        marked.iter().for_each(|c| starts.entry((key(m.corner_verts[*c]), of[c / 3], code[*c] as u8)).or_default().push(*c));
        let ends: std::collections::HashSet<([i64; 3], u32, u8)> = marked.iter().map(|c| (key(m.corner_verts[next(*c)]), of[c / 3], code[*c] as u8)).collect();
        let long = |c: usize| { let (a, b) = (uv[c], uv[next(c)]); (a[0] - b[0]).hypot(a[1] - b[1]) };
        let mut along: HashMap<usize, (f32, f32)> = HashMap::with_capacity(marked.len());
        let first = |c: &usize| !ends.contains(&(key(m.corner_verts[*c]), of[c / 3], code[*c] as u8));
        for c in marked.iter().copied().filter(first).chain(marked.iter().copied()) {
            let (mut c, mut s) = (c, 0f32);
            while let std::collections::hash_map::Entry::Vacant(e) = along.entry(c) {
                let l = long(c);
                e.insert((s, s + l));
                s += l;
                let Some(d) = starts.get(&(key(m.corner_verts[next(c)]), of[c / 3], code[c] as u8)).and_then(|d| d.iter().copied().find(|d| !along.contains_key(d))) else { break };
                c = d;
            }
        }
        let segs: Vec<Seg> = marked.iter().map(|c| {
            let other = (code[*c] as u8 == SEAM as u8).then(|| twin(*c, false)).flatten().map(|d| d as usize);
            let lead = other.is_none_or(|d| (of[c / 3], *c) < (of[d / 3], d));
            let own = along[c];
            let (from, to) = match other.filter(|_| !lead).and_then(|d| along.get(&d)) { Some((a, b)) => (*b, *a), None => own };
            Seg { a: uv[*c], b: uv[next(*c)], from, to, kind: code[*c] as u8, deep: code[*c].fract(), lead }
        }).collect();
        let mut cells: HashMap<(u32, i32, i32), Vec<u32>> = HashMap::new();
        for (i, (s, c)) in segs.iter().zip(&marked).enumerate() {
            let r = |k: usize| (((s.a[k].min(s.b[k]) - FAR) / CELL).floor() as i32, ((s.a[k].max(s.b[k]) + FAR) / CELL).floor() as i32);
            let ((x0, x1), (y0, y1)) = (r(0), r(1));
            for y in y0..=y1 { for x in x0..=x1 {
                // Only those it can be near.
                let mid = [(x as f32 + 0.5) * CELL, (y as f32 + 0.5) * CELL];
                if off(s, mid).0 < FAR + CELL * 0.71 { cells.entry((of[c / 3], x, y)).or_default().push(i as u32) }
            } }
        }
        Some(Seams { piece, flat: uv.to_vec(), segs, cells })
    }

    /// Where a place of a face is: its piece, and on it, by its shares of the face's corners.
    pub fn place(&self, face: usize, k: [f32; 3]) -> (u32, [f32; 2]) {
        (self.piece[face], [0, 1].map(|i| (0..3).map(|j| self.flat[face * 3 + j][i] * k[j]).sum()))
    }

    fn near(&self, piece: u32, p: [f32; 2]) -> Near {
        let mut out = [(1f32, 0f32, 0f32, false); 3];
        let Some(l) = self.cells.get(&(piece, (p[0] / CELL).floor() as i32, (p[1] / CELL).floor() as i32)) else { return out };
        for i in l {
            let s = &self.segs[*i as usize];
            let (d, t) = off(s, p);
            let o = &mut out[(s.kind as usize).clamp(1, 3) - 1];
            if d < o.0 && d < FAR { *o = (d, s.from + (s.to - s.from) * t, s.deep, s.lead) }
        }
        out
    }

    pub fn of(&self, b: &Batch) -> Vec<Near> {
        b.sewn.iter().map(|(piece, p)| self.near(*piece, *p)).collect()
    }
}

fn off(s: &Seg, p: [f32; 2]) -> (f32, f32) {
    let (d, e) = ([s.b[0] - s.a[0], s.b[1] - s.a[1]], [p[0] - s.a[0], p[1] - s.a[1]]);
    let t = ((d[0] * e[0] + d[1] * e[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-12)).clamp(0., 1.);
    ((e[0] - d[0] * t).hypot(e[1] - d[1] * t), t)
}

/// The same where nothing was sewn.
pub fn none(is: Is, out: &mut [f32]) {
    out.fill(match is { Is::Cloth | Is::Thread { .. } => 0., Is::Off => 1., Is::In => -1., Is::Pucker { .. } => 0.5 });
}

/// A field of it at each place.
pub fn run(kind: Kind, is: Is, b: &Batch, near: &[Near], out: &mut [f32]) {
    let k = kind as usize;
    match is {
        Is::Cloth => out.iter_mut().zip(&b.sewn).for_each(|(o, s)| *o = f32::from(s.0 != u32::MAX)),
        Is::Off => out.iter_mut().zip(near).for_each(|(o, n)| *o = n[k].0),
        Is::In => out.iter_mut().zip(near).for_each(|(o, n)| *o = if n[k].0 < 1. { n[k].2 - n[k].0 } else { -1. }),
        Is::Thread { by, long, gap, wide } => {
            let (long, gap, by) = (long as f32, gap as f32, by as f32);
            let thick = (wide as f32 / 2.).max(b.px * 0.7);
            // Fainter where a pixel is wider than the thread: it is not there twice as wide.
            let share = (wide as f32 / 2. / thick).powf(0.6);
            out.iter_mut().zip(near).for_each(|(o, n)| {
                let (d, along, deep, lead) = n[k];
                let y = d - deep - by;
                if y.abs() >= thick || d >= 1. || !lead { *o = 0.; return }
                let u = along.rem_euclid(long + gap) - long / 2.;
                let x = (u.abs() - (long / 2. - thick)).max(0.);
                *o = (1. - (x * x + y * y) / (thick * thick)).max(0.).sqrt() * share;
            });
        }
        Is::Pucker { size, by } => {
            let (size, by) = (size as f32, by as f32);
            // Smaller than two pixels it is not to be seen.
            let shown = ((size / b.px.max(1e-9) - 2.) / 2.).clamp(0., 1.);
            out.iter_mut().zip(near).zip(&b.sewn).for_each(|((o, n), s)| {
                let (d, along, ..) = n[k];
                *o = 0.5;
                if d < by * 3. && shown > 0. {
                    // Narrow at the thread and broader away from it, no two alike.
                    let two = |size: f32, seed: u32| super::noise::smooth([along / size, d / size * 0.22, (s.0 % 97) as f32 * 0.], seed, [0; 3]);
                    let x = d / by;
                    *o = (0.5 + shown * (two(size, 31 + k as u32) * (-x * x).exp() + two(size * 1.9, 47 + k as u32) * (-(x / 1.6).powi(2)).exp() * 0.7) * 0.7).clamp(0., 1.);
                }
            });
        }
    }
}

fn is(kind: Kind, is: Is) -> Field { Field::Sewn { kind, is } }

/// 1 on what is no garment: only there is wear found by how sharp an edge is. A fold is none.
pub fn loose() -> Field { Field::Num(1.) - is(Kind::Hem, Is::Cloth) }

/// 1 near a garment's hems, cuffs and pockets, where hands and the ground are, a fifth elsewhere on it; 1 on all else.
pub fn handled() -> Field { loose().max(is(Kind::Hem, Is::Off).step(0.058, 0.015).max(is(Kind::Edge, Is::Off).step(0.04, 0.01)) * 0.8 + Field::Num(0.2)) }

/// How a material is sewn.
pub struct Work {
    pub thread: Rgb,
    /// Metres: how thick the cloth is where it is turned in, a stitch and what is between two, the thread.
    pub thick: f64,
    pub long: f64,
    pub gap: f64,
    pub wide: f64,
    /// Rows at a seam, metres from it; a second row beside that of a hem, metres further in.
    pub seams: &'static [f64],
    pub second: Option<f64>,
    /// How deep the puckers are, metres, and how wide.
    pub pucker: f64,
    pub size: f64,
    /// Rubbed on its ridges: the colour there, and how much, 0 to 1.
    pub pale: (Rgb, f64),
}

/// The coats that sew a cloth, over its own: nothing on what no cloth is.
pub fn coats(w: &Work, dark: Rgb) -> Vec<Layer> {
    use Kind::*;
    let mut v = Vec::new();
    let mut lift = |h: Field| v.push(Layer { height: Some(h), ..Default::default() });
    // Its turnings lie under a seam on both sides, twice as thick where they are stitched down; a hem is the cloth twice.
    lift(is(Seam, Is::Off).step(0.0085, 0.006) * (w.thick * 0.35));
    lift(is(Hem, Is::In).step(-0.0008, 0.0006) * (w.thick * 0.8));
    lift(is(Seam, Is::Off).step(0.0022, 0.0002) * (-w.thick * 1.1));
    for k in [Seam, Hem, Edge] {
        lift((is(k, Is::Pucker { size: w.size, by: w.size * 1.5 }) + Field::Num(-0.5)) * (w.pucker * 2. * if k == Edge { 0.5 } else { 1. }));
    }
    // Each row of thread, in the line it is drawn into.
    let mut rows: Vec<(Kind, f64)> = w.seams.iter().map(|d| (Seam, *d)).collect();
    rows.push((Hem, 0.));
    rows.push((Edge, 0.));
    if let Some(d) = w.second { rows.extend([(Hem, -d), (Edge, d)]) }
    for (k, by) in rows {
        v.push(Layer { height: Some(is(k, Is::Thread { by, long: 9., gap: 0., wide: 0.0036 }) * (-w.thick * 0.45)), ..Default::default() });
        let thread = |wide: f64| is(k, Is::Thread { by, long: w.long, gap: w.gap, wide });
        v.push(Layer { color: Some(Paint::One([0.45, 0.44, 0.43])), mask: Some(thread(w.wide * 2.2) * 0.6), multiply: true, ..Default::default() });
        v.push(Layer { color: Some(Paint::One(w.thread)), rough: Some(Field::Num(0.6)), height: Some(Field::Num(w.wide * 0.55)), mask: Some(thread(w.wide).step(0., 0.45)), ..Default::default() });
    }
    // Dark in the groove, and rubbed on the ridge beside it and along an edge.
    v.push(Layer { color: Some(Paint::One(dark)), mask: Some(is(Seam, Is::Off).step(0.0013, 0.0002) * 0.75), multiply: true, ..Default::default() });
    let edge = is(Hem, Is::Off).step(0.0035, 0.0004).max(is(Edge, Is::Off).step(0.003, 0.0004)).max(is(Seam, Is::Off).step(0.0052, 0.003) * is(Seam, Is::Off).step(0.0012, 0.0024) * 0.8);
    if w.pale.1 > 0. { v.push(Layer { color: Some(Paint::One(w.pale.0)), mask: Some(edge * Field::Noise(super::field::Pattern { octaves: 0, rough: 0.7, ..super::field::Pattern::new(super::field::Kind::Fbm, 0.012) }).step(0.35, 0.68) * w.pale.1), ..Default::default() }) }
    v
}

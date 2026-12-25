//! Sculpting (docs/ART.md, "Sculpting"): what makes a prop bear a close look. A body's edges worn
//! round, pieces broken off it, tool marks, pits, cracks, splinters, runs of wax, or any field of
//! `tex.*`, worked out at half a million points and more. What takes away or puts on is done on a
//! grid ([`grid`]), what only moves the skin at its points ([`net`]). Each leaves marks
//! (`broken`, `edge`, `low`, `run`) for the paint to read.

pub mod grid;
pub mod net;
mod skin;

use crate::recipe::{Sculpt, Shape, Solid, Step};
use crate::tex::field::{Batch, Field, Scene};
use crate::tex::{bake, noise, paint};
use grid::{Bite, Drop, Grid, Pool};
use net::{carry, Net, Sharp};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use skin::Stuff;
use std::sync::Arc;

/// Squares a body's skin is laid out in, when one alone is sculpted: over a million triangles.
const SQUARES: f64 = 620_000.;

/// How a body was before anything was done to it: what sizes left out go by.
struct Start {
    lo: V3,
    hi: V3,
    /// 1 for a block of stone about 60 cm through; less for what is held.
    scale: f32,
    /// Twice its room over its skin: how thick its walls are.
    wall: f32,
    sharp: Vec<Sharp>,
}

impl Start {
    fn of(net: &Net) -> Start {
        let (lo, hi) = net.bounds();
        let size = sub(hi, lo).map(|x| x.max(1e-5));
        let mid = (size[0] * size[1] * size[2]).cbrt();
        Start { lo, hi, scale: (mid / 0.6).clamp(0.06, 1.6).powf(0.85), wall: (2. * net.volume().abs() / net.area().max(1e-12)).max(1e-5), sharp: net.sharp(32.) }
    }

    fn least(&self) -> f32 {
        (0..3).map(|k| self.hi[k] - self.lo[k]).fold(f32::MAX, f32::min)
    }

    /// The way a body is longest: how its grain runs when nothing says.
    fn long(&self) -> usize {
        (0..3).max_by(|a, b| (self.hi[*a] - self.lo[*a]).total_cmp(&(self.hi[*b] - self.lo[*b]))).unwrap_or(0)
    }
}

/// What is really done, its sizes known.
enum Op<'a> {
    Worn { r: f32, uneven: f32, seed: u32 },
    Break(Vec<Bite>),
    Drips { n: usize, r: f32, long: f32, pool: f32, seed: u32 },
    Skin(Vec<Stuff>),
    Push(&'a Field, &'a [(String, Field)]),
    Mark(&'a str, &'a Field),
}

/// Whether a shape's skin is a sculpted one, too fine for a game as it is.
pub fn is_fine(s: &Shape) -> bool {
    let Shape::Solid(s) = s else { return false };
    match &**s {
        Solid::Sculpt(_) => true,
        Solid::Model(o) => matches!(&**o, crate::model::Op::Grown(g) if g.fine()),
        Solid::Mix { of, with, .. } => is_fine(of) || with.iter().any(is_fine),
        Solid::Moved { of, .. } | Solid::Bevel { of, .. } | Solid::Thicken { of, .. } | Solid::Smooth { of, .. } | Solid::Dense { of, .. } | Solid::Warp { of, .. } | Solid::Burst { of, .. } | Solid::Rough { of, .. } => is_fine(of),
        _ => false,
    }
}

/// How many triangles a stone wants which nobody asked a number of.
fn usual(s: &Shape) -> Option<u32> {
    let Shape::Solid(s) = s else { return None };
    match &**s {
        Solid::Model(o) => match &**o { crate::model::Op::Grown(g) => g.tris(), _ => None },
        Solid::Moved { of, .. } => usual(of),
        _ => None,
    }
}

/// Whether a recipe itself said with `fewer()` how many triangles it has.
pub fn said(s: &Shape) -> bool {
    let Shape::Solid(s) = s else { return false };
    match &**s { Solid::Fewer { tris, .. } => *tris > 0, Solid::Moved { of, .. } => said(of), _ => false }
}

/// The fine body a shape is made of, with how many triangles `fewer()` asks of it (none: as many as suit it).
pub fn fine(s: &Shape) -> Option<(Shape, Option<u32>)> {
    if is_fine(s) {
        return Some((s.clone(), usual(s)));
    }
    let Shape::Solid(s) = s else { return None };
    match &**s {
        Solid::Fewer { of, tris, .. } if *tris > 0 => fine(of).map(|(of, _)| (of, Some(*tris))),
        Solid::Moved { of, xf } => fine(of).map(|(of, tris)| (Shape::Solid(Box::new(Solid::Moved { of, xf: *xf })), tris)),
        _ => None,
    }
}

/// Every sculpting in a shape told how many others there are in its asset.
pub fn shared(s: &mut Shape, by: u32) {
    let Shape::Solid(s) = s else { return };
    match &mut **s {
        Solid::Sculpt(x) => {
            x.share = by;
            shared(&mut x.of, by);
        }
        Solid::Mix { of, with, .. } => {
            shared(of, by);
            with.iter_mut().for_each(|w| shared(w, by));
        }
        Solid::Moved { of, .. } | Solid::Bevel { of, .. } | Solid::Thicken { of, .. } | Solid::Smooth { of, .. } | Solid::Fewer { of, .. } | Solid::Dense { of, .. } | Solid::Warp { of, .. } | Solid::Burst { of, .. } | Solid::Rough { of, .. } => shared(of, by),
        _ => {}
    }
}

/// Splitmix: the same numbers from the same seed on any machine.
struct Dice(u64);

impl Dice {
    fn new(seed: u32, k: u64) -> Dice {
        Dice((seed as u64) << 32 ^ k.wrapping_mul(0x9E37_79B9_7F4A_7C15) ^ 0x5851_F42D)
    }

    fn next(&mut self) -> f32 {
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        ((z ^ (z >> 31)) >> 40) as f32 / (1 << 24) as f32
    }

    fn from(&mut self, a: f32, b: f32) -> f32 {
        a + (b - a) * self.next()
    }

    /// Several parts chosen from, each as likely as it is large.
    fn pick(&mut self, sums: &[f32]) -> usize {
        let x = self.next() * sums.last().copied().unwrap_or(0.);
        sums.partition_point(|s| *s < x).min(sums.len().saturating_sub(1))
    }
}

/// What breaks off: where, how deep and which way, off edges by their length and off corners.
fn chips(start: &Start, net: &Net, n: usize, size: f32, seed: u32) -> Vec<Bite> {
    let mut dice = Dice::new(seed, 11);
    let size = size.min(start.least() * 0.3);
    let mut sum = 0.;
    let lengths: Vec<f32> = start.sharp.iter().map(|s| { sum += len(sub(s.ends[1], s.ends[0])); sum }).collect();
    // Where three sharp edges and more meet.
    let mut ends: Vec<(V3, V3)> = start.sharp.iter().flat_map(|s| s.ends.map(|e| (e, add(s.n[0], s.n[1])))).collect();
    ends.sort_by(|a, b| a.0.partial_cmp(&b.0).unwrap_or(std::cmp::Ordering::Equal));
    let mut corners: Vec<(V3, V3)> = Vec::new();
    for g in ends.chunk_by(|a, b| a.0 == b.0).filter(|g| g.len() >= 3) {
        corners.push((g[0].0, unit(g.iter().fold([0.; 3], |s, e| add(s, e.1)))));
    }
    // A body with no edge at all chips anywhere.
    let round = net.round();
    let ways = if lengths.is_empty() { net.normals(&round) } else { Vec::new() };
    (0..n).map(|k| {
        let deep = size * (0.24 + 0.76 * dice.next().powf(1.5));
        let tilt: V3 = std::array::from_fn(|_| dice.from(-0.45, 0.45));
        let (at, n, along) = if lengths.is_empty() {
            let v = ((dice.next() * net.p.len() as f32) as usize).min(net.p.len() - 1);
            (net.p[v], ways[v], unit(relay_mesh::math::cross(ways[v], [0.3, 0.5, 0.8])))
        } else if !corners.is_empty() && dice.next() < 0.3 {
            let (at, n) = corners[((dice.next() * corners.len() as f32) as usize).min(corners.len() - 1)];
            (at, unit(add(n, tilt)), unit(add(tilt, [0.1, 0.2, 0.3])))
        } else {
            let s = &start.sharp[dice.pick(&lengths)];
            let along = unit(sub(s.ends[1], s.ends[0]));
            let (a, b) = (dice.from(0.3, 1.), dice.from(0.3, 1.));
            (lerp(s.ends[0], s.ends[1], dice.next()), unit(add(add(mul(s.n[0], a), mul(s.n[1], b)), mul(along, tilt[0] * 0.6))), along)
        };
        let wide = [deep * dice.from(2.4, 6.5), deep * dice.from(1.5, 2.8)];
        Bite { at, n, along, deep, wide, far: wide[0].max(wide[1]) * 2., rough: deep * dice.from(0.16, 0.3), splinter: 0., seed: seed * 31 + k as u32 * 7 }
    }).collect()
}

/// The ops one step comes to on a body.
fn ops<'a>(step: &'a Step, start: &Start, net: &Net, cell: f32) -> Vec<Op<'a>> {
    let s = start.scale;
    let f = |x: &Option<f64>, usual: f32| x.map_or(usual, |x| x as f32);
    let edges: f32 = start.sharp.iter().map(|e| len(sub(e.ends[1], e.ends[0]))).sum();
    // As many as its edges have room for, or its skin when it has none.
    let many = |every: f32| ((if edges > 0. { edges } else { net.area() / (every * 2.) }) / every).clamp(1., 260.) as usize;
    match step {
        Step::Push { by, marks } => vec![Op::Push(by, marks)],
        Step::Mark { name, by } => vec![Op::Mark(name, by)],
        Step::Worn { r, uneven, seed } => vec![Op::Worn { r: f(r, 0.012 * s).max(cell), uneven: *uneven as f32, seed: *seed }],
        Step::Chips { n, size, seed } => {
            let size = f(size, 0.034 * s);
            vec![Op::Break(chips(start, net, n.map_or(many(size * 13.), |n| n as usize), size, *seed))]
        }
        Step::Snap { at, way, rough, grain, seed } => {
            let way = unit(way.map(|x| x as f32));
            // How thick it is across the break.
            let mut size: Vec<f32> = (0..3).map(|k| (start.hi[k] - start.lo[k]) * (1. - way[k].abs())).filter(|x| *x > 1e-5).collect();
            size.sort_by(f32::total_cmp);
            let thick = (size.first().copied().unwrap_or(0.1) * size.last().copied().unwrap_or(0.1)).sqrt();
            let splinter = if grain.is_some() { (thick * 0.12).max(cell * 4.) } else { 0. };
            let at = at.map(|x| x as f32);
            vec![Op::Break(vec![Bite { at, n: way, along: way, deep: 0., wide: [0.; 2], far: len(sub(start.hi, start.lo)) * 2. + len(sub(at, start.lo)), rough: f(rough, if grain.is_some() { thick * 0.62 } else { thick * 0.07 }), splinter, seed: *seed }])]
        }
        Step::Drips { n, r, long, pool, seed } => {
            let r = f(r, ((start.hi[0] - start.lo[0]) + (start.hi[1] - start.lo[1])) * 0.036);
            vec![Op::Drips { n: n.map_or(14, |n| n as usize), r: r.max(cell * 1.5), long: *long as f32, pool: *pool as f32, seed: *seed }]
        }
        Step::Tooled { deep, wide, seed } => vec![Op::Skin(vec![Stuff::Tooled { deep: f(deep, 0.0022 * s), wide: f(wide, 0.017 * s).max(cell * 4.), seed: *seed }])],
        Step::Pits { size, deep, share, seed } => {
            let size = f(size, 0.016 * s).max(cell * 4.);
            vec![Op::Skin(vec![Stuff::Pits { size, deep: f(deep, size * 0.22), share: *share as f32, seed: *seed }])]
        }
        Step::Cracks { size, deep, share, grain, seed } => vec![Op::Skin(vec![Stuff::Cracks { size: f(size, 0.36 * s), deep: f(deep, 0.007 * s), share: *share as f32, grain: grain.map(usize::from), ends: None, seed: *seed }])],
        Step::Dents { size, deep, share, seed } => {
            let size = f(size, 0.07 * s).max(cell * 6.);
            vec![Op::Skin(vec![Stuff::Dents { size, deep: f(deep, size * 0.06), share: *share as f32, seed: *seed }])]
        }
        Step::Weather { what, age, scale, grain, seed } => {
            let (a, s, seed) = (*age as f32, s * *scale as f32, *seed);
            let deep = |x: f32| x.min(start.wall * 0.16);
            let g = grain.map_or(start.long(), usize::from);
            match what.as_str() {
                "wood" => {
                    let size = (0.012 + 0.02 * a) * s;
                    let s = s.max(0.25);
                    vec![
                        Op::Worn { r: ((0.003 + 0.011 * a) * s).max(cell), uneven: 0.75, seed },
                        Op::Break(chips(start, net, (many(size * 40.) as f32 * a) as usize, size, seed + 3)),
                        Op::Skin(vec![
                            Stuff::Dents { size: 0.09 * s, deep: deep(0.0026 * s * a), share: 0.35, seed: seed + 5 },
                            Stuff::Grain { deep: deep((0.0004 + 0.0011 * a) * s.max(0.5)), axis: g, seed: seed + 6 },
                            Stuff::Cracks { size: 0.085 * s, deep: deep(0.008 * s * (0.4 + a)), share: 0.08 + 0.24 * a, grain: Some(g), ends: Some([start.lo[g], start.hi[g]]), seed: seed + 7 },
                        ]),
                    ]
                }
                "metal" => {
                    // By how thick it is, not how long.
                    let s = (start.wall / 0.012).clamp(0.25, 2.2) * *scale as f32;
                    vec![Op::Skin(vec![
                        Stuff::Lumps { size: 0.05 * s, deep: deep(0.0006 * s * (0.3 + a)), seed: seed + 1 },
                        Stuff::Dents { size: 0.03 * s, deep: deep(0.0011 * s * a), share: 0.4, seed: seed + 2 },
                        Stuff::Nicks { size: 0.017 * s.max(0.6), deep: (0.003 * s.max(0.6) * a).min(start.wall * 0.3), soft: deep(0.0005 * s * a), seed: seed + 3 },
                        Stuff::Eaten { size: 0.06 * s, deep: deep(0.0006 * s * a), share: 0.42 * a, seed: seed + 4 },
                    ])]
                }
                "clay" => {
                    let size = (0.012 + 0.022 * a) * s.max(0.3);
                    vec![
                        Op::Worn { r: ((0.003 + 0.007 * a) * s).max(cell), uneven: 0.6, seed },
                        Op::Break(chips(start, net, (many(size * 14.) as f32 * a * 0.8) as usize, size.min(start.wall * 1.3), seed + 3)),
                        Op::Worn { r: (0.0025 * s * a).max(cell * 1.2), uneven: 0.8, seed: seed + 4 },
                        Op::Skin(vec![
                            Stuff::Lumps { size: 0.13 * s, deep: deep(0.004 * s), seed: seed + 5 },
                            Stuff::Pits { size: (0.012 * s).max(cell * 4.), deep: deep(0.0018 * s), share: 0.35 * a, seed: seed + 6 },
                            Stuff::Cracks { size: 0.24 * s, deep: deep(0.006 * s * (0.4 + a)), share: 0.2 + 0.4 * a, grain: None, ends: None, seed: seed + 7 },
                            Stuff::Raw { size: 0.03 * s, deep: deep(0.0016 * s) },
                        ]),
                    ]
                }
                _ => {
                    let size = (0.018 + 0.05 * a) * s;
                    vec![
                        Op::Worn { r: ((0.005 + 0.016 * a) * s).max(cell), uneven: 0.8, seed },
                        Op::Break(chips(start, net, (many(size * 7.) as f32 * (0.25 + a)) as usize, size, seed + 3)),
                        Op::Worn { r: (0.006 * s * a).max(cell * 1.2), uneven: 0.9, seed: seed + 4 },
                        Op::Skin(vec![
                            Stuff::Lumps { size: 0.3 * s, deep: deep(0.009 * s * (0.4 + a)), seed: seed + 5 },
                            Stuff::Tooled { deep: deep(0.0032 * s), wide: (0.021 * s).max(cell * 4.), seed: seed + 6 },
                            Stuff::Pits { size: (0.017 * s).max(cell * 4.), deep: deep(0.0034 * s), share: 0.55 * a, seed: seed + 7 },
                            Stuff::Pits { size: 0.062 * s, deep: deep(0.0075 * s), share: 0.2 * a, seed: seed + 8 },
                            Stuff::Cracks { size: 0.42 * s, deep: deep(0.0075 * s), share: 0.12 + 0.36 * a, grain: None, ends: None, seed: seed + 9 },
                            Stuff::Raw { size: 0.045 * s, deep: deep(0.0034 * s) },
                        ]),
                    ]
                }
            }
        }
    }
}

/// A body being worked: as a grid while things are taken off or put on, else as a net.
struct Body {
    net: Net,
    grid: Option<Grid>,
    cell: f32,
    pad: V3,
    band: f32,
    split: bool,
    whole: bool,
}

impl Body {
    fn grid(&mut self) -> Result<&mut Grid, String> {
        if self.grid.is_none() {
            self.net.closed().map_err(|p| format!("the solid is not closed (an open edge at {p:.3?}), so nothing can be broken off or worn round; cap it, or give a sheet a thickness with thicken()"))?;
            self.grid = Some(Grid::of(&self.net, self.cell, self.pad, self.band)?);
        }
        Ok(self.grid.as_mut().expect("made"))
    }

    /// Its skin, no edge of it longer than asked.
    fn net(&mut self) -> &mut Net {
        if let Some(mut g) = self.grid.take() {
            let mut new = g.net(self.whole);
            drop(g);
            // What ran has no edge finer than itself.
            new.soften("run", 6);
            let old = std::mem::take(&mut self.net);
            if !old.marks.is_empty() {
                let old = old.mesh();
                let mut to = Mesh::from_triangles(new.p.clone(), &new.tris);
                carry(&[&old], &mut to, 0.02);
                // Not where it is new skin.
                let fresh: Vec<f32> = (0..new.p.len()).map(|v| ["broken", "run"].iter().filter_map(|m| new.mark(m)).map(|m| m[v]).fold(0., f32::max)).collect();
                Net::of_marks(&to).into_iter().for_each(|(n, v)| new.write(&n, v.into_iter().zip(&fresh).map(|(x, f)| x * (1. - f)).collect(), false));
            }
            self.net = new;
        } else if !self.split {
            self.net.split(self.cell * 1.9);
        }
        self.split = true;
        &mut self.net
    }
}

/// Does a sculpting's steps on the mesh of what it is of.
pub fn run(s: &Sculpt, of: &Mesh) -> Result<Mesh, String> {
    let net = Net::of(of);
    if net.tris.is_empty() {
        return Err("there is nothing to sculpt".into());
    }
    let start = Start::of(&net);
    let whole = net.pieces() == 1;
    let usual = (net.area() as f64 / (SQUARES / s.share.max(1) as f64).max(90_000.)).sqrt();
    // What is thin gets a finer net, or it could not be told from nothing.
    let cell = s.fine.map_or((usual as f32).min(start.least() / 7.), |f| f as f32).max(2e-5);
    let all: Vec<Op> = s.steps.iter().flat_map(|x| ops(x, &start, &net, cell)).collect();
    let (mut pad, mut band) = ([0f32; 3], 0f32);
    for o in &all {
        match o {
            Op::Worn { r, .. } => band = band.max(r * 1.6),
            Op::Drips { r, pool, .. } => {
                let wide = (r * 2.5).max(pool * 1.7 + r);
                pad = [pad[0].max(wide), pad[1].max(wide), pad[2].max(r * 2.)];
                band = band.max(r * 0.6);
            }
            _ => {}
        }
    }
    let on_grid = |o: &Op| matches!(o, Op::Worn { .. } | Op::Break(_) | Op::Drips { .. });
    let cell = if all.iter().any(on_grid) {
        let fits = grid::cell_for(start.lo, start.hi, pad, cell);
        if s.fine.is_some_and(|f| fits > f as f32 * 1.02) {
            return Err(format!("fine={} makes too many points for a body this large; {:.4} fits", s.fine.unwrap_or(0.), fits));
        }
        fits
    } else {
        cell
    };
    let mut b = Body { net, grid: None, cell, pad, band: band + cell * 3., split: false, whole };
    for o in all {
        match o {
            Op::Worn { r, uneven, seed } => b.grid()?.worn(r, uneven, seed),
            Op::Break(bites) => if !bites.is_empty() { b.grid()?.broken(&bites) },
            Op::Drips { n, r, long, pool, seed } => drips(&mut b, &start, n, r, long, pool, seed)?,
            Op::Skin(stuff) => {
                let net = b.net();
                let round = net.round();
                let normals = net.normals(&round);
                let m = skin::moves(net, &normals, &stuff, &start.sharp, cell);
                net.write("low", m.low, false);
                net.write("edge", m.edge, false);
                let normals = match m.back {
                    Some(back) => {
                        net.p.par_iter_mut().zip(&back).for_each(|(p, b)| *p = add(*p, *b));
                        net.normals(&round)
                    }
                    None => normals,
                };
                net.push(&normals, &round, m.out);
            }
            Op::Push(by, marks) => {
                let net = b.net();
                let round = net.round();
                let normals = net.normals(&round);
                let all: Vec<&Field> = std::iter::once(by).chain(marks.iter().map(|m| &m.1)).collect();
                let mut got = numbers(net, &normals, &all, cell).into_iter();
                let mut h = got.next().expect("asked");
                marks.iter().zip(got).for_each(|((name, _), v)| net.write(name, v.into_iter().map(|x| x.clamp(0., 1.)).collect(), false));
                let far = h.par_iter().map(|h| h.abs()).reduce(|| 0., f32::max);
                if far > cell * 2.5 && net.steep(&h) && net.closed().is_ok() {
                    net.held(&normals, &mut h);
                    // So far that points moved each by itself would pass through one another.
                    let mut g = Grid::pushed(net, &h, cell)?;
                    let mut new = g.net(whole);
                    drop(g);
                    if !net.marks.is_empty() {
                        net.p.par_iter_mut().zip(&normals).zip(&h).for_each(|((p, n), h)| *p = add(*p, mul(*n, *h)));
                        let mut to = Mesh::from_triangles(new.p.clone(), &new.tris);
                        carry(&[&net.clone().mesh()], &mut to, 0.05);
                        new.marks = Net::of_marks(&to);
                    }
                    *net = new;
                } else {
                    net.push(&normals, &round, h);
                }
            }
            Op::Mark(name, by) => {
                let net = b.net();
                let round = net.round();
                let normals = net.normals(&round);
                let v = numbers(net, &normals, &[by], cell).remove(0);
                net.write(name, v.into_iter().map(|x| x.clamp(0., 1.)).collect(), true);
            }
        }
    }
    let net = b.net();
    if net.tris.is_empty() {
        return Err("nothing is left of it".into());
    }
    // What broke off took the rest with it.
    if let Some(broken) = net.mark("broken").cloned() {
        net.marks.iter_mut().filter(|m| m.0 == "edge").for_each(|m| m.1.iter_mut().zip(&broken).for_each(|(e, b)| *e *= 1. - b * 0.7));
    }
    let net = std::mem::take(net);
    Ok(dressed(net.mesh(), of))
}

/// The faces of a body made anew wear what the nearest of the old did: UVs, and what a cut made.
fn dressed(mut m: Mesh, of: &Mesh) -> Mesh {
    let t = of.weld(1e-6).triangulate();
    let (uv, inner) = (t.v2s("uv").filter(|u| u.iter().any(|x| *x != [0.; 2])), t.f32s("inner").filter(|i| i.iter().any(|x| *x > 0.)));
    if uv.is_some() || inner.is_some() {
        let tree = Bvh::of(&t);
        let (lo, hi) = tree.bounds();
        let far = len(sub(hi, lo));
        let own: Vec<u32> = (0..m.faces()).into_par_iter().map(|f| {
            let v = m.face_verts(f);
            let mid = mul(v.iter().fold([0.; 3], |s, v| add(s, m.positions[*v as usize])), 1. / 3.);
            // By which way it faces too: at an edge the nearest is on either side.
            tree.nearest(sub(mid, mul(m.face_normal(f), far * 1e-5)), far).map_or(0, |h| h.2)
        }).collect();
        if let Some(uv) = uv {
            let new: Vec<[f32; 2]> = (0..m.corners()).into_par_iter().map(|c| {
                let f = own[c / 3] as usize * 3;
                crate::solid::mix(m.positions[m.corner_verts[c] as usize], tree.triangles()[f / 3], [uv[f], uv[f + 1], uv[f + 2]])
            }).collect();
            m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(new)));
        }
        if let Some(inner) = inner {
            m.set_layer("inner", Domain::Face, Data::F32(Arc::new(own.iter().map(|f| inner[*f as usize]).collect())));
        }
    }
    m
}

/// Fields of the paint worked out at a net's points.
pub(crate) fn numbers(net: &Net, normals: &[V3], fields: &[&Field], cell: f32) -> Vec<Vec<f32>> {
    let mut named: Vec<&Field> = Vec::new();
    fields.iter().for_each(|f| f.each(&mut |x| if !named.contains(&x) { named.push(x) }));
    let body = net.clone().mesh();
    let mut scene = Scene { frames: paint::frames(&body), marks: net.marks.clone(), ..Default::default() };
    paint::lay(&named, cell, || Bvh::of(&body), |_| None, &mut scene);
    // What takes rays is found first, and read back as if it were a mark.
    let rays: Vec<Field> = named.iter().filter(|f| matches!(f, Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. })).map(|f| (*f).clone()).collect();
    if !rays.is_empty() {
        let n = rays.len();
        let round = bake::Round::new(&body, &rays);
        let mut got = vec![0f32; net.p.len() * n];
        got.par_chunks_mut(n).enumerate().with_min_len(256).for_each_init(Vec::new, |near, (v, got)| {
            let s = bake::Spot { p: net.p[v], n: normals[v], ..Default::default() };
            round.look(&s, noise::unit(noise::hash(v as i32, 5, 1, 9)) * std::f32::consts::TAU, near, got);
        });
        let (start, corners) = net.round();
        for (k, f) in rays.iter().enumerate() {
            // Neighbours sent theirs other ways.
            let v = (0..net.p.len()).into_par_iter().map(|v| {
                let (mut s, mut all) = (got[v * n + k], 1.);
                for c in &corners[start[v] as usize..start[v + 1] as usize] {
                    let w = net.tris[*c as usize / 3][(*c as usize + 1) % 3] as usize;
                    s += got[w * n + k];
                    all += 1.;
                }
                bake::Round::told(f, s / all)
            }).collect();
            scene.marks.push((ray_name(f), v));
        }
    }
    let run: Vec<Field> = fields.iter().map(|f| read_back(f)).collect();
    let mut out: Vec<Vec<f32>> = run.iter().map(|_| vec![0f32; net.p.len()]).collect();
    const RUN: usize = 256;
    let mut rows: Vec<Vec<&mut [f32]>> = (0..net.p.len().div_ceil(RUN)).map(|_| Vec::new()).collect();
    out.iter_mut().for_each(|o| o.chunks_mut(RUN).zip(&mut rows).for_each(|(c, r)| r.push(c)));
    rows.into_par_iter().enumerate().for_each_init(Batch::default, |b, (k, mut row)| {
        b.clear();
        b.px = cell * 0.6;
        for (v, (&p, &n)) in net.p.iter().zip(normals).enumerate().skip(k * RUN).take(RUN) {
            b.p.push(p);
            b.n.push(n);
            // Laid flat by the side it faces.
            let a = (0..3).max_by(|a, b| n[*a].abs().total_cmp(&n[*b].abs())).unwrap_or(2);
            b.flat.push(match a { 0 => [p[1], p[2]], 1 => [p[0], p[2]], _ => [p[0], p[1]] });
            b.uv.push([0.; 2]);
            b.part.push(0);
            b.at.push(v as u32);
            b.of.push(([v as u32; 3], [1., 0., 0.]));
        }
        run.iter().zip(row.iter_mut()).for_each(|(f, o)| f.run(b, &scene, o));
    });
    out
}

fn ray_name(f: &Field) -> String {
    format!("rays {f:?}")
}

fn read_back(f: &Field) -> Field {
    let b = |f: &Field| Box::new(read_back(f));
    match f {
        Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. } => Field::Mark(ray_name(f)),
        Field::Op { how, of } => Field::Op { how: *how, of: of.iter().map(read_back).collect() },
        Field::Step { of, a, b: to } => Field::Step { of: b(of), a: *a, b: *to },
        Field::Curve { of, points } => Field::Curve { of: b(of), points: points.clone() },
        Field::Wave { of, period } => Field::Wave { of: b(of), period: *period },
        Field::Pow { of, by } => Field::Pow { of: b(of), by: *by },
        f => f.clone(),
    }
}

/// How far a run falls, the places on its way with which way the skin faces there, and its number.
type Fall = (f32, Vec<(V3, V3)>, u32);

/// Something thick that ran down from the top edges: each run follows the skin as it falls.
fn drips(b: &mut Body, start: &Start, n: usize, r: f32, long: f32, pool: f32, seed: u32) -> Result<(), String> {
    b.grid()?;
    let whole = b.whole;
    let g = b.grid.as_mut().expect("made");
    let net = g.net(whole);
    let round = net.round();
    let ways = net.normals(&round);
    let tree = Bvh::new(net.tris.iter().map(|t| t.map(|v| net.p[v as usize])).collect());
    let (floor, high) = (start.lo[2], start.hi[2] - start.lo[2]);
    let mut dice = Dice::new(seed, 23);
    // Shoulders: where the top turns over into a side.
    let some: Vec<usize> = (0..net.p.len()).filter(|v| (0.15..0.85).contains(&ways[*v][2]) && net.p[*v][2] > floor + high * 0.45).collect();
    if some.is_empty() {
        return Err("drips() found no edge at its top to run down from".into());
    }
    let step = r * 0.4;
    let ask: Vec<(usize, u32)> = (0..n * 14).map(|k| (some[((dice.next() * some.len() as f32) as usize).min(some.len() - 1)], k as u32)).collect();
    let far = len(sub(start.hi, start.lo));
    let mut falls: Vec<Fall> = ask.par_iter().map(|&(v, k)| {
        let mut at = net.p[v];
        let mut path = vec![(at, ways[v])];
        for _ in 0..(high * 3. / step) as usize {
            let (_, _, t) = tree.nearest(at, far).expect("within");
            let [a, b, c] = tree.triangles()[t as usize];
            let n = unit(relay_mesh::math::cross(sub(b, a), sub(c, a)));
            let n = unit(lerp(path[path.len() - 1].1, n, 0.35));
            let down = add([0., 0., -1.], mul(n, n[2]));
            // On flat ground, or hanging under a ledge, it stops.
            if len(down) < 0.25 || n[2] < -0.55 {
                break;
            }
            let side = relay_mesh::math::cross(n, unit(down));
            let sway = noise::smooth(mul(at, 0.16 / r), seed + k * 3, [0; 3]) * 0.4;
            let to = add(at, mul(unit(add(unit(down), mul(side, sway))), step));
            at = tree.nearest(to, far).expect("within").1;
            path.push((at, n));
            if at[2] < floor + r * 0.3 {
                break;
            }
        }
        // The skin's own facets are not its way.
        for _ in 0..6 {
            let was = path.clone();
            for i in 1..path.len().saturating_sub(1) {
                path[i] = (lerp(was[i].0, lerp(was[i - 1].0, was[i + 1].0, 0.5), 0.6), unit(lerp(was[i].1, lerp(was[i - 1].1, was[i + 1].1, 0.5), 0.6)));
            }
        }
        let drop = path[0].0[2] - path[path.len() - 1].0[2];
        (drop, path, k)
    }).collect();
    // Those that fall farthest, and not side by side.
    falls.retain(|f| f.0 > high * 0.25);
    let mut runs: Vec<Vec<Drop>> = Vec::new();
    let mut tops: Vec<V3> = Vec::new();
    let mut lands = Vec::new();
    for (_, path, k) in falls {
        if runs.len() == n {
            break;
        }
        if tops.iter().any(|t| len(sub(*t, path[0].0)) < r * dice.from(0.7, 2.2)) {
            continue;
        }
        tops.push(path[0].0);
        let share = (long * dice.from(0.25, 1.35)).min(1.);
        let own = r * (0.5 + 1.1 * dice.next().powf(1.6));
        let last = ((path.len() as f32 * share) as usize).clamp(3.min(path.len()), path.len());
        // A short one is thin: thick, it would be a lump.
        let own = own.min((last as f32 * step * 0.12).max(r * 0.35));
        if share >= 1. {
            lands.push(([path[last - 1].0[0], path[last - 1].0[1]], own * 1.6));
        }
        runs.push(path[..last].iter().enumerate().map(|(i, (p, n))| {
            // Thick where it leaves, thin along its way, with a drop at its end.
            let (from, left) = (i as f32 * step / own, (last - 1 - i) as f32 * step / own);
            let thick = 0.72 + 0.25 * (-from / 4.).exp() - 0.55 * (-from / 0.9).exp() + if share < 1. { 0.5 * (-((left - 0.9) / 1.3).powi(2)).exp() } else { 0. } + 0.2 * noise::smooth([i as f32 * step / own * 0.32, k as f32 * 7.3, 0.], seed, [0; 3]);
            let r = own * thick;
            Drop { at: sub(*p, mul(*n, r * 0.42)), r }
        }).collect());
    }
    let pool = (pool > 0.).then(|| Pool { z: floor, high: (r * 1.5).min(pool * 0.35), wide: pool, falls: lands, seed });
    g.run_over(&runs, pool);
    Ok(())
}

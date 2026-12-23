//! Copies: put where a recipe says, strewn over a surface, and set along the rims of flat faces.

use super::Dice;
use crate::recipe::Shape;
use crate::sculpt::net::Net;
use super::thinned;
use crate::solid::Files;
use crate::tex::field::Field;
use manifold_rust::cross_section::CrossSection;
use manifold_rust::linalg::Vec2;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, Xf, V3};
use relay_mesh::{Edges, Mesh};
use serde::Serialize;
use std::collections::HashMap;

/// The most triangles copies may come to.
const MOST: usize = 8_000_000;

pub fn copies(of: &[Mesh], at: &[(u32, Xf)]) -> Result<Mesh, String> {
    let all: usize = at.iter().map(|(i, _)| of[*i as usize].corners() / 3).sum();
    if all > MOST {
        return Err(format!("{} copies come to {:.1} million triangles; use fewer, or a simpler shape", at.len(), all as f64 / 1e6));
    }
    let of: Vec<Mesh> = of.iter().map(|m| if m.v2s("uv").is_some() { m.clone() } else { with_uv(m) }).collect();
    let put: Vec<Mesh> = at.par_iter().map(|(i, xf)| { let mut m = of[*i as usize].clone(); m.transform(xf); m }).collect();
    Ok(crate::build::join(&put.iter().collect::<Vec<_>>()))
}

fn with_uv(m: &Mesh) -> Mesh {
    let mut m = m.clone();
    let n = m.corners();
    m.set_layer("uv", relay_mesh::Domain::Corner, relay_mesh::Data::V2(std::sync::Arc::new(vec![[0.; 2]; n])));
    m
}

/// A place standing on `n`, turned `turn` radians about it.
pub fn standing(at: V3, n: V3, turn: f32, scale: f32) -> Xf {
    let x = unit(if n[2].abs() < 0.95 { cross([0., 0., 1.], n) } else { cross([0., 1., 0.], n) });
    let y = cross(n, x);
    let (s, c) = turn.sin_cos();
    let (x, y) = (add(mul(x, c), mul(y, s)), sub(mul(y, c), mul(x, s)));
    Xf(std::array::from_fn(|k| [(x[k] * scale) as f64, (y[k] * scale) as f64, (n[k] * scale) as f64, at[k] as f64]))
}

// ------------------------------------------------------------------ strewn

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Scatter {
    pub of: Vec<Shape>,
    pub on: Shape,
    pub n: Option<u32>,
    /// How many to a square metre.
    pub density: Option<f64>,
    /// Room between two, or none for what their own size asks.
    pub gap: Option<f64>,
    /// Where they lie, 0 to 1.
    pub by: Option<Field>,
    pub seed: u64,
    /// 1: square to the surface; 0: upright.
    pub align: f64,
    pub turn: f64,
    pub lean: f64,
    pub scale: [f64; 2],
    pub sink: f64,
    /// The slopes they lie on, in degrees from level.
    pub slope: [f64; 2],
    pub overlap: bool,
}

pub fn scatter(s: &Scatter, files: &Files) -> Result<Mesh, String> {
    let of: Vec<Mesh> = s.of.par_iter().map(|x| thinned(x, files, 1200)).collect::<Result<_, _>>()?;
    let on = thinned(&s.on, files, 60_000)?.triangulate();
    let at = strew(s, &of, &on)?;
    if at.is_empty() {
        return Err("scatter() found nowhere to put anything: no face of the surface is within `slope` and where `by` is above 0".into());
    }
    copies(&of, &at)
}

fn strew(s: &Scatter, of: &[Mesh], on: &Mesh) -> Result<Vec<(u32, Xf)>, String> {
    // How wide each is, standing.
    let wide: Vec<f32> = of.iter().map(|m| { let r: f32 = m.positions.iter().map(|p| p[0].hypot(p[1])).fold(0., f32::max); r.max(1e-5) }).collect();
    let mean = wide.iter().sum::<f32>() / wide.len() as f32 * ((s.scale[0] + s.scale[1]) / 2.) as f32;
    let (steep, flat) = ((s.slope[1].to_radians() as f32).cos(), (s.slope[0].to_radians() as f32).cos());
    // A mask is worked out at points close enough to show its shape.
    let mut net = Net::bare(on);
    let mask = match &s.by {
        None => None,
        Some(f) => {
            let (lo, hi) = net.bounds();
            net.split((len(sub(hi, lo)) / 140.).max(1e-4));
            let normals = net.normals(&net.round());
            Some(crate::sculpt::numbers(&net, &normals, &[f], len(sub(hi, lo)) / 140.).remove(0))
        }
    };
    let mut sums = Vec::with_capacity(net.tris.len());
    let mut sum = 0f64;
    for t in &net.tris {
        let [a, b, c] = t.map(|v| net.p[v as usize]);
        let raw = cross(sub(b, a), sub(c, a));
        let up = unit(raw)[2];
        let m = mask.as_ref().map_or(1., |m| t.iter().map(|v| m[*v as usize].clamp(0., 1.)).sum::<f32>() / 3.);
        sum += if up >= steep - 1e-4 && up <= flat + 1e-4 { (len(raw) * 0.5 * m) as f64 } else { 0. };
        sums.push(sum);
    }
    if sum <= 0. || !sum.is_finite() { return Ok(Vec::new()) }
    let n = match (s.n, s.density) {
        (Some(n), _) => n as usize,
        (None, Some(d)) => (sum * d).round().clamp(1., 400_000.) as usize,
        // As many as leave about as much bare as is covered.
        _ => (sum / (mean as f64 * mean as f64 * 7.)).round().clamp(1., 20_000.) as usize,
    };
    let normals = net.normals(&net.round());
    let mut dice = Dice::new(s.seed, 0x5CA7);
    // Even in the large and uneven in the small: each keeps its distance, less of it as room runs out.
    let own = |i: usize, k: f32| wide[i] * k * 0.82;
    let mut room = s.gap.map_or((sum / n as f64 * 0.72).sqrt() as f32, |g| g as f32);
    let floor = s.gap.map_or(0., |g| g as f32);
    let cell = room.max(wide.iter().fold(0f32, |a, w| a.max(*w)) * s.scale[1] as f32 * 1.7).max(1e-5);
    let mut grid: HashMap<[i32; 3], Vec<(V3, f32)>> = HashMap::new();
    let key = |p: V3| p.map(|x| (x / cell).floor() as i32);
    let mut out: Vec<(u32, Xf)> = Vec::with_capacity(n);
    let (mut missed, mut tries) = (0usize, 0usize);
    while out.len() < n && tries < n * 60 + 2000 {
        tries += 1;
        let t = net.tris[dice.pick(&sums)];
        let (mut u, mut v) = (dice.next() as f32, dice.next() as f32);
        if u + v > 1. { (u, v) = (1. - u, 1. - v) }
        let share = [1. - u - v, u, v];
        let mix = |of: &[V3]| t.iter().zip(share).fold([0.; 3], |s, (v, w)| add(s, mul(of[*v as usize], w)));
        let p = mix(&net.p);
        let i = dice.below(of.len());
        let k = dice.from(s.scale[0], s.scale[1]) as f32;
        let r = if s.overlap { 0. } else { own(i, k) };
        let near = {
            let c = key(p);
            (0..27).any(|q| grid.get(&[c[0] + q % 3 - 1, c[1] + q / 3 % 3 - 1, c[2] + q / 9 - 1]).is_some_and(|g| g.iter().any(|(o, or)| len(sub(*o, p)) < room.max(r + or))))
        };
        if near {
            missed += 1;
            if missed > 40 && room > floor { (room, missed) = ((room * 0.9).max(floor), 0); if room < 1e-6 { room = 0. } }
            continue;
        }
        missed = 0;
        grid.entry(key(p)).or_default().push((p, r));
        let raw = { let [a, b, c] = t.map(|v| net.p[v as usize]); unit(cross(sub(b, a), sub(c, a))) };
        // Round where the skin is round; flat right up to an edge.
        let face = unit(t.iter().zip(share).fold([0.; 3], |s, (v, w)| { let n = normals[*v as usize]; add(s, mul(if dot(raw, n) > 0.8 { n } else { raw }, w)) }));
        let mut up = unit(lerp([0., 0., 1.], face, s.align as f32));
        if len(up) < 0.5 { up = face }
        if s.lean > 0. {
            let (a, l) = (dice.from(0., std::f64::consts::TAU), (s.lean * dice.next()).to_radians());
            let x = standing([0.; 3], up, a as f32, 1.);
            let side: V3 = std::array::from_fn(|k| x.0[k][0] as f32);
            up = unit(add(mul(up, l.cos() as f32), mul(side, l.sin() as f32)));
        }
        let turn = dice.from(-0.5, 0.5) * s.turn.to_radians();
        out.push((i as u32, standing(sub(p, mul(up, s.sink as f32 * k)), up, turn as f32, k)));
    }
    Ok(out)
}

// ------------------------------------------------------------------ flat faces

/// A flat part of a body: where its plane is, and its outline there with holes the other way round.
pub struct Patch {
    pub xf: Xf,
    pub region: CrossSection,
    pub area: f64,
}

/// What faces a side: "top", "front" (-y), "x", "-x" ..., "sides" or "all".
#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum Side {
    Way(V3),
    Sides,
    All,
}

impl Side {
    pub const NAMES: [&'static str; 12] = ["top", "bottom", "front", "back", "sides", "all", "x", "-x", "y", "-y", "z", "-z"];

    pub fn named(s: &str) -> Option<Side> {
        Some(match s {
            "top" | "z" => Side::Way([0., 0., 1.]),
            "bottom" | "-z" => Side::Way([0., 0., -1.]),
            "front" | "-y" => Side::Way([0., -1., 0.]),
            "back" | "y" => Side::Way([0., 1., 0.]),
            "x" => Side::Way([1., 0., 0.]),
            "-x" => Side::Way([-1., 0., 0.]),
            "sides" => Side::Sides,
            "all" => Side::All,
            _ => return None,
        })
    }

    fn faces(&self, n: V3) -> bool {
        match self {
            Side::Way(w) => dot(*w, n) > 0.9,
            Side::Sides => n[2].abs() < 0.5,
            Side::All => true,
        }
    }
}

/// The flat parts of a body that face a side, none smaller than a hundredth of the largest.
pub fn patches(m: &Mesh, side: &Side, within: Option<&[[f64; 3]; 2]>) -> Vec<Patch> {
    let t = m.weld(1e-6).triangulate();
    let e = Edges::new(&t);
    let n: Vec<V3> = (0..t.faces()).map(|f| t.face_normal(f)).collect();
    let (lo, hi) = t.bounds().unwrap_or_default();
    let tight = len(sub(hi, lo)) * 1e-4;
    // Faces in one plane that touch are one.
    let mut own: Vec<u32> = (0..t.faces() as u32).collect();
    fn root(p: &mut [u32], mut x: u32) -> u32 { while p[x as usize] != x { p[x as usize] = p[p[x as usize] as usize]; x = p[x as usize]; } x }
    for i in 0..e.len() {
        let c = e.corners_of(i);
        if c.len() != 2 { continue }
        let (a, b) = (e.corner_face[c[0] as usize], e.corner_face[c[1] as usize]);
        if dot(n[a as usize], n[b as usize]) > 0.99995 {
            let (a, b) = (root(&mut own, a), root(&mut own, b));
            own[a.max(b) as usize] = a.min(b);
        }
    }
    let mut groups: std::collections::BTreeMap<u32, Vec<u32>> = Default::default();
    for f in 0..t.faces() as u32 { groups.entry(root(&mut own, f)).or_default().push(f) }
    let mut out: Vec<Patch> = groups.into_values().filter_map(|g| {
        let raw = g.iter().fold([0.; 3], |s, f| add(s, t.face_normal_raw(*f as usize)));
        let up = unit(raw);
        if !side.faces(up) { return None }
        let at = t.positions[t.face_verts(g[0] as usize)[0] as usize];
        // Every point in the plane: a slow bend is not flat.
        if g.iter().any(|f| t.face_verts(*f as usize).iter().any(|v| dot(sub(t.positions[*v as usize], at), up).abs() > tight)) { return None }
        if let Some([a, b]) = within {
            let mid = g.iter().flat_map(|f| t.face_verts(*f as usize)).fold([0f32; 3], |s, v| add(s, t.positions[*v as usize]));
            let mid = mul(mid, 1. / (g.len() * 3) as f32);
            if (0..3).any(|k| (mid[k] as f64) < a[k] - 1e-6 || mid[k] as f64 > b[k] + 1e-6) { return None }
        }
        let xf = standing(at, up, 0., 1.);
        let (x, y): (V3, V3) = (std::array::from_fn(|k| xf.0[k][0] as f32), std::array::from_fn(|k| xf.0[k][1] as f32));
        let tris: Vec<Vec<Vec2>> = g.iter().map(|f| t.face_verts(*f as usize).iter().map(|v| { let d = sub(t.positions[*v as usize], at); Vec2::new(dot(d, x) as f64, dot(d, y) as f64) }).collect()).collect();
        // The rim: the edges only one of them has, strung together.
        let mut next: HashMap<u32, Vec<u32>> = HashMap::new();
        let mut inside: std::collections::HashSet<(u32, u32)> = Default::default();
        for f in &g { let v = t.face_verts(*f as usize); (0..3).for_each(|k| { inside.insert((v[k], v[(k + 1) % 3])); }) }
        let mut starts: Vec<(u32, u32)> = inside.iter().filter(|(a, b)| !inside.contains(&(*b, *a))).copied().collect();
        starts.sort_unstable();
        starts.iter().for_each(|(a, b)| next.entry(*a).or_default().push(*b));
        let flat = |v: u32| { let d = sub(t.positions[v as usize], at); Vec2::new(dot(d, x) as f64, dot(d, y) as f64) };
        let mut loops: Vec<Vec<Vec2>> = Vec::new();
        for (a, _) in &starts {
            let mut lp = Vec::new();
            let mut v = *a;
            while let Some(b) = next.get_mut(&v).and_then(Vec::pop) { lp.push(flat(v)); v = b; }
            if lp.len() > 2 { loops.push(lp) }
        }
        let area = len(raw) as f64 / 2.;
        if loops.is_empty() { return Some(Patch { xf, region: CrossSection::new(tris), area }) }
        Some(Patch { xf, region: CrossSection::new(loops), area })
    }).filter(|p| p.area > 0. && !p.region.is_empty()).collect();
    let most = out.iter().map(|p| p.area).fold(0., f64::max);
    out.retain(|p| p.area > most * 0.01);
    out.sort_by(|a, b| b.area.total_cmp(&a.area));
    out
}

/// Rivets and the like round the rims of flat faces, or in rows over them.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Studs {
    pub of: Shape,
    pub on: Shape,
    pub side: Side,
    pub every: f64,
    pub inset: f64,
    /// All over, in rows, and not only round the rim.
    pub fill: bool,
    /// Only where the rim turns.
    pub corners: bool,
    pub within: Option<[[f64; 3]; 2]>,
}

pub fn studs(s: &Studs, files: &Files) -> Result<Mesh, String> {
    let of = thinned(&s.of, files, 1200)?;
    let on = thinned(&s.on, files, 60_000)?;
    let mut at: Vec<(u32, Xf)> = Vec::new();
    for p in patches(&on, &s.side, s.within.as_ref()) {
        let inner = p.region.offset(-s.inset).simplify(s.every * 1e-3);
        let put = |x: f64, y: f64| (0u32, p.xf.then_after(&Xf::translate([x, y, 0.])));
        if s.fill {
            let b = inner.bounds();
            let (w, h) = (b.max.x - b.min.x, b.max.y - b.min.y);
            if w <= 0. || h <= 0. { continue }
            let polys = inner.to_polygons();
            let (nx, ny) = ((w / s.every).floor() as usize, (h / s.every).floor() as usize);
            if nx * ny > 100_000 { return Err("rivets(fill=True) would set over 100,000; make `every` larger".into()) }
            for j in 0..=ny {
                for i in 0..=nx {
                    let (x, y) = ((b.min.x + b.max.x - nx as f64 * s.every) / 2. + i as f64 * s.every, (b.min.y + b.max.y - ny as f64 * s.every) / 2. + j as f64 * s.every);
                    if inside(&polys, x, y, s.every * 1e-6) { at.push(put(x, y)) }
                }
            }
            continue;
        }
        for lp in inner.to_polygons() {
            // From corner to corner, evenly between.
            let n = lp.len();
            let turn = |i: usize| -> bool {
                let (a, b, c) = (lp[(i + n - 1) % n], lp[i], lp[(i + 1) % n]);
                let (d, e) = ((b.x - a.x, b.y - a.y), (c.x - b.x, c.y - b.y));
                (d.0 * e.1 - d.1 * e.0).atan2(d.0 * e.0 + d.1 * e.1).abs() > 0.5
            };
            let corners: Vec<usize> = (0..n).filter(|i| turn(*i)).collect();
            let runs: Vec<(usize, usize)> = if corners.is_empty() { vec![(0, n)] } else { corners.iter().zip(corners.iter().skip(1).chain([&(corners[0] + n)])).map(|(a, b)| (*a, *b)).collect() };
            for (a, b) in runs {
                if s.corners && !corners.is_empty() { at.push(put(lp[a].x, lp[a].y)); continue }
                let line: Vec<[f64; 3]> = (a..=b).map(|i| [lp[i % n].x, lp[i % n].y, 0.]).collect();
                let whole = super::curve::length(&line, false);
                let k = ((whole / s.every).round() as usize).max(1);
                if k > 20_000 { return Err("rivets() would set over 20,000 along one edge; make `every` larger".into()) }
                let q = super::curve::even(&line, k, false);
                at.extend(q[..q.len() - 1].iter().map(|p| put(p[0], p[1])));
            }
        }
    }
    if at.is_empty() {
        return Err("rivets() found no flat face on that side wide enough for `inset`".into());
    }
    copies(&[of], &at)
}

/// Whether a place is in an outline (holes the other way round), or on its rim.
pub fn inside(loops: &[Vec<Vec2>], x: f64, y: f64, near: f64) -> bool {
    let mut odd = false;
    for l in loops {
        for i in 0..l.len() {
            let (a, b) = (l[i], l[(i + 1) % l.len()]);
            let (dx, dy) = (b.x - a.x, b.y - a.y);
            let t = (((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy).max(1e-300)).clamp(0., 1.);
            if (x - a.x - t * dx).hypot(y - a.y - t * dy) <= near { return true }
            if (a.y > y) != (b.y > y) && x < a.x + (y - a.y) / dy * dx { odd = !odd }
        }
    }
    odd
}

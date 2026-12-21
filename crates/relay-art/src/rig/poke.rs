//! What comes through what as a dressed body moves: skin through a shirt, a shirt through the
//! jacket over it. At rest each garment lies on what is under it; in a pose each point that was
//! covered is asked whether it is still on the inner side of the cloth that covered it.

use super::{smooth_normals, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::{closest_on_tri, Bvh};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;

/// Further than this under a garment nothing is covered by it.
const DEEP: f32 = 0.06;
/// What is through by less than this does not show: a thread's thickness.
const THIN: f32 = 0.002;
/// Poses of a clip that are looked at.
const TIMES: usize = 16;

/// One garment that something came through in a clip.
#[derive(Debug, Clone, Serialize)]
pub struct Poke {
    /// The materials: the garment's, and that of what came through it.
    pub garment: String,
    pub through: String,
    /// The worst, millimetres, and the most of it seen at once, square centimetres.
    pub mm: f32,
    pub cm2: f32,
    pub time: f32,
    pub bone: String,
    /// Where on the body at rest.
    pub at: V3,
}

/// A point under a garment: which face's middle or point it is, and where the cloth over it is.
struct Covered {
    /// Three points of the mesh and their shares: a face's middle.
    v: [u32; 3],
    area: f32,
    mat: u32,
    /// The middle of the cloth over it, at rest.
    over: V3,
}

/// A garment's outer side.
struct Outer {
    tris: Vec<[u32; 3]>,
    /// Whether each has a side on the garment's edge.
    rim: Vec<bool>,
    mat: u32,
    covered: Vec<Covered>,
}

fn outers(f: &Figure) -> Vec<Outer> {
    let (Some(worn), Some(mats)) = (f.mesh.u32s("worn"), f.mesh.u32s("mat")) else { return Vec::new() };
    let most = worn.iter().map(|w| w / 2).max().unwrap_or(0);
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let normal = smooth_normals(&f.mesh);
    let at = &f.mesh.positions;
    (1..=most).filter_map(|k| {
        // The outer side has an even number, the lining and the rim an odd one.
        let of: Vec<usize> = (0..tris.len()).filter(|t| worn[*t] == k * 2).collect();
        let own: Vec<[u32; 3]> = of.iter().map(|t| tris[*t]).collect();
        let first = *of.first()?;
        let mut sides: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::new();
        own.iter().for_each(|t| (0..3).for_each(|i| *sides.entry([t[i].min(t[(i + 1) % 3]), t[i].max(t[(i + 1) % 3])]).or_default() += 1));
        let mut edge = vec![false; at.len()];
        sides.iter().filter(|(_, n)| **n == 1).for_each(|(e, _)| e.iter().for_each(|v| edge[*v as usize] = true));
        let rim = own.iter().map(|t| t.iter().any(|v| edge[*v as usize])).collect();
        let tree = Bvh::new(own.iter().map(|t| t.map(|v| at[v as usize])).collect());
        let covered = (0..tris.len()).into_par_iter().with_min_len(512).filter_map(|t| {
            // What is under it: the body and what was put on before, its outer side only.
            if worn[t] / 2 >= k || worn[t] % 2 == 1 { return None }
            let v = tris[t];
            let [a, b, c] = v.map(|v| at[v as usize]);
            let n = cross(sub(b, a), sub(c, a));
            let p = mul(add(add(a, b), c), 1. / 3.);
            let out = unit(v.iter().fold([0.; 3], |s, v| add(s, normal[*v as usize])));
            let h = tree.ray(sub(p, mul(out, 0.001)), out, DEEP)?;
            Some(Covered { v, area: len(n) / 2., mat: mats[t], over: add(p, mul(out, h.t)) })
        }).collect();
        Some(Outer { tris: own, rim, mat: mats[first], covered })
    }).filter(|o| !o.covered.is_empty()).collect()
}

/// How far each covered point is through its garment in a pose; 0 when it is not.
fn through(o: &Outer, rest: &[V3], at: &[V3]) -> Vec<f32> {
    let tree = Bvh::new(o.tris.iter().map(|t| t.map(|v| at[v as usize])).collect());
    let own = |t: usize, c: &Covered| len(sub(rest[o.tris[t][0] as usize], c.over)) < 0.05;
    o.covered.par_iter().with_min_len(256).map(|c| {
        let p = mul(c.v.iter().fold([0.; 3], |s, v| add(s, at[*v as usize])), 1. / 3.);
        let Some((mut d, mut q, t)) = tree.nearest(p, DEEP) else { return 0. };
        let mut t = t as usize;
        if !own(t, c) {
            // Another part of the garment is nearer, a sleeve in an armpit: what counts is the part that was over it.
            let near = (0..o.tris.len()).filter(|t| own(*t, c)).map(|t| { let q = closest_on_tri(p, &o.tris[t].map(|v| at[v as usize])); (len(sub(p, q)), q, t) }).min_by(|a, b| a.0.total_cmp(&b.0));
            let Some(n) = near.filter(|n| n.0 < DEEP) else { return 0. };
            (d, q, t) = n;
        }
        // Out from under the edge is not through it.
        if d < THIN || o.rim[t] { return 0. }
        let [a, b, e] = o.tris[t].map(|v| at[v as usize]);
        if dot(sub(p, q), cross(sub(b, a), sub(e, a))) > 0. { d } else { 0. }
    }).collect()
}

/// What came through each garment in a clip, worst first.
pub fn pokes(f: &Figure, c: &Clip) -> Vec<Poke> {
    let outers = outers(f);
    if outers.is_empty() || c.frames.is_empty() {
        return Vec::new();
    }
    let step = c.frames.len().div_ceil(TIMES).max(1);
    let poses: Vec<(usize, Vec<V3>)> = (0..c.frames.len()).step_by(step).map(|i| (i, f.posed(&c.frames[i], &[]))).collect();
    let rest = &f.mesh.positions;
    let mut out = Vec::new();
    for o in &outers {
        let deep: Vec<(usize, Vec<f32>)> = poses.par_iter().map(|(i, at)| (*i, through(o, rest, at))).collect();
        let mut mats: Vec<u32> = o.covered.iter().map(|c| c.mat).collect();
        mats.sort_unstable();
        mats.dedup();
        for m in mats {
            let of = |d: &[f32]| o.covered.iter().zip(d).enumerate().filter(|(_, (c, d))| c.mat == m && **d > 0.).fold((0f32, 0f32, 0usize), |(area, deep, at), (i, (c, d))| (area + c.area, deep.max(*d), if *d > deep { i } else { at }));
            let all: Vec<(usize, (f32, f32, usize))> = deep.iter().map(|(i, d)| (*i, of(d))).collect();
            let Some((i, (area, _, _))) = all.iter().max_by(|a, b| a.1.0.total_cmp(&b.1.0)).copied().filter(|a| a.1.0 > 0.) else { continue };
            let (_, (_, mm, at)) = all.iter().max_by(|a, b| a.1.1.total_cmp(&b.1.1)).copied().unwrap_or_default();
            let c0 = &o.covered[at];
            let v = c0.v[0] as usize;
            let name = |m: u32| f.mats.get(m as usize).cloned().unwrap_or_default();
            out.push(Poke { garment: name(o.mat), through: name(m), mm: (mm * 1e4).round() / 10., cm2: (area * 1e5).round() / 10., time: (i as f32 / c.fps * 100.).round() / 100., bone: f.joints[f.skin[v][0].0 as usize].name.clone(), at: rest[v].map(|x| (x * 100.).round() / 100.) });
        }
    }
    out.sort_by(|a, b| b.cm2.total_cmp(&a.cm2));
    out
}

//! Whether cloth holds together as a body moves in it. A sleeve that parts from its armhole, a skirt
//! from its waist: no point of either is through anything, and each piece looks whole; what gives it
//! away is that the cloth between them is drawn out to several times its size.

use super::{Clip, Figure};
use rayon::prelude::*;
use relay_mesh::math::{add, len, mul, sub, V3};
use serde::Serialize;

/// Poses of a clip that are looked at.
const TIMES: usize = 12;
/// Cloth gives, and under an arm that goes up it is drawn out to twice its size over a hand's width, which one does not see on
/// it; what is drawn out further than this has come apart.
const MOST: f32 = 3.;
/// A side is this much longer, metres: a hair's breadth made three of them is nothing.
const LONGER: f32 = 0.012;

/// Where a garment comes apart in a clip.
#[derive(Debug, Clone, Serialize)]
pub struct Tear {
    pub garment: String,
    /// The widest it parts, millimetres, and the most of it one sees at once, square centimetres.
    pub mm: f32,
    pub cm2: f32,
    pub time: f32,
    pub bone: String,
    /// Where it is then, for a camera.
    pub at: V3,
}

/// What comes apart in a clip, worst first.
pub fn tears(f: &Figure, c: &Clip) -> Vec<Tear> {
    let Some(worn) = f.mesh.u32s("worn").filter(|w| w.iter().any(|w| *w > 0)) else { return Vec::new() };
    if c.frames.is_empty() { return Vec::new() }
    let Some(look) = super::look::Worn::new(f) else { return Vec::new() };
    let (k, views) = (super::poke::size(f), super::look::sides());
    let rest = &f.mesh.positions;
    // The outer side of each garment.
    let cloth: Vec<(usize, [u32; 3])> = f.mesh.tris().enumerate().filter(|(t, _)| worn[*t] > 0 && worn[*t] % 2 == 0).collect();
    let most = cloth.iter().map(|(t, _)| worn[*t] / 2).max().unwrap_or(0) as usize;
    let step = c.frames.len().div_ceil(TIMES).max(1);
    type Worst = Vec<(f32, f32, u32)>;
    let seen: Vec<(usize, Worst)> = (0..c.frames.len()).step_by(step).collect::<Vec<_>>().into_par_iter().map(|i| {
        let at = f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], |m| m));
        let mut out: Worst = vec![(0., 0., 0); most + 1];
        let mut gone = vec![false; cloth.len()];
        for (n, (t, v)) in cloth.iter().enumerate() {
            let longer = (0..3).map(|k| { let (a, b) = (v[k] as usize, v[(k + 1) % 3] as usize); let (l, r) = (len(sub(at[a], at[b])), len(sub(rest[a], rest[b]))); if l > r * MOST { l - r } else { 0. } }).fold(0., f32::max);
            if longer < LONGER * k { continue }
            gone[n] = true;
            let o = &mut out[worn[*t] as usize / 2];
            if longer > o.1 { (o.1, o.2) = (longer, v[0]) }
        }
        if !gone.contains(&true) { return (i, out) }
        // How much of it one sees, from where one sees the most: what is drawn out between two thighs is not looked at.
        let mut bad = vec![0u32; worn.len()];
        cloth.iter().zip(&gone).filter(|x| *x.1).for_each(|((t, _), _)| bad[*t] = worn[*t] / 2);
        for s in &views {
            let mut here = vec![0f32; most + 1];
            look.from(&at, s).shown.iter().for_each(|(t, a)| here[bad[*t as usize] as usize] += a);
            (1..=most).for_each(|g| out[g].0 = out[g].0.max(here[g]));
        }
        (i, out)
    }).collect();
    let part = f.mesh.u32s("part");
    let mats = f.mesh.u32s("mat");
    let mut out: Vec<Tear> = (1..=most).filter_map(|g| {
        let (i, (area, _, _)) = seen.iter().map(|(i, w)| (*i, w[g])).max_by(|a, b| a.1.0.total_cmp(&b.1.0))?;
        if area <= 0. { return None }
        let (_, mm, v) = seen.iter().map(|(_, w)| w[g]).max_by(|a, b| a.1.total_cmp(&b.1))?;
        let t = cloth.iter().find(|(t, _)| worn[*t] as usize / 2 == g)?.0;
        let name = part.and_then(|p| f.parts.get(p[t] as usize)).filter(|n| !n.is_empty()).or(mats.and_then(|m| f.mats.get(m[t] as usize))).cloned().unwrap_or_default();
        Some(Tear { garment: name, mm: (mm * 1e4).round() / 10., cm2: (area * 1e5).round() / 10., time: (i as f32 / c.fps * 100.).round() / 100., bone: f.joints[f.skin[v as usize][0].0 as usize].name.clone(), at: f.there(&c.frames[i], v as usize).map(|x| (x * 100.).round() / 100.) })
    }).collect();
    out.sort_by(|a, b| b.cm2.total_cmp(&a.cm2));
    out
}

/// Where the edges of a garment's pieces that are sewn together lie apart: a way through the cloth that is no hem of it.
pub fn gaps(at: &[V3], tris: &[[u32; 3]], hems: &[V3], near: f32) -> Vec<V3> {
    let mut n: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::new();
    tris.iter().for_each(|t| (0..3).for_each(|k| { let (a, b) = (t[k], t[(k + 1) % 3]); *n.entry([a.min(b), a.max(b)]).or_default() += 1 }));
    let mut out: Vec<([u32; 2], V3)> = n.into_iter().filter(|e| e.1 == 1).map(|(e, _)| (e, mul(add(at[e[0] as usize], at[e[1] as usize]), 0.5))).filter(|(_, p)| hems.iter().all(|h| len(sub(*p, *h)) > near)).collect();
    out.sort_unstable_by_key(|e| e.0);
    out.into_iter().map(|e| e.1).collect()
}

//! Dirt that has a cause: what rain washes off a sill runs down the wall from its two ends, wheels and drops throw the
//! street against the foot of a house, soot lies under its eaves and over its windows. It goes with the mesh, as how much
//! dirt lies at each point, so every material shows it and a wall needs no picture of its own.

use super::kit::Kit;
use crate::tex::noise;
use relay_mesh::{Data, Domain, Mesh};
use std::collections::HashMap;
use std::sync::Arc;

/// The point layer it is in: green in the vertex colour is the most of it and of what is shut in.
pub const LAYER: &str = "mark:grime";

/// So long is the longest side of a triangle that shows where dirt begins and ends.
const FINE: f32 = 0.22;

fn step(a: f32, b: f32, x: f32) -> f32 { crate::sculpt::grid::smoothstep(a, b, x) }

/// How dirty a wall is at a place on it, 0 to 1. `foot`: it stands on the ground.
fn at(k: &Kit, foot: bool, x: f32, z: f32) -> f32 {
    let seed = k.seed as u32 ^ (k.seed >> 32) as u32;
    let n = |x: f32, z: f32, l: u32| (noise::smooth([x, z, 0.37], seed.wrapping_add(l), [0; 3]) * 0.7 + 0.5).clamp(0., 1.);
    let high = (k.size[2] - k.gable) as f32;
    let mut out = 0f32;
    if foot {
        // Splashed: thick at the ground, its upper edge ragged, single throws higher up.
        let top = 0.24 + 0.75 * n(x * 1.3, 0., 1).powi(2) + 0.30 * n(x * 6., z * 4., 2);
        out = out.max((1. - z / top).clamp(0., 1.).powf(0.6));
    }
    for [ox, w, h, sill] in &k.open {
        let (ox, w, h, sill) = (*ox as f32, *w as f32, *h as f32, *sill as f32);
        if sill < 0.05 { continue }
        // Runs, longest from under the ends of the sill; thin and broken between them.
        let down = sill - z;
        if down > -0.02 {
            for (i, side) in [-1f32, 1.].into_iter().enumerate() {
                let long = 0.6 + 1.2 * n(ox * 3.1 + i as f32 * 5., sill, 3);
                let mid = ox + side * (w / 2. + 0.05) + 0.05 * (n(z * 2.2, ox, 4) - 0.5);
                let wide = 0.045 + 0.10 * (down / long).clamp(0., 1.);
                out = out.max((1. - (x - mid).abs() / wide).clamp(0., 1.).sqrt() * (1. - down / long).clamp(0., 1.).powf(0.5));
            }
            if (x - ox).abs() < w / 2. + 0.05 {
                let long = 0.15 + 0.75 * n(x * 8., sill, 5).powi(2);
                out = out.max((1. - down / long).clamp(0., 1.) * 0.8);
            }
        }
        // What a lamp and a stove let out over the window.
        let up = z - sill - h;
        if up > 0. { out = out.max((1. - up / 0.55).clamp(0., 1.) * step(w * 0.62, w * 0.2, (x - ox).abs()) * 0.45 * n(x * 3., z * 3., 6)) }
    }
    // Soot where no rain comes, right under what is over the wall.
    if k.gable <= 0. { out = out.max(step(0.35 + 0.2 * n(x * 2., 1., 7), 0., high - z) * 0.5) }
    (out * k.grime as f32).clamp(0., 1.)
}

/// Whether a triangle looks to the street: a wall's outside is at its -Y.
fn out_of(p: &[[f32; 3]], t: [u32; 3]) -> bool {
    let [a, b, c] = t.map(|i| p[i as usize]);
    let (u, v): ([f32; 3], [f32; 3]) = (std::array::from_fn(|i| b[i] - a[i]), std::array::from_fn(|i| c[i] - a[i]));
    let n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
    n[1] < -0.5 * (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt()
}

/// A mesh of triangles whose sides are none longer than `most` where it looks to the street; both triangles at a side split it at one point.
fn finer(m: &Mesh, most: f32) -> Mesh {
    let mut p = m.positions.to_vec();
    let mut tris: Vec<([u32; 3], [[f32; 2]; 3], u32)> = {
        let uv = m.v2s("uv");
        (0..m.faces()).map(|f| { let r = m.face(f); let c: [usize; 3] = std::array::from_fn(|i| r.start + i); (c.map(|c| m.corner_verts[c]), c.map(|c| uv.map_or([0.; 2], |u| u[c])), f as u32) }).collect()
    };
    let key = |a: u32, b: u32| if a < b { (a, b) } else { (b, a) };
    for _ in 0..7 {
        let far = |p: &[[f32; 3]], a: u32, b: u32| { let (a, b) = (p[a as usize], p[b as usize]); (0..3).map(|k| (a[k] - b[k]).powi(2)).sum::<f32>() };
        // Only the longest side of each is split in a round, and a side that is split for one is for the other: so none becomes a splinter.
        let mut mids: HashMap<(u32, u32), u32> = HashMap::new();
        let outer: Vec<[u32; 3]> = tris.iter().map(|t| t.0).filter(|t| out_of(&p, *t)).collect();
        for t in &outer {
            let k = (0..3).max_by(|a, b| { let l = |k: usize| (far(&p, t[k], t[(k + 1) % 3]), key(t[k], t[(k + 1) % 3])); l(*a).partial_cmp(&l(*b)).expect("numbers") }).expect("three");
            if far(&p, t[k], t[(k + 1) % 3]) > most * most {
                mids.entry(key(t[k], t[(k + 1) % 3])).or_insert_with(|| { let (a, b) = (p[t[k] as usize], p[t[(k + 1) % 3] as usize]); p.push(std::array::from_fn(|i| (a[i] + b[i]) / 2.)); p.len() as u32 - 1 });
            }
        }
        if mids.is_empty() { break }
        let mut out = Vec::with_capacity(tris.len() * 2);
        for (t, uv, f) in tris {
            let mut left = vec![(t, uv)];
            while let Some((t, uv)) = left.pop() {
                let Some((k, mid)) = (0..3).find_map(|k| mids.get(&key(t[k], t[(k + 1) % 3])).map(|m| (k, *m))) else { out.push((t, uv, f)); continue };
                let (a, b, c) = (k, (k + 1) % 3, (k + 2) % 3);
                let q = std::array::from_fn(|i| (uv[a][i] + uv[b][i]) / 2.);
                left.push(([t[a], mid, t[c]], [uv[a], q, uv[c]]));
                left.push(([mid, t[b], t[c]], [q, uv[b], uv[c]]));
            }
        }
        tris = out;
    }
    let mut out = Mesh::from_triangles(p, &tris.iter().map(|t| t.0).collect::<Vec<_>>());
    out.set_layer("uv", Domain::Corner, Data::V2(Arc::new(tris.iter().flat_map(|t| t.1).collect())));
    for name in ["wear", "soft", "phase"] {
        if let Some(v) = m.f32s(name) { out.set_layer(name, Domain::Face, Data::F32(Arc::new(tris.iter().map(|t| v[t.2 as usize]).collect()))) }
    }
    out
}

/// A wall with its dirt on it.
pub fn lay(m: Mesh, k: &Kit, part: u8, level: u8) -> Mesh {
    if k.grime <= 0. || k.what != "wall" || level > 1 || m.faces() == 0 { return m }
    let m = if super::kit::mats(&k.what, &k.kind).get(part as usize) == Some(&"Plaster") { finer(&m, FINE * if level > 0 { 1.8 } else { 1. }) } else { m };
    let foot = k.foot;
    // The rooms behind it are clean.
    let mut seen = vec![false; m.vertices()];
    for f in 0..m.faces() { let r = m.face(f); if out_of(&m.positions, [m.corner_verts[r.start], m.corner_verts[r.start + 1], m.corner_verts[r.start + 2]]) { m.corner_verts[r].iter().for_each(|v| seen[*v as usize] = true) } }
    let much: Vec<f32> = m.positions.iter().zip(seen).map(|(p, s)| if s { at(k, foot, p[0], p[2]) } else { 0. }).collect();
    let mut m = m;
    m.set_layer(LAYER, Domain::Point, Data::F32(Arc::new(much)));
    m
}

#[cfg(test)]
mod tests {
    use super::*;

    fn wall(kind: &str) -> Kit {
        Kit { what: "wall".into(), kind: kind.into(), size: [6., 0.3, 3.2], seed: 5, age: 0.2, n: 0, open: vec![[2., 1., 1.2, 1.]], round: false, gable: 0., end: true, grime: 1., foot: true }
    }

    #[test]
    fn a_wall_is_dirty_where_there_is_a_cause() {
        let k = wall("plaster");
        let mean = |x: [f32; 2], z: [f32; 2]| { let n = 40; (0..n * n).map(|i| at(&k, true, x[0] + (x[1] - x[0]) * (i % n) as f32 / n as f32, z[0] + (z[1] - z[0]) * (i / n) as f32 / n as f32)).sum::<f32>() / (n * n) as f32 };
        let (foot, sill, bare) = (mean([3.5, 6.], [0., 0.12]), mean([1.42, 1.48], [0.7, 0.98]), mean([3.5, 6.], [1.2, 2.2]));
        assert!(foot > 0.4 && sill > 0.4 && bare < 0.02, "{foot} at the foot, {sill} under the end of the sill, {bare} where nothing is");
    }

    #[test]
    fn a_plain_wall_has_points_enough_to_show_it_and_stays_closed() {
        let m = crate::world::kit::kit(&wall("plaster"), 0, 0).unwrap();
        let g = m.f32s(LAYER).expect("its dirt");
        assert!(m.vertices() > 400, "{} points", m.vertices());
        assert!(g.iter().any(|x| *x > 0.6) && g.iter().filter(|x| **x < 0.02).count() * 4 > g.len());
        // No side of a triangle is alone but where the wall had one before.
        let edges = |m: &Mesh| { let mut n: HashMap<(u32, u32), i32> = HashMap::new(); for f in 0..m.faces() { let v = m.face_verts(f); for i in 0..v.len() { let (a, b) = (v[i], v[(i + 1) % v.len()]); *n.entry((a.min(b), a.max(b))).or_default() += 1 } } n.values().filter(|x| **x == 1).count() };
        let plain = crate::world::kit::kit(&Kit { grime: 0., ..wall("plaster") }, 0, 0).unwrap();
        assert!(edges(&m) <= edges(&plain) * 32, "{} open sides, {} before", edges(&m), edges(&plain));
        assert!(plain.f32s(LAYER).is_none());
    }
}

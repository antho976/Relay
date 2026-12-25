//! The edge of mail: a row of rings hung in the last one, for what is woven of rings is never cut along a line.

use super::wear::hems;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::HashMap;
use std::f32::consts::TAU;
use std::sync::Arc;

/// From the middle of a ring to that of its wire, half the wire, how far the next one is, and how much each leans over it: as the fine
/// tile of mail has them ([`crate::tex::grain`]).
const BIG: f32 = 0.00385;
const WIRE: f32 = 0.0008;
const PITCH: f32 = 0.0072;
const LEAN: f32 = 0.46;
/// More hems than a body has.
const MOST: usize = 4000;

/// Whether a garment ends in rings: as it is told, or as its name says. Under a whole suit of plates no hem is seen.
pub fn wanted(c: &crate::recipe::Garment, plates: usize) -> bool {
    let n = c.mat.to_lowercase();
    c.rings.unwrap_or(plates <= 8 && (n.contains("mail") || n.contains("chain")))
}

/// Rings along every hem of a sheet that lies `out` off a skin, its hems turned in to that. Each is lit round, and marked `edge`.
pub fn of(m: &Mesh, out: f32) -> Option<Mesh> {
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let p = |v: u32| m.positions[v as usize];
    // The turned side of a hem looks away from the sheet, and its third point is on the sheet's own edge.
    let third: HashMap<(u32, u32), usize> = tris.iter().enumerate().flat_map(|(f, t)| (0..3).map(move |k| ((t[k], t[(k + 1) % 3]), f))).collect();
    let edges = hems(&tris);
    let mut next: HashMap<u32, u32> = HashMap::new();
    let mut ways: HashMap<u32, (V3, V3)> = HashMap::new();
    for (a, b) in &edges {
        next.entry(*a).or_insert(*b);
        let t = tris[third[&(*a, *b)]];
        let down = unit(cross(sub(p(t[1]), p(t[0])), sub(p(t[2]), p(t[0]))));
        let c = t.iter().copied().find(|v| v != a && v != b)?;
        let away = unit(cross(down, unit(sub(p(*b), p(*a)))));
        let away = if dot(away, sub(p(c), p(*a))) < 0. { mul(away, -1.) } else { away };
        for v in [a, b] { let w = ways.entry(*v).or_insert(([0.; 3], [0.; 3])); w.0 = add(w.0, down); w.1 = add(w.1, away) }
    }
    let mut seen: std::collections::HashSet<u32> = std::collections::HashSet::new();
    let (mut pos, mut faces): (Vec<V3>, Vec<[u32; 3]>) = Default::default();
    for (first, _) in &edges {
        if seen.contains(first) { continue }
        let mut l = vec![*first];
        seen.insert(*first);
        while let Some(n) = next.get(&l[l.len() - 1]).filter(|n| seen.insert(**n)) { l.push(*n) }
        let closed = next.get(&l[l.len() - 1]) == Some(first) && l.len() > 2;
        if closed { l.push(*first) }
        let far: Vec<f32> = std::iter::once(0.).chain(l.windows(2).scan(0f32, |s, w| { *s += len(sub(p(w[1]), p(w[0]))); Some(*s) })).collect();
        let long = far[far.len() - 1];
        let n = (long / PITCH).round() as usize;
        if n < 3 { continue }
        if pos.len() / 27 + n > MOST { return None }
        for i in 0..n {
            let x = long * (i as f32 + 0.5) / n as f32;
            let k = far.partition_point(|f| *f <= x).clamp(1, l.len() - 1);
            let s = (x - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9);
            let (a, b) = (l[k - 1], l[k]);
            let (down, away) = (unit(lerp(unit(ways[&a].0), unit(ways[&b].0), s)), unit(lerp(unit(ways[&a].1), unit(ways[&b].1), s)));
            let side = unit(cross(down, away));
            // On the sheet's outer face, its upper half over the last row and its lower half free.
            let at = add(lerp(p(a), p(b), s), add(mul(away, out * 0.9 + WIRE * 0.6), mul(down, BIG * 0.35)));
            let u = add(mul(side, LEAN.cos()), mul(away, LEAN.sin()));
            let w = cross(u, down);
            let from = pos.len() as u32;
            const ROUND: u32 = 9;
            for q in 0..ROUND {
                let (s, c) = (q as f32 / ROUND as f32 * TAU).sin_cos();
                let o = add(mul(u, c), mul(down, s));
                for e in 0..3 { let (s, c) = (e as f32 / 3. * TAU).sin_cos(); pos.push(add(at, add(mul(o, BIG + WIRE * 1.2 * c), mul(w, WIRE * 1.2 * s)))) }
            }
            for q in 0..ROUND { for e in 0..3 {
                let v = |q: u32, e: u32| from + (q % ROUND) * 3 + e % 3;
                faces.extend([[v(q, e), v(q + 1, e), v(q + 1, e + 1)], [v(q, e), v(q + 1, e + 1), v(q, e + 1)]]);
            } }
        }
    }
    if faces.is_empty() { return None }
    let mut r = Mesh::from_triangles(pos, &faces);
    // Wound to look out of the wire.
    let n = r.face_normal(0);
    let wire = mul((0..6).fold([0.; 3], |s, i| add(s, r.positions[i])), 1. / 6.);
    let mid = mul(r.face_verts(0).iter().fold([0.; 3], |s, v| add(s, r.positions[*v as usize])), 1. / 3.);
    if dot(n, sub(mid, wire)) < 0. { r = Mesh::from_triangles(r.positions.to_vec(), &faces.iter().map(|t| [t[0], t[2], t[1]]).collect::<Vec<_>>()) }
    r.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![3.; r.faces()])));
    r.set_layer("mark:edge", Domain::Point, Data::F32(Arc::new(vec![1.; r.vertices()])));
    Some(r)
}

/// The same with its light told for each corner, as what it is joined to has it.
pub fn lit(mut m: Mesh) -> Mesh {
    let n = super::smooth_normals(&m);
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(m.corner_verts.iter().map(|v| n[*v as usize]).collect())));
    m
}

//! What is laid on another thing with nothing to hold it: a band with no nail in it, a plate with no rivet. A picture
//! shows that at once and nobody can say what is wrong with it.

use super::Thing;
use crate::check::Look;
use crate::model::Op;
use crate::recipe::{Part, Shape, Solid};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// Whether it is there to hold others, or comes with what holds it.
fn holds(s: &Shape) -> bool {
    if super::of(s).is_some_and(|t| matches!(t, Thing::Fitting(_) | Thing::Gauge(_))) { return true }
    let Shape::Solid(s) = s else { return false };
    match s.as_ref() {
        Solid::Moved { of, .. } => holds(of),
        Solid::Model(o) => match o.as_ref() { Op::Fasten(_) | Op::Studs(_) => true, Op::Copies { of, .. } => of.iter().any(holds), _ => false },
        _ => false,
    }
}

/// Metal goes by its name: what is glued, painted or grown needs no nail.
fn metal(name: &str) -> bool {
    let n = name.to_lowercase();
    ["iron", "steel", "brass", "bronze", "copper", "metal", "gilt"].iter().any(|w| n.contains(w))
}

pub fn loose(m: &Mesh, parts: &[Part]) -> Vec<Look> {
    let Some(of) = m.u32s("part") else { return Vec::new() };
    let mut faces: Vec<Vec<usize>> = vec![Vec::new(); parts.len()];
    for (f, p) in of.iter().enumerate().take(m.faces()) { if let Some(l) = faces.get_mut(*p as usize) { l.push(f) } }
    let corners = |f: usize| -> [V3; 3] { let v = m.face_verts(f); [0, 1, 2].map(|k| m.positions[v[k] as usize]) };
    struct One { lo: V3, hi: V3, long: f32, thick: f32 }
    let all: Vec<Option<One>> = faces.iter().map(|l| {
        if l.is_empty() || m.face_verts(l[0]).len() != 3 { return None }
        let (mut lo, mut hi, mut area, mut vol) = ([f32::MAX; 3], [f32::MIN; 3], 0f32, 0f32);
        for f in l {
            let [a, b, c] = corners(*f);
            for p in [a, b, c] { for k in 0..3 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) } }
            area += len(cross(sub(b, a), sub(c, a))) / 2.;
        }
        let mid = mul(add(lo, hi), 0.5);
        for f in l { let [a, b, c] = corners(*f).map(|p| sub(p, mid)); vol += dot(a, cross(b, c)) / 6. }
        Some(One { lo, hi, long: len(sub(hi, lo)), thick: 2. * vol.abs() / area.max(1e-9) })
    }).collect();
    let meets = |a: &One, b: &One, by: f32| (0..3).all(|k| a.lo[k] - by <= b.hi[k] && b.lo[k] - by <= a.hi[k]);
    let mut out = Vec::new();
    let (mut first, mut many) = (None, 0usize);
    for (i, p) in parts.iter().enumerate() {
        let Some(a) = &all[i] else { continue };
        // A sheet or a band of metal, large enough for one to look for its nails.
        if !metal(&p.mat) || super::of(&p.shape).is_some() || holds(&p.shape) || a.long < 0.05 || !(0.0004..0.012).contains(&a.thick) || a.thick > a.long * 0.12 { continue }
        let near: Vec<usize> = (0..parts.len()).filter(|j| *j != i && all[*j].as_ref().is_some_and(|b| meets(a, b, 0.002))).collect();
        // Anything small on it, or anything that is there to hold.
        if near.iter().any(|j| holds(&parts[*j].shape) || all[*j].as_ref().is_some_and(|b| b.long < (a.long * 0.3).min(0.06))) { continue }
        // How much of it lies flat on something larger than itself.
        let step = (faces[i].len() / 160).max(1);
        let some: Vec<usize> = faces[i].iter().copied().step_by(step).collect();
        let mut best = (0f32, 0usize);
        let mut whole = 0f32;
        let trees: Vec<(usize, Bvh)> = near.iter().filter(|j| all[**j].as_ref().is_some_and(|b| b.long > a.long * 0.6 && b.thick > a.thick)).map(|j| (*j, Bvh::new(faces[*j].iter().map(|f| corners(*f)).collect()))).collect();
        if trees.is_empty() { continue }
        let size = |f: usize| { let [a, b, c] = corners(f); len(cross(sub(b, a), sub(c, a))) / 2. };
        some.iter().for_each(|f| whole += size(*f));
        for (j, t) in &trees {
            let on: f32 = some.iter().filter(|f| {
                let [x, y, z] = corners(**f);
                let (c, n) = (mul(add(add(x, y), z), 1. / 3.), unit(cross(sub(y, x), sub(z, x))));
                t.nearest(c, 0.0025).is_some_and(|(_, _, k)| { let [x, y, z] = t.triangles()[k as usize]; dot(unit(cross(sub(y, x), sub(z, x))), n).abs() > 0.8 })
            }).map(|f| size(*f)).sum();
            if on > best.0 { best = (on, *j) }
        }
        // Its back is a little less than half of it.
        if best.0 < whole * 0.25 { continue }
        many += 1;
        if first.is_none() { first = Some((i, best.1)) }
    }
    if let Some((i, j)) = first {
        let more = if many > 1 { format!(" ({many} such)") } else { String::new() };
        out.push(Look { check: "unfastened", message: format!("a piece of {} lies on the {} with nothing that holds it{more}", parts[i].mat, parts[j].mat), fix: "a.add(forge.fasten(it, what_it_is_on, \"rivets\"), mat): nails, screws, bolts, stitches or a weld, art_spec(\"forge\")", face: faces[i].first().copied() });
    }
    out
}

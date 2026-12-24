//! What is laid on another thing with nothing to hold it: a band with no nail in it, a plate with no rivet. A picture
//! shows that at once and nobody can say what is wrong with it.

use super::Thing;
use crate::check::Look;
use crate::model::Op;
use crate::recipe::{Part, Shape, Solid};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;

/// Whether it is there to hold others, or comes with what holds it.
fn holds(s: &Shape) -> bool {
    if super::of(s).is_some_and(|t| matches!(t, Thing::Fitting(_) | Thing::Gauge(_))) { return true }
    let Shape::Solid(s) = s else { return false };
    match s.as_ref() {
        Solid::Moved { of, .. } => holds(of),
        Solid::Model(o) => match o.as_ref() { Op::Fasten(_) | Op::Studs(_) | Op::Tied(_) => true, Op::Copies { of, .. } => of.iter().any(holds), _ => false },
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
    let mut out = ends(m, parts, &faces);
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

/// A line something was drawn along: its points, half its thickness at each end, and whether it is a flat band.
struct Drawn { pts: Vec<V3>, half: [f32; 2], flat: bool }

fn drawn(s: &Shape, xf: &Xf, out: &mut Vec<Drawn>) {
    let put = |p: &[[f64; 3]]| -> Vec<V3> { p.iter().map(|p| xf.point(p.map(|x| x as f32))).collect() };
    let k = len(sub(xf.point([1., 0., 0.]), xf.point([0.; 3])));
    match s {
        Shape::Tube { pts, radii, closed: false, .. } if pts.len() > 1 && !radii.is_empty() => out.push(Drawn { pts: put(pts), half: [radii[0], radii[radii.len() - 1]].map(|r| r as f32 * k), flat: false }),
        Shape::Solid(s) => match s.as_ref() {
            Solid::Moved { of, xf: inner } => drawn(of, &xf.then_after(inner), out),
            Solid::Model(o) => match o.as_ref() {
                Op::Sweep(w) if !w.closed && w.path.len() > 1 && !w.sections.is_empty() => {
                    let size = |sec: &Vec<[f64; 2]>, sc: Option<&[f64; 2]>| -> [f32; 2] { std::array::from_fn(|a| { let (lo, hi) = sec.iter().fold((f64::MAX, f64::MIN), |(l, h), p| (l.min(p[a]), h.max(p[a]))); ((hi - lo) / 2. * sc.map_or(1., |s| s[a])) as f32 * k }) };
                    let (a, b) = (size(&w.sections[0], w.scale.first()), size(&w.sections[w.sections.len() - 1], w.scale.last()));
                    out.push(Drawn { pts: put(&w.path), half: [a[0].min(a[1]), b[0].min(b[1])], flat: a[0].max(a[1]) > 4. * a[0].min(a[1]) });
                }
                Op::Copies { of, at } if at.len() <= 64 => at.iter().for_each(|(i, x)| if let Some(s) = of.get(*i as usize) { drawn(s, &xf.then_after(x), out) }),
                _ => {}
            },
            _ => {}
        },
        _ => {}
    }
}

/// Ends that miss what they were drawn to: a bail that stops beside its hole, a strap laid against a lug. One that ends far from all is an
/// aerial, a hook or a tassel, and right.
fn ends(m: &Mesh, parts: &[Part], faces: &[Vec<usize>]) -> Vec<Look> {
    let mut all: Vec<(usize, Drawn)> = Vec::new();
    for (i, p) in parts.iter().enumerate() {
        let mut l = Vec::new();
        drawn(&p.shape, &p.xf, &mut l);
        all.extend(l.into_iter().map(|d| (i, d)));
    }
    // Hair, straw and leaves are not held one by one.
    if all.is_empty() || all.len() > 200 { return Vec::new() }
    let (mut first, mut many): (Option<(usize, String, V3)>, usize) = (None, 0);
    let tris = |l: &[usize]| -> Vec<[V3; 3]> { l.iter().flat_map(|f| { let v = m.face_verts(*f); (1..v.len().saturating_sub(1)).map(|k| [v[0], v[k], v[k + 1]].map(|i| m.positions[i as usize])).collect::<Vec<_>>() }).collect() };
    let trees: Vec<Option<Bvh>> = faces.iter().map(|l| (!l.is_empty()).then(|| Bvh::new(tris(l)))).collect();
    for (i, d) in &all {
        let long: f32 = d.pts.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        for (e, half) in [false, true].into_iter().zip(d.half) {
            if long < half * 16. || half < 2e-4 { continue }
            let l: Vec<V3> = if e { d.pts.iter().rev().copied().collect() } else { d.pts.clone() };
            // Its last stretch, as long as it is thick four times over: what that goes into or lies against.
            let near = (half * 8.).clamp(0.006, 0.03);
            let mut some = vec![l[0]];
            let mut gone = 0f32;
            for w in l.windows(2) { let n = len(sub(w[1], w[0])); if gone > half * 5. || n < 1e-7 { break } for k in 1..=4 { let t = n * k as f32 / 4.; if gone + t < half * 5. { some.push(add(w[0], mul(sub(w[1], w[0]), t / n))) } } gone += n }
            let mut best: Option<(f32, usize)> = None;
            let mut held = false;
            for (j, t) in trees.iter().enumerate().filter(|(j, _)| j != i) {
                let Some(t) = t else { continue };
                for p in &some {
                    let Some((x, _, _)) = t.nearest(*p, near + half) else { continue };
                    let inside = t.ray(*p, unit([0.31, 0.27, 0.91]), 10.).is_some_and(|h| { let [a, b, c] = t.triangles()[h.tri as usize]; dot(cross(sub(b, a), sub(c, a)), [0.31, 0.27, 0.91]) > 0. });
                    // A bar holds where it goes in or lies on; a band only where it goes in, or where there is something to hold it.
                    if inside && (!d.flat || x > half * 2.) || !d.flat && x < half * 1.25 || x < half * 2.5 && holds(&parts[j].shape) { held = true }
                    if best.is_none_or(|b| x < b.0) { best = Some((x, j)) }
                }
                if held { break }
            }
            let Some((x, j)) = best.filter(|_| !held) else { continue };
            many += 1;
            if first.is_none() {
                let gap = (x - half).max(0.) * 1000.;
                let said = if gap < 0.8 { format!("lies against the {} with nothing that holds it", parts[j].mat) } else { format!("stops {gap:.0} mm from the {}", parts[j].mat) };
                first = Some((*i, said, l[0]));
            }
        }
    }
    let Some((i, said, p)) = first else { return Vec::new() };
    let more = if many > 1 { format!(" ({many} such)") } else { String::new() };
    vec![Look { check: "loose_end", message: format!("an end of the {} at ({:.3}, {:.3}, {:.3}) {said}{more}", parts[i].mat, p[0], p[1], p[2]), fix: "forge.wire(pts, on=a) makes the eye and the hook at each end, forge.strap(pts, on=a) a staple and the sewn loop; or draw the line on into what holds it", face: faces[i].first().copied() }]
}

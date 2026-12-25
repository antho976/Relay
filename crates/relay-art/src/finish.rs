//! `done()`: what kit.py's `done()` and `export()` do in Python, natively and on every core.
//! Weld at 1e-6, sharp edges over `sharp` degrees, weighted normals (by face area, larger faces
//! counting more, sharp edges kept), per-vertex ambient occlusion from 14 rays, one linear
//! vertex colour (R wear, G dirt from AO, B the part's random value), and UCX_ collision.

use crate::build::Assembled;
use crate::hollows::occlusion;
use crate::hull::game_hull;
use crate::recipe::{Collide, Done, HullBox};
use rayon::prelude::*;
use relay_mesh::bvh::Wide;
use relay_mesh::math::{add, cross, dot, mul, unit, V3};
use relay_mesh::{Data, Domain, Edges, EdgeKind, Mesh};
use std::sync::Arc;
use std::time::Instant;

/// A finished asset: triangles with corner `normal`, `uv` and `color` layers and face `mat`,
/// `part` layers, its material slots, and its collision meshes (UCX_<name>_NN in that order).
#[derive(Debug, Clone)]
pub struct Finished {
    pub name: String,
    pub mesh: Mesh,
    pub mats: Vec<String>,
    pub collision: Vec<Mesh>,
    pub timings: Timings,
    /// Said when something could not be made, such as a hull of a flat asset.
    pub notes: Vec<String>,
    /// Its pictures, when the recipe paints it.
    pub maps: Option<Arc<crate::tex::Maps>>,
    /// The materials whose pictures are held elsewhere: by the asset this is a piece of, or by the
    /// file this was read from.
    pub worn: Vec<String>,
}

#[derive(Debug, Clone, Default, serde::Serialize)]
pub struct Timings {
    pub weld_ms: f64,
    pub normals_ms: f64,
    pub ao_ms: f64,
    pub collision_ms: f64,
    pub total_ms: f64,
}

/// Weighted Normal at weight 60: within a fan, faces sorted by area, each distinct area
/// counting 1.2 times less than the one before (Blender's weight / 50).
const STRENGTH: f32 = 60. / 50.;

/// Point layers a maker may have its own red, green or blue in: they go where wear, dirt and the part's number would.
pub const OWN: [&str; 3] = ["mark:own_r", "mark:own_g", "mark:own_b"];

pub fn finish(name: &str, asm: Assembled, done: &Done, boxes: &[HullBox]) -> Finished {
    let t0 = Instant::now();
    let mut notes = Vec::new();
    let mesh = asm.mesh.weld(1e-6);
    let weld_ms = ms(t0);
    let t = Instant::now();
    let edges = Edges::new(&mesh);
    let face_n: Vec<V3> = (0..mesh.faces()).into_par_iter().map(|f| mesh.face_normal_raw(f)).collect();
    let cos_sharp = (done.sharp.to_radians() as f32).cos();
    let next = |c: usize, f: usize| {
        let r = mesh.face(f);
        if c + 1 == r.end { r.start } else { c + 1 }
    };
    // Thinned from a sculpted body ([`crate::sculpt::net::thin`]): smooth all over.
    let soft: Vec<bool> = mesh.f32s("soft").map(|s| s.iter().map(|x| *x > 0.5).collect()).unwrap_or_default();
    let is_soft = |f: usize| soft.get(f).copied().unwrap_or(false);
    // Of two kinds, as a sheet's sides (1) and its rim (2), there is an edge between them still.
    let kind = mesh.f32s("soft");
    let alike = |f: usize, g: usize| is_soft(f) && is_soft(g) && kind.is_none_or(|k| k[f] == k[g]);
    // A crystal's sides, each flat however little it turns from the next.
    let hard: Vec<bool> = mesh.f32s("soft").map(|s| s.iter().map(|x| *x < -0.5).collect()).unwrap_or_default();
    let is_hard = |f: usize| hard.get(f).copied().unwrap_or(false);
    // Corners joined across smooth edges, so each fan of corners shares one normal.
    let mut parent: Vec<u32> = (0..mesh.corners() as u32).collect();
    fn root(p: &mut [u32], mut x: u32) -> u32 {
        while p[x as usize] != x {
            p[x as usize] = p[p[x as usize] as usize];
            x = p[x as usize];
        }
        x
    }
    let join = |p: &mut Vec<u32>, a: u32, b: u32| {
        let (ra, rb) = (root(p, a), root(p, b));
        if ra != rb {
            p[ra.max(rb) as usize] = ra.min(rb);
        }
    };
    // Faces in one plane are one face to a normal, however a cut left them split.
    let mut facet: Vec<u32> = (0..mesh.faces() as u32).collect();
    let mut bent: Vec<[usize; 4]> = Vec::new();
    for e in 0..edges.len() {
        let k = edges.kind(&mesh, e);
        if !matches!(k, EdgeKind::Manifold | EdgeKind::Flipped) {
            continue;
        }
        let cs = edges.corners_of(e);
        let (c0, c1) = (cs[0] as usize, cs[1] as usize);
        let (f0, f1) = (edges.corner_face[c0] as usize, edges.corner_face[c1] as usize);
        let (n0, n1) = (unit(face_n[f0]), unit(face_n[f1]));
        if dot(n0, n1) < cos_sharp && !alike(f0, f1) || dot(n0, n1) < 0.998 && (is_hard(f0) || is_hard(f1)) {
            continue;
        }
        if dot(n0, n1) > 0.999_999 && f0 != f1 {
            join(&mut facet, f0 as u32, f1 as u32);
        } else if k == EdgeKind::Manifold && !(is_soft(f0) && is_soft(f1)) {
            bent.push([c0, next(c0, f0), f0, f1]);
        }
        if k == EdgeKind::Manifold {
            join(&mut parent, c0 as u32, next(c1, f1) as u32);
            join(&mut parent, next(c0, f0) as u32, c1 as u32);
        } else {
            join(&mut parent, c0 as u32, c1 as u32);
            join(&mut parent, next(c0, f0) as u32, next(c1, f1) as u32);
        }
    }
    let fans: Vec<u32> = (0..mesh.corners() as u32).map(|c| root(&mut parent, c)).collect();
    let facet: Vec<u32> = (0..mesh.faces() as u32).map(|f| root(&mut facet, f)).collect();
    let mut wide = vec![0f32; mesh.faces()];
    face_n.iter().zip(&facet).for_each(|(n, &o)| wide[o as usize] += relay_mesh::math::len(*n));
    // Faces of each fan, then the weighted sum.
    let mut by_fan: Vec<(u32, u32)> = fans.iter().enumerate().map(|(c, &r)| (r, facet[edges.corner_face[c] as usize])).collect();
    by_fan.par_sort_unstable();
    by_fan.dedup();
    let mut fan_normal = vec![[0f32; 3]; mesh.corners()];
    let mut i = 0;
    let mut scratch: Vec<(f32, V3)> = Vec::new();
    while i < by_fan.len() {
        let r = by_fan[i].0;
        let mut j = i;
        scratch.clear();
        while j < by_fan.len() && by_fan[j].0 == r {
            let f = by_fan[j].1 as usize;
            scratch.push((wide[f], unit(face_n[f])));
            j += 1;
        }
        scratch.sort_by(|a, b| b.0.total_cmp(&a.0));
        let mut sum = [0f32; 3];
        let mut weight = 1f32;
        let mut prev = f32::NAN;
        for &(a, n) in &scratch {
            if !prev.is_nan() && (a - prev).abs() > prev * 1e-4 {
                weight /= STRENGTH;
            }
            prev = a;
            sum = add(sum, mul(n, a * weight));
        }
        fan_normal[r as usize] = unit(sum);
        i = j;
    }
    let lines = bent.iter().filter(|b| facet[b[2]] != facet[b[3]]).map(|b| crate::round::Line {
        fans: [fans[b[0]], fans[b[1]]], at: [b[0], b[1]].map(|c| mesh.positions[mesh.corner_verts[c] as usize]), facets: [facet[b[2]], facet[b[3]]],
    }).collect();
    crate::round::mend(&mut fan_normal, &by_fan, lines, |g| unit(face_n[g as usize]), |f| mesh.positions[mesh.corner_verts[f as usize] as usize]);
    let mut corner_normal: Vec<V3> = fans.iter().map(|&r| fan_normal[r as usize]).collect();
    // What came with its own (the skin it was thinned from, a leaf's round crown) keeps them where it is soft.
    if let Some(own) = mesh.layer("normal").filter(|l| l.domain == Domain::Point).and(mesh.v3s("normal")) {
        corner_normal.iter_mut().enumerate().for_each(|(c, n)| {
            let o = own[mesh.corner_verts[c] as usize];
            if is_soft(edges.corner_face[c] as usize) && dot(o, o) > 0.5 { *n = o }
        });
        // At an edge as thin as a line both sides end in one point, which looks one way: a face of the other side is lit from behind
        // there. It takes the way of the faces round that point that look as it does.
        let wrong: Vec<usize> = (0..corner_normal.len()).filter(|c| { let f = edges.corner_face[*c] as usize; is_soft(f) && dot(corner_normal[*c], face_n[f]) < 0. }).collect();
        if !wrong.is_empty() {
            let mut round: std::collections::HashMap<u32, Vec<u32>> = wrong.iter().map(|c| (mesh.corner_verts[*c], Vec::new())).collect();
            (0..mesh.corners()).for_each(|c| if let Some(r) = round.get_mut(&mesh.corner_verts[c]) { r.push(edges.corner_face[c]) });
            for c in wrong {
                let n = unit(face_n[edges.corner_face[c] as usize]);
                let sum = round[&mesh.corner_verts[c]].iter().map(|f| face_n[*f as usize]).filter(|k| dot(*k, n) > 0.6 * relay_mesh::math::len(*k)).fold([0f32; 3], add);
                if dot(sum, sum) > 0. { corner_normal[c] = unit(sum) }
            }
        }
    }
    // A sliver a cut left has no direction of its own, and shares one with nobody: any that its point has.
    if corner_normal.iter().any(|n| dot(*n, *n) < 0.5) {
        let mut any = vec![[0f32; 3]; mesh.vertices()];
        for (c, n) in corner_normal.iter().enumerate() {
            let a = &mut any[mesh.corner_verts[c] as usize];
            if dot(*a, *a) < 0.5 { *a = *n }
        }
        for c in 0..corner_normal.len() {
            if dot(corner_normal[c], corner_normal[c]) < 0.5 {
                let own = any[mesh.corner_verts[c] as usize];
                corner_normal[c] = if dot(own, own) < 0.5 { [0., 0., 1.] } else { own };
            }
        }
    }
    // Vertex normals for the occlusion rays: every face at the vertex, by area.
    let mut vn = vec![[0f32; 3]; mesh.vertices()];
    for (f, n) in face_n.iter().enumerate() {
        for &v in mesh.face_verts(f) {
            vn[v as usize] = add(vn[v as usize], *n);
        }
    }
    let vn: Vec<V3> = vn.into_iter().map(unit).collect();
    let mut mesh = mesh;
    mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(corner_normal)));
    let normals_ms = ms(t);
    let t = Instant::now();
    let tri = mesh.triangulate();
    let dirt: Vec<f32> = if done.ao > 0. { shut_in(&tri, &vn, done.ao as f32) } else { vec![0.; mesh.vertices()] };
    let ao_ms = ms(t);
    // The colour: R wear, G dirt, B the part's random value; linear, as kit.py's colors_type="LINEAR".
    let wear = tri.f32s("wear").map(<[f32]>::to_vec).unwrap_or_else(|| vec![0.; tri.faces()]);
    let rand = tri.f32s("rand").map(<[f32]>::to_vec).unwrap_or_else(|| vec![0.; tri.faces()]);
    let q = |x: f32| (x.clamp(0., 1.) * 255. + 0.5) as u8;
    // How much wind moves it is in A, which is full on what no wind moves.
    let wind = tri.f32s(crate::model::WIND);
    let grime = tri.f32s(crate::world::grime::LAYER).map(<[f32]>::to_vec);
    let own = OWN.map(|n| tri.f32s(n).map(<[f32]>::to_vec));
    let color: Vec<[u8; 4]> = (0..tri.corners()).map(|c| {
        let f = c / 3;
        let v = tri.corner_verts[c] as usize;
        let or = |k: usize, x: f32| q(own[k].as_ref().map_or(x, |o| o[v]));
        // The rock under an ivy and the wood under leaves stand still: only a land's own marks are 0 there and mean it.
        let still = |w: &[f32]| own[2].is_none() && (0..3).all(|k| w[tri.corner_verts[f * 3 + k] as usize] <= 0.);
        [or(0, wear[f]), or(1, (dirt[v] * 1.5).min(1.).max(grime.as_ref().map_or(0., |g| g[v]))), or(2, rand[f]), wind.map_or(255, |w| if still(w) { 255 } else { q(w[v]) })]
    }).collect();
    let mut tri = tri;
    tri.layers.retain(|l| l.name != "soft");
    tri.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(color)));
    let t = Instant::now();
    // Leaves and twigs, which sway, stop nobody: only what stands still does.
    let still = tri.f32s(crate::model::WIND).filter(|_| own[2].is_none() && !matches!(done.collide, Collide::No | Collide::Boxes)).map(|w| tri.select_faces(|f| (0..3).all(|k| w[tri.corner_verts[f * 3 + k] as usize] < 0.12)));
    let high = |m: &Mesh| m.bounds().map_or(0., |(a, b)| b[2] - a[2]);
    let bare = still.as_ref().is_some_and(|s| s.faces() < 8 || high(s) < high(&tri) * 0.08);
    let body = still.as_ref().unwrap_or(&tri);
    let collision = match done.collide {
        _ if bare => Vec::new(),
        // The model itself, in convex pieces: an engine that reads only UCX_ hulls (Unreal's
        // import, Godot's) would otherwise wrap it whole in one block.
        Collide::Mesh => crate::hull::pieces(body),
        Collide::Boxes => boxes.iter().map(box_mesh).collect(),
        Collide::No => Vec::new(),
        Collide::Box | Collide::Ball | Collide::Capsule => crate::model::order::round(body, match done.collide { Collide::Box => "box", Collide::Ball => "ball", _ => "capsule" }).into_iter().collect(),
        Collide::Convex(n) => crate::model::order::convex(body, n as usize),
        Collide::Hull => match game_hull(&body.positions) {
            Some((c, t)) => vec![Mesh::from_triangles(c, &t)],
            None => {
                notes.push(format!("{name} is flat, so it has no convex hull: use collide=\"boxes\" or \"mesh\""));
                Vec::new()
            }
        },
    };
    let collision_ms = ms(t);
    Finished { name: name.to_string(), mesh: tri, mats: asm.mats, collision, timings: Timings { weld_ms, normals_ms, ao_ms, collision_ms, total_ms: ms(t0) }, notes, maps: None, worn: Vec::new() }
}

fn ms(t: Instant) -> f64 {
    t.elapsed().as_secs_f64() * 1e3
}

/// kit.py's 14 directions round +Z: a spiral over the hemisphere, cosine-weighted.
fn rays() -> [V3; 14] {
    std::array::from_fn(|i| {
        let u = (i as f32 + 0.5) / 14.;
        let (c, s, a) = ((1. - u).sqrt(), u.sqrt(), 2.39996 * i as f32);
        [a.cos() * s, a.sin() * s, c]
    })
}

/// The shortest turn that takes +Z to `n`, applied to `d` (Rodrigues).
fn turn_from_z(n: V3, d: V3) -> V3 {
    let z = [0., 0., 1.];
    let c = n[2];
    if c < -0.999_999 {
        // Half a turn round X.
        return [d[0], -d[1], -d[2]];
    }
    let axis = cross(z, n);
    let k = 1. / (1. + c);
    // v' = v c + (axis x v) + axis (axis . v) / (1 + c)
    add(add(mul(d, c), cross(axis, d)), mul(axis, dot(axis, d) * k))
}

/// Past this many triangles near a vertex, its rays are walked one at a time (see `Wide::fan`).
const CROWD: usize = 128;

/// More corners of leaves than this are not asked one by one: a ray through a thicket meets hundreds, and what
/// it tells of one needle is chance.
const THICKET: usize = 60_000;

/// How shut in each vertex is. The leaves of a great crown ask how much leaf there is about them; all else sends rays.
fn shut_in(tri: &Mesh, vn: &[V3], reach: f32) -> Vec<f32> {
    let Some(wind) = tri.f32s(crate::model::WIND).filter(|w| w.iter().filter(|w| **w > 0.).count() > THICKET) else { return occlusion(tri, vn, reach) };
    let wood: Vec<V3> = vn.iter().zip(wind).map(|(n, w)| if *w > 0. { [0.; 3] } else { *n }).collect();
    let mut out = occlusion(tri, &wood, reach);
    let Some((low, high)) = tri.bounds() else { return out };
    // How much leaf a cubic metre holds, in cells half as wide as the reach, with one to spare on every side.
    let long = (0..3).map(|k| high[k] - low[k]).fold(0f32, f32::max);
    let cell = (reach * 0.5).max(long / 250.);
    let n: [usize; 3] = std::array::from_fn(|k| ((high[k] - low[k]) / cell) as usize + 4);
    let mut held = vec![0f32; n[0] * n[1] * n[2]];
    // Where a point lies among the middles of the cells, and how far on to the next.
    let find = |p: V3| -> ([usize; 3], V3) {
        let g: V3 = std::array::from_fn(|k| ((p[k] - low[k]) / cell + 1.).clamp(0., n[k] as f32 - 1.001));
        (g.map(|x| x as usize), g.map(f32::fract))
    };
    let part = |(c, f): ([usize; 3], V3), i: usize| {
        let on = [i & 1, i >> 1 & 1, i >> 2];
        (((c[2] + on[2]) * n[1] + c[1] + on[1]) * n[0] + c[0] + on[0], (0..3).map(|k| if on[k] == 1 { f[k] } else { 1. - f[k] }).product::<f32>())
    };
    for f in 0..tri.faces() {
        let [a, b, c] = [0, 1, 2].map(|k| tri.positions[tri.corner_verts[f * 3 + k] as usize]);
        let (at, area) = (find(mul(add(add(a, b), c), 1. / 3.)), tri.face_area(f) / cell.powi(3));
        for i in 0..8 { let (k, w) = part(at, i); held[k] += area * w }
    }
    let thick = |p: V3| { let at = find(p); (0..8).map(|i| { let (k, w) = part(at, i); held[k] * w }).sum::<f32>() };
    let dirs = rays();
    out.par_iter_mut().enumerate().filter(|(v, _)| wind[*v] > 0.).for_each(|(v, out)| {
        let (p, n) = (tri.positions[v], vn[v]);
        if relay_mesh::math::len(n) < 0.1 { return }
        // Leaves lie every way, so half of each is across the light: what a ray is stopped by, the near more than the far.
        *out = dirs.iter().step_by(2).map(|d| {
            let d = turn_from_z(n, *d);
            let deep = (thick(add(p, mul(d, reach * 0.25))) + thick(add(p, mul(d, reach * 0.7)))) * 0.25 * reach;
            if deep < 1e-3 { 0. } else { 1. - (1. - (-deep).exp()) / deep }
        }).sum::<f32>() / 7.;
    });
    out
}

/// The share of 14 short rays from each of some places, `vn` its way out, that something stops, weighted by nearness.
pub fn rays_from(bvh: &Wide, at: &[V3], vn: &[V3], reach: f32) -> Vec<f32> {
    let dirs = rays();
    at.par_iter()
        .enumerate()
        .map_init(Vec::new, |near, (v, &p)| {
            let n = vn[v];
            if relay_mesh::math::len(n) < 0.1 {
                return 0.;
            }
            let o = add(p, mul(n, 4e-4));
            let turned = dirs.map(|d| turn_from_z(n, d));
            // All 14 rays at once against what lies near the vertex and above its plane, or, where
            // that is a crowd, one walk of the tree a ray.
            let hits = bvh.fan(o, n, &turned, reach, CROWD, near).unwrap_or_else(|| {
                let mut one = [f32::MAX; relay_mesh::bvh::FAN];
                for (t, d) in one.iter_mut().zip(&turned) {
                    *t = bvh.ray(o, *d, reach).map_or(f32::MAX, |h| h.t);
                }
                one
            });
            let sum: f32 = hits[..dirs.len()].iter().filter(|&&t| t < reach).map(|t| 1. - t / reach).sum();
            sum / dirs.len() as f32
        })
        .collect()
}

/// A collision box: the cube of `size` moved by its transform.
fn box_mesh(b: &HullBox) -> Mesh {
    let h = b.size.map(|s| (s / 2.) as f32);
    let pos: Vec<V3> = (0..8).map(|i| std::array::from_fn(|k| if i >> k & 1 == 1 { h[k] } else { -h[k] })).collect();
    let mut m = Mesh::from_faces(pos, &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]);
    m.transform(&b.xf);
    m.triangulate()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn turn_from_z_lands_on_n() {
        for n in [[0., 0., 1.], [1., 0., 0.], [0., -1., 0.], [0., 0., -1.], unit([1., 2., -3.])] {
            let t = turn_from_z(n, [0., 0., 1.]);
            assert!((0..3).all(|k| (t[k] - n[k]).abs() < 1e-5), "{n:?} -> {t:?}");
        }
    }
}

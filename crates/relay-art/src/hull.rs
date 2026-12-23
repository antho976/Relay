//! Convex hulls for UCX_ collision: incremental, in f64, after culling the points inside the
//! polytope of the extremes in 26 directions (most of them, for game props).

use relay_mesh::math::V3;
use std::collections::HashSet;

type P = [f64; 3];

fn sub(a: P, b: P) -> P {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}
fn cross(a: P, b: P) -> P {
    [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}
fn dot(a: P, b: P) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

struct Face {
    v: [u32; 3],
    n: P,
    d: f64,
    alive: bool,
}

fn plane(p: &[P], v: [u32; 3]) -> (P, f64) {
    let n = cross(sub(p[v[1] as usize], p[v[0] as usize]), sub(p[v[2] as usize], p[v[0] as usize]));
    let l = dot(n, n).sqrt().max(1e-300);
    let n = n.map(|x| x / l);
    (n, dot(n, p[v[0] as usize]))
}

/// The hull of `points`: its corners (a subset of the points, in the order first met) and its
/// triangles facing out. `None` when the points are flat or fewer than four.
pub fn convex_hull(points: &[V3]) -> Option<(Vec<V3>, Vec<[u32; 3]>)> {
    let pts: Vec<P> = points.iter().map(|p| p.map(f64::from)).collect();
    if pts.len() < 4 {
        return None;
    }
    let (lo, hi) = pts.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
    let scale = (0..3).map(|k| hi[k] - lo[k]).fold(0., f64::max);
    if scale <= 0. {
        return None;
    }
    let eps = scale * 1e-9;
    // Extremes in 26 directions; a point inside their hull is inside the answer.
    let dirs: Vec<P> = (0..27).filter(|&i| i != 13).map(|i| [(i % 3) as f64 - 1., (i / 3 % 3) as f64 - 1., (i / 9) as f64 - 1.]).collect();
    let mut ext: Vec<u32> = dirs.iter().map(|d| (0..pts.len()).max_by(|&a, &b| dot(pts[a], *d).total_cmp(&dot(pts[b], *d))).unwrap() as u32).collect();
    ext.sort_unstable();
    ext.dedup();
    // A first tetrahedron: farthest pair, farthest from their line, farthest from that plane.
    let i0 = ext[0] as usize;
    let i1 = (0..pts.len()).max_by(|&a, &b| dot(sub(pts[a], pts[i0]), sub(pts[a], pts[i0])).total_cmp(&dot(sub(pts[b], pts[i0]), sub(pts[b], pts[i0])))).unwrap();
    let line = sub(pts[i1], pts[i0]);
    let i2 = (0..pts.len()).max_by(|&a, &b| {
        let c = |x: usize| { let c = cross(line, sub(pts[x], pts[i0])); dot(c, c) };
        c(a).total_cmp(&c(b))
    }).unwrap();
    let n = cross(line, sub(pts[i2], pts[i0]));
    if dot(n, n).sqrt() <= eps * scale {
        return None;
    }
    let i3 = (0..pts.len()).max_by(|&a, &b| dot(n, sub(pts[a], pts[i0])).abs().total_cmp(&dot(n, sub(pts[b], pts[i0])).abs())).unwrap();
    let h = dot(n, sub(pts[i3], pts[i0])) / dot(n, n).sqrt();
    if h.abs() <= eps * 10. {
        return None;
    }
    let mut faces: Vec<Face> = Vec::new();
    // Each face's plane by itself, one gone never seen: all of them are looked through for every point.
    let mut planes: Vec<[f64; 4]> = Vec::new();
    let mut gone = 0;
    let mut add = |faces: &mut Vec<Face>, v: [u32; 3]| {
        let (n, d) = plane(&pts, v);
        faces.push(Face { v, n, d, alive: true });
        planes.push([n[0], n[1], n[2], d]);
    };
    let (a, b, c, d) = (i0 as u32, i1 as u32, i2 as u32, i3 as u32);
    if h > 0. {
        // d is above abc: abc must face away from d.
        for v in [[a, c, b], [a, b, d], [b, c, d], [c, a, d]] {
            add(&mut faces, v);
        }
    } else {
        for v in [[a, b, c], [a, d, b], [b, d, c], [c, d, a]] {
            add(&mut faces, v);
        }
    }
    // Cull with the extremes' polytope: build it first, then test the rest against it.
    let mut order: Vec<u32> = ext.iter().copied().filter(|&i| ![a, b, c, d].contains(&i)).collect();
    let mut grow = |faces: &mut Vec<Face>, i: u32| {
        let p = pts[i as usize];
        let mut visible: Vec<usize> = Vec::new();
        for (at, eight) in planes.chunks(8).enumerate() {
            let mut any = false;
            for f in eight { any |= f[0] * p[0] + f[1] * p[1] + f[2] * p[2] - f[3] > eps }
            if any { visible.extend((0..eight.len()).map(|k| at * 8 + k).filter(|&f| faces[f].alive && dot(faces[f].n, p) - faces[f].d > eps)) }
        }
        if visible.is_empty() {
            return;
        }
        let mut edges: HashSet<(u32, u32)> = HashSet::with_capacity(visible.len() * 3);
        for &f in &visible {
            let v = faces[f].v;
            for k in 0..3 {
                edges.insert((v[k], v[(k + 1) % 3]));
            }
            faces[f].alive = false;
            planes[f][3] = f64::INFINITY;
        }
        gone += visible.len();
        let mut horizon: Vec<(u32, u32)> = edges.iter().copied().filter(|&(x, y)| !edges.contains(&(y, x))).collect();
        horizon.sort_unstable();
        for (x, y) in horizon {
            let (n, d) = plane(&pts, [x, y, i]);
            faces.push(Face { v: [x, y, i], n, d, alive: true });
            planes.push([n[0], n[1], n[2], d]);
        }
        if faces.len() > 64 && gone * 4 > faces.len() {
            faces.retain(|f| f.alive);
            planes.retain(|p| p[3] < f64::INFINITY);
            gone = 0;
        }
    };
    for &i in &order {
        grow(&mut faces, i);
    }
    let culled: Vec<(P, f64)> = faces.iter().filter(|f| f.alive).map(|f| (f.n, f.d)).collect();
    order = (0..pts.len() as u32).filter(|&i| {
        let p = pts[i as usize];
        culled.iter().any(|(n, d)| dot(*n, p) - d > eps)
    }).collect();
    for &i in &order {
        grow(&mut faces, i);
    }
    // Keep the corners the faces use, in the order of the input.
    let mut used = vec![u32::MAX; pts.len()];
    let alive: Vec<[u32; 3]> = faces.iter().filter(|f| f.alive).map(|f| f.v).collect();
    for f in &alive {
        for &v in f {
            used[v as usize] = 0;
        }
    }
    let mut corners = Vec::new();
    for (i, u) in used.iter_mut().enumerate() {
        if *u == 0 {
            *u = corners.len() as u32;
            corners.push(points[i]);
        }
    }
    Some((corners, alive.iter().map(|f| f.map(|v| used[v as usize])).collect()))
}

/// Past this many points the hull above, which looks at every face for every point, takes seconds.
const MANY: usize = 4000;

/// The hull of any points: quickhull's for a crowd, and where points in one plane but for their
/// last digit leave the simple one torn.
pub(crate) fn sound_hull(points: &[V3]) -> Option<(Vec<V3>, Vec<[u32; 3]>)> {
    let closed = |(c, t): &(Vec<V3>, Vec<[u32; 3]>)| {
        let edges: HashSet<(u32, u32)> = t.iter().flat_map(|t| [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])]).collect();
        edges.len() == t.len() * 3 && edges.iter().all(|(a, b)| edges.contains(&(*b, *a))) && c.len() + t.len() == t.len() * 3 / 2 + 2
    };
    if points.len() <= MANY {
        let h = convex_hull(points)?;
        if closed(&h) {
            return Some(h);
        }
    }
    use manifold_rust::{linalg::Vec3, manifold::Manifold};
    let h = Manifold::hull(&points.iter().map(|p| Vec3::new(p[0] as f64, p[1] as f64, p[2] as f64)).collect::<Vec<_>>());
    let gl = h.get_mesh_gl64(-1);
    let out = (gl.vert_properties.as_chunks::<3>().0.iter().map(|p| p.map(|x| x as f32)).collect(), gl.tri_verts.as_chunks::<3>().0.iter().map(|t| t.map(|v| v as u32)).collect());
    (!h.is_empty() && h.volume() > 0.).then_some(out)
}

/// Most corners PhysX takes in one hull.
const MOST: usize = 255;

/// kit.py's collision hull: the hull of every point, its corners thinned so that none is within
/// 4.5% of the largest extent of another, then hulled again; thinned further, past what kit.py
/// does, only when something round and dense (a pillow) still has more corners than an engine takes.
/// A thin asset whose thinned corners lie flat keeps the full hull (Blender would make a flat one,
/// which the engine cannot use).
pub fn game_hull(points: &[V3]) -> Option<(Vec<V3>, Vec<[u32; 3]>)> {
    let full = sound_hull(points)?;
    let mut share = 0.045;
    loop {
        let h = thinned(&full, share);
        if h.0.len() <= MOST || share > 0.3 {
            return Some(h);
        }
        share *= 1.25;
    }
}

fn thinned(full: &(Vec<V3>, Vec<[u32; 3]>), share: f32) -> (Vec<V3>, Vec<[u32; 3]>) {
    let (lo, hi) = full.0.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
    let d = (0..3).map(|k| hi[k] - lo[k]).fold(0., f32::max) * share;
    let mut keep: Vec<V3> = Vec::new();
    for c in &full.0 {
        if keep.iter().all(|k| (0..3).map(|i| (c[i] - k[i]).powi(2)).sum::<f32>().sqrt() > d) {
            keep.push(*c);
        }
    }
    if let Some(h) = sound_hull(&keep) {
        return h;
    }
    // Flat once thinned: thin again measuring each axis against its own extent, so the thin
    // axis keeps both faces.
    let ext: [f32; 3] = std::array::from_fn(|k| (hi[k] - lo[k]).max(1e-9));
    let mut keep: Vec<V3> = Vec::new();
    for c in &full.0 {
        if keep.iter().all(|k| (0..3).map(|i| ((c[i] - k[i]) / ext[i]).powi(2)).sum::<f32>().sqrt() > share) {
            keep.push(*c);
        }
    }
    sound_hull(&keep).unwrap_or_else(|| full.clone())
}

// ------------------------------------------------------------------ a mesh as convex pieces

/// The most boxes the concave parts of one model become, all together.
const MOST_BOXES: usize = 48;
/// Grid lines closer than this are one.
const SNAP: f32 = 0.002;

type Tri = [V3; 3];

fn bounds(pts: impl Iterator<Item = V3>) -> (V3, V3) {
    pts.fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), q| (std::array::from_fn(|k| l[k].min(q[k])), std::array::from_fn(|k| h[k].max(q[k]))))
}

fn volume(t: &[Tri]) -> f64 {
    t.iter().map(|[a, b, c]| dot(a.map(f64::from), cross(b.map(f64::from), c.map(f64::from)))).sum::<f64>() / 6.
}

/// A model as convex pieces an engine collides with: each nearly convex part its own hull, and
/// the rest boxes, together, on a grid whose lines go through their corners, so a room made of
/// boxes and walls with doors in them comes out exact. Parts too small to stop a body are left
/// out. For `collide="mesh"`: an engine that reads only UCX_ hulls would otherwise wrap it whole.
pub fn pieces(m: &relay_mesh::Mesh) -> Vec<relay_mesh::Mesh> {
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let part = m.u32s("part").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; tris.len()]);
    let parts = part.iter().copied().max().map_or(0, |x| x as usize + 1);
    let (lo, hi) = bounds(m.positions.iter().copied());
    let size = (0..3).map(|k| hi[k] - lo[k]).fold(0f32, f32::max);
    let mut out = Vec::new();
    let mut hollow: Vec<Vec<Tri>> = Vec::new();
    for p in 0..parts {
        let own: Vec<Tri> = tris.iter().zip(&part).filter(|(_, q)| **q as usize == p).map(|(t, _)| t.map(|v| m.positions[v as usize])).collect();
        if own.is_empty() {
            continue;
        }
        let (a, z) = bounds(own.iter().flatten().copied());
        // A seal, a knob, a screw: nothing a body would bump into.
        let ext: Vec<f32> = (0..3).map(|k| z[k] - a[k]).collect();
        if ext.iter().filter(|e| **e < 0.01).count() >= 2 || ext.iter().fold(0f32, |x, y| x.max(*y)) < size * 0.03 {
            continue;
        }
        let pts: Vec<V3> = own.iter().flatten().copied().collect();
        let solid = volume(&own);
        match game_hull(&pts) {
            // Nearly convex, or not closed enough to tell what is inside: its hull.
            Some((c, t)) if solid <= 0. || solid >= 0.97 * volume(&t.iter().map(|t| t.map(|v| c[v as usize])).collect::<Vec<_>>()) => out.push(relay_mesh::Mesh::from_triangles(c, &t)),
            Some(_) => hollow.push(own),
            // Flat: a slab, so it still stops what falls on it.
            None => out.push(block(a.map(|x| x - SNAP), z.map(|x| x + SNAP))),
        }
    }
    if !hollow.is_empty() {
        out.extend(grid_boxes(&hollow).into_iter().map(|(a, z)| block(a, z)));
    }
    out
}

/// A box from corner to corner.
fn block(a: V3, z: V3) -> relay_mesh::Mesh {
    let pos: Vec<V3> = (0..8).map(|i| std::array::from_fn(|k| if i >> k & 1 == 1 { z[k] } else { a[k] })).collect();
    relay_mesh::Mesh::from_faces(pos, &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]).triangulate()
}

/// Boxes that fill what the closed parts hold: cells inside any of them, on lines through their
/// corners where there are few enough. Else on the planes their flat faces lie in, those of most
/// area first, as many as the boxes allow: a wall's face is then a box's face, where an even grid
/// would put it up to half a cell in front of the wall or behind it.
fn grid_boxes(parts: &[Vec<Tri>]) -> Vec<(V3, V3)> {
    let (lo, hi) = bounds(parts.iter().flatten().flatten().copied());
    let trees: Vec<((V3, V3), relay_mesh::bvh::Wide)> = parts.iter().map(|p| (bounds(p.iter().flatten().copied()), relay_mesh::bvh::Bvh::new(p.clone()).wide())).collect();
    let far = (0..3).map(|k| hi[k] - lo[k]).sum::<f32>() * 2. + 1.;
    // Inside a part: an odd number of crossings on the way out, a little off the axes so as not
    // to run along an edge. Only parts whose box holds the place are asked.
    let inside = |q: V3| trees.iter().filter(|((a, z), _)| (0..3).all(|k| a[k] <= q[k] && q[k] <= z[k])).any(|(_, w)| {
        let mut hits = 0;
        w.passes(q, [1., 0.0131, 0.0071], far, |_| { hits += 1; true });
        hits % 2 == 1
    });
    let corners: [Vec<f32>; 3] = std::array::from_fn(|k| {
        let mut c: Vec<f32> = parts.iter().flatten().flatten().map(|p| p[k]).collect();
        c.sort_by(f32::total_cmp);
        c.dedup_by(|a, b| *a - *b < SNAP);
        c
    });
    // Each axis's planes that faces lie flat in, with the area that lies in each, most first.
    let planes: [Vec<f32>; 3] = std::array::from_fn(|k| {
        let mut at: Vec<(f32, f32)> = parts.iter().flatten().filter(|t| (t[1][k] - t[0][k]).abs() < SNAP && (t[2][k] - t[0][k]).abs() < SNAP).map(|t| {
            let [a, b, c] = t.map(|q| q.map(f64::from));
            let n = cross(sub(b, a), sub(c, a));
            (t[0][k], (dot(n, n).sqrt() / 2.) as f32)
        }).collect();
        at.sort_by(|a, b| a.0.total_cmp(&b.0));
        let mut one: Vec<(f32, f32)> = Vec::new();
        for (x, a) in at {
            match one.last_mut() {
                Some(l) if x - l.0 < SNAP => l.1 += a,
                _ => one.push((x, a)),
            }
        }
        one.sort_by(|a, b| b.1.total_cmp(&a.1));
        one.into_iter().map(|p| p.0).collect()
    });
    for most in [65, 33, 17, 9, 5] {
        let lines: [Vec<f32>; 3] = std::array::from_fn(|k| {
            if corners[k].len() <= most {
                return corners[k].clone();
            }
            let mut l: Vec<f32> = planes[k].iter().copied().take(most - 2).chain([lo[k], hi[k]]).collect();
            l.sort_by(f32::total_cmp);
            l.dedup_by(|a, b| *a - *b < SNAP);
            l
        });
        let boxes = fill(&lines, &inside);
        if boxes.len() <= MOST_BOXES || most == 5 {
            return boxes;
        }
    }
    unreachable!("the last try returns")
}

/// The cells between `lines` whose middles are inside, joined into boxes: as far along x, then
/// y, then z, as every cell is full.
fn fill(lines: &[Vec<f32>; 3], inside: &(dyn Fn(V3) -> bool + Sync)) -> Vec<(V3, V3)> {
    let n: [usize; 3] = std::array::from_fn(|k| lines[k].len().saturating_sub(1));
    if n.contains(&0) {
        return Vec::new();
    }
    let mid = |k: usize, i: usize| (lines[k][i] + lines[k][i + 1]) / 2.;
    let at = |i: usize, j: usize, l: usize| (l * n[1] + j) * n[0] + i;
    use rayon::prelude::*;
    let mut full: Vec<bool> = (0..n[0] * n[1] * n[2]).into_par_iter().map(|x| inside([mid(0, x % n[0]), mid(1, x / n[0] % n[1]), mid(2, x / (n[0] * n[1]))])).collect();
    let mut out = Vec::new();
    for l in 0..n[2] {
        for j in 0..n[1] {
            for i in 0..n[0] {
                if !full[at(i, j, l)] {
                    continue;
                }
                let mut x = i + 1;
                while x < n[0] && full[at(x, j, l)] { x += 1 }
                let mut y = j + 1;
                while y < n[1] && (i..x).all(|a| full[at(a, y, l)]) { y += 1 }
                let mut z = l + 1;
                while z < n[2] && (j..y).all(|b| (i..x).all(|a| full[at(a, b, z)])) { z += 1 }
                for c in l..z { for b in j..y { for a in i..x { full[at(a, b, c)] = false } } }
                out.push(([lines[0][i], lines[1][j], lines[2][l]], [lines[0][x], lines[1][y], lines[2][z]]));
            }
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hull_of_a_cube_with_inside_points() {
        let mut pts = Vec::new();
        for i in 0..8 {
            pts.push([(i & 1) as f32, (i >> 1 & 1) as f32, (i >> 2 & 1) as f32]);
        }
        for i in 0..500 {
            let f = |k: u32| ((i * 7919 + k * 104729) % 997) as f32 / 997.;
            pts.push([f(1), f(2), f(3)]);
        }
        let (c, t) = convex_hull(&pts).unwrap();
        assert_eq!(c.len(), 8);
        assert_eq!(t.len(), 12);
        let m = relay_mesh::Mesh::from_triangles(c, &t);
        let r = m.report();
        assert!(r.closed && (r.volume - 1.).abs() < 1e-5, "{r:?}");
    }

    #[test]
    fn hull_of_a_sphere_and_thinning() {
        let mut pts = Vec::new();
        for i in 0..2000 {
            let y = 1. - 2. * (i as f32 + 0.5) / 2000.;
            let r = (1. - y * y).sqrt();
            let a = 2.39996 * i as f32;
            pts.push([r * a.cos(), y, r * a.sin()]);
        }
        let (c, t) = convex_hull(&pts).unwrap();
        assert_eq!(c.len(), 2000);
        let m = relay_mesh::Mesh::from_triangles(c, &t);
        assert!(m.report().closed);
        let (c, t) = game_hull(&pts).unwrap();
        assert!(c.len() < 1000, "{}", c.len());
        let r = relay_mesh::Mesh::from_triangles(c, &t).report();
        assert!(r.closed && r.volume > 3.5, "{r:?}");
    }

    #[test]
    fn flat_points_have_no_hull() {
        let pts: Vec<V3> = (0..10).map(|i| [i as f32, (i * i) as f32, 0.]).collect();
        assert!(convex_hull(&pts).is_none());
    }
}

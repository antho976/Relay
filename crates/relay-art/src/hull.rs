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
    let add = |faces: &mut Vec<Face>, v: [u32; 3]| {
        let (n, d) = plane(&pts, v);
        faces.push(Face { v, n, d, alive: true });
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
    let grow = |faces: &mut Vec<Face>, i: u32| {
        let p = pts[i as usize];
        let visible: Vec<usize> = (0..faces.len()).filter(|&f| faces[f].alive && dot(faces[f].n, p) - faces[f].d > eps).collect();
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
        }
        let mut horizon: Vec<(u32, u32)> = edges.iter().copied().filter(|&(x, y)| !edges.contains(&(y, x))).collect();
        horizon.sort_unstable();
        for (x, y) in horizon {
            let (n, d) = plane(&pts, [x, y, i]);
            faces.push(Face { v: [x, y, i], n, d, alive: true });
        }
        if faces.len() > 4096 && faces.iter().filter(|f| !f.alive).count() * 2 > faces.len() {
            faces.retain(|f| f.alive);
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
fn sound_hull(points: &[V3]) -> Option<(Vec<V3>, Vec<[u32; 3]>)> {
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

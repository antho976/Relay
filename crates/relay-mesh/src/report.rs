use crate::math::{add, mul, V3};
use crate::{EdgeKind, Edges, Mesh};
use rayon::prelude::*;

/// What an agent reads about a mesh before it asks for a picture (bob's `report()`, for games).
#[derive(Debug, Clone, PartialEq, serde::Serialize)]
pub struct Report {
    pub vertices: usize,
    pub faces: usize,
    pub triangles: usize,
    pub edges: usize,
    /// Edges with one face: holes, or the rim of an open sheet.
    pub open_edges: usize,
    /// Edges with three faces or more.
    pub non_manifold_edges: usize,
    /// Edges whose two faces run them the same way: a face turned over.
    pub flipped_edges: usize,
    /// Faces with no area (repeated or lined-up corners).
    pub degenerate_faces: usize,
    /// Pieces that share no vertex.
    pub shells: usize,
    /// Closed shells whose volume is negative: inside out.
    pub inside_out_shells: usize,
    /// Every edge has two faces running it opposite ways.
    pub closed: bool,
    /// Handles, when closed: 0 for a box, 1 for a torus.
    pub genus: Option<i64>,
    /// Cubic units when closed; the signed sum otherwise.
    pub volume: f64,
    pub area: f64,
    pub bbox_min: V3,
    pub bbox_max: V3,
    /// Where the first open, flipped or non-manifold edge is (its middle), in edge-key order.
    pub first_leak: Option<V3>,
}

impl Mesh {
    /// The checks, counting edges by bucketing each under its lower vertex (two passes over the
    /// corners and a sort of a few entries a vertex) rather than sorting every key.
    pub fn report(&self) -> Report {
        let c = edge_counts(self);
        self.report_from(c)
    }

    /// The same checks from edges already built.
    pub fn report_with(&self, edges: &Edges) -> Report {
        let mut c = Counts { edges: edges.len(), ..Counts::default() };
        for e in 0..edges.len() {
            let k = edges.kind(self, e);
            match k {
                EdgeKind::Open => c.open += 1,
                EdgeKind::NonManifold => c.non_manifold += 1,
                EdgeKind::Flipped => c.flipped += 1,
                _ => {}
            }
            if c.first_leak.is_none() && matches!(k, EdgeKind::Open | EdgeKind::NonManifold | EdgeKind::Flipped) {
                c.first_leak = Some(edges.verts[e]);
            }
        }
        self.report_from(c)
    }

    fn report_from(&self, c: Counts) -> Report {
        let (open, nm, flipped) = (c.open, c.non_manifold, c.flipped);
        let first_leak = c.first_leak.map(|[a, b]| mul(add(self.positions[a as usize], self.positions[b as usize]), 0.5));
        // Shells: vertices joined through faces.
        let n = self.vertices();
        let mut parent: Vec<u32> = (0..n as u32).collect();
        fn root(p: &mut [u32], mut x: u32) -> u32 {
            while p[x as usize] != x {
                p[x as usize] = p[p[x as usize] as usize];
                x = p[x as usize];
            }
            x
        }
        let mut used = vec![false; n];
        for f in 0..self.faces() {
            let vs = self.face_verts(f);
            let Some(&first) = vs.first() else { continue };
            used[first as usize] = true;
            for &v in &vs[1..] {
                used[v as usize] = true;
                let (ra, rb) = (root(&mut parent, first), root(&mut parent, v));
                if ra != rb {
                    let (lo, hi) = if ra < rb { (ra, rb) } else { (rb, ra) };
                    parent[hi as usize] = lo;
                }
            }
        }
        let mut shell_of = vec![u32::MAX; n];
        let mut shells = 0usize;
        for v in 0..n {
            if used[v] {
                let r = root(&mut parent, v as u32) as usize;
                if shell_of[r] == u32::MAX {
                    shell_of[r] = shells as u32;
                    shells += 1;
                }
                shell_of[v] = shell_of[r];
            }
        }
        // Volume, area and degenerate faces, in parallel over faces.
        let per: Vec<(f64, f64, bool)> = (0..self.faces())
            .into_par_iter()
            .map(|f| {
                let raw = self.face_normal_raw(f);
                let vs = self.face_verts(f);
                let a = (raw[0] as f64).hypot(raw[1] as f64).hypot(raw[2] as f64);
                let p = vs.first().map_or([0.; 3], |&v| self.positions[v as usize]);
                let vol = (p[0] as f64 * raw[0] as f64 + p[1] as f64 * raw[1] as f64 + p[2] as f64 * raw[2] as f64) / 3.;
                (vol, a, a < 1e-12)
            })
            .collect();
        let mut shell_vol = vec![0f64; shells];
        let (mut volume, mut area, mut degenerate) = (0f64, 0f64, 0usize);
        for (f, &(v, a, d)) in per.iter().enumerate() {
            volume += v;
            area += a;
            degenerate += usize::from(d);
            if let Some(&first) = self.face_verts(f).first() {
                shell_vol[shell_of[first as usize] as usize] += v;
            }
        }
        let closed = open == 0 && nm == 0 && flipped == 0 && self.faces() > 0;
        let used_count = used.iter().filter(|u| **u).count() as i64;
        let genus = closed.then(|| {
            let chi = used_count - c.edges as i64 + self.faces() as i64;
            (2 * shells as i64 - chi) / 2
        });
        let inside_out_shells = if closed { shell_vol.iter().filter(|v| **v < 0.).count() } else { 0 };
        let (lo, hi) = self.bounds().unwrap_or(([0.; 3], [0.; 3]));
        Report {
            vertices: self.vertices(),
            faces: self.faces(),
            triangles: self.triangles(),
            edges: c.edges,
            open_edges: open,
            non_manifold_edges: nm,
            flipped_edges: flipped,
            degenerate_faces: degenerate,
            shells,
            inside_out_shells,
            closed,
            genus,
            volume,
            area,
            bbox_min: lo,
            bbox_max: hi,
            first_leak,
        }
    }
}

#[derive(Default)]
struct Counts {
    edges: usize,
    open: usize,
    non_manifold: usize,
    flipped: usize,
    first_leak: Option<[u32; 2]>,
}

/// Edge counts with no global sort: each edge goes in the bucket of its lower vertex, with its
/// higher vertex and its direction packed in one `u64`; buckets are a few entries long.
fn edge_counts(mesh: &Mesh) -> Counts {
    let n = mesh.vertices();
    let cv = &mesh.corner_verts;
    let mut start = vec![0u32; n + 1];
    let each = |f: &mut dyn FnMut(u32, u32)| {
        for face in 0..mesh.faces() {
            let r = mesh.face(face);
            let mut a = cv[r.end - 1];
            for &b in &cv[r] {
                f(a, b);
                a = b;
            }
        }
    };
    each(&mut |a, b| {
        if a != b {
            start[a.min(b) as usize + 1] += 1;
        }
    });
    for v in 0..n {
        start[v + 1] += start[v];
    }
    let mut fill = start.clone();
    let mut slots = vec![0u64; start[n] as usize];
    each(&mut |a, b| {
        if a != b {
            let lo = a.min(b) as usize;
            slots[fill[lo] as usize] = ((a.max(b) as u64) << 1) | u64::from(a < b);
            fill[lo] += 1;
        }
    });
    drop(fill);
    const CHUNK: usize = 1 << 14;
    // Each chunk of vertices owns the run of slots its buckets fill.
    let mut rest: &mut [u64] = &mut slots;
    let mut jobs = Vec::new();
    for v0 in (0..n).step_by(CHUNK) {
        let v1 = (v0 + CHUNK).min(n);
        let (mine, after) = std::mem::take(&mut rest).split_at_mut((start[v1] - start[v0]) as usize);
        jobs.push((v0, v1, mine));
        rest = after;
    }
    let results: Vec<Counts> = jobs
        .into_par_iter()
        .map(|(v0, v1, mine)| {
            let mut c = Counts::default();
            for v in v0..v1 {
                let base = start[v0] as usize;
                let b = &mut mine[start[v] as usize - base..start[v + 1] as usize - base];
                b.sort_unstable();
                let mut i = 0;
                while i < b.len() {
                    let hi = b[i] >> 1;
                    let mut j = i;
                    let mut forward = 0;
                    while j < b.len() && b[j] >> 1 == hi {
                        forward += (b[j] & 1) as usize;
                        j += 1;
                    }
                    let count = j - i;
                    c.edges += 1;
                    let bad = match count {
                        1 => {
                            c.open += 1;
                            true
                        }
                        2 if forward == 1 => false,
                        2 => {
                            c.flipped += 1;
                            true
                        }
                        _ => {
                            c.non_manifold += 1;
                            true
                        }
                    };
                    if bad && c.first_leak.is_none() {
                        c.first_leak = Some([v as u32, hi as u32]);
                    }
                    i = j;
                }
            }
            c
        })
        .collect();
    results.into_iter().fold(Counts::default(), |a, b| Counts {
        edges: a.edges + b.edges,
        open: a.open + b.open,
        non_manifold: a.non_manifold + b.non_manifold,
        flipped: a.flipped + b.flipped,
        first_leak: a.first_leak.or(b.first_leak),
    })
}

#[cfg(test)]
pub(crate) mod tests {
    use crate::Mesh;

    pub fn cube(lo: [f32; 3], hi: [f32; 3]) -> Mesh {
        let p = |i: usize| [if i & 1 == 0 { lo[0] } else { hi[0] }, if i & 2 == 0 { lo[1] } else { hi[1] }, if i & 4 == 0 { lo[2] } else { hi[2] }];
        let pos = (0..8).map(p).collect();
        Mesh::from_faces(pos, &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]])
    }

    pub fn torus(r1: f32, r2: f32, n: u32, m: u32) -> Mesh {
        let mut pos = Vec::new();
        for i in 0..n {
            let a = i as f32 / n as f32 * std::f32::consts::TAU;
            for j in 0..m {
                let b = j as f32 / m as f32 * std::f32::consts::TAU;
                let r = r1 + r2 * b.cos();
                pos.push([r * a.cos(), r * a.sin(), r2 * b.sin()]);
            }
        }
        let mut faces = Vec::new();
        for i in 0..n {
            for j in 0..m {
                let v = |i: u32, j: u32| (i % n) * m + (j % m);
                faces.push(vec![v(i, j), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1)]);
            }
        }
        let refs: Vec<&[u32]> = faces.iter().map(|f| f.as_slice()).collect();
        Mesh::from_faces(pos, &refs)
    }

    pub fn grid(n: u32) -> Mesh {
        let mut pos = Vec::with_capacity(((n + 1) * (n + 1)) as usize);
        for j in 0..=n {
            for i in 0..=n {
                pos.push([i as f32, j as f32, 0.]);
            }
        }
        let mut tris = Vec::with_capacity((2 * n * n) as usize);
        for j in 0..n {
            for i in 0..n {
                let a = j * (n + 1) + i;
                tris.push([a, a + 1, a + n + 2]);
                tris.push([a, a + n + 2, a + n + 1]);
            }
        }
        Mesh::from_triangles(pos, &tris)
    }

    #[test]
    fn closed_box() {
        let r = cube([0.; 3], [1., 2., 3.]).report();
        assert!(r.closed);
        assert_eq!((r.open_edges, r.shells, r.genus, r.triangles, r.edges), (0, 1, Some(0), 12, 12));
        assert!((r.volume - 6.).abs() < 1e-6, "{}", r.volume);
        assert!((r.area - 22.).abs() < 1e-6);
        assert_eq!(r.inside_out_shells, 0);
        assert_eq!(r.bbox_max, [1., 2., 3.]);
    }

    #[test]
    fn inside_out_box() {
        let mut m = cube([0.; 3], [1.; 3]);
        m.flip();
        let r = m.report();
        assert!(r.closed && r.inside_out_shells == 1 && r.volume < 0.);
    }

    #[test]
    fn open_sheet() {
        let r = grid(4).report();
        assert!(!r.closed);
        assert_eq!(r.open_edges, 16);
        assert_eq!(r.genus, None);
        assert_eq!(r.first_leak, Some([0.5, 0., 0.]));
    }

    #[test]
    fn torus_has_genus_one() {
        let r = torus(2., 0.5, 24, 12).report();
        assert!(r.closed);
        assert_eq!(r.genus, Some(1));
        assert_eq!(r.shells, 1);
        // 2 pi^2 R r^2, about 5% less for twelve facets round the tube.
        let exact = 2. * std::f64::consts::PI.powi(2) * 2. * 0.25;
        assert!((r.volume - exact).abs() / exact < 0.07, "{} {}", r.volume, exact);
    }

    #[test]
    fn two_shells() {
        let mut m = cube([0.; 3], [1.; 3]);
        m.append(&cube([2., 0., 0.], [3., 1., 1.]));
        let r = m.report();
        assert_eq!((r.shells, r.genus), (2, Some(0)));
        assert!((r.volume - 2.).abs() < 1e-6);
    }

    #[test]
    fn flipped_face_is_found() {
        let mut m = cube([0.; 3], [1.; 3]);
        let cv = std::sync::Arc::make_mut(&mut m.corner_verts);
        cv[0..4].reverse();
        let r = m.report();
        assert_eq!(r.flipped_edges, 4);
        assert!(!r.closed);
    }
}

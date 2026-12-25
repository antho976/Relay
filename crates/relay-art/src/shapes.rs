//! Each shape call made into a mesh, in the part's own space, as kit.py builds it: bevels by
//! construction (a rounded box, a sheet's rounded rims), UVs as the kit lays them, and the faces
//! a bevel made marked as worn.
//!
//! Layers a part mesh carries: `uv` (corner, metres), `wear` (face, 0 to 1). [`part_mesh`] adds
//! `part` (face, the part's index in its asset), `rand` (face, kit.py's per-part random value)
//! and `mat` (face, material slot), lays box UVs, and moves it into the asset.

use crate::recipe::{Part, Shape, Uv};
use relay_mesh::math::{dot, sub, V3};
use relay_mesh::{tri, Data, Domain, Mesh};
use std::sync::Arc;

/// Builds faces and their corner UVs and wear, then makes the mesh.
#[derive(Default)]
struct Builder {
    pos: Vec<V3>,
    offsets: Vec<u32>,
    corners: Vec<u32>,
    uv: Vec<[f32; 2]>,
    wear: Vec<f32>,
}

impl Builder {
    fn new() -> Builder {
        Builder { offsets: vec![0], ..Builder::default() }
    }

    fn v(&mut self, p: [f64; 3]) -> u32 {
        self.pos.push([p[0] as f32, p[1] as f32, p[2] as f32]);
        self.pos.len() as u32 - 1
    }

    fn face(&mut self, vs: &[u32], uvs: Option<&[[f32; 2]]>, worn: bool) {
        self.corners.extend_from_slice(vs);
        match uvs {
            Some(u) => self.uv.extend_from_slice(u),
            None => self.uv.extend(std::iter::repeat_n([0.; 2], vs.len())),
        }
        self.offsets.push(self.corners.len() as u32);
        self.wear.push(if worn { 1. } else { 0. });
    }

    fn mesh(self) -> Mesh {
        let mut m = Mesh { positions: Arc::new(self.pos), face_offsets: Arc::new(self.offsets), corner_verts: Arc::new(self.corners), layers: Vec::new() };
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(self.uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(self.wear)));
        m
    }
}

/// The signed volume a surface encloses seen from `o`: positive when its faces point away from it.
fn volume_from(m: &Mesh, o: V3) -> f64 {
    (0..m.faces()).map(|f| {
        let n = m.face_normal_raw(f);
        let p = sub(m.positions[m.face_verts(f)[0] as usize], o);
        dot(p, n) as f64
    }).sum()
}

/// Turns the faces over if they point inward: Blender's recalc_face_normals, for shapes built
/// with one consistent winding.
fn outward(mut m: Mesh, o: V3) -> Mesh {
    if volume_from(&m, o) < 0. {
        m.flip();
    }
    m
}

fn centroid(m: &Mesh) -> V3 {
    let (lo, hi) = m.bounds().unwrap_or(([0.; 3], [0.; 3]));
    std::array::from_fn(|k| (lo[k] + hi[k]) / 2.)
}

/// `files`: what the recipe reads, for a shape that is a file's.
pub fn shape_mesh(shape: &Shape, files: &crate::solid::Files) -> Result<Mesh, String> {
    crate::jobs::go_on();
    Ok(match shape {
        Shape::Solid(s) => return crate::solid::work(s, files),
        Shape::Box { size, bev, seg } => rounded_box(*size, *bev, *seg),
        Shape::Sheet { outer, holes, t, bev, seg } => sheet(outer, holes, *t, *bev, *seg),
        Shape::Lathe { prof, seg, rim, inside } => lathe(prof, *seg, rim, *inside),
        Shape::Tube { pts, radii, seg, cap, closed } => tube(pts, radii, *seg, *cap, *closed),
        Shape::Loft { loops, cap, wear } => loft(loops, *cap, wear),
        Shape::Mesh { positions, tris, uvs } => {
            let mut b = Builder::new();
            b.pos = positions.clone();
            for t in tris {
                let uv = uvs.as_ref().map(|u| t.map(|i| u[i as usize]));
                b.face(t, uv.as_ref().map(|u| u.as_slice()), false);
            }
            b.mesh()
        }
    })
}

/// A box centred on its origin with every edge rounded by `r` in `seg` steps (made even, so the
/// cube's own edge lands on a vertex). Each face is a grid; vertices on the rounding lie at
/// `inner corner + r * direction`, so the rounding is exact and the faces meet where they should.
/// With an even `seg` the triangle count is Blender's bevel's: 12 (seg + 1)^2.
fn rounded_box(size: [f64; 3], r: f64, seg: u32) -> Mesh {
    let h = size.map(|s| s / 2.);
    let mut b = Builder::new();
    if r <= 0. {
        let p = |i: usize| -> [f64; 3] { std::array::from_fn(|k| if i >> k & 1 == 1 { h[k] } else { -h[k] }) };
        let vs: Vec<u32> = (0..8).map(|i| b.v(p(i))).collect();
        for f in [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]] {
            b.face(&f.map(|i| vs[i]), None, false);
        }
        return b.mesh();
    }
    let n = seg + seg % 2;
    let half = n / 2;
    // Along one axis of a face: (side, tan of the angle onto the rounding).
    let mut steps: Vec<(f64, f64)> = (0..=half).rev().map(|j| (-1., (j as f64 * std::f64::consts::FRAC_PI_2 / n as f64).tan())).collect();
    steps.extend((0..=half).map(|j| (1., (j as f64 * std::f64::consts::FRAC_PI_2 / n as f64).tan())));
    let c = h.map(|x| (x - r).max(0.));
    let flat = half as usize; // the cell between the two zero steps is the flat face
    for a in 0..3 {
        for s in [1., -1.] {
            let (u, v) = if s > 0. { ((a + 1) % 3, (a + 2) % 3) } else { ((a + 2) % 3, (a + 1) % 3) };
            let m = steps.len();
            let mut ids = vec![0u32; m * m];
            for (j, &(sv, tv)) in steps.iter().enumerate() {
                for (i, &(su, tu)) in steps.iter().enumerate() {
                    let mut d = [0.; 3];
                    d[a] = s;
                    d[u] = su * tu;
                    d[v] = sv * tv;
                    let l = (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt();
                    let mut p = [0.; 3];
                    p[a] = s * c[a] + r * d[a] / l;
                    p[u] = su * c[u] + r * d[u] / l;
                    p[v] = sv * c[v] + r * d[v] / l;
                    ids[j * m + i] = b.v(p);
                }
            }
            for j in 0..m - 1 {
                for i in 0..m - 1 {
                    let q = [ids[j * m + i], ids[j * m + i + 1], ids[(j + 1) * m + i + 1], ids[(j + 1) * m + i]];
                    b.face(&q, None, !(i == flat && j == flat));
                }
            }
        }
    }
    b.mesh()
}

/// The loop moved `d` to its left (into the material, for an outer loop counter-clockwise and a
/// hole clockwise), corners mitred.
fn offset_left(lp: &[[f64; 2]], d: f64) -> Vec<[f64; 2]> {
    if d == 0. {
        return lp.to_vec();
    }
    let n = lp.len();
    let left = |a: [f64; 2], b: [f64; 2]| {
        let (dx, dy) = (b[0] - a[0], b[1] - a[1]);
        let l = dx.hypot(dy).max(1e-12);
        [-dy / l, dx / l]
    };
    (0..n).map(|i| {
        let (p, a, b) = (lp[(i + n - 1) % n], lp[i], lp[(i + 1) % n]);
        let (n0, n1) = (left(p, a), left(a, b));
        let s = [n0[0] + n1[0], n0[1] + n1[1]];
        let k = 1. + n0[0] * n1[0] + n0[1] * n1[1];
        // A corner that nearly doubles back is mitred no further than 4 widths.
        let k = k.max(0.125);
        [a[0] + s[0] * d / k, a[1] + s[1] * d / k]
    }).collect()
}

/// Drops repeated points, including a last point that repeats the first.
fn clean(lp: &[[f64; 2]]) -> Vec<[f64; 2]> {
    let mut out: Vec<[f64; 2]> = Vec::with_capacity(lp.len());
    for &p in lp {
        if out.last().is_none_or(|q| (q[0] - p[0]).hypot(q[1] - p[1]) > 1e-9) {
            out.push(p);
        }
    }
    while out.len() > 1 && (out[0][0] - out[out.len() - 1][0]).hypot(out[0][1] - out[out.len() - 1][1]) <= 1e-9 {
        out.pop();
    }
    out
}

/// kit.py's sheet: an outline with holes, `t` thick, its top and bottom rims rounded by `bev`
/// in `seg` steps (rings from offsets of the outline; corners of the outline stay sharp).
fn sheet(outer: &[[f64; 2]], holes: &[Vec<[f64; 2]>], t: f64, bev: f64, seg: u32) -> Mesh {
    let mut loops = vec![clean(outer)];
    if tri::signed_area2(&loops[0]) < 0. {
        loops[0].reverse();
    }
    for h in holes {
        let mut h = clean(h);
        if h.len() < 3 {
            continue;
        }
        if tri::signed_area2(&h) > 0. {
            h.reverse();
        }
        loops.push(h);
    }
    let bev = bev.min(t * 0.49).max(0.);
    // The cross-section of the rim: (inset, z) from the bottom face's edge round to the top's.
    let mut prof: Vec<(f64, f64)> = Vec::new();
    if bev > 0. {
        for j in 0..=seg {
            let a = j as f64 / seg as f64 * std::f64::consts::FRAC_PI_2;
            prof.push((bev * (1. - a.sin()), bev * (1. - a.cos())));
        }
        for j in 0..=seg {
            let a = j as f64 / seg as f64 * std::f64::consts::FRAC_PI_2;
            prof.push((bev * (1. - a.cos()), t - bev + bev * a.sin()));
        }
    } else {
        prof = vec![(0., 0.), (0., t)];
    }
    let mut b = Builder::new();
    // rings[k][loop] = vertex ids
    let rings: Vec<Vec<Vec<u32>>> = prof.iter().map(|&(d, z)| loops.iter().map(|lp| offset_left(lp, d).into_iter().map(|p| b.v([p[0], p[1], z])).collect()).collect()).collect();
    for k in 0..prof.len() - 1 {
        let worn = bev > 0. && k != seg as usize;
        for (l, lp) in loops.iter().enumerate() {
            let n = lp.len();
            for i in 0..n {
                let j = (i + 1) % n;
                let (a, c) = (&rings[k][l], &rings[k + 1][l]);
                b.face(&[a[i], a[j], c[j], c[i]], None, worn);
            }
        }
    }
    // Caps, triangulated with their holes.
    let inset = offset_cap(&loops, prof[0].0);
    let mut starts = Vec::new();
    let mut flat2: Vec<[f64; 2]> = Vec::new();
    for lp in &inset {
        starts.push(flat2.len());
        flat2.extend_from_slice(lp);
    }
    let tris = tri::polygon(&flat2, &starts[1..]);
    let index_of = |ring: &Vec<Vec<u32>>, i: u32| -> u32 {
        let i = i as usize;
        let l = starts.iter().rposition(|&s| s <= i).unwrap_or(0);
        ring[l][i - starts[l]]
    };
    for (cap, up) in [(0usize, false), (prof.len() - 1, true)] {
        for t in &tris {
            let [p, q, r] = t.map(|i| flat2[i as usize]);
            let ccw = (q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1]) > 0.;
            let mut f = t.map(|i| index_of(&rings[cap], i));
            if ccw != up {
                f.swap(1, 2);
            }
            b.face(&f, None, false);
        }
    }
    b.mesh()
}

fn offset_cap(loops: &[Vec<[f64; 2]>], d: f64) -> Vec<Vec<[f64; 2]>> {
    loops.iter().map(|lp| offset_left(lp, d)).collect()
}

/// kit.py's lathe: (r, z) points turned round Z in `seg` steps; a point on the axis is one vertex.
fn lathe(prof: &[[f64; 2]], seg: u32, rim: &[u32], inside: bool) -> Mesh {
    let mut b = Builder::new();
    let tau = std::f64::consts::TAU;
    let rings: Vec<Vec<u32>> = prof.iter().map(|&[r, z]| {
        if r < 1e-6 {
            vec![b.v([0., 0., z])]
        } else {
            (0..seg).map(|i| {
                let a = tau * i as f64 / seg as f64;
                b.v([r * a.cos(), r * a.sin(), z])
            }).collect()
        }
    }).collect();
    let rmax = prof.iter().map(|p| p[0]).fold(0., f64::max);
    let mut run = 0.;
    let seg = seg as usize;
    for j in 0..rings.len() - 1 {
        let (ra, rb) = (&rings[j], &rings[j + 1]);
        let step = (prof[j + 1][0] - prof[j][0]).hypot(prof[j + 1][1] - prof[j][1]);
        let worn = rim.contains(&(j as u32));
        for i in 0..seg {
            let i2 = (i + 1) % seg;
            let vs: Vec<u32> = if ra.len() == 1 && rb.len() > 1 {
                vec![ra[0], rb[i2], rb[i]]
            } else if rb.len() == 1 && ra.len() > 1 {
                vec![ra[i], ra[i2], rb[0]]
            } else if ra.len() == 1 && rb.len() == 1 {
                continue;
            } else {
                vec![ra[i], ra[i2], rb[i2], rb[i]]
            };
            // UVs: u round the axis (i or i + 1), v along the profile.
            let uvs: Vec<[f32; 2]> = vs.iter().map(|v| {
                let in_b = rb.contains(v);
                let ui = if *v == ra[i % ra.len()] || *v == rb[i % rb.len()] { i } else { i + 1 };
                [(ui as f64 / seg as f64 * tau * rmax) as f32, (run + if in_b { step } else { 0. }) as f32]
            }).collect();
            b.face(&vs, Some(&uvs), worn);
        }
        run += step;
    }
    let zs = prof.iter().map(|p| p[1]);
    let (zlo, zhi) = zs.fold((f64::MAX, f64::MIN), |(a, c), z| (a.min(z), c.max(z)));
    let m = b.mesh();
    // Seen from a point on the axis below the shape, outward is away from it.
    let mut m = outward(m, [0., 0., (zlo - (zhi - zlo) - rmax) as f32]);
    if inside {
        m.flip();
    }
    m
}

/// mathutils' Vector.orthogonal().
fn orthogonal(v: [f64; 3]) -> [f64; 3] {
    let a = v.map(f64::abs);
    if a[0] >= a[1] && a[0] >= a[2] {
        [-v[1] - v[2], v[0], v[0]]
    } else if a[1] >= a[2] {
        [v[1], -v[0] - v[2], v[1]]
    } else {
        [v[2], v[2], -v[0] - v[1]]
    }
}

fn d3sub(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}

fn d3unit(a: [f64; 3]) -> [f64; 3] {
    let l = (a[0] * a[0] + a[1] * a[1] + a[2] * a[2]).sqrt().max(1e-300);
    a.map(|x| x / l)
}

fn d3dot(a: [f64; 3], b: [f64; 3]) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

/// kit.py's tube: rings carried along the path by parallel transport, quads between them, flat caps.
fn tube(pts: &[[f64; 3]], radii: &[f64], seg: u32, cap: bool, closed: bool) -> Mesh {
    let mut b = Builder::new();
    let n_pts = pts.len();
    let seg = seg as usize;
    let tau = std::f64::consts::TAU;
    let mut rings: Vec<Vec<u32>> = Vec::with_capacity(n_pts);
    let mut run = vec![0f64];
    let mut n: Option<[f64; 3]> = None;
    for (i, &p) in pts.iter().enumerate() {
        let q = if closed { pts[(i + 1) % n_pts] } else { pts[(i + 1).min(n_pts - 1)] };
        let s = if closed { pts[(i + n_pts - 1) % n_pts] } else { pts[i.saturating_sub(1)] };
        let t = d3unit(d3sub(q, s));
        let nn = match n {
            Some(n) => d3unit(d3sub(n, t.map(|x| x * d3dot(n, t)))),
            None => d3unit(orthogonal(t)),
        };
        n = Some(nn);
        let w = [t[1] * nn[2] - t[2] * nn[1], t[2] * nn[0] - t[0] * nn[2], t[0] * nn[1] - t[1] * nn[0]];
        let rad = radii.get(i).copied().unwrap_or(radii[0]);
        rings.push((0..seg).map(|j| {
            let a = tau * j as f64 / seg as f64;
            let (c, sn) = (a.cos(), a.sin());
            b.v(std::array::from_fn(|k| p[k] + (nn[k] * c + w[k] * sn) * rad))
        }).collect());
        if i > 0 {
            let d = d3sub(p, pts[i - 1]);
            run.push(run[i - 1] + d3dot(d, d).sqrt());
        }
    }
    let rmid = if radii.len() > 1 { radii[radii.len() / 2] } else { radii[0] };
    let count = if closed { rings.len() } else { rings.len() - 1 };
    for i in 0..count {
        let (ra, rb) = (rings[i].clone(), rings[(i + 1) % rings.len()].clone());
        let u2 = if i + 1 < run.len() { run[i + 1] } else { run[i] + d3dot(d3sub(pts[0], pts[n_pts - 1]), d3sub(pts[0], pts[n_pts - 1])).sqrt() };
        for j in 0..seg {
            let j2 = (j + 1) % seg;
            let v = |k: usize| (k as f64 / seg as f64 * tau * rmid) as f32;
            let uvs = [[run[i] as f32, v(j)], [run[i] as f32, v(j + 1)], [u2 as f32, v(j + 1)], [u2 as f32, v(j)]];
            b.face(&[ra[j], ra[j2], rb[j2], rb[j]], Some(&uvs), false);
        }
    }
    if cap && !closed {
        let mut first = rings[0].clone();
        first.reverse();
        b.face(&first, None, false);
        b.face(&rings[rings.len() - 1].clone(), None, false);
    }
    let m = b.mesh();
    let c = centroid(&m);
    if cap && !closed {
        outward(m, c)
    } else {
        // An open tube: outward from its own path.
        let mut v = 0.;
        for f in 0..m.faces().min(seg) {
            let nrm = m.face_normal_raw(f);
            let p = m.positions[m.face_verts(f)[0] as usize];
            let axis = [pts[0][0] as f32, pts[0][1] as f32, pts[0][2] as f32];
            v += dot(sub(p, axis), nrm);
        }
        let mut m = m;
        if v < 0. {
            m.flip();
        }
        m
    }
}

/// kit.py's loft: quads between loops of equal length, optional caps.
fn loft(loops: &[Vec<[f64; 3]>], cap: [bool; 2], wear: &[u32]) -> Mesh {
    let mut b = Builder::new();
    let rings: Vec<Vec<u32>> = loops.iter().map(|l| l.iter().map(|&p| b.v(p)).collect()).collect();
    let n = rings[0].len();
    for i in 0..rings.len() - 1 {
        for j in 0..n {
            let j2 = (j + 1) % n;
            b.face(&[rings[i][j], rings[i][j2], rings[i + 1][j2], rings[i + 1][j]], None, wear.contains(&(i as u32)));
        }
    }
    if cap[0] {
        let mut f = rings[0].clone();
        f.reverse();
        b.face(&f, None, false);
    }
    if cap[1] {
        b.face(&rings[rings.len() - 1].clone(), None, false);
    }
    let m = b.mesh();
    if cap[0] && cap[1] {
        let c = centroid(&m);
        outward(m, c)
    } else {
        m
    }
}

/// Deterministic numbers for a part: kit.py draws the part's random value and its UV offsets
/// from one sequence per asset; here they come from the asset's name and the part's index, so a
/// part keeps them when others change.
pub fn part_random(asset: &str, index: u32, which: u32) -> f64 {
    let mut z = crate::seed_of(asset) ^ ((index as u64) << 20 | which as u64).wrapping_mul(0x9E37_79B9_7F4A_7C15);
    z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
    z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
    z ^= z >> 31;
    (z >> 11) as f64 / (1u64 << 53) as f64
}

/// UVs in metres from the side each face looks to most, the grain along u.
pub fn lay_box_uv(m: &mut Mesh, grain: usize, uvscale: f64, (ou, ov): (f64, f64)) {
    let mut uv = vec![[0f32; 2]; m.corners()];
    for f in 0..m.faces() {
        let n = m.face_normal(f).map(f32::abs);
        let a = if n[0] >= n[1] && n[0] >= n[2] { 0 } else if n[1] >= n[2] { 1 } else { 2 };
        let mut rest: Vec<usize> = (0..3).filter(|&i| i != a).collect();
        if let Some(p) = rest.iter().position(|&i| i == grain) {
            rest.remove(p);
            rest.insert(0, grain);
        }
        for c in m.face(f) {
            let p = m.positions[m.corner_verts[c] as usize];
            uv[c] = [(p[rest[0]] as f64 * uvscale + ou) as f32, (p[rest[1]] as f64 * uvscale + ov) as f32];
        }
    }
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
}

/// kit.py's `add()`: the part's random value and slot on every face, wear, box UVs laid before
/// it is moved (so grain stays with the part), then moved into the asset.
/// `inner`: the slot of the faces a cut made.
pub fn part_mesh(part: &Part, asset: &str, index: u32, slot: u32, inner: u32, files: &crate::solid::Files) -> Result<Mesh, String> {
    Ok(placed(shape_mesh(&part.shape, files)?, part, asset, index, slot, inner))
}

/// A part's shape, made, with what a part has and where it goes.
pub fn placed(mut m: Mesh, part: &Part, asset: &str, index: u32, slot: u32, inner: u32) -> Mesh {
    let faces = m.faces();
    let rand = part_random(asset, index, 0) as f32;
    let (ou, ov) = if part.offset { (part_random(asset, index, 1) * 3., part_random(asset, index, 2) * 3.) } else { (0., 0.) };
    if part.wear_all > 0. {
        if let Some(Data::F32(w)) = m.layer_mut("wear").map(|l| &mut l.data) {
            for x in Arc::make_mut(w).iter_mut() {
                *x = x.max(part.wear_all as f32);
            }
        }
    }
    if part.uv == Uv::Box {
        lay_box_uv(&mut m, part.grain as usize, part.uvscale, (ou, ov));
    }
    m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![index; faces])));
    m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![rand; faces])));
    // Leaves have each a number of their own.
    if let Some(own) = m.f32s("phase").map(<[f32]>::to_vec) {
        m.set_layer("rand", Domain::Face, Data::F32(Arc::new(own)));
        m.layers.retain(|l| l.name != "phase");
    }
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new(m.f32s("inner").map_or_else(|| vec![slot; faces], |i| i.iter().map(|x| if *x > 0.5 { inner } else { slot }).collect()))));
    m.layers.retain(|l| l.name != "inner");
    m.transform(&part.xf);
    m
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rounded_box_is_closed_with_blenders_count() {
        for seg in [1, 2, 3, 4] {
            let m = rounded_box([0.4, 0.2, 0.1], 0.01, seg).weld(1e-6);
            let r = m.report();
            assert!(r.closed, "seg {seg}: {r:?}");
            let n = (seg + seg % 2) as usize;
            assert_eq!(r.triangles, 12 * (n + 1) * (n + 1), "seg {seg}");
            assert!((r.bbox_max[0] - 0.2).abs() < 1e-6 && (r.bbox_min[2] + 0.05).abs() < 1e-6);
            // A rounded box loses (4 - pi) r^2 per unit edge length, a little less with facets.
            let sharp = 0.4 * 0.2 * 0.1;
            assert!(r.volume < sharp && r.volume > sharp * 0.98, "{}", r.volume);
        }
        assert!(rounded_box([1.; 3], 0., 2).weld(1e-6).report().closed);
    }

    #[test]
    fn sheet_with_holes_is_closed() {
        let outer = vec![[0., 0.], [1., 0.], [1., 1.], [0., 1.]];
        let hole = vec![[0.3, 0.3], [0.3, 0.7], [0.7, 0.7], [0.7, 0.3]];
        for bev in [0., 0.004] {
            let m = sheet(&outer, std::slice::from_ref(&hole), 0.02, bev, 2).weld(1e-7);
            let r = m.report();
            assert!(r.closed && r.inside_out_shells == 0, "bev {bev}: {r:?}");
            assert_eq!(r.genus, Some(1));
            let full = (1. - 0.16) * 0.02;
            assert!((r.volume - full).abs() < full * 0.05, "{} {}", r.volume, full);
        }
        // Clockwise input works the same.
        let cw: Vec<_> = outer.iter().rev().copied().collect();
        assert!(sheet(&cw, &[], 0.01, 0.002, 2).weld(1e-7).report().closed);
    }

    #[test]
    fn lathe_and_tube_face_out() {
        let m = lathe(&[[0., 0.], [0.02, 0.], [0.02, 0.03], [0., 0.034]], 20, &[], false).weld(1e-7);
        let r = m.report();
        assert!(r.closed && r.volume > 0., "{r:?}");
        let pts = crate::bend_path(&[[0., 0., 0.], [0., 0., 0.3], [0., 0.2, 0.3]], 0.05);
        let m = tube(&pts, &vec![0.01; pts.len()], 12, true, false).weld(1e-7);
        let r = m.report();
        assert!(r.closed && r.volume > 0., "{r:?}");
        // Closed ring tube: a torus.
        let ring: Vec<[f64; 3]> = (0..24).map(|i| {
            let a = i as f64 / 24. * std::f64::consts::TAU;
            [a.cos(), a.sin(), 0.]
        }).collect();
        let m = tube(&ring, &[0.1], 8, true, true).weld(1e-7);
        let r = m.report();
        assert!(r.closed && r.genus == Some(1) && r.volume > 0., "{r:?}");
    }

    #[test]
    fn loft_with_caps_is_closed() {
        let sq = |z: f64, s: f64| vec![[-s, -s, z], [s, -s, z], [s, s, z], [-s, s, z]];
        let m = loft(&[sq(0., 1.), sq(1., 0.5), sq(2., 0.8)], [true, true], &[0]).weld(1e-7);
        let r = m.report();
        assert!(r.closed && r.volume > 0.);
    }
}

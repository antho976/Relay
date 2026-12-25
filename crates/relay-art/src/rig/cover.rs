//! What a garment or a plate covers for good: faces nobody will see again, which are left out.

use super::make::{closed, free};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{len, mul, sub, V3};
use relay_mesh::Mesh;

/// How far off a point what is straight over it may be.
const DEEP: f32 = 0.05;
const RIM: f32 = 0.03;
/// Under the edge of a plate that stands off the body one sees in further, the higher it stands: this many times as far.
const SEEN: f32 = 1.8;
/// Of 26 ways out of it so many may be free: down a wide sleeve, up a coat's skirt.
const PEEK: usize = 3;

/// A mesh with which way it faces at each point, and the faces round each: the same for each that covers it.
pub struct Faced<'a> { m: &'a Mesh, normal: Vec<V3>, from: Vec<u32>, faces: Vec<u32> }

impl<'a> Faced<'a> {
    pub fn new(m: &'a Mesh) -> Faced<'a> {
        let mut from = vec![0u32; m.vertices() + 1];
        (0..m.faces()).for_each(|t| m.face_verts(t).iter().for_each(|v| from[*v as usize + 1] += 1));
        for v in 0..m.vertices() { from[v + 1] += from[v] }
        let mut next = from.clone();
        let mut faces = vec![0u32; from[m.vertices()] as usize];
        (0..m.faces()).for_each(|t| m.face_verts(t).iter().for_each(|v| { let n = &mut next[*v as usize]; faces[*n as usize] = t as u32; *n += 1 }));
        Faced { m, normal: super::smooth_normals(m), from, faces }
    }

    pub fn pair(f: &'a Mesh, m: &'a Mesh) -> [Faced<'a>; 2] { [Faced::new(f), Faced::new(m)] }

    fn round(&self, v: usize) -> &[u32] { &self.faces[self.from[v] as usize..self.from[v + 1] as usize] }
}

/// The faces a garment covers for good: straight out from each of their points, and from those
/// round them, there is cloth near, well in from its edges. `side` gives none for faces that
/// are not under it, and which way out is from them: 1 the way they face, -1 behind the inner side of another garment.
/// `inner`: whether a face of the cloth, met going that way, is met from the side of the body.
pub fn under(on: &Faced, (cloth, inner): (&Bvh, &(dyn Fn(u32, V3) -> bool + Sync)), edges: &[V3], side: &(dyn Fn(usize) -> Option<f32> + Sync)) -> Vec<usize> {
    let m = on.m;
    let rim = Bvh::new(edges.iter().map(|p| [*p; 3]).collect());
    // From farther off than a tenth more than its own half width no cloth is all round a point: of the ways `closed` looks,
    // 25 of 26 lie in no cone narrower than 75 degrees to a side, and it is seen under 66.
    let (lo, hi) = cloth.bounds();
    let (middle, wide) = (mul(relay_mesh::math::add(lo, hi), 0.5), len(sub(hi, lo)) * 0.55 + 0.002);
    let near = |p: V3| (0..3).all(|k| p[k] > lo[k] - DEEP - 0.002 && p[k] < hi[k] + DEEP + 0.002) || len(sub(p, middle)) < wide;
    let hits: Vec<u32> = m.positions.par_iter().enumerate().with_min_len(2048).filter(|(_, p)| near(**p)).filter_map(|(v, p)| {
        let s = on.round(v).iter().filter_map(|t| side(*t as usize)).reduce(f32::max)?;
        let n = on.normal[v];
        let out = mul(n, s);
        let straight = cloth.ray(sub(*p, mul(out, 0.001)), out, DEEP).is_some_and(|h| inner(h.tri, out) && rim.nearest(*p, h.t * SEEN).is_none());
        // Down a collar that stands off the neck one sees the shoulder, with the shirt straight over it.
        let gone = rim.nearest(*p, RIM).is_none() && if straight { free(cloth, *p, out, 1.).nth(PEEK).is_none() } else {
            // A palm looks at nothing but a coat's side, and is not in it: what is nearest to it is the coat's outer side.
            cloth.nearest(*p, 0.1).is_some_and(|n| inner(n.2, sub(n.1, *p))) && closed(cloth, *p, out, 1.)
        };
        gone.then_some(v as u32)
    }).collect();
    if hits.is_empty() { return Vec::new() }
    let mut hit = vec![false; m.vertices()];
    hits.iter().for_each(|v| hit[*v as usize] = true);
    // One ring of points in from where it ends.
    let mut well = vec![false; m.vertices()];
    hits.iter().for_each(|v| well[*v as usize] = on.round(*v as usize).iter().all(|t| m.face_verts(*t as usize).iter().all(|v| hit[*v as usize])));
    hits.iter().filter(|v| well[**v as usize]).flat_map(|v| on.round(*v as usize).iter().map(|t| *t as usize).filter(|t| { let f = m.face_verts(*t); f[0] == *v && f.iter().all(|v| well[*v as usize]) })).collect()
}

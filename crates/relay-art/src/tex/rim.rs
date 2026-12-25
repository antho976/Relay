//! The edges a shape has, to the pixel. Rays ([`super::bake::Round`]) find where a thing is thin or shut in, but their
//! picture is half as fine as the painted one and smooth: a rub drawn by them is as wide as a finger and soft. Where paint
//! goes first is a line a hair wide along the edge itself; so that is measured to the edge, at every pixel painted.

use super::field::Field;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;

/// A length of an edge: from where, how far, how sharp it is ([`keen`]), which way it stands out, and how far to its sides it
/// is still on it: half a step of a round made of several, or each step would be an edge and a rod would be striped.
struct Seg { a: V3, e: V3, by: f32, sharp: f32, n: V3, half: f32 }

/// How sharp an edge is that is a part of such a round: 1 for a corner, a half at a millimetre. And back again.
fn keen(round: f32) -> f32 { 1. / (1. + round * 1e3) }
fn round(sharp: f32) -> f32 { (1. / sharp - 1.) * 1e-3 }

/// The edges that stand out of a mesh and those that lie in it, each to be asked for by place.
#[derive(Default)]
pub struct Rims { cell: f32, reach: f32, out: Lot, low: Lot }

#[derive(Default)]
struct Lot { segs: Vec<Seg>, cells: HashMap<[i32; 3], Vec<u32>> }

/// Of one place: how near the next edge that stands out is and how sharp that is, and the same of one that lies in.
pub type Near = [(f32, f32); 2];

/// How far the fields reach that ask for an edge; 0 when none does.
pub fn asked<'a>(of: impl Iterator<Item = &'a Field>) -> f64 {
    let mut far = 0f64;
    for f in of { f.each(&mut |x| if let Field::Rim(r) | Field::Crease(r) = x { far = far.max(*r) }) }
    far
}

impl Lot {
    fn lay(&mut self, cell: f32, reach: f32) {
        for (i, s) in self.segs.iter().enumerate() {
            let n = (len(s.e) / cell * 2.).ceil().max(1.) as usize;
            // As far again as half a step: between two of them it is no farther off.
            let r = reach + cell * 0.25;
            let mut last: Vec<[i32; 3]> = Vec::new();
            for k in 0..=n {
                let p = add(s.a, mul(s.e, k as f32 / n as f32));
                let [x, y, z] = [0, 1, 2].map(|j| [((p[j] - r) / cell).floor() as i32, ((p[j] + r) / cell).floor() as i32]);
                let mut now = Vec::with_capacity(8);
                for a in x[0]..=x[1] { for b in y[0]..=y[1] { for c in z[0]..=z[1] {
                    let at = [a, b, c];
                    let of = self.cells.entry(at).or_default();
                    if !last.contains(&at) && of.last() != Some(&(i as u32)) { of.push(i as u32) }
                    now.push(at);
                } } }
                last = now;
            }
        }
    }

    fn near(&self, at: &[i32; 3], p: V3, n: V3, reach: f32) -> (f32, f32) {
        let mut best = (f32::MAX, 0f32);
        for i in self.cells.get(at).into_iter().flatten() {
            let s = &self.segs[*i as usize];
            // The edge of another thing that lies near, or of the far side, is not this one's.
            if dot(s.n, n) < 0.25 { continue }
            let w = sub(p, s.a);
            let d = (len(sub(w, mul(s.e, (dot(w, s.e) * s.by).clamp(0., 1.)))) - s.half).max(0.);
            // Of two as near as each other the sharper; a dull one farther off does not hide it.
            if d < reach && (1. - d / reach) * s.sharp > (1. - (best.0 / reach).min(1.)) * best.1 { best = (d, s.sharp) }
        }
        best
    }
}

impl Rims {
    /// `reach`: the farthest any field asks. What bends more gently than that is a round and no edge.
    pub fn new(m: &Mesh, reach: f64) -> Rims {
        let reach = reach as f32;
        let key = |v: u32| m.positions[v as usize].map(|x| (x as f64 * 1e6).round() as i32);
        // Each side of each face, by where its ends are: one point may be there several times, once for each seam.
        let mut sides: Vec<([[i32; 3]; 2], u32, u32)> = (0..m.faces()).into_par_iter().flat_map_iter(|f| {
            let r = m.face(f);
            r.clone().map(move |c| { let d = if c + 1 == r.end { r.start } else { c + 1 }; let (a, b) = (key(m.corner_verts[c]), key(m.corner_verts[d])); ([a.min(b), a.max(b)], c as u32, f as u32) })
        }).collect();
        sides.par_sort_unstable();
        let mut all = Rims { reach, cell: reach * 2.5, ..Rims::default() };
        let mut i = 0;
        while i < sides.len() {
            let mut j = i + 1;
            while j < sides.len() && sides[j].0 == sides[i].0 { j += 1 }
            let two = &sides[i..j];
            i = j;
            if two.len() != 2 { continue }
            let (f, g, c) = (two[0].2 as usize, two[1].2 as usize, two[0].1 as usize);
            let (n, o) = (m.face_normal(f), m.face_normal(g));
            let turn = dot(n, o).clamp(-1., 1.).acos();
            if turn < 0.12 { continue }
            let ends = |f: usize, c: usize| { let r = m.face(f); let d = if c + 1 == r.end { r.start } else { c + 1 }; [c, d].map(|c| m.positions[m.corner_verts[c] as usize]) };
            let [a, b] = ends(f, c);
            let (e, l) = (sub(b, a), len(sub(b, a)));
            if l < 1e-7 { continue }
            // How far a face goes from the edge, and whether that is below the other's plane.
            let wide = |f: usize| m.face(f).map(|c| len(cross(sub(m.positions[m.corner_verts[c] as usize], a), e)) / l).fold(0f32, f32::max);
            let below = m.face(g).map(|c| dot(n, sub(m.positions[m.corner_verts[c] as usize], a))).fold(0f32, |s, x| if x.abs() > s.abs() { x } else { s });
            // The round it is a part of.
            let round = wide(f).min(wide(g)) / turn;
            if turn <= 0.95 && round > reach * 2.2 { continue }
            let sharp = if turn > 0.95 { 1. } else { keen(round) };
            // The last step has a side beside it, and that is no part of the round.
            let (thin, broad) = (wide(f).min(wide(g)), wide(f).max(wide(g)));
            let half = if turn < 0.6 && broad < thin * 3. { thin * 0.5 } else { 0. };
            let s = Seg { a, e, by: 1. / (l * l), sharp, n: { let s = add(n, o); let k = len(s); if k > 1e-6 { mul(s, 1. / k) } else { n } }, half };
            if below < 0. { all.out.segs.push(s) } else { all.low.segs.push(s) }
        }
        let (cell, reach) = (all.cell, all.reach);
        all.out.lay(cell, reach);
        all.low.lay(cell, reach);
        all
    }

    pub fn of(&self, p: &[V3], n: &[V3]) -> Vec<Near> {
        p.iter().zip(n).map(|(p, n)| { let at = p.map(|x| (x / self.cell).floor() as i32); [self.out.near(&at, *p, *n, self.reach), self.low.near(&at, *p, *n, self.reach)] }).collect()
    }
}

/// 1 on an edge, 0 from `r` off it. What bends more gently than `r` asks for is a round to it, however far others reach.
pub fn run(r: f64, low: bool, near: &[Near], out: &mut [f32]) {
    let r = r as f32;
    out.iter_mut().zip(near).for_each(|(o, n)| { let (d, sharp) = n[usize::from(low)]; *o = if sharp > 0. { (1. - d / r).max(0.) * ((2.2 - round(sharp) / r) / 0.8).clamp(0., 1.) } else { 0. } });
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::recipe::Shape;

    fn lo_z(p: V3) -> f32 { p[2] }

    #[test]
    fn an_edge_is_found_to_a_hair_and_a_round_is_none() {
        let of = |s: &Shape| crate::shapes::shape_mesh(s, &Default::default()).unwrap().weld(1e-7).triangulate();
        let r = Rims::new(&of(&Shape::Box { size: [0.1, 0.1, 0.1], bev: 0.001, seg: 1 }), 0.002);
        let at = |x: f32| r.of(&[[x, 0., 0.05]], &[[0., 0., 1.]])[0];
        // Its bevel begins 49 mm out: there it is, half a millimetre in it is that far off, and in the middle there is none.
        assert!(at(0.049)[0].0 < 1e-5 && (at(0.0485)[0].0 - 0.0005).abs() < 2e-5, "{:?} {:?}", at(0.049), at(0.0485));
        assert!(at(0.)[0].1 == 0. && at(0.049)[1].1 == 0., "{:?}", at(0.));
        let round = Rims::new(&of(&Shape::Lathe { prof: vec![[0., 0.], [0.02, 0.], [0.02, 0.1], [0., 0.1]], seg: 32, rim: Vec::new(), inside: false }), 0.002);
        assert!(round.of(&[[0.02, 0., 0.05]], &[[1., 0., 0.]])[0][0].1 == 0., "the side of a rod is no edge");
        assert!(round.of(&[[0.02, 0., 0.1]], &[[0., 0., 1.]])[0][0].1 > 0.9, "its end is");
        // A corner turned with 3 mm in five steps: rubbed alike all round, with no line at each step; and whatever else reaches far,
        // no edge to who asks for one of a millimetre.
        let l: Vec<[f64; 2]> = [[0., 0.], [0.04, 0.]].into_iter().chain((0..=5).map(|i| { let (s, c) = (i as f64 * 18f64).to_radians().sin_cos(); [0.037 + 0.003 * c, 0.037 + 0.003 * s] })).chain([[0., 0.04]]).collect();
        let r = Rims::new(&of(&Shape::Sheet { outer: l, holes: Vec::new(), t: 0.04, bev: 0., seg: 1 }), 0.004);
        let (p, n): (Vec<V3>, Vec<V3>) = (0..=40).map(|i| { let (s, c) = (5f32 + i as f32 * 2.).to_radians().sin_cos(); ([0.037 + 0.00298 * c, 0.037 + 0.00298 * s, 0.02], [c, s, 0.]) }).unzip();
        let mid = |z: f32| p.iter().map(|q| [q[0], q[1], z]).collect::<Vec<V3>>();
        let (lo, hi) = { let m = of(&Shape::Sheet { outer: vec![[0., 0.], [0.04, 0.], [0.04, 0.04], [0., 0.04]], holes: Vec::new(), t: 0.04, bev: 0., seg: 1 }).bounds().unwrap(); (lo_z(m.0), lo_z(m.1)) };
        let near = r.of(&mid((lo + hi) / 2.), &n);
        let at = |x: f64| { let mut o = vec![0.; near.len()]; run(x, false, &near, &mut o); (o.iter().fold(1f32, |a, b| a.min(*b)), o.iter().fold(0f32, |a, b| a.max(*b))) };
        // Without `half` it is 0.88 between two steps.
        assert!(at(0.004).0 > 0.94, "{:?}", at(0.004));
        assert!(at(0.001).1 == 0., "{:?}", at(0.001));
    }
}

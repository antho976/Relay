//! How round a skin is at each place, and so how long an edge may be there before its outline shows corners. A finger's tip
//! turns through in 6 mm what a back does in 30 cm: triangles go where the turning is, whatever part of a body that is.

use super::field::Field;
use super::skin::{edge, Skin};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, mul, sub, unit, V3};
use std::collections::HashMap;

/// How far the middle of an edge may lie under the skin it stands for, in metres on a body of 1.8 m: half a pixel of a hand
/// that fills a picture.
const SAG: f32 = 6.0e-5;

pub struct Bend {
    cell: f32,
    /// How much it turns, at the corners of boxes: 1 / metres.
    at: HashMap<[i32; 3], f32>,
    s: f32,
}

impl Bend {
    /// Of skins that are fine and even, as a grid gives them.
    pub fn of(f: &Field, skins: &[&Skin], s: f32) -> Bend {
        let cell = 0.004 * s;
        let mut sums: HashMap<[i32; 3], (f32, f32)> = HashMap::new();
        for x in skins {
            let mut up: Vec<V3> = x.at.par_iter().map(|p| unit(f.slope(*p, 0.0010 * s))).collect();
            let mut on: Vec<(u32, u32)> = x.tris.iter().flat_map(|t| (0..3).map(|k| edge(t[k], t[(k + 1) % 3]))).collect();
            on.par_sort_unstable();
            on.dedup();
            // What the grid's own steps turn is no roundness.
            for _ in 0..2 {
                let mut sum = up.clone();
                for (a, b) in &on { sum[*a as usize] = add(sum[*a as usize], mul(up[*b as usize], 0.5)); sum[*b as usize] = add(sum[*b as usize], mul(up[*a as usize], 0.5)) }
                up = sum.into_par_iter().map(unit).collect();
            }
            let mut most = vec![0f32; x.at.len()];
            for (a, b) in &on {
                let (i, j) = (*a as usize, *b as usize);
                let d = sub(x.at[i], x.at[j]);
                let l = dot(d, d);
                // One of the grid's slivers says nothing.
                if l < (0.0006 * s).powi(2) { continue }
                let k = dot(sub(up[i], up[j]), d) / l;
                // A hollow is no outline, but its shading is seen.
                let k = if k < 0. { -0.55 * k } else { k };
                most[i] = most[i].max(k);
                most[j] = most[j].max(k);
            }
            for (p, k) in x.at.iter().zip(most) {
                let e = sums.entry(p.map(|x| (x / cell).round() as i32)).or_default();
                *e = (e.0 + k, e.1 + 1.);
            }
        }
        // Evened with those beside it, and known one box further than the skin goes.
        let mut wide: HashMap<[i32; 3], (f32, f32)> = HashMap::with_capacity(sums.len() * 3);
        for (c, (k, n)) in &sums {
            for i in 0..27 {
                let o = [i % 3 - 1, i / 3 % 3 - 1, i / 9 - 1];
                let w = 1. / (1 << o.iter().map(|x: &i32| x.abs()).sum::<i32>()) as f32;
                let e = wide.entry(std::array::from_fn(|j| c[j] + o[j])).or_default();
                *e = (e.0 + w * k, e.1 + w * n);
            }
        }
        Bend { cell, at: wide.into_iter().map(|(c, (k, n))| (c, k / n)).collect(), s }
    }

    /// How long an edge may be at a place on it.
    pub fn long(&self, p: V3) -> f32 {
        let q = p.map(|x| x / self.cell);
        let c = q.map(|x| x.floor());
        let (mut sum, mut all) = (0f32, 0f32);
        for i in 0..8usize {
            let o: [usize; 3] = [i & 1, i >> 1 & 1, i >> 2];
            let w: f32 = (0..3).map(|k| { let t = q[k] - c[k]; if o[k] == 1 { t } else { 1. - t } }).product();
            if let Some(k) = self.at.get(&std::array::from_fn(|k| c[k] as i32 + o[k] as i32)) { sum += k * w; all += w }
        }
        if all < 1e-3 { return f32::MAX }
        (8. * SAG * self.s / (sum / all).max(0.5)).sqrt()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use super::super::field::{Part, Piece, Shape, What};
    use super::super::skin::Room;
    use crate::rig::grow::{rows, Form};

    #[test]
    fn a_small_ball_wants_shorter_edges_than_a_large_one() {
        let of = |r: f32| {
            let f = Field::new(vec![Piece::new(Shape::Lump(Form::Egg { at: [0.; 3], r: [r; 3], turn: rows([0.; 3]) }), What::Join(0.001), Part::Trunk)]);
            let s = Skin::of(&f, &Room { at: [-1.2 * r; 3], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], size: [2.4 * r; 3], cell: (r / 8.).min(0.0015) });
            let b = Bend::of(&f, &[&s], 1.);
            b.long([r, 0., 0.])
        };
        for r in [0.008f32, 0.03, 0.09] {
            let (l, right) = (of(r), (8. * SAG * r).sqrt());
            assert!((l / right - 1.).abs() < 0.25, "a ball of {r}: {l}, not {right}");
        }
    }
}

//! How shut in every place of a model is, asked again only where something near it changed. Rays from hundreds of thousands
//! of points are most of what finishing a figure costs, and another helmet shuts in no knee: what was found at a point is
//! known again by the point, its way out and all the triangles as near as its rays go.

use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use std::sync::{Arc, Mutex};

/// A model of fewer points is asked as a whole.
const FEW: usize = 4096;
/// How many points are remembered, 12 bytes each, and the most cells its room is told apart in.
const KEPT: usize = 2_000_000;
const CELLS: usize = 2_000_000;

/// What one model was told: a number for each point and all that is near it, in order, and how shut in it is.
struct Told { reach: u32, of: Vec<u64>, much: Vec<f32> }

static TOLD: Mutex<Vec<Arc<Told>>> = Mutex::new(Vec::new());

impl Told {
    fn get(&self, k: u64) -> Option<f32> { self.of.binary_search(&k).ok().map(|i| self.much[i]) }
}

/// The share of 14 short rays each vertex sends out that something stops, weighted by nearness.
pub fn occlusion(tri: &Mesh, vn: &[V3], reach: f32) -> Vec<f32> {
    if tri.vertices() < FEW { return crate::finish::rays_from(&Bvh::of(tri).wide(), &tri.positions, vn, reach) }
    let kept: Vec<Arc<Told>> = TOLD.lock().unwrap_or_else(|e| e.into_inner()).clone();
    let (out, told, _) = again(tri, vn, reach, &kept);
    if told.of.len() > KEPT { return out }
    let mut kept = TOLD.lock().unwrap_or_else(|e| e.into_inner());
    kept.retain(|t| t.reach != told.reach || t.of != told.of);
    kept.insert(0, Arc::new(told));
    let mut all = 0;
    kept.retain(|t| { all += t.of.len(); all <= KEPT });
    out
}

/// The same by what is `kept`, with what is to be kept of it and how many were asked.
fn again(tri: &Mesh, vn: &[V3], reach: f32, kept: &[Arc<Told>]) -> (Vec<f32>, Told, usize) {
    let at = &tri.positions;
    let tris: Vec<[V3; 3]> = tri.tris().map(|t| t.map(|v| at[v as usize])).collect();
    let room = Room::new(at, reach);
    let mut near = vec![0u64; room.many()];
    for t in &tris {
        let h = t.iter().flatten().fold(1, |h, x| mix(h, x.to_bits() as u64));
        room.cells(t, |c| near[c] = near[c].wrapping_add(h));
    }
    room.spread(&mut near);
    let of: Vec<u64> = at.par_iter().zip(vn).with_min_len(4096).map(|(p, n)| p.iter().chain(n).fold(near[room.cell(*p)], |h, x| mix(h, x.to_bits() as u64))).collect();
    let kept: Vec<&Arc<Told>> = kept.iter().filter(|t| t.reach == reach.to_bits()).collect();
    let had: Vec<Option<f32>> = of.par_iter().with_min_len(4096).map(|k| kept.iter().find_map(|t| t.get(*k))).collect();
    let left: Vec<usize> = (0..at.len()).filter(|i| had[*i].is_none()).collect();
    let mut out: Vec<f32> = had.into_iter().map(|x| x.unwrap_or(0.)).collect();
    if !left.is_empty() {
        // Only what their rays can meet.
        let mut asks = vec![0u64; room.many()];
        left.iter().for_each(|i| asks[room.cell(at[*i])] = 1);
        room.spread(&mut asks);
        let some = tris.into_iter().filter(|t| { let mut any = false; room.cells(t, |c| any |= asks[c] > 0); any }).collect();
        let (from, up): (Vec<V3>, Vec<V3>) = left.iter().map(|i| (at[*i], vn[*i])).unzip();
        left.iter().zip(crate::finish::rays_from(&Bvh::new(some).wide(), &from, &up, reach)).for_each(|(i, x)| out[*i] = x);
    }
    let mut all: Vec<(u64, f32)> = of.into_iter().zip(out.iter().copied()).collect();
    all.par_sort_unstable_by_key(|x| x.0);
    let (of, much) = all.into_iter().unzip();
    (out, Told { reach: reach.to_bits(), of, much }, left.len())
}

fn mix(h: u64, x: u64) -> u64 {
    let m = (h ^ 0x9e37_79b9_7f4a_7c15) as u128 * (x ^ 0xd6e8_feb8_6659_fd93) as u128;
    m as u64 ^ (m >> 64) as u64 ^ h.rotate_left(23)
}

/// The room a model is in, in cells that lie where they do whatever else is in it.
struct Room { cell: f64, low: [i64; 3], n: [usize; 3], wide: usize }

impl Room {
    fn new(at: &[V3], reach: f32) -> Room {
        let (lo, hi) = at.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
        // A ray starts a hair's breadth off its point.
        let far = reach as f64 + 5e-4;
        let mut cell = reach as f64 / 4.;
        for _ in 0..200 {
            let low = lo.map(|x| (x as f64 / cell).floor() as i64);
            let n: [f64; 3] = std::array::from_fn(|k| (hi[k] as f64 / cell).floor() - low[k] as f64 + 1.);
            if n.iter().product::<f64>() <= CELLS as f64 { return Room { cell, low, n: n.map(|x| x as usize), wide: (far / cell).ceil() as usize } }
            cell *= 2.;
        }
        // Of what has no bounds everything is near.
        Room { cell, low: [0; 3], n: [1; 3], wide: 1 }
    }

    fn many(&self) -> usize { self.n.iter().product() }

    fn place(&self, p: V3) -> [usize; 3] { std::array::from_fn(|k| (((p[k] as f64 / self.cell).floor() as i64 - self.low[k]).max(0) as usize).min(self.n[k] - 1)) }

    fn cell(&self, p: V3) -> usize { let c = self.place(p); (c[2] * self.n[1] + c[1]) * self.n[0] + c[0] }

    /// Each cell a triangle may be in.
    fn cells(&self, t: &[V3; 3], mut f: impl FnMut(usize)) {
        let a = self.place(std::array::from_fn(|k| t[0][k].min(t[1][k]).min(t[2][k])));
        let b = self.place(std::array::from_fn(|k| t[0][k].max(t[1][k]).max(t[2][k])));
        for z in a[2]..=b[2] { for y in a[1]..=b[1] { for x in a[0]..=b[0] { f((z * self.n[1] + y) * self.n[0] + x) } } }
    }

    /// In each cell the sum of all as near as a ray goes.
    fn spread(&self, of: &mut [u64]) {
        let step = [1, self.n[0], self.n[0] * self.n[1]];
        let mut line = Vec::new();
        for k in 0..3 {
            let (n, wide) = (self.n[k], self.wide);
            for first in (0..of.len()).filter(|i| (i / step[k]).is_multiple_of(n)) {
                line.clear();
                line.push(0u64);
                for i in 0..n { line.push(line[i].wrapping_add(of[first + i * step[k]])) }
                for i in 0..n { of[first + i * step[k]] = line[(i + wide + 1).min(n)].wrapping_sub(line[i.saturating_sub(wide)]) }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_mesh::math::{add, cross, len, mul, sub, unit};

    /// Balls in a row, each of its own size.
    fn balls(size: &[f32]) -> (Mesh, Vec<V3>) {
        let n = 48u32;
        let (mut at, mut tris) = (Vec::new(), Vec::new());
        for (b, r) in size.iter().enumerate() {
            let from = at.len() as u32;
            for i in 0..=n { for j in 0..n {
                let (a, c) = (i as f32 / n as f32 * std::f32::consts::PI, j as f32 / n as f32 * std::f32::consts::TAU);
                at.push(add([b as f32 * 0.11, 0., 0.], mul([a.sin() * c.cos(), a.sin() * c.sin(), a.cos()], *r)));
            } }
            for i in 0..n { for j in 0..n {
                let k = |i: u32, j: u32| from + i * n + j % n;
                tris.extend([[k(i, j), k(i + 1, j), k(i + 1, j + 1)], [k(i, j), k(i + 1, j + 1), k(i, j + 1)]]);
            } }
        }
        let mut vn = vec![[0f32; 3]; at.len()];
        for t in &tris { let [a, b, c] = t.map(|v| at[v as usize]); t.iter().for_each(|v| vn[*v as usize] = add(vn[*v as usize], cross(sub(b, a), sub(c, a)))) }
        (Mesh::from_triangles(at, &tris), vn.into_iter().map(|n| if len(n) > 0. { unit(n) } else { n }).collect())
    }

    #[test]
    fn only_what_is_near_a_change_is_asked_again_and_all_is_as_if_it_were() {
        let (reach, size) = (0.1, [0.05, 0.05, 0.05, 0.05, 0.05, 0.05]);
        let whole = |m: &Mesh, vn: &[V3]| crate::finish::rays_from(&Bvh::of(m).wide(), &m.positions, vn, reach);
        let (m, vn) = balls(&size);
        let (first, told, asked) = again(&m, &vn, reach, &[]);
        assert!(first == whole(&m, &vn) && asked == m.vertices() && first.iter().any(|x| *x > 0.1));
        let told = [Arc::new(told)];
        assert_eq!(again(&m, &vn, reach, &told).2, 0);
        // The last ball grows: the first three stand as far from it as no ray goes.
        let (m, vn) = balls(&[0.05, 0.05, 0.05, 0.05, 0.05, 0.054]);
        let (out, _, asked) = again(&m, &vn, reach, &told);
        assert!(out == whole(&m, &vn), "the same as asked anew");
        assert!(asked > m.vertices() / 6 && asked < m.vertices() / 2 && out != first, "{asked} of {}", m.vertices());
        // Another reach is another question.
        assert_eq!(again(&m, &vn, 0.05, &told).2, m.vertices());
    }
}

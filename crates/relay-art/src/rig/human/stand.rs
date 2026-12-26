//! How far a place is from a skin made of triangles, kept in small blocks round it: exact near the skin, about right away from
//! it. The left half is given; the right is its mirror.

use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, V3};

/// Steps across a block: where the skin is plain, and on a hand or a foot.
const STEPS: [usize; 2] = [6, 15];

#[derive(Debug, Clone)]
pub struct Stand {
    pub lo: V3,
    pub block: f32,
    n: [usize; 3],
    /// How far each block's first corner is.
    coarse: Vec<f32>,
    /// Where a block's own numbers begin, and how many steps it has; none has 0.
    fine: Vec<(u32, u32)>,
    far: Vec<f32>,
    /// Its own triangles, and how much of each corner is whose.
    whose: Option<(Tree, Vec<[[f32; 6]; 3]>)>,
}

/// The triangles, in boxes in boxes.
#[derive(Debug, Clone)]
struct Tree {
    tri: Vec<[V3; 3]>,
    /// Which of those given each is.
    id: Vec<u32>,
    fine: Vec<bool>,
    /// A box: its corners, and its first triangle with how many, or where its second child is with 0.
    boxes: Vec<(V3, V3, u32, u32)>,
}

const LEAF: usize = 4;

impl Tree {
    fn new(at: &[V3], tris: &[[u32; 3]], fine: &[bool]) -> Tree {
        let mut all: Vec<([V3; 3], (bool, u32), V3)> = tris.iter().enumerate().map(|(i, t)| { let p = t.map(|v| at[v as usize]); (p, (t.iter().any(|v| fine[*v as usize]), i as u32), mul(add(p[0], add(p[1], p[2])), 1. / 3.)) }).collect();
        let mut boxes = Vec::with_capacity(all.len());
        fn split(all: &mut [([V3; 3], (bool, u32), V3)], from: usize, boxes: &mut Vec<(V3, V3, u32, u32)>) {
            let (mut lo, mut hi, mut a, mut b) = ([f32::MAX; 3], [f32::MIN; 3], [f32::MAX; 3], [f32::MIN; 3]);
            for (t, _, m) in all.iter() {
                for k in 0..3 { for p in t { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) } a[k] = a[k].min(m[k]); b[k] = b[k].max(m[k]) }
            }
            let here = boxes.len();
            boxes.push((lo, hi, from as u32, all.len() as u32));
            if all.len() <= LEAF { return }
            let k = (0..3).max_by(|x, y| (b[*x] - a[*x]).total_cmp(&(b[*y] - a[*y]))).unwrap_or(0);
            let half = all.len() / 2;
            all.select_nth_unstable_by(half, |x, y| x.2[k].total_cmp(&y.2[k]));
            let (l, r) = all.split_at_mut(half);
            split(l, from, boxes);
            boxes[here].2 = boxes.len() as u32;
            boxes[here].3 = 0;
            split(r, from + half, boxes);
        }
        split(&mut all, 0, &mut boxes);
        Tree { tri: all.iter().map(|t| t.0).collect(), id: all.iter().map(|t| t.1 .1).collect(), fine: all.iter().map(|t| t.1 .0).collect(), boxes }
    }

    /// The nearest triangle and how far it is, squared, looked for from one that is known to be near.
    fn nearest(&self, p: V3, from: usize) -> (usize, f32) {
        let mut best = (from, near(p, &self.tri[from]));
        let off = |b: &(V3, V3, u32, u32)| (0..3).map(|k| (b.0[k] - p[k]).max(p[k] - b.1[k]).max(0.).powi(2)).sum::<f32>();
        let (mut stack, mut n) = ([(0u32, 0f32); 48], 1);
        while n > 0 {
            n -= 1;
            let (i, d) = stack[n];
            if d >= best.1 { continue }
            let b = &self.boxes[i as usize];
            if b.3 > 0 {
                for t in b.2..b.2 + b.3 { let d = near(p, &self.tri[t as usize]); if d < best.1 { best = (t as usize, d) } }
                continue;
            }
            let (l, r) = (i + 1, b.2);
            let (dl, dr) = (off(&self.boxes[l as usize]), off(&self.boxes[r as usize]));
            let two = if dl < dr { [(r, dr), (l, dl)] } else { [(l, dl), (r, dr)] };
            for x in two { stack[n] = x; n += 1 }
        }
        best
    }

    /// Where a line straight up goes through the skin: how high, and whether it goes in (1) or out (-1) there.
    fn through(&self, x: f32, y: f32, out: &mut Vec<(f32, i32)>) {
        out.clear();
        let (mut stack, mut n) = ([0u32; 48], 1);
        while n > 0 {
            n -= 1;
            let i = stack[n];
            let b = &self.boxes[i as usize];
            if x < b.0[0] || x > b.1[0] || y < b.0[1] || y > b.1[1] { continue }
            if b.3 == 0 { stack[n] = i + 1; stack[n + 1] = b.2; n += 2; continue }
            for t in &self.tri[b.2 as usize..(b.2 + b.3) as usize] {
                let e = |a: V3, b: V3| (b[0] - a[0]) as f64 * (y - a[1]) as f64 - (b[1] - a[1]) as f64 * (x - a[0]) as f64;
                let w = [e(t[1], t[2]), e(t[2], t[0]), e(t[0], t[1])];
                let sum: f64 = w.iter().sum();
                if sum == 0. || !(w.iter().all(|w| *w >= 0.) || w.iter().all(|w| *w <= 0.)) { continue }
                // One on an edge is counted for one of its two triangles: the lines are laid beside round numbers, so it is rare.
                out.push(((0..3).map(|k| t[k][2] as f64 * w[k] / sum).sum::<f64>() as f32, if sum < 0. { 1 } else { -1 }));
            }
        }
        out.sort_unstable_by(|a, b| a.0.total_cmp(&b.0));
    }
}

/// How far a point is from a triangle, squared.
fn near(p: V3, t: &[V3; 3]) -> f32 {
    let (ab, ac, ap) = (sub(t[1], t[0]), sub(t[2], t[0]), sub(p, t[0]));
    let at = |v: f32, w: f32| { let d = sub(ap, add(mul(ab, v), mul(ac, w))); dot(d, d) };
    let (d1, d2) = (dot(ab, ap), dot(ac, ap));
    if d1 <= 0. && d2 <= 0. { return at(0., 0.) }
    let bp = sub(p, t[1]);
    let (d3, d4) = (dot(ab, bp), dot(ac, bp));
    if d3 >= 0. && d4 <= d3 { return at(1., 0.) }
    let vc = d1 * d4 - d3 * d2;
    if vc <= 0. && d1 >= 0. && d3 <= 0. { return at(d1 / (d1 - d3), 0.) }
    let cp = sub(p, t[2]);
    let (d5, d6) = (dot(ab, cp), dot(ac, cp));
    if d6 >= 0. && d5 <= d6 { return at(0., 1.) }
    let vb = d5 * d2 - d1 * d6;
    if vb <= 0. && d2 >= 0. && d6 <= 0. { return at(0., d2 / (d2 - d6)) }
    let va = d3 * d6 - d5 * d4;
    if va <= 0. && d4 - d3 >= 0. && d5 - d6 >= 0. { let w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); return at(1. - w, w) }
    let k = va + vb + vc;
    if k <= 0. { return at(0., 0.) }
    at(vb / k, vc / k)
}

impl Stand {
    pub fn new(at: &[V3], tris: &[[u32; 3]], fine: &[bool], block: f32) -> Stand {
        let tree = Tree::new(at, tris, fine);
        let (lo, hi) = (tree.boxes[0].0, tree.boxes[0].1);
        let lo = [-0.5 * block, lo[1] - 1.5 * block, lo[2] - 1.5 * block];
        let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / block).ceil() as usize + 3);
        // A column of places one over another: how far each is, less than 0 inside.
        let column = |x: f32, y: f32, z: &dyn Fn(usize) -> f32, many: usize, last: &mut usize, hits: &mut Vec<(f32, i32)>, put: &mut dyn FnMut(usize, f32, usize)| {
            let x = x.abs();
            tree.through(x.max(0.) + block * 1.7e-4, y + block * 1.3e-4, hits);
            for k in 0..many {
                let z = z(k);
                let (t, d) = tree.nearest([x, y, z], *last);
                *last = t;
                let inside = hits.iter().take_while(|h| h.0 < z).map(|h| h.1).sum::<i32>() > 0;
                put(k, if inside { -d.sqrt() } else { d.sqrt() }, t);
            }
        };
        let place = |k: usize, i: usize| lo[k] + i as f32 * block;
        let columns: Vec<Vec<(f32, usize)>> = (0..n[0] * n[1]).into_par_iter().map(|c| {
            let (mut last, mut hits, mut out) = (0, Vec::new(), vec![(0f32, 0usize); n[2]]);
            column(place(0, c % n[0]), place(1, c / n[0]), &|k| place(2, k), n[2], &mut last, &mut hits, &mut |k, d, t| out[k] = (d, t));
            out
        }).collect();
        let at_corner = |i: usize| columns[i % (n[0] * n[1])][i / (n[0] * n[1])];
        let coarse: Vec<f32> = (0..n[0] * n[1] * n[2]).into_par_iter().map(|i| at_corner(i).0).collect();
        // A block the skin may go through, or that is within a little of it.
        let blocks: Vec<(usize, Vec<f32>, usize)> = (0..coarse.len()).into_par_iter().filter_map(|i| {
            let c = [i % n[0], i / n[0] % n[1], i / n[0] / n[1]];
            if (0..3).any(|k| c[k] + 1 >= n[k]) { return None }
            let corner = |x: usize| at_corner(i + (x & 1) + (x >> 1 & 1) * n[0] + (x >> 2) * n[0] * n[1]);
            let (least, tri) = (0..8).map(corner).map(|(d, t)| (d.abs(), t)).min_by(|a, b| a.0.total_cmp(&b.0))?;
            if least > 1.05 * block { return None }
            let steps = STEPS[usize::from(tree.fine[tri] || (0..8).any(|x| { let (d, t) = corner(x); d.abs() < 1.2 * block && tree.fine[t] }))];
            // One more all round, for the curve through them.
            let (m, h) = (steps + 3, block / steps as f32);
            let mut out = vec![0f32; m * m * m];
            let (mut last, mut hits) = (tri, Vec::new());
            for y in 0..m { for x in 0..m {
                column(place(0, c[0]) + (x as f32 - 1.) * h, place(1, c[1]) + (y as f32 - 1.) * h, &|k| place(2, c[2]) + (k as f32 - 1.) * h, m, &mut last, &mut hits, &mut |k, d, _| out[(k * m + y) * m + x] = d);
            } }
            Some((i, out, steps))
        }).collect();
        let mut fine = vec![(0u32, 0u32); coarse.len()];
        let mut far = Vec::with_capacity(blocks.iter().map(|b| b.1.len()).sum());
        for (i, b, steps) in blocks { fine[i] = (far.len() as u32, steps as u32); far.extend(b) }
        Stand { lo, block, n, coarse, fine, far, whose: None }
    }

    /// The same, knowing how much of each point of the skin is each finger's, thumb first, and how much the whole arm's.
    pub fn with(self, at: &[V3], tris: &[[u32; 3]], shares: &[[f32; 6]]) -> Stand {
        let tree = Tree::new(at, tris, &vec![false; at.len()]);
        let by = tree.id.iter().map(|i| tris[*i as usize].map(|v| shares[v as usize])).collect();
        Stand { whose: Some((tree, by)), ..self }
    }

    /// How much of a place on the left half's skin is each finger's, thumb first, and how much the whole arm's.
    pub fn whose(&self, p: V3) -> [f32; 6] {
        let Some((tree, by)) = &self.whose else { return [0.; 6] };
        let t = tree.nearest(p, 0).0;
        let k: [f32; 3] = std::array::from_fn(|k| { let d = sub(p, tree.tri[t][k]); 1. / (dot(d, d) + 1e-9) });
        let sum: f32 = k.iter().sum();
        std::array::from_fn(|f| (0..3).map(|c| by[t][c][f] * k[c]).sum::<f32>() / sum)
    }

    pub fn bounds(&self) -> (V3, V3) {
        let hi: V3 = std::array::from_fn(|k| self.lo[k] + (self.n[k] - 1) as f32 * self.block);
        ([-hi[0], self.lo[1], self.lo[2]], hi)
    }

    pub fn far(&self, p: V3) -> f32 {
        let q = [p[0].abs(), p[1], p[2]];
        let (mut off, mut i, mut t) = ([0f32; 3], [0usize; 3], [0f32; 3]);
        for k in 0..3 {
            let x = (q[k] - self.lo[k]) / self.block;
            let c = x.clamp(0., (self.n[k] - 1) as f32 - 1e-3);
            off[k] = x - c;
            i[k] = c as usize;
            t[k] = c - i[k] as f32;
        }
        let here = (i[2] * self.n[1] + i[1]) * self.n[0] + i[0];
        let (from, steps) = self.fine[here];
        if steps > 0 && off == [0.; 3] {
            // A smooth curve through three numbers each way, so that which way the skin faces has no steps either.
            let m = steps as usize + 3;
            let (mut j, mut w) = ([0usize; 3], [[0f32; 3]; 3]);
            for k in 0..3 {
                let x = t[k] * steps as f32 + 1.;
                let c = (x + 0.5).floor();
                let u = x - c;
                j[k] = c as usize - 1;
                w[k] = [0.5 * (0.5 - u) * (0.5 - u), 0.75 - u * u, 0.5 * (0.5 + u) * (0.5 + u)];
            }
            let mut sum = 0.;
            for (z, wz) in w[2].iter().enumerate() { for (y, wy) in w[1].iter().enumerate() {
                let at = from as usize + ((j[2] + z) * m + j[1] + y) * m + j[0];
                let row = &self.far[at..at + 3];
                sum += wz * wy * (row[0] * w[0][0] + row[1] * w[0][1] + row[2] * w[0][2]);
            } }
            return sum;
        }
        let at = |x: usize, y: usize, z: usize| self.coarse[((i[2] + z) * self.n[1] + i[1] + y) * self.n[0] + i[0] + x];
        let mix = |a: f32, b: f32, t: f32| a + (b - a) * t;
        let row = |y: usize, z: usize| mix(at(0, y, z), at(1, y, z), t[0]);
        let flat = |z: usize| mix(row(0, z), row(1, z), t[1]);
        mix(flat(0), flat(1), t[2]) + len(off) * self.block
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_ball_is_as_far_as_it_is() {
        let mut at = Vec::new();
        let mut tris = Vec::new();
        // The left half of a ball of 10 cm, its middle at x = 0.
        for i in 0..=24 { for k in 0..=24 {
            let (a, b) = (std::f32::consts::PI * i as f32 / 24., std::f32::consts::PI * k as f32 / 24.);
            at.push([0.1 * a.sin() * b.sin(), -0.1 * a.sin() * b.cos(), 0.1 * a.cos()]);
        } }
        for i in 0..24u32 { for k in 0..24u32 { let v = i * 25 + k; tris.push([v, v + 25, v + 26]); tris.push([v, v + 26, v + 1]) } }
        let s = Stand::new(&at, &tris, &vec![false; at.len()], 0.024);
        for p in [[0.1f32, 0., 0.], [0., 0.1, 0.], [0.02, 0., -0.09], [-0.06, 0.05, 0.02], [0., 0., 0.], [0.2, 0.1, 0.]] {
            // Exact by the skin. Further from it than a block there are the blocks' corners alone, and it is right to within one.
            let far = len(p) - 0.1;
            assert!((s.far(p) - far).abs() < if far.abs() < 0.024 { 0.0015 } else { 0.024 } && (s.far(p) < 0.) == (far < 0.) || far.abs() < 0.0015 && s.far(p).abs() < 0.0015, "{p:?} {}", s.far(p));
        }
    }
}

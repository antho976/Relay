//! What stands in the way of moving air: the triangles of things, in the cells of its box. Between two
//! cells air goes as far as the face between them is open; a cell in a solid holds none. A point of smoke
//! goes along what it meets, by the triangles themselves, so that not one gets through however thin it is.

use super::flow::Cell;
use super::four::F4;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Winding;
use rayon::prelude::*;

/// How open the sides of each cell are: down and up along X, along Y and along Z.
pub(super) struct Gate {
    pub n: [usize; 3],
    pub side: [Vec<f32>; 6],
    /// One over how much is open in all; 0 for a cell that is shut in, or in a solid.
    pub over: Vec<f32>,
    pub air: Vec<bool>,
    /// Of each row along X, whether all of it is as if nothing stood anywhere.
    pub plain: Vec<bool>,
}

pub struct Walls {
    pub n: [usize; 3],
    /// By the air's own cells, and by those of each coarser grid its pressure is found on.
    pub(super) gates: Vec<Gate>,
    /// Of each cell, how many cells off the nearest is that a surface goes through: [`REACH`] and no more, and
    /// [`SOLID`] within one.
    near: Vec<u8>,
    /// How far no surface is from its middle, in cells.
    free: Vec<f32>,
    /// Of the eight cells up from each, whether air goes freely between them all.
    clear: Vec<bool>,
    wide: Wide,
    tree: Bvh,
    inside: Winding,
    pub key: [u8; 32],
}

/// How far from a surface, in cells, a point is kept.
const OFF: f32 = 0.04;
/// As far off a surface as it is told how far it is, in cells: more than anything goes in a step.
const REACH: u8 = 5;
const SOLID: u8 = 255;

/// Whether a triangle may be in a box of so many cells, or a cell off it.
fn near(n: [usize; 3], t: &[V3; 3]) -> bool {
    t.iter().flatten().all(|x| x.is_finite()) && (0..3).all(|k| t.iter().any(|p| p[k] > -1.) && t.iter().any(|p| p[k] < n[k] as f32 + 1.))
}

impl Walls {
    /// Whether any of `tris` is in the box.
    pub fn any(n: [usize; 3], tris: &[[V3; 3]]) -> bool {
        tris.iter().any(|t| near(n, t))
    }

    /// `tris`: in cells, whole things; nothing when none of them is in the box. `open`: air goes through its floor.
    pub fn new(n: [usize; 3], open: bool, tris: Vec<[V3; 3]>) -> Option<Walls> {
        let mut some: Vec<[V3; 3]> = tris.iter().filter(|t| near(n, t)).copied().collect();
        if some.is_empty() {
            return None;
        }
        some.shrink_to_fit();
        let mut hash = blake3::Hasher::new();
        some.iter().flatten().flatten().for_each(|x| { hash.update(&x.to_le_bytes()); });
        let tree = Bvh::new(some);
        let wide = tree.wide();
        let [w, h, d] = n;
        let all = w * h * d;
        // Along each way, how much of the face from a cell to the next up is open, and whether the line between their middles is.
        let faces: Vec<Vec<[f32; 2]>> = (0..3).map(|k| {
            let (a, b) = ((k + 1) % 3, (k + 2) % 3);
            let lines: Vec<Vec<[f32; 2]>> = (0..n[a] * n[b]).into_par_iter().map(|i| {
                let mut shut = vec![[0f32; 2]; n[k]];
                // Its middle, and the middles of its quarters.
                for (j, (u, v)) in [(0.5, 0.5), (0.25, 0.25), (0.75, 0.25), (0.25, 0.75), (0.75, 0.75)].into_iter().enumerate() {
                    let (mut o, mut way) = ([0f32; 3], [0f32; 3]);
                    (o[a], o[b], o[k], way[k]) = ((i % n[a]) as f32 + u, (i / n[a]) as f32 + v, 0.5, 1.);
                    let mut met = vec![false; n[k]];
                    wide.passes(o, way, n[k] as f32 - 1., |m| { met[(m.t as usize).min(n[k] - 1)] = true; true });
                    for (s, _) in shut.iter_mut().zip(met).filter(|m| m.1) {
                        s[0] += 0.2;
                        s[1] = if j == 0 { 1. } else { s[1] };
                    }
                }
                shut
            }).collect();
            let mut out = vec![[0f32; 2]; all];
            out.par_chunks_mut(w * h).enumerate().for_each(|(z, layer)| for (i, o) in layer.iter_mut().enumerate() {
                let q = [i % w, i / w, z];
                *o = lines[q[a] + n[a] * q[b]][q[k]];
            });
            out
        }).collect();
        // Cells whose middles no surface parts are all air or all solid: asked of one, known of all.
        let inside = Winding::new(tris);
        let step = [1, w, w * h];
        let mut part = vec![u32::MAX; all];
        let (mut air, mut queue): (Vec<bool>, Vec<usize>) = (Vec::new(), Vec::new());
        for first in 0..all {
            if part[first] != u32::MAX {
                continue;
            }
            let own = air.len() as u32;
            let mid = |i: usize| [(i % w) as f32 + 0.5, (i / w % h) as f32 + 0.5, (i / (w * h)) as f32 + 0.5];
            air.push(inside.at(mid(first)).abs() < 0.5);
            part[first] = own;
            queue.push(first);
            while let Some(i) = queue.pop() {
                let q = [i % w, i / w % h, i / (w * h)];
                for k in 0..3 {
                    if q[k] + 1 < n[k] && faces[k][i][1] == 0. && part[i + step[k]] == u32::MAX {
                        part[i + step[k]] = own;
                        queue.push(i + step[k]);
                    }
                    if q[k] > 0 && faces[k][i - step[k]][1] == 0. && part[i - step[k]] == u32::MAX {
                        part[i - step[k]] = own;
                        queue.push(i - step[k]);
                    }
                }
            }
        }
        let is_air = |i: usize| air[part[i] as usize];
        let side = std::array::from_fn(|s| (0..all).into_par_iter().map(|i| {
            let (k, up) = (s / 2, s % 2 == 1);
            let q = [i % w, i / w % h, i / (w * h)][k];
            // A face whose middle is shut is shut: past it is the inside of something, or its other side.
            let face = |i: usize, j: usize| { let f = faces[k][i]; if f[1] > 0. || !is_air(j) { 0. } else { 1. - f[0] } };
            if !is_air(i) {
                0.
            } else if up {
                if q + 1 < n[k] { face(i, i + step[k]) } else { 1. }
            } else if q > 0 { face(i - step[k], i - step[k]) } else { (k != 2 || open) as u32 as f32 }
        }).collect());
        let air: Vec<bool> = (0..all).map(is_air).collect();
        let mut near: Vec<u8> = (0..all).into_par_iter().map(|i| {
            let q = [i % w, i / w % h, i / (w * h)];
            if !air[i] { SOLID } else if (0..3).any(|k| faces[k][i][0] > 0. || q[k] > 0 && faces[k][i - step[k]][0] > 0.) { 0 } else { REACH }
        }).collect();
        // All round it, one way after another.
        for k in 0..3 {
            let from = near.clone();
            let off = |i: usize| if from[i] == SOLID { 0 } else { from[i] };
            near.par_iter_mut().enumerate().filter(|(_, c)| **c != SOLID).for_each(|(i, c)| {
                let q = [i % w, i / w % h, i / (w * h)][k];
                for r in 1..REACH as usize {
                    if q >= r { *c = (*c).min(off(i - r * step[k]).max(r as u8)); }
                    if q + r < n[k] { *c = (*c).min(off(i + r * step[k]).max(r as u8)); }
                }
            });
        }
        let mut gates = vec![Gate::new(n, side, air)];
        while let Some(g) = gates.last().filter(|g| g.n.iter().all(|x| x.is_multiple_of(2) && *x > 4)) {
            gates.push(g.coarser());
        }
        near.iter().for_each(|c| { hash.update(&[*c]); });
        let free = (0..all).into_par_iter().map(|i| match near[i] {
            SOLID => 0.,
            0..=2 => { let most = near[i] as f32 + 1.5; tree.nearest([(i % w) as f32 + 0.5, (i / w % h) as f32 + 0.5, (i / (w * h)) as f32 + 0.5], most).map_or(most, |n| n.0) }
            off => off as f32 - 0.5,
        }).collect();
        let sides = &gates[0].side;
        let clear = (0..all).into_par_iter().map(|i| {
            let q = [i % w, i / w % h, i / (w * h)];
            (0..3).all(|k| q[k] + 1 < n[k]) && (0..8usize).all(|c| {
                let j = i + (c & 1) + w * (c >> 1 & 1) + w * h * (c >> 2);
                (0..3).all(|k| c >> k & 1 == 1 || sides[k * 2 + 1][j] == 1.)
            })
        }).collect();
        Some(Walls { n, gates, near, free, clear, wide, tree, inside, key: *hash.finalize().as_bytes() })
    }

    #[inline(always)]
    pub(super) fn cell(&self, p: V3) -> usize {
        let i: [usize; 3] = std::array::from_fn(|k| (p[k].max(0.) as usize).min(self.n[k] - 1));
        i[0] + self.n[0] * (i[1] + self.n[1] * i[2])
    }

    /// How far a place is from the middle of its cell.
    #[inline(always)]
    pub(super) fn aside(&self, cell: usize, p: V3) -> f32 {
        let [w, h, _] = self.n;
        len(sub(p, [(cell % w) as f32 + 0.5, (cell / w % h) as f32 + 0.5, (cell / (w * h)) as f32 + 0.5]))
    }

    /// Whether what goes so fast could come to a surface in a step, from so far off the middle of a cell.
    #[inline(always)]
    pub(super) fn meets(&self, cell: usize, aside: f32, v: &Cell) -> bool {
        // A little more than a step, for it does not go straight.
        self.free[cell] < (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt() * 1.2 + aside + 2. * OFF
    }

    /// Whether any of the cells round a place in it has a surface through it.
    #[inline(always)]
    pub(super) fn beside(&self, cell: usize) -> bool {
        matches!(self.near[cell], 0 | 1 | SOLID)
    }

    #[inline(always)]
    pub(super) fn solid(&self, cell: usize) -> bool {
        self.near[cell] == SOLID
    }

    /// What the air holds at a place near a surface: no cell past the surface has its say, but the one on this side
    /// of it with what goes against the surface turned back, so that at the surface nothing does.
    #[inline]
    pub(super) fn look(&self, v: &[Cell], p: V3) -> Cell {
        let n = self.n;
        let q: V3 = std::array::from_fn(|k| (p[k] - 0.5).clamp(0., n[k] as f32 - 1.001));
        let i = q.map(|x| x as usize);
        let f: V3 = std::array::from_fn(|k| q[k] - i[k] as f32);
        let step = [1, n[0], n[0] * n[1]];
        let first = i[0] + step[1] * i[1] + step[2] * i[2];
        if self.clear[first] {
            return super::flow::Look::new(v, n).at4(F4::of(&[p[0], p[1], p[2], 0.])).to();
        }
        // From the nearest of the eight that is air to each of them, a way after another.
        let (mut home, mut most) = ([0usize; 3], 0f32);
        for c in 0..8usize {
            let d = [c & 1, c >> 1 & 1, c >> 2];
            let much = (0..3).map(|k| if d[k] == 1 { f[k] } else { 1. - f[k] }).product::<f32>() + 1e-6;
            if much > most && !self.solid(first + d[0] + step[1] * d[1] + step[2] * d[2]) {
                (home, most) = (d, much);
            }
        }
        if most == 0. {
            return [0.; 4];
        }
        let sides = &self.gates[0].side;
        let mut out = F4::all(0.);
        for c in 0..8usize {
            let d = [c & 1, c >> 1 & 1, c >> 2];
            let much = (0..3).map(|k| if d[k] == 1 { f[k] } else { 1. - f[k] }).product::<f32>();
            let (mut at, mut turned) = (first + home[0] + step[1] * home[1] + step[2] * home[2], [1f32; 4]);
            for k in 0..3 {
                if d[k] != home[k] {
                    let up = d[k] == 1;
                    if sides[k * 2 + up as usize][at] > 0. {
                        at = if up { at + step[k] } else { at - step[k] };
                    } else {
                        turned[k] = -1.;
                    }
                }
            }
            out = out.add(F4::of(&v[at]).mul(F4::of(&turned)).mul(F4::all(much)));
        }
        out.to()
    }

    /// As far from `a` to `b` as nothing stands in the way.
    #[inline]
    pub(super) fn until(&self, a: V3, b: V3) -> V3 {
        let to = sub(b, a);
        let far = len(to);
        if far < 1e-6 {
            return a;
        }
        let d = mul(to, 1. / far);
        match self.wide.first(a, d, far + OFF, |_| true) {
            Some(m) => add(a, mul(d, (m.t - OFF).max(0.).min(far))),
            None => b,
        }
    }

    /// From `a` towards `b`, and along what it meets.
    #[inline]
    pub(super) fn along(&self, a: V3, b: V3) -> V3 {
        let (mut a, mut b) = (a, b);
        for _ in 0..3 {
            let to = sub(b, a);
            let far = len(to);
            if far < 1e-5 {
                return a;
            }
            let d = mul(to, 1. / far);
            let Some(m) = self.wide.first(a, d, far + OFF, |_| true) else { return b };
            let [p, q, r] = self.tree.triangles()[m.tri as usize];
            let n = unit(cross(sub(q, p), sub(r, p)));
            let n = if dot(n, d) > 0. { mul(n, -1.) } else { n };
            // So near that it is as far off as is kept, along the surface's own way.
            let back = (OFF / -dot(n, d).min(-0.05)).min(m.t);
            let hit = add(a, mul(d, m.t - back));
            let left = sub(b, hit);
            (a, b) = (hit, add(hit, sub(left, mul(n, dot(left, n).min(0.)))));
        }
        a
    }

    /// Whether a place is in a solid: as the middle of its cell is, unless a surface goes between the two.
    fn within(&self, p: V3) -> bool {
        let c = self.cell(p);
        if !self.beside(c) {
            return false;
        }
        let mid = [(c % self.n[0]) as f32 + 0.5, (c / self.n[0] % self.n[1]) as f32 + 0.5, (c / (self.n[0] * self.n[1])) as f32 + 0.5];
        let far = len(sub(p, mid));
        let clear = far < 1e-6 || self.wide.passes(mid, mul(sub(p, mid), 1. / far), far, |_| false);
        if clear { self.solid(c) } else { self.inside.at(p).abs() > 0.5 }
    }

    /// Out of what has come to be where a point is.
    pub(super) fn out(&self, p: V3) -> V3 {
        if !self.within(p) {
            return p;
        }
        match self.tree.nearest(p, 1e3) {
            Some((far, q, _)) if far > 1e-6 => add(q, mul(sub(q, p), OFF / far)),
            _ => p,
        }
    }

    /// Where air is above a place, a little off everything; nothing when none is up to the box's top.
    pub(super) fn free(&self, p: V3, least: f32) -> Option<V3> {
        let mut at = p;
        while at[2] < self.n[2] as f32 - 2. {
            if self.tree.nearest(at, least).is_none() && !self.within(at) {
                return Some(at);
            }
            at[2] += 0.1;
        }
        None
    }

    /// Which cells are against what goes about: how fast that goes, in cells a step, and how much of its speed the air
    /// there takes on. `was` and `now`: the same triangles, so many steps apart.
    pub(super) fn dragged(&self, was: &[[V3; 3]], now: &[[V3; 3]], steps: f32) -> Vec<(u32, V3, f32)> {
        let [w, h, d] = self.n;
        // No faster than what the air may do in a step.
        const FAST: f32 = 4.;
        let mut all = vec![[0f32; 4]; w * h * d];
        for (a, b) in was.iter().zip(now).filter(|t| near(self.n, t.1)) {
            let by: [V3; 3] = std::array::from_fn(|k| { let v = mul(sub(b[k], a[k]), 1. / steps.max(1.)); let l = len(v); if l > FAST { mul(v, FAST / l) } else { v } });
            let long = (0..3).map(|k| len(sub(b[k], b[(k + 1) % 3]))).fold(0f32, f32::max);
            let n = ((long / 0.7).ceil() as usize).clamp(1, 96);
            let much = len(cross(sub(b[1], b[0]), sub(b[2], b[0]))).max(1e-9) / (n * n) as f32;
            for i in 0..n {
                for j in 0..n - i {
                    let (u, v) = ((i as f32 + 0.33) / n as f32, (j as f32 + 0.33) / n as f32);
                    let mix = |c: &[V3; 3]| -> V3 { std::array::from_fn(|k| c[0][k] * (1. - u - v) + c[1][k] * u + c[2][k] * v) };
                    let p = mix(b);
                    if (0..3).any(|k| !(p[k] >= 0. && p[k] < self.n[k] as f32)) { continue }
                    let v = mix(&by);
                    let c = &mut all[self.cell(p)];
                    (0..3).for_each(|k| c[k] += v[k] * much);
                    c[3] += much;
                }
            }
        }
        let step = [1, w, w * h];
        let own = |i: usize| (all[i][3] > 0.).then(|| -> V3 { std::array::from_fn(|k| all[i][k] / all[i][3]) });
        (0..all.len()).filter_map(|i| {
            if self.solid(i) { return None }
            // What it touches it drags; what is beside that, less.
            let (v, much) = match own(i) {
                Some(v) => (v, 0.6),
                None => {
                    let q = [i % w, i / w % h, i / (w * h)];
                    let mut some = (0..3).flat_map(|k| [(q[k] > 0).then(|| i - step[k]), (q[k] + 1 < self.n[k]).then(|| i + step[k])]).flatten().filter_map(own);
                    let first = some.next()?;
                    let (sum, n) = some.fold((first, 1.), |(a, n), v| (add(a, v), n + 1.));
                    (mul(sum, 1. / n), 0.3)
                }
            };
            (len(v) > 1e-3).then_some((i as u32, v, much))
        }).collect()
    }

    pub fn bytes(&self) -> usize {
        self.gates.iter().map(|g| g.over.len() * 30).sum::<usize>() + self.near.len() * 6 + self.wide.bytes() * 2 + self.inside.bytes()
    }
}

impl Gate {
    fn new(n: [usize; 3], side: [Vec<f32>; 6], air: Vec<bool>) -> Gate {
        let over = (0..air.len()).into_par_iter().map(|i| { let all: f32 = side.iter().map(|s| s[i]).sum(); if all > 1e-3 { 1. / all } else { 0. } }).collect();
        let plain = (0..n[1] * n[2]).into_par_iter().map(|r| side.iter().all(|s| s[r * n[0]..(r + 1) * n[0]].iter().all(|x| *x == 1.))).collect();
        Gate { n, side, over, air, plain }
    }

    /// Cells of two a side: a face is as open as the four in it are.
    fn coarser(&self) -> Gate {
        let n = self.n.map(|x| x / 2);
        let [w, h, _] = self.n;
        let all = n[0] * n[1] * n[2];
        let fine = |i: usize, c: usize| (i % n[0] * 2 + (c & 1)) + w * ((i / n[0] % n[1] * 2 + (c >> 1 & 1)) + h * (i / (n[0] * n[1]) * 2 + (c >> 2)));
        let side = std::array::from_fn(|s| (0..all).into_par_iter().map(|i| (0..8).filter(|c| c >> (s / 2) & 1 == s % 2).map(|c| self.side[s][fine(i, c)]).sum::<f32>() * 0.25).collect());
        let air = (0..all).map(|i| (0..8).any(|c| self.air[fine(i, c)])).collect();
        Gate::new(n, side, air)
    }

    /// The cell a step along a way, if what is between is open at all: what is asked for past a wall is asked of this side.
    #[inline(always)]
    pub(super) fn next(&self, i: usize, k: usize, up: bool) -> usize {
        let step = [1, self.n[0], self.n[0] * self.n[1]][k];
        if self.side[k * 2 + up as usize][i] > 0. { if up { i + step } else { i - step } } else { i }
    }
}

#[cfg(test)]
pub(super) mod tests {
    use super::*;

    /// A box from `lo` to `hi`, in cells.
    pub fn block(lo: V3, hi: V3) -> Vec<[V3; 3]> {
        let c = |i: usize| -> V3 { std::array::from_fn(|k| if i >> k & 1 == 1 { hi[k] } else { lo[k] }) };
        [[0, 2, 1], [1, 2, 3], [4, 5, 6], [5, 7, 6], [0, 1, 4], [1, 5, 4], [2, 6, 3], [3, 6, 7], [0, 4, 2], [2, 4, 6], [1, 3, 5], [3, 7, 5]].iter().map(|t| t.map(c)).collect()
    }

    #[test]
    fn what_is_in_the_way_is_known() {
        let n = [16, 16, 32];
        assert!(Walls::new(n, true, block([20., 0., 0.], [30., 9., 9.])).is_none(), "outside the box");
        let w = Walls::new(n, true, block([4., 4., 8.], [12., 12., 14.])).unwrap();
        let at = |x: f32, y: f32, z: f32| w.cell([x, y, z]);
        assert!(w.solid(at(8., 8., 10.)) && !w.solid(at(8., 8., 16.)) && !w.solid(at(1., 8., 10.)) && !w.beside(at(8., 8., 20.)) && w.beside(at(8., 8., 15.)));
        assert_eq!(w.near.iter().filter(|c| **c == SOLID).count(), 8 * 8 * 6);
        // Goes up under it, and along it.
        let p = w.along([8., 8., 6.], [9., 8., 9.]);
        assert!(p[2] < 8. && p[2] > 7.8 && (p[0] - 9.).abs() < 0.1, "{p:?}");
        assert_eq!(w.along([1., 1., 6.], [1., 1., 9.]), [1., 1., 9.]);
        let p = w.out([8., 8., 8.3]);
        assert!(p[2] < 8. && p[2] > 7.9, "{p:?}");
        assert!((w.free([8., 8., 10.], 0.3).unwrap()[2] - 14.3).abs() < 0.11);
        // A sheet thinner than a cell keeps its two sides apart, though both are air.
        let sheet = |z: f32| vec![[[-9f32, -9., z], [40., -9., z], [-9., 40., z]]];
        let s = Walls::new(n, true, sheet(8.6)).unwrap();
        assert!(!s.solid(s.cell([5., 5., 8.2])) && s.gates[0].side[5][s.cell([5.5, 5.5, 8.5])] == 0. && s.gates[0].side[4][s.cell([5.5, 5.5, 9.5])] == 0.);
        let v: Vec<Cell> = (0..n.iter().product()).map(|i| if i / 256 <= 8 { [0.3, 0., 1., 1.] } else { [0., 0., 9., 5.] }).collect();
        let l = s.look(&v, [5.5, 5.5, 9.]);
        assert!(l[2].abs() < 1e-5 && (l[0] - 0.3).abs() < 1e-5 && (l[3] - 1.).abs() < 1e-5, "{l:?}");
        // A box's coarser cells are as open as those in them.
        assert!(w.gates.len() == 3 && !w.gates[1].air[4 + 8 * (4 + 8 * 5)]);
    }
}

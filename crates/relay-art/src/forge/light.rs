//! Hard things for a game: few triangles that keep to within a hair of the whole make of a thing, which is baked into
//! their pictures. A sheet of metal is drawn again by the rows and columns its shape needs, with a plain bead for its
//! rolled edge; all else has the triangles taken away that nobody would miss.

use super::sheet::{At, Sheet};
use crate::recipe::{FigureRecipe, Shape};
use relay_mesh::math::{add, dot, len, mul, sub, V3};
use relay_mesh::Mesh;

/// How far the few triangles may lie from the whole, metres: what a bow of that size hides in a normal map.
pub const OFF: f32 = 0.0005;

/// Whether a figure is made so: one with pictures to bake into, unless it asks for all of it.
pub fn wanted(r: &FigureRecipe) -> bool { r.texture.is_some() && !r.done.as_ref().is_some_and(|d| d.full) }

/// Whether a shape is one that is thinned: what `forge` makes, wherever it was moved to.
pub fn is(s: &Shape) -> bool { super::of(s).is_some() }

/// The same mesh by as few triangles as stay within `off`. Points stay points it had, with all they wear.
pub fn fewer(m: &Mesh, off: f32) -> Mesh {
    match crate::solid::fewer(m, 0, off) { Ok(l) if l.faces() > 0 => l.compact(), _ => m.clone() }
}

/// How far a point is from a line between two.
fn from_line(p: V3, a: V3, b: V3) -> f32 {
    let (d, e) = (sub(b, a), sub(p, a));
    let t = (dot(d, e) / dot(d, d).max(1e-20)).clamp(0., 1.);
    len(sub(p, add(a, mul(d, t))))
}

/// Which of `n` lines of points are needed: between two that stay, every other lies within `off` of straight.
/// `at`: point `k` along the lines' other way, of line `i`.
fn needed(n: usize, m: usize, off: f32, at: &dyn Fn(usize, usize) -> V3, stays: &dyn Fn(usize) -> bool) -> Vec<usize> {
    let mut out = vec![0];
    let mut a = 0;
    while a + 1 < n {
        let mut b = a + 1;
        while b + 1 < n && !stays(b) && (0..m).all(|k| (a + 1..=b).all(|i| from_line(at(i, k), at(a, k), at(b + 1, k)) <= off)) { b += 1 }
        out.push(b);
        a = b;
    }
    out
}

impl<'a> Sheet<'a> {
    /// The same sheet for a game, over a `surface` without its small steps.
    pub fn light(&self, surface: &'a (dyn Fn(f32, f32) -> (V3, f32) + Sync), off: f32) -> Sheet<'a> {
        use rayon::prelude::*;
        let (w, h) = (self.across.len(), self.down.len());
        let at: Vec<V3> = (0..w * h).into_par_iter().with_min_len(256).map(|k| surface(self.across[k % w], self.down[k / w]).0).collect();
        // Its middle stays: what is laid out goes from there to both sides.
        let mid = (0..w).min_by(|a, b| self.across[*a].abs().total_cmp(&self.across[*b].abs())).unwrap_or(0);
        let columns = needed(w, h, off * 0.5, &|i, k| at[k * w + i], &|i| i == mid);
        let rows = needed(h, columns.len(), off * 0.5, &|j, k| at[j * w + columns[k]], &|_| false);
        let half = |l: &Vec<At>| if l.len() > 9 { l.iter().step_by(2).copied().collect() } else { l.clone() };
        Sheet {
            surface, across: columns.iter().map(|i| self.across[*i]).collect(), down: rows.iter().map(|j| self.down[*j]).collect(),
            holes: self.holes.iter().map(half).collect(), rivets: self.rivets.clone(), plain: true, ..*self
        }
    }
}

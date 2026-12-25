//! How the feathers of a body lie on it: two numbers all over its skin that run without a fold, one
//! from the beak to the tail and one from the middle of its back to the middle of its belly. Both
//! are as a stretched sheet settles between its edges, so rows laid by them are as wide as the body
//! is there: fine on the head and ever larger toward the breast, with no line between.

use relay_mesh::math::{cross, dot, len, sub, V3};

pub struct Lies {
    /// 0 at the tail, 1 at the beak.
    pub along: Vec<f32>,
    /// 0 down the back, 1 down the belly.
    pub round: Vec<f32>,
    /// How many times as long as from back to belly it is from tail to beak, as those numbers have it.
    pub long: f32,
}

/// Each edge of a mesh with how strongly it holds its ends to one another.
fn springs(at: &[V3], tris: &[[u32; 3]]) -> Vec<Vec<(u32, f64)>> {
    let mut out: Vec<Vec<(u32, f64)>> = vec![Vec::new(); at.len()];
    for t in tris {
        for k in 0..3 {
            let [a, b, c] = [t[k], t[(k + 1) % 3], t[(k + 2) % 3]];
            let (u, v) = (sub(at[a as usize], at[c as usize]), sub(at[b as usize], at[c as usize]));
            // By the angle over against it.
            let w = (0.5 * dot(u, v) / len(cross(u, v)).max(1e-12)).clamp(0.02, 20.) as f64;
            for (x, y) in [(a, b), (b, a)] {
                match out[x as usize].iter_mut().find(|e| e.0 == y) { Some(e) => e.1 += w, None => out[x as usize].push((y, w)) }
            }
        }
    }
    out
}

/// Settled between the points that are held at a number.
fn settle(by: &[Vec<(u32, f64)>], held: &[Option<f64>]) -> Vec<f64> {
    let mut x: Vec<f64> = held.iter().map(|h| h.unwrap_or(0.5)).collect();
    for _ in 0..3000 {
        let mut most = 0f64;
        for v in 0..x.len() {
            if held[v].is_some() || by[v].is_empty() { continue }
            let (s, w) = by[v].iter().fold((0., 0.), |a, e| (a.0 + e.1 * x[e.0 as usize], a.1 + e.1));
            let step = 1.85 * (s / w - x[v]);
            x[v] += step;
            most = most.max(step.abs());
        }
        if most < 1e-6 { break }
    }
    x.iter_mut().for_each(|x| *x = x.clamp(0., 1.));
    x
}

/// `ends`: 0 at its tail and 1 at its beak, where a point is of either; `rim`: 0 on its back and 1 on its belly, on the middle line.
pub fn over(at: &[V3], tris: &[[u32; 3]], ends: &dyn Fn(V3) -> Option<f64>, rim: &dyn Fn(V3) -> Option<f64>) -> Lies {
    let by = springs(at, tris);
    let of = |held: &dyn Fn(V3) -> Option<f64>| settle(&by, &at.iter().map(|p| held(*p)).collect::<Vec<_>>());
    let (a, r) = (of(ends), of(rim));
    let pull = |x: &[f64]| by.iter().enumerate().flat_map(|(v, e)| e.iter().map(move |e| (v, e))).map(|(v, e)| e.1 * (x[v] - x[e.0 as usize]).powi(2)).sum::<f64>().max(1e-9);
    Lies { long: (pull(&r) / pull(&a)).sqrt() as f32, along: a.iter().map(|x| *x as f32).collect(), round: r.iter().map(|x| *x as f32).collect() }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// On a flat sheet twice as long as wide the numbers run evenly over it.
    #[test]
    fn they_run_evenly_over_a_sheet() {
        let n = 9u32;
        let at: Vec<V3> = (0..n * n).map(|i| [(i % n) as f32 / 8., (i / n) as f32 / 4., 0.]).collect();
        let tris: Vec<[u32; 3]> = (0..n - 1).flat_map(|y| (0..n - 1).flat_map(move |x| { let a = y * n + x; [[a, a + 1, a + n + 1], [a, a + n + 1, a + n]] })).collect();
        let ends = |a: f32, z: f32| if a < 1e-5 { Some(0.) } else if a > z - 1e-5 { Some(1.) } else { None };
        let l = over(&at, &tris, &|p| ends(p[1], 2.), &|p| ends(p[0], 1.));
        assert!((l.long - 2.).abs() < 0.05, "{}", l.long);
        for (p, (a, r)) in at.iter().zip(l.along.iter().zip(&l.round)) { assert!((p[1] / 2. - a).abs() < 0.01 && (p[0] - r).abs() < 0.01, "{p:?} {a} {r}") }
    }
}

//! What is hard on a beast and has no skin: teeth, claws, horns. Each is a tube along a line, thin at its end.

use super::head::Head;
use crate::rig::human::field::Field;
use crate::rig::human::skin::Skin;
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

/// A tube along `line`, closed at both ends: at each place so wide to the side and so thick toward `over`.
pub fn tube(line: &[V3], r: &[[f32; 2]], over: V3, sides: usize) -> Skin {
    let mut s = Skin::default();
    let last = line.len() - 1;
    let n = sides as u32;
    for (i, p) in line.iter().enumerate() {
        let along = unit(sub(line[(i + 1).min(last)], line[i.saturating_sub(1)]));
        let up = unit(sub(over, mul(along, dot(over, along))));
        let out = cross(up, along);
        for k in 0..sides {
            let (sn, cs) = (k as f32 / sides as f32 * std::f32::consts::TAU).sin_cos();
            s.at.push(add(*p, add(mul(out, cs * r[i][0]), mul(up, sn * r[i][1]))));
        }
    }
    for i in 0..last as u32 {
        for k in 0..n {
            let (a, b, c, d) = (i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k);
            s.tris.extend([[a, b, c], [a, c, d]]);
        }
    }
    let (a, b) = (s.at.len() as u32, s.at.len() as u32 + 1);
    s.at.extend([line[0], line[last]]);
    for k in 0..n {
        s.tris.push([a, (k + 1) % n, k]);
        s.tris.push([b, last as u32 * n + k, last as u32 * n + (k + 1) % n]);
    }
    s
}

/// A tooth, a claw or a horn: from `at` along `way`, bent toward `bend` by that share of its length.
pub fn spike(at: V3, way: V3, bend: V3, long: f32, r: [f32; 2], rows: usize, sides: usize) -> Skin {
    let line: Vec<V3> = (0..=rows).map(|i| { let t = i as f32 / rows as f32; add(at, add(mul(way, long * t), mul(bend, long * t * t))) }).collect();
    let r: Vec<[f32; 2]> = (0..=rows).map(|i| { let t = i as f32 / rows as f32; let k = (1. - t.powf(1.6)).max(0.04); [r[0] * k, r[1] * k] }).collect();
    tube(&line, &r, bend, sides)
}

/// The whiskers of the left side: four rows of stiff hairs in the pad of the upper lip, the hindmost the
/// longest, out and back and hanging a little; and for each point the place its hair stands in.
pub fn whiskers(f: &Field, h: &Head, seed: u32, rows: usize) -> (Skin, Vec<V3>) {
    let (mut s, mut roots) = (Skin::default(), Vec::new());
    let (l, whole) = (h.long, h.of.whisk * h.long);
    if whole <= 0. { return (s, roots) }
    // In the swollen pad of the upper lip, well over its edge: finer than a match by far, but never so fine that it is gone.
    let (from, to) = (h.front() - 0.225, h.front() - 0.085);
    let thick = (0.00055 * l).max(0.00016);
    let few = h.of.whisk < 0.3;
    for row in 0..4 {
        // Short ones are few.
        for k in 0..if few { 4 } else { 5 - row / 2 } {
            let own = |i: u32| crate::hide::marks::chance(seed ^ 0x3157, (row * 8 + k) as u32 * 4 + i);
            let on = (k as f32 + 0.35 * (row % 2) as f32) / if few { 3.4 } else { 4. };
            let t = from + (to - from) * on.min(1.);
            let u = h.lips_at(t) + (0.040 + 0.021 * row as f32) * (1. - 0.25 * on) + 0.006 * (own(4) - 0.5);
            let at = f.onto(h.p(h.side(t, u), t, u), 0.003, 0.05);
            let long = whole * (1. - 0.52 * on) * (0.80 + 0.35 * own(0)) * if row == 0 || row == 3 { 0.72 } else { 1. };
            let way = unit(h.way(1., -0.30 - 0.45 * own(1), 0.13 * (row as f32 - 1.5) - 0.04 + 0.20 * (own(2) - 0.5)));
            let bend = h.way(-0.10, -0.34 - 0.10 * own(5), -0.14 - 0.20 * own(3));
            let one = spike(sub(at, mul(way, 0.012 * l)), way, bend, long + 0.012 * l, [thick; 2], rows, 3);
            roots.extend(vec![at; one.at.len()]);
            join(&mut s, one);
        }
    }
    (s, roots)
}

pub fn join(to: &mut Skin, s: Skin) {
    let n = to.at.len() as u32;
    to.at.extend(s.at);
    to.tris.extend(s.tris.into_iter().map(|t| t.map(|v| v + n)));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_tube_is_closed_and_faces_out() {
        let s = spike([0.; 3], [0., 0., -1.], [0., 0.3, 0.], 0.1, [0.02, 0.01], 4, 6);
        assert!(s.rims().is_empty());
        let vol: f32 = s.tris.iter().map(|t| { let [a, b, c] = t.map(|v| s.at[v as usize]); dot(a, cross(b, c)) / 6. }).sum();
        assert!(vol > 1e-6, "{vol}");
    }
}

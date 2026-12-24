//! How a mason would lay a part: rows level all round it, and along each row metres that meet
//! again. A box is turned at its corners, half a brick on from one face to the next; a tower, a
//! well or a dome gets a whole number of bricks a ring. A flat piece's own metres know none of
//! this: every piece of a cut-up model would begin a wall of its own.

use relay_mesh::math::V3;
use relay_mesh::Mesh;

/// Flatter than this and it is a floor.
const FLOOR: f32 = 0.75;
/// How finely the side of a round part is followed.
const STEPS: usize = 256;

#[derive(Debug, Clone)]
pub enum Courses {
    /// Its two level ways, and where it begins and how long it is along each.
    Box { ways: [[f32; 2]; 2], from: [f32; 2], long: [f32; 2] },
    /// Round about an upright axis: how far up the side every height is, and how wide it is there.
    Round { at: [f32; 2], low: f32, step: f32, up: Vec<f32>, wide: Vec<f32> },
}

fn on(p: [f32; 2], w: [f32; 2]) -> f32 {
    p[0] * w[0] + p[1] * w[1]
}

/// Every part's own.
pub fn of(m: &Mesh, count: usize) -> Vec<Courses> {
    let part = m.u32s("part");
    let of = |f: usize| part.map_or(0, |p| p[f] as usize).min(count.max(1) - 1);
    #[derive(Clone)]
    struct Sum { area: f64, at: [f64; 2], four: [f64; 2], out: f64, lo: V3, hi: V3 }
    let mut sums = vec![Sum { area: 0., at: [0.; 2], four: [0.; 2], out: 0., lo: [f32::MAX; 3], hi: [f32::MIN; 3] }; count.max(1)];
    // Which way each face of its sides looks from above.
    let faces: Vec<(f64, f64, [f64; 2])> = (0..m.faces()).map(|f| {
        let (n, v) = (m.face_normal_raw(f), m.face_verts(f));
        let (flat, all) = ((n[0] as f64).hypot(n[1] as f64), (n[0] as f64).hypot(n[1] as f64).hypot(n[2] as f64));
        let mid = [0, 1].map(|k| v.iter().map(|v| m.positions[*v as usize][k] as f64).sum::<f64>() / v.len().max(1) as f64);
        if all > 0. && flat / all > 0.44 { (m.face_area(f) as f64, (n[1] as f64).atan2(n[0] as f64), mid) } else { (0., 0., mid) }
    }).collect();
    for (f, (a, turn, mid)) in faces.iter().enumerate() {
        let s = &mut sums[of(f)];
        s.area += a;
        (0..2).for_each(|k| s.at[k] += a * mid[k]);
        s.four[0] += a * (4. * turn).cos();
        s.four[1] += a * (4. * turn).sin();
        for v in m.face_verts(f) {
            let p = m.positions[*v as usize];
            (0..3).for_each(|k| { s.lo[k] = s.lo[k].min(p[k]); s.hi[k] = s.hi[k].max(p[k]) });
        }
    }
    sums.iter_mut().for_each(|s| s.at = s.at.map(|x| x / s.area.max(1e-12)));
    for (f, (a, turn, mid)) in faces.iter().enumerate() {
        let s = &mut sums[of(f)];
        let d = [mid[0] - s.at[0], mid[1] - s.at[1]];
        s.out += a * ((d[0] * turn.cos() + d[1] * turn.sin()) / d[0].hypot(d[1]).max(1e-9)).abs();
    }
    let round = |s: &Sum| s.area > 0. && s.four[0].hypot(s.four[1]) < 0.4 * s.area && s.out > 0.95 * s.area;
    // How wide the round ones are, height by height.
    let mut rings: Vec<Vec<Option<f64>>> = sums.iter().map(|s| if round(s) { vec![None; STEPS] } else { Vec::new() }).collect();
    let mut boxes: Vec<Courses> = sums.iter().map(|s| {
        let turn = (s.four[1].atan2(s.four[0]) / 4.) as f32;
        // A turn less than half a degree is none.
        let turn = if turn.abs() < 0.009 { 0. } else { turn };
        Courses::Box { ways: [[turn.cos(), turn.sin()], [-turn.sin(), turn.cos()]], from: [f32::MAX; 2], long: [f32::MIN; 2] }
    }).collect();
    for f in 0..m.faces() {
        let k = of(f);
        let s = &sums[k];
        for v in m.face_verts(f) {
            let p = m.positions[*v as usize];
            if let Some(ring) = (!rings[k].is_empty()).then(|| &mut rings[k]) {
                let i = ((p[2] - s.lo[2]) / (s.hi[2] - s.lo[2]).max(1e-6) * STEPS as f32) as usize;
                let r = &mut ring[i.min(STEPS - 1)];
                // The outermost: a lid's points lie at the same height as its rim's.
                *r = Some(r.unwrap_or(0.).max((p[0] as f64 - s.at[0]).hypot(p[1] as f64 - s.at[1])));
            } else if let Courses::Box { ways, from, long } = &mut boxes[k] {
                for i in 0..2 {
                    let x = on([p[0], p[1]], ways[i]);
                    from[i] = from[i].min(x);
                    long[i] = long[i].max(x);
                }
            }
        }
    }
    sums.iter().zip(rings).zip(boxes).map(|((s, ring), b)| {
        if ring.is_empty() {
            return match b { Courses::Box { ways, from, long } => Courses::Box { ways, from, long: [0, 1].map(|i| (long[i] - from[i]).max(1e-6)) }, b => b };
        }
        // Heights with no point of the mesh lie between those that have one.
        let known: Vec<(usize, f64)> = ring.iter().enumerate().filter_map(|(i, r)| r.map(|r| (i, r))).collect();
        let wide: Vec<f64> = (0..STEPS).map(|i| match known.binary_search_by_key(&i, |k| k.0) {
            Ok(k) => known[k].1,
            Err(k) => match (k.checked_sub(1).and_then(|k| known.get(k)), known.get(k)) {
                (Some(a), Some(b)) => a.1 + (b.1 - a.1) * (i - a.0) as f64 / (b.0 - a.0) as f64,
                (Some(a), None) | (None, Some(a)) => a.1,
                _ => 1.,
            },
        }).collect();
        let step = (((s.hi[2] - s.lo[2]) as f64) / STEPS as f64).max(1e-9);
        let mut up = vec![0f32; STEPS];
        let mut long = 0.;
        for i in 1..STEPS {
            long += step.hypot(wide[i] - wide[i - 1]);
            up[i] = long as f32;
        }
        Courses::Round { at: s.at.map(|x| x as f32), low: s.lo[2], step: step as f32, up, wide: wide.iter().map(|x| *x as f32).collect() }
    }).collect()
}

impl Courses {
    /// Metres along a row and up the rows here, for bricks `long` by `high`; the first stretched a
    /// little so that a whole number go round, or half ones between two corners.
    pub fn at(&self, p: V3, n: V3, long: f32, high: f32) -> [f32; 2] {
        match self {
            Courses::Box { ways, from, long: all } => {
                let q = [0, 1].map(|i| on([p[0], p[1]], ways[i]) - from[i]);
                let fit = |i: usize| { let halves = (all[i] / long * 2.).round(); if halves < 2. { 1. } else { halves * long / 2. / all[i] } };
                if n[2].abs() > FLOOR {
                    let i = usize::from(all[1] > all[0]);
                    return [q[i] * fit(i), q[1 - i]];
                }
                let i = usize::from(on([n[0], n[1]], ways[0]).abs() > on([n[0], n[1]], ways[1]).abs());
                [q[i] * fit(i) + if i == 1 { long / 2. } else { 0. }, p[2]]
            }
            Courses::Round { at, low, step, up, wide } => {
                let d = [p[0] - at[0], p[1] - at[1]];
                let r = d[0].hypot(d[1]);
                let i = ((p[2] - low) / step - 0.5).clamp(0., (STEPS - 1) as f32);
                let (k, t) = ((i as usize).min(STEPS - 2), i - (i as usize).min(STEPS - 2) as f32);
                let between = |v: &[f32]| v[k] + (v[k + 1] - v[k]) * t;
                // A flat top is laid in rings from its rim.
                let v = if n[2].abs() > 0.97 { up[k] + (wide.iter().copied().fold(0., f32::max) - r).max(0.) } else { between(up) + low };
                // As wide as the row's middle is, all through the row.
                let row = ((v / high).floor() + 0.5) * high - if n[2].abs() > 0.97 { 0. } else { *low };
                let round = if n[2].abs() > 0.97 { (r + v - ((v / high).floor() + 0.5) * high).max(high / 2.) } else { let j = up.partition_point(|u| *u < row).min(STEPS - 1); wide[j] };
                let turn = d[1].atan2(d[0]) / std::f32::consts::TAU + 0.5;
                [turn * (std::f32::consts::TAU * round / long).round().max(3.) * long, v]
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::recipe::Shape;

    fn laid(shape: Shape) -> Courses {
        let m = crate::shapes::shape_mesh(&shape, &crate::solid::Files::default()).unwrap();
        of(&m, 1).remove(0)
    }

    /// Where in its brick a place is, along the row.
    fn along(c: &Courses, p: V3, n: V3) -> f32 {
        (c.at(p, n, 0.22, 0.075)[0] / 0.22).rem_euclid(1.)
    }

    #[test]
    fn a_wall_turns_its_corners_half_a_brick_on() {
        let c = laid(Shape::Box { size: [3.13, 1.94, 2.2], bev: 0., seg: 1 });
        assert!(matches!(c, Courses::Box { .. }));
        for (x, y) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] {
            let p = [x * 3.13 / 2., y * 1.94 / 2., 0.4];
            let (a, b) = (along(&c, p, [x, 0., 0.]), along(&c, p, [0., y, 0.]));
            // Both faces begin at the edge with a whole brick or a half one, and never both the same.
            for t in [a, b] { assert!([0., 0.5, 1.].iter().any(|k| (t - k).abs() < 1e-3), "{t} at {p:?}") }
            assert!(((a - b).abs() - 0.5).abs() < 2e-3, "{a} beside {b} at {p:?}");
        }
        // Its rows are level and go on from part to part.
        assert_eq!(c.at([1., -0.97, 0.63], [0., -1., 0.], 0.22, 0.075)[1], 0.63);
    }

    #[test]
    fn a_tower_and_a_dome_have_whole_bricks_in_every_row() {
        let ball: Vec<[f64; 2]> = (0..=24).map(|i| { let a = std::f64::consts::PI * (i as f64 / 24. - 0.5); [a.cos(), a.sin()] }).collect();
        for prof in [vec![[0., 0.], [1.3, 0.], [1.3, 3.], [0., 3.]], ball] {
            let c = laid(Shape::Lathe { prof, seg: 64, rim: Vec::new(), inside: false });
            let Courses::Round { wide, .. } = &c else { panic!("it is round") };
            let tower = wide[128] > 1.1;
            assert!((wide[128] - if tower { 1.3 } else { 1. }).abs() < 0.02, "{}", wide[128]);
            for z in [0.2f32, 0.5, 0.7] {
                let r = if tower { 1.3 } else { (1. - z * z).sqrt() };
                let n = if tower { 0. } else { z };
                // Where the row's two ends meet.
                let at = |y: f32| c.at([-r, y, z], [-(1. - n * n).sqrt(), 0., n], 0.22, 0.075);
                let (a, b) = (at(1e-5), at(-1e-5));
                let bricks = (a[0] - b[0]) / 0.22;
                assert!((bricks - bricks.round()).abs() < 1e-2 && bricks > 10., "{bricks} at {z}");
                // As long as they are asked to be, within a brick a ring.
                assert!((std::f32::consts::TAU * r / bricks / 0.22 - 1.).abs() < 0.12, "{bricks} round {r}");
                assert!((a[1] - b[1]).abs() < 1e-4);
            }
        }
    }
}

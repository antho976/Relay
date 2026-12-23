//! What stands with a model and is no part of it: a person beside it for its size, and its bones
//! drawn over it.

use crate::{add, cross, mul, sub, unit, V3};

/// Corners with the way each faces, and triangles.
type Solid = (Vec<(V3, V3)>, Vec<[u32; 3]>);

/// A person 1.75 m tall who stands at the origin, looking along z: enough to read a size by.
pub(super) fn person() -> Solid {
    let mut out: Solid = (Vec::new(), Vec::new());
    limb(&mut out, [0., 1.605, 0.01], [0., 1.665, 0.012], 0.074, 0.082, 1.12);
    limb(&mut out, [0., 1.40, -0.005], [0., 1.56, 0.], 0.056, 0.05, 1.);
    limb(&mut out, [0., 1.13, 0.], [0., 1.33, 0.], 0.135, 0.158, 0.66);
    limb(&mut out, [0., 0.95, 0.], [0., 1.13, 0.], 0.152, 0.132, 0.72);
    limb(&mut out, [-0.15, 1.385, 0.], [0.15, 1.385, 0.], 0.062, 0.062, 1.);
    for side in [-1., 1.] {
        limb(&mut out, [0.192 * side, 1.375, 0.], [0.235 * side, 1.10, -0.012], 0.052, 0.04, 1.);
        limb(&mut out, [0.235 * side, 1.10, -0.012], [0.255 * side, 0.86, 0.025], 0.041, 0.027, 1.);
        limb(&mut out, [0.257 * side, 0.82, 0.032], [0.262 * side, 0.735, 0.045], 0.031, 0.024, 1.3);
        limb(&mut out, [0.083 * side, 0.90, 0.], [0.094 * side, 0.50, 0.006], 0.086, 0.056, 1.);
        limb(&mut out, [0.094 * side, 0.50, 0.006], [0.10 * side, 0.09, -0.018], 0.056, 0.036, 1.);
        limb(&mut out, [0.102 * side, 0.042, -0.035], [0.112 * side, 0.034, 0.125], 0.041, 0.033, 1.);
    }
    out
}

/// A rod with round ends from `a` to `b`, as thick at each as it says, and `deep` times that
/// front to back.
fn limb(out: &mut Solid, a: V3, b: V3, thick: f32, then: f32, deep: f32) {
    const ROUND: usize = 16;
    const CAP: usize = 5;
    let way = unit(sub(b, a));
    let side = unit(cross(if way[1].abs() > 0.5 { [0., 0., 1.] } else { [0., 1., 0.] }, way));
    let over = cross(way, side);
    let from = out.0.len() as u32;
    let rows = CAP * 2;
    for row in 0..rows {
        // Half a ball at each end, the rod between them.
        let end = row >= CAP;
        let angle = std::f32::consts::FRAC_PI_2 * if end { (row - CAP) as f32 / (CAP - 1) as f32 } else { row as f32 / (CAP - 1) as f32 - 1. };
        let (middle, thick) = if end { (b, then) } else { (a, thick) };
        for i in 0..ROUND {
            let turn = std::f32::consts::TAU * i as f32 / ROUND as f32;
            let n = add(mul(way, angle.sin()), mul(add(mul(side, turn.cos()), mul(over, turn.sin())), angle.cos()));
            let off = mul(n, thick);
            out.0.push((add(middle, [off[0], off[1], off[2] * deep]), unit([n[0], n[1], n[2] / deep])));
        }
    }
    for row in 0..rows as u32 - 1 {
        for i in 0..ROUND as u32 {
            let (next, up) = ((i + 1) % ROUND as u32, ROUND as u32);
            let [p, q, r, s] = [row * up + i, row * up + next, (row + 1) * up + next, (row + 1) * up + i].map(|n| n + from);
            out.1.extend([[p, q, r], [p, r, s]]);
        }
    }
}

/// Where a joint is on a picture, and the joint it hangs on.
pub(super) struct Seen {
    pub at: Option<[f32; 2]>,
    pub parent: Option<usize>,
}

/// Draws bones over a finished picture, each a long diamond from its joint to the next.
pub(super) fn bones(pixels: &mut [u8], wide: usize, high: usize, joints: &[Seen], color: V3) {
    for joint in joints {
        // From the one everything hangs on, at the feet, to the first of the body is no bone.
        let up = joint.parent.map(|up| &joints[up]).filter(|up| up.parent.is_some());
        let (Some(b), Some(a)) = (joint.at, up.and_then(|up| up.at)) else { continue };
        let long = ((b[0] - a[0]).powi(2) + (b[1] - a[1]).powi(2)).sqrt();
        if !(2. ..=20_000.).contains(&long) {
            continue;
        }
        let way = [(b[0] - a[0]) / long, (b[1] - a[1]) / long];
        let half = (long * 0.085).clamp(1.2, 9.);
        let widest = (long * 0.16).min(18.);
        over(pixels, wide, high, [a[0].min(b[0]) - half - 1.5, a[1].min(b[1]) - half - 1.5, a[0].max(b[0]) + half + 1.5, a[1].max(b[1]) + half + 1.5], |x, y| {
            let (along, off) = ((x - a[0]) * way[0] + (y - a[1]) * way[1], ((y - a[1]) * way[0] - (x - a[0]) * way[1]).abs());
            let room = half * if along < widest { along / widest } else { (long - along) / (long - widest) };
            let inside = (room - off + 0.5).clamp(0., 1.);
            // Its edge is drawn stronger than what is in it.
            inside * if room - off < 1.1 { 0.95 } else { 0.42 }
        }, color);
    }
    for joint in joints {
        if let Some([jx, jy]) = joint.at {
            over(pixels, wide, high, [jx - 4., jy - 4., jx + 4., jy + 4.], |x, y| (2.9 - ((x - jx).powi(2) + (y - jy).powi(2)).sqrt()).clamp(0., 1.), [1., 1., 1.]);
        }
    }
}

/// Lays a colour over the places of a box, as much of it as `how` says of each.
fn over(pixels: &mut [u8], wide: usize, high: usize, [left, top, right, foot]: [f32; 4], how: impl Fn(f32, f32) -> f32, color: V3) {
    let edge = |n: f32, side: usize| n.clamp(0., side as f32) as usize;
    let color = [color[2], color[1], color[0]].map(|n| n * 255.);
    for y in edge(top, high)..edge(foot.ceil(), high) {
        for x in edge(left, wide)..edge(right.ceil(), wide) {
            let by = how(x as f32 + 0.5, y as f32 + 0.5);
            if by > 0. {
                for (held, color) in pixels[(y * wide + x) * 4..][..3].iter_mut().zip(color) {
                    *held = (f32::from(*held) + (color - f32::from(*held)) * by + 0.5) as u8;
                }
            }
        }
    }
}

/// The steps of a grid a person reads: 1 cm, 10 cm, 1 m, 10 m; the one that suits this size.
pub(super) fn step(size: f32) -> f32 {
    let steps = [0.001, 0.01, 0.1, 1., 10., 100., 1000.];
    steps.into_iter().rev().find(|step| size / step >= 4.).unwrap_or(0.001)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::dot;

    #[test]
    fn the_person_is_a_persons_height_and_faces_outward() {
        let (at, faces) = person();
        let (low, high) = at.iter().fold((f32::MAX, f32::MIN), |(low, high), (p, _)| (low.min(p[1]), high.max(p[1])));
        assert!((1.72..1.78).contains(&(high - low.min(0.))) && low.abs() < 0.02, "{low} {high}");
        assert!(faces.len() < 6000);
        let out = faces.iter().filter(|f| {
            let [a, b, c] = f.map(|i| at[i as usize]);
            let flat = cross(sub(b.0, a.0), sub(c.0, a.0));
            dot(flat, flat) < 1e-14 || dot(flat, add(a.1, add(b.1, c.1))) > 0.
        }).count();
        assert_eq!(out, faces.len());
    }

    #[test]
    fn a_grid_says_what_a_person_would_measure_by() {
        assert_eq!([0.02, 0.3, 1.8, 6., 80.].map(step), [0.001, 0.01, 0.1, 1., 10.]);
    }
}

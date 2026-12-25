//! Hands laid on the body's own thighs: the palm on whatever is worn there, not over it nor in it, and each
//! finger bent until it touches.

use super::act::{bend, turned_to};
use super::hand::{held_in, mix, ready, Digits, Hand, Side};
use super::math::{inv, qmul, turn, Trs};
use super::moved::plain;
use super::{globals, motion, Figure};
use rayon::prelude::*;
use relay_mesh::math::{add, mul, V3};

/// How near the skin of a palm that rests is to what it rests on, in metres on a grown body.
const NEAR: f32 = 0.0015;

/// Fingers of hands that lie on something flat, each `much` of the way at a frame: as they hang, their ends would be in it.
pub fn flat(f: &Figure, rest: &[Trs], frames: &mut [Vec<Trs>], arms: &[[usize; 3]], much: [Vec<f32>; 2]) {
    let Some(lies) = ready("flat") else { return };
    for (arm, much) in arms.iter().zip(&much) {
        if much.iter().all(|x| *x <= 1e-3) { continue }
        let Ok(h) = Hand::of(f, &f.joints[arm[2]].name, &[]) else { continue };
        if !h.has_fingers() { continue }
        for (p, x) in frames.iter_mut().zip(much).filter(|(_, x)| **x > 1e-3) { h.onto(f, rest, p, &lies, |_| *x) }
    }
}

/// Hands of `frames` put on the thighs under them, each `much` of the way at a frame.
pub fn on_thighs(f: &Figure, rest: &[Trs], frames: &mut [Vec<Trs>], arms: &[[usize; 3]], much: [Vec<f32>; 2]) {
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let find = |n: &str| names.iter().position(|x| x == n);
    let (Some(pelvis), Some(spine)) = (find("pelvis"), find("spine_01")) else { return };
    // All that is below the waist: thighs, and the coat or the skirt over them.
    let owner: Vec<usize> = f.skin.iter().map(|h| h[0].0 as usize).collect();
    let low: Vec<bool> = (0..names.len()).map(|j| j != pelvis && motion::under(f, j, pelvis) && !motion::under(f, j, spine)).collect();
    let faces: Vec<[u32; 3]> = f.mesh.tris().filter(|t| t.iter().all(|v| owner.get(*v as usize).is_some_and(|o| low[*o]))).collect();
    if faces.len() < 20 { return }
    for (arm, much) in arms.iter().zip(&much) {
        let on: Vec<usize> = (0..frames.len()).filter(|i| much[*i] > 0.6).collect();
        if on.is_empty() { continue }
        let Ok(h) = Hand::of(f, &f.joints[arm[2]].name, &[]) else { continue };
        let size = h.k.max(0.05);
        let step = on.len().div_ceil(12);
        let mut looks: Vec<usize> = on.iter().copied().step_by(step).collect();
        if let Some(l) = on.last().filter(|l| !looks.contains(l)) { looks.push(*l) }
        let hangs: Digits = if h.straight() { ready("relaxed").unwrap_or_default() } else { std::array::from_fn(|k| h.digits[k].as_ref().map_or([0.; 5], |d| d.rest)) };
        // The palm's own skin: the roots of fingers are bent out of the way of it after.
        let own: Vec<V3> = h.inside.iter().filter(|i| h.skin[**i].most() == 0).map(|i| h.skin[*i].p).collect();
        let palm: Vec<V3> = own.iter().copied().step_by(own.len().div_ceil(80).max(1)).collect();
        if palm.is_empty() { continue }
        // How far each palm looked at has to go the way it faces, and the skin under it.
        let need: Vec<(usize, f32, Side, Trs)> = looks.par_iter().map(|&i| {
            // Its plates where they are as it sits or kneels so: skirts of lames that swing, a poleyn that goes by half.
            let mut c = super::Clip { fps: 30., frames: vec![frames[i].clone()], ..Default::default() };
            super::harness::drive(f, &mut c);
            let at = f.posed(&c.frames[0], &[]);
            let side = Side::new(faces.iter().map(|t| t.map(|v| at[v as usize])).collect());
            let g = globals(&f.joints, &frames[i])[arm[2]];
            let mut to = Trs { t: g.t, r: qmul(g.r, inv(h.rest.r)), s: [1.; 3] };
            let down = turn(to.r, h.palm);
            let mut all = 0f32;
            for _ in 0..4 {
                let Some(gap) = palm.iter().filter_map(|p| side.far(to.point(*p), 0.25 * size)).min_by(f32::total_cmp) else { break };
                let by = (gap - NEAR * size).clamp(-0.12 * size, 0.12 * size);
                all += by;
                to.t = add(to.t, mul(down, by));
                if by.abs() < 3e-4 * size { break }
            }
            (i, all, side, to)
        }).collect();
        // Each finger from straight to curled, as far as the first that touches: where it lies the longest.
        if h.has_fingers() {
            let (_, _, side, to) = &need[need.len() / 2];
            let mut laid = hangs;
            for k in 0..5 {
                if h.digits[k].is_none() { continue }
                let skin: Vec<usize> = (0..h.skin.len()).filter(|i| { let m = h.skin[*i].most(); m > k * 3 && m <= k * 3 + 3 }).collect();
                let skin: Vec<usize> = skin.iter().copied().step_by(skin.len().div_ceil(60).max(1)).collect();
                let bent = |x: f32| -> Digits {
                    let mut d = hangs;
                    if k == 0 { d[0] = [2. + 26. * x, 2., 8., 6. + 8. * x, 8. + 10. * x] } else { d[k] = [-14. + 58. * x, hangs[k][1] + 2., 8. + 34. * x, 4. + 16. * x, 0.] }
                    held_in(&mut d);
                    d
                };
                const FINE: usize = 14;
                let mut best = bent(0.45);
                for s in 0..=FINE {
                    let d = bent(s as f32 / FINE as f32);
                    let m = h.moves(&d);
                    let gap = skin.iter().filter_map(|i| side.far(to.point(h.point(*i, &m)), 0.25 * size)).fold(f32::MAX, f32::min);
                    if gap < NEAR * size { if s > 0 { best = bent((s as f32 - 0.5) / FINE as f32) } else { best = d } break }
                }
                laid[k] = best[k];
            }
            for (p, x) in frames.iter_mut().zip(much) { h.onto(f, rest, p, &mix(&hangs, &laid, x.clamp(0., 1.)), |_| 1.) }
        }
        for (i, p) in frames.iter_mut().enumerate().filter(|(i, _)| much[*i] > 1e-3) {
            let k = need.partition_point(|n| n.0 <= i);
            let by = if k == 0 { need[0].1 } else if k == need.len() { need[k - 1].1 } else {
                let (a, z) = (&need[k - 1], &need[k]);
                a.1 + (z.1 - a.1) * (i - a.0) as f32 / (z.0 - a.0).max(1) as f32
            };
            let g = globals(&f.joints, p)[arm[2]];
            let down = turn(qmul(g.r, inv(h.rest.r)), h.palm);
            // A thigh past its reach is reached for softly: held straight until it is not, the elbow would snap. By as much as it is there: an arm that hangs straight stays so.
            bend(f, p, *arm, add(g.t, mul(down, by * much[i])), None, 1., 0.06 * much[i].clamp(0., 1.));
            turned_to(f, p, arm[2], g.r, 1.);
        }
    }
}

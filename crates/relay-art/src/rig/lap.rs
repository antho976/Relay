//! Hands laid on the body's own thighs: the palm on whatever is worn there, not over it nor in it, and each
//! finger bent until it touches.

use super::act::{bend, turned_to};
use super::hand::{held_in, mix, ready, Digits, Hand, Side};
use super::math::{inv, qmul, slerp, turn, Trs};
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

/// How much of its way from straight to curled a finger of a grown body goes in a second at the most: its first joint turns by 58 degrees on all of it.
const CURLS: f32 = 3.;

/// Hands of `frames` put on the thighs under them, each `much` of the way at a frame. `fell`: on cloth as it swung, which lies in flaps.
pub fn on_thighs(f: &Figure, rest: &[Trs], frames: &mut [Vec<Trs>], arms: &[[usize; 3]], much: &[Vec<f32>; 2], fell: bool, fps: f32) {
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let find = |n: &str| names.iter().position(|x| x == n);
    let (Some(pelvis), Some(spine)) = (find("pelvis"), find("spine_01")) else { return };
    // All that is below the waist: thighs, and the coat or the skirt over them.
    let owner: Vec<usize> = f.skin.iter().map(|h| h[0].0 as usize).collect();
    let low: Vec<bool> = (0..names.len()).map(|j| j != pelvis && motion::under(f, j, pelvis) && !motion::under(f, j, spine)).collect();
    // What swings from the waist too, but nothing of an arm or of the head.
    let hung = super::swing::added(f);
    let apart: Vec<bool> = names.iter().map(|n| n.starts_with("clavicle") || n.starts_with("neck")).collect();
    let low: Vec<bool> = (0..names.len()).map(|j| low[j] || hung[j] && !(0..names.len()).any(|k| apart[k] && motion::under(f, j, k))).collect();
    let faces: Vec<[u32; 3]> = f.mesh.tris().filter(|t| t.iter().all(|v| owner.get(*v as usize).is_some_and(|o| low[*o]))).collect();
    if faces.len() < 20 { return }
    for (arm, much) in arms.iter().zip(much) {
        let on: Vec<usize> = (0..frames.len()).filter(|i| much[*i] > 0.6).collect();
        if on.is_empty() { continue }
        let Ok(h) = Hand::of(f, &f.joints[arm[2]].name, &[]) else { continue };
        let size = h.k.max(0.05);
        let off = |side: &Side, p: V3, down: V3| if fell { side.over(p, down, 0.05 * size, 0.25 * size) } else { side.far(p, 0.25 * size) };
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
                let Some(gap) = palm.iter().filter_map(|p| off(&side, to.point(*p), down)).min_by(f32::total_cmp) else { break };
                let by = (gap - NEAR * size).clamp(-0.12 * size, 0.12 * size);
                all += by;
                to.t = add(to.t, mul(down, by));
                if by.abs() < 3e-4 * size { break }
            }
            (i, all, side, to)
        }).collect();
        // Each finger from straight to curled, as far as the first that touches, at each of these: the lap turns under it as the trunk goes.
        if h.has_fingers() {
            let skins: Vec<Vec<usize>> = (0..5).map(|k| {
                let skin: Vec<usize> = (0..h.skin.len()).filter(|i| { let m = h.skin[*i].most(); m > k * 3 && m <= k * 3 + 3 }).collect();
                skin.iter().copied().step_by(skin.len().div_ceil(60).max(1)).collect()
            }).collect();
            let bent = |k: usize, x: f32| -> Digits {
                let mut d = hangs;
                if k == 0 { d[0] = [2. + 26. * x, 2., 8., 6. + 8. * x, 8. + 10. * x] } else { d[k] = [-14. + 58. * x, hangs[k][1] + 2., 8. + 34. * x, 4. + 16. * x, 0.] }
                held_in(&mut d);
                d
            };
            let mut curl: Vec<[f32; 5]> = need.par_iter().map(|(_, _, side, to)| {
                let mut curl = [0.; 5];
                for k in (0..5).filter(|k| h.digits[*k].is_some()) {
                    let clear = |x: f32| {
                        let m = h.moves(&bent(k, x));
                        skins[k].iter().filter_map(|i| off(side, to.point(h.point(*i, &m)), turn(to.r, h.palm))).fold(f32::MAX, f32::min) >= NEAR * size
                    };
                    const FINE: usize = 14;
                    curl[k] = match (0..=FINE).find(|s| !clear(*s as f32 / FINE as f32)) {
                        None => 0.45,
                        Some(0) => 0.,
                        Some(s) => { let (mut a, mut z) = ((s - 1) as f32 / FINE as f32, s as f32 / FINE as f32); for _ in 0..4 { let m = (a + z) / 2.; if clear(m) { a = m } else { z = m } } a }
                    };
                }
                curl
            }).collect();
            // One at the edge of a thigh touches it at one look and nothing at the next: it begins to straighten before it has to, and is never in it.
            let mut near = |a: usize, b: usize| { let far = CURLS / (fps * size.sqrt()) * need[a].0.abs_diff(need[b].0) as f32; for k in 0..5 { curl[a][k] = curl[a][k].min(curl[b][k] + far) } };
            (1..need.len()).for_each(|i| near(i, i - 1));
            (1..need.len()).rev().for_each(|i| near(i - 1, i));
            let laid: Vec<Digits> = curl.iter().map(|x| std::array::from_fn(|k| if h.digits[k].is_some() { bent(k, x[k])[k] } else { hangs[k] })).collect();
            for (i, (p, x)) in frames.iter_mut().zip(much).enumerate() {
                let k = need.partition_point(|n| n.0 <= i);
                let d = if k == 0 { laid[0] } else if k == need.len() { laid[k - 1] } else { mix(&laid[k - 1], &laid[k], (i - need[k - 1].0) as f32 / (need[k].0 - need[k - 1].0).max(1) as f32) };
                h.onto(f, rest, p, &mix(&hangs, &d, x.clamp(0., 1.)), |_| 1.)
            }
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

/// Arms on their way turned no faster than `most` degrees a frame: what is over that is spread over the frames about it, by
/// halves, until none is. `held`: how much a hand rests on something at a frame; one that does stays as it is.
pub fn calm(frames: &mut [Vec<Trs>], arms: &[[usize; 3]], held: &[Vec<f32>; 2], most: f32) {
    let n = frames.len();
    for (arm, held) in arms.iter().zip(held) {
        for j in arm {
            for _ in 0..60 {
                let goes: Vec<f32> = (1..n).map(|i| super::math::degrees(qmul(inv(frames[i - 1][*j].r), frames[i][*j].r))).collect();
                if goes.iter().all(|a| *a <= most) { break }
                let was: Vec<_> = frames.iter().map(|p| p[*j].r).collect();
                let mut went = false;
                for i in 1..n.saturating_sub(1) {
                    if held[i] > 0.97 || goes[i - 1].max(goes[i]) <= most { continue }
                    frames[i][*j].r = slerp(was[i], slerp(was[i - 1], was[i + 1], 0.5), 0.6);
                    went = true;
                }
                if !went { break }
            }
        }
    }
}

/// The clips of a figure whose hands lie on its thighs, with those laid where a coat or a skirt that swings came to rest: they were
/// first laid on it as it hangs stiffly, and a coat that has fallen open leaves them in the air a hand's breadth over the knee.
pub struct Laid(Vec<(usize, Vec<Vec<Trs>>)>);

/// Whether any of that is to be done.
pub fn lies(f: &Figure) -> bool { !f.chains.is_empty() && f.clips.iter().any(laps) }

fn laps(c: &super::Clip) -> bool { c.lap.len() == c.frames.len() && c.lap.iter().flatten().any(|x| *x > 0.6) }

pub fn swung(f: &Figure) -> Laid {
    let rest = globals(&f.joints, &f.rest());
    let find = |n: String| f.joints.iter().position(|j| plain(&j.name) == n);
    let arms: Vec<[usize; 3]> = ["l", "r"].iter().filter_map(|s| Some([find(format!("upperarm_{s}"))?, find(format!("lowerarm_{s}"))?, find(format!("hand_{s}"))?])).collect();
    if arms.len() < 2 { return Laid(Vec::new()) }
    Laid(f.clips.iter().enumerate().filter(|(_, c)| laps(c)).map(|(i, c)| {
        let mut own = super::Clip { fps: c.fps, frames: c.frames.clone(), ..Default::default() };
        on_thighs(f, &rest, &mut own.frames, &arms, &[0, 1].map(|k| c.lap.iter().map(|x| x[k]).collect()), true, c.fps);
        super::helpers::drive(f, &mut own);
        super::feet::helpers(f, &mut own);
        (i, own.frames)
    }).collect())
}

impl Laid {
    pub fn onto(&self, f: &mut Figure) { for (i, frames) in &self.0 { f.clips[*i].frames.clone_from(frames) } }
}

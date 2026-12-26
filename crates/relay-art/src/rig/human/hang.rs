//! Which bones hold each point of a body made here. The body's own shape says it, not nearness:
//! a point is so far past each joint on the way to it, and each joint lets go over a width that
//! suits it, so a knee bends over the length of a knee and the seat stays with the hips.

use super::body::{scale, Bones};
use super::field::{Field, Part};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};

fn ease(x: f32) -> f32 {
    let x = (x + 0.5).clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// A joint letting go: how far past the plane at `at` that faces `way`, over `wide` metres.
struct Gate {
    at: V3,
    way: V3,
    wide: f32,
}

impl Gate {
    fn past(&self, p: V3) -> f32 {
        ease(dot(sub(p, self.at), self.way) / self.wide)
    }
}

/// Weights by bone, each a place in `names`.
pub fn hang(f: &Field, h: &super::build::HumanRecipe, b: &Bones, names: &[String], points: &[V3]) -> Vec<Vec<(u16, f32)>> {
    let s = scale(b);
    let hands = h.hands as f32;
    let id = |n: &str| names.iter().position(|x| x == n).unwrap_or(0) as u16;
    let j = |n: &str| b.at(n);
    let gate = |at: V3, way: V3, wide: f32| Gate { at, way: unit(way), wide: wide * s };
    let up = [0., 0., 1.];
    // ---- the back, from the seat to the head
    let spine: Vec<(u16, Gate)> = (1..=5).map(|i| {
        let (n, before) = (format!("spine_0{i}"), if i == 1 { "pelvis".to_string() } else { format!("spine_0{}", i - 1) });
        (id(&n), gate(j(&n), up, len(sub(j(&n), j(&before))) / s * 1.15))
    }).collect();
    let (neck, neck2, head) = (j("neck_01"), j("neck_02"), j("head"));
    let nl = len(sub(head, neck));
    // A short neck still has its head as far forward: bent by where that is, it would take the chest along.
    let rise = { let d = sub(head, neck); [d[0], d[1].max(-0.45 * d[2].abs()), d[2]] };
    let neck_gate = gate(add(neck, [0., 0., 0.004 * s]), rise, 0.055);
    let neck2_gate = gate(neck2, rise, nl / s * 0.75);
    let head_gate = gate(add(head, [0., 0.004 * s, 0.018 * s]), [0., -0.62, 0.80], 0.055);
    // ---- one side's limbs, the left's
    let (arm, elbow, wrist) = (j("upperarm_l"), j("lowerarm_l"), j("hand_l"));
    let (thigh, knee, ankle, ball) = (j("thigh_l"), j("calf_l"), j("foot_l"), j("ball_l"));
    let along = |a: V3, b: V3| unit(sub(b, a));
    let shoulder = gate(add(arm, mul([0.4, 0., 0.25], 0.004 * s)), [0.90, 0., -0.42], 0.095);
    // Over as much as an arm is thick and half as much again: over less, a bent one is a step.
    let bend = gate(elbow, add(along(arm, elbow), along(elbow, wrist)), 0.125);
    let hand = gate(wrist, add(along(elbow, wrist), along(wrist, j("middle_01_l"))), 0.066 * hands.sqrt());
    let hip = gate(add(thigh, [0., 0., -0.012 * s]), [0.52, -0.06, -0.85], 0.135);
    let kneel = gate(knee, add(along(thigh, knee), along(knee, ankle)), 0.100);
    let step = gate(add(ankle, [0., 0., 0.004 * s]), [0., -0.45, -0.89], 0.080);
    let toes = gate(add(ball, [0., 0.002 * s, 0.]), [0.40, -1., -0.1], 0.038);
    let holds = super::hand::Holds::new(h, b, f);
    let own = |n: &str, side: &str| id(&format!("{n}_{side}"));
    struct Side { clavicle: u16, arm: [u16; 3], leg: [u16; 4], fingers: Vec<[u16; 3]> }
    let sides = ["l", "r"].map(|d| Side {
        clavicle: own("clavicle", d),
        arm: ["upperarm", "lowerarm", "hand"].map(|n| own(n, d)),
        leg: ["thigh", "calf", "foot", "ball"].map(|n| own(n, d)),
        fingers: ["thumb", "index", "middle", "ring", "pinky"].iter().map(|n| [1, 2, 3].map(|i| own(&format!("{n}_0{i}"), d))).collect(),
    });
    let pelvis = id("pelvis");
    // Heavy thighs lie against each other, with a slit between.
    let fat = f.pieces.iter().any(|p| p.part == Part::Flesh);
    let trunk_ids: Vec<u16> = std::iter::once(pelvis).chain(spine.iter().map(|x| x.0)).chain([id("neck_01"), id("neck_02"), id("head")]).collect();
    points.par_iter().map(|p| {
        let mut out: Vec<(u16, f32)> = Vec::with_capacity(10);
        let mut give = |b: u16, w: f32| if w > 1e-4 { match out.iter_mut().find(|x| x.0 == b) { Some(x) => x.1 += w, None => out.push((b, w)) } };
        // What the recipe added goes with its own bone where it is all there is.
        let rest = f.from_part(*p, |x| !matches!(x, Part::Own(_)));
        let mut left = 1f32;
        for q in f.pieces.iter().filter_map(|q| match q.part { Part::Own(b) => Some(b), _ => None }).collect::<std::collections::BTreeSet<_>>() {
            let d = f.from_part(*p, |x| x == Part::Own(q));
            let w = ease((rest - d) / (0.02 * s) - 0.3) * left;
            give(q, w);
            left -= w;
        }
        let side = &sides[usize::from(p[0] < 0.)];
        // Looked at as if on the left; what hangs goes with where it hangs from.
        let q = [p[0].abs(), p[1], p[2]];
        let at = q;
        let q = lerp(q, f.from_where(q), 0.7);
        let q = [q[0].abs(), q[1], q[2]];
        let limb = f.from_part(q, |x| matches!(x, Part::Arm | Part::Finger(_)));
        let body = f.from_part(q, |x| matches!(x, Part::Trunk | Part::Flesh | Part::Leg | Part::Head));
        // A modelled skin says for itself what of it is the arm's; beside the neck none is, whose collar bone does not go along here.
        // What flesh is laid on it says nothing: there it goes by what is nearer.
        let of_arm = match &holds.skin { Some(skin) if !fat => skin.whose(at)[5].min(1.) * ease((q[0] / arm[0] - 0.57) / 0.38), _ => shoulder.past(q) * ease((body - limb) / (0.035 * s) + 0.12) };
        if of_arm > 0. {
            let (e, h) = (bend.past(q), hand.past(q));
            let a = left * of_arm;
            give(side.arm[0], a * (1. - e));
            give(side.arm[1], a * e * (1. - h));
            let mut palm = a * e * h;
            if palm > 0. {
                let all = palm;
                for (d, w) in side.fingers.iter().zip(holds.at(q)) {
                    for (b, w) in d.iter().zip(w) { give(*b, all * w); palm -= all * w }
                }
                give(side.arm[2], palm.max(0.));
            }
            left *= 1. - of_arm;
        }
        let low = hip.past(q);
        // A belly over the lap is the trunk's, and rides on the thighs a little.
        let over = f.from_part(at, |x| x == Part::Flesh);
        let low = if over < 0.2 * s { low * (0.12 + 0.88 * ease((over - f.from_part(at, |x| x == Part::Leg)) / (0.10 * s))) } else { low };
        if low > 0. {
            let (kn, an, to) = (kneel.past(q), step.past(q), toes.past(q));
            // Between the legs both hold it; over the belly and the seat they share it widely, or
            // one leg going forward would crease the middle.
            let wide = if fat { 0.003 + (q[2] - thigh[2] + 0.07 * s).max(0.) * 1.6 } else {
                // Well under the crotch a leg is all its own, however near the other is.
                let up = q[2] - thigh[2] + 0.09 * s;
                (0.05 + up.max(0.) * 1.6) * ease(1.6 + up / (0.16 * s)).max(0.06)
            };
            let mine = ease(if fat { at[0] } else { q[0] } / (wide * s));
            for (side, share) in [(side, mine), (&sides[usize::from(p[0] >= 0.)], 1. - mine)] {
                let a = left * low * share;
                give(side.leg[0], a * (1. - kn));
                give(side.leg[1], a * kn * (1. - an));
                give(side.leg[2], a * kn * an * (1. - to));
                give(side.leg[3], a * kn * an * to);
            }
            left *= 1. - low;
        }
        // The shoulder's top goes with the collar bone.
        // A modelled one's hood muscle stands higher: were it the neck's too, it would hang on five bones, and one is always lost.
        let slope = if holds.skin.is_some() { 1.9 } else { 0.9 };
        let nape = neck_gate.past([q[0], q[1], q[2] - (q[0] - 0.045 * s).max(0.) * slope]);
        let cl = 0.8 * ease((q[0] - 0.095 * s) / (0.12 * s)) * ease((q[2] - (arm[2] - 0.075 * s)) / (0.13 * s)) * (1. - nape);
        give(side.clavicle, left * cl);
        left *= 1. - cl;
        // Up the back: what is past each joint, less what is past the next.
        let mut past: Vec<f32> = std::iter::once(1.).chain(spine.iter().map(|x| x.1.past(q))).collect();
        past.extend([nape, neck2_gate.past(q) * nape, head_gate.past(q) * if holds.skin.is_some() { nape } else { 1. }]);
        for i in (0..past.len() - 1).rev() {
            past[i] = past[i].max(past[i + 1]);
        }
        for (i, b) in trunk_ids.iter().enumerate() {
            give(*b, left * (past[i] - past.get(i + 1).copied().unwrap_or(0.)));
        }
        out
    }).collect()
}

/// A hand's bones, by how their names begin.
pub const HAND: [&str; 6] = ["hand_", "thumb_", "index_", "middle_", "ring_", "pinky_"];

/// What holds the skin of some bones, evened out over it from point to point, which no gap between two
/// fingers lets through: so a web stretches between them and is not torn, nor a heavy body's armpit.
pub fn even(hang: &mut [Vec<(u16, f32)>], tris: &[[u32; 3]], names: &[String], bones: &[&str], rounds: usize) {
    let of = |n: &str| bones.iter().any(|p| n.starts_with(p));
    let hand: Vec<bool> = names.iter().map(|n| of(n)).collect();
    let mine: Vec<usize> = (0..hang.len()).filter(|v| hang[*v].iter().filter(|(b, _)| hand[*b as usize]).map(|x| x.1).sum::<f32>() > 0.03).collect();
    among(hang, tris, &mine, rounds, None);
}

/// The same round some places, `(at, how far round it, how wide it runs over)` in metres: in an armpit and a groin what
/// is of the limb and what is of the trunk lie side by side, and one face between them would take all of a swing.
pub fn run_over(hang: &mut [Vec<(u16, f32)>], at: &[V3], tris: &[[u32; 3]], round: &[(V3, f32, f32)]) {
    for (c, r, wide) in round {
        let near = |p: V3| len(sub(p, *c)) < *r;
        let mine: Vec<usize> = (0..at.len()).filter(|v| near(at[*v])).collect();
        let (sum, n) = tris.iter().filter(|t| near(at[t[0] as usize])).fold((0f32, 0f32), |s, t| (s.0 + len(sub(at[t[0] as usize], at[t[1] as usize])), s.1 + 1.));
        // Each round it runs on by half an edge; of a body made to be baked nothing is moved.
        among(hang, tris, &mine, (4. * (wide * n / sum.max(1e-6)).powi(2)).round().min(48.) as usize, Some(at));
    }
}

/// `at`: the nearer a neighbour the more it counts. Else the two ends of an edge much shorter than those round it take after
/// far points on either side, and part.
fn among(hang: &mut [Vec<(u16, f32)>], tris: &[[u32; 3]], mine: &[usize], rounds: usize, at: Option<&[V3]>) {
    let mut place = vec![u32::MAX; hang.len()];
    mine.iter().enumerate().for_each(|(i, v)| place[*v] = i as u32);
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); mine.len()];
    for t in tris {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            if place[a as usize] != u32::MAX { near[place[a as usize] as usize].push(b) }
            if place[b as usize] != u32::MAX { near[place[b as usize] as usize].push(a) }
        }
    }
    near.iter_mut().for_each(|n| { n.sort_unstable(); n.dedup() });
    let share: Vec<Vec<f32>> = mine.iter().zip(&near).map(|(v, near)| {
        let w: Vec<f32> = near.iter().map(|n| at.map_or(1., |at| 1. / len(sub(at[*v], at[*n as usize])).max(1e-5))).collect();
        let sum: f32 = w.iter().sum();
        w.iter().map(|w| w * 0.5 / sum).collect()
    }).collect();
    for _ in 0..rounds {
        let next: Vec<Vec<(u16, f32)>> = mine.par_iter().zip(&near).zip(&share).map(|((v, near), share)| {
            let mut out: Vec<(u16, f32)> = hang[*v].iter().map(|(b, w)| (*b, w * 0.5)).collect();
            for (n, much) in near.iter().zip(share) {
                for (b, w) in &hang[*n as usize] {
                    let w = w * much;
                    match out.iter_mut().find(|x| x.0 == *b) { Some(x) => x.1 += w, None => out.push((*b, w)) }
                }
            }
            out
        }).collect();
        for (v, w) in mine.iter().zip(next) { hang[*v] = w }
    }
}

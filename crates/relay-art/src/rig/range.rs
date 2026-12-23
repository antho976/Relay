//! The ways a body bends: a few poses past what most clips do, for what is worn on it to be tried
//! in before there is a clip.

use super::math::{axis, between, norm, qmul, Trs, Q};
use super::{globals, locals, moved::plain, Figure};
use relay_mesh::math::{cross, sub, unit, V3};

/// A body's own poses when its bones are a person's, or each bone turned a little each way. `feet`: with its
/// ankles bent too, for what ends round one: a hem there goes with the shin and with the instep that comes up to it.
pub fn poses(f: &Figure, feet: bool) -> Vec<Vec<Trs>> {
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let rest = globals(&f.joints, &f.rest());
    let named = |n: &str| names.iter().position(|x| x == n);
    let limb = |a: &str, b: &str, s: &str| Some((named(&format!("{a}_{s}"))?, named(&format!("{b}_{s}"))?));
    let turn = |x: f32| axis([1., 0., 0.], x.to_radians());
    // Each bone turned about the model's axes, what hangs on it along.
    let made = |turns: &[(usize, Q)]| -> Vec<Trs> {
        let mut g: Vec<Trs> = Vec::with_capacity(rest.len());
        for (j, joint) in f.joints.iter().enumerate() {
            let mut own = joint.parent.map_or(joint.rest, |p| g[p].then(&joint.rest));
            // What the bones above it turned it by comes after its own.
            for (_, q) in turns.iter().filter(|t| t.0 == j) {
                let by = joint.parent.map_or(super::math::STILL, |p| qmul(g[p].r, super::math::inv(rest[p].r)));
                own.r = norm(qmul(by, qmul(*q, rest[j].r)));
            }
            g.push(own);
        }
        locals(&f.joints, &g)
    };
    let arms: Option<Vec<_>> = ["l", "r"].iter().map(|s| limb("upperarm", "lowerarm", s)).collect();
    let legs: Option<Vec<_>> = ["l", "r"].iter().map(|s| limb("thigh", "calf", s)).collect();
    let (Some(arms), Some(legs)) = (arms, legs) else {
        // Not a person: each bone alone, about two axes.
        let held: Vec<usize> = (1..f.joints.len()).filter(|j| f.skin.iter().any(|h| h.iter().any(|(b, w)| *b as usize == *j && *w > 0.3))).take(24).collect();
        return held.into_iter().flat_map(|j| [[1., 0., 0.], [0., 1., 0.]].into_iter().flat_map(move |a| [35f32, -35.].map(move |d| (j, axis(a, d.to_radians()))))).map(|t| made(&[t])).collect();
    };
    // An upper arm to point some way: out to its side, ahead and up, as shares.
    let arm = |i: usize, way: V3, elbow: f32| -> [(usize, Q); 2] {
        let (a, b) = arms[i];
        let out = (rest[a].t[0]).signum();
        let along = unit(sub(rest[b].t, rest[a].t));
        // The elbow bends ahead of where the arm rests; the shoulder takes that along.
        [(a, between(along, unit([way[0] * out, -way[1], way[2]]))), (b, axis(cross(along, [0., -1., 0.]), elbow.to_radians()))]
    };
    let leg = |i: usize, ahead: f32, aside: f32, knee: f32| -> [(usize, Q); 2] {
        let (a, b) = legs[i];
        let q = qmul(axis([0., 1., 0.], -(rest[a].t[0]).signum() * aside.to_radians()), turn(-ahead));
        [(a, q), (b, turn(knee))]
    };
    // Its toes up toward the shin, or down below zero.
    let foot = |i: usize, up: f32| -> Vec<(usize, Q)> { named(["foot_l", "foot_r"][i]).filter(|_| feet).map(|j| (j, turn(-up))).into_iter().collect() };
    let spine: Vec<usize> = names.iter().enumerate().filter(|(_, n)| n.starts_with("spine_")).map(|(j, _)| j).collect();
    let back = |about: V3, all: f32| -> Vec<(usize, Q)> { spine.iter().map(|j| (*j, axis(about, (all / spine.len() as f32).to_radians()))).collect() };
    let down: V3 = [0.12, 0., -1.];
    let mut out = Vec::new();
    for (l, r) in [(0, 1), (1, 0)] {
        // A long step, a run's high knee, an arm up with a turned back.
        out.push([&arm(l, [0.12, -0.5, -1.], 15.)[..], &arm(r, [0.12, 0.5, -1.], 25.), &leg(l, 32., 0., 10.), &leg(r, -28., 0., 20.), &foot(l, 15.), &foot(r, -35.)].concat());
        out.push([&arm(l, [0.15, -1., -0.8], 90.)[..], &arm(r, [0.1, 0.6, -0.9], 95.), &leg(l, 75., 0., 95.), &leg(r, -30., 0., 45.), &foot(l, -40.), &foot(r, 35.)].concat());
        out.push([back([0., 0., 1.], if l == 0 { 30. } else { -30. }), arm(l, [0.5, 0.4, 1.], 20.).to_vec(), arm(r, down, 5.).to_vec(), leg(l, 0., 22., 0.).to_vec()].concat());
    }
    out.push([arm(0, down, 5.), arm(1, down, 5.)].concat());
    out.push([arm(0, [0.1, 1., 0.], 10.), arm(1, [0.1, 1., 0.], 10.)].concat());
    out.push([arm(0, [1., 0., 0.], 10.), arm(1, [1., 0., 0.], 60.)].concat());
    // Sitting, the feet drawn in under it on their toes, and bent over.
    out.push([&arm(0, [0.1, 0.6, -0.8], 60.)[..], &arm(1, [0.1, 0.6, -0.8], 60.), &leg(0, 88., 6., 88.), &leg(1, 88., 6., 88.), &foot(0, 40.), &foot(1, 40.)].concat());
    out.push([back([1., 0., 0.], 40.), arm(0, down, 10.).to_vec(), arm(1, down, 10.).to_vec()].concat());
    out.into_iter().map(|t| made(&t)).collect()
}

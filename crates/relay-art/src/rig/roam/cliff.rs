//! Up a cliff by what sticks out of it: three limbs hold while the fourth goes to the next, no two of them alike. A foot
//! is drawn up onto its hold, the weight goes over it, that leg pushes the body up, and the hand across from it takes the
//! next at the top of the push. Eyes go down to where a foot goes and up to where a hand goes, before they go. A loop is
//! two holds for every limb. Down is the same the other way round.

use super::super::acting::doll::SIGN;
use super::super::math::Trs;
use super::body::{key, Hold, Part};
use super::ladder::elbow;
use super::{build, hold, Borne, Made, Roam, Roamed, Scene};
use crate::rig::acting::{Dice, Event};
use relay_mesh::Mesh;
use serde_json::json;

pub fn cliff(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let size = d.size;
    if !s.looped { return Err("climb(\"cliff\") goes round and round: clip(…, loop=True), and travel=True for the root to go with it. Onto the top of it: climb(\"pull_up\")".into()) }
    let gap = 0.30 * d.leg;
    // Eight moves a loop: a foot, the hand across from it, the other foot, the other hand, and again.
    let beat = r.speed.map_or(0.62 * d.slow, |v| f64::from(gap) / 4. / v);
    if !(0.3 * d.slow..=2.5 * d.slow).contains(&beat) { return Err(format!("climb(\"cliff\") `speed` is {:.2} to {:.2} m/s for this body", f64::from(gap) / (10. * d.slow), f64::from(gap) / (1.2 * d.slow))) }
    // The face, and how far what it holds sticks out of it.
    let plane = d.mid[1] - 0.36 * size;
    let deep = 0.072 * size;
    let front = plane + deep;
    let hooks = [0, 1].map(|k| hold::hooked(s, k));
    let shoulder = d.arms.iter().flatten().map(|a| d.rest[a[0]].t[2]).fold(0f32, f32::max) - d.mid[2];
    let (over, under) = (shoulder + 0.70 * d.arm, 0.62 * d.leg);
    let low = d.leg * 1.2;
    let up = |j: i64| low + j as f32 * gap * 0.5;
    let mut dice = Dice::new(0xC11F + r.count as u64);
    let mut p = Part::new(8. * beat);
    (p.round, p.goes, p.calm) = (true, [0., 0., 2. * gap], 0.06 * d.slow);
    let mut events: Vec<Event> = Vec::new();
    let mut stage = Mesh::new();
    let mut lump = |x: f32, z: f32, w: f32, h: f32| for n in -2..=3 {
        let z = z + n as f32 * 2. * gap;
        stage.append(&build::block([x - w * size, plane - 0.01, z - h * size], [x + w * size, front, z]));
    };
    for j in 0..4i64 {
        // Pushed by this foot, taken by the hand across from it.
        let (foot, hand) = if j % 2 == 0 { (1, 0) } else { (0, 1) };
        let t = 2. * j as f64 * beat;
        let far = [dice.within(0.02, 0.10), dice.within(-0.03, 0.09)];
        let high = [dice.within(-0.018, 0.022), dice.within(-0.03, 0.03)];
        let x = [SIGN[foot] * (0.11 + far[0]) * size, SIGN[hand] * (0.17 + far[1]) * size];
        let z = [up(j) - under + high[0] * size, up(j + 1) + over + high[1] * size];
        lump(x[0], z[0], 0.055, 0.05);
        lump(x[1], z[1], 0.065, 0.045);
        let there = hold::ball(s, foot, [x[0], front + 0.006 * size, z[0]], -5., 16.);
        p.holds[2 + foot].push(Hold { over: [0.02 * SIGN[foot] * size, 0.13 * size, 0.], past: 0.055 * size, ..Hold::new(t + 0.78 * beat, t + 4.08 * beat, there, [0.85 * SIGN[foot], -0.52, 0.1]) });
        let at = hooks[hand].map_or(Trs { t: [x[1], front + 0.03 * size, z[1] - 0.06 * size], r: super::super::math::STILL, s: [1.; 3] }, |h| h.at.at([x[1], front, z[1]]));
        p.holds[hand].push(Hold { bent: 1., over: [0.02 * SIGN[hand] * size, 0.09 * size, 0.], past: 0.05 * size, near: 0.4 * beat, fingers: hooks[hand].map(|h| (h.shut, h.open)), ..Hold::new(t + 1.74 * beat, t + 5.18 * beat, at, elbow(hand)) });
        events.push(Event { name: "footstep".into(), t: (t + 0.78 * beat) as f32, long: None, bone: Some(d.f.joints[d.legs[foot][2]].name.clone()) });
        events.push(Event { name: "grab".into(), t: (t + 1.74 * beat) as f32, long: None, bone: d.arms[hand].map(|a| d.f.joints[a[2]].name.clone()) });
        // The weight goes off the foot that is to be moved, then over it, and up.
        let m = SIGN[foot];
        let side = x[0];
        for (u, z, back, to) in [(0.10, 0., 0.030, -0.40), (0.62, 0.05, 0.040, -0.36), (1.10, 0.16, 0.012, 0.30), (1.62, 0.96, -0.012, 0.42)] { key(&mut p.hips, t + u * beat, [side * to, d.mid[1] + back * size, up(j) + z * gap * 0.5]) }
        key(&mut p.pelvis, t + 0.50 * beat, [6., m * 5., m * 7.]);
        key(&mut p.pelvis, t + 1.55 * beat, [-2., m * 11., -m * 6.]);
        key(&mut p.chest, t + 0.45 * beat, [9., m * 9., m * 3.]);
        key(&mut p.chest, t + 1.60 * beat, [-3., m * 7., m * 9.]);
        key(&mut p.head, t + 0.18 * beat, [34., -m * 20., 0.]);
        key(&mut p.head, t + 0.62 * beat, [28., -m * 17., 0.]);
        key(&mut p.head, t + 1.16 * beat, [-30., m * 15., -m * 4.]);
        key(&mut p.head, t + 1.66 * beat, [-24., m * 15., -m * 3.]);
        key(&mut p.shoulder[hand], t + 0.55 * beat, [4., 4.]);
        key(&mut p.shoulder[hand], t + 1.62 * beat, [17., 5.]);
        key(&mut p.shoulder[foot], t + 1.30 * beat, [3., 6.]);
    }
    for (k, g) in hooks.iter().enumerate() { if let Some(g) = g { g.by(&mut p, k) } }
    p.root = vec![(0., [0.; 3], crate::recipe::Ease::Smooth)];
    stage.append(&build::block([-0.9 * size, plane - 0.25 * size, low - 2.2 * d.leg], [0.9 * size, plane, low + over + 5. * gap]));
    let mut made = Made { did: json!({"cliff": if r.way == "down" { "down" } else { "up" }, "m_a_loop": (200. * gap).round() / 100., "a_move_s": (beat * 100.).round() / 100.}), events, ..Made::default() };
    made.things.push(("cliff".into(), stage));
    made.floor = Some(None);
    made.roam = Roamed { under: Some(super::ground::Under::Scene), borne: vec![([0., (8. * beat) as f32], Borne::Hands)], ..Roamed::default() };
    made.part = p;
    Ok(made)
}

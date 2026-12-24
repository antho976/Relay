//! Up a rope, hand over hand, the feet shut on it: hanging from straight arms the knees are drawn up and the feet take hold,
//! then the legs push the body up along it as one hand after the other goes ahead. Round and round, on the spot or with the
//! root. Down is the same the other way round.

use super::super::acting::doll::SIGN;
use super::super::math::Trs;
use super::body::{deg, key, Hold, Part, LEFT, UP};
use super::{build, hold, Borne, Made, Roam, Roamed, Scene};
use crate::rig::acting::Event;
use relay_mesh::math::V3;
use serde_json::json;

pub fn rope(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let size = d.size;
    if !s.looped { return Err("climb(\"rope\") goes round and round: clip(…, loop=True), and travel=True for the root to go with it".into()) }
    let gap = 0.36 * d.leg;
    let beat = r.speed.map_or(1.55 * d.slow, |v| f64::from(gap) / v);
    if !(0.8 * d.slow..=5. * d.slow).contains(&beat) { return Err(format!("climb(\"rope\") `speed` is {:.2} to {:.2} m/s for this body", f64::from(gap) / (5. * d.slow), f64::from(gap) / (0.8 * d.slow))) }
    let thick = 0.017 * size.min(1.4);
    // The rope hangs so far ahead of its hips, close to the chest.
    let plane = d.mid[1] - 0.215 * size;
    let grips = [0, 1].map(|k| hold::round(s, k, UP, 1.2 * thick, hold::Lay::Up));
    // Where the hips are over the floor of the clip as it hangs with its knees drawn up.
    let low = d.leg * 1.35;
    let shoulder = d.arms.iter().flatten().map(|a| d.rest[a[0]].t[2]).fold(0f32, f32::max) - d.mid[2];
    // Its upper hand as it hangs: the arm all but straight.
    let over = shoulder + 0.89 * d.arm;
    let hand = |k: usize, z: f32, from: f64, to: f64| -> Hold {
        let p = [0., plane, z];
        let at = grips[k].map_or(Trs { t: [0.03 * SIGN[k] * size, plane + 0.03 * size, z], r: super::super::math::STILL, s: [1.; 3] }, |g| g.at.at(p));
        Hold { bent: 1., over: [0.05 * SIGN[k] * size, 0.10 * size, 0.], near: 0.3 * beat, ..Hold::new(from, to, at, [0.80 * SIGN[k], 0.45, -0.55]) }
    };
    // A foot on either side of it, the soles shut on it, toes ahead and down.
    let foot = |k: usize, z: f32, from: f64, to: f64| -> Hold {
        let q = super::super::math::norm(super::super::math::qmul(deg(UP, 16. * SIGN[k]), super::super::math::qmul(deg([0., 1., 0.], 26. * SIGN[k]), deg(LEFT, 34.))));
        let sole = [0., -0.07 * size, -d.soles[k].clear(0., 0.) * 0.8];
        let at = relay_mesh::math::sub([0.035 * SIGN[k] * size, plane + if k == 0 { 0.025 } else { -0.025 } * size, z], super::super::math::turn(q, sole));
        Hold { over: [0.05 * SIGN[k] * size, 0.09 * size, 0.], ..Hold::new(from, to, Trs { t: at, r: q, s: [1.; 3] }, [0.75 * SIGN[k], -0.72, 0.12]) }
    };
    let mut p = Part::new(beat);
    (p.round, p.goes, p.calm) = (true, [0., 0., gap], 0.05 * d.slow);
    let mut events: Vec<Event> = Vec::new();
    let at = |x: f64| x * beat;
    let hung = low + over;
    // One hand goes as the legs begin to push, the other as they end; the upper one of a loop is the lower of the next.
    let between = 0.12 * size;
    p.holds[0].push(hand(0, hung + gap, at(0.27), at(1.05)));
    p.holds[1].push(hand(1, hung + gap - between, at(0.47), at(1.26)));
    for (k, t) in [(0, 0.27), (1, 0.47)] { events.push(Event { name: "grab".into(), t: at(t) as f32, long: None, bone: d.arms[k].map(|a| d.f.joints[a[2]].name.clone()) }) }
    // The feet let go as it hangs again, and shut on it higher up.
    let drawn = low - 0.60 * d.leg;
    for k in [0, 1] { p.holds[2 + k].push(foot(k, drawn + gap, at(0.93 + 0.02 * k as f64), at(1.55 + 0.02 * k as f64))) }
    events.push(Event { name: "footstep".into(), t: at(0.93) as f32, long: None, bone: Some(d.f.joints[d.legs[0][2]].name.clone()) });
    let hips = |p: &mut Part, x: f64, up: f32, back: f32, side: f32| key(&mut p.hips, at(x), [side * size, d.mid[1] + back * size, low + up * gap]);
    // Quick off the feet, slower as the arms take over, and a little down as it hangs.
    for (x, up, back, side) in [(0.02, 0., 0.035, 0.), (0.16, 0.36, 0.01, 0.012), (0.34, 0.80, -0.005, 0.014), (0.50, 1.03, 0., -0.010), (0.64, 1.0, 0.03, -0.008), (0.84, 0.975, 0.05, 0.)] { hips(&mut p, x, up, back, side) }
    for (x, v) in [(0.04, [16., 0., 0.]), (0.40, [0., 5., -4.]), (0.62, [3., -4., 3.]), (0.86, [20., 0., 0.])] { key(&mut p.pelvis, at(x), v) }
    for (x, v) in [(0.04, [8., 0., 0.]), (0.24, [2., -12., 8.]), (0.46, [2., 12., -8.]), (0.66, [-3., 2., 0.]), (0.88, [10., 0., 0.])] { key(&mut p.chest, at(x), v) }
    for (x, v) in [(0.06, [-26., 0., 0.]), (0.40, [-34., 0., 0.]), (0.74, [6., 0., 0.]), (0.90, [-6., 0., 0.])] { key(&mut p.head, at(x), v) }
    for k in [0, 1] { for (x, v) in [(0.10, [7., 2.]), (if k == 0 { 0.26 } else { 0.46 }, [15., 6.]), (0.80, [13., 0.])] { key(&mut p.shoulder[k], at(x), v) } }
    for (k, g) in grips.iter().enumerate() { if let Some(g) = g { g.by(&mut p, k) } }
    p.root = vec![(0., [0.; 3], crate::recipe::Ease::Smooth)];
    let mut made = Made { did: json!({"rope": if r.way == "down" { "down" } else { "up" }, "m_a_pull": (gap * 100.).round() / 100., "a_pull_s": (beat * 100.).round() / 100.}), events, ..Made::default() };
    let line = |z: f32| -> V3 { [0., plane, z] };
    made.things.push(("rope".into(), build::bar(line(low - 1.9 * d.leg), line(hung + 3. * gap + 0.8 * size), thick)));
    made.floor = Some(None);
    made.roam = Roamed { under: Some(super::ground::Under::Scene), borne: vec![([0., beat as f32], Borne::Hands)], ..Roamed::default() };
    made.part = p;
    Ok(made)
}

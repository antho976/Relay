//! In water: treading it, the crawl, the breast stroke, the same under water, and a dive into it.
//! What moves a swimmer is told as it is swum: an arm that catches, pulls with a high elbow and goes back over
//! the water; the body that rolls with it from side to side; the legs that beat from the hip, or are drawn up
//! and thrown round together. Between strokes it glides, and the stroke that follows sends it on.

use super::super::acting::doll::SIGN;
use super::body::{key, Part, Step, HANG};
use super::ledge::{thrown, G};
use super::{build, Borne, Made, Roam, Roamed, Scene};
use crate::rig::acting::Event;
use crate::rig::hand;
use serde_json::json;
use std::f32::consts::TAU;

/// How far the surface is over the root of a body that swims: at its chin when it stands upright in it.
fn surface(s: &Scene) -> f32 { s.d.mid[2] + 0.585 * s.d.size }

fn wave(x: f32) -> f32 { (x * TAU).sin() }

pub fn swim(s: &Scene, r: &Roam) -> Result<Made, String> {
    let what = r.part.as_str();
    if what == "dive" { return dive(s, r) }
    if !s.looped { return Err(format!("swim({what:?}) goes round and round: clip(…, loop=True), and travel=True for the root to go with it; \"dive\" is done once")) }
    let d = s.d;
    let (size, w) = (d.size, d.slow);
    let top = surface(s);
    let k = size.sqrt();
    // How fast, and how far one stroke carries it.
    let (usual, far, least, most) = match what { "crawl" => (1.3, 2.05, 0.7, 2.3), "breast" => (0.85, 1.55, 0.45, 1.6), "under" => (0.8, 1.9, 0.4, 1.5), _ => (0., 0., 0., 0.) };
    let speed = r.speed.map_or(usual * k, |v| v as f32);
    if what == "tread" && r.speed.is_some() { return Err("swim(\"tread\") stays where it is: no `speed`; \"crawl\", \"breast\" or \"under\" go somewhere".into()) }
    if what != "tread" && !(least * k..=most * k).contains(&speed) { return Err(format!("swim({what:?}) `speed` is {:.1} to {:.1} m/s for this body, not {speed:.2}", least * k, most * k)) }
    // Faster is mostly quicker strokes, and a little longer ones.
    let end = if what == "tread" { r.seconds.unwrap_or(1.45 * w) } else { f64::from(far * size * (speed / (usual * k)).powf(0.25) / speed) };
    let mut p = Part::new(end);
    p.round = true;
    p.goes = [0., -speed * end as f32, 0.];
    p.root = vec![(0., [0.; 3], crate::recipe::Ease::Smooth)];
    let t = |u: f32| f64::from(u.rem_euclid(1.)) * end;
    let at = |u: f32, x: f32, y: f32, z: f32| [x * size, d.mid[1] + y * size - speed * (f64::from(u.rem_euclid(1.)) * end) as f32, top + z * size];
    // Fingers together, a little cupped.
    let paddle = hand::ready("flat").map(|a| hand::ready("cup").map_or(a, |b| hand::mix(&a, &b, 0.35)));
    p.open = [paddle; 2];
    let mut events: Vec<Event> = Vec::new();
    let mut say = |name: &str, u: f32, k: usize| if let Some(a) = d.arms[k] { events.push(Event { name: name.into(), t: t(u) as f32, long: None, bone: Some(d.f.joints[a[2]].name.clone()) }) };
    match what {
        "tread" => {
            // Hands that scull, out and in, and legs that whip round from the knee, one after the other.
            for i in 0..12 {
                let u = i as f32 / 12.;
                key(&mut p.hips, t(u), at(u, 0.010 * wave(u + 0.1), 0.012 * wave(u), -0.575 + 0.014 * wave(2. * u + 0.15)));
                key(&mut p.pelvis, t(u), [9. + 1.5 * wave(2. * u), 3. * wave(u + 0.05), 2.5 * wave(u + 0.3)]);
                key(&mut p.chest, t(u), [5. + 1.5 * wave(2. * u + 0.2), -4. * wave(u), -2. * wave(u + 0.25)]);
                key(&mut p.head, t(u), [-3. + 1.5 * wave(2. * u + 0.4), 5. * wave(u + 0.55), 1.5 * wave(u)]);
                for k in 0..2 {
                    let u_ = u + 0.06 * k as f32;
                    let x = wave(u_);
                    key(&mut p.arm[k], t(u), [58. + 6. * wave(u_ + 0.25), 42. + 23. * x, 0.80 + 0.05 * x, 26.]);
                    // The palm leans the way it goes.
                    key(&mut p.wrist[k], t(u), [-6., 0., -58. + 30. * wave(u_ + 0.25)]);
                    let v = u + 0.5 * k as f32;
                    key(&mut p.leg[k], t(u), [52. + 13. * wave(v), 24. + 13. * wave(v + 0.3), 10. + 22. * wave(v + 0.55), 78. + 34. * wave(v + 0.62), 14. + 26. * wave(v + 0.85)]);
                }
            }
        }
        "crawl" => {
            for k in 0..2 {
                let off = 0.5 * k as f32;
                // It enters, reaches, catches, pulls under the body with the elbow high, pushes past the hip, and comes round over the
                // water with the elbow above the hand.
                for (u, v) in [
                    (0.00, [170., 5., 0.95, 0.]), (0.12, [172., 3., 0.99, 0.]), (0.27, [158., 5., 0.95, 0.]), (0.38, [124., 9., 0.76, 0.]), (0.47, [84., 4., 0.70, 0.]),
                    (0.56, [40., 5., 0.80, 0.]), (0.64, [8., 9., 0.94, 0.]), (0.71, [-12., 40., 0.80, 0.]), (0.79, [34., 70., 0.62, 0.]), (0.86, [108., 64., 0.64, 0.]), (0.93, [154., 34., 0.80, 0.]),
                ] {
                    key(&mut p.arm[k], t(u + off), v);
                }
                for (u, e) in [(0.05, [0.75, 0.35, 0.3]), (0.35, [1., 0.35, 0.35]), (0.52, [0.9, 0.6, 0.]), (0.68, [0.35, 1., 0.1]), (0.80, [0.05, 1., 0.1]), (0.90, [0.3, 1., 0.1])] { key(&mut p.elbow[k], t(u + off), [e[0] * SIGN[k], e[1], e[2], 1.]) }
                for (u, v) in [(0.0, [6., 0., -20.]), (0.3, [26., 0., -30.]), (0.5, [6., 0., -20.]), (0.62, [-22., 0., -10.]), (0.8, [16., 0., 10.])] { key(&mut p.wrist[k], t(u + off), v) }
                for (u, v) in [(0.12, [20., 10.]), (0.45, [4., 2.]), (0.66, [-4., -4.]), (0.86, [14., -4.])] { key(&mut p.shoulder[k], t(u + off), v) }
                say("splash", off, k);
            }
            // The side whose arm reaches is down; the shoulders lead, the hips come after.
            for i in 0..8 {
                let u = i as f32 / 8.;
                let roll = wave(u + 0.06);
                key(&mut p.pelvis, t(u), [84.5, -3. * wave(u + 0.1), 27. * wave(u + 0.02)]);
                key(&mut p.chest, t(u), [-3., -14. * roll, 3. * wave(u + 0.25)]);
                key(&mut p.hips, t(u), at(u, 0.012 * wave(u + 0.5), 0.018 * wave(2. * u + 0.4), -0.115 + 0.010 * wave(2. * u + 0.1)));
            }
            // Down it looks and a little on, and turns with the right shoulder for a breath as that arm goes over.
            for (u, v) in [(0.0, [66., 0., 4.]), (0.09, [66., 0., 24.]), (0.19, [70., -4., 74.]), (0.30, [70., -4., 76.]), (0.42, [66., 0., 20.]), (0.55, [64., 0., -8.]), (0.8, [64., 0., -8.])] { key(&mut p.head, t(u), v) }
            // Six beats of the legs to a stroke of both arms.
            for i in 0..24 {
                let u = i as f32 / 24.;
                for k in [0, 1] { let b = 3. * u + 0.5 * k as f32; key(&mut p.leg[k], t(u), [4. + 11. * wave(b), 3., -8., 14. - 12. * wave(b + 0.17), 44. + 10. * wave(b + 0.1)]) }
            }
        }
        _ => {
            let under = what == "under";
            let deep = if under { -1.05 } else { -0.13 };
            // Under water the arms go on past the hips and it glides on that too; then the hands come up close to the body.
            let arms: &[(f32, [f32; 4])] = if under {
                &[(0.00, [172., 3., 0.98, 0.]), (0.10, [170., 7., 0.98, 0.]), (0.19, [150., 40., 0.95, 0.]), (0.28, [104., 44., 0.78, 0.]), (0.36, [48., 26., 0.72, 0.]), (0.43, [8., 7., 0.96, 0.]), (0.60, [4., 5., 0.97, 0.]), (0.69, [30., 9., 0.62, 0.]), (0.77, [100., 7., 0.42, 0.]), (0.86, [160., 4., 0.80, 0.])]
            } else {
                &[(0.00, [171., 4., 0.97, 0.]), (0.14, [170., 6., 0.98, 0.]), (0.25, [158., 34., 0.95, 0.]), (0.35, [122., 42., 0.76, 0.]), (0.42, [84., 20., 0.50, 0.]), (0.48, [100., 5., 0.44, 0.]), (0.56, [142., 4., 0.66, 0.]), (0.66, [170., 3., 0.95, 0.])]
            };
            let elbows: &[(f32, [f32; 3])] = if under { &[(0.05, [1., 0.2, 0.]), (0.28, [1., 0.35, 0.3]), (0.45, [0.6, 0.8, 0.]), (0.75, [0.8, 0.3, -0.5]), (0.9, [1., 0.1, -0.2])] } else { &[(0.05, [1., 0.2, 0.]), (0.32, [1., 0.35, 0.35]), (0.46, [0.75, 0.1, -0.7]), (0.6, [0.9, 0., -0.4])] };
            for k in 0..2 {
                for (u, v) in arms { key(&mut p.arm[k], t(*u), *v) }
                for (u, e) in elbows { key(&mut p.elbow[k], t(*u), [e[0] * SIGN[k], e[1], e[2], 1.]) }
                let wrists: &[(f32, [f32; 3])] = if under { &[(0.05, [0., 0., -30.]), (0.2, [18., 0., -70.]), (0.34, [10., 0., -20.]), (0.45, [-10., 0., 0.]), (0.75, [0., 0., 20.]), (0.9, [0., 0., -20.])] } else { &[(0.05, [0., 0., -30.]), (0.22, [22., 0., -70.]), (0.42, [10., 0., 20.]), (0.6, [0., 0., 0.])] };
                for (u, v) in wrists { key(&mut p.wrist[k], t(*u), *v) }
                for (u, v) in [(0.05, [20., 8.]), (if under { 0.45 } else { 0.42 }, [2., 6.]), (0.72, [12., 8.])] { key(&mut p.shoulder[k], t(u), v) }
                // Drawn up as the hands go forward again, the feet turned out; then round and together, and still.
                let z = if under { 0.12 } else { 0. };
                for (u, v) in [(0.02, [3., 2., 0., 5., 46.]), (0.36 + z, [3., 3., 0., 10., 44.]), (0.47 + z, [22., 12., 6., 74., 20.]), (0.565 + z, [44., 25., -8., 122., -26.]), (0.64 + z, [36., 37., -24., 70., -24.]), (0.71 + z, [12., 24., -8., 20., 16.]), (0.78 + z, [0., 5., 0., 3., 44.])] { key(&mut p.leg[k], t(u), v) }
            }
            if under {
                for (u, v) in [(0.0, [88., 0., 0.]), (0.2, [84., 0., 0.]), (0.4, [93., 0., 0.]), (0.7, [86., 0., 0.]), (0.85, [90., 0., 0.])] { key(&mut p.pelvis, t(u), v) }
                for (u, v) in [(0.05, [-2., 0., 0.]), (0.24, [-9., 0., 0.]), (0.42, [3., 0., 0.]), (0.70, [9., 0., 0.]), (0.86, [2., 0., 0.])] { key(&mut p.chest, t(u), v) }
                for (u, v) in [(0.0, [72., 0., 0.]), (0.25, [52., 0., 0.]), (0.5, [66., 0., 0.]), (0.75, [60., 0., 0.])] { key(&mut p.head, t(u), v) }
            } else {
                // The hands' sweep in lifts the chest out for the breath, the arms thrown forward lay it down again.
                for (u, v) in [(0.0, [87., 0., 0.]), (0.2, [84., 0., 0.]), (0.36, [73., 0., 0.]), (0.47, [62., 0., 0.]), (0.58, [71., 0., 0.]), (0.72, [88., 0., 0.])] { key(&mut p.pelvis, t(u), v) }
                for (u, v) in [(0.05, [-2., 0., 0.]), (0.30, [-12., 0., 0.]), (0.46, [-20., 0., 0.]), (0.60, [-4., 0., 0.]), (0.72, [5., 0., 0.])] { key(&mut p.chest, t(u), v) }
                for (u, v) in [(0.05, [74., 0., 0.]), (0.28, [44., 0., 0.]), (0.44, [8., 0., 0.]), (0.53, [16., 0., 0.]), (0.68, [70., 0., 0.])] { key(&mut p.head, t(u), v) }
                say("splash", 0.60, 0);
            }
            // Sent on by each stroke and each kick, slowest as the legs are drawn up.
            let surge: &[(f32, f32, f32)] = if under { &[(0.0, -0.05, 0.), (0.22, 0.03, 0.01), (0.42, -0.06, 0.03), (0.62, -0.03, 0.), (0.74, 0.08, -0.02), (0.9, 0.03, 0.)] } else { &[(0.0, -0.06, -0.01), (0.2, -0.01, 0.), (0.36, 0.0, 0.0), (0.47, 0.02, -0.03), (0.60, 0.12, -0.06), (0.74, 0.01, -0.035), (0.88, -0.07, -0.02)] };
            for (u, y, z) in surge { key(&mut p.hips, t(*u), at(*u, 0., *y, deep + z)) }
        }
    }
    let mut made = Made { did: json!({"swim": what, "speed": speed, "a_stroke_every_s": (end * 100.).round() / 100., "surface": (top * 100.).round() / 100.}), events, floor: Some(None), ..Made::default() };
    made.roam = Roamed { borne: vec![([0., end as f32], Borne::Water)], water: Some(top), ..Roamed::default() };
    made.part = p;
    Ok(made)
}

/// From the edge of something, head first: a crouch, the arms thrown up and on, the body folded over the top of
/// the leap, long and straight as the hands open the water, and levelled out under it.
fn dive(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let (size, w) = (d.size, d.slow);
    if s.looped { return Err("swim(\"dive\") is done once: clip(…) without loop=True".into()) }
    let high = r.high.unwrap_or(0.5 * f64::from(size)) as f32;
    if high > 5. * size { return Err(format!("swim(\"dive\"): {high:.1} m over the water is a tower: up to {:.1} m", 5. * size)) }
    let stand = d.mid[2] * 0.985;
    let start = s.feet[0];
    let ends = [0, 1].map(|k| d.soles[k].under(9).iter().map(|p| p[1]).fold((f32::MAX, f32::MIN), |(a, b), y| (a.min(y), b.max(y))));
    let edge = [0, 1].map(|k| start[k].0[1] + ends[k].0).into_iter().fold(f32::MAX, f32::min) - 0.015 * size;
    let mid = d.mid[1];
    let (crouch, off) = (0.50 * w, 0.80 * w);
    let mut p = Part::new(0.);
    p.calm = 0.06 * w;
    // Hands first at the water: its hips are then so far over it and behind.
    let steep = (46. + 5. * high / size).min(68.);
    let long = 1.02 * size;
    let slope = steep.to_radians();
    let from = [0., mid - 0.42 * size, stand * 0.90];
    let into = -high + long * slope.sin();
    let up: f64 = (1.9 * f64::from(size).sqrt()).max(0.);
    // How long until the hips are down there.
    let air = (up + (up * up + 2. * G * f64::from((from[2] - into).max(0.02))).sqrt()) / G;
    let on = 2.6 * size.sqrt() * air as f32;
    let hit = off + air;
    key(&mut p.hips, 0., [0., mid, stand]);
    key(&mut p.hips, 0.2 * w, [0., mid + 0.005 * size, stand * 0.99]);
    key(&mut p.hips, crouch, [0., mid + 0.03 * size, stand - 0.27 * size]);
    key(&mut p.hips, 0.68 * w, [0., mid - 0.20 * size, stand - 0.13 * size]);
    thrown(&mut p, off, air, from, [0., from[1] - on, 0.], up);
    let y = from[1] - on;
    // In along its own line, slowed by the water, and level.
    let deep = -high - (0.55 * size + 0.10 * high).min(1.6 * size);
    let level = hit + 0.62 * w;
    key(&mut p.hips, hit + 0.13 * w, [0., y - 0.50 * size, into - 0.62 * size]);
    key(&mut p.hips, hit + 0.32 * w, [0., y - 1.10 * size, deep - 0.18 * size]);
    key(&mut p.hips, level, [0., y - 1.90 * size, deep - 0.22 * size]);
    let end = level + 0.5 * w;
    key(&mut p.hips, end, [0., y - 2.75 * size, deep - 0.10 * size]);
    p.seconds = end;
    // ---- the feet stay on the edge until the legs are straight
    for k in 0..2 {
        p.steps[k].push(Step { yaw: start[k].1, strike: 0., push: 52., heel: 0.72, free: Some(0.13 * w), ..Step::new(-0.3 * w, off, start[k].0) });
        for (t, v) in [(off, [-24., 2., 0., 8., 46.]), (off + 0.35 * air, [16., 2., 0., 14., 50.]), (off + 0.6 * air, [20., 1., 0., 8., 52.]), (hit, [0., 1., 0., 3., 54.]), (hit + 0.35 * w, [-10., 1., 0., 14., 52.]), (level, [6., 3., 0., 6., 48.]), (end, [3., 2., 0., 5., 46.])] { key(&mut p.leg[k], t, v) }
        // Back behind it, then thrown up past the ears, and there they stay.
        for (t, v) in [(0., HANG), (0.24 * w, [34., 8., 0.94, 8.]), (crouch - 0.09 * w, [-50., 10., 0.97, 6.]), (0.66 * w, [40., 8., 0.95, 8.]), (off + 0.05 * w, [150., 5., 0.97, 6.]), (off + 0.5 * air, [160., 3., 0.985, 4.]), (hit, [174., 1., 0.99, 2.]), (level, [172., 3., 0.98, 2.]), (end, [172., 3., 0.98, 2.])] { key(&mut p.arm[k], t, v) }
        for (t, v) in [(0., [0., 0.]), (crouch, [-2., -4.]), (off + 0.4 * air, [16., 8.]), (hit, [22., 8.]), (end, [20., 8.])] { key(&mut p.shoulder[k], t, v) }
        for (t, v) in [(0., [8., 0., 14.]), (off, [0., 0., -20.]), (hit, [0., 0., -30.]), (end, [0., 0., -30.])] { key(&mut p.wrist[k], t, v) }
    }
    // ---- over it goes: folded in the hips on top of the leap, long as it goes in
    let line = 90. + steep;
    for (t, v) in [(0., 0.), (0.2 * w, 1.), (crouch, 38.), (0.68 * w, 42.), (off, 56.), (off + 0.35 * air, 86.), (off + 0.62 * air, 112.), (hit, line), (hit + 0.13 * w, line - 3.), (hit + 0.34 * w, 103.), (level, 84.), (end, 88.)] { key(&mut p.pelvis, t, [v, 0., 0.]) }
    for (t, v) in [(0., 2.), (crouch, 20.), (off, -4.), (off + 0.45 * air, 16.), (hit, 2.), (hit + 0.28 * w, -16.), (level, -4.), (end, -2.)] { key(&mut p.chest, t, [v, 0., 0.]) }
    for (t, v) in [(0., 2.), (0.2 * w, 20.), (crouch, 26.), (off, 44.), (off + 0.5 * air, 104.), (hit, line + 2.), (hit + 0.3 * w, 78.), (level, 60.), (end, 72.)] { key(&mut p.head, t, [v, 0., 0.]) }
    for (t, at) in [(0., [0.; 3]), (crouch, [0.; 3]), (off, [0., from[1] - mid, 0.]), (hit, [0., y - mid, into - stand]), (end, [0., y - 2.75 * size - mid, -high - surface(s)])] { put_root(&mut p, t, at) }
    let paddle = hand::ready("flat");
    p.open = [paddle; 2];
    let mut made = Made { did: json!({"swim": "dive", "high": high, "leaves_at_s": (off * 100.).round() / 100., "in_at_s": (hit * 100.).round() / 100.}), ..Made::default() };
    made.events = vec![Event { name: "jump".into(), t: off as f32, long: None, bone: None }, Event { name: "splash".into(), t: hit as f32, long: None, bone: d.arms[0].map(|a| d.f.joints[a[2]].name.clone()) }];
    made.things.push(("pier".into(), build::block([-0.8 * size, edge, -high - 0.12 * size], [0.8 * size, edge + 1.5 * size, 0.])));
    made.floor = Some(None);
    made.roam = Roamed { under: Some(super::ground::Under::Scene), borne: vec![([off as f32, hit as f32], Borne::Air), ([hit as f32, end as f32 + 0.1], Borne::Water)], water: Some(-high), pit: Some(-edge), ..Roamed::default() };
    made.part = p;
    Ok(made)
}

fn put_root(p: &mut Part, t: f64, at: [f32; 3]) { key(&mut p.root, t, at) }

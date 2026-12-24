//! In the air: hanging in it, going through it, gliding, falling out of control or spread to the wind, under a
//! parachute, and on wings. Nothing holds still in it: the whole body rides up and down, what is light trails,
//! and each limb moves in a time of its own, so that no two of them come round together but at the loop's end.

use super::super::acting::doll::{Doll, SIGN};
use super::body::{key, Hold, Part, Step};
use super::ledge::quiet;
use super::{Borne, Made, Roam, Roamed, Scene};
use crate::rig::acting::Event;
use crate::rig::hand;
use serde_json::json;
use std::f32::consts::TAU;

fn wave(x: f32) -> f32 { (x * TAU).sin() }

/// Hung in the air at `u` of the loop, so high over standing: what "hover" is all through, and take_off ends in.
fn hover(d: &Doll, p: &mut Part, t: f64, u: f32, up: f32) {
    let size = d.size;
    key(&mut p.hips, t, [0.012 * size * wave(u + 0.2), d.mid[1] + 0.012 * size * wave(2. * u + 0.3), d.mid[2] + up + 0.032 * size * wave(u)]);
    key(&mut p.pelvis, t, [9. + 2. * wave(u + 0.62), 1.5 * wave(u + 0.1), 1.5 * wave(u + 0.45)]);
    key(&mut p.chest, t, [-5. + 2.5 * wave(u + 0.78), -2. * wave(u + 0.2), -1.5 * wave(u + 0.55)]);
    key(&mut p.head, t, [7. + 2. * wave(u + 0.9), 2.5 * wave(u + 0.35), 0.]);
    for k in 0..2 {
        // The arms lag behind the rise and fall as a bird's wings do, a little; so do the legs.
        let v = u + if k == 0 { 0.70 } else { 0.64 };
        key(&mut p.arm[k], t, [6. + 4. * wave(v + 0.1), 31. + 5. * wave(v), 0.90 + 0.02 * wave(v + 0.2), 16.]);
        key(&mut p.wrist[k], t, [-14. - 9. * wave(v + 0.85), 0., -34.]);
        key(&mut p.shoulder[k], t, [3. + 2.5 * wave(v), 0.]);
        let (flex, knee) = if k == 1 { (31., 62.) } else { (4., 20.) };
        key(&mut p.leg[k], t, [flex + 4. * wave(v + 0.12), 5., 4., knee + 6. * wave(v + 0.95), 34. + 5. * wave(v + 0.8)]);
    }
}

/// Wings, from the shoulder out, of one side.
fn wings(d: &Doll, side: &str) -> Vec<usize> {
    d.f.joints.iter().enumerate().filter(|(_, j)| { let n = j.name.to_lowercase(); n.contains("wing") && n.ends_with(side) }).map(|(j, _)| j).collect()
}

pub fn fly(s: &Scene, r: &Roam) -> Result<Made, String> {
    let what = r.part.as_str();
    let d = s.d;
    let (size, w) = (d.size, d.slow);
    let once = matches!(what, "take_off" | "land");
    if once && s.looped { return Err(format!("fly({what:?}) is done once: clip(…) without loop=True")) }
    if !once && !s.looped { return Err(format!("fly({what:?}) goes round and round: clip(…, loop=True); \"take_off\" and \"land\" are done once")) }
    if once { return rise(s, r, what == "land") }
    let own = [wings(d, "_l"), wings(d, "_r")];
    let winged = own.iter().all(|w| !w.is_empty());
    if what == "flap" && !winged { return Err("fly(\"flap\") beats wings: this body has no bones named wing…_l and wing…_r (f.bone(\"wing_01_l\", at=…, parent=\"spine_05\"), a chain of two or three a side); \"forward\" and \"glide\" need none".into()) }
    let usual = match what { "hover" => 3.2, "forward" => 2.4, "glide" => 4., "flap" => 0.95, "fall" => 1.5, "skydive" => 3., _ => 3.6 } * w;
    let end = r.seconds.unwrap_or(usual);
    if !(0.4 * w..=20.).contains(&end) { return Err(format!("fly({what:?}) takes {:.1} to 20 seconds a loop, not {end:.2}", 0.4 * w)) }
    let speed = match what { "forward" => r.speed.unwrap_or(12.), "glide" => r.speed.unwrap_or(9.), "flap" => r.speed.unwrap_or(7.), _ => 0. } as f32;
    let bank = r.bank.unwrap_or(0.) as f32;
    let mut p = Part::new(end);
    p.round = true;
    p.goes = [0., -speed * end as f32, 0.];
    p.root = vec![(0., [0.; 3], crate::recipe::Ease::Smooth)];
    let mid = d.mid;
    const N: usize = 16;
    for i in 0..N {
        let u = i as f32 / N as f32;
        let t = f64::from(u) * end;
        let on = -speed * t as f32;
        let hips = |x: f32, y: f32, z: f32| [mid[0] + x * size, mid[1] + y * size + on, mid[2] + z * size];
        match what {
            "hover" => hover(d, &mut p, t, u, 0.),
            "forward" => {
                // Long and hard into the wind, the chest up, the legs trailing; it only trembles.
                let ahead = r.way == "ahead";
                key(&mut p.hips, t, hips(0.02 * wave(u + 0.25), 0.01 * wave(2. * u), 0.035 * wave(u)));
                key(&mut p.pelvis, t, [80. + 2.5 * wave(u + 0.3), 0., bank + 2.5 * wave(u + 0.1)]);
                // Into a turn the back bends and the shoulders go first.
                key(&mut p.chest, t, [-13. + 1.8 * wave(u + 0.45), bank * -0.16, bank * 0.10 + 1.2 * wave(u)]);
                key(&mut p.head, t, [22. + 1.5 * wave(u + 0.6), bank * 0.45, bank * 0.55]);
                for a in 0..2 {
                    let v = 2. * u + 0.13 * a as f32;
                    // The inner arm comes out a little in a turn, to steer.
                    let inner = (bank * SIGN[a] / 60.).clamp(0., 1.);
                    let first = ahead && a == 1;
                    key(&mut p.arm[a], t, if first { [168. + 1.2 * wave(v), 5., 0.97, 8.] } else { [-7. + 1.5 * wave(v + 0.3), 15. + 14. * inner + 1.5 * wave(v), 0.965, 8.] });
                    key(&mut p.wrist[a], t, if first { [0., 0., -30.] } else { [-6. + 3. * wave(v + 0.5), 0., 6.] });
                    key(&mut p.shoulder[a], t, if first { [18., 10.] } else { [-3., -6.] });
                    let bent = if a == 1 { 17. } else { 3. };
                    key(&mut p.leg[a], t, [-5. + bent * 0.7 + 1.5 * wave(v + 0.15), 2.5, 0., 7. + bent * 1.6 + 2.5 * wave(v + 0.55), 46. + 2. * wave(v)]);
                }
            }
            "glide" => {
                key(&mut p.hips, t, hips(0.035 * wave(u + 0.3), 0., 0.05 * wave(u)));
                key(&mut p.pelvis, t, [77. + 3. * wave(u + 0.27), 0., bank + 5. * wave(u + 0.05)]);
                key(&mut p.chest, t, [-15. + 2. * wave(u + 0.5), bank * -0.12, bank * 0.10 + 2. * wave(u + 0.2)]);
                key(&mut p.head, t, [26. + 2. * wave(u + 0.4), bank * 0.45 + 3. * wave(u + 0.7), bank * 0.45]);
                for a in 0..2 {
                    // One hand down as the other is up, to keep its balance on the air.
                    let v = u + 0.5 * a as f32;
                    let b = bank * SIGN[a] / 12.;
                    key(&mut p.arm[a], t, if winged { [-6., 16. + 2. * wave(v), 0.95, 8.] } else { [-32. + 6. * wave(v + 0.1) - b, 82. + 4. * wave(v + 0.3), 0.965 + 0.01 * wave(v), 10.] });
                    key(&mut p.wrist[a], t, if winged { [-4., 0., 8.] } else { [-5. + 7. * wave(v + 0.85), 0., -62.] });
                    key(&mut p.shoulder[a], t, [if winged { 0. } else { 7. } + 2. * wave(v), 0.]);
                    key(&mut p.leg[a], t, [-7. + 2.5 * wave(u + 0.4 + 0.1 * a as f32), 3.5, 0., 8. + 3. * wave(u + 0.62 + 0.1 * a as f32), 44.]);
                }
            }
            "flap" => {
                // The body goes up as the wings come down, and sinks as they are drawn up again.
                let lift = wave(u + 0.02);
                key(&mut p.hips, t, hips(0., 0.03 * wave(u + 0.25), 0.075 * lift));
                key(&mut p.pelvis, t, [58. + 5. * wave(u + 0.80), 0., bank]);
                key(&mut p.chest, t, [-14. + 5. * wave(u + 0.55), bank * -0.12, bank * 0.1]);
                key(&mut p.head, t, [18. + 2. * wave(u + 0.3), bank * 0.4, bank * 0.45]);
                for a in 0..2 {
                    let v = u + 0.04 * a as f32;
                    key(&mut p.arm[a], t, [2. + 5. * wave(v + 0.7), 17. + 4. * wave(v + 0.55), 0.90, 14.]);
                    key(&mut p.wrist[a], t, [-6. + 6. * wave(v + 0.4), 0., 10.]);
                    key(&mut p.shoulder[a], t, [5. * wave(v + 0.5), 0.]);
                    key(&mut p.leg[a], t, [8. + 7. * wave(v + 0.62), 3., 0., 24. + 9. * wave(v + 0.42), 42.]);
                }
            }
            "fall" => {
                // On its back or nearly, clawing for hold that is not there: big slow circles of the arms, legs that run.
                let f = r.power as f32;
                key(&mut p.hips, t, hips(0.03 * wave(u + 0.2), 0., 0.03 * wave(2. * u)));
                key(&mut p.pelvis, t, [-26. + 11. * f * wave(u + 0.1), 9. * f * wave(u + 0.4), 11. * f * wave(u + 0.65)]);
                key(&mut p.chest, t, [12. + 11. * f * wave(u + 0.42), 15. * f * wave(u + 0.62), 6. * f * wave(u + 0.2)]);
                key(&mut p.head, t, [8. + 9. * wave(u + 0.55), 12. * wave(u + 0.75), 6. * wave(u + 0.3)]);
                for a in 0..2 {
                    let v = u + if a == 0 { 0. } else { 0.42 };
                    key(&mut p.arm[a], t, [96. + 46. * f * wave(v), 48. + 30. * f * wave(v + 0.27), 0.80 + 0.12 * wave(v + 0.6), 26.]);
                    key(&mut p.wrist[a], t, [-10. + 26. * wave(v + 0.8), 0., -34. + 20. * wave(v + 0.3)]);
                    key(&mut p.shoulder[a], t, [8. + 7. * wave(v + 0.05), 4.]);
                    let v = u + if a == 0 { 0.30 } else { 0.84 };
                    key(&mut p.leg[a], t, [48. + 36. * f * wave(v), 14. + 7. * wave(v + 0.4), 5., 66. + 36. * f * wave(v + 0.70), 18. + 12. * wave(v + 0.2)]);
                }
            }
            "skydive" => {
                // Arched over its hips with all four held up by the wind.
                key(&mut p.hips, t, hips(0.035 * wave(u + 0.2), 0.02 * wave(u + 0.6), 0.03 * wave(u)));
                key(&mut p.pelvis, t, [83. + 2.5 * wave(u + 0.3), 0., bank + 3.5 * wave(u + 0.12)]);
                key(&mut p.chest, t, [-24. + 2. * wave(u + 0.4), 2. * wave(u + 0.3) - bank * 0.1, 1.5 * wave(u + 0.7)]);
                key(&mut p.head, t, [28. + 3. * wave(u + 0.5), 7. * wave(u + 0.8) + bank * 0.4, 0.]);
                for a in 0..2 {
                    let v = 2. * u + 0.23 * a as f32;
                    key(&mut p.arm[a], t, [212. + 3. * wave(v), 60. + 2.5 * wave(v + 0.3), 0.76 + 0.015 * wave(v + 0.5), 0.]);
                    key(&mut p.elbow[a], t, [0.62 * SIGN[a], -0.25, -0.75, 1.]);
                    key(&mut p.wrist[a], t, [-12. + 7. * wave(v + 0.6), 0., -20.]);
                    key(&mut p.shoulder[a], t, [9., -7.]);
                    key(&mut p.leg[a], t, [-13. + 2.5 * wave(v + 0.2), 17., -6., 47. + 4. * wave(v + 0.7), 30. + 5. * wave(v + 0.4)]);
                }
            }
            _ => {
                // It hangs in the harness and swings under it, legs a little behind.
                let a = wave(u);
                key(&mut p.hips, t, hips(0.05 * wave(u + 0.1) - bank * 0.0035, -0.085 * a, 0.018 * wave(2. * u + 0.25)));
                key(&mut p.pelvis, t, [4. + 6. * a, 3. * wave(u + 0.35), bank * 0.6 + 2.5 * wave(u + 0.1)]);
                key(&mut p.chest, t, [4. - 2. * a, -2. * wave(u + 0.4), -bank * 0.15]);
                key(&mut p.head, t, [17. + 3. * wave(u + 0.6), 9. * wave(u + 0.8) + bank * 0.5, 0.]);
                for h in 0..2 {
                    let pull = (bank * SIGN[h] / 40.).clamp(0., 1.);
                    key(&mut p.arm[h], t, [166. - 26. * pull + 2. * wave(u + 0.3), 12. + 1.5 * wave(u + 0.15 * h as f32), 0.80 - 0.26 * pull, 22.]);
                    key(&mut p.wrist[h], t, [6., 0., -40.]);
                    key(&mut p.shoulder[h], t, [12., 0.]);
                    let v = u + 0.80 + 0.07 * h as f32;
                    key(&mut p.leg[h], t, [15. + 6. * wave(v) + 6. * h as f32, 6., 4., 24. + 7. * wave(v + 0.85) + 7. * h as f32, 27. + 4. * wave(v)]);
                }
            }
        }
        if winged && matches!(what, "flap" | "glide" | "hover" | "forward") {
            for (a, bones) in own.iter().enumerate() {
                let m = SIGN[a];
                for (n, j) in bones.iter().enumerate() {
                    // Down with it all spread, up folded; each joint out comes after the one before it.
                    let lag = 0.075 * n as f32;
                    let (beat, high) = match what { "flap" => (1., 1.), "hover" => (2., 0.62), _ => (1., 0.10) };
                    let x = beat * u + 0.27 - lag;
                    let much = if n == 0 { 40. } else { 17. } * high;
                    let fold = if n == 0 { 9. } else { 24. } * high * (0.5 + 0.5 * wave(beat * u + 0.02 - lag)).powi(2);
                    let up = wave(x) * much + if n == 0 { 6. } else { 0. };
                    // Raised is tipped away from its own side; folded is drawn back.
                    if i == 0 { p.more.push((*j, Vec::new())) }
                    let own = p.more.iter_mut().find(|b| b.0 == *j);
                    if let Some((_, keys)) = own { key(keys, t, [0., -m * fold, -m * up]) }
                }
            }
        }
    }
    p.open = match what {
        "forward" => [hand::ready("flat"), if r.way == "ahead" { hand::ready("fist") } else { hand::ready("flat") }],
        "parachute" => [hand::ready("fist"); 2],
        "fall" => [hand::ready("spread"); 2],
        "glide" | "skydive" => [hand::ready("open"); 2],
        _ => [None; 2],
    };
    let mut events = Vec::new();
    if winged && what == "flap" { events.push(Event { name: "flap".into(), t: 0.02, long: None, bone: own[0].first().map(|j| d.f.joints[*j].name.clone()) }) }
    let mut made = Made { did: json!({"fly": what, "speed": speed, "bank": bank, "wings": winged}), events, floor: Some(None), ..Made::default() };
    made.roam = Roamed { borne: vec![([0., end as f32], Borne::Air)], ..Roamed::default() };
    made.part = p;
    Ok(made)
}

/// Off the ground into the air, or out of it onto the ground.
fn rise(s: &Scene, r: &Roam, land: bool) -> Result<Made, String> {
    let d = s.d;
    let (size, w) = (d.size, d.slow);
    let high = r.high.unwrap_or(1.2 * f64::from(size)) as f32;
    let stand = d.mid[2] * 0.985;
    let mut p = Part::new(0.);
    p.calm = 0.08 * w;
    let foot = |k: usize| { let (x, yaw) = s.feet[usize::from(land)][k]; Step { yaw, ..Step::new(0., 1., x) }.flat(d, k) };
    let ball = |k: usize, tip: f32| {
        let h = foot(k);
        let [by, up] = d.soles[k].roll(f64::from(tip));
        super::super::math::Trs { t: relay_mesh::math::add(h.t, super::super::math::turn(h.r, [0., by, up - d.soles[k].roll(0.)[1]])), r: super::super::math::norm(super::super::math::qmul(h.r, super::body::deg(super::body::LEFT, tip))), s: [1.; 3] }
    };
    let (end, off);
    let say = |name: &str, t: f64, k: Option<usize>| Event { name: name.into(), t: t as f32, long: None, bone: k.map(|k| d.f.joints[d.legs[k][2]].name.clone()) };
    let mut events = Vec::new();
    if !land {
        // Down, a push through to the toes, fast at first and slower as it comes to hang there, a little past.
        let crouch = 0.45 * w;
        off = 0.70 * w;
        let up = (0.75 + 0.35 * (high / size).sqrt()) * w as f32;
        end = off + f64::from(up) + 0.35 * w;
        quiet(&mut p, 0.);
        key(&mut p.hips, 0., [0., d.mid[1], stand]);
        key(&mut p.hips, crouch, [0., d.mid[1] + 0.03 * size, stand - 0.24 * size]);
        key(&mut p.hips, off, [0., d.mid[1] - 0.01 * size, stand + 0.05 * size]);
        for (x, z) in [(0.18, 0.40), (0.42, 0.76), (0.78, 1.0)] { key(&mut p.hips, off + x * f64::from(up), [0., d.mid[1], d.mid[2] + high * z + if z == 1. { 0.05 * size } else { 0. }]) }
        for (t, v, c, h) in [(crouch, 27., 17., 12.), (off, -3., -9., -16.), (off + 0.35 * f64::from(up), -2., -8., -14.), (off + 0.8 * f64::from(up), 6., -4., 4.)] { key(&mut p.pelvis, t, [v, 0., 0.]); key(&mut p.chest, t, [c, 0., 0.]); key(&mut p.head, t, [h, 0., 0.]) }
        for k in 0..2 {
            p.holds[2 + k].push(Hold { out: [0.2 * SIGN[k], -1., 0.], ..Hold::new(-1., off - 0.18 * w, foot(k), [0.; 3]) });
            p.holds[2 + k].push(Hold { loose: true, near: 0.18 * w, bent: 38., ..Hold::new(off, off, ball(k, 44.), [0.1 * SIGN[k], -1., 0.]) });
            for (t, v) in [(off, [-3., 3., 2., 6., 48.]), (off + 0.35 * f64::from(up), [-4., 3., 2., 8., 52.]), (off + 0.7 * f64::from(up), [if k == 1 { 18. } else { 0. }, 4., 3., if k == 1 { 36. } else { 14. }, 42.])] { key(&mut p.leg[k], t, v) }
            // Drawn back in the crouch, thrown down past the hips and trailing as it goes up.
            for (t, v) in [(crouch, [-34., 24., 0.86, 14.]), (off, [16., 16., 0.92, 12.]), (off + 0.3 * f64::from(up), [-4., 12., 0.97, 8.]), (off + 0.75 * f64::from(up), [4., 35., 0.90, 16.])] { key(&mut p.arm[k], t, v) }
        }
        hover(d, &mut p, end, 0., high);
        events.push(say("jump", off, None));
        for (t, z) in [(off, 0.), (end - 0.2 * w, high)] { key(&mut p.root, t, [0., 0., z]) }
        p.root[0].2 = crate::recipe::Ease::Smooth;
    } else {
        // It comes down slower and slower, feet first, a leg ahead to meet the ground, and gives in the knees.
        off = (0.70 + 0.45 * f64::from(high / size).sqrt()) * w;
        let give = off + 0.24 * w;
        end = give + 0.72 * w;
        hover(d, &mut p, 0., 0., high);
        key(&mut p.hips, 0.12 * w, [0., d.mid[1], d.mid[2] + high]);
        key(&mut p.hips, off * 0.62, [0., d.mid[1], d.mid[2] + high * 0.42]);
        key(&mut p.hips, off, [0., d.mid[1], stand + 0.035 * size]);
        key(&mut p.hips, give, [0., d.mid[1] + 0.015 * size, stand - 0.17 * size]);
        key(&mut p.hips, end - 0.18 * w, [0., d.mid[1], stand * 1.001]);
        key(&mut p.hips, end, [0., d.mid[1], stand]);
        for (t, v, c, h) in [(off * 0.6, 2., -3., 24.), (off, 3., 2., 26.), (give + 0.03 * w, 17., 13., 20.), (end - 0.25 * w, 1., 0., 2.)] { key(&mut p.pelvis, t, [v, 0., 0.]); key(&mut p.chest, t + 0.03 * w, [c, 0., 0.]); key(&mut p.head, t, [h, 0., 0.]) }
        for k in 0..2 {
            let at = off + if k == 0 { 0. } else { 0.07 * w };
            p.holds[2 + k].push(Hold { near: 0.30 * w, bent: 28., ..Hold::new(at, at, ball(k, 32.), [0.15 * SIGN[k], -1., 0.]) });
            p.holds[2 + k].push(Hold::new(at + 0.12 * w, end + 1., foot(k), [0.22 * SIGN[k], -1., 0.]));
            for (t, v) in [(off * 0.55, [if k == 1 { 16. } else { 2. }, 4., 3., if k == 1 { 34. } else { 16. }, 38.]), (off, [10., 3., 2., 18., 32.])] { key(&mut p.leg[k], t, v) }
            for (t, v) in [(off * 0.55, [10., 46., 0.92, 14.]), (off, [16., 50., 0.90, 16.]), (give, [22., 32., 0.86, 18.])] { key(&mut p.arm[k], t, v) }
            events.push(say("footstep", at, Some(k)));
        }
        quiet(&mut p, end);
        for (t, z) in [(0., high), (off, 0.)] { key(&mut p.root, t, [0., 0., z]) }
    }
    p.seconds = end;
    let air = if land { [0., off as f32] } else { [off as f32, end as f32 + 0.1] };
    let mut made = Made { did: json!({"fly": r.part, "high": high}), events, ..Made::default() };
    made.roam = Roamed { borne: vec![(air, Borne::Air)], ..Roamed::default() };
    made.part = p;
    Ok(made)
}

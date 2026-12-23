//! Over a low wall at a run, from the moment the left foot lands to the next time it does: a short step, a
//! long one off the right foot, the right hand on top as the hips go by beside it, both legs thrown past on the
//! other side; the hand pushes the body straight again and the left foot lands running.

use super::super::acting::doll::SIGN;
use super::super::math::{Trs, STILL};
use super::body::{key, Hold, Part, Step};
use super::ledge::{thrown, G};
use super::{build, hold, Borne, Made, Roam, Roamed, Scene};
use crate::rig::acting::Event;
use serde_json::json;

pub fn vault(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let (size, w) = (d.size, d.slow);
    if s.looped { return Err("climb(\"vault\") is done once: clip(…) without loop=True".into()) }
    let high = r.high.unwrap_or(0.95 * f64::from(size)) as f32;
    let deep = r.deep.unwrap_or(0.24 * f64::from(size)) as f32;
    let speed = r.speed.unwrap_or(3.6 * f64::from(size).sqrt()) as f32;
    let k = size.sqrt();
    if !(0.55 * size..=1.25 * size).contains(&high) { return Err(format!("climb(\"vault\") goes over {:.2} to {:.2} m, not {high:.2}: higher is climb(\"mantle\"), lower a jump", 0.55 * size, 1.25 * size)) }
    if deep > 0.7 * size { return Err(format!("climb(\"vault\"): {deep:.2} m is too deep to go over at once, up to {:.2}: climb(\"mantle\")", 0.7 * size)) }
    if !(2.85 * k..=6. * k).contains(&speed) { return Err(format!("climb(\"vault\") `speed` is {:.1} to {:.1} m/s: it is run at", 2.85 * k, 6. * k)) }
    let stand = d.mid[2] * 0.985;
    // ---- when
    let (second, off) = (0.25 * w, 0.46 * w);
    let z0 = stand + 0.03 * size;
    let z1 = stand * 0.955;
    let apex = (high + 0.40 * size).max(z0 + 0.05 * size);
    let up = f64::from(2. * G as f32 * (apex - z0)).sqrt();
    let (rise, fall) = (up / G, f64::from(2. * (apex - z1) / G as f32).sqrt());
    let end = off + rise + fall;
    let mid = off + rise;
    let y = |t: f64| d.mid[1] - speed * t as f32;
    let wall = y(mid) - 0.19 * size;
    let ahead = 0.27 * size;

    let mut p = Part::new(end);
    (p.calm, p.over) = (0.05 * w, true);
    // ---- the feet
    let foot = |k: usize, t: f64, z: f32| [SIGN[k] * d.half * 0.55, y(t) - ahead - d.mid[1] + d.home(k)[1] + 0.02 * size, z];
    let run = |k: usize, from: f64, to: f64| Step { strike: 8., push: 48., hang: 10., heel: 0.4, lift: 0.10 * size, ..Step::new(from, to, foot(k, from, 0.)) };
    p.steps[0].push(Step { free: Some(0.2 * w), ..run(0, 0., 0.17 * w) });
    p.steps[0].push(run(0, end, end + 0.2 * w));
    // The right one comes from its last push far behind.
    p.steps[1].push(run(1, second - 0.56 * w, second - 0.37 * w));
    p.steps[1].push(Step { push: 54., heel: 0.5, free: Some(0.15 * w), strike: -6., ..run(1, second, off) });
    // ---- the hips: lower into the long step, then thrown
    for (t, z) in [(0., 0.955), (0.09 * w, 0.925), (0.205 * w, 0.955), (0.33 * w, 0.905)] { key(&mut p.hips, t, [0., y(t), stand * z]) }
    thrown(&mut p, off, end - off, [0., y(off), z0], [0., y(end), z1], up);
    let n = p.hips.len();
    for h in &mut p.hips[n - 9..] {
        // To the side of the hand and back.
        let x = ((h.0 - off) / (end - off)) as f32;
        h.1[0] = 0.10 * size * (std::f32::consts::PI * x).sin();
    }
    // ---- the hand
    let at = [-0.17 * size, wall, high];
    let (on, gone) = (mid - 0.13 * w, mid + 0.10 * w);
    if let Some(f) = hold::flat(s, 1, 25.) {
        p.holds[1].push(Hold { bent: 1., near: 0.22 * w, over: [0., 0.03 * size, 0.10 * size], fingers: Some((f.shut, f.open)), ..Hold::new(on, gone, f.at.at(at), [-0.8, 0.6, 0.1]) });
    } else { p.holds[1].push(Hold { near: 0.16 * w, ..Hold::new(on, gone, Trs { t: at, r: STILL, s: [1.; 3] }, [-0.8, 0.6, 0.1]) }) }
    // ---- the legs, thrown to the left over it, the left one first
    let u = |x: f64| off + x * (end - off);
    for (t, v) in [(0.20 * w, [-22., 4., 4., 60., 30.]), (0.36 * w, [48., 18., 8., 108., 10.]), (u(0.01), [102., 38., 12., 80., 8.]), (u(0.13), [114., 48., 12., 20., 12.]), (u(0.38), [102., 48., 10., 24., 14.]), (u(0.68), [66., 26., 4., 40., 6.]), (end, [30., 5., 4., 22., 0.])] { key(&mut p.leg[0], t, v) }
    for (t, v) in [(off, [-24., 4., 4., 20., 36.]), (u(0.20), [14., -14., 4., 124., 24.]), (u(0.42), [93., -26., 6., 118., 14.]), (u(0.80), [76., -18., 6., 116., 20.]), (u(0.92), [30., 0., 4., 98., 24.]), (end, [-2., 3., 4., 78., 24.])] { key(&mut p.leg[1], t, v) }
    // ---- the trunk goes over the hand
    for (t, v) in [(0., [7., -6., 2.]), (0.12 * w, [8., 2., -3.]), (0.27 * w, [2., 8., 2.]), (off, [6., -4., -12.]), (u(0.45), [20., -14., -42.]), (u(0.80), [16., -8., -16.]), (end, [8., -6., 0.])] { key(&mut p.pelvis, t, v) }
    for (t, v) in [(0., [7., 12., 0.]), (0.27 * w, [5., -13., 0.]), (off, [10., -8., -6.]), (u(0.42), [18., -10., -12.]), (u(0.8), [10., 12., 0.]), (end, [7., 12., 0.])] { key(&mut p.chest, t, v) }
    for (t, v) in [(0., [8., 0., 0.]), (0.28 * w, [22., 0., 0.]), (u(0.4), [16., 0., -14.]), (u(0.8), [12., 0., 0.]), (end, [6., 0., 0.])] { key(&mut p.head, t, v) }
    // The right arm reaches for the top, pushes past the hip and swings through; the left keeps the balance.
    for (t, v) in [(0., [46., 8., 0.62, 22.]), (0.23 * w, [-22., 14., 0.74, 24.]), (on - 0.03 * w, [56., 14., 0.76, 26.]), (gone + 0.12 * w, [-26., 20., 0.90, 20.]), (end, [40., 8., 0.66, 22.])] { key(&mut p.arm[1], t, v) }
    for (t, v) in [(0., [-46., 14., 0.76, 24.]), (0.25 * w, [50., 8., 0.62, 22.]), (off, [70., 26., 0.70, 26.]), (u(0.45), [58., 58., 0.80, 24.]), (u(0.78), [4., 40., 0.80, 24.]), (end, [-42., 16., 0.76, 24.])] { key(&mut p.arm[0], t, v) }
    // Its palm is turned down on the way.
    for (t, v) in [(0.25 * w, [6., 0., 14.]), (on - 0.12 * w, [-34., 0., -50.]), (gone + 0.12 * w, [10., 0., -10.]), (end, [6., 0., 14.])] { key(&mut p.wrist[1], t, v) }
    key(&mut p.shoulder[1], off, [0., 0.]);
    key(&mut p.shoulder[1], mid - 0.05 * w, [10., 6.]);
    key(&mut p.shoulder[1], end, [0., 0.]);
    p.root = vec![(0., [0.; 3], crate::recipe::Ease::Linear), (end, [0., y(end) - d.mid[1], 0.], crate::recipe::Ease::Linear)];

    let bone = |j: usize| Some(d.f.joints[j].name.clone());
    let say = |name: &str, t: f64, bone: Option<String>| Event { name: name.into(), t: t as f32, long: None, bone };
    let mut events = vec![say("footstep", 0., bone(d.legs[0][2])), say("footstep", second, bone(d.legs[1][2])), say("jump", off, None), say("footstep", end, bone(d.legs[0][2]))];
    if let Some(a) = d.arms[1] { events.push(say("grab", on, bone(a[2]))) }
    let wide = r.wide.map_or(2.2 * size, |w| w as f32);
    let mut made = Made { did: json!({"climb": "vault", "high": high, "speed": speed, "hand_at_s": (on * 100.).round() / 100., "lands_at_s": (end * 100.).round() / 100.}), events, ..Made::default() };
    made.things.push(("wall".into(), build::block([-wide / 2., wall - deep / 2., 0.], [wide / 2., wall + deep / 2., high])));
    made.roam = Roamed { under: Some(super::ground::Under::Scene), borne: vec![([off as f32, end as f32], Borne::Air)], ..Roamed::default() };
    made.part = p;
    Ok(made)
}

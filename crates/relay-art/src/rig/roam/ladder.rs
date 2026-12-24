//! Up a ladder and off it at the top: a hand and the foot across from it go together, two rungs at a time, the
//! other two hold. The legs do the work, one after the other; the arms hold the body in, the knees go out past
//! the rails. At the top the hands go flat on the edge and push, the back bends over, a foot comes up between.
//! Going down is the same the other way round, as people do it.

use super::super::acting::doll::SIGN;
use super::super::math::Trs;
use super::body::{key, Hold, Part, Step, HANG, LEFT};
use super::{build, hold, Borne, Made, Roam, Roamed, Scene};
use crate::rig::acting::Event;
use relay_mesh::math::{add, V3};
use relay_mesh::Mesh;
use serde_json::json;

/// Which way an elbow goes that pulls or pushes on something ahead.
pub fn elbow(k: usize) -> V3 { [0.55 * SIGN[k], 0.75, -0.38] }

/// Which way a knee goes on a ladder: out past the rail.
fn knee(k: usize) -> V3 { [0.70 * SIGN[k], -0.70, 0.1] }

pub fn ladder(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let size = d.size;
    let space = r.high.unwrap_or(0.30 * f64::from(size)) as f32;
    // As many rungs a step as suit its legs.
    let by = ((0.30 * size / space).round() as i64).min((0.387 * d.leg / space) as i64).max(1);
    let gap = space * by as f32;
    if gap < 0.225 * size { return Err(format!("climb(\"ladder\"): rungs {space:.2} m apart are too close for its feet: `rung` from {:.2} to {:.2}, or half that, two at a time", 0.225 * size, 0.387 * d.leg)) }
    if gap > 0.387 * d.leg { return Err(format!("climb(\"ladder\"): rungs {space:.2} m apart are too far for legs of {:.2} m: `rung` up to {:.2}", d.leg, 0.387 * d.leg)) }
    let rungs = i64::from(r.count.max(1)) / by;
    let beat = r.speed.map_or(0.72 * d.slow, |v| f64::from(gap) / v);
    if !(0.28 * d.slow..=2.5 * d.slow).contains(&beat) { return Err(format!("climb(\"ladder\") `speed` is {:.2} to {:.2} m/s for this body", f64::from(gap) / (2.5 * d.slow), f64::from(gap) / (0.28 * d.slow))) }
    let thick = 0.016 * size.min(1.3);
    // The rungs are so far ahead of its hips.
    let far = 0.43 * size;
    let plane = d.mid[1] - far;
    let wide = 0.21 * size;
    // How much further up a hand goes than the foot across from it, in steps of the feet.
    let over = (1.30 * size / gap).round() as i64;
    let top = rungs * by;
    // Lower, and its hands would be over the top of it from the floor.
    if !s.looped && space * top as f32 <= 1.98 * size { return Err(format!("climb(\"ladder\"): {} rungs {space:.2} m apart are {:.2} m, which this body reaches over: {} rungs or more, or climb(\"mantle\", high={:.2})", r.count, space * top as f32, (1.98 * size / gap).ceil() as i64 * by, space * top as f32)) }
    let level = |n: i64| n as f32 * gap;
    let grips = [0, 1].map(|k| hold::round(s, k, LEFT, thick, hold::Lay::Away));
    let palms = [0, 1].map(|k| hold::flat(s, k, 20.));
    let hand = |k: usize, n: i64| -> Hold {
        let x = SIGN[k] * 0.125 * size;
        // On the top itself, over the edge.
        let flat = palms[k].filter(|_| !s.looped && n >= rungs);
        let at = flat.map(|p| p.at.at([x * 1.35, plane - 0.105 * size, level(rungs)])).or_else(|| grips[k].map(|g| g.at.at([x, plane, level(n)])));
        // Out of its swing it comes round the rail with room for its fingers.
        Hold { bent: 1., fingers: flat.map(|p| (p.shut, p.open)), over: if s.looped || n > over + 2 { [0., 0.07 * size, 0.] } else { [0., 0.12 * size, 0.05 * size] }, past: if !s.looped && n + 2 >= rungs { 0.09 } else { 0.012 } * size, near: 0.42 * d.slow, come: Some([-0.04 * SIGN[k] * size, 0.28 * size, 0.10 * size]), ..Hold::new(0., 0., at.unwrap_or(Trs { t: [x, plane + 0.05 * size, level(n)], r: super::super::math::STILL, s: [1.; 3] }), elbow(k)) }
    };
    let sole = |k: usize, n: i64| -> Hold { Hold { over: [0.03 * SIGN[k] * size, 0.15 * size, 0.], past: if !s.looped && n + 2 >= rungs { 0.12 } else { 0.06 } * size, ..Hold::new(0., 0., hold::ball(s, k, [SIGN[k] * 0.115 * size, plane, level(n) + thick], -4., 9.), if !s.looped && n + 2 >= rungs { [1.2 * SIGN[k], -0.55, 0.1] } else { knee(k) }) } };
    // The right foot and the left hand first.
    let foot = |j: i64| usize::from(j.rem_euclid(2) == 0);
    let (reach, lift) = (0.62 * beat, 0.66 * beat);
    // Hips over the rung a foot has just come to, along the hips' own way up.
    let stretched = d.leg * 0.965 + d.soles[0].clear(0., 0.) - 0.012 * size;
    let low = stretched - 1.30 * gap;

    let mut p = Part::new(0.);
    p.calm = 0.07 * d.slow;
    let mut events: Vec<Event> = Vec::new();
    let mut say = |name: &str, t: f64, j: usize| events.push(Event { name: name.into(), t: t as f32, long: None, bone: Some(d.f.joints[j].name.clone()) });
    let hands = |k: usize| d.arms[k].map_or(0, |a| a[2]);
    let mut borne = Vec::new();
    let mut hips: Vec<(f64, f32, f32, f32)> = Vec::new();
    let trunk = |p: &mut Part, t: f64, j: i64, f: f32| {
        // Its weight on the foot that pushes, the shoulder of the hand that goes up lifted and turned to go with it.
        let m = SIGN[foot(j)];
        key(&mut p.pelvis, t, [5. * f, m * 6. * f, m * 5. * f]);
        key(&mut p.chest, t + 0.08 * beat, [3. + 2. * f, -m * 11. * f, -m * 5. * f]);
        key(&mut p.head, t + 0.1 * beat, [-20. * f, -m * 5. * f, 0.]);
        for k in [0, 1] { key(&mut p.shoulder[k], t + 0.05 * beat, if k != foot(j) { [13. * f, 6. * f] } else { [3. * f, 3. * f] }) }
    };
    let end;
    let mut stage = Mesh::new();
    if s.looped {
        end = 2. * beat;
        (p.round, p.goes) = (true, [0., 0., 2. * gap]);
        for j in 0..2i64 {
            let (a, t) = (foot(j), j as f64 * beat);
            let h = 1 - a;
            // Beside where a beat begins it leaves, and it has hold again by its end.
            p.holds[h].push(Hold { from: t + reach, to: t + 2. * beat, ..hand(h, j + 1 + over) });
            p.holds[2 + a].push(Hold { from: t + 0.12 * beat + lift, to: t + 2.12 * beat, ..sole(a, j + 1) });
            say("grab", t + reach, hands(h));
            say("footstep", t + 0.12 * beat + lift, d.legs[a][2]);
            trunk(&mut p, t + 0.42 * beat, j, 1.);
            // Pushed up as the new foot takes the weight, and slower as the limbs change.
            for (u, z) in [(0.05, -0.80), (0.42, -0.50), (0.85, 0.00)] { hips.push((t + u * beat, level(j + 1) + low + z * gap + 0.02 * gap, 0., -SIGN[a] * if u < 0.5 { 0.03 } else { 0.012 } * size)) }
        }
        borne.push(([0., end as f32], Borne::Hands));
        p.root = vec![(0., [0.; 3], crate::recipe::Ease::Smooth)];
        for n in -2 * by..=(over + 4) * by { rung(&mut stage, plane, n as f32 * space, wide, thick) }
        rails(&mut stage, plane, wide, thick, -2.5 * space, ((over + 4) * by) as f32 * space + 0.5 * space);
    } else {
        // Hands first, one after the other, on rungs over its head; then the feet.
        let begin = 0.95 * d.slow;
        let t0 = |j: i64| begin + j as f64 * beat;
        let start = [0, 1].map(|k| s.feet[0][k]);
        for k in [0, 1] {
            let at = if k == 0 { 0.50 } else { 0.80 } * d.slow;
            let mut n = if k == 0 { over + 1 } else { over + 2 };
            let mut from = at;
            let mut j = i64::from(k == 1) + 2;
            loop {
                let is_top = n >= rungs;
                // On the top it stays until the foot beside it has the weight.
                let to = if is_top { t0(rungs - 1) + 0.98 * beat } else { t0(j) };
                p.holds[k].push(Hold { from, to, ..hand(k, n) });
                say("grab", from, hands(k));
                if is_top { break }
                (from, n, j) = (t0(j) + reach, n + 2, j + 2);
            }
        }
        let after = d.mid[1] - plane + 0.20 * size;
        let last = t0(rungs) + 0.55 * beat + lift;
        end = last + 0.75 * d.slow;
        for a in 0..2 {
            // Off the floor with the heel first, up rung by rung, and onto the top.
            let j0 = i64::from(a == 0);
            // The last one stays behind until the leg on top has pushed the body up.
            let leave = |j: i64| t0(j) + if j == rungs { 0.55 } else { 0.12 } * beat;
            let first = Step { yaw: start[a].1, ..Step::new(0., 1., start[a].0) };
            p.holds[2 + a].push(Hold { from: -1., to: leave(j0), over: [0., 0.10 * size, 0.], past: 0.06 * size, out: [0.25 * SIGN[a], -1., 0.], ..Hold::new(0., 0., first.flat(d, a), [0.; 3]) });
            let mut j = j0;
            loop {
                let n = j + 1;
                if n >= rungs {
                    let (x, yaw) = s.feet[1][a];
                    let there = Step { yaw, ..Step::new(0., 1., [x[0], x[1] - after, level(rungs)]) };
                    p.holds[2 + a].push(Hold { from: leave(j) + lift, to: end + 1., ..Hold::new(0., 0., there.flat(d, a), [0.2 * SIGN[a], -1., 0.]) });
                    say("footstep", leave(j) + lift, d.legs[a][2]);
                    break;
                }
                p.holds[2 + a].push(Hold { from: leave(j) + lift, to: leave(j + 2), ..sole(a, n) });
                say("footstep", leave(j) + lift, d.legs[a][2]);
                j += 2;
            }
        }
        // ---- the way of the hips
        let stand = d.mid[2] * 0.985;
        hips.push((0., stand, 0., 0.));
        hips.push((0.55 * d.slow, stand, 0.02 * size, 0.));
        hips.push((begin, stand * 0.995, 0.01 * size, 0.035 * size));
        for j in 0..rungs {
            let a = foot(j);
            for (u, z) in [(0.05, -0.80), (0.42, -0.50), (0.85, 0.00)] {
                let h = (level(j + 1) + low + (z + 0.02) * gap).max(stand);
                // Past the edge it comes in over it.
                let over = ((h - level(rungs) + 0.10 * size) / (0.42 * size)).clamp(0., 1.);
                if j + 1 == rungs && u > 0.8 { break }
                hips.push((t0(j) + u * beat, h, -over * 0.16 * size, -SIGN[a] * if u < 0.5 { 0.03 } else { 0.012 } * size));
            }
        }
        let a = foot(rungs - 1);
        hips.push((t0(rungs - 1) + 0.95 * beat, level(rungs) + 0.52 * d.leg, -0.34 * after, SIGN[a] * 0.05 * size));
        hips.push((t0(rungs) + 0.50 * beat, level(rungs) + 0.70 * d.leg, -0.60 * after, SIGN[a] * 0.065 * size));
        hips.push((t0(rungs) + 1.00 * beat, level(rungs) + 0.955 * stand, -0.90 * after, SIGN[a] * 0.05 * size));
        hips.push((last + 0.15 * d.slow, level(rungs) + 0.985 * stand, -after - 0.012 * size, 0.01 * size));
        hips.push((end - 0.1 * d.slow, level(rungs) + stand, -after, 0.));
        // ---- the trunk
        let quiet = |p: &mut Part, t: f64| {
            (0..2).for_each(|k| { key(&mut p.arm[k], t, HANG); key(&mut p.shoulder[k], t, [0.; 2]); key(&mut p.wrist[k], t, [8., 0., 14.]) });
            key(&mut p.pelvis, t, [0.; 3]);
            key(&mut p.chest, t, [2., 0., 0.]);
            key(&mut p.head, t, [2., 0., 0.]);
        };
        quiet(&mut p, 0.);
        key(&mut p.head, 0.25 * d.slow, [-22., 0., 0.]);
        key(&mut p.chest, 0.45 * d.slow, [-2., -8., 3.]);
        key(&mut p.shoulder[0], 0.45 * d.slow, [12., 8.]);
        for j in 0..rungs - 1 {
            let bent = ((level(j + 1) + low - level(rungs) + 0.35 * size) / (0.5 * size)).clamp(0., 1.);
            if bent <= 0. { trunk(&mut p, t0(j) + 0.42 * beat, j, if j == 0 { 0.7 } else { 1. }); continue }
            // It bends in over the edge, and looks where it will go.
            let (t, m) = (t0(j) + 0.42 * beat, SIGN[foot(j)]);
            key(&mut p.pelvis, t, [5. + 24. * bent, m * 5., m * 4.]);
            key(&mut p.chest, t + 0.08 * beat, [5. + 20. * bent, -m * 5., -m * 3.]);
            key(&mut p.head, t, [-20. + 32. * bent, 0., 0.]);
            (0..2).for_each(|k| key(&mut p.shoulder[k], t, [6. * bent, 8. * bent]));
        }
        let (t, m) = (t0(rungs - 1), SIGN[foot(rungs - 1)]);
        key(&mut p.pelvis, t + 0.45 * beat, [40., -m * 6., m * 8.]);
        key(&mut p.chest, t + 0.45 * beat, [26., 0., -m * 5.]);
        key(&mut p.head, t + 0.45 * beat, [18., 0., 0.]);
        key(&mut p.pelvis, t + 1.30 * beat, [36., 0., m * 3.]);
        key(&mut p.chest, t + 1.35 * beat, [20., 0., 0.]);
        key(&mut p.pelvis, t + 1.95 * beat, [10., m * 4., 0.]);
        key(&mut p.chest, t + 2.05 * beat, [9., 0., 0.]);
        key(&mut p.head, t + 1.7 * beat, [6., 0., 0.]);
        for k in 0..2 { key(&mut p.shoulder[k], t + 0.8 * beat, [8., 6.]); key(&mut p.arm[k], t + 1.3 * beat, [40., 12., 0.86, 14.]); key(&mut p.arm[k], t + 1.95 * beat, [26., 12., 0.9, 12.]) }
        quiet(&mut p, end - 0.15 * d.slow);
        borne.push(([(t0(0) + 0.1 * beat) as f32, (t0(rungs) + 0.6 * beat) as f32], Borne::Hands));
        // The game's root: up with it, then onto the top.
        for (t, at) in [(begin, [0., 0., 0.]), (t0(rungs - 1), [0., 0., level(rungs - 1) - 0.2 * size]), (t0(rungs) + 0.3 * beat, [0., -after * 0.9, level(rungs)]), (end, [0., -after, level(rungs)])] { key(&mut p.root, t, at) }
        key(&mut p.root, 0., [0.; 3]);
        for n in 1..top { rung(&mut stage, plane, n as f32 * space, wide, thick) }
        rails(&mut stage, plane, wide, thick, 0., level(rungs));
    }
    p.seconds = end;
    for (t, z, y, x) in hips { key(&mut p.hips, t, [x, d.mid[1] + y, z]) }
    for (k, g) in grips.iter().enumerate() { if let Some(g) = g { g.by(&mut p, k) } }
    let mut made = Made { did: json!({"ladder": if r.way == "down" { "down" } else { "up" }, "rung": space, "rungs": if s.looped { 2 * by } else { top }, "a_step_every_s": (beat * 100.).round() / 100.}), events, ..Made::default() };
    made.things.push(("ladder".into(), stage));
    if s.looped { made.floor = Some(None) } else {
        let z = level(rungs);
        made.things.push(("top".into(), build::block([-0.8 * size, plane - 1.6 * size, z - 0.16 * size], [0.8 * size, plane - thick * 1.3, z])));
    }
    made.roam = Roamed { under: Some(super::ground::Under::Scene), borne, stands: (!s.looped).then(|| level(rungs)), ..Roamed::default() };
    made.part = p;
    Ok(made)
}

fn rung(m: &mut Mesh, y: f32, z: f32, wide: f32, r: f32) { m.append(&build::bar([-wide, y, z], [wide, y, z], r)) }

fn rails(m: &mut Mesh, y: f32, wide: f32, r: f32, from: f32, to: f32) {
    for x in [-1., 1.] { let at = |z: f32| add([x * (wide + r), y, 0.], [0., 0., z]); m.append(&build::bar(at(from), at(to), r * 1.25)) }
}

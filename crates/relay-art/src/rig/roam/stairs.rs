//! Up and down stairs. Going up, a foot is put whole on its step and the leg straightens over it, the body
//! bent a little into the climb; the other pushes off its toes and comes up and over the edge. Going down, a
//! foot reaches for its step with the ball, the knee behind it giving slowly, and the body stays upright.

use super::super::acting::doll::SIGN;
use super::super::stage::Stage;
use super::body::{key, Part, Step, HANG};
use super::ground::{Ground, Under};
use super::{build, hold, Made, Roam, Roamed, Scene};
use relay_mesh::math::{add, lerp, V3};
use relay_mesh::Mesh;
use serde_json::json;

pub fn stairs(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let size = d.size;
    // A child is given a child's stairs unless told.
    let rise = r.high.unwrap_or(0.17 * f64::from(size).min(1.)) as f32;
    let tread = r.deep.unwrap_or(0.29 * f64::from(size).min(1.)) as f32;
    let ends = [0, 1].map(|k| d.soles[k].under(9).iter().map(|p| p[1]).fold((f32::MAX, f32::MIN), |(a, b), y| (a.min(y), b.max(y))));
    let long = ends[0].1 - ends[0].0;
    // Steps too short for its feet and low for its legs a big one takes several at a time, as it does rungs.
    let own = |mut n: i64| { while tread * (n as f32) < 0.84 * long && rise * (n + 1) as f32 <= 0.30 * d.leg { n += 1 } n };
    let by = if r.by == 0 { own(1) } else { i64::from(r.by) };
    let (up, deep) = (rise * by as f32, tread * by as f32);
    let down = r.way == "down";
    if up > d.leg * 0.62 { return Err(format!("stairs(): {up:.2} m at a step is more than legs of {:.2} m go up at once: by=1, a lower `rise`, or climb(\"mantle\", high={up:.2})", d.leg)) }
    // The front of its foot goes on one, where it takes several.
    let least = if by > 1 { 0.075 } else { 0.12 } * size;
    if tread < least { return Err(format!("stairs(): a `tread` of {tread:.2} m holds no foot: from {least:.2} m, or climb(\"ladder\")")) }
    if deep > d.leg * 1.15 { return Err(format!("stairs(): {deep:.2} m from foot to foot is too far for legs of {:.2} m: by=1", d.leg)) }
    // Usual: some 95 steps a minute up, 105 down; two at a time takes longer a step.
    let usual = f64::from(deep) / (d.slow * if down { 0.57 } else { 0.63 } * if by > 1 && up > 0.30 * d.leg { 1.2 } else { 1. });
    let speed = r.speed.unwrap_or(usual);
    let beat = f64::from(deep) / speed;
    let (least, most) = (f64::from(deep) / (1.5 * d.slow), f64::from(deep) / (0.2 * d.slow));
    if !(least..=most).contains(&speed) { return Err(format!("stairs() `speed` is {least:.2} to {most:.2} m/s along steps {deep:.2} m from foot to foot, not {speed:.2}")) }
    // Quick, there is a moment with no foot down.
    let run = beat < 0.4 * d.slow;
    let stand = if run { 0.94 } else { 1.24 } * beat;
    let sign = if down { -1. } else { 1. };
    let total = if s.looped { i64::MAX } else { i64::from(r.count.max(1)) };
    let wide = r.wide.unwrap_or(1.1 * f64::from(size)) as f32;

    // ---- where the feet go
    let start = [0, 1].map(|k| s.feet[0][k].0);
    // How far its heel goes back, all of it and not only what it stands on.
    let heel = [0, 1].map(|k| {
        let j = d.legs[k][2];
        let at = d.rest[j].t;
        d.f.skin.iter().zip(d.f.mesh.positions.iter()).filter(|(h, p)| h[0].0 as usize == j && h[0].1 > 0.5 && p[2] < at[2]).map(|(_, p)| p[1] - at[1]).fold(ends[k].1, f32::max)
    });
    // Toes that curl reach on past what the foot stands on: how far.
    let tips_on = [0, 1].map(|k| {
        let (j, toe) = (d.legs[k][2], d.toes[k]);
        let at = d.rest[j].t;
        ends[k].0 - d.f.skin.iter().zip(d.f.mesh.positions.iter()).filter(|(h, p)| (h[0].0 as usize == j || Some(h[0].0 as usize) == toe) && h[0].1 > 0.5 && p[2] < at[2]).map(|(_, p)| p[1] - at[1]).fold(ends[k].0, f32::min)
    });
    let toes = [0, 1].map(|k| -(start[k][1] + ends[k].0)).into_iter().fold(0f32, f32::max);
    // Ahead of its toes: the first riser, or the edge it goes down over.
    let edge = toes + if down { 0.02 } else { 0.13 } * size;
    let level = |n: i64| sign * rise * n as f32;
    // On the n-th step (0 the floor), the flat ankle: ahead is -y.
    let on = |k: usize, n: i64| -> V3 {
        let near = edge + (n - 1) as f32 * tread;
        let toe = if n == total { near + long + if down { 0.10 } else { 0.05 } * size } else if down { (near + tread + 0.03 * size).max(near + heel[k] - ends[k].0 + 0.008 * size) } else { (near + tread - 0.025 * size - tips_on[k]).min(near + long * 1.1) };
        [d.home(k)[0] * if run { 0.65 } else { 0.85 }, -(toe + ends[k].0), level(n)]
    };
    // Down on a tread that ends behind the ball of its foot it tips over that edge, and not over a ball that is on nothing.
    let over = |k: usize, n: i64| -> Option<f32> {
        let far = edge + n as f32 * tread + on(k, n)[1];
        (down && n != total && far < 0.02 * size + d.toes[k].map_or(0.6 * -ends[k].0, |j| d.rest[d.legs[k][2]].t[1] - d.rest[j].t[1])).then_some(far)
    };
    let lead = usize::from(r.hand == Some(0));
    let foot = |i: i64| if i.rem_euclid(2) == 1 { lead } else { 1 - lead };
    let flights = if s.looped { 2 } else { (total + by - 1) / by };
    let step = |i: i64| if s.looped { i * by } else { (i * by).min(total) };
    let begin = if s.looped { 0. } else { 0.42 * d.slow + 0.5 * beat };
    // The one that is put beside the other goes further when it comes off the last step, and has longer for it.
    let when = |i: i64| if s.looped { i as f64 * beat } else { begin + ((i - 1) as f64 + if down && i > flights { 0.22 } else { 0. }) * beat };
    let tips = |mut st: Step| -> Step {
        (st.strike, st.push, st.hang, st.heel, st.lift) = if down { (if run { 22. } else { 18. }, if run { 46. } else { 30. }, 12., 0.52, 0.01 * size) } else { (if run { 10. } else { 2. }, if run { 48. } else { 38. }, 10., if run { 0.42 } else { 0.58 }, if run { 0.045 } else { 0.034 } * size) };
        st
    };
    let mut p = Part::new(0.);
    let end;
    // Where the body goes by: the foot it stands on, or the middle when it stands on both.
    let place: Box<dyn Fn(i64) -> V3> = if s.looped {
        end = 2. * beat;
        (p.round, p.goes) = (true, [0., -2. * deep, 2. * sign * up]);
        for i in 0..2 { p.steps[foot(i)].push(tips(Step { edge: over(foot(i), step(i)), ..Step::new(when(i), when(i) + stand, on(foot(i), step(i))) })) }
        Box::new(move |i| { let k = foot(i); let p = on(k, step(i)); [0., p[1] - d.home(k)[1], p[2]] })
    } else {
        // The last foot is put beside the one before it.
        let last = flights + 1;
        end = when(last) + 0.75 * d.slow;
        let mut there = on(foot(flights), total);
        // The one behind stands clear of the steps too.
        there[1] -= (s.feet[1][1 - foot(flights)].0[1] - s.feet[1][foot(flights)].0[1]).max(0.);
        let stop = |k: usize| -> (V3, f32) { let (a, yaw) = s.feet[1][k]; let o = s.feet[1][foot(flights)].0; ([a[0], there[1] + a[1] - o[1], there[2]], yaw) };
        for k in 0..2 {
            let mine: Vec<i64> = (1..=last).filter(|i| foot(*i) == k).collect();
            let mut st = tips(Step { yaw: s.feet[0][k].1, ..Step::new(-1., when(mine[0]) - (2. * beat - stand).max(0.34 * d.slow), start[k]) });
            if mine[0] == 1 { (st.push, st.heel) = (if down { 16. } else { 24. }, 0.8) }
            p.steps[k].push(st);
            for &i in &mine {
                let ends = i >= flights;
                let mut st = tips(Step { edge: if ends { None } else { over(k, step(i)) }, ..Step::new(when(i), if ends { end + 1. } else { when(i) + stand }, on(k, step(i))) });
                if ends { (st.at, st.yaw) = stop(k); st.heel = 2. }
                if i == last { st.strike = if down { 8. } else { 0. } }
                p.steps[k].push(st);
            }
        }
        let (a, b) = (lerp(start[0], start[1], 0.5), lerp(stop(0).0, stop(1).0, 0.5));
        let mid = -(d.home(0)[1] + d.home(1)[1]) / 2.;
        Box::new(move |i| if i < 1 { [0., a[1] + mid, 0.] } else if i >= flights { [0., b[1] + mid, b[2]] } else { let k = foot(i); let p = on(k, step(i)); [0., p[1] - d.home(k)[1], p[2]] })
    };
    p.seconds = end;

    // ---- the hips: over each foot in turn, and up or down between
    let high = d.mid[2] * if run { 0.965 } else { 0.985 };
    let side = |i: i64, much: f32| SIGN[foot(i)] * much * size * if run { 0.5 } else { 1. };
    let mut hips = |t: f64, at: V3, z: f32, x: f32| key(&mut p.hips, t, [x, d.mid[1] + at[1], at[2] + z]);
    if !s.looped {
        hips(0., place(0), d.mid[2] * 0.988, 0.);
        hips(when(1) - 0.42 * d.slow, place(0), d.mid[2] * 0.982, -side(1, 0.055));
    }
    for i in if s.looped { 0..2 } else { 1..flights + 1 } {
        let (a, b, c) = (place(i - 1), place(i), if s.looped || i < flights { place(i + 1) } else { place(i) });
        let done = !s.looped && i == flights;
        let t = when(i);
        if down {
            // Straight behind the foot that takes the weight, and lower as that knee gives.
            hips(t, lerp(a, b, 0.52), b[2] - lerp(a, b, 0.52)[2] + high * 1.004, side(i, -0.004));
            hips(t + 0.5 * beat, lerp(b, c, 0.10), b[2] - lerp(b, c, 0.10)[2] + high - if done { 0.012 * size } else { 0.40 * up }, side(i, 0.028));
        } else {
            // Up on the new leg first, then on over it with little more.
            hips(t, lerp(a, b, 0.42), a[2] - lerp(a, b, 0.42)[2] + high - 0.12 * up, side(i, 0.004));
            hips(t + 0.5 * beat, lerp(b, c, 0.02), b[2] - lerp(b, c, 0.02)[2] + high - if done { 0.10 } else { 0.32 } * up, side(i, 0.030));
        }
    }
    if !s.looped {
        hips(when(flights + 1), place(flights), d.mid[2] * 0.984, side(flights + 1, 0.012));
        hips(end - 0.2 * d.slow, place(flights), d.mid[2] * 0.988, 0.);
    }

    // ---- the trunk, the head and the arms
    let steep = (up / deep).atan().to_degrees();
    let lean = if down { if run { 5. } else { 1. } } else { 3. + 0.24 * steep + if run { 7. } else { 0. } };
    let look = if down { 26. } else { 12. };
    let quiet = |p: &mut Part, t: f64| {
        (0..2).for_each(|k| { key(&mut p.arm[k], t, HANG); key(&mut p.wrist[k], t, [8., 0., 14.]) });
        key(&mut p.pelvis, t, [0.; 3]);
        key(&mut p.chest, t, [2., 0., 0.]);
        key(&mut p.head, t, [3., 0., 0.]);
    };
    if !s.looped { quiet(&mut p, 0.); key(&mut p.head, 0.3 * d.slow, [look + 5., 0., 0.]); key(&mut p.pelvis, begin - 0.5 * beat, [lean * 0.2, 0., SIGN[foot(1)] * 2.]) }
    for i in if s.looped { 0..2 } else { 1..flights + 1 } {
        let k = foot(i);
        let (m, t) = (SIGN[k], when(i));
        let f = if !s.looped && i == flights { 0.5 } else { 1. };
        // The hip of the foot that lands is ahead and, going up, high; the other drops, or is hitched up to clear the step.
        key(&mut p.pelvis, t + 0.04 * beat, [lean * 0.45 * f, -m * 5. * f, -m * if down { -2. } else { 3. }]);
        key(&mut p.pelvis, t + 0.54 * beat, [lean * 0.42 * f, 0., m * if down { 2.5 } else { 3. } * f]);
        key(&mut p.chest, t + 0.08 * beat, [(lean * 0.8 + 2.) * f, m * 9. * f, m * 1.5]);
        key(&mut p.chest, t + 0.58 * beat, [(lean * 0.5 + 2.) * f, 0., -m * 2.]);
        key(&mut p.head, t + 0.3 * beat, [look * if f < 1. { 0.4 } else { 1. }, 0., 0.]);
        let (ahead, behind) = if run { (58., -40.) } else if down { (13., -13.) } else { (24., -16.) };
        let bent = if run { [0.62, 0.76] } else { [0.88, 0.94] };
        // As a foot lands the other side's hand is furthest ahead; the elbow is bent more there.
        for a in 0..2 {
            let front = a != k;
            // The one by a rail comes off it to this side of it.
            let open = if r.hand == Some(a) { 4. } else if down { 14. } else { 9. } + if s.full[a] { 13. } else { 0. };
            // A blade is kept clear of the knee that comes up.
            let (ahead, behind) = if s.full[a] { (ahead * 0.4, behind * 0.7) } else { (ahead, behind) };
            key(&mut p.arm[a], t + if run { 0.02 } else { 0.10 } * beat, [if front { ahead } else { behind } * f, open + if front { -2. } else { 3. }, if front { bent[0] } else { bent[1] }, if run { 24. } else { 10. }]);
            key(&mut p.wrist[a], t + if run { 0.10 } else { 0.22 } * beat, [if front { 12. } else { 4. }, 0., 14.]);
        }
    }
    if !s.looped { quiet(&mut p, end - 0.22 * d.slow) }

    // ---- what it goes on
    let mut made = Made { did: json!({"stairs": if down { "down" } else { "up" }, "rise": rise, "tread": tread, "steps": if s.looped { 2 * by } else { total }, "by": by, "a_foot_every_s": (beat * 100.).round() / 100.}), ..Made::default() };
    let mesh = flight(if s.looped { [-by, 2 * by + 1] } else if down { [0, total] } else { [1, total] }, s.looped, edge, tread, sign * rise, wide, size);
    let mut stage = Stage { floor: (!s.looped && !down).then_some(0.), ..Stage::default() };
    stage.put("stairs".into(), mesh.clone());
    p.cleared(d, &Ground::scene(&stage, &[])?);
    made.things.push(("stairs".into(), mesh));
    if let Some(k) = r.hand {
        // The rail goes with the edges, a hand's breadth out from the hip, as high over them as a wrist hangs.
        let x = SIGN[k] * (d.half + 0.30 * size);
        let line = |y: f32| -> V3 { let u = ((-y - edge) / tread).clamp(if s.looped { f32::MIN } else { 0. }, if s.looped { f32::MAX } else { (total - 1) as f32 }) + 1.; [x, y, sign * rise * (u - if down { 0.5 } else { 0. }) + 0.86 * size] };
        let (a, b) = if s.looped { (3. * tread - edge, -edge - 6. * tread) } else { (-edge, -edge - (total - 1) as f32 * tread) };
        let r0 = 0.019 * size.min(1.2);
        let mut bar = build::bar(line(a), line(b), r0);
        // At its far end it goes on level, for the last hold.
        let on = if s.looped { b } else { b - 0.5 * size };
        if !s.looped { bar.append(&build::bar(line(b), line(on), r0)) }
        for y in [a, on] { let q = line(y); bar.append(&build::bar([q[0], q[1], q[2] - 0.86 * size], q, r0 * 0.8)) }
        // The hand has it well ahead, stays on it as the body goes by, and is moved on, once in two steps.
        let along = if a - b > 1e-3 { relay_mesh::math::unit(add(line(b), line(a).map(|x| -x))) } else { [0., -1., 0.] };
        let (hold_from, hold_to) = (0.35 * beat, 1.72 * beat);
        let level = hold::round(s, k, [0., -1., 0.], r0, hold::Lay::Over);
        if let Some(held) = hold::round(s, k, along, r0, hold::Lay::Over) {
            held.by(&mut p, k);
            let mut last = [0.; 3];
            // From the step whose foot is the other side's, so arm and leg go across.
            for i in (if s.looped { 0..2 } else { 1..flights + 1 }).filter(|i| foot(*i) != k) {
                let y = place(i)[1] + d.mid[1] - if down { 0.19 } else { 0.34 } * size - 0.25 * deep;
                // Not on the bend.
                let y = if s.looped { y } else { y.max(on + 0.10 * size).min(a - 0.10 * size) };
                let y = if !s.looped && (y - b).abs() < 0.10 * size { b - 0.10 * size } else { y };
                let (held, way) = if !s.looped && y < b { (level.unwrap_or(held), [0., -1., 0.]) } else { (held, along) };
                let z = if s.looped || i + 2 <= flights { when(i) + hold_to } else { when(i) + 1.2 * beat };
                // From before the bend to after it the rail stands over the straight way there.
                if let (false, Some(h)) = (s.looped, p.holds[k].last_mut()) {
                    let (from, to, bend) = (last, line(y), line(b));
                    if from[1] > b && y < b { h.over[2] += (bend[2] - from[2] - (to[2] - from[2]) * (from[1] - b) / (from[1] - y)).max(0.) * 1.15 }
                }
                last = line(y);
                p.holds[k].push(super::body::Hold { bent: 1., fingers: Some((held.shut, held.open)), bar: Some((way, 0.095 * size)), over: [0., 0., 0.045 * size], near: 0.48 * d.slow, ..super::body::Hold::new(when(i) + hold_from, z, held.at.at(line(y)), [0.22 * SIGN[k], 1., -0.30]) });
            }
        }
        made.things.push(("rail".into(), bar));
    }
    // The game's root goes evenly up the slope of it.
    if s.looped { p.root = vec![(0., [0.; 3], crate::recipe::Ease::Smooth)] } else {
        for i in 0..=flights + 1 { let t = if i == 0 { 0.12 } else { when(i) }; let at = if i == 0 { place(0) } else if i > flights { place(flights) } else { lerp(place(i - 1), place(i), 0.5) }; key(&mut p.root, t, at) }
    }
    // All it goes on is the stairs: there is no other floor to be under.
    if s.looped || down { made.floor = Some(None) }
    made.roam = Roamed { under: Some(Under::Scene), stands: (!s.looped).then(|| level(total)), pit: down.then_some(edge), ..Roamed::default() };
    made.part = p;
    Ok(made)
}

/// Steps from one to another, the first and the last of a whole flight the floors it goes between.
fn flight([from, to]: [i64; 2], endless: bool, edge: f32, tread: f32, rise: f32, wide: f32, size: f32) -> Mesh {
    let mut m = Mesh::new();
    for n in from..=to {
        let (y, z) = (edge + (n - 1) as f32 * tread, rise * n as f32);
        let near = if !endless && n == 0 { y - 1.0 * size } else { y };
        let far = if !endless && n == to { y + 1.2 * size } else { y + tread };
        let low = if rise > 0. && !endless { 0. } else { z - rise.abs() * 2. };
        m.append(&build::block([-wide / 2., -far, low], [wide / 2., -near, z]));
    }
    m
}

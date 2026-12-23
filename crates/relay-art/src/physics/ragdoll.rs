//! A clip handed over to weight (`c.ragdoll()`): from a moment on the body goes as it was going,
//! struck or not, its muscles giving out, until it lies on the floor or on what stands there; or
//! is staggered and comes back into the clip.

use super::bake::{loudest, Struck};
use super::flesh::{limbs, Limb};
use super::m::*;
use super::shape::Ground;
use super::world::{Body, Drive, Joint, World, FLOOR};
use crate::rig::math::Trs;
use crate::rig::{globals, Clip, Figure};
use serde::Serialize;
use serde_json::json;
use std::sync::Arc;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Ragdoll {
    pub start: f64,
    /// How fast the blow has the whole body going, metres a second, and the bone it lands on.
    pub push: V,
    pub at: Option<String>,
    /// How long its muscles last.
    pub fade: f64,
    /// Only this bone and what hangs on it; the rest goes on with the clip.
    pub only: Option<String>,
    /// So long after the start it is back in the clip.
    pub back: Option<f64>,
    pub seconds: Option<f64>,
    /// How strong it is, 1 a person's strength.
    pub strong: f64,
}

/// What a joint can hold against, newton metres, of a person of 75 kg.
fn strength(plain: &str) -> f64 {
    let of = [("spine", 220.), ("neck", 35.), ("head", 25.), ("upperarm", 75.), ("lowerarm", 55.), ("hand", 12.), ("thigh", 230.), ("calf", 190.), ("foot", 110.)];
    of.iter().find(|o| plain.starts_with(o.0)).map_or(60., |o| o.1)
}

fn pose(t: &Trs) -> Pose { Pose::new(wide(t.t), qnorm(t.r.map(f64::from))) }
fn r(x: f64, by: f64) -> f64 { let y = (x * by).round() / by; if y == 0. { 0. } else { y } }
fn smooth(x: f64) -> f64 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

pub fn fall(f: &Figure, c: &mut Clip, want: &Ragdoll) -> Result<(), String> {
    if c.looped { return Err("ragdoll(): a clip that loops ends as it began, and a body that falls does not: clip(loop=False)".into()) }
    let all = limbs(f);
    if all.len() < 2 { return Err("ragdoll() needs a body: bones with skin on them".into()) }
    let fps = c.fps as f64;
    let last = c.frames.len() - 1;
    let from = (want.start * fps).round() as usize;
    if from > last { return Err(format!("ragdoll() starts at {} s and the clip is {:.2} s long", want.start, c.length())) }
    let find = |n: &str| f.joint(n).and_then(|j| all.iter().position(|l| l.bones.contains(&j))).ok_or_else(|| {
        let names: Vec<&str> = all.iter().map(|l| f.joints[l.bone].name.as_str()).collect();
        format!("ragdoll(): no body on a bone named {n}{}; it has {}", crate::nearest(n, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default(), names.join(", "))
    });
    // A bone with no body of its own: the first body above it on the way out.
    let only = want.only.as_deref().map(|n| {
        let i = find(n)?;
        let Some(j) = f.joint(n).filter(|j| all[i].bone != *j) else { return Ok(i) };
        let over = |mut k: usize| loop { if k == j { return true } match f.joints[k].parent { Some(p) => k = p, None => return false } };
        Ok::<usize, String>(all.iter().position(|l| over(l.bone)).unwrap_or(i))
    }).transpose()?;
    let under = |i: usize| { let Some(top) = only else { return true }; let mut k = Some(i); while let Some(x) = k { if x == top { return true } k = all[x].parent } false };
    let free: Vec<bool> = (0..all.len()).map(under).collect();
    let rest: Vec<Pose> = globals(&f.joints, &f.rest()).iter().map(pose).collect();
    let at = |i: usize| -> Vec<Pose> { globals(&f.joints, &c.frames[i.min(last)]).iter().map(pose).collect() };
    let (before, now, after) = (at(from.saturating_sub(1)), at(from), at(from + 1));

    // ---- the world it falls in
    let every = (120. / fps).ceil().max(1.) as usize;
    let mut w = World::default();
    (w.dt, w.floor, w.floor_is, w.loud) = (1. / (fps * every as f64), c.stage.floor.map(f64::from), (0.75, 0.02), 0.35);
    w.sleeps = only.is_none();
    for t in &c.stage.things {
        let tris: Vec<[V; 3]> = t.mesh.tris().map(|t_| t_.map(|v| wide(t.mesh.positions[v as usize]))).collect();
        w.ground.push((Arc::new(Ground::new(&tris)), 0.7, 0.02));
    }
    let com = |l: &Limb| Pose::new(l.heft.at, STILL);
    let mass: f64 = all.iter().map(|l| l.heft.mass).sum();
    // A walk on the spot is a walk: the ground stops going by, and the body goes on.
    let tall = all.iter().map(|l| now[l.bone].x[2]).fold(0.1, f64::max);
    let going = if from > 0 && only.is_none() && want.back.is_none() { wide(crate::rig::motion::going(f, c)) } else { O };
    for (l, free) in all.iter().zip(&free) {
        let p = now[l.bone];
        let mut b = Body::new(&f.joints[l.bone].name, vec![l.shape.clone()], &l.heft, p);
        // Going as the clip had it going.
        let (a, z, t) = if from > 0 { (before[l.bone], p, 1. / fps) } else { (p, after[l.bone], if last > 0 { 1. / fps } else { 1. }) };
        b.w = mul(log(qmul(z.q, qinv(a.q))), 1. / t);
        b.v = mul(sub(z.then(&com(l)).x, a.then(&com(l)).x), 1. / t);
        let (v, s) = (len(b.v), len(b.w));
        if v > 15. { b.v = mul(b.v, 15. / v) }
        b.v = add(b.v, going);
        if s > 25. { b.w = mul(b.w, 25. / s) }
        (b.friction, b.bounce, b.damp, b.roll) = (0.65, 0., 0.12, 0.35 * l.shape.r.max(l.shape.reach * 0.3));
        if !free { b.mass = 0.; (b.v, b.w) = (O, O) }
        w.add(b);
    }
    // ---- how its limbs hang together
    let mut drives: Vec<(usize, usize, usize, f64)> = Vec::new();
    for (i, l) in all.iter().enumerate() {
        let Some(p) = l.parent else { continue };
        let up = all[p].bone;
        let (bone, frame) = (l.bone, Pose::new(O, l.frame));
        // Where it is held is as the clip has it; which way is straight is as it stands at rest.
        let held = now[up].undo().then(&now[bone]).x;
        let straight = qmul(qmul(qinv(rest[up].q), rest[bone].q), l.frame);
        let mut j = Joint::at(&w, p, i, Pose::HERE);
        j.fa = Pose::new(sub(held, all[p].heft.at), straight);
        j.fb = Pose::new(sub(frame.x, l.heft.at), l.frame);
        // Bent farther than a body goes, as a clip may have it, it may stay so and go no farther.
        let v = log(qmul(qinv(qmul(now[up].q, straight)), qmul(now[bone].q, l.frame)));
        j.ang = std::array::from_fn(|k| [l.ang[k][0].min(v[k] - 0.02), l.ang[k][1].max(v[k] + 0.02)]);
        j.name = f.joints[bone].name.clone();
        drives.push((w.joints.len(), p, i, strength(&l.plain) * mass / 75. * want.strong));
        w.joints.push(j);
        w.pass(p, i);
    }
    // Those that lie in each other as it stands do not push each other out: hips and a belly.
    for i in 0..all.len() { for k in 0..i { if w.sunk(i, &[k]) > 0.012 || all[i].parent == all[k].parent && all[i].parent.is_some_and(|p| all[p].plain.starts_with("spine")) { w.pass(k, i) } } }

    // ---- the blow: most of it where it lands, the rest over what is near, so no joint is torn
    if len(want.push) > 0. {
        let hit = match &want.at {
            Some(n) => find(n)?,
            None => all.iter().rposition(|l| l.plain.starts_with("spine")).unwrap_or(0),
        };
        let place = w.bodies[hit].at.x;
        let share: Vec<f64> = (0..all.len()).map(|i| if free[i] { (-len(sub(w.bodies[i].at.x, place)) / 0.32).exp() } else { 0. }).collect();
        let (all_, sum) = (w.bodies.iter().map(|b| b.mass).sum::<f64>(), w.bodies.iter().zip(&share).map(|(b, s)| b.mass * s).sum::<f64>());
        let k = (all_ / sum.max(1e-9)).min(6.);
        for (b, s) in w.bodies.iter_mut().zip(&share) { if b.mass > 0. { b.v = mad(b.v, want.push, k * s) } }
    }

    // ---- and it falls
    let lasts = want.back.is_some() || only.is_some();
    let most = want.seconds.or(want.back).unwrap_or(if only.is_some() { (last - from) as f64 / fps } else { 8. }).clamp(1. / fps, 60.);
    let frames = (most * fps).round().max(1.) as usize;
    let brace = want.fade >= 1. && only.is_none() && want.back.is_none();
    let mut out: Vec<Vec<Pose>> = vec![all.iter().map(|l| now[l.bone]).collect()];
    let (mut quiet, mut heard, mut hits) = (0, 0, Vec::<Struck>::new());
    let name = |i: usize| -> String { if i == FLOOR { "floor".into() } else if i > FLOOR { c.stage.things[i - FLOOR - 1].name.clone() } else { f.joints[all[i].bone].name.clone() } };
    let mut ahead = at(from);
    for i in 0..frames {
        let aim = ahead;
        ahead = at(from + i + 1);
        for s in 0..every {
            let t = (i * every + s) as f64 * w.dt;
            // Its strength: gone over `fade`; of one that comes back, down for a moment and then up again.
            let k = if lasts { let b = want.back.unwrap_or(f64::MAX); (0.25 + 0.75 * smooth((t / b.min(0.8) - 0.25) / 0.75)).min(1.) } else { (1. - t / want.fade.max(1e-3)).max(0.).powi(2) * 0.55 };
            for (n, l) in all.iter().enumerate() {
                if free[n] { continue }
                let (a, b) = (aim[l.bone].then(&com(l)), ahead[l.bone].then(&com(l)));
                let u = |x: usize| x as f64 / every as f64;
                let (a, b) = (a.mix(&b, u(s)), a.mix(&b, u(s + 1)));
                let o = &mut w.bodies[n];
                o.at = a;
                o.v = mul(sub(b.x, a.x), 1. / w.dt);
                o.w = mul(log(qmul(b.q, qinv(a.q))), 1. / w.dt);
            }
            let going = { let (m, p) = w.bodies.iter().fold((0., O), |(m, p), b| (m + b.mass, mad(p, b.v, b.mass))); if m > 0. { mul(p, 1. / m) } else { O } };
            // One that is to come back keeps its balance: drawn, softly, to where the clip has it.
            if want.back.is_some() {
                let u = (s as f64 + 0.5) / every as f64;
                let o = std::f64::consts::TAU * (0.35 + 1.5 * k);
                for (n, l) in all.iter().enumerate().filter(|(n, _)| free[*n]) {
                    let (a, b) = (aim[l.bone].then(&com(l)), ahead[l.bone].then(&com(l)));
                    let (x, v) = (lerp(a.x, b.x, u), mul(sub(b.x, a.x), fps));
                    let b = &w.bodies[n];
                    let f = mul(add(mul(sub(x, b.at.x), o * o), mul(sub(v, b.v), 1.6 * o)), b.mass);
                    w.force.push((n, f, O));
                }
            }
            for &(j, p, n, strong) in &drives {
                let (fa, fb) = (w.joints[j].fa.q, w.joints[j].fb.q);
                let rel = qmul(qinv(qmul(w.bodies[p].at.q, fa)), qmul(w.bodies[n].at.q, fb));
                let (up, bone) = (all[p].bone, all[n].bone);
                let mut to = qmul(qinv(qmul(aim[up].q, fa)), qmul(aim[bone].q, fb));
                let mut k = k;
                // Going down, a body folds: what bends gives the way it bends, and is no plank.
                if !lasts {
                    let bend = match all[n].plain.trim_end_matches("_l").trim_end_matches("_r") { "calf" => 0.8, "thigh" => 0.5, "lowerarm" => 0.7, "spine_01" | "spine_02" | "spine_03" | "spine_04" | "spine_05" => 0.12, "neck_01" => 0.25, _ => 0. };
                    let side = if all[n].plain.ends_with("_l") { 1.12 } else { 0.88 };
                    if bend > 0. { let b = bend * side * smooth(t / 0.35); to = qmul(to, exp([b, 0., 0.])) }
                }
                let arm = all[n].plain.starts_with("upperarm");
                if brace && going[2] < -0.5 && (arm || all[n].plain.starts_with("neck") || all[n].plain.starts_with("head")) {
                    // Arms go out to where it is falling, and the head comes away from the floor.
                    if arm {
                        let own = turn(qmul(w.bodies[n].at.q, fb), [0., 0., 1.]);
                        let way = unit(add(mul(unit([going[0], going[1], 0.]), 0.8), [0., 0., -1.]));
                        let full = qmul(between(own, way), qmul(w.bodies[n].at.q, fb));
                        to = qmul(qinv(qmul(w.bodies[p].at.q, fa)), full);
                    } else {
                        let face = turn(w.bodies[p].at.q, [0., -1., 0.])[2] < 0.;
                        to = exp([if face { -0.35 } else { 0.45 }, 0., 0.]);
                    }
                    k = k.max(0.35);
                }
                // Limp, a joint only drags: held to where it is, and weakly.
                let to = slerp(rel, to, (k * 1.5).min(1.));
                w.joints[j].drive = Some(Drive { to, hertz: 1.5 + 6.5 * k, damp: 1., most: strong * (0.02 + 0.98 * k) });
            }
            w.step();
            for h in &w.hits[heard..] {
                // An arm against its own side makes no sound.
                if h.a < FLOOR { continue }
                hits.push(Struck { t: r(want.start + h.t, 1e3), at: h.at.map(|x| r(x, 1e3)), bone: name(h.b), on: name(h.a), stuff: ["flesh".into(), if h.a == FLOOR { "floor" } else if h.a > FLOOR { "" } else { "flesh" }.into()], speed: r(h.speed, 100.), push: r(h.push, 100.) });
            }
            heard = w.hits.len();
        }
        // What hardly moves is let hardly move: a limb that is pinned would tremble.
        let last_ = out.last().expect("a pose");
        let next: Vec<Pose> = all.iter().zip(&w.bodies).zip(last_).map(|((l, b), was)| {
            let p = b.at.then(&com(l).undo());
            let far = len(sub(p.x, was.x)) + len(log(qmul(p.q, qinv(was.q)))) * l.shape.reach;
            was.mix(&p, if b.mass > 0. { (far * fps / 0.25).clamp(0.12, 1.) } else { 1. })
        }).collect();
        // Still to the eye is still: where it was a quarter of a second ago.
        let ago = &out[out.len().saturating_sub((fps * 0.25) as usize)];
        let still = i as f64 > fps * 0.3 && all.iter().zip(ago).zip(&next).all(|((l, a), b)| len(sub(a.x, b.x)) < 0.004 * tall && len(log(qmul(b.q, qinv(a.q)))) * l.shape.reach < 0.006 * tall);
        quiet = if w.rests() || still { quiet + 1 } else { 0 };
        out.push(next);
        // What only rocks a little yet is held back more and more.
        if !lasts && i as f64 / fps > 1.8 { for b in w.bodies.iter_mut() { b.damp = (b.damp * 1.04).min(20.) } }
        if want.seconds.is_none() && !lasts && quiet as f64 >= 0.25 * fps && i + 1 >= last.saturating_sub(from) { break }
    }

    // ---- back into bones: each as long as it was, and what has no body goes with what has
    let of: Vec<Option<usize>> = (0..f.joints.len()).map(|j| all.iter().position(|l| l.bone == j)).collect();
    let ends = from + out.len() - 1;
    let was = c.frames[from].clone();
    let still = f.rest();
    let mut made: Vec<Vec<Trs>> = c.frames[..from].to_vec();
    for (i, poses) in out.iter().enumerate() {
        let t = i as f64 / fps;
        let clip = &c.frames[(from + i).min(last)];
        let mut g: Vec<Pose> = Vec::with_capacity(f.joints.len());
        let mut own: Vec<Trs> = Vec::with_capacity(f.joints.len());
        for (j, joint) in f.joints.iter().enumerate() {
            let up = joint.parent.map(|p| g[p]);
            let local = match of[j].filter(|n| free[*n]) {
                Some(n) => {
                    let p = poses[n];
                    let mut l = up.map_or(p, |u| u.undo().then(&p));
                    if all[n].parent.is_some() { l.x = wide(was[j].t) }
                    Trs { t: thin(l.x), r: qnorm(l.q).map(|x| x as f32), s: was[j].s }
                }
                // Fingers and toes let go; the root stays where it fell.
                None if lasts || joint.parent.is_none() => if joint.parent.is_none() && !lasts { was[j] } else { clip[j] },
                None => was[j].mix(&still[j], smooth(t / (want.fade + 0.3)) as f32),
            };
            let l = pose(&local);
            g.push(up.map_or(l, |u| u.then(&l)));
            own.push(local);
        }
        // Led back into the clip, or into the pose it is to end in.
        if let Some(b) = want.back { let k = smooth((t / b - 0.35) / 0.65) as f32; own = own.iter().zip(clip).map(|(a, b)| a.mix(b, k)).collect() }
        // Bone by bone between two poses its feet would go under the floor.
        if let (Some(_), Some(floor), true) = (want.back, c.stage.floor, free[0]) {
            let g: Vec<Pose> = globals(&f.joints, &own).iter().map(pose).collect();
            let low = |g: &[Pose]| all.iter().flat_map(|l| l.shape.p.iter().map(move |p| g[l.bone].point(*p)[2] - l.shape.r)).fold(f64::MAX, f64::min);
            let c: Vec<Pose> = globals(&f.joints, clip).iter().map(pose).collect();
            let sunk = (f64::from(floor).min(low(&c)) - low(&g)).max(0.);
            let j = all[0].bone;
            let up = f.joints[j].parent.map_or(STILL, |p| g[p].q);
            if sunk > 0. { own[j].t = thin(add(wide(own[j].t), turn(qinv(up), [0., 0., sunk]))) }
        }
        made.push(own);
    }
    let total = if lasts { last.max(ends) } else { ends };
    for i in made.len()..=total { made.push(c.frames[i.min(last)].clone()) }
    if !c.morphs.is_empty() { let m = c.morphs[c.morphs.len() - 1].clone(); c.morphs.resize(made.len(), m) }
    c.frames = made;
    let hits = loudest(hits);
    let hardest = hits.iter().max_by(|a, b| a.push.total_cmp(&b.push).then(b.t.total_cmp(&a.t)));
    let end = want.start + (out.len() - 1) as f64 / fps;
    c.did.push(json!({"ragdoll": {"from": r(want.start, 100.), "to": r(end, 100.), "mass_kg": r(mass, 10.), "rests": quiet > 0, "hardest": hardest.map(|h| json!({"t": h.t, "bone": h.bone, "on": h.on, "speed": h.speed}))}}));
    let mut baked = std::mem::take(&mut c.physics);
    if quiet == 0 && !lasts { baked.notes.push(format!("the body still moves at the end, {end:.1} s: seconds= says longer")) }
    baked.from = Some([baked.from.map_or(want.start as f32, |f| f[0].min(want.start as f32)), if lasts { end as f32 } else { f32::MAX }]);
    baked.hits.extend(hits);
    c.physics = baked;
    Ok(())
}

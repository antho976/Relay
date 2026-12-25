//! Going on many legs, or on legs nobody named: each foot is put down on a place and stays there
//! while the body goes by over it. The way of the body is planned first, then where on it each foot
//! stands, so nothing can slide on a curve, at a start or at a stop either.

use crate::recipe::Walk;
use crate::rig::act::{bend, turned_to};
use crate::rig::acting::{Event, Play, What};
use crate::rig::math::{axis, inv, norm, qmul, turn, Trs, Q};
use crate::rig::{globals, motion, Clip, Figure};
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

/// A leg: its hip, knee and foot, and what of it stands on the floor.
struct Leg {
    limb: [usize; 3],
    /// Where its tip is at rest, and from its foot's bone.
    tip: V3,
    low: V3,
    phase: f32,
    long: f32,
}

struct Body {
    /// The bone all its legs hang from.
    trunk: usize,
    legs: Vec<Leg>,
    /// How far out its feet stand from its hips.
    wide: f32,
    rest: Vec<Trs>,
}

/// Bones a leg could end at: named as feet are, or else the last of a limb that reaches the floor.
fn feet(f: &Figure, rest: &[Trs]) -> Vec<usize> {
    let two_above = |j: usize| f.joints[j].parent.and_then(|p| f.joints[p].parent).and_then(|p| f.joints[p].parent).is_some();
    let named: Vec<usize> = motion::feet(f).into_iter().filter(|j| two_above(*j)).collect();
    if named.len() > 2 { return named }
    let high = rest.iter().map(|r| r.t[2]).fold(0f32, f32::max);
    let leaf = |j: usize| !f.joints.iter().any(|c| c.parent == Some(j) && !c.name.starts_with("ik_"));
    // How low the skin on it reaches; its own place where it has none.
    let low = |j: usize| f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].0 as usize == j && h[0].1 > 0.5).map(|(_, p)| p[2]).fold(rest[j].t[2], f32::min);
    (0..f.joints.len()).filter(|j| leaf(*j) && two_above(*j) && low(*j) < 0.08 * high.max(1e-3)).collect()
}

fn find(f: &Figure) -> Option<Body> {
    let rest = globals(&f.joints, &f.rest());
    let ends = feet(f, &rest);
    if ends.len() < 3 { return None }
    let line = |j: usize| { let mut l = vec![j]; while let Some(p) = f.joints[l[l.len() - 1]].parent { l.push(p) } l };
    let first = line(ends[0]);
    let trunk = *first.iter().find(|j| ends.iter().all(|e| *e != **j && line(*e).contains(j)))?;
    let mut legs: Vec<Leg> = ends.iter().filter_map(|j| {
        let mid = f.joints[*j].parent?;
        let up = f.joints[mid].parent.filter(|u| *u != trunk && mid != trunk)?;
        let tip = lowest(f, *j, &rest);
        Some(Leg { limb: [up, mid, *j], tip, low: sub(tip, rest[*j].t), phase: 0., long: len(sub(rest[up].t, rest[mid].t)) + len(sub(rest[mid].t, rest[*j].t)) })
    }).collect();
    if legs.len() < 3 { return None }
    // One after another on each side from the back, every second one with its neighbour across.
    for side in [1f32, -1.] {
        let mut on: Vec<usize> = (0..legs.len()).filter(|i| (legs[*i].tip[0] >= 0.) == (side > 0.)).collect();
        on.sort_by(|a, b| legs[*b].tip[1].total_cmp(&legs[*a].tip[1]));
        for (k, i) in on.into_iter().enumerate() {
            legs[i].phase = (0.5 * ((k + usize::from(side < 0.)) % 2) as f32 + 0.055 * k as f32).rem_euclid(1.);
        }
    }
    let wide = legs.iter().map(|l| { let d = sub(l.tip, rest[l.limb[0]].t); d[0].hypot(d[1]) }).sum::<f32>() / legs.len() as f32;
    Some(Body { trunk, legs, wide, rest })
}

/// The place a foot stands on: the middle of the lowest skin under its bone, or the bone's own end.
fn lowest(f: &Figure, foot: usize, rest: &[Trs]) -> V3 {
    let on: Vec<V3> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].1 > 0.5 && motion::under(f, h[0].0 as usize, foot)).map(|(_, p)| *p).collect();
    if on.is_empty() { return [rest[foot].t[0], rest[foot].t[1], 0.] }
    let low = on.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
    let size = on.iter().map(|p| p[2]).fold(f32::MIN, f32::max) - low;
    let at: Vec<&V3> = on.iter().filter(|p| p[2] < low + 0.03 * size).collect();
    let s = at.iter().fold([0f32; 3], |a, p| add(a, **p));
    [s[0] / at.len() as f32, s[1] / at.len() as f32, low]
}

/// Whether a walk is one of these: nobody named its feet, and they are not a person's or a beast's.
pub fn is(f: &Figure, w: &Walk) -> bool {
    w.legs.is_empty() && ["foot_l", "forefoot_l"].iter().all(|n| !f.joints.iter().any(|j| crate::rig::moved::plain(&j.name) == *n && !j.name.contains(|c: char| c.is_ascii_digit()))) && find(f).is_some()
}

/// How far the feet go in a cycle at a speed: short quick steps, as small things on many legs take.
fn stride(b: &Body, speed: f32) -> f32 {
    let l = b.wide.max(1e-3);
    (1.15 * l * (speed * speed / (9.81 * l)).powf(0.22)).clamp(0.35 * l, 1.9 * l)
}

/// How long such a walk is in seconds.
pub fn seconds(f: &Figure, w: &Walk) -> Result<f64, String> {
    let b = find(f).ok_or("walk() found no legs")?;
    let ends = [&w.start, &w.stop].iter().filter(|s| s.is_some()).count() as f64 * 0.5;
    if w.speed <= 0. { return Ok((w.cycles as f64 + ends) * f64::from(0.75 * (b.wide / 0.6).sqrt())) }
    let one = f64::from(stride(&b, w.speed as f32)) / w.speed;
    if !w.path.is_empty() {
        return Ok(length(&w.path) / w.speed + ends * one);
    }
    Ok((w.cycles as f64 + ends) * one)
}

/// The turn on the spot of such a body, and how long it takes.
pub fn spun(by: f64) -> Walk {
    Walk { speed: 0., cycles: (by.abs() / 55.).ceil().max(1.) as u32, travel: true, turn: by, start: Some(String::new()), stop: Some(String::new()), ..Walk::at(0.) }
}

fn length(path: &[[f64; 2]]) -> f64 {
    let p = points(path);
    (0..400).map(|i| { let (a, b) = (place(&p, i as f32 / 400.), place(&p, (i + 1) as f32 / 400.)); f64::from(len(sub(b, a))) }).sum()
}

fn points(path: &[[f64; 2]]) -> Vec<V3> {
    let mut p = vec![[0f32; 3]];
    p.extend(path.iter().map(|q| [q[0] as f32, q[1] as f32, 0.]).filter(|q| len(*q) > 1e-6));
    p
}

fn place(p: &[V3], t: f32) -> V3 { if p.len() < 2 { [0.; 3] } else { super::flesh::curve(p, t) } }

/// Where the body is and which way it faces, a share of the way through.
struct Way { path: Vec<V3>, far: Vec<f32>, speed: f32, long: f32, turn: f32, side: f32, ramps: [f32; 2] }

impl Way {
    fn new(w: &Walk, long: f32, cycle: f32) -> Way {
        let path = points(&w.path);
        let far: Vec<f32> = if path.len() < 2 { Vec::new() } else { (0..400).scan(0f32, |s, i| { *s += len(sub(place(&path, (i + 1) as f32 / 400.), place(&path, i as f32 / 400.))); Some(*s) }).collect() };
        let ramp = |on: bool| if on { (0.6 * cycle).min(0.45 * long) } else { 0. };
        Way { path, far, speed: w.speed as f32, long, turn: (w.turn as f32).to_radians(), side: (w.way as f32).to_radians(), ramps: [ramp(w.start.is_some()), ramp(w.stop.is_some())] }
    }

    /// Seconds as if it always went at its full speed: less at a start and before a stop.
    fn gone(&self, t: f32) -> f32 {
        let [a, z] = self.ramps;
        let part = |t: f32, r: f32| if r <= 0. || t >= r { t - r / 2. } else { let x = (t / r).max(0.); r * (x * x * x - x * x * x * x / 2.) };
        let head = if a > 0. { part(t, a) } else { t };
        if z > 0. && t > self.long - z { let left = part((self.long - t).max(0.), z); let whole = (if a > 0. { part(self.long, a) } else { self.long }) - z / 2.; whole - left } else { head }
    }

    fn whole(&self) -> f32 { self.gone(self.long).max(1e-6) }

    /// Beyond either end it goes on as it went.
    fn at(&self, t: f32) -> Trs {
        let g = if self.ramps[0] > 0. && t < 0. { 0. } else if self.ramps[1] > 0. && t > self.long { self.whole() } else { self.gone(t) };
        let u = g / self.whole();
        if self.far.len() > 1 {
            let all = self.far[self.far.len() - 1];
            let want = u.clamp(0., 1.) * all;
            let i = self.far.partition_point(|x| *x < want).min(self.far.len() - 1);
            let before = if i == 0 { 0. } else { self.far[i - 1] };
            let x = (i as f32 + (want - before) / (self.far[i] - before).max(1e-9)) / self.far.len() as f32;
            let d = sub(place(&self.path, (x + 0.02).min(1.)), place(&self.path, (x - 0.02).max(0.)));
            // It faces ahead at the start, and turns into its way from there.
            let yaw = d[0].atan2(-d[1]) * super::flesh::ease(want / (0.12 * all).max(1e-6));
            return Trs { t: place(&self.path, x), r: axis([0., 0., 1.], yaw), ..Trs::HERE };
        }
        let yaw = self.turn * u;
        let far = self.speed * g;
        let round = self.turn;
        // Along an arc whose middle lies to its side.
        let (x, y) = if round.abs() < 1e-5 { (0., -far) } else { let r = self.speed * self.whole() / round; (r * (1. - yaw.cos()), -r * yaw.sin()) };
        let (s, c) = self.side.sin_cos();
        Trs { t: [x * c - y * s, x * s + y * c, 0.], r: axis([0., 0., 1.], yaw), ..Trs::HERE }
    }
}

/// A leg brought to where its tip is `here`, raised so much of a step: how far it falls short.
fn put(f: &Figure, p: &mut [Trs], b: &Body, l: &Leg, here: V3, raised: f32) -> f32 {
    let g0 = &b.rest;
    let rest_out = unit([l.tip[0] - g0[l.limb[0]].t[0], l.tip[1] - g0[l.limb[0]].t[1], 0.]);
    let hip = globals(&f.joints, p)[l.limb[0]].t;
    let now = unit([here[0] - hip[0], here[1] - hip[1], 0.]);
    // The leg turns about its hip as a whole; its foot leans as at rest, and folds under it in the air.
    let yaw = (rest_out[0] * now[1] - rest_out[1] * now[0]).atan2(dot(rest_out, now));
    let side = [-now[1], now[0], 0.];
    let far = (here[0] - hip[0]).hypot(here[1] - hip[1]);
    let far0 = (l.tip[0] - g0[l.limb[0]].t[0]).hypot(l.tip[1] - g0[l.limb[0]].t[1]);
    // Drawn in it stands steeper, stretched out it lies flatter.
    let lean = (22. * (far / far0.max(1e-4) - 1.)).clamp(-14., 14.) + 16. * raised.min(1.);
    let q = qmul(axis(side, (-lean).to_radians()), axis([0., 0., 1.], yaw));
    let foot = sub(here, add(turn(q, l.low), [0., 0., -l.tip[2].min(0.)]));
    let mid0 = lerp(g0[l.limb[0]].t, g0[l.limb[2]].t, 0.5);
    // Its knee stands over it as at rest.
    let bow = turn(axis([0., 0., 1.], yaw), sub(g0[l.limb[1]].t, mid0));
    let pole = add(lerp(hip, foot, 0.5), mul(bow, 4.));
    bend(f, p, l.limb, foot, Some(pole), 1., 0.);
    turned_to(f, p, l.limb[2], norm(qmul(q, g0[l.limb[2]].r)), 1.);
    len(sub(foot, hip)) - 0.999 * l.long
}

/// Whether it goes on many legs and stands on them so.
pub fn stands(f: &Figure) -> bool { is(f, &Walk::at(1.)) }

/// Standing: breath, a shift of its weight now and then, feelers that try the ground and the air,
/// and a leg picked up and set down again.
pub fn idle(f: &Figure, c: &mut Clip, plays: &[Play], fresh: bool, long: bool) -> Result<(), String> {
    let [p] = plays else { return Err("one on many legs does one thing in a clip: idle(), walk() or turn()".into()) };
    if p.what != What::Idle || !fresh { return Err("one on many legs has idle(), walk() and turn(); a person and a beast on two or four legs have the other acts".into()) }
    let b = find(f).ok_or("idle() found no legs that reach the floor")?;
    let end = if long { c.length() } else { p.seconds.unwrap_or(4.) as f32 };
    let n = (end * c.fps).round() as usize + 1;
    c.frames = vec![f.rest(); n];
    let mid = b.rest[b.trunk].t;
    let above = f.joints[b.trunk].parent;
    let seed = p.seed as u32;
    // The legs before the last pair feel; each once, at its own time.
    let front = { let mut o: Vec<usize> = (0..b.legs.len()).collect(); o.sort_by(|x, y| b.legs[*x].tip[1].total_cmp(&b.legs[*y].tip[1])); o };
    let taps: Vec<(usize, f32)> = (0..(end / 1.3).floor() as usize).map(|i| (front[(super::flesh::chance(seed, 60 + i as u32) * (b.legs.len() as f32 * 0.6)) as usize], (i as f32 + 0.3 + 0.3 * super::flesh::chance(seed, 90 + i as u32)) * 1.3)).filter(|t| t.1 + 0.6 < end).collect();
    let waves = |k: f32| (end / k).round().max(1.);
    for (i, p) in c.frames.iter_mut().enumerate() {
        let u = i as f32 / (n - 1).max(1) as f32;
        let t = u * end;
        let w = |k: f32, off: f32| (waves(k) * u * TAU + off).sin();
        let g0 = &b.rest;
        let heave = [0.016 * b.wide * w(4.2, 0.4), 0.012 * b.wide * w(5.3, 1.7), 0.013 * b.wide * w(1.9, 0.) - 0.004 * b.wide];
        let q = qmul(axis([0., 0., 1.], (1.3 * w(5.0, 0.9)).to_radians()), axis([1., 0., 0.], (0.9 * w(1.9, 0.8)).to_radians()));
        let own = Trs { t: add(mid, heave), r: norm(qmul(q, g0[b.trunk].r)), ..Trs::HERE };
        p[b.trunk] = above.map_or(own, |a| own.from(&g0[a]));
        for (j, o) in f.joints.iter().enumerate() {
            let left = o.name.ends_with("_l");
            let off = if left { 0. } else { 2.2 };
            let give = |p: &mut [Trs], a: V3, deg: f32| p[j].r = norm(qmul(o.rest.r, axis(a, deg.to_radians())));
            if o.name.starts_with("abdomen_01") { give(p, [1., 0., 0.], 1.8 * w(1.9, 2.4)) }
            if o.name.starts_with("palp_01") { give(p, [1., 0., 0.], 6. * w(1.45, off) + 5. * w(2.7, off)) }
            if o.name.starts_with("palp_02") { give(p, [1., 0., 0.], 7. * w(1.45, off - 0.9)) }
            if o.name.starts_with("fang_") { give(p, [1., 0., 0.], 3. * w(2.7, 1.)) }
        }
        for (k, l) in b.legs.iter().enumerate() {
            let x = taps.iter().filter(|x| x.0 == k).map(|x| ((t - x.1) / 0.6).clamp(0., 1.)).find(|x| *x > 0. && *x < 1.).unwrap_or(0.);
            let high = (PI * x).sin().max(0.).powi(2);
            put(f, p, &b, l, add([l.tip[0], l.tip[1], 0.], [0., -0.10 * b.wide * high, 0.16 * b.wide * high]), high);
        }
    }
    if c.looped { let first = c.frames[0].clone(); c.frames[n - 1] = first }
    Ok(())
}

pub fn walk(f: &Figure, c: &mut Clip, w: &Walk) -> Result<(), String> {
    if w.over.is_some() || w.slope != [0.; 2] { return Err("walk(slope=, over=) is for two legs or four; one on many legs goes over a flat floor".into()) }
    if w.style.is_some() || w.stance.is_some() { return Err("walk(style=, stance=) is a person's manner; one on many legs has speed, turn, way, path, lift, bob and stand".into()) }
    let b = find(f).ok_or("walk() found no legs that reach the floor")?;
    let long = c.length();
    let ends = [&w.start, &w.stop].iter().filter(|s| s.is_some()).count() as f32 * 0.5;
    let cycles = if w.path.is_empty() { w.cycles as f32 } else { ((w.speed as f32 * long) / stride(&b, w.speed as f32) - ends).round().max(1.) };
    let cycle = long / (cycles + ends);
    let way = Way::new(w, long, cycle);
    let stand = w.stand.map_or(if w.speed as f32 > 1.6 * (9.81 * b.wide).sqrt() * 0.5 { 0.52 } else { 0.60 }, |s| s as f32).clamp(0.35, 0.85);
    let step = w.speed as f32 * cycle * stand;
    if step > 1.5 * b.wide { return Err(format!("steps of {step:.2} m are too long for legs that stand {:.2} m out: walk slower, or in more cycles", b.wide)) }
    let lift = w.lift.map_or(0.17 * b.wide + 0.12 * step, |l| l as f32);
    let bob = w.bob.map_or(0.018 * b.wide, |l| l as f32);
    let sway = w.sway.map_or(0.014 * b.wide, |l| l as f32);
    let crouch = w.crouch as f32;
    let still = w.start.is_some() || w.stop.is_some();
    // What begins, ends or takes a way of its own goes over the ground; a loop stays on its spot unless told.
    let goes = w.travel || still || !w.path.is_empty();
    let n = c.frames.len();
    let turned = |q: Q, v: V3| turn(q, v);
    // When each foot is in the air, and where it comes down: as it is at rest beside the body in the middle of the
    // stand that follows. One that starts has it where it stood, one that stops where it will stay.
    let (starts, stops) = (w.start.is_some(), w.stop.is_some());
    let air = (1. - stand) * cycle;
    let swings: Vec<Vec<([f32; 2], V3)>> = b.legs.iter().map(|l| {
        let home = |t: f32| way.at(t).point([l.tip[0], l.tip[1], 0.]);
        let mut all: Vec<[f32; 2]> = (-2..=cycles.ceil() as i32 + 3).map(|k| { let land = (k as f32 + l.phase) * cycle; [land - air, land] }).collect();
        if starts { all.retain(|s| s[1] - s[0].max(0.) >= 0.5 * air); all.iter_mut().for_each(|s| s[0] = s[0].max(0.)) }
        if stops { all.retain(|s| s[1].min(long) - s[0] >= 0.5 * air); all.iter_mut().for_each(|s| s[1] = s[1].min(long)) }
        let mut out: Vec<([f32; 2], V3)> = vec![([f32::MIN; 2], if starts { home(0.) } else { home(all.first().map_or(0., |s| s[0]) - stand * cycle / 2.) })];
        let last = all.len().wrapping_sub(1);
        out.extend(all.iter().enumerate().map(|(i, s)| (*s, if stops && i == last { home(long) } else { home(s[1] + stand * cycle / 2.) })));
        out
    }).collect();
    let g0 = &b.rest;
    let above = f.joints[b.trunk].parent;
    let kids: Vec<(usize, String)> = f.joints.iter().enumerate().map(|(i, j)| (i, j.name.to_lowercase())).collect();
    let mut events: Vec<Event> = Vec::new();
    let mut short = 0f32;
    for i in 0..n {
        let t = i as f32 / c.fps;
        let at = way.at(t);
        let p = &mut c.frames[i];
        let ph = t / cycle;
        // How much it goes at all: nothing of a stride is in one that stands.
        let on = if still { let v = (way.gone(t + 0.02) - way.gone(t - 0.02)) / 0.04; v.clamp(0., 1.) } else { 1. };
        let beat = ph * TAU;
        let heave = [on * sway * (beat + 0.6).sin(), on * 0.5 * bob * (2. * beat).sin(), on * bob * (2. * beat + 0.9).cos() - crouch];
        let q = qmul(axis([0., 0., 1.], (on * 1.6 * (beat + 0.3).cos()).to_radians()), qmul(axis([0., 1., 0.], (on * 1.3 * (beat + 0.9).sin()).to_radians()), axis([1., 0., 0.], (on * 1.1 * (2. * beat).cos()).to_radians())));
        // The body in its own place, the root under it.
        let mid = g0[b.trunk].t;
        let own = Trs { t: add(mid, heave), r: norm(qmul(q, g0[b.trunk].r)), ..Trs::HERE };
        p[b.trunk] = above.map_or(own, |a| own.from(&g0[a]));
        p[0].t = f.joints[0].rest.t;
        // What is carried behind lags, feelers and jaws feel ahead by turns.
        for (j, name) in &kids {
            let side = if name.ends_with("_l") { 1f32 } else { -1. };
            let give = |p: &mut [Trs], q: Q| p[*j].r = norm(qmul(f.joints[*j].rest.r, q));
            if name.starts_with("abdomen_01") { give(p, qmul(axis([0., 0., 1.], (on * 3.2 * (beat - 0.7).sin()).to_radians()), axis([1., 0., 0.], (on * 2.0 * (2. * beat - 1.1).cos()).to_radians()))) }
            if name == "head" { give(p, axis([0., 0., 1.], (on * 1.8 * (beat - 1.9).sin()).to_radians())) }
            if name.starts_with("palp_01") { give(p, axis([1., 0., 0.], (on * 13. * (beat + if side > 0. { 0. } else { PI }).sin()).to_radians())) }
            if name.starts_with("palp_02") { give(p, axis([1., 0., 0.], (on * 11. * (beat - 0.8 + if side > 0. { 0. } else { PI }).sin()).to_radians())) }
        }
        let back = inv(at.r);
        for (l, swings) in b.legs.iter().zip(&swings) {
            // The last time it was picked up, and whether it is down again.
            let k = swings.iter().rposition(|s| s.0[0] <= t).unwrap_or(0);
            let ([up, down], to) = swings[k];
            let (tip, high) = if k == 0 || t >= down { (to, 0.) } else {
                // It is picked up at once, swung fast and put down from above.
                let s = (t - up) / (down - up);
                (lerp(swings[k - 1].1, to, super::flesh::ease(((s - 0.10) / 0.76).clamp(0., 1.))), lift * (PI * s.powf(0.85)).sin().max(0.).powf(0.8))
            };
            if k > 0 && i > 0 && t >= down && t - down < 1. / c.fps {
                events.push(Event { name: "footstep".into(), t, long: None, bone: Some(f.joints[l.limb[2]].name.clone()) });
            }
            // Seen from the body, which stays on its spot.
            let here = add(turned(back, sub(tip, at.t)), [0., 0., high]);
            short = short.max(put(f, p, &b, l, here, high / lift.max(1e-5)));
        }
        if goes { p[0] = at.then(&p[0]) }
    }
    if short > 0.01 * b.wide { c.notes.push(format!("walk(): its legs are {:.1} cm short of their steps: walk slower, in more cycles, or lower with crouch=", short * 100.)) }
    if c.looped && !goes { let first = c.frames[0].clone(); c.frames[n - 1] = first }
    c.events.append(&mut events);
    Ok(())
}

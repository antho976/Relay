//! Steps that do not go straight ahead for ever: a walk round a curve or along a path, one that
//! starts or stops, and turning on the spot.
//!
//! The way is planned first: how far along it the body is at each moment, and which way the way
//! goes there. Each foot is put down on the way as it goes at the middle of its stand, turned
//! with it, and stays there; the root goes along and turns with it; the body leans into the
//! curve by just as much as its speed asks and looks ahead round it. On the spot the root stays,
//! and the ground turns under it as a game will turn the body.

use super::act::{bend, ease, give, knee_back, turned_to, walk, Leg, Steps};
use super::math::{axis, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::moved::plain;
use super::roam::ground::{grade, Ground, Under};
use super::whole::yaw_of;
use super::{globals, Clip, Figure};
use crate::recipe::Walk;
use relay_mesh::math::{add, dot, len, lerp, mul as scale3, sub, unit, V3};

const UP: V3 = [0., 0., 1.];

fn yaw(a: f64) -> Q {
    axis(UP, a as f32)
}

/// A line on the ground by how far along it one is: places and headings every `STEP` metres, the
/// heading in radians to the left of straight ahead (-Y). Past its ends it goes on as it was.
struct Line {
    at: Vec<([f64; 2], f64)>,
    /// How much it bends past either end, in radians a metre.
    on: f64,
}

const STEP: f64 = 0.01;

impl Line {
    /// From how it bends along the way.
    fn bent(long: f64, on: f64, heading: impl Fn(f64) -> f64) -> Line {
        let n = (long / STEP).ceil().max(1.) as usize;
        let mut at = vec![([0.; 2], heading(0.))];
        for i in 1..=n {
            let (s, last) = (i as f64 * STEP, at[i - 1].0);
            let mid = heading(s - STEP / 2.);
            at.push(([last[0] + mid.sin() * STEP, last[1] - mid.cos() * STEP], heading(s)));
        }
        Line { at, on }
    }

    /// Smoothly through points, from the origin and straight ahead. Its length too.
    fn through(points: &[[f64; 2]]) -> Result<(Line, f64), String> {
        let mut p = vec![[0., 0.]];
        p.extend(points.iter().copied().filter(|q| q[0].hypot(q[1]) > 1e-6));
        if p.len() < 2 {
            return Err("walk() `path` needs a point to go to, such as [(0, -2), (2, -4)]".into());
        }
        // Each point left the way its neighbours lie, as steep as the shorter side is long: no loops.
        let far = |a: [f64; 2], b: [f64; 2]| (b[0] - a[0]).hypot(b[1] - a[1]);
        let n = p.len();
        let way: Vec<[f64; 2]> = (0..n).map(|i| {
            let d = if i == 0 { [0., -1.] } else if i + 1 == n { [p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]] } else { let (a, b) = (far(p[i - 1], p[i]).max(1e-6), far(p[i], p[i + 1]).max(1e-6)); std::array::from_fn(|k| (p[i][k] - p[i - 1][k]) / a + (p[i + 1][k] - p[i][k]) / b) };
            let l = d[0].hypot(d[1]).max(1e-9);
            [d[0] / l, d[1] / l]
        }).collect();
        let mut fine = vec![p[0]];
        for i in 0..n - 1 {
            let l = far(p[i], p[i + 1]);
            for k in 1..=200 {
                let x = k as f64 / 200.;
                let (x2, x3) = (x * x, x * x * x);
                fine.push(std::array::from_fn(|a| (2. * x3 - 3. * x2 + 1.) * p[i][a] + (x3 - 2. * x2 + x) * l * way[i][a] + (3. * x2 - 2. * x3) * p[i + 1][a] + (x3 - x2) * l * way[i + 1][a]));
            }
        }
        // Read again at even steps, its bends eased over a step's length.
        let mut along = vec![0.];
        for w in fine.windows(2) {
            along.push(along[along.len() - 1] + far(w[0], w[1]));
        }
        let long = along[along.len() - 1];
        let heads: Vec<f64> = { let mut last = 0f64; fine.windows(2).map(|w| { let a = (w[1][0] - w[0][0]).atan2(w[0][1] - w[1][1]); last += (a - last + std::f64::consts::PI).rem_euclid(std::f64::consts::TAU) - std::f64::consts::PI; last }).collect() };
        let raw = |s: f64| { let i = along.partition_point(|a| *a < s.clamp(0., long)).clamp(1, heads.len()); if s <= 0. { 0. } else { heads[i - 1] } };
        let soft = |s: f64| (-10..=10).map(|k| raw(s + k as f64 * 0.02)).sum::<f64>() / 21.;
        Ok((Line::bent(long, 0., soft), long))
    }

    fn get(&self, s: f64) -> ([f64; 2], f64) {
        let last = self.at.len() - 1;
        let x = s / STEP;
        if x >= 0. && x <= last as f64 {
            let i = (x.floor() as usize).min(last.saturating_sub(1));
            let (a, b, t) = (self.at[i], self.at[(i + 1).min(last)], x - i as f64);
            return ([a.0[0] + (b.0[0] - a.0[0]) * t, a.0[1] + (b.0[1] - a.0[1]) * t], a.1 + (b.1 - a.1) * t);
        }
        // On from an end, round if it was going round.
        let (p, h) = self.at[if x < 0. { 0 } else { last }];
        let d = if x < 0. { s } else { s - last as f64 * STEP };
        let mid = h + self.on * d / 2.;
        let l = if (self.on * d).abs() < 1e-6 { d } else { 2. * (self.on * d / 2.).sin() / self.on };
        ([p[0] + mid.sin() * l, p[1] - mid.cos() * l], h + self.on * d)
    }
}

/// What the steps are to do.
pub struct Plan<'a> {
    pub walk: &'a Walk,
    /// Degrees to its left through the whole clip, on the spot where it does not walk.
    pub turn: f64,
    /// Poses it starts from and comes to; none for one that is walking already.
    pub start: Option<Vec<Trs>>,
    pub stop: Option<Vec<Trs>>,
    /// What it goes over, where that is not a flat floor.
    pub ground: Ground,
}

/// How long after its last step a body that stops takes to come to rest, as a share of a cycle: the faster it came, the longer.
fn settles(w: &Walk) -> f64 { 0.35 + 0.5 * (w.speed / 4.).clamp(0., 1.) }
/// And how long one that starts takes to get over the foot that stays, before it moves the other.
const LEAD: f64 = 0.2;

impl Plan<'_> {
    /// Whether the plain walk will not do.
    pub fn needed(w: &Walk) -> bool {
        w.turn != 0. || !w.path.is_empty() || w.start.is_some() || w.stop.is_some() || w.over.is_some()
    }
}

/// How many cycles a clip is long, with its coming to rest.
pub fn beats(w: &Walk) -> f64 {
    w.cycles as f64 + if w.start.is_some() { LEAD } else { 0. } + if w.stop.is_some() { settles(w) } else { 0. }
}

/// How long a path is, for how long it takes.
pub fn length(path: &[[f64; 2]]) -> Result<f64, String> {
    Ok(Line::through(path)?.1)
}

/// How a body stands that no pose was given for: as it walks, but still, its arms at its sides.
pub fn standing(f: &Figure, w: &Walk) -> Result<Vec<Trs>, String> {
    let mut c = Clip { fps: 30., looped: true, frames: vec![f.rest(); 2], ..Clip::default() };
    let still = Walk { speed: 0.02, cycles: 1, stand: Some(0.62), lift: Some(0.), bob: Some(0.), sway: Some(0.), twist: Some(0.), swing: Some(0.01), lean: Some(0.), narrow: 1., crouch: w.crouch, travel: false, ..w.clone() };
    walk(f, &mut c, &still)?;
    let mut p = c.frames.swap_remove(0);
    let rest = f.rest();
    // On its feet as it is at rest, the hips over them.
    for j in super::motion::feet(f) {
        let mut k = Some(j);
        while let Some(i) = k.filter(|i| plain(&f.joints[*i].name) != "pelvis" && !plain(&f.joints[*i].name).starts_with("spine")) {
            p[i] = rest[i];
            k = f.joints[i].parent;
        }
        (0..p.len()).filter(|i| super::motion::under(f, *i, j)).for_each(|i| p[i] = rest[i]);
    }
    let pelvis = f.joints.iter().position(|j| plain(&j.name) == "pelvis").ok_or("walk() needs a pelvis")?;
    p[pelvis] = Trs { r: rest[pelvis].r, ..rest[pelvis] };
    Ok(p)
}

/// One stand of a foot: where, turned how, and when.
#[derive(Clone, Copy)]
struct Print {
    at: V3,
    yaw: f64,
    from: f64,
    to: f64,
    /// Tipped so as it lands and leaves.
    strike: f64,
    push: f64,
    /// How the ground under it is turned.
    tilt: Q,
    /// When it would land and leave on a floor.
    due: [f64; 2],
}

/// Fills the clip with the plan's steps.
pub fn go(f: &Figure, c: &mut Clip, plan: &Plan) -> Result<(), String> {
    let w = plan.walk;
    let rest = globals(&f.joints, &f.rest());
    let whole = c.length() as f64;
    let cycles = w.cycles as f64;
    let cycle = whole / beats(w);
    // The walk's own time: its first step is at zero, the clip begins a little before.
    let begin = if plan.start.is_some() { -LEAD * cycle } else { 0. };
    let whole = whole + begin;
    let on_spot = w.speed <= 0.;
    let steady = Walk { speed: if on_spot { 0.4 } else { w.speed }, cycles: 1, travel: false, turn: 0., path: Vec::new(), start: None, stop: None, ..w.clone() };
    let mut steps = Steps::new(f, &rest, &steady, cycle)?;
    let person = steps.person;
    if on_spot && plan.turn > 0. {
        // The foot on the side it turns to goes first.
        steps.legs.iter_mut().for_each(|l| l.phase = (l.phase + 0.5).fract());
    }
    // One cycle of the plain walk for how the body goes, frame by frame what the walk's own loop is: one leads into the other.
    let fine = ((cycle * f64::from(c.fps)).round() as usize).max(12);
    let mut stride = Clip { fps: (fine as f64 / cycle) as f32, looped: true, frames: vec![f.rest(); fine + 1], ..Clip::default() };
    walk(f, &mut stride, &steady)?;

    // How fast it goes at a moment, as a share of its speed.
    let end = cycles * cycle;
    let ramp = 0.9 * cycle;
    let pace = |t: f64| -> f64 {
        if on_spot { return 0. }
        let a = if plan.start.is_some() { ease((t / ramp).clamp(0., 1.)) } else { 1. };
        let b = if plan.stop.is_some() { ease(((end - t) / ramp).clamp(0., 1.)) } else { 1. };
        a.min(b)
    };
    // How far it is by then: the pace added up, on past both ends.
    let dt = cycle / 400.;
    let (before, after) = (2. * cycle, whole + 2. * cycle);
    let mut far = vec![0.];
    let count = ((after + before) / dt).ceil() as usize;
    for i in 0..count {
        far.push(far[i] + pace((i as f64 + 0.5) * dt - before) * w.speed.max(0.) * dt);
    }
    let read = |t: f64| { let x = ((t + before) / dt).clamp(0., count as f64); let i = (x.floor() as usize).min(count - 1); far[i] + (far[i + 1] - far[i]) * (x - i as f64) };
    let zero = read(begin);
    let gone = |t: f64| read(t) - zero;
    let total = gone(whole);
    let turns = plan.turn.to_radians();
    let line = if !w.path.is_empty() {
        let (line, long) = Line::through(&w.path)?;
        if (long - total).abs() > long * 0.02 + 0.02 {
            return Err(format!("the path is {long:.2} m and the walk goes {total:.2} m in {whole:.2} s: leave the clip's length out, or make it fit"));
        }
        line
    } else if on_spot || total < 1e-6 {
        Line { at: vec![([0.; 2], 0.)], on: 0. }
    } else if c.looped || !w.travel && plan.start.is_none() && plan.stop.is_none() {
        Line::bent(total, turns / total, |s| turns * s / total)
    } else {
        // It comes out of straight ahead and goes into it again, so that it follows and leads to a straight walk.
        Line::bent(total, 0., |s| turns * bend_in((s / total).clamp(0., 1.)))
    };
    let path = !w.path.is_empty();
    let scale = if path { line.at.len() as f64 * STEP / total.max(1e-6) } else { 1. };
    let scale = if (scale - 1.).abs() < 0.03 { scale } else { 1. };
    let place = |t: f64| -> ([f64; 2], f64) {
        if on_spot { ([0.; 2], turns * ease(((t - 0.06 * cycle) / (end - 0.06 * cycle)).clamp(0., 1.))) } else { line.get(gone(t) * scale) }
    };
    let root = |t: f64| -> Trs { let (p, a) = place(t); Trs { t: [p[0] as f32, p[1] as f32, 0.], r: yaw(a), s: [1.; 3] } };

    // ---- where each foot stands
    let poses = [&plan.start, &plan.stop].map(|p| p.as_ref().map(|p| globals(&f.joints, p)));
    let stands = steps.stand * cycle;
    let mut prints: Vec<Vec<Print>> = steps.legs.iter().map(|l| {
        let ankle = l.limb[2];
        // Where a foot is when the body stands, seen from the root.
        let seen = |g: &[Trs]| (g[ankle].t, 2. * f64::from(yaw_of(qmul(g[ankle].r, inv(rest[ankle].r)))[2]).asin());
        let set = |w: &Trs, (p, a): (V3, f64), turned: f64| -> (V3, f64) { let q = w.point(p); ([q[0], q[1], 0.], a + turned) };
        let mut out: Vec<Print> = Vec::new();
        for k in -2..(cycles as i64 + 3) {
            let from = (k as f64 + l.phase) * cycle;
            let to = from + stands;
            let first = plan.start.is_some() && from <= 1e-6;
            let last = plan.stop.is_some() && to >= end - 1e-6;
            // One that runs has a foot in the air just then: it stands till the start, and from the end.
            let (from, to) = (if last { from.min(end) } else { from }, if first { to.max(0.) } else { to });
            let mid = (from + to) / 2.;
            let (at, turned) = if let (true, Some(g)) = (first, &poses[0]) {
                set(&root(begin), seen(g), place(begin).1)
            } else if let (true, Some(g)) = (last, &poses[1]) {
                set(&root(whole), seen(g), place(whole).1)
            } else {
                // A leg before or behind the middle of the body goes the way its own part of it does.
                // One that runs has it behind its hips by the middle of its stand.
                let (p, a) = if on_spot { place(mid) } else { line.get(gone(mid - steps.behind * stands) * scale - l.home[1] as f64) };
                let y = if on_spot { l.home[1] } else { 0. };
                let much = if on_spot { 0. } else { pace(mid) as f32 };
                let wide = rest[ankle].t[0] + (l.home[0] - rest[ankle].t[0]) * much;
                let q = turn(yaw(a), [wide, y, 0.]);
                ([p[0] as f32 + q[0], p[1] as f32 + q[1], 0.], a + f64::from(l.toes * much))
            };
            let hard = |t: f64| if on_spot { 0.3 } else { pace(t).max(0.3) };
            out.push(Print { at, yaw: turned, from: if first { f64::MIN } else { from }, to: if last { f64::MAX } else { to }, strike: steps.strike * hard(from), push: steps.push * hard(to), tilt: STILL, due: [from, to] });
            if last {
                break;
            }
        }
        // Of stands before the first step only the last counts.
        while out.len() > 1 && out[1].from == f64::MIN {
            out.remove(0);
        }
        out
    }).collect();
    let most = prints.iter().flatten().filter(|p| p.from > f64::MIN && p.to < f64::MAX).map(|p| { let a = |t: f64| place(t.clamp(-cycle, whole + cycle)).1; (a(p.to) - a(p.from)).abs().to_degrees() }).fold(0f64, f64::max);
    if most > if on_spot { 125. } else { 80. } {
        return Err(format!("it turns {most:.0} degrees while a foot stands: go slower round it, turn less, or in more cycles{}", if on_spot { "" } else { "; turn() turns on the spot" }));
    }

    // ---- each put on what is there
    let ground = &plan.ground;
    let scene = ground.is_scene();
    let flat = ground.is_flat();
    // When each foot is passed over, and how high it stands then: the body goes along between those.
    let mut stood: Vec<(f64, f64)> = Vec::new();
    // How long two feet are down at once, but for a moment.
    let spare = ((steps.stand - 0.53) * cycle).max(0.);
    if !flat {
        let soles: Vec<Vec<V3>> = steps.legs.iter().map(|l| l.sole.under(9)).collect();
        // In the order they are put down, each looked for near where the last one was.
        let mut order: Vec<(usize, usize)> = prints.iter().enumerate().flat_map(|(k, p)| (0..p.len()).map(move |i| (k, i))).collect();
        order.sort_by(|a, b| prints[a.0][a.1].from.total_cmp(&prints[b.0][b.1].from).then(prints[a.0][a.1].to.total_cmp(&prints[b.0][b.1].to)));
        // Far enough past either end nothing need be there.
        let mut near = if scene { ground.high(0., 0., steps.long as f32).unwrap_or(0.) } else { 0. };
        for (k, i) in order {
            let p = prints[k][i];
            let goes = p.from > f64::MIN && p.to < f64::MAX;
            let lay = ground.lay(p.at, yaw(p.yaw), &soles[k], near, steps.long as f32, goes);
            // One put further back leaves earlier, one further ahead lands later, as far as another foot is down by then.
            if scene && goes {
                let way = turn(yaw(p.yaw), [0., -1., 0.]);
                let on = f64::from(dot(sub(lay.at, p.at), [way[0], way[1], 0.])) / w.speed.max(0.3);
                if on < 0. { prints[k][i].to += on.max(-spare) } else { prints[k][i].from += on.min(spare) }
            }
            (prints[k][i].at, prints[k][i].tilt) = (lay.at, lay.tilt);
            near = lay.at[2];
            let mid = (p.from.max(begin - cycle) + p.to.min(whole + cycle)) / 2.;
            if scene { stood.push((mid, f64::from(lay.at[2]))) }
        }
        stood.sort_by(|a, b| a.0.total_cmp(&b.0));
    }
    // How high the ground is under a body on its way from foot to foot.
    let level = |t: f64| -> f64 {
        let Some(k) = stood.iter().position(|s| s.0 > t) else { return stood.last().map_or(0., |s| s.1) };
        if k == 0 { return stood[0].1 }
        let (a, b) = (stood[k - 1], stood[k]);
        a.1 + (b.1 - a.1) * ease(((t - a.0) / (b.0 - a.0).max(1e-6)).clamp(0., 1.))
    };
    let level = |t: f64| if stood.is_empty() { 0. } else { (-4..=4).map(|k| level(t + f64::from(k) / 4. * 0.16 * cycle)).sum::<f64>() / 9. };
    let root = |t: f64| -> Trs { let r = root(t); if flat { r } else if scene { Trs { t: [r.t[0], r.t[1], level(t) as f32], ..r } } else { Trs { t: turn(ground.tilt, r.t), ..r } } };
    // How steep it goes up just now, in degrees.
    let steep = |t: f64| -> f64 {
        if flat || on_spot { return 0. }
        if !scene { return grade(&Walk { way: place(t).1.to_degrees(), slope: w.slope, ..Walk::at(1.) }) }
        let d = 0.3 * cycle;
        ((level(t + d) - level(t - d)) / (gone(t + d) - gone(t - d)).max(0.15 * steps.long)).atan().to_degrees().clamp(-35., 35.)
    };

    // Getting going its weight is ahead of its feet, stopping it is behind them; there it swings past the middle and back before it is still.
    let hold = |t: f64, much: f64, most: f64| -> f64 { let x = (t / ramp).clamp(0., 1.); most * (0.65 * w.speed * much * 6. * x * (1. - x) / ramp / 9.81 / most).tanh() };
    let falls = person && !on_spot && w.speed > 0.;
    let brakes: Vec<f64> = if falls && plan.stop.is_some() {
        let (dt, slow) = (0.005, (steps.long / 0.95).max(0.1).sqrt());
        let (stiff, damp) = (std::f64::consts::TAU / (0.66 * slow), 0.34);
        let (mut x, mut v) = (0f64, 0f64);
        (0..((whole - end + ramp) / dt).ceil() as usize + 1).map(|i| {
            // It feels it a little before it does it, and has the lean it went with to come out of.
            let t = end - ramp + i as f64 * dt;
            let to = hold(end - t - 0.10 * slow, 1.12, 0.36);
            v += (stiff * stiff * (to - x) - 2. * damp * stiff * v) * dt;
            x += v * dt;
            x * ease(((whole - 0.05 * cycle - t) / (0.24 * slow)).clamp(0., 1.))
        }).collect()
    } else { Vec::new() };
    // How far it leans ahead for that, in radians.
    let braced = |t: f64| -> f64 {
        if !falls { return 0. }
        let a = if plan.start.is_some() { hold(t + 0.05 * cycle, 1., 0.38) * ease(((t - begin) / (0.15 * cycle)).clamp(0., 1.)) } else { 0. };
        let i = ((t - end + ramp) / 0.005).max(0.) as usize;
        a - brakes.get(i).copied().unwrap_or(0.)
    };

    // ---- the body, frame by frame
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let pelvis = find("pelvis").ok_or("walk() needs a pelvis")?;
    let spine: Vec<usize> = (1..=9).filter_map(|i| find(&format!("spine_{i:02}"))).collect();
    let head: Vec<usize> = ["neck_01", "head"].iter().filter_map(|n| find(n)).collect();
    let chest = spine.last().copied().unwrap_or(pelvis);
    let (hip, back) = (rest[pelvis].t, (rest[pelvis].t[1] - rest[chest].t[1]).max(0.));
    // How fast it turns and how far that makes it lean, eased over a third of a second.
    let soft = |g: &dyn Fn(f64) -> f64, t: f64, wide: f64| (-6..=6).map(|k| g(t + k as f64 / 6. * wide)).sum::<f64>() / 13.;
    let turning = |t: f64| (place(t + 0.02).1 - place(t - 0.02).1) / 0.04;
    // Where it leads into the walk itself it goes on a little, so that what is smoothed at its ends is as it is in there.
    let more = ((0.35 * c.fps) as usize).min((0.9 * cycle * f64::from(c.fps)) as usize);
    let past = [plan.start.is_none(), plan.stop.is_none()].map(|open| if open && person && !c.looped && !on_spot && !scene && c.frames.len() > 1 { more } else { 0 });
    let own = c.frames.len();
    c.frames.splice(0..0, vec![f.rest(); past[0]]);
    c.frames.extend(vec![f.rest(); past[1]]);
    let first = begin - past[0] as f64 / f64::from(c.fps);
    let n = c.frames.len();
    // How near a moment is to one it stands at, as the pose it was given: 1 at it.
    let still = |t: f64| -> f64 {
        let near = |by: f64| 1. - ease((by / (0.25 * cycle)).clamp(0., 1.));
        f64::max(if plan.start.is_some() { near(t - begin) } else { 0. }, if plan.stop.is_some() { near(whole - t) } else { 0. })
    };
    // How each foot gets over what lies between where it stands and where it stands next.
    let ways: Vec<Vec<Over>> = steps.legs.iter().zip(&prints).map(|(l, p)| if scene { p.windows(2).map(|p| Over::what(&steps, l, &p[0], &p[1], ground)).collect() } else { Vec::new() }).collect();
    // What it lifts high it lifts sooner and puts down later.
    for (p, ways) in prints.iter_mut().zip(&ways) {
        for (i, o) in ways.iter().enumerate() {
            let more = spare * f64::from(o.high / (0.25 * steps.long as f32)).min(1.);
            if p[i].from > f64::MIN { p[i].to = p[i].to.min(p[i].due[1] - more) }
            if p[i + 1].to < f64::MAX { p[i + 1].from = p[i + 1].from.max(p[i + 1].due[0] + more) }
        }
    }
    let mut put: Vec<Vec<Put>> = Vec::with_capacity(n);
    for (i, p) in c.frames.iter_mut().enumerate() {
        let t = first + i as f64 / c.fps as f64;
        let much = if on_spot { 0. } else { soft(&pace, t, 0.1 * cycle) };
        let mut pose = stride.at(((t / cycle).rem_euclid(1.) * cycle) as f32);
        // Between standing and walking by how fast it goes.
        let near = if t < whole / 2. && plan.start.is_some() || plan.stop.is_none() { &plan.start } else { &plan.stop };
        let near = if on_spot { if t < end / 2. { &plan.start } else { &plan.stop } } else { near };
        if let Some(q) = near {
            pose = if let (true, Some(a), Some(b)) = (on_spot, &plan.start, &plan.stop) {
                let x = ease(((t - begin) / (end - begin)).clamp(0., 1.)) as f32;
                a.iter().zip(b).map(|(a, b)| a.mix(b, x)).collect()
            } else {
                q.iter().zip(&pose).map(|(a, b)| a.mix(b, much as f32)).collect()
            };
        }
        let now = root(t);
        let here = place(t).1;
        let speed = w.speed.max(0.) * much;
        let lean = (speed * soft(&turning, t, 0.15) / 9.81).atan();
        let ahead = (soft(&|t| place(t).1, t + 0.4, 0.1) - here).clamp(-0.6, 0.6);
        // A body that starts, stops or turns on the spot is over the foot that stays before the other leaves.
        let over: f64 = steps.legs.iter().zip(&prints).filter(|_| person).map(|(l, p)| {
            let air = p.windows(2).enumerate().map(|(k, s)| { let (a, b) = (s[0].to, s[1].from); let (e, d) = (0.13 * cycle, if k == 0 && plan.start.is_some() { 0.3 * cycle } else { 0.13 * cycle }); (ease(((t - a + d) / d).clamp(0., 1.)) * ease(((b + e - t) / e).clamp(0., 1.))) * lifted(&s[0], &s[1], steps.long) }).fold(0f64, f64::max);
            -air * f64::from(rest[l.limb[2]].t[0])
        }).sum::<f64>() * 0.45 * (1. - much) * (1. - still(t));
        let g = globals(&f.joints, &pose);
        let mut q = g[pelvis];
        let brace = braced(t);
        q.r = norm(qmul(axis([1., 0., 0.], brace as f32 * 0.4), q.r));
        // Its hips go that way too, and its knees give when it has to be held.
        q.t = add(q.t, [0., -(brace.sin() * 0.28) as f32 * hip[2], -((-brace).max(0.).sin() * 0.24) as f32 * hip[2]]);
        let round = if person || on_spot { 0. } else { turning(t) / speed.max(0.1) };
        q.r = norm(qmul(axis([0., 1., 0.], lean as f32 * 0.85), qmul(yaw(-round * f64::from(hip[1])), q.r)));
        q.t = add(q.t, [(lean.sin() * f64::from(hip[2]) + over + round * f64::from(hip[1] * hip[1]) / 2.) as f32, 0., -((1. - lean.cos()) * f64::from(hip[2])) as f32]);
        pose[pelvis] = f.joints[pelvis].parent.map_or(q, |u| q.from(&g[u]));
        let share = |k: usize| 1. / k.max(1) as f32;
        for &j in &spine {
            // The back bends round the curve, straightens a little out of the lean, and leads the turn.
            let a = (if person { ahead * 0.3 } else { round * f64::from(back) }) as f32;
            let turned = qmul(axis(UP, a * share(spine.len())), axis([0., 1., 0.], -lean as f32 * 0.2 * share(spine.len())));
            give(&rest, &mut pose, j, qmul(axis([1., 0., 0.], brace as f32 * 0.6 * share(spine.len())), turned));
        }
        for &j in &head {
            let turned = qmul(axis(UP, ahead as f32 * 0.45 * share(head.len())), axis([0., 1., 0.], -lean as f32 * 0.5 * share(head.len())));
            // Its eyes stay on where it goes.
            give(&rest, &mut pose, j, qmul(axis([1., 0., 0.], -brace as f32 * 0.65 * share(head.len())), turned));
        }
        // Up a hill it is bent into it from the hips, and its hips are behind its feet; down it, it stays upright.
        let hill = steep(t) * much;
        if hill != 0. {
            let told = if scene { hill } else { hill - grade(w) };
            let bent = if told > 0. { 0.8 * told } else { 0.28 * told } as f32;
            let g = globals(&f.joints, &pose);
            let mut q = g[pelvis];
            q.r = norm(qmul(axis([1., 0., 0.], (bent * 0.3).to_radians()), q.r));
            if scene { q.t = add(q.t, [0., (0.0016 * hill.max(0.) * steps.long) as f32, 0.]) }
            pose[pelvis] = f.joints[pelvis].parent.map_or(q, |u| q.from(&g[u]));
            for &j in &spine { give(&rest, &mut pose, j, axis([1., 0., 0.], (bent * 0.7 * share(spine.len())).to_radians())) }
            for &j in &head { give(&rest, &mut pose, j, axis([1., 0., 0.], (-bent * 0.6 * share(head.len())).to_radians())) }
        }
        *p = pose;
        // The feet as they are on the ground, seen from the root.
        let seen = |q: V3| turn(inv(now.r), sub(q, now.t));
        put.push(steps.legs.iter().zip(&prints).zip(&ways).map(|((l, p), ways)| {
            let (q, tip, with, a, tilt) = foot(&steps, l, p, t, ground, ways);
            (seen(q), tip, with, a - here, if flat { STILL } else { norm(qmul(inv(now.r), qmul(tilt, now.r))) })
        }).collect());
    }

    // ---- the legs, the hips as low as they need to be
    let mut short = vec![0f32; n];
    for (i, (p, feet)) in c.frames.iter().zip(&put).enumerate() {
        let g = globals(&f.joints, p);
        let t = first + i as f64 / c.fps as f64;
        for (l, (to, ..)) in steps.legs.iter().zip(feet) {
            // Steps leave the knees a little bent; standing they are as straight as they were.
            let most = poses[usize::from(t > whole / 2.)].as_ref().map_or(0.996, |g| (len(sub(g[l.limb[0]].t, g[l.limb[2]].t)) / l.long).max(0.996));
            let (hip, far) = (g[l.limb[0]].t, l.long * (0.996 + (most - 0.996) * still(t) as f32));
            let flat = (hip[0] - to[0]).hypot(hip[1] - to[1]);
            if flat >= far {
                return Err(format!("steps of {flat:.2} m are too long for legs of {:.2} m at {:.2} s: walk slower, or in more cycles", l.long, i as f32 / c.fps));
            }
            short[i] = short[i].max(hip[2] - to[2] - (far * far - flat * flat).sqrt());
        }
    }
    let get = |v: &[f32], i: i64| if c.looped { v[i.rem_euclid((n as i64 - 1).max(1)) as usize] } else { v[i.clamp(0, n as i64 - 1) as usize] };
    let wide = ((c.fps as f64 * cycle * 0.12).round() as i64).max(1);
    // Eased over less and less toward a pose it stands in, which stays as it is.
    let wide = |i: i64| wide.min(if plan.start.is_some() { i } else { wide }).min(if plan.stop.is_some() { n as i64 - 1 - i } else { wide });
    let peak: Vec<f32> = (0..n as i64).map(|i| (-wide(i)..=wide(i)).map(|k| get(&short, i + k)).fold(0., f32::max)).collect();
    let down: Vec<f32> = (0..n as i64).map(|i| { let w = wide(i) / 2; (-w..=w).map(|k| get(&peak, i + k)).sum::<f32>() / (2 * w + 1) as f32 }).collect();
    let fps = c.fps as f64;
    for (i, (p, feet)) in c.frames.iter_mut().zip(&put).enumerate() {
        let g = globals(&f.joints, p);
        let to = Trs { t: add(g[pelvis].t, [0., 0., -down[i]]), ..g[pelvis] };
        p[pelvis] = f.joints[pelvis].parent.map_or(to, |u| to.from(&g[u]));
        for (l, (to, tip, with, a, tilt)) in steps.legs.iter().zip(feet) {
            let g = globals(&f.joints, p);
            // The knee points between the way the hips face and the way the foot does.
            let side = if knee_back(l.limb, &rest) { 9. } else { -9. };
            let mut out = turn(yaw(a * 0.5), [0., side, 0.]);
            let t = first + i as f64 / fps;
            if let Some(g) = &poses[usize::from(t > whole / 2.)] {
                // Standing, just where the pose has it.
                let [up, mid, end] = l.limb.map(|j| g[j].t);
                let along = unit(sub(end, up));
                let off = sub(sub(mid, up), scale3(along, dot(sub(mid, up), along)));
                if len(off) > 1e-4 {
                    out = lerp(out, scale3(unit(off), 9.), still(t) as f32);
                }
            }
            let pole = add(g[l.limb[0]].t, out);
            let own = l.limb.map(|j| p[j].r);
            bend(f, p, l.limb, *to, Some(pole), 1., 0.);
            // A solved knee is never quite straight; one that stands may be.
            let keep = ease(((still(t) - 0.85) / 0.15).clamp(0., 1.)) as f32;
            if keep > 0. && flat {
                l.limb.iter().zip(own).for_each(|(j, own)| p[*j].r = slerp(p[*j].r, own, keep));
            }
            let tipped = |t: f64| { let q = qmul(yaw(*a), axis([1., 0., 0.], (t as f32).to_radians())); if flat { q } else { qmul(*tilt, q) } };
            turned_to(f, p, l.limb[2], qmul(tipped(*tip), rest[l.limb[2]].r), 1.);
            if let Some(toe) = l.toe {
                turned_to(f, p, toe, qmul(tipped(if *tip > 0. { tip * with } else { *tip }), rest[toe].r), 1.);
            }
        }
        if w.travel || on_spot || plan.start.is_some() || plan.stop.is_some() || path {
            p[0] = root(first + i as f64 / fps).then(&f.joints[0].rest);
        }
    }
    if steps.person {
        let two = f.holds.iter().any(|h| h.on.as_ref().is_some_and(|o| o.follows));
        // The arms of the walk itself are off its body already: where it leads into that they are just as they are in there.
        let near = |i: usize, open: usize| if open > 0 { super::fitted::ease((i as f32 / more.max(1) as f32).min(1.)) } else { 1. };
        super::acting::clear::swinging(f, &mut c.frames[..], c.fps, c.looped, [two; 2], |_, i| near(i.saturating_sub(past[0]), past[0]) * near((past[0] + own - 1).saturating_sub(i), past[1]));
    }
    c.frames.drain(..past[0]);
    c.frames.truncate(own);
    if !flat {
        let goes = if w.travel || plan.start.is_some() || plan.stop.is_some() || path { [0.; 3] } else { sub(root(whole).t, root(begin).t) };
        c.roam = super::roam::Roamed { under: Some(if scene { Under::Scene } else { Under::Slope(w.slope.map(|x| x as f32)) }), goes, stands: (goes == [0.; 3] && !c.looped).then(|| root(whole).t[2]), ..Default::default() };
    }
    let r = |x: f64, by: f64| (x * by).round() / by;
    let head = place(whole).1 - place(begin).1;
    let mut did = serde_json::json!({"turned": r(head.to_degrees(), 10.), "goes": r(total, 100.), "cycle_s": r(cycle, 1000.)});
    if head.abs() > 0.02 && total > 0.01 {
        let tight = (0..=60).map(|i| { let s = total * i as f64 / 60.; (line.get(s + 0.05).1 - line.get(s - 0.05).1).abs() / 0.1 }).fold(0f64, f64::max);
        did["tightest_m"] = serde_json::json!(r(1. / tight.max(1e-6), 100.));
        did["lean"] = serde_json::json!(r((w.speed * w.speed * tight / 9.81).atan().to_degrees(), 10.));
    }
    c.did.push(serde_json::json!({ "steps": did }));
    Ok(())
}

/// Nothing, then evenly, then nothing: how a heading goes over that starts and ends straight.
fn bend_in(x: f64) -> f64 {
    // Its slope comes up over the first quarter and goes down over the last.
    let e = 0.25;
    let up = |x: f64| x * x / (2. * e);
    (if x < e { up(x) } else if x > 1. - e { 1. - e - up(1. - x) } else { x - e / 2. }) / (1. - e)
}

/// How much of a step there is between two stands: none for a foot that stays where it is.
fn lifted(a: &Print, b: &Print, long: f64) -> f64 {
    let d = f64::from((b.at[0] - a.at[0]).hypot(b.at[1] - a.at[1])) + (b.yaw - a.yaw).abs() * 0.2;
    ((d - 0.004) / (0.25 * long)).clamp(0., 1.).sqrt()
}

/// A foot at a moment: its ankle on the ground, how it and its toes are tipped, how it is turned, and the ground under it.
type Put = (V3, f64, f64, f64, Q);

/// A foot's ankle where it stands, tipped so.
fn rolled(l: &Leg, p: &Print, tip: f64, flat: bool) -> V3 {
    let [back, up] = l.sole.roll(tip);
    let v = add(turn(yaw(p.yaw), [0., back, 0.]), [0., 0., up]);
    add(p.at, if flat { v } else { turn(p.tilt, v) })
}

/// Where a foot is at a moment. `ways`: how it gets over what a scene has between where it stands.
fn foot(s: &Steps, l: &Leg, prints: &[Print], t: f64, ground: &Ground, ways: &[Over]) -> Put {
    let flat = ground.is_flat();
    let on = |p: &Print, tip: f64| rolled(l, p, tip, flat);
    let k = prints.iter().rposition(|p| p.from <= t).unwrap_or(0);
    let p = &prints[k];
    if t <= p.to || k + 1 == prints.len() {
        // One it stood on before, or will after, is not landed on or left.
        let long = if ground.is_scene() && p.from > f64::MIN && p.to < f64::MAX { p.to - p.from } else { s.stand * s.cycle };
        let at = if p.to == f64::MAX { ((t - p.from) / long).min(0.5) } else { 1. - (p.to - t) / long };
        let at = if p.from == f64::MIN { 0.5 + 0.5 * (1. - (p.to - t) / (0.25 * s.cycle)).clamp(0., 1.) } else { at };
        let next = prints.get(k + 1).map_or(0., |n| lifted(p, n, s.long));
        let last = k.checked_sub(1).map_or(1., |i| lifted(&prints[i], p, s.long));
        let tip = s.tip(at.clamp(0., 1.), p.strike * last, p.push * next);
        return (on(p, tip), tip, 0., p.yaw, p.tilt);
    }
    let n = &prints[k + 1];
    let x = ((t - p.to) / (n.from - p.to)).clamp(0., 1.);
    if !flat { return ways.get(k).copied().unwrap_or_default().at(s, l, p, n, x) }
    let much = lifted(p, n, s.long);
    let (push, strike) = (p.push * much, n.strike * much);
    let (gone, tip, with, high) = flown(s, l, p, n, much, x);
    // It comes round as it goes over.
    let mut q = lerp(on(p, push), on(n, strike), gone);
    q[2] = l.sole.clear(tip, with) + high;
    if l.air.is_some() { let by = turn(yaw(p.yaw + (n.yaw - p.yaw) * x), [l.round(s.long, x) * much as f32, 0., 0.]); q = add(q, by) }
    (q, tip, with, p.yaw + (n.yaw - p.yaw) * ease(x), STILL)
}

/// How much of its height a step has by how fast it goes.
fn pace(s: &Steps, p: &Print, much: f64) -> f32 { (much * (0.6 + 0.4 * (p.push / s.push.max(1e-6)).min(1.))) as f32 }

/// A foot in the air: how much of its way it has gone, how it is tipped, its toes with that, and how high over what its sole needs.
fn flown(s: &Steps, l: &Leg, p: &Print, n: &Print, much: f64, x: f64) -> (f32, f64, f64, f32) {
    let (tip, with) = s.swung(x, n.strike * much, p.push * much);
    let part = pace(s, p, much);
    let Some(air) = &l.air else { return (ease(x) as f32, tip, with, s.lift as f32 * part * 4.55 * (x as f32).powf(1.2) * (1. - x as f32)) };
    // As thigh and knee take it, by as much as it is a whole step: one that only closes up is not thrown up behind.
    // A first step is slower, and no lower for that: its toes would scrape along.
    let part = part * much as f32;
    let [_, z, t, w] = air.on_the_spot(x);
    let plain = ease(x) as f32;
    (plain + (air.gone(x) - plain) * part, tip + (f64::from(t) - s.swung(x, s.strike, s.push).0) * f64::from(part), f64::from(w), (z - l.sole.clear(t.into(), w.into())) * part.max(0.9 * (much * much) as f32))
}

/// How a foot in the air gets over what lies on its way.
#[derive(Clone, Copy, Default)]
struct Over {
    /// How long it goes up before it goes ahead, and is ahead before it comes down, of its time in the air.
    first: f64,
    last: f64,
    /// How much higher than over a floor it goes, and in how much of its time it is up there and down again.
    high: f32,
    up: f64,
    down: f64,
    /// How much higher it stands after.
    rise: f32,
}

impl Over {
    /// With a finger's breadth to spare over all there is, seen from as high as a foot is ever put. By what stands close before it
    /// or behind it a foot goes straight up or comes straight down; of all the ways that will do, the one that is least hurried.
    fn what(s: &Steps, l: &Leg, p: &Print, n: &Print, ground: &Ground) -> Over {
        let own = Over { rise: n.at[2] - p.at[2], up: 0.5, down: 0.5, ..Over::default() };
        if lifted(p, n, s.long) == 0. { return own }
        let long = s.long as f32;
        let rim: Vec<(V3, bool)> = l.sole.rim().into_iter().map(|(v, toe)| { let by = 1. + 0.012 * long / v[0].hypot(v[1]).max(1e-6); ([v[0] * by, v[1] * by, v[2]], toe) }).collect();
        let top = p.at[2].max(n.at[2]) + 0.75 * long;
        let far = (n.at[0] - p.at[0]).hypot(n.at[1] - p.at[1]) / long;
        let mut best = (f32::MAX, own);
        for all in 0..=8 {
            // The least it can be: gone so far in what time is left.
            let ahead = (far / (1. - 0.05 * all as f32)).powi(2);
            if ahead >= best.0 { break }
            for i in 0..=all {
                let way = Over { first: 0.05 * f64::from(i), last: 0.05 * f64::from(all - i), ..own };
                // How much too low it is, a finger's breadth and all.
                let short: Vec<(f64, f32)> = (1..40).filter_map(|i| {
                    let x = f64::from(i) / 40.;
                    let (q, tip, with, a, tilt) = way.at(s, l, p, n, x);
                    let turned = qmul(tilt, yaw(a));
                    let most = l.sole.tipped(&rim, tip, with).into_iter().filter_map(|v| { let w = add(q, turn(turned, v)); Some(ground.high(w[0], w[1], top)? - w[2]) }).fold(f32::MIN, f32::max);
                    let most = most + 0.015 * long * (4. * x * (1. - x)) as f32;
                    (most > 0.).then_some((x, most))
                }).collect();
                for up in [0.25, 0.35, 0.45, 0.6] { for down in [0.25, 0.35, 0.45, 0.6] {
                    let way = Over { up, down, ..way };
                    let high = short.iter().map(|(x, z)| z / way.much(*x)).fold(0f32, f32::max);
                    let h = high / long;
                    let cost = ahead + (h / up as f32).powi(2) + (h / down as f32).powi(2) + 3. * h * h;
                    if cost < best.0 - 1e-5 { best = (cost, Over { high: high.min(0.6 * long), ..way }) }
                } }
            }
        }
        best.1
    }

    /// How much of that height it has at a moment.
    fn much(&self, x: f64) -> f32 { (ease((x / self.up).clamp(0., 1.)) * ease(((1. - x) / self.down).clamp(0., 1.))) as f32 }

    /// As high over the line between its two places as over a floor, and so much more; up a step it rises first, down one it drops last.
    fn at(&self, s: &Steps, l: &Leg, p: &Print, n: &Print, x: f64) -> Put {
        let much = lifted(p, n, s.long);
        let (push, strike) = (p.push * much, n.strike * much);
        let (_, tip, with, high) = flown(s, l, p, n, much, x);
        let ahead = ease(((x - self.first) / (1. - self.first - self.last)).clamp(0., 1.));
        let y = ahead as f32;
        let tilt = slerp(p.tilt, n.tilt, y);
        let base = lerp(p.at, n.at, y);
        let own = turn(inv(tilt), sub(lerp(rolled(l, p, push, false), rolled(l, n, strike, false), y), base));
        let mut q = add(base, turn(tilt, [own[0], own[1], l.sole.clear(tip, with) + high]));
        let early = if self.rise > 0. { 1. - (1. - x as f32).powi(3) } else { (x as f32).powi(3) };
        q[2] += self.rise * (early - y);
        if self.high > 0. { q[2] += self.high * self.much(x) }
        (q, tip, with, p.yaw + (n.yaw - p.yaw) * ahead, tilt)
    }
}

/// The way the trunk faces given to the root, smoothed, what hangs on the root staying where it
/// is; or, with `take_out`, taken out of the clip: the body faces ahead and the game turns it.
pub fn heading_to_root(f: &Figure, c: &mut Clip, take_out: bool) -> Result<(), String> {
    let pelvis = f.joints.iter().position(|j| plain(&j.name) == "pelvis").filter(|j| f.joints[*j].parent.is_some()).ok_or("turn=True needs a pelvis under a root")?;
    let rest = globals(&f.joints, &f.rest());
    let g: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let n = g.len();
    // Which way the trunk faces: hips and chest together, so that a twist of either is not a turn.
    let chest = (0..f.joints.len()).rfind(|&j| plain(&f.joints[j].name).starts_with("spine_")).unwrap_or(pelvis);
    let face = |g: &[Trs]| { let q = |j: usize| yaw_of(qmul(g[j].r, inv(rest[j].r))); let m = slerp(q(pelvis), q(chest), 0.5); 2. * f64::from(m[2]).atan2(f64::from(m[3])) };
    let mut way: Vec<f64> = Vec::with_capacity(n);
    for g in &g {
        let a = face(g);
        let last = way.last().copied().unwrap_or(a);
        way.push(last + (a - last + std::f64::consts::PI).rem_euclid(std::f64::consts::TAU) - std::f64::consts::PI);
    }
    let from = way[0];
    let way: Vec<f64> = way.iter().map(|a| a - from).collect();
    let way: Vec<f64> = if c.looped {
        (0..n).map(|i| way[n - 1] * i as f64 / (n - 1).max(1) as f64).collect()
    } else {
        super::feet::eased(&way.iter().map(|a| [*a as f32, 0., 0.]).collect::<Vec<V3>>(), (c.fps * 0.2).round() as usize).iter().map(|v| f64::from(v[0])).collect()
    };
    for ((p, g), a) in c.frames.iter_mut().zip(&g).zip(&way) {
        let mut g = g.clone();
        let q = yaw(*a);
        if take_out {
            // The whole body turned back about its root.
            let about = g[0].t;
            for x in g.iter_mut().skip(1) {
                (x.t, x.r) = (add(about, turn(inv(q), sub(x.t, about))), norm(qmul(inv(q), x.r)));
            }
        } else {
            g[0].r = norm(qmul(q, g[0].r));
        }
        for (j, x) in super::locals(&f.joints, &g).iter().enumerate() {
            if j == 0 || f.joints[j].parent == Some(0) {
                p[j] = *x;
            }
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_line_goes_where_it_is_led() {
        let (l, long) = Line::through(&[[0., -2.], [2., -4.]]).unwrap();
        let (p, h) = l.get(long);
        assert!((p[0] - 2.).abs() < 0.05 && (p[1] + 4.).abs() < 0.05 && h > 0.5, "{p:?} {h}");
        // A quarter round to the left ends a radius to the left and ahead, and goes on round.
        let l = Line::bent(1.571, 1., |s| s);
        let (p, _) = l.get(std::f64::consts::FRAC_PI_2);
        assert!((p[0] - 1.).abs() < 0.01 && (p[1] + 1.).abs() < 0.01, "{p:?}");
        let (p, h) = l.get(std::f64::consts::PI);
        assert!((p[0] - 2.).abs() < 0.01 && p[1].abs() < 0.01 && (h - std::f64::consts::PI).abs() < 0.01, "{p:?}");
        assert!((bend_in(1.) - 1.).abs() < 1e-9 && (bend_in(0.5) - 0.5).abs() < 1e-9 && (bend_in(0.25) - bend_in(0.2500001)).abs() < 1e-5);
    }
}

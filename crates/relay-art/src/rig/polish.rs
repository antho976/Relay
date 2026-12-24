//! What makes a clip that is right look alive: parts that arrive one after another, hands on arcs, a
//! blow that stops for a moment, poses pushed further, a hold that breathes; and two clips made one
//! with their feet in step, or led one into the next with no foot sliding.

use super::acting::doll::SIGN;
use super::acting::{Dice, Event, Waves};
use super::act::{bend, limb, turned_to};
use super::math::{axis, degrees, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::{feet, globals, motion, moved, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;
use serde_json::json;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum How { Overlap, Arcs, Exaggerate, Alive, Beat, Ease, Copy, Blend, Then, Cue }

/// One thing done to a clip as it is so far.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Polish {
    pub how: How,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub bones: Vec<String>,
    pub much: f64,
    pub start: f64,
    pub end: Option<f64>,
    pub fade: f64,
    /// A moment of it, or of the clip it takes from.
    pub at: Option<f64>,
    pub seconds: f64,
    pub seed: u64,
    /// Clips it is made from, or a cue's name.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub names: Vec<String>,
}

impl Default for Polish {
    fn default() -> Polish { Polish { how: How::Alive, bones: Vec::new(), much: 1., start: 0., end: None, fade: 0.15, at: None, seconds: 0., seed: 1, names: Vec::new() } }
}

impl Polish {
    /// The clips of the same figure it is made from.
    pub fn needs(&self) -> Vec<&str> { if self.how == How::Cue { Vec::new() } else { self.names.iter().map(String::as_str).collect() } }
}

/// A turn as an arrow along its axis, as long as it turns.
fn log(q: Q) -> V3 {
    let q = if q[3] < 0. { q.map(|x| -x) } else { q };
    let v = [q[0], q[1], q[2]];
    let l = len(v);
    if l < 1e-7 { return mul(v, 2.) }
    mul(v, 2. * l.atan2(q[3]) / l)
}

/// From 0 to 1, slow at both ends, and no further.
fn ease(x: f64) -> f64 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

fn exp(v: V3) -> Q { let l = len(v); if l < 1e-8 { STILL } else { axis(v, l) } }

/// How much of an op there is at a frame: whole between its ends and faded in inside them; whole at either end of the clip.
fn window(p: &Polish, c: &Clip, i: usize) -> f32 {
    let (t, whole) = (i as f64 / c.fps as f64, c.length() as f64);
    let z = p.end.unwrap_or(whole);
    if t < p.start - 1e-6 || t > z + 1e-6 { return 0. }
    let a = if p.start <= 1e-6 { 1. } else { ease((t - p.start) / p.fade.max(1e-3)) };
    let b = if z >= whole - 1e-6 { 1. } else { ease((z - t) / p.fade.max(1e-3)) };
    a.min(b).clamp(0., 1.) as f32
}

/// How far into a clip that is played once a frame is from either end: nothing there, so it still joins its neighbours.
fn calm(c: &Clip, i: usize, seconds: f32) -> f32 {
    if c.looped { return 1. }
    let t = i as f32 / c.fps;
    ease((t.min(c.length() - t) / seconds.max(1e-3)) as f64) as f32
}

/// Frames round one, by how near they are, over a loop's end or held at a clip's.
fn near(c: &Clip, i: usize, sigma: f32) -> impl Iterator<Item = (usize, f32)> + '_ {
    let n = c.frames.len() as i64;
    let r = ((3. * sigma).ceil() as i64).clamp(1, 240);
    let looped = c.looped && n > 2;
    (-r..=r).map(move |k| {
        let j = i as i64 + k;
        (if looped { j.rem_euclid(n - 1) as usize } else { j.clamp(0, n - 1) as usize }, (-0.5 * (k as f32 / sigma).powi(2)).exp())
    })
}

/// A joint's turn and place averaged over the time round a frame.
fn smooth(c: &Clip, j: usize, i: usize, sigma: f32) -> Trs {
    let at = c.frames[i][j];
    let (mut r, mut t, mut all) = ([0f32; 4], [0f32; 3], 0f32);
    for (k, w) in near(c, i, sigma) {
        let p = c.frames[k][j];
        let same = if p.r.iter().zip(at.r).map(|(a, b)| a * b).sum::<f32>() < 0. { -w } else { w };
        for (a, b) in r.iter_mut().zip(p.r) { *a += b * same }
        t = add(t, mul(p.t, w));
        all += w;
    }
    Trs { t: mul(t, 1. / all), r: norm(r), s: at.s }
}

fn is(f: &Figure, j: usize, all: &[&str]) -> bool {
    let n = moved::plain(&f.joints[j].name);
    all.iter().any(|a| n.starts_with(a)) && !n.contains("ik")
}

fn named(f: &Figure, name: &str) -> Result<usize, String> {
    f.joint(name).ok_or_else(|| {
        let names: Vec<&str> = f.joints.iter().map(|j| j.name.as_str()).collect();
        format!("no bone named {name}{}", crate::nearest(name, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default())
    })
}

/// Legs of two joints and the foot.
fn legs(f: &Figure) -> Vec<[usize; 3]> { motion::feet(f).into_iter().filter_map(|j| limb(f, j).map(|(a, b)| [a, b, j])).collect() }

/// The legs brought back to feet as they were in the world.
fn footed(f: &Figure, pose: &mut [Trs], legs: &[[usize; 3]], was: &[Trs]) {
    for l in legs {
        bend(f, pose, *l, was[l[2]].t, None, 1., 0.);
        turned_to(f, pose, l[2], was[l[2]].r, 1.);
    }
}

pub fn apply(f: &Figure, c: &mut Clip, p: &Polish, earlier: &dyn Fn(&str) -> Result<Clip, String>) -> Result<(), String> {
    let whole = c.length() as f64;
    if p.start > whole + 1e-3 || p.end.is_some_and(|z| z <= p.start) { return Err(format!("it is from {} to {} s, the clip {whole:.2} s long", p.start, p.end.unwrap_or(whole))) }
    if c.frames.len() < 3 && !matches!(p.how, How::Cue | How::Then) { return Ok(()) }
    match p.how {
        How::Overlap => overlap(f, c, p)?,
        How::Arcs => arcs(f, c, p)?,
        How::Exaggerate => exaggerate(f, c, p)?,
        How::Alive => alive(f, c, p),
        How::Beat => beat(c, p)?,
        How::Ease => slowed(c, p)?,
        How::Copy => copy(f, c, p, earlier)?,
        How::Then => then(f, c, p, earlier(&p.names[0])?)?,
        How::Cue => c.events.push(Event { name: p.names[0].clone(), t: p.start as f32, long: p.end.map(|z| (z - p.start) as f32), bone: p.bones.first().map(|b| named(f, b).map(|j| f.joints[j].name.clone())).transpose()? }),
        How::Blend => return Err("blend() makes a clip: let it be the first thing of its own".into()),
    }
    if !matches!(p.how, How::Cue | How::Beat | How::Ease) { feet::helpers(f, c) }
    Ok(())
}

// ------------------------------------------------------------------ how it moves

/// Every joint down an arm, the neck and a tail a little later than the one before it, and a little past its mark.
fn overlap(f: &Figure, c: &mut Clip, p: &Polish) -> Result<(), String> {
    let tops: Vec<usize> = if p.bones.is_empty() {
        (0..f.joints.len()).filter(|&j| is(f, j, &["upperarm", "neck_01", "ear", "tail_01"]) || f.joints[j].name.to_lowercase().contains("tail") && f.joints[j].parent.is_none_or(|u| !f.joints[u].name.to_lowercase().contains("tail"))).collect()
    } else { p.bones.iter().map(|b| named(f, b)).collect::<Result<_, _>>()? };
    if tops.is_empty() { return Err("overlap() finds no arms, neck or tail: name the bones its chains begin at".into()) }
    let size = motion::scale_of(&globals(&f.joints, &f.rest())).max(0.05).sqrt();
    // How far down its chain each joint is.
    let mut deep = vec![0u32; f.joints.len()];
    for j in 0..f.joints.len() {
        deep[j] = if tops.contains(&j) { 1 } else { f.joints[j].parent.map_or(0, |u| if deep[u] > 0 { deep[u] + 1 } else { 0 }) };
        if is(f, j, &["ik_", "eye", "jaw"]) { deep[j] = 0 }
    }
    let given = c.frames.clone();
    let n = given.len();
    let steps = 8;
    let dt = 1. / c.fps / steps as f32;
    // As a joint is moved by the one above, what trails is its own turn: each a weight on a spring to where the clip has it.
    let trails: Vec<(usize, Vec<Q>)> = (0..f.joints.len()).into_par_iter().filter(|j| deep[*j] > 0).map(|j| {
        let late = (0.028 * deep[j].min(5) as f32 * p.much as f32 * size).max(1e-3);
        const LOOSE: f32 = 0.55;
        let w = (2. * LOOSE / late).min(0.7 / dt);
        let (mut x, mut v) = (given[0][j].r, [0f32; 3]);
        let mut out = vec![x; n];
        for round in 0..if c.looped { 3 } else { 1 } {
            for i in 1..n {
                for s in 0..steps {
                    let to = slerp(given[i - 1][j].r, given[i][j].r, (s + 1) as f32 / steps as f32);
                    let off = log(qmul(to, inv(x)));
                    v = add(v, mul(sub(mul(off, w * w), mul(v, 2. * LOOSE * w)), dt));
                    x = norm(qmul(exp(mul(v, dt)), x));
                }
                out[i] = x;
            }
            if c.looped && round > 0 { out[0] = x }
        }
        (j, out)
    }).collect();
    for i in 0..n {
        // It is where it was told to be at the end: the last of it is caught up.
        let left = (n - 1 - i) as f32 / c.fps;
        let by = window(p, c, i) * if c.looped { 1. } else { ease((left / (0.10 * size)) as f64) as f32 };
        for (j, r) in &trails { c.frames[i][*j].r = slerp(given[i][*j].r, r[i], by) }
    }
    Ok(())
}

/// A hand's way through the air without its kinks: short turns back are rounded, a blow's end is not.
fn arcs(f: &Figure, c: &mut Clip, p: &Polish) -> Result<(), String> {
    let ends: Vec<usize> = if p.bones.is_empty() { (0..f.joints.len()).filter(|&j| is(f, j, &["hand_l", "hand_r"])).collect() } else { p.bones.iter().map(|b| named(f, b)).collect::<Result<_, _>>()? };
    let n = c.frames.len();
    let g: Vec<Vec<Trs>> = c.frames.par_iter().map(|p| globals(&f.joints, p)).collect();
    let sigma = (0.045 * p.much as f32 * c.fps).max(0.3);
    let hits: Vec<f32> = c.events.iter().filter(|e| matches!(e.name.as_str(), "hit" | "release" | "grab" | "clap")).map(|e| e.t).collect();
    for j in ends {
        let Some((up, mid)) = limb(f, j) else { return Err(format!("{} needs two bones above it for arcs()", f.joints[j].name)) };
        // Seen from the trunk that carries it, or a walk's own way would be smoothed too.
        let from = (0..f.joints.len()).find(|&k| is(f, k, &["spine_03", "spine_02", "spine"])).unwrap_or(0);
        let own: Vec<V3> = g.iter().map(|g| g[j].from(&g[from]).t).collect();
        let to: Vec<V3> = (0..n).map(|i| {
            let (mut s, mut all) = ([0f32; 3], 0.);
            for (k, w) in near(c, i, sigma) { s = add(s, mul(own[k], w)); all += w }
            mul(s, 1. / all)
        }).collect();
        for i in 0..n {
            let t = i as f32 / c.fps;
            let hit = hits.iter().map(|h| ease(((t - h).abs() / 0.12) as f64) as f32).fold(1f32, f32::min);
            let by = window(p, c, i) * calm(c, i, 0.15) * hit;
            if by <= 0. { continue }
            let at = g[i][from].point(lerp(own[i], to[i], by));
            bend(f, &mut c.frames[i], [up, mid, j], at, None, 1., 0.);
            turned_to(f, &mut c.frames[i], j, g[i][j].r, 1.);
        }
    }
    Ok(())
}

/// Each pose further from what is round it in time: further back before, further past after, bigger where it is big. Feet stay.
fn exaggerate(f: &Figure, c: &mut Clip, p: &Polish) -> Result<(), String> {
    let on: Vec<bool> = if p.bones.is_empty() { (0..f.joints.len()).map(|j| f.joints[j].parent.is_some() && !is(f, j, &["ik_", "root"])).collect() } else {
        let tops = p.bones.iter().map(|b| named(f, b)).collect::<Result<Vec<_>, _>>()?;
        (0..f.joints.len()).map(|j| tops.iter().any(|t| motion::under(f, j, *t))).collect()
    };
    let legs = legs(f);
    let leg: Vec<bool> = (0..f.joints.len()).map(|j| legs.iter().any(|l| motion::under(f, j, l[0]))).collect();
    let rest = globals(&f.joints, &f.rest());
    let scale = motion::scale_of(&rest);
    let sigma = 0.24 * scale.max(0.05).sqrt() * c.fps;
    let more = p.much as f32 - 1.;
    let given = c.clone();
    c.frames.par_iter_mut().enumerate().for_each(|(i, pose)| {
        let by = more * window(p, &given, i) * calm(&given, i, 0.12);
        if by == 0. { return }
        let was = globals(&f.joints, pose);
        for j in (0..pose.len()).filter(|&j| on[j] && !leg[j]) {
            let s = smooth(&given, j, i, sigma);
            let d = log(qmul(pose[j].r, inv(s.r)));
            // No joint goes more than so much further, and one that carries others less.
            let most = if is(f, j, &["pelvis", "hips", "spine"]) { 0.10 } else if is(f, j, &["neck", "head", "clavicle"]) { 0.14 } else { 0.38 };
            // An arm that is straight goes no straighter: past that its elbow would turn over.
            let hinge = if is(f, j, &["lowerarm", "forearm"]) {
                let up = f.joints[j].parent.map_or(was[j].t, |p| was[p].t);
                let hand = (0..pose.len()).find(|&k| f.joints[k].parent == Some(j) && is(f, k, &["hand", "forefoot"])).map_or(was[j].t, |k| was[k].t);
                (dot(unit(sub(was[j].t, up)), unit(sub(hand, was[j].t))).clamp(-1., 1.).acos().to_degrees() / 30.).min(1.)
            } else { 1. };
            let by = by * hinge;
            let l = len(d) * by.abs();
            let d = mul(d, by * if l > most { most / l } else { 1. });
            pose[j].r = norm(qmul(exp(d), pose[j].r));
            let t = sub(pose[j].t, s.t);
            if len(t) > 1e-5 { pose[j].t = add(pose[j].t, mul(t, by)) }
        }
        footed(f, pose, &legs, &was);
    });
    // What goes further does not go through itself.
    let busy = [f.holds.iter().any(|h| h.on.as_ref().is_some_and(|o| o.follows)); 2];
    super::acting::clear::hands(f, &mut c.frames, c.fps, c.looped, busy, |_, _| 1.);
    Ok(())
}

/// Breath and small drift where a body holds still, and none where it moves. From the hips up: its feet stand as they stood.
fn alive(f: &Figure, c: &mut Clip, p: &Polish) {
    let n = c.frames.len();
    let long = c.length() as f64;
    let rest = globals(&f.joints, &f.rest());
    let slow = motion::scale_of(&rest).max(0.05).sqrt() as f64;
    let of = |all: &[&str]| -> Vec<usize> { (0..f.joints.len()).filter(|&j| is(f, j, all)).collect() };
    let (spine, neck, clav, arms) = (of(&["spine"]), of(&["neck", "head"]), of(&["clavicle", "scapula"]), of(&["upperarm", "lowerarm"]));
    let body: Vec<usize> = spine.iter().chain(&neck).chain(&clav).chain(&arms).copied().collect();
    let pace: Vec<f32> = (0..n).map(|i| {
        let (a, b) = if i + 1 < n { (i, i + 1) } else { (i.saturating_sub(1), i) };
        body.iter().map(|&j| degrees(qmul(inv(c.frames[a][j].r), c.frames[b][j].r))).fold(0f32, f32::max) * c.fps
    }).collect();
    let still: Vec<f32> = (0..n).map(|i| { let (mut s, mut all) = (0., 0.); for (k, w) in near(c, i, 0.12 * c.fps) { s += w * (1. - (pace[k] - 6.) / 40.).clamp(0., 1.); all += w } s / all }).collect();
    let mut dice = Dice::new(p.seed);
    let w: Vec<Waves> = (0..body.len() * 3).map(|_| Waves::new(&mut dice, long, 5.5 * slow, 1.4 * slow)).collect();
    let beats = (long * 0.24 / slow).round().max(1.);
    let breath = |i: usize| -> f32 { let u = (i as f64 / (n - 1) as f64 * if c.looped { beats } else { long * 0.24 / slow }).fract(); (if u < 0.4 { ease(u / 0.4) } else { 1. - ease((u - 0.4) / 0.6) }) as f32 };
    let small = |j: usize| -> f32 { if spine.contains(&j) { 0.45 } else if neck.contains(&j) { 0.8 } else if arms.contains(&j) { 0.9 } else { 0.3 } };
    let given = c.clone();
    c.frames.par_iter_mut().enumerate().for_each(|(i, pose)| {
        let by = p.much as f32 * still[i] * window(p, &given, i) * calm(&given, i, 0.25);
        if by <= 0. { return }
        let u = i as f32 / (n - 1) as f32;
        let b = breath(i) * by;
        for (m, &j) in body.iter().enumerate() {
            let v: V3 = std::array::from_fn(|k| (w[m * 3 + k].at(u) * small(j) * by).to_radians());
            super::act::give(&rest, pose, j, exp(v));
        }
        let up = spine.len().max(1) as f32;
        for &j in &spine { super::act::give(&rest, pose, j, axis([1., 0., 0.], (-1.3 * b / up).to_radians())) }
        for &j in &clav { let k = usize::from(f.joints[j].name.ends_with("_r")); super::act::give(&rest, pose, j, axis([0., 1., 0.], (-1.1 * b * SIGN[k]).to_radians())) }
    });
}

// ------------------------------------------------------------------ when it moves

/// The clip played again at other times: `at` of a time of the new gives one of the old, never back. Its events go with it.
pub fn again(c: &mut Clip, seconds: f64, at: impl Fn(f64) -> f64) {
    let n = ((seconds * c.fps as f64).round() as usize).max(1) + 1;
    let step = seconds / (n - 1) as f64;
    let old = std::mem::take(c);
    let whole = old.length() as f64;
    let old_frame = |i: usize| ((at(i as f64 * step) * old.fps as f64).round().max(0.) as usize).min(old.frames.len() - 1);
    *c = Clip { frames: (0..n).map(|i| old.at(at(i as f64 * step) as f32)).collect(), ..Clip::default() };
    if !old.morphs.is_empty() {
        c.morphs = (0..n).map(|i| old.morphs[old_frame(i).min(old.morphs.len() - 1)].clone()).collect();
    }
    c.free = old.free.iter().map(|(k, v)| (*k, (0..n).map(|i| v.get(old_frame(i)).copied().unwrap_or(0.)).collect())).collect();
    c.props = old.props.iter().map(|p| super::grab::Prop { at: (0..n).filter_map(|i| p.at.get(old_frame(i)).copied()).collect(), ..p.clone() }).collect();
    // When of the new an old time is.
    let (from, to) = (at(0.), at(seconds));
    let when = |t: f64| -> f64 { let (mut a, mut b) = (0f64, seconds); for _ in 0..40 { let m = (a + b) / 2.; if at(m) < t { a = m } else { b = m } } (a + b) / 2. };
    c.events = old.events.iter().filter(|e| (e.t as f64) >= from - 1e-3 && (e.t as f64) <= to + 1e-3).map(|e| { let t = when(e.t as f64); Event { t: t as f32, long: e.long.map(|l| (when(((e.t + l) as f64).min(whole)) - t) as f32), ..e.clone() } }).collect();
    c.tossed = old.tossed.iter().filter(|w| (w[1] as f64) > from && (w[0] as f64) < to).map(|w| [when(w[0] as f64) as f32, if w[1] as f64 >= whole { w[1] } else { when(w[1] as f64) as f32 }]).collect();
    // How far it goes in all is so much of what it was as there is of it left.
    let part = if whole > 0. { ((to.min(whole) - from.max(0.)) / whole) as f32 } else { 1. };
    c.roam = old.roam.clone().timed(|w| ((w[1] as f64) > from && (w[0] as f64) < to).then(|| [when(w[0] as f64) as f32, if w[1] as f64 >= whole { seconds as f32 } else { when(w[1] as f64) as f32 }]));
    c.roam.goes = old.roam.goes.map(|x| x * part);
    // Cut off before its end it is not where that is.
    if to < whole - 0.5 / old.fps as f64 { c.roam.edge = None; if let Some(p) = c.frames.last().filter(|_| c.roam.stands.is_some()) { c.roam.stands = Some(p[0].t[2]) } }
    (c.name, c.fps, c.looped, c.notes, c.did, c.thin, c.expects, c.stage) = (old.name, old.fps, old.looped, old.notes, old.did, old.thin, old.expects, old.stage);
}

/// All of it nearly stops for a moment as a blow lands, and what comes before is held a little longer.
fn beat(c: &mut Clip, p: &Polish) -> Result<(), String> {
    let hit = p.at.or_else(|| c.events.iter().find(|e| e.name == "hit").map(|e| (e.t + 0.03) as f64)).ok_or("beat() needs `at`, the time it lands: this clip has no hit of its own")?;
    let whole = c.length() as f64;
    if !(0. ..=whole).contains(&hit) { return Err(format!("beat() `at` is {hit} s and the clip {whole:.2} s long")) }
    let stop = p.seconds;
    // Never quite still.
    const CREEP: f64 = 0.08;
    let lost = stop * (1. - CREEP);
    again(c, whole + lost, |u| if u <= hit { u } else if u <= hit + stop { hit + (u - hit) * CREEP } else { u - lost });
    c.did.push(json!({"beat": {"at": (hit * 100.).round() / 100., "stop": stop}}));
    Ok(())
}

/// A stretch of it slow at its start (in), at its end (out) or at both, in the same time.
fn slowed(c: &mut Clip, p: &Polish) -> Result<(), String> {
    let whole = c.length() as f64;
    let (a, z) = (p.start, p.end.unwrap_or(whole));
    let k = p.much.clamp(0., 1.);
    let how = p.names.first().map_or("both", String::as_str).to_string();
    let long = z - a;
    again(c, whole, |u| {
        if u <= a || u >= z { return u }
        let x = (u - a) / long;
        let y = match how.as_str() { "in" => x * x, "out" => 1. - (1. - x) * (1. - x), _ => ease(x) };
        a + long * (x + (y - x) * if how == "both" { k } else { 0.65 * k })
    });
    Ok(())
}

// ------------------------------------------------------------------ of other clips

/// A pose of another clip, held over this one.
fn copy(f: &Figure, c: &mut Clip, p: &Polish, earlier: &dyn Fn(&str) -> Result<Clip, String>) -> Result<(), String> {
    let from = earlier(&p.names[0])?;
    let at = p.at.unwrap_or(0.);
    if !(-1e-6..=from.length() as f64 + 1e-3).contains(&at) { return Err(format!("copy() `at` is {at} s and {} {:.2} s long", p.names[0], from.length())) }
    let q = from.at(at as f32);
    let tops = p.bones.iter().map(|b| named(f, b)).collect::<Result<Vec<_>, _>>()?;
    let on: Vec<bool> = (0..f.joints.len()).map(|j| tops.is_empty() || tops.iter().any(|t| motion::under(f, j, *t))).collect();
    for i in 0..c.frames.len() {
        let by = window(p, c, i) * p.much as f32;
        if by > 0. { for j in (0..q.len()).filter(|j| on[*j]) { c.frames[i][j] = c.frames[i][j].mix(&q[j], by) } }
    }
    Ok(())
}

/// When in a loop each of two feet lands and leaves, as shares of it, in order from the first landing; none unless each does so once.
fn beats(f: &Figure, c: &Clip) -> Option<Vec<f64>> {
    let (stands, _) = motion::stands(f, c, false);
    let n = c.frames.len() - 1;
    if stands.len() != 2 || n < 4 { return None }
    let mut out = Vec::new();
    for s in &stands {
        // One stand may go over the loop's end.
        let mut runs = s.runs.clone();
        if runs.len() == 2 && runs[0].0 == 0 && runs[1].1 >= n { runs = vec![(runs[1].0, runs[0].1 + n)] }
        let [(a, z)] = runs[..] else { return None };
        out.push((a as f64 / n as f64, z as f64 / n as f64));
    }
    let first = out[0].0;
    let round = |x: f64| (x - first).rem_euclid(1.);
    let v = vec![first, round(out[0].1), round(out[1].0), round(out[1].1)];
    // Left leaves, right lands, right leaves: the same order in both, or they are not to be laid on each other so.
    Some(v)
}

/// A clip between two of the same figure: their feet brought in step first, then so much of the second.
pub const OUT_OF_STEP: &str = "feet out of step";

pub fn blend(f: &Figure, a: &Clip, b: &Clip, much: f32, fps: f32, looped: bool) -> Result<Clip, String> {
    if a.frames.len() < 2 || b.frames.len() < 2 { return Err("blend() needs two clips that move".into()) }
    let x = much as f64;
    let marks = (a.looped && b.looped).then(|| Some((beats(f, a)?, beats(f, b)?))).flatten();
    let (la, lb) = (a.length() as f64, b.length() as f64);
    let long = la.powf(1. - x) * lb.powf(x);
    let n = ((long * fps as f64).round() as usize).max(2) + 1;
    // A share of the new, as one of each: the first landing at 0, the others in between.
    let at = |m: &[f64], mean: &[f64], u: f64| -> f64 {
        let own: Vec<(f64, f64)> = { let mut v: Vec<(f64, f64)> = std::iter::once((0., 0.)).chain((1..4).map(|i| (mean[i], m[i]))).chain([(1., 1.)]).collect(); v.sort_by(|a, b| a.0.total_cmp(&b.0)); v };
        let k = own.windows(2).position(|w| u <= w[1].0).unwrap_or(3);
        let (p, q) = (own[k], own[k + 1]);
        p.1 + (q.1 - p.1) * ((u - p.0) / (q.0 - p.0).max(1e-9)).clamp(0., 1.)
    };
    let in_order = |m: &[f64]| { let mut o = [1, 2, 3]; o.sort_by(|a, b| m[*a].total_cmp(&m[*b])); o };
    let marks = marks.filter(|(p, q)| in_order(p) == in_order(q));
    let synced = marks.is_some();
    let mean: Vec<f64> = marks.as_ref().map(|(p, q)| p.iter().zip(q).map(|(p, q)| p + (q - p) * x).collect()).unwrap_or_default();
    let frames: Vec<Vec<Trs>> = (0..n).into_par_iter().map(|i| {
        let u = i as f64 / (n - 1) as f64;
        let (ta, tb) = match &marks {
            // It begins where the first begins.
            Some((p, q)) => {
                let s = (u - mean[0]).rem_euclid(1.);
                ((p[0] + at(p, &mean, s)).rem_euclid(1.) * la, (q[0] + at(q, &mean, s)).rem_euclid(1.) * lb)
            }
            None => (u * la, u * lb),
        };
        a.at(ta as f32).iter().zip(&b.at(tb as f32)).map(|(p, q)| p.mix(q, much)).collect()
    }).collect();
    let mut c = Clip { fps, looped: looped && a.looped && b.looped, frames, ..Clip::default() };
    if c.looped { let first = c.frames[0].clone(); if let Some(l) = c.frames.last_mut() { *l = first } }
    if !f.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; n] }
    let (stands, way) = motion::stands(f, &c, false);
    if stands.iter().any(|s| !s.runs.is_empty()) { feet::hold(f, &mut c, &stands, way) }
    feet::helpers(f, &mut c);
    // Two walks that could not be brought in step: their feet are half of one and half of the other.
    let walks = |c: &Clip| motion::stands(f, c, false).0.iter().filter(|s| s.runs.iter().any(|r| r.0 > 0)).count() >= 2;
    if !synced && a.looped && b.looped && walks(a) && walks(b) { c.notes.push(format!("{OUT_OF_STEP}: they land in another order, or more than once, in the two clips blended")) }
    c.did.push(json!({"blend": {"much": much, "in_step": synced}}));
    Ok(c)
}

/// Another clip after this one: put down where this one ends and facing as it does, the body led over with
/// what way it still had, and a foot that must stand elsewhere stepped there.
fn then(f: &Figure, c: &mut Clip, p: &Polish, next: Clip) -> Result<(), String> {
    let next = if (next.fps - c.fps).abs() > 0.01 { let mut m = next; let l = m.length() as f64; m.fps = c.fps; let old = Clip { fps: c.fps, ..m.clone() }; let k = (old.frames.len() - 1) as f64 / l.max(1e-6) / c.fps as f64; let mut r = old; again(&mut r, l, |t| t * k); r } else { next };
    let rest = globals(&f.joints, &f.rest());
    let size = motion::scale_of(&rest).max(0.05);
    let last = c.frames.last().cloned().ok_or("then() follows a clip that has something in it")?;
    let before = c.frames.get(c.frames.len().wrapping_sub(2)).cloned().unwrap_or_else(|| last.clone());
    let hips = (0..f.joints.len()).find(|&j| is(f, j, &["pelvis", "hips"])).unwrap_or(0);
    let (g, h) = (globals(&f.joints, &last), globals(&f.joints, &next.frames[0]));
    let yaw = |g: &[Trs]| super::whole::yaw_of(qmul(g[hips].r, inv(rest[hips].r)));
    let round = norm(qmul(yaw(&g), inv(yaw(&h))));
    let legs = legs(f);
    let soles: Vec<Vec<(usize, V3)>> = legs.iter().map(|l| motion::soles(f, l[2], &rest, 0.012, 24)).collect();
    // Each on what is under it: one may end up on a ledge, and the other begins on the floor.
    let (floor, begins) = (super::roam::stands_at(c), next.stage.floor.unwrap_or(0.));
    let on = |g: &[Trs], k: usize, floor: f32| soles[k].iter().map(|(j, p)| g[*j].point(*p)[2]).fold(f32::MAX, f32::min) < floor + 0.025 * size;
    // By the feet that stand in both, or the hips.
    let both: Vec<usize> = (0..legs.len()).filter(|&k| on(&g, k, floor) && on(&h, k, begins)).collect();
    let spot = |g: &[Trs]| -> V3 { if both.is_empty() { g[hips].t } else { mul(both.iter().fold([0.; 3], |s, k| add(s, g[legs[*k][2]].t)), 1. / both.len() as f32) } };
    let at = sub(spot(&g), turn(round, spot(&h)));
    let air = both.is_empty() && (c.borne(c.frames.len() - 1).is_some() || next.borne(0).is_some());
    let put = Trs { t: [at[0], at[1], if air { at[2] } else { floor - begins }], r: round, s: [1.; 3] };
    let tops: Vec<usize> = (0..f.joints.len()).filter(|&j| f.joints[j].parent.is_none()).collect();
    let down = |g: &[Trs], k: usize| on(g, k, floor);
    let mut moves: Vec<Vec<Trs>> = next.frames.iter().map(|p| { let mut p = p.clone(); for &t in &tops { p[t] = put.then(&p[t]) } p }).collect();
    // Which feet have to step, and how long that wants.
    let there = globals(&f.joints, &moves[0]);
    let off: Vec<f32> = legs.iter().map(|l| { let d = sub(there[l[2]].t, g[l[2]].t); d[0].hypot(d[1]) / size + degrees(qmul(there[l[2]].r, inv(g[l[2]].r))) / 400. }).collect();
    let steps: Vec<usize> = { let mut v: Vec<usize> = (0..legs.len()).filter(|&k| off[k] > 0.022 && down(&g, k) && down(&there, k)).collect(); v.sort_by(|a, b| off[*b].total_cmp(&off[*a])); v };
    let fade = (p.fade as f32).max(if steps.is_empty() { 0.05 } else { 0.30 + 0.16 * steps.len() as f32 } * size.sqrt()).min(next.length().max(0.05));
    let k = ((fade * c.fps).round() as usize).clamp(1, moves.len() - 1);
    // A loop on its spot is the game's to go on with: only what leads up to its first moment, and that.
    let stays = { let (a, z) = (&next.frames[0], &next.frames[next.frames.len() - 1]); tops.iter().chain([&hips]).all(|&t| len(sub(a[t].t, z[t].t)) < 0.01 * size) };
    let mut next = next;
    let bound = !(next.roam.borne.is_empty() && next.roam.away.is_empty() && next.roam.grips.is_empty());
    if p.much <= 0. && next.looped && !c.looped && stays && !bound {
        let m = next.frames.len() - 1;
        let pick: Vec<usize> = (0..=k).map(|i| if i == k { 0 } else { (i + m - k % m) % m }).collect();
        moves = pick.iter().map(|i| moves[*i].clone()).collect();
        next.frames = pick.iter().map(|i| next.frames[*i].clone()).collect();
        for x in &mut next.free { x.1 = pick.iter().map(|i| x.1.get(*i).copied().unwrap_or(0.)).collect() }
        if !next.morphs.is_empty() { next.morphs = pick.iter().map(|i| next.morphs[*i].clone()).collect() }
        next.events.clear();
        next.tossed.clear();
    }
    let frames = &mut moves;
    for (i, pose) in frames.iter_mut().enumerate().take(k + 1) {
        let u = i as f32 / k as f32;
        let x = ease(u as f64) as f32;
        let to = globals(&f.joints, pose);
        // On the way it had for a moment, less and less.
        let far = 2.5 * (1. - (-(i as f32) / 2.5).exp());
        let old: Vec<Trs> = last.iter().zip(&before).map(|(l, b)| Trs { t: add(l.t, mul(sub(l.t, b.t), far)), r: norm(qmul(exp(mul(log(qmul(l.r, inv(b.r))), far)), l.r)), s: l.s }).collect();
        for (p, o) in pose.iter_mut().zip(&old) { *p = o.mix(p, x) }
        for (m, l) in legs.iter().enumerate() {
            let (a, z) = (g[l[2]], to[l[2]]);
            let (at, turned) = if let Some(nth) = steps.iter().position(|s| *s == m) {
                // One after the other, each in its own part of the time.
                let part = 1. / steps.len() as f32;
                let v = ((u - nth as f32 * part) / part).clamp(0., 1.);
                let e = ease(v as f64) as f32;
                let d = off[m].min(0.6);
                let high = (0.045 + 0.10 * d) * size * (std::f32::consts::PI * v.powf(0.85)).sin().max(0.);
                (add(lerp(a.t, z.t, e), [0., 0., high]), slerp(a.r, z.r, e))
            } else if down(&g, m) { (lerp(a.t, z.t, x), slerp(a.r, z.r, x)) } else { continue };
            bend(f, pose, *l, at, None, 1., 0.);
            turned_to(f, pose, l[2], turned, 1.);
        }
    }
    let begin = (c.frames.len() - 1) as f32 / c.fps;
    let base = c.frames.len() - 1;
    c.events.extend(next.events.iter().map(|e| Event { t: e.t + begin, ..e.clone() }));
    c.tossed.iter_mut().for_each(|w| w[1] = w[1].min(begin));
    c.tossed.extend(next.tossed.iter().map(|w| w.map(|t| t + begin)));
    for (m, s) in steps.iter().enumerate() { c.events.push(Event { name: "footstep".into(), t: begin + fade * (m + 1) as f32 / steps.len() as f32, long: None, bone: Some(f.joints[legs[*s][2]].name.clone()) }) }
    super::roam::on_with(f, c, &next, &put, begin);
    c.frames.truncate(base);
    c.frames.append(&mut moves);
    for side in 0..2 {
        let has = |c: &Clip| c.free.iter().find(|x| x.0 == side).map(|x| x.1.clone());
        let (a, b) = (has(c), has(&next));
        if a.is_none() && b.is_none() { continue }
        let mut v = a.unwrap_or_default();
        v.resize(base, 0.);
        v.extend(b.unwrap_or_else(|| vec![0.; next.frames.len()]));
        c.free.retain(|x| x.0 != side);
        c.free.push((side, v));
    }
    if !c.morphs.is_empty() || !next.morphs.is_empty() {
        let none = vec![0.; f.morphs.len()];
        c.morphs.resize(base + 1, none.clone());
        let was = c.morphs.pop().unwrap_or_else(|| none.clone());
        let m = if next.morphs.is_empty() { vec![none; next.frames.len()] } else { next.morphs.clone() };
        c.morphs.extend(m.into_iter().enumerate().map(|(i, m)| { let x = ease((i as f32 / k as f32) as f64) as f32; m.iter().zip(&was).map(|(m, w)| w + (m - w) * x).collect::<Vec<f32>>() }));
    }
    c.did.push(json!({"then": p.names[0], "from": (begin * 100.).round() / 100., "steps": steps.len()}));
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_turn_as_an_arrow_and_back() {
        for v in [[0.4, -0.2, 0.1], [0., 0., 3.0], [0., 0., 0.]] { let q = exp(v); assert!(len(sub(log(q), v)) < 1e-3, "{v:?} {:?}", log(q)) }
    }
}

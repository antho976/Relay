//! A clip judged as an animator's eye would, for one who cannot watch it: a blow out of nothing, all of
//! a body stopping on one frame, a hand that turns a corner, both arms doing one thing, a stand as
//! straight as a post. And its timing in a dozen lines of text, and what the game is told of it.

use super::acting::Event;
use super::sense::{Say, Seen};
use super::{globals, motion, moved, Clip, Figure};
use crate::check::Severity::Warning;
use rayon::prelude::*;
use relay_mesh::math::{cross, dot, len, sub, unit, V3};

/// Planned by an act of its own: it is meant to be as it is where a body does one thing with both arms or stands to attention.
fn acted(c: &Clip) -> bool { c.did.iter().any(|d| ["acts", "moves", "touch"].iter().any(|k| d.get(k).is_some())) }

fn part(f: &Figure, name: &str) -> Option<usize> { f.joints.iter().position(|j| moved::plain(&j.name) == name) }

fn first(f: &Figure, names: &[&str]) -> Option<usize> { names.iter().find_map(|n| part(f, n)) }

/// The farthest point of what a hand holds, from its joint; none when it holds nothing long.
pub fn tip(f: &Figure, j: usize) -> Option<(usize, V3)> {
    let rest = globals(&f.joints, &f.rest());
    let size = motion::scale_of(&rest);
    let holds = |k: usize| k != j && motion::under(f, k, j) && f.joints[k].parent.is_some() && !moved::plain(&f.joints[k].name).contains("_0");
    let at = rest[j].t;
    f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| holds(h[0].0 as usize) || h[0].0 as usize == j).map(|(h, p)| (h[0].0 as usize, *p)).max_by(|a, b| len(sub(a.1, at)).total_cmp(&len(sub(b.1, at)))).filter(|(_, p)| len(sub(*p, at)) > 0.16 * size).map(|(k, p)| (k, { let r = &rest[k]; super::math::turn(super::math::inv(r.r), sub(p, r.t)) }))
}

pub fn all(s: &Seen, say: &mut Say) {
    if s.frames.len() < 6 { return }
    from_nothing(s, say);
    at_once(s, say);
    corners(s, say);
    twins(s, say);
    post(s, say);
}

/// Whether what `held` says is of a finger that `grip()` closed on the thing itself.
pub fn gripped(s: &Seen, said: &str) -> bool {
    let of = |j: usize| s.f.holds.iter().any(|h| h.on.is_some() && h.hand.joint != j && motion::under(s.f, j, h.hand.joint));
    said.split("near ").nth(1).and_then(|x| x.split(' ').next()).and_then(|n| s.f.joints.iter().position(|j| j.name == n)).is_some_and(of)
}

/// What a hand holds, in the body but for its hands and that arm.
pub fn through(s: &Seen, say: &mut Say) {
    let hands: Vec<usize> = s.f.holds.iter().filter(|h| h.on.as_ref().is_some_and(|o| !o.follows)).map(|h| h.hand.joint).collect();
    let Some((h, (d, i, into))) = hands.into_iter().filter_map(|h| Some((h, super::acting::clear::sunk(s.f, &s.c.frames, h)?))).max_by(|a, b| a.1.0.total_cmp(&b.1.0)) else { return };
    let bad = if d > 0.03 * s.scale() { crate::check::Severity::Error } else { Warning };
    say("held", bad, format!("what {} holds goes {:.1} cm into the body near {} at {} s", s.name(h), d * 100., s.name(into), s.time(i)), "move the hand that holds it, or turn it away from the body at that time");
}

/// How often a foot lands in it: arms that swing with steps strike no one.
fn steps(s: &Seen) -> usize { events(s.f, s.c).iter().filter(|e| e.name == "footstep").count() }

/// A blow with nothing before it: no draw the other way, so no one sees it come.
fn from_nothing(s: &Seen, say: &mut Say) {
    if s.walks { return }
    let (fps, scale) = (s.c.fps, s.scale());
    let hits: Vec<&Event> = s.c.events.iter().filter(|e| e.name == "hit").collect();
    if hits.is_empty() && (acted(s.c) || !s.c.tossed.is_empty() || steps(s) > 1) { return }
    let hips = first(s.f, &["pelvis", "hips"]);
    let mut worst: Option<(f32, usize, usize, f32)> = None;
    // A kick is drawn up, not back.
    for name in ["hand_l", "hand_r"] {
        let Some(j) = part(s.f, name) else { continue };
        for i in 1..s.frames.len() {
            let t = i as f32 / fps;
            if !hits.is_empty() && !hits.iter().any(|h| h.bone.as_deref() == Some(s.name(j)) && (h.t - t).abs() < 0.1) { continue }
            let d = sub(s.frames[i][j].t, s.frames[i - 1][j].t);
            let v = len(d) * fps;
            let out = hips.is_none_or(|h| dot(d, unit(sub(s.frames[i][j].t, s.frames[i][h].t))) > 0.6 * len(d));
            if v < 6. * scale || !out || worst.is_some_and(|w| v <= w.0) { continue }
            // How far it was drawn back along the way it goes, any time in the second before.
            let way = unit(d);
            let from = i.saturating_sub((fps * scale.max(0.3).sqrt()) as usize);
            let (mut top, mut back) = (f32::MIN, 0f32);
            for g in &s.frames[from..i] { let x = dot(g[j].t, way); top = top.max(x); back = back.max(top - x) }
            // Stepping in, the hand is drawn back against the body and not the ground.
            if let Some(h) = hips { top = f32::MIN; for g in &s.frames[from..i] { let x = dot(sub(g[j].t, g[h].t), way); top = top.max(x); back = back.max((top - x) * 0.8) } }
            worst = Some((v, j, i, back));
        }
    }
    if let Some((v, j, i, back)) = worst.filter(|w| w.3 < 0.035 * scale && w.2 as f32 / fps > 0.12) {
        say("anticipation", Warning, format!("{} strikes at {v:.1} m/s at {} s out of nothing: it is drawn back {:.1} cm before", s.name(j), s.time(i), back * 100.), "key it back the other way 0.15 to 0.35 s before, hips first, or exaggerate(1.4)");
    }
}

/// Parts of a body with what each does: how fast it goes each frame, how far in all.
fn paces(f: &Figure, frames: &[Vec<super::math::Trs>], fps: f32) -> Vec<(String, Vec<f32>, f32)> {
    let mut out = Vec::new();
    let mut put = |name: &str, at: Vec<V3>| {
        let v: Vec<f32> = at.windows(2).map(|w| len(sub(w[1], w[0])) * fps).collect();
        let far = v.iter().sum::<f32>() / fps;
        out.push((name.to_string(), v, far));
    };
    for (say, names) in [("hips", &["pelvis", "hips"][..]), ("chest", &["spine_05", "spine_04", "spine_03", "spine_02"][..]), ("head", &["head"][..]), ("hand_l", &["hand_l", "forefoot_l"][..]), ("hand_r", &["hand_r", "forefoot_r"][..]), ("foot_l", &["foot_l"][..]), ("foot_r", &["foot_r"][..])] {
        let Some(j) = first(f, names) else { continue };
        put(say, frames.iter().map(|g| g[j].t).collect());
        if say.starts_with("hand") && f.holds.iter().any(|h| h.hand.joint == j && h.on.is_some()) {
            if let Some((k, p)) = tip(f, j) { put(&format!("{say} tip"), frames.iter().map(|g| g[k].point(p)).collect()) }
        }
    }
    let tail = (0..f.joints.len()).rfind(|&j| f.joints[j].name.to_lowercase().contains("tail"));
    if let Some(j) = tail { put("tail", frames.iter().map(|g| g[j].t).collect()) }
    out
}

/// Everything that moved stops in the same frame: nothing carries on, so it reads as a switch.
fn at_once(s: &Seen, say: &mut Say) {
    let n = s.frames.len();
    if s.c.looped || s.walks || !s.c.tossed.is_empty() || !acted(s.c) && steps(s) > 1 { return }
    let scale = s.scale();
    let stops: Vec<(usize, String)> = paces(s.f, s.frames, s.c.fps).into_iter().filter(|p| p.2 > 0.10 * scale && !p.0.ends_with("tip")).filter_map(|(name, v, _)| {
        let top = v.iter().copied().fold(0f32, f32::max);
        let last = v.iter().rposition(|x| *x > 0.12 * top)?;
        // Cut off: at a good part of its speed the frame before, still the next.
        (v[last] > 0.30 * top).then_some((last, name))
    }).collect();
    let Some(&(at, _)) = stops.iter().find(|a| stops.iter().filter(|b| b.0 == a.0).count() >= 3) else { return };
    if at + 4 >= n { return }
    let which: Vec<&str> = stops.iter().filter(|b| b.0 == at).map(|b| b.1.as_str()).collect();
    say("settle", Warning, format!("{} all stop dead at {} s", which.join(", "), s.time(at + 1)), "overlap(), or end the hips' keys first, the chest's 0.05 s on, the hands' 0.1 s on");
}

/// A hand's way with a corner in it, where nothing is hit.
fn corners(s: &Seen, say: &mut Say) {
    let (fps, scale) = (s.c.fps, s.scale());
    let chest = first(s.f, &["spine_03", "spine_02", "spine_01"]);
    let mut worst: Option<(f32, usize, usize)> = None;
    for name in ["hand_l", "hand_r"] {
        let Some(j) = part(s.f, name) else { continue };
        let at: Vec<V3> = s.frames.iter().map(|g| chest.map_or(g[j].t, |c| g[j].from(&g[c]).t)).collect();
        let v: Vec<V3> = at.windows(2).map(|w| sub(w[1], w[0]).map(|x| x * fps)).collect();
        for i in 2..v.len().saturating_sub(1) {
            let t = i as f32 / fps;
            if s.c.is_tossed(i) || s.c.events.iter().any(|e| e.name != "footstep" && t > e.t - 0.1 && t < e.t + e.long.unwrap_or(0.) + 0.12) { continue }
            let (a, b) = (v[i - 1], v[i]);
            let slow = len(a).min(len(b));
            if slow < 1.1 * scale { continue }
            // A turn in one frame that the frames beside it have nothing of.
            let turn = |a: V3, b: V3| len(cross(a, b)).atan2(dot(a, b)).to_degrees();
            let (here, round) = (turn(a, b), turn(v[i - 2], a).max(turn(b, v[i + 1])));
            if here > 62. * 30. / fps.max(30.) + 8. && here > 2.2 * round && worst.is_none_or(|w| here > w.0) { worst = Some((here, j, i)) }
        }
    }
    if let Some((d, j, i)) = worst { say("arc", Warning, format!("{} turns a corner of {d:.0} degrees at {} s", s.name(j), s.time(i)), "arcs(), or a key between the two that lies on the curve") }
}

/// Both arms doing the same in the same frames, mirrored: nobody does, but for a swimmer or one who jumps for a ledge.
fn twins(s: &Seen, say: &mut Say) {
    if s.walks || acted(s.c) || !s.c.tossed.is_empty() || !s.c.roam.borne.is_empty() { return }
    let (Some(l), Some(r)) = (part(s.f, "hand_l"), part(s.f, "hand_r")) else { return };
    let Some(c) = first(s.f, &["spine_03", "spine_02", "pelvis"]) else { return };
    let scale = s.scale();
    let turned = |g: &[super::math::Trs], j: usize| -> V3 { super::math::turn(super::math::inv(super::math::norm(super::math::qmul(g[c].r, super::math::inv(s.rest[c].r)))), sub(g[j].t, g[c].t)) };
    let (a, b): (Vec<V3>, Vec<V3>) = s.frames.iter().map(|g| (turned(g, l), { let v = turned(g, r); [-v[0], v[1], v[2]] })).unzip();
    let far = |p: &[V3]| p.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    let off = (a.iter().zip(&b).map(|(a, b)| dot(sub(*a, *b), sub(*a, *b))).sum::<f32>() / a.len() as f32).sqrt();
    if far(&a).min(far(&b)) > 0.35 * scale && off < 0.012 * scale {
        say("twins", Warning, format!("both hands do the same mirrored all through, {:.1} cm apart at most", off * 100.), "let one lead by 0.05 to 0.1 s and go a little further: other keys for each side, or overlap(1.5, bones=[\"upperarm_l\"])");
    }
}

/// An arm thrown about by a body that stands like a post: no line runs through the pose.
fn post(s: &Seen, say: &mut Say) {
    if s.walks || acted(s.c) || !s.c.tossed.is_empty() || s.c.looped { return }
    let (Some(h), Some(c)) = (first(s.f, &["pelvis", "hips"]), first(s.f, &["spine_05", "spine_04", "spine_03", "spine_02"])) else { return };
    let scale = s.scale();
    let turned = |j: usize| s.frames.iter().map(|g| { let q = super::math::qmul(g[j].r, super::math::inv(s.frames[0][j].r)); 2. * q[3].abs().min(1.).acos().to_degrees() }).fold(0f32, f32::max);
    let gone = s.frames.iter().map(|g| len(sub(g[h].t, s.frames[0][h].t))).fold(0f32, f32::max);
    if gone > 0.015 * scale || turned(c) > 2.5 || turned(h) > 2.5 { return }
    let thrown = ["hand_l", "hand_r"].iter().filter_map(|n| part(s.f, n)).map(|j| {
        let v = s.frames.windows(2).map(|w| len(sub(w[1][j].t, w[0][j].t)) * s.c.fps).fold(0f32, f32::max);
        (v, j)
    }).max_by(|a, b| a.0.total_cmp(&b.0));
    if let Some((v, j)) = thrown.filter(|t| t.0 > 7. * scale) {
        say("line", Warning, format!("{} goes at {v:.1} m/s on a body that stands like a post: back and hips turn {:.1} degrees at most", s.name(j), turned(c).max(turned(h))), "turn the pelvis 5 to 10 and the spine 10 to 20 degrees the way it goes, 0.05 s before the hand, or c.exaggerate() what is there");
    }
}

// ------------------------------------------------------------------ what the game is told

/// All of note in a clip in order: what its acts say, and every foot that lands.
pub fn events(f: &Figure, c: &Clip) -> Vec<Event> {
    let mut out = c.events.clone();
    let n = c.frames.len();
    if n > 4 && !f.joints.is_empty() {
        for s in motion::stands(f, c, false).0 {
            let name = &f.joints[s.foot].name;
            // A stand that goes on over a loop's end landed before it.
            let round = s.runs.first().is_some_and(|r| r.0 == 0) && s.runs.last().is_some_and(|r| r.1 + 1 >= n);
            for (a, _) in &s.runs {
                if *a == 0 && (!c.looped || round) { continue }
                // Down in its last pictures, it lands as the loop begins.
                let t = if c.looped && round && a + 3 >= n { 0. } else { *a as f32 / c.fps };
                if c.is_tossed(*a) || out.iter().any(|e| e.name == "footstep" && e.bone.as_ref() == Some(name) && (e.t - t).abs() < 0.2) { continue }
                out.push(Event { name: "footstep".into(), t, long: None, bone: Some(name.clone()) });
            }
        }
    }
    let r = |x: f32| (x * 1000.).round() / 1000.;
    out.iter_mut().for_each(|e| { e.t = r(e.t.clamp(0., c.length())); e.long = e.long.map(|l| r(l.min(c.length() - e.t).max(0.))) });
    out.sort_by(|a, b| a.t.total_cmp(&b.t).then_with(|| a.name.cmp(&b.name)).then_with(|| a.bone.cmp(&b.bone)));
    out
}

/// At most `most` moments of a clip that say what happens in it: its start and end, what its acts and feet say of
/// note, then the poses least like those already there.
pub fn moments(f: &Figure, c: &Clip, most: usize) -> Vec<f32> {
    let last = c.frames.len().saturating_sub(1);
    let at = |t: f32| ((t * c.fps).round() as usize).min(last);
    let mut out = vec![0];
    // The end of one that goes round is its start.
    if !c.looped && last > 0 { out.push(last) }
    let apart = (last / (most * 3).max(1)).max(1);
    let told = events(f, c);
    // What an act says of itself comes before a foot that lands.
    for e in told.iter().filter(|e| e.name != "footstep").chain(told.iter().filter(|e| e.name == "footstep")) {
        for t in [Some(e.t), e.long.map(|l| e.t + l)].into_iter().flatten() {
            let k = at(t);
            if out.iter().all(|o| o.abs_diff(k) >= apart) { out.push(k) }
        }
    }
    out.truncate(most.max(1));
    let step = (last / 120).max(1);
    let frames: Vec<(usize, Vec<super::math::Trs>)> = (0..=last).step_by(step).collect::<Vec<_>>().into_par_iter().map(|k| (k, globals(&f.joints, &c.frames[k]))).collect();
    let far = |a: &[super::math::Trs], b: &[super::math::Trs]| a.iter().zip(b).map(|(a, b)| { let d = sub(a.t, b.t); dot(d, d) }).sum::<f32>();
    let mut left: Vec<f32> = frames.iter().map(|(_, g)| out.iter().map(|o| far(g, &frames[(*o / step).min(frames.len() - 1)].1)).fold(f32::MAX, f32::min)).collect();
    while out.len() < most {
        let Some(k) = (0..frames.len()).filter(|k| out.iter().all(|o| o.abs_diff(frames[*k].0) >= apart)).max_by(|a, b| left[*a].total_cmp(&left[*b]).then(b.cmp(a))) else { break };
        // Nothing else is unlike what is there.
        if left[k] < 1e-3 { break }
        out.push(frames[k].0);
        for (l, (_, g)) in left.iter_mut().zip(&frames) { *l = l.min(far(g, &frames[k].1)) }
    }
    out.sort_unstable();
    out.into_iter().map(|k| k as f32 / c.fps).collect()
}

/// When each part starts, is fastest and stops, a line each: a chart one reads instead of watching.
pub fn timing(f: &Figure, c: &Clip) -> Vec<String> {
    if c.frames.len() < 3 { return Vec::new() }
    let frames: Vec<Vec<super::math::Trs>> = c.frames.par_iter().map(|p| globals(&f.joints, p)).collect();
    const WIDE: usize = 40;
    let n = frames.len() - 1;
    let secs = |i: usize| i as f32 / c.fps;
    let mut out = vec![format!("{:<11}|0 s{:>w$}| start  peak  stop", "", format!("{:.2} s", c.length()), w = WIDE - 3)];
    for (name, v, far) in paces(f, &frames, c.fps) {
        let top = v.iter().copied().fold(0f32, f32::max);
        let k = v.iter().position(|x| *x == top).unwrap_or(0);
        let least = 0.15 * top;
        let a = (0..=k).rev().take_while(|i| v[*i] > least).last().unwrap_or(k);
        let z = (k..v.len()).take_while(|i| v[*i] > least).last().unwrap_or(k);
        let bar: String = (0..WIDE).map(|b| {
            let (i, j) = (b * n / WIDE, ((b + 1) * n / WIDE).max(b * n / WIDE + 1).min(n));
            let x = v[i..j].iter().copied().fold(0f32, f32::max) / top.max(1e-6);
            if top < 0.02 { ' ' } else if x > 0.85 { '#' } else if x > 0.5 { '+' } else if x > 0.15 { '-' } else { '.' }
        }).collect();
        out.push(if top < 0.02 { format!("{name:<11}|{bar}| still") } else { format!("{name:<11}|{bar}| {:<5.2}  {:<4.2}  {:<4.2}  {top:.1} m/s, {far:.2} m", secs(a), secs(k + 1), secs(z + 1)) });
    }
    let told: Vec<String> = events(f, c).iter().map(|e| format!("{} {:.2}", if let ("footstep", Some(b)) = (e.name.as_str(), &e.bone) { b } else { &e.name }, e.t)).collect();
    if !told.is_empty() { out.push(format!("events: {}", told.join(", "))) }
    out
}

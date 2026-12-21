//! A clip measured, since an agent cannot watch one: feet that slide or sink, joints that jump,
//! knees that turn inside out, hands that go into the body, a loop that does not meet, and how
//! fast the ground goes by. A clip that passes is not thereby a good one: these find what is broken.

use super::check::twin;
use super::math::{degrees, inv, qmul, Trs};
use super::{globals, Clip, Figure};
use crate::check::{Finding, Severity};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, dot, len, sub, unit, V3};
use serde::Serialize;
use serde_json::{json, Value};

#[derive(Debug, Clone, Serialize)]
pub struct Foot {
    pub bone: String,
    /// When it stands on the ground, in seconds: from, to.
    pub planted: Vec<[f32; 2]>,
    /// The worst it slid in one stand, in centimetres.
    pub slide_cm: f32,
}

#[derive(Debug, Clone, Serialize)]
pub struct Motion {
    pub clip: String,
    pub seconds: f32,
    pub fps: f32,
    pub looped: bool,
    pub feet: Vec<Foot>,
    /// How far the root goes, in metres.
    pub travel: V3,
    /// For a clip walked on the spot: how fast the game must move it for its feet to hold.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub ground_speed: Option<f32>,
    /// The bones that move most, in degrees a second on average, and the big ones that hardly do.
    pub busiest: Vec<(String, f32)>,
    pub still: Vec<String>,
    pub ok: bool,
    pub findings: Vec<Finding>,
}

fn round(x: f32, by: f32) -> f32 {
    (x * by).round() / by
}

/// Bones that are feet: named so, with no other foot above them.
pub fn feet(f: &Figure) -> Vec<usize> {
    let is = |n: &str| {
        let n = n.to_lowercase();
        ["foot", "paw", "hoof", "ankle"].iter().any(|k| n.contains(k)) && !n.contains("ik") && !n.contains("twist") && !n.contains("socket")
    };
    (0..f.joints.len()).filter(|&i| {
        let mut up = f.joints[i].parent;
        while let Some(p) = up {
            if is(&f.joints[p].name) {
                return false;
            }
            up = f.joints[p].parent;
        }
        is(&f.joints[i].name)
    }).filter(|&i| f.mesh.faces() == 0 || f.skin.iter().any(|h| h[0].1 > 0.5 && under(f, h[0].0 as usize, i))).collect()
}

/// Whether `j` is `top` or hangs below it.
pub fn under(f: &Figure, mut j: usize, top: usize) -> bool {
    loop {
        if j == top {
            return true;
        }
        match f.joints[j].parent {
            Some(p) => j = p,
            None => return false,
        }
    }
}

/// Points of a foot's sole, each on its bone: the skin there up to `high` over the lowest, about
/// `most` of them, or the floor under its bones when it has no skin.
pub fn soles(f: &Figure, foot: usize, g: &[Trs], high: f32, most: usize) -> Vec<(usize, V3)> {
    let mut at: Vec<(usize, V3)> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].1 > 0.5 && under(f, h[0].0 as usize, foot)).map(|(h, p)| (h[0].0 as usize, *p)).collect();
    if at.is_empty() {
        at = (0..f.joints.len()).filter(|&j| under(f, j, foot)).map(|j| (j, [g[j].t[0], g[j].t[1], 0.])).collect();
    }
    let low = at.iter().map(|(_, p)| p[2]).fold(f32::MAX, f32::min);
    at.retain(|(_, p)| p[2] < low + high);
    let step = at.len().div_ceil(most).max(1);
    at.into_iter().step_by(step).map(|(j, p)| (j, g[j].xf()).pipe(|(j, m)| (j, super::math::invert(&m).point(p)))).collect()
}

trait Pipe: Sized {
    fn pipe<R>(self, f: impl FnOnce(Self) -> R) -> R {
        f(self)
    }
}
impl<T> Pipe for T {}

/// One foot through a clip: how fast its sole goes over the ground each frame it is down, and the
/// lowest it is and when.
struct Tread {
    foot: usize,
    step: Vec<Option<[f32; 2]>>,
    low: (f32, usize),
    /// How high it is each frame, at the higher of the two ends.
    high: Vec<f32>,
}

struct Ground {
    feet: Vec<Tread>,
    /// How fast the ground goes by, for a clip walked on the spot; none for others.
    way: [f32; 2],
    walks: bool,
    travel: V3,
}

/// How big a figure is against a person.
fn scale_of(rest: &[Trs]) -> f32 {
    let z = rest.iter().map(|g| g.t[2]);
    let tall = (z.clone().fold(f32::MIN, f32::max) - z.fold(f32::MAX, f32::min)).max(0.1);
    (tall / 1.6).clamp(0.05, 4.)
}

/// `own`: the floor is where the body's soles are at rest, for a file made to stand elsewhere.
fn ground(f: &Figure, c: &Clip, rest: &[Trs], frames: &[Vec<Trs>], own: bool) -> Ground {
    let (n, scale) = (frames.len(), scale_of(rest));
    let mut speeds: Vec<[f32; 2]> = Vec::new();
    let mut tracks = Vec::new();
    let mut gone = 0f32;
    for foot in feet(f) {
        let sole = soles(f, foot, rest, 0.012, 40);
        let floor = if own { sole.iter().map(|(j, p)| rest[*j].point(*p)[2]).fold(f32::MAX, f32::min) } else { 0. };
        let at: Vec<Vec<V3>> = frames.iter().map(|g| sole.iter().map(|(j, p)| g[*j].point(*p)).collect()).collect();
        // Down: some of the sole within 2 cm of the floor in both frames, and hardly rising.
        // Another's clip is allowed a little more: its feet are put on the floor after.
        let near = if own { 0.03 } else { 0.02 } * scale.max(0.5);
        let step: Vec<Option<[f32; 2]>> = (1..n).map(|i| {
            let mut still: Option<([f32; 2], f32)> = None;
            for (a, b) in at[i - 1].iter().zip(&at[i]) {
                if a[2] < floor + near && b[2] < floor + near && (a[2] - b[2]).abs() * c.fps < 0.35 * scale {
                    let d = [(b[0] - a[0]) * c.fps, (b[1] - a[1]) * c.fps];
                    let l = d[0].hypot(d[1]);
                    if still.is_none_or(|(_, m)| l < m) {
                        still = Some((d, l));
                    }
                }
            }
            still.map(|(d, _)| d)
        }).collect();
        speeds.extend(step.iter().flatten());
        let low = at.iter().enumerate().map(|(i, s)| (s.iter().map(|p| p[2]).fold(f32::MAX, f32::min) - floor, i)).min_by(|a, b| a.0.total_cmp(&b.0)).unwrap_or((0., 0));
        let least = |i: usize| at[i].iter().map(|p| p[2] - floor).fold(f32::MAX, f32::min);
        let high = (1..n).map(|i| least(i - 1).max(least(i))).collect();
        // How far it ends from where it began: hardly, when it walks on the spot.
        gone = gone.max(n.checked_sub(1).map_or(0., |e| len(sub(at[e][0], at[0][0]))));
        tracks.push(Tread { foot, step, low, high });
    }
    // On the spot, planted feet all go back at one speed: the middle of what they do.
    let travel = if n > 0 { sub(frames[n - 1][0].t, frames[0][0].t) } else { [0.; 3] };
    let mid = |k: usize| {
        let mut v: Vec<f32> = speeds.iter().map(|s| s[k]).collect();
        v.sort_by(f32::total_cmp);
        v.get(v.len() / 2).copied().unwrap_or(0.)
    };
    let base = if len(travel) < 0.05 * scale && speeds.len() > 4 { [mid(0), mid(1)] } else { [0.; 2] };
    let speed = base[0].hypot(base[1]);
    let walks = speed > 0.25 * scale && gone < speed * c.length() * 0.5;
    if walks {
        // Off the floor and not going back with it: a foot on its way forward, however low, does not stand.
        for t in &mut tracks {
            for (s, h) in t.step.iter_mut().zip(&t.high) {
                if *h > 0.004 * scale && s.is_some_and(|s| s[0] * base[0] + s[1] * base[1] <= 0.) {
                    *s = None;
                }
            }
        }
    }
    Ground { feet: tracks, way: if walks { base } else { [0.; 2] }, walks, travel }
}

/// When each foot of a clip stands, in frames, and how fast the ground goes by under it.
pub fn stands(f: &Figure, c: &Clip, own: bool) -> (Vec<super::feet::Stand>, [f32; 2]) {
    let rest = globals(&f.joints, &f.rest());
    let frames: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let g = ground(f, c, &rest, &frames, own);
    let out = g.feet.into_iter().map(|t| {
        let (mut runs, mut i) = (Vec::new(), 0);
        while i < t.step.len() {
            let from = i;
            while t.step.get(i).is_some_and(Option::is_some) {
                i += 1;
            }
            // Two frames at the edge of a stand are the foot landing and leaving; not so when it
            // goes on over a loop's end.
            if i - from >= 3 || i > from && c.looped && (from == 0 || i == t.step.len()) {
                runs.push((from, i));
            }
            i += 1;
        }
        super::feet::Stand { foot: t.foot, runs, high: Vec::new() }
    }).collect();
    (out, g.way)
}

/// Everything measured of one clip.
pub fn measure(f: &Figure, c: &Clip) -> Motion {
    let mut out = Vec::new();
    let mut say = |check: &'static str, severity: Severity, message: String, fix: &str| out.push(Finding { check, severity, message, fix: fix.into(), at: None });
    use Severity::{Error, Warning};
    let rest = globals(&f.joints, &f.rest());
    let frames: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let n = frames.len();
    let time = |i: usize| round(i as f32 / c.fps, 100.);
    let scale = scale_of(&rest);
    if n < 2 {
        say("length", Error, "the clip has one frame".into(), "give it a length");
    }

    for m in &c.notes {
        say("reach", Warning, m.clone(), "lean or move the body toward it, or bring the place nearer");
    }

    // ---- the feet
    let mut feet_out = Vec::new();
    let ground = ground(f, c, &rest, &frames, false);
    let (base, walks, travel) = (ground.way, ground.walks, ground.travel);
    for t in &ground.feet {
        if t.low.0 < -0.02 * scale.max(0.5) {
            say("ground", Error, format!("{} is {:.1} cm under the floor at {} s", f.joints[t.foot].name, -t.low.0 * 100., time(t.low.1)), "plant() with no bones keeps every sole on the floor, or lift its path");
        }
    }
    let mut any_down = vec![false; n];
    for Tread { foot, step, high, .. } in ground.feet {
        let (mut planted, mut worst, mut worst_at) = (Vec::new(), 0f32, 0);
        let mut i = 0;
        while i < step.len() {
            if step[i].is_none() {
                i += 1;
                continue;
            }
            let from = i;
            let mut slid = [0f32; 2];
            while let Some(Some(s)) = step.get(i) {
                // The frame in which it comes down or goes up is a step, not a slide.
                let edge = i == from && i > 0 || i + 1 < step.len() && step[i + 1].is_none();
                let s = if edge && high[i] > 0.004 * scale { &base } else { s };
                slid = [slid[0] + (s[0] - base[0]) / c.fps, slid[1] + (s[1] - base[1]) / c.fps];
                any_down[i] = true;
                any_down[i + 1] = true;
                i += 1;
            }
            // Two frames at the edge of a stand are the foot landing and leaving.
            if i - from >= 3 {
                planted.push([time(from), time(i)]);
                let l = slid[0].hypot(slid[1]);
                if l > worst {
                    (worst, worst_at) = (l, from);
                }
            }
        }
        if worst > 0.03 * scale.max(0.4) {
            say("slide", if worst > 0.08 * scale.max(0.4) { Error } else { Warning }, format!("{} slides {:.1} cm while it stands, from {} s", f.joints[foot].name, worst * 100., time(worst_at)), "plant() that foot over that time");
        }
        feet_out.push(Foot { bone: f.joints[foot].name.clone(), planted, slide_cm: round(worst * 100., 10.) });
    }
    if !feet_out.is_empty() && n > 2 && !any_down.iter().any(|d| *d) {
        say("ground", Warning, "no foot ever stands on the floor".into(), "right for a jump or a swim; otherwise the body is too high");
    }

    // ---- joints that jump, bend the wrong way, or stretch
    let mut move_of = vec![0f32; f.joints.len()];
    let mut jumps: Vec<(f32, String, usize)> = Vec::new();
    for (j, joint) in f.joints.iter().enumerate() {
        let steps: Vec<f32> = (1..n).map(|i| degrees(qmul(inv(c.frames[i - 1][j].r), c.frames[i][j].r))).collect();
        move_of[j] = steps.iter().sum::<f32>() / c.length().max(1e-3);
        for i in 0..steps.len() {
            // A loop's last frame leads to its first: what moves fast through the seam does not jump there.
            let m = steps.len() as i64;
            let round = [-2, -1, 1, 2].iter().map(|k| i as i64 + k).filter_map(|k| if c.looped { steps.get(k.rem_euclid(m) as usize) } else { usize::try_from(k).ok().and_then(|k| steps.get(k)) }).copied().fold(0f32, f32::max);
            if steps[i] * c.fps / 30. > 12. && steps[i] > round * 3.5 + 2. {
                jumps.push((steps[i], joint.name.clone(), i + 1));
            }
        }
        if joint.parent.is_some_and(|p| f.joints[p].parent.is_some()) {
            let long = len(joint.rest.t).max(0.02);
            let off = c.frames.iter().map(|p| (len(p[j].t) - len(joint.rest.t)).abs()).fold(0f32, f32::max);
            if off > long * 0.12 && off > 0.015 * scale {
                say("stretch", Warning, format!("{} moves {:.1} cm off its length", joint.name, off * 100.), "turn bones, do not move them, unless the stretch is meant");
            }
        }
    }
    jumps.sort_by(|a, b| b.0.total_cmp(&a.0));
    if let Some((d, name, i)) = jumps.first() {
        say("jump", Error, format!("{name} jumps {d:.0} degrees in one frame at {} s{}", time(*i), if jumps.len() > 1 { format!(" ({} jumps in all)", jumps.len()) } else { String::new() }), "add a key between, or blend the two parts");
    }
    for (j, joint) in f.joints.iter().enumerate() {
        let n = joint.name.to_lowercase();
        let hinge = ["calf", "shin", "lowerarm", "forearm", "lower_"].iter().any(|k| n.contains(k)) && !n.contains("twist") && !n.contains("correct");
        let Some(up) = joint.parent.filter(|_| hinge) else { continue };
        let Some(end) = (0..f.joints.len()).filter(|&k| f.joints[k].parent == Some(j)).max_by(|a, b| len(f.joints[*a].rest.t).total_cmp(&len(f.joints[*b].rest.t))) else { continue };
        // The hinge's own axis, seen from the bone above it.
        let bend = |g: &[Trs]| {
            let (a, b) = (unit(sub(g[j].t, g[up].t)), unit(sub(g[end].t, g[j].t)));
            (super::math::turn(inv(g[up].r), cross(a, b)), dot(a, b).clamp(-1., 1.).acos().to_degrees())
        };
        let mut most: Option<(V3, f32)> = None;
        for g in frames.iter().chain([&rest]) {
            let (a, d) = bend(g);
            if most.is_none_or(|m| d > m.1) {
                most = Some((unit(a), d));
            }
        }
        if let Some((axis, _)) = most.filter(|m| m.1 > 12.) {
            if let Some((i, d)) = frames.iter().enumerate().map(|(i, g)| (i, bend(g))).find(|(_, (a, d))| *d > 12. && dot(unit(*a), axis) < -0.3).map(|(i, (_, d))| (i, d)) {
                say("hinge", Error, format!("{} bends the wrong way, {d:.0} degrees at {} s", joint.name, time(i)), "give reach() a pole on the side the joint points to");
            }
        }
    }

    // ---- a loop that meets
    let seam = if n > 2 {
        let d = (0..f.joints.len()).map(|j| (degrees(qmul(inv(c.frames[0][j].r), c.frames[n - 1][j].r)), j)).max_by(|a, b| a.0.total_cmp(&b.0));
        d.unwrap_or((0., 0))
    } else { (0., 0) };
    let named = ["walk", "run", "idle", "loop", "cycle"].iter().any(|k| c.name.to_lowercase().contains(k));
    if (c.looped || named) && seam.0 > 6. {
        say("loop", if c.looped { Error } else { Warning }, format!("its end does not meet its start: {} is {:.0} degrees off", f.joints[seam.1].name, seam.0), "end it with loop()");
    }

    // ---- hands and feet inside the body
    if f.mesh.faces() > 0 && n > 0 {
        inside(f, c, scale, &mut say, &time);
    }

    let mut busy: Vec<(String, f32)> = f.joints.iter().zip(&move_of).map(|(j, d)| (j.name.clone(), round(*d, 1.))).collect();
    busy.sort_by(|a, b| b.1.total_cmp(&a.1));
    busy.truncate(6);
    // Bones that carry much of the body and hardly turn: where a clip looks stiff.
    let carries: Vec<usize> = {
        let mut kids = vec![0usize; f.joints.len()];
        for j in (0..f.joints.len()).rev() {
            if let Some(p) = f.joints[j].parent {
                kids[p] += kids[j] + 1;
            }
        }
        kids
    };
    let still: Vec<String> = (1..f.joints.len()).filter(|&j| move_of[j] < 1.5 && carries[j] >= 2 && !f.joints[j].name.contains("ik")).map(|j| f.joints[j].name.clone()).take(12).collect();
    let ok = !out.iter().any(|f| f.severity == Error);
    Motion {
        clip: c.name.clone(),
        seconds: round(c.length(), 100.),
        fps: c.fps,
        looped: c.looped,
        feet: feet_out,
        travel: travel.map(|x| round(x, 100.)),
        ground_speed: walks.then(|| round(base[0].hypot(base[1]), 100.)),
        busiest: busy,
        still,
        ok,
        findings: out,
    }
}

/// How much of all round a point a skin covers, 1 inside a closed one and 0 outside: right for one
/// with holes too (its winding number).
fn around(tris: &[[V3; 3]], p: V3) -> f32 {
    let whole: f32 = tris.par_iter().with_min_len(2048).map(|t| {
        let [a, b, c] = t.map(|q| sub(q, p));
        let (x, y, z) = (len(a), len(b), len(c));
        2. * dot(a, cross(b, c)).atan2(x * y * z + dot(a, b) * z + dot(b, c) * x + dot(c, a) * y)
    }).sum();
    whole / (4. * std::f32::consts::PI)
}

/// Points of the hands and forearms against the trunk, at up to 16 times, less what is inside at rest.
fn inside(f: &Figure, c: &Clip, scale: f32, say: &mut dyn FnMut(&'static str, Severity, String, &str), time: &dyn Fn(usize) -> f32) {
    let is = |j: usize, k: &[&str]| { let n = f.joints[j].name.to_lowercase(); k.iter().any(|k| n.contains(k)) };
    let hands: Vec<usize> = (0..f.joints.len()).filter(|&j| is(j, &["hand", "wrist"]) && !is(j, &["ik", "attach", "socket"]) && f.joints[j].parent.is_some_and(|p| !is(p, &["hand", "wrist"]))).collect();
    let trunk: Vec<bool> = (0..f.joints.len()).map(|j| is(j, &["pelvis", "hips", "spine", "chest", "neck", "head", "thigh", "upleg", "torso"])).collect();
    if hands.is_empty() || !trunk.contains(&true) {
        return;
    }
    let owner: Vec<usize> = f.skin.iter().map(|h| h[0].0 as usize).collect();
    let faces: Vec<[u32; 3]> = (0..f.mesh.faces()).map(|t| { let v = f.mesh.face_verts(t); [v[0], v[1], v[2]] }).filter(|t| t.iter().all(|v| trunk[owner[*v as usize]])).collect();
    if faces.len() < 50 {
        return;
    }
    let depth = |at: &[V3], hand: usize| -> f32 {
        let tris: Vec<[V3; 3]> = faces.iter().map(|t| t.map(|v| at[v as usize])).collect();
        let tree = Bvh::new(tris.clone());
        let pts: Vec<usize> = (0..at.len()).filter(|&v| owner[v] == hand).collect();
        let step = pts.len().div_ceil(60).max(1);
        pts.iter().step_by(step).fold(0f32, |most, &v| match tree.nearest(at[v], 0.25 * scale) {
            // The trunk is open where arms and shins leave it, so the way its nearest face looks
            // says nothing there: a point is inside when the trunk is all round it.
            Some((d, ..)) if d > most && around(&tris, at[v]) > 0.5 => d,
            _ => most,
        })
    };
    let still = f.mesh.positions.to_vec();
    let base: Vec<f32> = hands.iter().map(|h| depth(&still, *h)).collect();
    let step = c.frames.len().div_ceil(16).max(1);
    let mut worst = vec![(0f32, 0usize); hands.len()];
    for i in (0..c.frames.len()).step_by(step) {
        let at = f.posed(&c.frames[i], &[]);
        for (k, h) in hands.iter().enumerate() {
            let d = depth(&at, *h) - base[k];
            if d > worst[k].0 {
                worst[k] = (d, i);
            }
        }
    }
    for (k, (d, i)) in worst.into_iter().enumerate() {
        if d > 0.02 * scale {
            say("clip", if d > 0.05 * scale { Severity::Error } else { Severity::Warning }, format!("{} is {:.1} cm inside the body at {} s", f.joints[hands[k]].name, d * 100., time(i)), "reach() it further out, or turn the upper arm away");
        }
    }
}

/// A place on a figure: a bone's name, or `bone+x,y,z` for a place that far from it at rest.
pub fn place(f: &Figure, g: &[Trs], rest: &[Trs], what: &str) -> Result<V3, String> {
    let (bone, off) = what.split_once('+').map_or((what, None), |(b, o)| (b, Some(o)));
    let j = f.joint(bone).ok_or_else(|| {
        let names: Vec<&str> = f.joints.iter().map(|j| j.name.as_str()).collect();
        format!("no bone named {bone}{}", crate::nearest(bone, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default())
    })?;
    let Some(off) = off else { return Ok(g[j].t) };
    let v: Vec<f32> = off.split(',').filter_map(|x| x.trim().parse().ok()).collect();
    let v: V3 = v.try_into().map_err(|_| format!("{what}: after + go three numbers, in metres"))?;
    Ok(g[j].point(super::math::turn(inv(rest[j].r), v)))
}

/// Where bones are at given times, and the gaps asked for: `[{"a": bone, "b": bone, "from", "to", "within"}]`.
pub fn track(f: &Figure, c: &Clip, bones: &[String], times: &[f32], gaps: &[Value]) -> Result<Value, String> {
    let rest = globals(&f.joints, &f.rest());
    let r3 = |v: V3| v.map(|x| round(x, 1000.));
    let mut rows = Vec::new();
    for t in times {
        let g = globals(&f.joints, &c.at(*t));
        let mut row = json!({"t": round(*t, 1000.)});
        for b in bones {
            row[b.as_str()] = json!(r3(place(f, &g, &rest, b)?));
        }
        rows.push(row);
    }
    let mut out = json!({"at": rows});
    let mut said = Vec::new();
    for w in gaps {
        let get = |k: &str| w[k].as_str().ok_or_else(|| format!("a contact needs {k}, a bone"));
        let (a, b) = (get("a")?, get("b")?);
        let (from, to) = (w["from"].as_f64().unwrap_or(0.) as f32, w["to"].as_f64().map_or(c.length(), |x| x as f32));
        let (mut most, mut least) = ((0f32, 0f32), (f32::MAX, 0f32));
        for i in (from * c.fps).round() as usize..=((to * c.fps).round() as usize).min(c.frames.len().saturating_sub(1)) {
            let g = globals(&f.joints, &c.frames[i]);
            let d = len(sub(place(f, &g, &rest, a)?, place(f, &g, &rest, b)?));
            let t = i as f32 / c.fps;
            if d > most.0 { most = (d, t); }
            if d < least.0 { least = (d, t); }
        }
        let within = w["within"].as_f64().map(|x| x as f32);
        said.push(json!({"a": a, "b": b, "nearest_cm": round(least.0 * 100., 10.), "nearest_at": round(least.1, 100.), "furthest_cm": round(most.0 * 100., 10.), "furthest_at": round(most.1, 100.), "ok": within.is_none_or(|w| most.0 <= w)}));
    }
    if !said.is_empty() {
        out["contacts"] = json!(said);
    }
    Ok(out)
}

/// The other side's bone, by index.
pub fn other_side(f: &Figure, j: usize) -> usize {
    twin(&f.joints[j].name).and_then(|t| f.joint(&t)).unwrap_or(j)
}

//! A clip measured, since an agent cannot watch one: feet that slide or sink, joints that jump,
//! knees that turn inside out, hands that go into the body, a loop that does not meet, and how
//! fast the ground goes by. A clip that passes is not thereby a good one: these find what is broken.

use super::check::twin;
use super::math::{degrees, inv, qmul, Trs, Q};
use super::{globals, Clip, Figure};
use crate::check::{Finding, Severity};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, dot, len, lerp, sub, unit, V3};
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
    /// For one that goes up, down or along on the spot: the metres the game moves it, each time it goes round.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub goes: Option<V3>,
    /// And how fast it must turn it, in degrees a second to its left, for one that goes round a curve.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub turn_rate: Option<f32>,
    /// How far the root turns, in degrees to its left, and how far it goes along its own way, in
    /// metres; only where it turns, so that `travel` does not say it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub root_turns: Option<f32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub root_goes: Option<f32>,
    /// What its steps did that is worth knowing: how a body reached, what was cleaned.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub did: Vec<Value>,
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
    // What stands on its toes, as a dog does, has nothing on the ground but them.
    let toe = (0..f.joints.len()).find(|j| f.joints[*j].parent == Some(foot)).filter(|t| { let d = sub(g[*t].t, g[foot].t); -d[2] > d[1].abs() });
    if let Some(t) = toe.filter(|t| at.iter().any(|(j, _)| under(f, *j, *t))) { at.retain(|(j, _)| under(f, *j, t)) }
    let step = at.len().div_ceil(most).max(1);
    at.into_iter().step_by(step).map(|(j, p)| (j, g[j].xf()).pipe(|(j, m)| (j, super::math::invert(&m).point(p)))).collect()
}

/// Points of a foot as they are in the skin, for one that must be put on the floor to the
/// millimetre: near the ankle they hang on the shin too, and go with both.
pub struct Skin {
    points: Vec<(V3, super::Hang)>,
    /// Without a skin, places on bones.
    bare: Vec<(usize, V3)>,
}

impl Skin {
    pub fn of(f: &Figure, foot: usize, rest: &[Trs], most: usize) -> Skin {
        let mut points: Vec<(V3, super::Hang)> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].1 > 0.5 && under(f, h[0].0 as usize, foot)).map(|(h, p)| (*p, *h)).collect();
        let bare = if points.is_empty() { soles(f, foot, rest, f32::MAX, most) } else { Vec::new() };
        // Of many, those that can be lowest: the lower half of the foot.
        let (lo, hi) = points.iter().fold((f32::MAX, f32::MIN), |(l, h), (p, _)| (l.min(p[2]), h.max(p[2])));
        if points.len() > most {
            points.retain(|(p, _)| p[2] <= (lo + hi) * 0.5);
        }
        let step = points.len().div_ceil(most).max(1);
        Skin { points: points.into_iter().step_by(step).collect(), bare }
    }

    pub fn at(&self, f: &Figure, pose: &[Trs]) -> Vec<V3> {
        if self.points.is_empty() {
            let g = globals(&f.joints, pose);
            return self.bare.iter().map(|(j, p)| g[*j].point(*p)).collect();
        }
        let by = f.moves(pose);
        self.points.iter().map(|(p, h)| super::blend(&by, h).point(*p)).collect()
    }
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
    /// How fast the ground goes by under the root, for a clip walked on the spot, and how fast it
    /// turns round it (radians a second); none for others.
    way: [f32; 3],
    walks: bool,
    travel: V3,
}

/// How big a figure is against a person.
pub fn scale_of(rest: &[Trs]) -> f32 {
    let z = rest.iter().map(|g| g.t[2]);
    let tall = (z.clone().fold(f32::MIN, f32::max) - z.fold(f32::MAX, f32::min)).max(0.1);
    (tall / 1.6).clamp(0.05, 4.)
}

/// The same of a figure in its shoes: high heels lift it and make it no bigger, nor slower.
pub fn size_of(f: &Figure, rest: &[Trs]) -> f32 {
    let own = scale_of(rest);
    if f.pitch == 0. { own } else { (own - f.high / 1.6).max(0.05) }
}

/// How fast a clip that walks on the spot would go, metres a second: what its feet go back at.
pub fn going(f: &Figure, c: &Clip) -> V3 {
    let rest = globals(&f.joints, &f.rest());
    let frames: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let g = ground(f, c, &rest, &frames, false);
    [-g.way[0], -g.way[1], 0.]
}

/// `own`: the floor is where the body's soles are at rest, for a file made to stand elsewhere.
fn ground(f: &Figure, c: &Clip, rest: &[Trs], frames: &[Vec<Trs>], own: bool) -> Ground {
    let (n, scale) = (frames.len(), scale_of(rest));
    // On a slope, or on what the scene holds, a foot is as high as it is over that.
    let level = super::roam::ground::Height::of(c.roam.under.filter(|_| !own), &c.stage);
    let flat = |mut at: Vec<Vec<V3>>| { if !level.is_flat() { at.iter_mut().flatten().for_each(|p| *p = level.flat(*p)) } at };
    // What touches the floor, where it is and how fast it goes.
    let mut touch: Vec<(V3, [f32; 2])> = Vec::new();
    let (mut tracks, mut places) = (Vec::new(), Vec::new());
    let mut gone = 0f32;
    for foot in feet(f) {
        let sole = soles(f, foot, rest, 0.012, 40);
        let floor = if own { sole.iter().map(|(j, p)| rest[*j].point(*p)[2]).fold(f32::MAX, f32::min) } else { 0. };
        let at: Vec<Vec<V3>> = flat(frames.iter().map(|g| sole.iter().map(|(j, p)| g[*j].point(*p)).collect()).collect());
        // Down: some of the sole within 2 cm of the floor in both frames, and hardly rising.
        // Another's clip is allowed a little more: its feet are put on the floor after.
        let near = if own { 0.03 } else { 0.02 } * scale.max(0.5);
        let mut spots = Vec::with_capacity(n);
        let mut step: Vec<Option<[f32; 2]>> = (1..n).map(|i| {
            let mut still: Option<([f32; 2], f32)> = None;
            let mut spot = [0f32; 3];
            for (a, b) in at[i - 1].iter().zip(&at[i]) {
                if a[2] < floor + near && b[2] < floor + near && (a[2] - b[2]).abs() * c.fps < 0.35 * scale {
                    let d = [(b[0] - a[0]) * c.fps, (b[1] - a[1]) * c.fps];
                    let l = d[0].hypot(d[1]);
                    let mid = lerp(*a, *b, 0.5);
                    if still.is_none_or(|(_, m)| l < m) {
                        (still, spot) = (Some((d, l)), mid);
                    }
                }
            }
            spots.push(spot);
            still.map(|(d, _)| d)
        }).collect();
        // Every point counts here: one beside what touches goes round it as the foot rolls.
        let all: Vec<Vec<V3>> = { let s = soles(f, foot, rest, f32::MAX, 400); flat(frames.iter().map(|g| s.iter().map(|(j, p)| g[*j].point(*p)).collect()).collect()) };
        for i in 1..n {
            let low = all[i - 1].iter().zip(&all[i]).min_by(|x, y| (x.0[2] + x.1[2]).total_cmp(&(y.0[2] + y.1[2])));
            if let (Some(s), Some((a, b))) = (&mut step[i - 1], low) {
                (*s, spots[i - 1]) = ([(b[0] - a[0]) * c.fps, (b[1] - a[1]) * c.fps], lerp(*a, *b, 0.5));
                touch.push((spots[i - 1], *s));
            }
        }
        let low = at.iter().enumerate().map(|(i, s)| (s.iter().map(|p| p[2]).fold(f32::MAX, f32::min) - floor, i)).min_by(|a, b| a.0.total_cmp(&b.0)).unwrap_or((0., 0));
        let least = |i: usize| at[i].iter().map(|p| p[2] - floor).fold(f32::MAX, f32::min);
        let high = (1..n).map(|i| least(i - 1).max(least(i))).collect();
        // How far it ends from where it began: hardly, when it walks on the spot.
        gone = gone.max(n.checked_sub(1).map_or(0., |e| len(sub(at[e][0], at[0][0]))));
        tracks.push(Tread { foot, step, low, high });
        places.push(spots);
    }
    // On the spot, planted feet all go back at one speed: the middle of what they do.
    let travel = if n > 0 { sub(frames[n - 1][0].t, frames[0][0].t) } else { [0.; 3] };
    // It is read off what touches: the stillest point of a sole goes slower than the ground does.
    // A small beast at a gallop has each foot down for two pictures of its round, no more.
    let on_spot = len(travel) < 0.05 * scale && touch.len() > if c.looped { 2 } else { 4 };
    let turns = if on_spot && turned(c).abs() < 1. { round_way(&touch, n, scale) } else { 0. };
    let straight = |p: V3, v: [f32; 2]| [v[0] + turns * p[1], v[1] - turns * p[0]];
    if turns != 0. {
        for (t, at) in tracks.iter_mut().zip(&places) {
            t.step.iter_mut().zip(at).for_each(|(s, p)| *s = s.map(|s| straight(*p, s)));
        }
    }
    let mid = |k: usize| middle(touch.iter().map(|(p, v)| straight(*p, *v)[k]).collect());
    let base = if on_spot { [mid(0), mid(1)] } else { [0.; 2] };
    // A game moves a body the way it faces: what little is to the side is not a way, but a foot's roll.
    let little = |a: f32, b: f32| if a.abs() < b.abs() * 0.05 { 0. } else { a };
    let base = [little(base[0], base[1]), little(base[1], base[0])];
    let speed = base[0].hypot(base[1]);
    let walks = turns != 0. || speed > 0.25 * scale && gone < speed * c.length() * 0.5;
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
    Ground { feet: tracks, way: if walks { [base[0], base[1], turns] } else { [0.; 3] }, walks, travel }
}

fn middle(mut v: Vec<f32>) -> f32 {
    v.sort_by(f32::total_cmp);
    v.get(v.len() / 2).copied().unwrap_or(0.)
}

/// How far the root turns through a clip, in degrees to its left.
pub fn turned(c: &Clip) -> f32 {
    let yaw = |q: Q| { let v = super::math::turn(q, [0., -1., 0.]); v[0].atan2(-v[1]) };
    (1..c.frames.len()).map(|i| yaw(qmul(c.frames[i][0].r, inv(c.frames[i - 1][0].r)))).sum::<f32>().to_degrees()
}

/// What touches the floor: where, and how fast it goes.
type Touch = (V3, [f32; 2]);

/// How fast the ground turns under a body that goes round a curve on the spot: the one turn about
/// the root that, with one speed, says how all that touches moves. Nothing, unless it says it much
/// better than a speed alone and all through the clip.
fn round_way(touch: &[Touch], frames: usize, scale: f32) -> f32 {
    // A run stands on nothing for half of it.
    if touch.len() * 3 < frames {
        return 0.;
    }
    let mut fit = ([0f64; 2], 0f64);
    let off = |fit: &([f64; 2], f64), (p, v): &Touch| (v[0] as f64 - fit.0[0] + fit.1 * p[1] as f64).hypot(v[1] as f64 - fit.0[1] - fit.1 * p[0] as f64);
    let mut loose = f64::MAX;
    for _ in 0..12 {
        // What does not fit counts little: a foot that lands or slides.
        let w: Vec<f64> = touch.iter().map(|t| if loose == f64::MAX { 1. } else { 1. / (1. + (off(&fit, t) / loose).powi(2)) }).collect();
        let all: f64 = w.iter().sum();
        let mean = |g: &dyn Fn(&Touch) -> f32| touch.iter().zip(&w).map(|(t, w)| g(t) as f64 * w).sum::<f64>() / all;
        let (x, y, u, v) = (mean(&|t| t.0[0]), mean(&|t| t.0[1]), mean(&|t| t.1[0]), mean(&|t| t.1[1]));
        let (mut a, mut b) = (0., 1e-9);
        for ((p, s), w) in touch.iter().zip(&w) {
            let (dx, dy) = (p[0] as f64 - x, p[1] as f64 - y);
            a += w * (dx * (s[1] as f64 - v) - dy * (s[0] as f64 - u));
            b += w * (dx * dx + dy * dy);
        }
        let turns = a / b;
        fit = ([u + turns * y, v - turns * x], turns);
        loose = (middle(touch.iter().map(|t| off(&fit, t) as f32).collect()) as f64).max(0.01 * scale as f64);
    }
    let flat = (middle(touch.iter().map(|t| t.1[0]).collect()) as f64, middle(touch.iter().map(|t| t.1[1]).collect()) as f64);
    let without = middle(touch.iter().map(|t| off(&([flat.0, flat.1], 0.), t) as f32).collect()) as f64;
    let with = middle(touch.iter().map(|t| off(&fit, t) as f32).collect()) as f64;
    if fit.1.abs().to_degrees() > 4. && with * 3. < without && without > 0.02 * scale as f64 { fit.1 as f32 } else { 0. }
}

/// When each foot of a clip stands, in frames, and how fast the ground goes by under it and turns
/// round the root (radians a second).
pub fn stands(f: &Figure, c: &Clip, own: bool) -> (Vec<super::feet::Stand>, [f32; 3]) {
    let rest = globals(&f.joints, &f.rest());
    let c = &*c.travelled();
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

/// Everything measured of one clip. Where bodies fall by their own weight no foot is asked to stand
/// nor a chest to breathe: only what is before and after that is.
pub fn measure(f: &Figure, c: &Clip) -> Motion {
    let Some([from, to]) = c.physics.from else { return measured(f, c) };
    let at = |t: f32| ((t * c.fps).round().max(0.) as usize).min(c.frames.len());
    let part = |a: usize, b: usize| (b >= a + 4).then(|| {
        let cut = |n: usize| c.frames.len().min(n);
        let mut own = Clip { frames: c.frames[cut(a)..cut(b)].to_vec(), morphs: c.morphs.get(a..b).map(<[_]>::to_vec).unwrap_or_default(), looped: false, physics: Default::default(), ..c.clone() };
        own.expects.retain(|_| false);
        let mut m = measured(f, &own);
        // Of less than a stride no one can tell a walk on the spot from a foot that slides.
        if own.length() < 1.2 { m.findings.retain(|f| f.check != "slide") }
        m
    });
    // The numbers of all of it, and the faults of what was made by hand.
    let mut m = measured(f, &Clip { frames: vec![c.frames[0].clone(); 2], morphs: Vec::new(), physics: Default::default(), ..c.clone() });
    m.findings.retain(|f| ["reach", "expect"].contains(&f.check));
    m.seconds = round(c.length(), 100.);
    m.travel = [0, 1, 2].map(|k| round(c.frames[c.frames.len() - 1][0].t[k] - c.frames[0][0].t[k], 100.));
    (m.busiest, m.still, m.root_turns, m.root_goes) = (Vec::new(), Vec::new(), None, None);
    for n in &c.physics.notes { m.findings.push(Finding { check: "physics", severity: Severity::Warning, message: n.clone(), fix: "art_spec(\"physics\")".into(), of: Vec::new(), at: None }) }
    if let Some(p) = part(0, at(from) + 1) {
        m.feet = p.feet;
        m.findings.extend(p.findings.into_iter().filter(|f| !["loop", "reach", "expect"].contains(&f.check)));
    }
    if to < c.length() {
        if let Some(p) = part(at(to), c.frames.len()) {
            // What was so before the blow is said once.
            let said: Vec<String> = m.findings.iter().map(|f| f.message.split(" at ").next().unwrap_or("").to_string()).collect();
            m.findings.extend(p.findings.into_iter().filter(|f| !["loop", "reach", "expect"].contains(&f.check) && !said.iter().any(|s| f.message.starts_with(s.as_str()))).map(|f| Finding { message: format!("counted from {} s, where it gets up: {}", round(to, 100.), f.message), ..f }));
        }
    }
    crate::accept::sort(&mut m.findings);
    m.ok = !m.findings.iter().any(|f| f.severity == Severity::Error);
    m
}

fn measured(f: &Figure, c: &Clip) -> Motion {
    let mut out = Vec::new();
    let mut say = |check: &'static str, severity: Severity, message: String, fix: &str| out.push(Finding { check, severity, message, fix: fix.into(), of: Vec::new(), at: None });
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
        let (check, fix) = if m.starts_with(super::clean::POOR_LOOP) { ("loop", "look at its end in art_film") } else if m.starts_with(super::polish::OUT_OF_STEP) { ("step", "blend two loops whose feet land in the same order, once each: a walk with a run, both cycles=1") } else { ("reach", "lean or move the body toward it, or bring the place nearer") };
        say(check, Warning, m.clone(), fix);
    }

    for m in &c.physics.notes {
        say("physics", Warning, m.clone(), "a hand that carries keeps stiller: key the arm, or say swing=0.3");
    }

    // ---- the feet
    let mut feet_out = Vec::new();
    // One that stays on its spot among things is judged as the game moves it past them.
    let world = c.travelled();
    let gone: Vec<Vec<Trs>> = if matches!(world, std::borrow::Cow::Owned(_)) { world.frames.iter().map(|p| globals(&f.joints, p)).collect() } else { Vec::new() };
    let mut ground = ground(f, &world, &rest, if gone.is_empty() { &frames } else { &gone }, false);
    ground.walks |= !gone.is_empty();
    // A body that rolls or falls stands on nothing.
    for t in &mut ground.feet { t.step.iter_mut().enumerate().filter(|(i, _)| c.is_tossed(*i) || c.is_tossed(i + 1) || c.borne(*i).is_some() || c.borne(i + 1).is_some()).for_each(|(_, s)| *s = None) }
    let (base, walks, travel) = (ground.way, ground.walks, ground.travel);
    let by = [base[0], base[1]];
    for t in &ground.feet {
        if t.low.0 < -0.02 * scale.max(0.5) && c.borne(t.low.1).is_none() {
            say("ground", Error, format!("{} is {:.1} cm under the {} at {} s", f.joints[t.foot].name, -t.low.0 * 100., if c.roam.under.is_some() { "ground" } else { "floor" }, time(t.low.1)), "plant() with no bones keeps every sole on the floor, or lift its path");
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
                // A slow one is as low for three.
                let up = |r: std::ops::RangeInclusive<usize>| high[r].iter().all(|h| *h > 0.004 * scale);
                let edge = from > 0 && i < from + 3 && up(from..=i) || (i + 1..step.len().min(i + 4)).any(|k| step[k].is_none() && up(i..=k - 1));
                let s = if edge { &by } else { s };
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
    if !feet_out.is_empty() && n > 2 && !any_down.iter().any(|d| *d) && !(0..n).all(|i| c.is_tossed(i) || c.borne(i).is_some()) {
        say("ground", Warning, "no foot ever stands on the floor".into(), "right for a jump or a swim; otherwise the body is too high");
    }

    // ---- joints that jump, bend the wrong way, or stretch
    let swings = super::swing::added(f);
    let lames = super::harness::lames(f);
    let mut move_of = vec![0f32; f.joints.len()];
    let mut jumps: Vec<(f32, String, usize)> = Vec::new();
    // A blow's own whip is over in a frame or two.
    let blow = |i: usize| c.events.iter().any(|e| e.name == "hit" && ((i as f32 + 0.5) / c.fps - e.t).abs() < 0.11);
    for (j, joint) in f.joints.iter().enumerate() {
        let arm = ["hand_", "lowerarm_"].iter().any(|n| joint.name.starts_with(n));
        let steps: Vec<f32> = (1..n).map(|i| degrees(qmul(inv(c.frames[i - 1][j].r), c.frames[i][j].r))).collect();
        move_of[j] = steps.iter().sum::<f32>() / c.length().max(1e-3);
        for i in 0..steps.len() {
            // A loop's last frame leads to its first: what moves fast through the seam does not jump there.
            let m = steps.len() as i64;
            let round = [-2, -1, 1, 2].iter().map(|k| i as i64 + k).filter_map(|k| if c.looped { steps.get(k.rem_euclid(m) as usize) } else { usize::try_from(k).ok().and_then(|k| steps.get(k)) }).copied().fold(0f32, f32::max);
            if arm && steps[i] < 115. && blow(i) { continue }
            // One cut out of a loop may begin as a heel comes down: a calf at 13 degrees a frame stops in the next, and was at 10 before it.
            let round = c.before.get(j).filter(|_| i < 2 && !c.looped).map_or(round, |b| round.max(degrees(qmul(inv(b.r), c.frames[0][j].r))));
            if !swings[j] && steps[i] * c.fps / 30. > 12. && steps[i] > round * 3.5 + 2. {
                jumps.push((steps[i], joint.name.clone(), i + 1));
            }
        }
        if !swings[j] && !lames[j] && joint.parent.is_some_and(|p| f.joints[p].parent.is_some()) {
            let long = len(joint.rest.t).max(0.02);
            let off = c.frames.iter().map(|p| (len(p[j].t) - len(joint.rest.t)).abs()).fold(0f32, f32::max);
            // What is put away on the back goes there with its bone, and a lame gives as it slides or on its straps.
            if off > long * 0.12 && off > 0.015 * scale && !c.roam.away.contains(&j) && f.slides.iter().all(|s| s.joint != j) && !f.hung.iter().any(|h| h.gives(j)) {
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
    let named = ["walk", "run", "idle", "loop", "cycle"].iter().any(|k| c.name.to_lowercase().contains(k)) && !["start", "stop", "turn"].iter().any(|k| c.name.to_lowercase().contains(k));
    if (c.looped || named) && seam.0 > 6. {
        say("loop", if c.looped { Error } else { Warning }, format!("its end does not meet its start: {} is {:.0} degrees off", f.joints[seam.1].name, seam.0), "end it with loop()");
    }

    // ---- hands and feet inside the body
    let mut pokes = Vec::new();
    let mut tears = Vec::new();
    if f.mesh.faces() > 0 && n > 0 {
        inside(f, c, scale, &mut say, &time);
        pokes = super::poke::pokes(f, c);
        pokes.retain(|p| p.mm >= 2. * scale.min(1.));
        for p in &pokes {
            say("poke", if p.cm2 - p.edge > 3. * scale * scale && p.mm >= 3. { Error } else { Warning }, format!("{} comes through {} by {} mm at {} s, one sees {} cm2 of it, near {} at ({:.2}, {:.2}, {:.2})", p.through, p.garment, p.mm, p.time, p.cm2, p.bone, p.at[0], p.at[1], p.at[2]), &super::advice::room(super::advice::how(f, &p.garment), &p.garment));
        }
    }

    // ---- cloth that comes apart
    if f.mesh.faces() > 0 && n > 0 {
        tears = super::tear::tears(f, c);
        tears.retain(|t| t.cm2 >= 1.5 * scale * scale);
        for t in &tears {
            // In a fist a glove folds in on itself, and what it shows between the fingers is no hole.
            let small = ["thumb", "index", "middle", "ring", "pinky", "hand", "ball"].iter().any(|s| super::moved::plain(&t.bone).starts_with(s));
            say("torn", if t.cm2 > if small { 25. } else { 6. } * scale * scale { Error } else { Warning }, format!("{} is torn by {} mm at {} s, one sees {} cm2 of it, near {} at ({:.2}, {:.2}, {:.2})", t.garment, t.mm, t.time, t.cm2, t.bone, t.at[0], t.at[1], t.at[2]), &super::advice::torn(super::advice::how(f, &t.garment), !f.driven.is_empty()));
        }
    }

    // ---- hands, knees and the rest against the floor and what is in the clip
    super::touch::wrong(f, &world, &mut say);

    // ---- what one would see watching it: weight, life, what is held, what was asked
    super::sense::all(&super::sense::Seen { f, c, rest: &rest, frames: &frames, walks }, &mut say);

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
    out.iter_mut().filter(|f| f.check == "poke").zip(pokes).for_each(|(f, p)| f.of = vec![p.garment, p.through, p.bone]);
    out.iter_mut().filter(|f| f.check == "torn").zip(tears).for_each(|(f, t)| f.of = vec![t.garment, t.bone]);
    out.extend(super::harness::strays(f, c, &frames, &rest));
    crate::accept::sort(&mut out);
    let ok = !out.iter().any(|f| f.severity == Error);
    Motion {
        clip: c.name.clone(),
        seconds: round(c.length(), 100.),
        fps: c.fps,
        looped: c.looped,
        feet: feet_out,
        travel: travel.map(|x| round(x, 100.)),
        ground_speed: (walks && gone.is_empty()).then(|| round(base[0].hypot(base[1]), 100.)),
        goes: (c.roam.goes != [0.; 3]).then(|| c.roam.goes.map(|x| round(x, 1000.))),
        turn_rate: (base[2] != 0.).then(|| round(-base[2].to_degrees(), 10.)),
        root_turns: Some(turned(c)).filter(|t| t.abs() > 1.).map(|t| round(t, 10.)),
        root_goes: (turned(c).abs() > 1. && len(travel) > 0.01).then(|| round(frames.windows(2).map(|w| { let d = sub(w[1][0].t, w[0][0].t); d[0].hypot(d[1]) }).sum(), 100.)),
        did: c.did.clone(),
        busiest: busy,
        still,
        ok,
        findings: out,
    }
}

/// How much of all round a point a skin covers, 1 inside a closed one and 0 outside: right for one
/// with holes too (its winding number).
pub(crate) fn around(tris: &[[V3; 3]], p: V3) -> f32 {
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
    let hands: Vec<usize> = (0..f.joints.len()).filter(|&j| is(j, &["hand", "wrist"]) && !is(j, &["ik", "attach", "socket", "half"]) && f.joints[j].parent.is_some_and(|p| !is(p, &["hand", "wrist"]))).collect();
    let trunk: Vec<bool> = (0..f.joints.len()).map(|j| is(j, &["pelvis", "hips", "spine", "chest", "neck", "head", "thigh", "upleg", "torso"])).collect();
    if hands.is_empty() || !trunk.contains(&true) {
        return;
    }
    let owner: Vec<usize> = f.skin.iter().map(|h| h[0].0 as usize).collect();
    // Armour by its outer side alone: the skin under it is left out.
    let plate = f.mesh.u32s("plate");
    let faces: Vec<[u32; 3]> = (0..f.mesh.faces()).filter(|t| plate.is_none_or(|p| p[*t] != u32::MAX)).map(|t| { let v = f.mesh.face_verts(t); [v[0], v[1], v[2]] }).filter(|t| t.iter().all(|v| trunk[owner[*v as usize]])).collect();
    if faces.len() < 50 {
        return;
    }
    // Each hand's points looked at, the same at every time.
    let pts: Vec<Vec<usize>> = hands.iter().map(|&h| {
        let all: Vec<usize> = (0..f.mesh.positions.len()).filter(|&v| owner[v] == h).collect();
        let step = all.len().div_ceil(60).max(1);
        all.into_iter().step_by(step).collect()
    }).collect();
    // How deep inside the trunk each hand goes, at one pose: the farthest of its points from the
    // trunk's skin that the trunk is all round, of those `counts` lets count. The trunk is made
    // into a tree once for both hands, and the costly all-round test is asked of the farthest first.
    let depth = |at: &[V3], counts: &dyn Fn(usize, f32) -> bool| -> Vec<f32> {
        let tree = Bvh::new(faces.iter().map(|t| t.map(|v| at[v as usize])).collect());
        pts.iter().enumerate().map(|(k, pts)| {
            let mut near: Vec<(f32, usize)> = pts.iter().filter_map(|&v| tree.nearest(at[v], 0.25 * scale).map(|(d, ..)| (d, v))).filter(|&(d, _)| d > 0. && counts(k, d)).collect();
            near.sort_by(|a, b| b.0.total_cmp(&a.0));
            // The trunk is open where arms and shins leave it, so the way its nearest face looks
            // says nothing there: a point is inside when the trunk is all round it.
            near.into_iter().find(|&(_, v)| around(tree.triangles(), at[v]) > 0.5).map_or(0., |(d, _)| d)
        }).collect()
    };
    let still = f.mesh.positions.to_vec();
    let base: Vec<f32> = depth(&still, &|_, _| true);
    let step = c.frames.len().div_ceil(16).max(1);
    let mut worst = vec![(0f32, 0usize); hands.len()];
    for i in (0..c.frames.len()).step_by(step) {
        let at = f.posed(&c.frames[i], &[]);
        // Only what is past both the deepest yet and what is said counts: below that it changes nothing.
        let past: Vec<f32> = worst.iter().map(|w| w.0.max(0.02 * scale)).collect();
        for (k, d) in depth(&at, &|k, d| d - base[k] > past[k]).into_iter().enumerate() {
            let d = d - base[k];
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

/// A place on a figure: a bone's name, `bone+x,y,z` for a place that far from it at rest and turned with it, or `bone^x,y,z` for one
/// that far from it in the world's axes, however it is turned.
pub fn place(f: &Figure, g: &[Trs], rest: &[Trs], what: &str) -> Result<V3, String> {
    if let Some((on, off)) = what.split_once('^') { return Ok(relay_mesh::math::add(place(f, g, rest, on)?, super::upright(off).ok_or_else(|| format!("{what}: after ^ go three numbers, in metres"))?)) }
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

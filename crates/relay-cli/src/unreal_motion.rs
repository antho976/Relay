//! What a film's joints say (`joints.json`, written by `unreal_py/film_record.py` in the running
//! game): what an agent would see if it watched, said in numbers so it need not. A hand in a glass,
//! a foot that slides, a cup that goes into the table. Each is one line with its second, its frame,
//! the body part, how far off it is and the way out, the most visible first.
//!
//! The words are relay-art's (`rig/sense.rs`) where they mean the same. How thick a body is, the
//! film does not know: a joint is taken as thick as that of a grown person.

use anyhow::{ensure, Context, Result};
use serde::Deserialize;
use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, HashMap};
use std::path::Path;

pub type V3 = [f32; 3];
type Quat = [f32; 4];
/// frame, thing, cm over what lies under it, that, and where it is.
type Loose = (usize, String, f32, String, f32, f32, f32);

/// Lines an answer holds; the rest are in `findings.json` beside the film.
const SHOWN: usize = 24;
/// An error smaller than this in the picture is nobody's to see.
pub const SEEN_PX: f32 = 1.5;

#[derive(Deserialize)]
pub struct Film {
    pub fps: f32,
    #[serde(default)]
    pub from: f32,
    pub size: [f32; 2],
    #[serde(default)]
    pub shots: Vec<[usize; 2]>,
    /// x y z pitch yaw roll fov, a frame each.
    pub camera: Vec<[f32; 7]>,
    pub people: BTreeMap<String, Person>,
    #[serde(default)]
    pub through: Vec<Touch>,
    #[serde(default)]
    pub things: Vec<String>,
    #[serde(default)]
    pub loose: Vec<Loose>,
    /// What the recorder did not look at, and why.
    #[serde(default)]
    pub unchecked: Vec<String>,
    /// The bodies that `people` left out: not missing from the film, not filmed.
    #[serde(default)]
    pub passed_over: Vec<String>,
}

#[derive(Deserialize)]
pub struct Person {
    pub class: String,
    pub bones: Vec<String>,
    pub parent: HashMap<String, Option<String>>,
    pub from: usize,
    pub at: Vec<Vec<V3>>,
    pub turn: Vec<Vec<Quat>>,
    pub screen: Vec<Vec<Option<[f32; 2]>>>,
    #[serde(default)]
    pub face: BTreeMap<String, Vec<f32>>,
    /// Over what lies under it: cm and the thing's number.
    #[serde(default)]
    gap: BTreeMap<String, Vec<Option<(f32, usize)>>>,
    /// Each foot's height over the floor it was made to stand on.
    #[serde(default)]
    sole: BTreeMap<String, f32>,
    #[serde(default)]
    pub items: BTreeMap<String, Item>,
    /// The skeletal mesh assets it is made of: the body, its clothes, its face.
    #[serde(default)]
    pub meshes: Vec<String>,
}

/// What a hand holds: attached to it, or moving with it whoever moves it.
#[derive(Deserialize)]
pub struct Item {
    bone: String,
    /// Every hand on it; films before 2026-12-22 name one.
    #[serde(default)]
    hands: Vec<String>,
    thick: f32,
    ends: Vec<Option<[f32; 6]>>,
}

impl Item {
    pub fn hands(&self) -> Vec<&str> {
        if self.hands.is_empty() { vec![&self.bone] } else { self.hands.iter().map(String::as_str).collect() }
    }

    /// The two ends of its long side in a frame of the person, while it is held.
    pub fn line(&self, k: usize) -> Option<(V3, V3)> {
        self.ends.get(k).copied().flatten().map(|e| ([e[0], e[1], e[2]], [e[3], e[4], e[5]]))
    }

    /// The frames of the person in which it is held, in runs.
    pub fn held(&self) -> Vec<(usize, usize)> {
        runs(self.ends.iter().map(Option::is_some), 1, 1)
    }
}

/// frame, person, bone, thing, cm under its surface, and the way out (films before 2026-12-21 have none).
#[derive(Deserialize)]
#[serde(untagged)]
pub enum Touch {
    Out(usize, String, String, String, f32, f32, f32, f32),
    Old(usize, String, String, String, f32),
}

impl Film {
    pub fn read(folder: &Path) -> Result<Film> {
        let path = folder.join("joints.json");
        let raw = std::fs::read(&path).with_context(|| format!("reading {}", path.display()))?;
        let film: Film = serde_json::from_slice(&raw).with_context(|| format!("{} is not what ue_film writes", path.display()))?;
        ensure!(film.fps > 0.0, "{} has no frames a second", path.display());
        Ok(film)
    }

    /// The second of the game a frame is of, as `from_s` counts.
    pub fn second(&self, frame: usize) -> f32 {
        self.from + frame as f32 / self.fps
    }

    fn shot(&self, frame: usize) -> usize {
        self.shots.iter().position(|s| (s[0]..=s[1]).contains(&frame)).map_or(0, |n| n + 1)
    }

    /// How many pixels a centimetre at this place takes in that frame.
    pub fn px_per_cm(&self, frame: usize, at: V3) -> f32 {
        let Some(c) = self.camera.get(frame) else { return 0.0 };
        let away = len(sub(at, [c[0], c[1], c[2]])).max(10.0);
        self.size[0] / (2.0 * away * (c[6].to_radians() / 2.0).tan().max(0.01))
    }

    /// Where a place is in the picture of a frame, in pixels; none behind the camera. A joint has
    /// what the engine itself said (`screen`).
    pub fn project(&self, frame: usize, at: V3) -> Option<[f32; 2]> {
        let c = self.camera.get(frame)?;
        let ((sp, cp), (sy, cy), (sr, cr)) = (c[3].to_radians().sin_cos(), c[4].to_radians().sin_cos(), c[5].to_radians().sin_cos());
        let d = sub(at, [c[0], c[1], c[2]]);
        let away = dot(d, [cp * cy, cp * sy, sp]);
        let (x, y) = (dot(d, [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp]), dot(d, [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]));
        let k = self.size[0] / (2.0 * (c[6].to_radians() / 2.0).tan().max(0.01));
        (away > 1.0).then(|| [self.size[0] / 2.0 + k * x / away, self.size[1] / 2.0 - k * y / away])
    }
}

pub fn sub(a: V3, b: V3) -> V3 { [a[0] - b[0], a[1] - b[1], a[2] - b[2]] }
fn add(a: V3, b: V3) -> V3 { [a[0] + b[0], a[1] + b[1], a[2] + b[2]] }
fn mul(a: V3, k: f32) -> V3 { a.map(|x| x * k) }
fn dot(a: V3, b: V3) -> f32 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
fn cross(a: V3, b: V3) -> V3 { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }
pub fn len(a: V3) -> f32 { dot(a, a).sqrt() }
fn unit(a: V3) -> V3 { let l = len(a); if l < 1e-6 { [0.0; 3] } else { mul(a, 1.0 / l) } }

/// Degrees between two turns. By the distance of the two and not by their product: written with five
/// digits, equal turns had a product that read as half a degree, and nobody ever stood still.
pub fn angle(a: Quat, b: Quat) -> f32 {
    let norm = |q: Quat| { let l = q.iter().map(|x| x * x).sum::<f32>().sqrt().max(1e-9); q.map(|x| x / l) };
    let (a, b) = (norm(a), norm(b));
    let far = |s: f32| a.iter().zip(b).map(|(x, y)| (x - s * y).powi(2)).sum::<f32>().sqrt();
    (4.0 * (far(1.0).min(far(-1.0)) / 2.0).min(1.0).asin()).to_degrees()
}

/// A joint's turn as its parent sees it.
fn in_parent(p: Quat, c: Quat) -> Quat {
    let ([x, y, z, w], [a, b, d, e]) = ([-p[0], -p[1], -p[2], p[3]], c);
    [w * a + x * e + y * d - z * b, w * b - x * d + y * e + z * a, w * d + x * b - y * a + z * e, w * e - x * a - y * b - z * d]
}

/// The nearest two points of two lines are this far apart.
fn between(a: (V3, V3), b: (V3, V3)) -> f32 {
    let (d1, d2, r) = (sub(a.1, a.0), sub(b.1, b.0), sub(a.0, b.0));
    let (aa, ee, f) = (dot(d1, d1).max(1e-9), dot(d2, d2).max(1e-9), dot(d2, r));
    let (c, bb) = (dot(d1, r), dot(d1, d2));
    let denom = aa * ee - bb * bb;
    let mut s = if denom > 1e-6 { ((bb * f - c * ee) / denom).clamp(0.0, 1.0) } else { 0.0 };
    let t = ((bb * s + f) / ee).clamp(0.0, 1.0);
    s = ((bb * t - c) / aa).clamp(0.0, 1.0);
    len(sub(add(a.0, mul(d1, s)), add(b.0, mul(d2, t))))
}

fn median(mut v: Vec<f32>) -> f32 {
    v.sort_by(f32::total_cmp);
    v.get(v.len() / 2).copied().unwrap_or(0.0)
}

// ------------------------------------------------------------------ what a bone is

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Limb { Hand, Foot, Arm, Leg, Head, Trunk }

const FINGERS: [&str; 5] = ["thumb", "index", "middle", "ring", "pinky"];

pub fn finger(bone: &str) -> bool {
    let b = bone.to_ascii_lowercase();
    // A MetaHuman's toes are called `indextoe_01_l`.
    !b.contains("toe") && FINGERS.iter().any(|f| b.contains(f))
}

pub fn limb(bone: &str) -> Limb {
    let b = bone.to_ascii_lowercase();
    let has = |names: &[&str]| names.iter().any(|n| b.contains(n));
    if finger(bone) || has(&["hand"]) { Limb::Hand }
    else if has(&["foot", "ball", "toe"]) { Limb::Foot }
    else if has(&["arm", "clavicle", "shoulder"]) { Limb::Arm }
    else if has(&["thigh", "calf", "leg"]) { Limb::Leg }
    else if has(&["head", "neck"]) { Limb::Head }
    else { Limb::Trunk }
}

/// 'l', 'r', or a space for the middle.
pub fn side(bone: &str) -> char {
    let b = bone.to_ascii_lowercase();
    for (whole, one, c) in [("left", 'l', 'l'), ("right", 'r', 'r')] {
        if b.contains(whole) || b.split(['_', '.', '-', ' ']).any(|w| w.len() == 1 && w.starts_with(one)) {
            return c;
        }
    }
    ' '
}

pub fn part_name(limb: Limb, side: char) -> String {
    let what = match limb { Limb::Hand => "hand", Limb::Foot => "foot", Limb::Arm => "arm", Limb::Leg => "leg", Limb::Head => "head", Limb::Trunk => "body" };
    match side { 'l' => format!("left {what}"), 'r' => format!("right {what}"), _ => what.into() }
}

/// Half as thick as a grown person is at this joint.
fn thick(bone: &str) -> f32 {
    match limb(bone) { Limb::Hand if finger(bone) => 0.8, Limb::Hand => 1.5, Limb::Foot => 2.5, Limb::Arm => 4.0, Limb::Leg => 6.0, Limb::Head => 7.0, Limb::Trunk => 11.0 }
}

impl Person {
    pub fn frames(&self) -> usize { self.at.len() }

    pub fn index(&self, bone: &str) -> Option<usize> { self.bones.iter().position(|b| b == bone) }

    fn up(&self, bone: &str) -> Option<usize> { self.index(self.parent.get(bone)?.as_deref()?) }

    /// The joint a limb ends on, by side: the hand itself and not a finger.
    pub fn joint(&self, limb_: Limb, side_: char) -> Option<usize> {
        self.bones.iter().position(|b| limb(b) == limb_ && side(b) == side_ && !finger(b) && !b.to_ascii_lowercase().contains("ball") && !b.to_ascii_lowercase().contains("toe"))
    }

    /// The way it faces and its right, flat on the floor.
    fn facing(&self, k: usize) -> Option<(V3, V3)> {
        let (l, r) = (self.joint(Limb::Leg, 'l')?, self.joint(Limb::Leg, 'r')?);
        let mut right = sub(self.at[k][r], self.at[k][l]);
        right[2] = 0.0;
        let right = unit(right);
        // Unreal is left-handed: right x up is forward.
        (len(right) > 0.5).then(|| (cross(right, [0.0, 0.0, 1.0]), right))
    }

    pub fn on_screen(&self, k: usize, i: usize) -> bool {
        self.screen.get(k).and_then(|s| s[i]).is_some_and(|p| p.iter().all(|x| (0.0..=1.0).contains(x)))
    }

    /// cm a second of a joint, evened out over five frames.
    fn speed(&self, i: usize, fps: f32) -> Vec<f32> {
        let v: Vec<f32> = (0..self.frames()).map(|k| if k == 0 { 0.0 } else { len(sub(self.at[k][i], self.at[k - 1][i])) * fps }).collect();
        smooth(&v)
    }
}

pub fn smooth(v: &[f32]) -> Vec<f32> {
    (0..v.len()).map(|i| { let w = &v[i.saturating_sub(2)..(i + 3).min(v.len())]; w.iter().sum::<f32>() / w.len() as f32 }).collect()
}

/// Frames in a row for which something holds, with gaps of up to `gap` frames, at least `least` long.
pub fn runs(on: impl Iterator<Item = bool>, gap: usize, least: usize) -> Vec<(usize, usize)> {
    let mut out: Vec<(usize, usize)> = Vec::new();
    for (k, on) in on.enumerate() {
        if on {
            match out.last_mut() { Some(last) if k - last.1 <= gap + 1 => last.1 = k, _ => out.push((k, k)) }
        }
    }
    out.retain(|(a, b)| b - a + 1 >= least);
    out
}

// ------------------------------------------------------------------ a finding

#[derive(Clone)]
pub struct Finding {
    pub kind: &'static str,
    pub who: String,
    pub part: String,
    pub thing: String,
    /// Its first and last frame, and the worst.
    pub from: usize,
    pub to: usize,
    pub at: usize,
    /// How far off, in what the words say (cm, degrees or seconds).
    pub off: f32,
    pub words: String,
    /// How many pixels off in the picture at its worst; 0 when the camera does not see it.
    pub px: f32,
}

fn fix(kind: &str) -> &'static str {
    match kind {
        "clip" => "move the hand or foot the way out by that much, eased over 8 to 15 frames, or move the thing",
        "held" => "move or turn the hand that holds it; if it goes in for the whole hold, the socket is wrong",
        "floats" => "lower it by that much; when hands and feet both hover, the whole body stands too high: capsule, chair or mesh offset",
        "fingertips" => "lower the wrist to about 3.5 cm over the surface and let the fingers lie, bent a little more toward the little finger",
        "ground" => "lift it by that much, or put the body higher",
        "slide" => "hold the foot at one place while it is down (foot IK or the clip), or match the body's speed to the step",
        "jump" => "a cut or blend inside a shot: blend longer, or start the clip on the cut",
        "lifeless" => "add breath and a shift of weight, or take a livelier take",
        "face" => "held: new = value - 0.8 * its average over the line; a smile: let cheeks and lower lids follow at half its height; eyes: 17 blinks a minute, 26 while talking",
        "locked" => "bend the elbow 10 degrees or more: move the hand nearer or the shoulder forward",
        _ => "",
    }
}

struct Judge<'a> {
    film: &'a Film,
    all: Vec<Finding>,
}

impl Judge<'_> {
    fn frames(&self, seconds: f32) -> usize { ((seconds * self.film.fps).round() as usize).max(1) }

    /// `off` cm at joint `i` in frame `k` of the person, as pixels.
    fn px(&self, p: &Person, k: usize, i: usize, cm: f32) -> f32 {
        if p.on_screen(k, i) { cm * self.film.px_per_cm(k + p.from, p.at[k][i]) } else { 0.0 }
    }

    #[allow(clippy::too_many_arguments)]
    fn say(&mut self, kind: &'static str, who: &str, p: &Person, part: String, thing: &str, (a, b): (usize, usize), at: usize, off: f32, words: String, px: f32) {
        self.all.push(Finding { kind, who: who.into(), part, thing: thing.into(), from: a + p.from, to: b + p.from, at: at + p.from, off, words, px });
    }

    /// Hands, feet and held things that go through something.
    fn through(&mut self) {
        // By whom, what of theirs, and what it goes through: in each frame, the joint deepest in.
        type Deepest<'a> = BTreeMap<usize, (f32, &'a str, V3)>;
        let mut by: BTreeMap<(&str, String, &str), Deepest> = BTreeMap::new();
        for touch in &self.film.through {
            let (frame, who, bone, thing, deep, out) = match touch {
                Touch::Out(f, w, b, t, d, x, y, z) => (*f, w, b, t, *d, [*x, *y, *z]),
                Touch::Old(f, w, b, t, d) => (*f, w, b, t, *d, [0.0; 3]),
            };
            let part = if bone.starts_with("item:") { bone.clone() } else { part_name(limb(bone), side(bone)) };
            let deep = deep + if bone.starts_with("item:") { 0.0 } else { thick(bone) };
            let worst = by.entry((who.as_str(), part, thing.as_str())).or_default().entry(frame).or_insert((deep, bone, out));
            if deep > worst.0 { *worst = (deep, bone, out); }
        }
        for ((who, part, thing), frames) in by {
            let Some(p) = self.film.people.get(who) else { continue };
            let last = frames.keys().last().map_or(0, |k| k + 1);
            for (a, b) in runs((0..last).map(|k| frames.contains_key(&k)), self.frames(0.1), 1) {
                let (&at, &(deep, bone, out)) = frames.range(a..=b).max_by(|x, y| x.1.0.total_cmp(&y.1.0)).expect("a run has frames");
                let Some(k) = at.checked_sub(p.from).filter(|k| *k < p.frames()) else { continue };
                let way = way_out(p, k, out);
                let span = (a.saturating_sub(p.from), b.saturating_sub(p.from));
                if let Some(item) = bone.strip_prefix("item:") {
                    if deep < 1.0 { continue }
                    let hand = p.items.get(item).and_then(|i| p.index(&i.bone)).unwrap_or(0);
                    let px = self.px(p, k, hand, deep);
                    self.say("held", who, p, part_name(limb(&p.bones[hand]), side(&p.bones[hand])), thing, span, k, deep, format!("{item} goes {deep:.1} cm into {thing}{way}"), px);
                    continue;
                }
                let i = p.index(bone).unwrap_or(0);
                let px = self.px(p, k, i, deep);
                let kind = if limb(bone) == Limb::Foot && out[2] > 0.7 { "ground" } else { "clip" };
                let which = if finger(bone) { format!("({bone}) ") } else { String::new() };
                self.say(kind, who, p, part.clone(), thing, span, k, deep, format!("{which}{deep:.1} cm into {thing}{way}"), px);
            }
        }
    }

    /// What a hand holds against the holder's own body, and whether it hangs in the hand at all.
    fn held(&mut self, who: &str, p: &Person) {
        let body: Vec<(usize, usize)> = (0..p.bones.len()).filter(|&i| matches!(limb(&p.bones[i]), Limb::Leg | Limb::Trunk | Limb::Head)).filter_map(|i| p.up(&p.bones[i]).filter(|&u| p.up(&p.bones[u]).is_some()).map(|u| (u, i))).collect();
        for (name, item) in &p.items {
            let Some(hand) = p.index(&item.bone) else { continue };
            let near: Vec<usize> = (0..p.bones.len()).filter(|&i| limb(&p.bones[i]) == Limb::Hand && side(&p.bones[i]) == side(&item.bone)).collect();
            let line = |k: usize| item.line(k);
            let into: Vec<(f32, usize)> = (0..p.frames()).map(|k| line(k).map_or((0.0, 0), |l| {
                body.iter().map(|&(u, i)| (thick(&p.bones[i]).min(thick(&p.bones[u])) + item.thick.min(3.0) - between(l, (p.at[k][u], p.at[k][i])), i)).fold((0.0, 0), |a, b| if b.0 > a.0 { b } else { a })
            })).collect();
            for (a, b) in runs(into.iter().map(|d| d.0 > 2.0), 3, 2) {
                let at = (a..=b).max_by(|&x, &y| into[x].0.total_cmp(&into[y].0)).unwrap_or(a);
                let (deep, near) = into[at];
                let px = self.px(p, at, hand, deep);
                self.say("held", who, p, part_name(Limb::Hand, side(&item.bone)), &p.bones[near], (a, b), at, deep, format!("{name} goes about {deep:.0} cm into the body near {}", p.bones[near]), px);
            }
            let off: Vec<f32> = (0..p.frames()).map(|k| line(k).map_or(0.0, |l| near.iter().map(|&i| between(l, (p.at[k][i], p.at[k][i]))).fold(f32::MAX, f32::min) - item.thick)).collect();
            for (a, b) in runs(off.iter().map(|d| *d > 4.0), 3, self.frames(0.2)) {
                let at = (a..=b).max_by(|&x, &y| off[x].total_cmp(&off[y])).unwrap_or(a);
                let px = self.px(p, at, hand, off[at]);
                self.say("floats", who, p, part_name(Limb::Hand, side(&item.bone)), name, (a, b), at, off[at], format!("{name} hangs {:.1} cm off the hand that holds it", off[at]), px);
            }
        }
    }

    /// Hands that rest: on their fingertips, or over the table and not on it.
    fn resting(&mut self, who: &str, p: &Person) {
        for s in ['l', 'r'] {
            let Some(hand) = p.joint(Limb::Hand, s) else { continue };
            // A hand that holds something rests as that thing does.
            let holds = |k: usize| p.items.values().any(|i| i.line(k).is_some() && i.hands().iter().any(|h| side(h) == s));
            let (Some(first), Some(last)) = (knuckle(p, "index", s), knuckle(p, "pinky", s).or(knuckle(p, "middle", s))) else { continue };
            let gaps: Vec<&Vec<Option<(f32, usize)>>> = p.gap.iter().filter(|(b, _)| finger(b) && side(b) == s && !b.to_ascii_lowercase().contains("thumb")).map(|(_, g)| g).collect();
            let Some(wrist) = p.gap.get(&p.bones[hand]) else { continue };
            let speed = p.speed(hand, self.film.fps);
            // cm: the wrist over what is under it, the lowest fingertip over the same, and what it is.
            let rest: Vec<Option<(f32, f32, usize)>> = (0..p.frames()).map(|k| {
                if holds(k) { return None }
                let (w, on) = wrist.get(k).copied().flatten()?;
                let tip = gaps.iter().filter_map(|g| g.get(k).copied().flatten()).filter(|g| g.1 == on).map(|g| g.0).fold(f32::MAX, f32::min);
                let palm = unit(cross(sub(p.at[k][first], p.at[k][hand]), sub(p.at[k][last], p.at[k][hand])));
                // Palm down or up: a hand round a glass stands on its edge.
                (speed[k] < 6.0 && tip < 15.0 && palm[2].abs() > 0.6).then_some((w, tip, on))
            }).collect();
            for (a, b) in runs(rest.iter().map(|r| r.is_some()), 2, self.frames(0.5)) {
                let held: Vec<(f32, f32, usize)> = rest[a..=b].iter().flatten().copied().collect();
                let (w, tip) = (median(held.iter().map(|h| h.0).collect()), median(held.iter().map(|h| h.1).collect()));
                let (at, thing) = ((a + b) / 2, self.film.things.get(held[held.len() / 2].2).map_or("?", String::as_str));
                let part = part_name(Limb::Hand, s);
                if tip < 1.4 && w > 6.0 {
                    let px = self.px(p, at, hand, w - 3.5);
                    self.say("fingertips", who, p, part, thing, (a, b), at, w - 3.5, format!("stands on its fingertips on {thing}: the wrist is {w:.1} cm over it"), px);
                } else {
                    let over = (tip - 0.8).min(w - 3.3);
                    if (1.0..10.0).contains(&over) {
                        let px = self.px(p, at, hand, over);
                        self.say("floats", who, p, part, thing, (a, b), at, over, format!("rests {over:.1} cm over {thing} and not on it"), px);
                    }
                }
            }
        }
    }

    /// Feet: how far a standing one slides, hangs over the floor or stands in it.
    fn feet(&mut self, who: &str, p: &Person) {
        for (bone, gap) in &p.gap {
            let (Some(i), Some(&sole)) = (p.index(bone), p.sole.get(bone)) else { continue };
            if limb(bone) != Limb::Foot { continue }
            let part = part_name(Limb::Foot, side(bone));
            let over = |k: usize| gap.get(k).copied().flatten().map(|g| g.0 - sole);
            let speed = p.speed(i, self.film.fps);
            // Standing where it stands: over the floor, or in it.
            let still = |k: usize| speed[k] < 5.0 && over(k).is_some_and(|o| !(-1.0..=0.8).contains(&o) && (-8.0..8.0).contains(&o));
            for (a, b) in runs((0..p.frames()).map(still), 2, self.frames(0.4)) {
                let off = median((a..=b).filter_map(over).collect());
                let at = (a + b) / 2;
                let thing = gap[at].and_then(|g| self.film.things.get(g.1)).map_or("the floor", String::as_str);
                let px = self.px(p, at, i, off.abs());
                if off > 0.0 {
                    self.say("floats", who, p, part.clone(), thing, (a, b), at, off, format!("stands {off:.1} cm over {thing}"), px);
                } else {
                    self.say("ground", who, p, part.clone(), thing, (a, b), at, -off, format!("stands {:.1} cm under {thing}", -off), px);
                }
            }
            // On the floor and not lifting: it should stay. How high "on the floor" is, is this film's own.
            let low = { let mut v: Vec<f32> = (0..p.frames()).filter_map(over).collect(); v.sort_by(f32::total_cmp); v.get(v.len() / 10).copied().unwrap_or(0.0).clamp(-3.0, 6.0) };
            let down = |k: usize| over(k).is_some_and(|o| o < low + 1.0) && (k == 0 || (p.at[k][i][2] - p.at[k - 1][i][2]).abs() * self.film.fps < 12.0);
            for (a, b) in runs((0..p.frames()).map(down), 0, self.frames(0.13).max(4)) {
                // Its first and last frame still roll.
                let (a, b) = (a + usize::from(a > 0), b - usize::from(b + 1 < p.frames()));
                let way = |k: usize| { let d = sub(p.at[k][i], p.at[a][i]); (d[0] * d[0] + d[1] * d[1]).sqrt() };
                let at = (a..=b).fold(a, |m, k| if way(k) > way(m) + 0.05 { k } else { m });
                // From the last frame it had not yet moved in.
                let begins = (a..at).rev().find(|&k| way(k) < 0.3).unwrap_or(a);
                if way(at) > 2.0 {
                    let px = self.px(p, at, i, way(at));
                    self.say("slide", who, p, part.clone(), "", (begins, at), at, way(at), format!("slides {:.1} cm while it is down", way(at)), px);
                }
            }
        }
    }

    /// Arms held straight, bodies that stand still, joints that jump.
    fn motion(&mut self, who: &str, p: &Person) -> f32 {
        let fps = self.film.fps;
        for s in ['l', 'r'] {
            let Some(hand) = p.joint(Limb::Hand, s) else { continue };
            let Some(elbow) = p.up(&p.bones[hand]) else { continue };
            let Some(shoulder) = p.up(&p.bones[elbow]) else { continue };
            let bend = |k: usize| { let (a, b) = (unit(sub(p.at[k][elbow], p.at[k][shoulder])), unit(sub(p.at[k][hand], p.at[k][elbow]))); dot(a, b).clamp(-1.0, 1.0).acos().to_degrees() };
            for (a, b) in runs((0..p.frames()).map(|k| bend(k) < 3.0), 2, self.frames(0.5)) {
                let at = (a + b) / 2;
                let px = self.px(p, at, elbow, 3.0);
                self.say("locked", who, p, part_name(Limb::Arm, s), "", (a, b), at, (b - a + 1) as f32 / fps, "is held out straight, without a bend at the elbow".into(), px);
            }
        }
        let body: Vec<usize> = (0..p.bones.len()).filter(|&i| !finger(&p.bones[i]) && !p.bones[i].to_ascii_lowercase().starts_with("ball")).collect();
        let step: Vec<Vec<f32>> = body.iter().map(|&i| {
            let up = p.up(&p.bones[i]);
            let local: Vec<Quat> = p.turn.iter().map(|t| up.map_or(t[i], |u| in_parent(t[u], t[i]))).collect();
            local.windows(2).map(|w| angle(w[0], w[1])).collect()
        }).collect();
        let cuts: Vec<usize> = self.film.shots.iter().map(|s| s[0]).collect();
        for (s, &i) in step.iter().zip(&body) {
            for k in 0..s.len() {
                let beside = [k.checked_sub(1), Some(k + 1)].into_iter().flatten().filter_map(|j| s.get(j)).copied().fold(0.0, f32::max);
                if s[k] > 10.0 && s[k] > 4.0 * beside && !cuts.contains(&(k + 1 + p.from)) {
                    // What hangs on the joint moves by as much as a hand's length is turned.
                    let px = self.px(p, k + 1, i, 20.0 * s[k].to_radians().min(1.0));
                    self.say("jump", who, p, p.bones[i].clone(), "", (k + 1, k + 1), k + 1, s[k], format!("turns {:.0} degrees in one frame", s[k]), px);
                }
            }
        }
        let mut still = (0usize, 0usize);
        for shot in &self.film.shots {
            let (a, b) = (shot[0].saturating_sub(p.from), (shot[1] + 1).saturating_sub(p.from).min(p.frames()));
            if (b.saturating_sub(a) as f32) < fps / 2.0 { continue }
            let speed: Vec<Vec<f32>> = step.iter().map(|s| smooth(&s[a..b - 1].iter().map(|v| v * fps).collect::<Vec<_>>())).collect();
            still.0 += speed.iter().flatten().filter(|v| **v < 1.5).count();
            still.1 += speed.iter().map(Vec::len).sum::<usize>();
            let whole = |k: usize| speed.iter().map(|s| s[k]).sum::<f32>() / speed.len().max(1) as f32;
            for (x, y) in runs((0..b - 1 - a).map(|k| whole(k) < 2.0), 0, self.frames(1.0) + 1) {
                let (x, y) = (x + a, y + a);
                let seen = (x..=y).filter(|&k| body.iter().any(|&i| p.on_screen(k, i))).count() * 2 > y - x;
                let long = (y - x + 1) as f32 / fps;
                self.say("lifeless", who, p, "whole body".into(), "", (x, y), x, long, format!("stands still for {long:.1} s"), if seen { 8.0 * long } else { 0.0 });
            }
        }
        100.0 * still.0 as f32 / still.1.max(1) as f32
    }

    /// The face over each spoken line: what it wears like a mask, a smile the eyes don't know of, a stare.
    fn face(&mut self, who: &str, p: &Person) {
        let Some(head) = p.joint(Limb::Head, ' ').and_then(|_| p.bones.iter().position(|b| b.to_ascii_lowercase().contains("head"))) else { return };
        let said = lines_said(p, self.film.fps).into_iter().map(|(a, b)| (a, b, held_or_wide(p, a, b)));
        let smiled = runs((0..p.frames()).map(|k| p.face.iter().any(|(n, v)| has(&plain(n), &SMILE) && v.get(k).is_some_and(|x| *x > 0.3))), 3, self.frames(0.3)).into_iter().map(|(a, b)| (a, b, smile(p, a, b)));
        for (a, b, faults) in said.chain(smiled).collect::<Vec<_>>() {
            for (words, off) in faults {
                let at = (a..=b).find(|&k| p.on_screen(k, head)).unwrap_or(a);
                let px = self.px(p, at, head, 3.0 * off);
                self.say("face", who, p, "face".into(), "", (a, b), at, off, words, px);
            }
        }
        // A shut eye is found on its own curve.
        let blink: Vec<&Vec<f32>> = p.face.iter().filter(|(n, _)| plain(n).contains("eyeblink")).map(|(_, v)| v).collect();
        if blink.is_empty() { return }
        let open = |k: usize| blink.iter().all(|v| v.get(k).is_none_or(|x| *x < 0.5)) && p.on_screen(k, head);
        let long = runs((0..p.frames()).map(open), 0, self.frames(9.0));
        for (a, b) in long {
            let s = (b - a + 1) as f32 / self.film.fps;
            let px = self.px(p, a, head, 1.0);
            self.say("face", who, p, "eyes".into(), "", (a, b), a, s, format!("do not blink for {s:.0} s"), px);
        }
    }

    /// Small things near people that hang over what they should stand on.
    fn loose(&mut self) {
        let mut by: BTreeMap<&str, Vec<&Loose>> = BTreeMap::new();
        self.film.loose.iter().for_each(|l| by.entry(&l.1).or_default().push(l));
        for (name, seen) in by {
            // One that moves is on its way somewhere.
            let still = |l: &&&Loose| seen.iter().any(|o| o.0 != l.0 && len(sub([o.4, o.5, o.6], [l.4, l.5, l.6])) < 0.2) || seen.len() == 1;
            let hangs: Vec<_> = seen.iter().filter(still).filter(|l| (0.6..8.0).contains(&l.2)).collect();
            let Some(worst) = hangs.iter().max_by(|a, b| a.2.total_cmp(&b.2)) else { continue };
            let (at, px) = hangs.iter().map(|l| (l.0, l.2 * self.film.px_per_cm(l.0, [l.4, l.5, l.6]))).fold((worst.0, 0.0), |a, b| if b.1 > a.1 { b } else { a });
            self.all.push(Finding { kind: "floats", who: name.into(), part: String::new(), thing: worst.3.clone(), from: hangs[0].0, to: hangs[hangs.len() - 1].0, at, off: worst.2, words: format!("hangs {:.1} cm over {}", worst.2, worst.3), px });
        }
    }
}

// ------------------------------------------------------------------ faces
// The limits are those of `face_check.py`, which looks at a line before it is in the game.

/// A curve's name without its rig's and its side: CTRL_expressions_browRaiseInL is browraisein.
fn plain(name: &str) -> String {
    let name = name.strip_prefix("CTRL_expressions_").unwrap_or(name);
    name.strip_suffix(['L', 'R']).unwrap_or(name).to_ascii_lowercase().replace('_', "")
}

fn has(name: &str, any: &[&str]) -> bool { any.iter().any(|w| name.contains(w)) }

const MOUTH: [&str; 2] = ["jawopen", "mouthopen"];
const SMILE: [&str; 3] = ["smile", "cornerpull", "dimple"];
const LIDS: [&str; 5] = ["squint", "eyewide", "lid", "eyeupper", "eyelower"];

/// Average, lowest, highest, and how much it moves in the middle 80 % of the time.
pub fn curve(v: &[f32]) -> [f32; 4] {
    let mut s = v.to_vec();
    s.sort_by(f32::total_cmp);
    let at = |share: f32| s.get(((share * s.len() as f32) as usize).min(s.len().saturating_sub(1))).copied().unwrap_or(0.0);
    [v.iter().sum::<f32>() / v.len().max(1) as f32, at(0.0), at(1.0), at(0.9) - at(0.1)]
}

/// When a person speaks: the mouth opens and shuts, with no rest of over 0.6 s.
pub fn lines_said(p: &Person, fps: f32) -> Vec<(usize, usize)> {
    let mouth: Vec<&Vec<f32>> = p.face.iter().filter(|(n, _)| has(&plain(n), &MOUTH)).map(|(_, v)| v).collect();
    runs((0..p.frames()).map(|k| mouth.iter().any(|v| v.get(k).is_some_and(|x| *x > 0.06))), (0.6 * fps) as usize, (0.5 * fps) as usize)
}

/// The curves in these frames, both sides of a face as one.
fn curves(p: &Person, a: usize, b: usize) -> BTreeMap<String, Vec<f32>> {
    let mut by: BTreeMap<String, Vec<f32>> = BTreeMap::new();
    for (name, v) in &p.face {
        let cut: Vec<f32> = (a..=b).map(|k| v.get(k).copied().unwrap_or(0.0)).collect();
        let one = by.entry(plain(name)).or_insert_with(|| vec![0.0; cut.len()]);
        one.iter_mut().zip(cut).for_each(|(x, y)| *x = x.max(y));
    }
    by
}

fn held_or_wide(p: &Person, a: usize, b: usize) -> Vec<(String, f32)> {
    let mut out = Vec::new();
    for (name, v) in &curves(p, a, b) {
        let [average, _, high, moves] = curve(v);
        let mask = average > 0.35 && moves < 0.25;
        if mask && (has(name, &["brow"]) || has(name, &LIDS)) { out.push((format!("{name} is held at {average:.2} through the whole line and moves by {moves:.2}"), average)); }
        if has(name, &MOUTH) && high > 0.75 { out.push((format!("{name} opens to {high:.2}, as if shouting: lower the widest by up to 30%"), high - 0.5)); }
    }
    out
}

/// Whether the eyes know of a smile, and what the brows say meanwhile.
fn smile(p: &Person, a: usize, b: usize) -> Vec<(String, f32)> {
    let (by, mut out) = (curves(p, a, b), Vec::new());
    let during = |any: &[&str]| by.iter().filter(|(n, _)| has(n, any)).map(|(_, v)| curve(v)[0]).fold(0.0, f32::max);
    let eyes = during(&["cheek"]).max(during(&["squint", "lidlower", "eyelower"]));
    if eyes < 0.15 { out.push((format!("the smile is only in the mouth: cheeks and lower lids at {eyes:.2} while it lasts"), 1.0)); }
    let brow = during(&["browinner", "browraisein"]);
    if brow > 0.3 { out.push((format!("the inner brows stay up ({brow:.2}) in the smile, which reads as worry"), 0.9)); }
    out
}

/// Every curve that moves over every spoken line of a person: average, lowest, highest.
pub fn faces(film: &Film, who: &[String]) -> Value {
    let mut out = Map::new();
    for name in who {
        let p = &film.people[name];
        let lines: Vec<Value> = lines_said(p, film.fps).into_iter().map(|(a, b)| {
            let mut rows: Vec<(String, [f32; 4])> = p.face.iter().map(|(n, v)| (n.strip_prefix("CTRL_expressions_").unwrap_or(n).to_string(), curve(&v[a.min(v.len())..(b + 1).min(v.len())]))).filter(|(_, c)| c[2] - c[1] > 0.05 || c[0] > 0.05).collect();
            rows.sort_by(|x, y| y.1[0].total_cmp(&x.1[0]));
            let said: Vec<String> = rows.iter().take(16).map(|(n, c)| format!("{n} {:.2} ({:.2} to {:.2})", c[0], c[1], c[2])).collect();
            json!(format!("{:.2} to {:.2} s: {}", film.second(a + p.from), film.second(b + p.from), said.join(", ")))
        }).collect();
        out.insert(name.clone(), if p.face.is_empty() { json!("no face curves: a face that only joints move, or none") } else { json!(lines) });
    }
    Value::Object(out)
}

fn knuckle(p: &Person, which: &str, s: char) -> Option<usize> {
    p.bones.iter().position(|b| b.to_ascii_lowercase().contains(which) && side(b) == s)
}

/// The way out of a surface as the person would say it.
fn way_out(p: &Person, k: usize, out: V3) -> String {
    let Some((forward, right)) = p.facing(k).filter(|_| len(out) > 0.5) else { return String::new() };
    let ways = [(dot(out, forward), "forward", "back"), (dot(out, right), "to the right", "to the left"), (out[2], "up", "down")];
    let (much, plus, minus) = ways.into_iter().max_by(|a, b| a.0.abs().total_cmp(&b.0.abs())).expect("three ways");
    format!(", out is {}", if much > 0.0 { plus } else { minus })
}

pub struct Judged {
    pub findings: Vec<Finding>,
    /// How much of each person's joints stand still, in percent.
    pub still: BTreeMap<String, f32>,
}

/// Everything that is wrong, the most visible first.
pub fn judge(film: &Film) -> Judged {
    let mut j = Judge { film, all: Vec::new() };
    j.through();
    j.loose();
    let mut still = BTreeMap::new();
    for (who, p) in &film.people {
        j.held(who, p);
        j.resting(who, p);
        j.feet(who, p);
        j.face(who, p);
        still.insert(who.clone(), j.motion(who, p));
    }
    let mut findings = j.all;
    findings.sort_by(|a, b| b.px.total_cmp(&a.px).then(b.off.total_cmp(&a.off)));
    Judged { findings, still }
}

/// The findings of one kind about the same thing as one: the worst, and when the others are.
pub fn groups(findings: &[Finding]) -> Vec<(&Finding, Vec<&Finding>)> {
    let mut out: Vec<(&Finding, Vec<&Finding>)> = Vec::new();
    for f in findings {
        match out.iter_mut().find(|(g, _)| g.kind == f.kind && g.who == f.who && g.part == f.part && g.thing == f.thing) {
            Some((_, more)) => more.push(f),
            None => out.push((f, Vec::new())),
        }
    }
    out
}

pub fn line(film: &Film, f: &Finding, more: &[&Finding]) -> String {
    let lasts = (f.to - f.from + 1) as f32 / film.fps;
    let mut out = format!("{} {:.2} s (frame {}", f.kind, film.second(f.at), f.at);
    if film.shots.len() > 1 { out += &format!(", shot {}", film.shot(f.at)); }
    out += &format!(") {}", f.who);
    if !f.part.is_empty() { out += &format!(" {}", f.part); }
    out += &format!(": {}", f.words);
    // A lifeless body's line says how long already.
    if lasts > 0.15 && f.kind != "lifeless" { out += &format!(", {:.2} to {:.2} s", film.second(f.from), film.second(f.to)); }
    if !more.is_empty() {
        let mut when: Vec<usize> = more.iter().map(|m| m.at).collect();
        when.sort_unstable();
        let some: Vec<String> = when.iter().take(4).map(|&k| format!("{:.1}", film.second(k))).collect();
        out += &format!("; also at {}{}", some.join(", "), if when.len() > 4 { format!(" and {} more", when.len() - 4) } else { String::new() });
    }
    out
}

/// What `ue_film` answers, and everything in `findings.json`.
pub fn report(film: &Film, judged: &Judged, folder: &Path) -> Result<Map<String, Value>> {
    let every: Vec<Value> = judged.findings.iter().map(|f| json!({"kind": f.kind, "person": f.who, "part": f.part, "thing": f.thing, "shot": film.shot(f.at), "from_s": round(film.second(f.from)), "to_s": round(film.second(f.to)),
        "at_s": round(film.second(f.at)), "frame": f.at, "off": round(f.off), "px": round(f.px), "says": f.words})).collect();
    std::fs::write(folder.join("findings.json"), serde_json::to_vec(&every)?)?;
    Ok(answer(film, judged))
}

fn round(v: f32) -> f64 { (v as f64 * 100.0).round() / 100.0 }

pub fn answer(film: &Film, judged: &Judged) -> Map<String, Value> {
    let (seen, rest): (Vec<_>, Vec<_>) = groups(&judged.findings).into_iter().partition(|(f, _)| f.px >= SEEN_PX);
    let mut fixes = Map::new();
    let lines: Vec<String> = seen.iter().take(SHOWN).map(|(f, more)| {
        fixes.insert(f.kind.into(), json!(fix(f.kind)));
        line(film, f, more)
    }).collect();
    let mut out = Map::new();
    out.insert("findings".into(), json!(lines));
    if !fixes.is_empty() { out.insert("fixes".into(), Value::Object(fixes)); }
    let left = seen.len().saturating_sub(SHOWN);
    if left + rest.len() > 0 {
        let kinds: std::collections::BTreeSet<&str> = rest.iter().map(|(f, _)| f.kind).collect();
        let smaller = (left > 0).then(|| format!("{left} smaller ones"));
        let unseen = (!rest.is_empty()).then(|| format!("{} that the camera does not show ({})", rest.len(), kinds.into_iter().collect::<Vec<_>>().join(", ")));
        out.insert("more".into(), json!(format!("in findings.json: {}", smaller.into_iter().chain(unseen).collect::<Vec<_>>().join(" and "))));
    }
    out.insert("people".into(), json!(film.people.iter().map(|(n, p)| (n.clone(), json!(format!("{}, {} joints{}, {:.0}% still{}", p.class, p.bones.len(), if p.face.is_empty() { String::new() } else { format!(", {} face curves", p.face.len()) }, judged.still[n], holding(film, p))))).collect::<Map<_, _>>()));
    let unchecked = unchecked(film);
    if !unchecked.is_empty() { out.insert("unchecked".into(), json!(unchecked)); }
    out
}

/// What each hand holds, and when: what the findings took as held can be read off.
fn holding(film: &Film, p: &Person) -> String {
    p.items.iter().map(|(name, item)| {
        let hands: Vec<String> = item.hands().iter().map(|h| part_name(Limb::Hand, side(h))).collect();
        let runs = item.held();
        let when: Vec<String> = runs.iter().take(3).map(|(a, b)| format!("{:.1} to {:.1} s", film.second(a + p.from), film.second(b + p.from))).collect();
        let always = matches!(runs[..], [(0, b)] if b + 1 >= p.frames());
        format!("; {} in its {}{}", name, hands.join(" and "), if always { String::new() } else { format!(" {}{}", when.join(", "), if runs.len() > 3 { ", …" } else { "" }) })
    }).collect()
}

/// What the recorder did not look at, with what its numbers show was not there to look at.
fn unchecked(film: &Film) -> Vec<String> {
    let mut out = film.unchecked.clone();
    // A film with contacts has looked under every foot that is there.
    let looked = |p: &Person| p.gap.keys().any(|b| limb(b) == Limb::Foot);
    let none = |p: &Person| p.gap.iter().filter(|(b, _)| limb(b) == Limb::Foot).all(|(_, g)| g.iter().all(Option::is_none));
    let bare: Vec<&str> = film.people.iter().filter(|(_, p)| looked(p) && none(p)).map(|(n, _)| n.as_str()).collect();
    if !bare.is_empty() { out.push(format!("how feet stand, with nothing solid within 15 cm under them: {}", bare.join(", "))); }
    out
}

#[cfg(test)]
pub mod tests {
    use super::*;
    use std::process::Command;

    /// The recorder's own film of three people at a table (`tests/film_world.py`), or None without python3.
    pub fn filmed(dir: &Path, args: &[&str]) -> Option<Film> {
        let world = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/film_world.py");
        let Ok(ran) = Command::new("python3").arg("-B").arg(world).arg(dir).args(args).output() else { eprintln!("python3 not found; skipping"); return None };
        assert!(ran.status.success(), "{}", String::from_utf8_lossy(&ran.stderr));
        Some(Film::read(dir).unwrap())
    }

    #[test]
    fn a_scene_with_nothing_wrong_has_no_findings() {
        let dir = tempfile::tempdir().unwrap();
        let Some(film) = filmed(dir.path(), &["--good"]) else { return };
        let lines: Vec<String> = judge(&film).findings.iter().map(|f| line(&film, f, &[])).collect();
        assert!(lines.is_empty(), "{lines:#?}");
    }

    #[test]
    fn each_fault_is_found_with_its_time_part_and_distance() {
        let dir = tempfile::tempdir().unwrap();
        let Some(film) = filmed(dir.path(), &[]) else { return };
        let judged = judge(&film);
        let lines: Vec<String> = judged.findings.iter().map(|f| line(&film, f, &[])).collect();
        for (what, all) in [
            ("a jump", ["jump 7.00 s", "Elias head", "36 degrees"]), ("the glass", ["clip 2.", "Elias right hand: (", "into SM_Glass, out is"]),
            ("the cup", ["held 5.", "Mara left hand", "SM_Table, out is up"]), ("the spider", ["fingertips", "Lily right hand", "wrist is 8.8 cm"]),
            ("a straight arm", ["locked", "Mara left arm", "6.00 to 7.17 s"]), ("a body that stands still", ["lifeless 5.20 s", "Lily", "2.2 s"]),
            ("a hand over the table", ["floats", "Elias left hand", "rests 2.6 cm over SM_Table"]), ("the bottle", ["floats", "SM_Bottle", "1.8 cm over SM_Table"]),
            ("feet over the floor", ["floats", "Mara left foot", "2.4 cm over SM_Floor"]), ("a slide", ["slide 4.00 s", "Lily left foot", "slides 9.0 cm"]),
            ("brows that are held", ["face 1.", "Elias face", "browraisein is held at 0.9"]),
            ("a smile without eyes", ["face 4.", "Elias face", "only in the mouth"]),
        ] {
            assert!(lines.iter().any(|l| all.iter().all(|w| l.contains(w))), "{what}: {lines:#?}");
        }
        assert!(lines.len() <= 16, "each once: {lines:#?}");
        assert!(judged.findings.windows(2).all(|w| w[0].px >= w[1].px), "the most visible first");
        let said = Value::Object(answer(&film, &judged));
        assert!(said["more"].as_str().unwrap().contains("the camera does not show"), "{said}");
        assert_eq!(said["fixes"].as_object().unwrap().len(), said["findings"].as_array().unwrap().iter().map(|l| l.as_str().unwrap().split(' ').next().unwrap()).collect::<std::collections::BTreeSet<_>>().len());
        // A film made before there was a way out is read too.
        let old = r#"{"fps":30,"size":[1280,720],"camera":[],"people":{},"through":[[3,"A","hand_l","T",1.5]]}"#;
        assert_eq!(serde_json::from_str::<Film>(old).unwrap().through.len(), 1);
    }

    /// One actor of a scene's own code: a man in three meshes, a giant made where he stands, and a sword
    /// that the code moves with his hand, beside a door he opens, a cup he touches and a cuff he wears.
    #[test]
    fn every_body_of_an_actor_is_followed_and_what_a_hand_carries_is_held() {
        let dir = tempfile::tempdir().unwrap();
        let Some(film) = filmed(dir.path(), &["--pair", "--seconds", "7"]) else { return };
        assert_eq!(film.people.keys().collect::<Vec<_>>(), ["Guard", "Scene Body", "Scene Giant"]);
        let man = &film.people["Scene Body"];
        assert_eq!(man.meshes, ["MHC_Man_Body", "SKM_Face", "SK_Man"], "his clothes and his face are he");
        assert_eq!(film.people["Guard"].bones.len(), 52, "by the mesh that leads what is seen");
        assert!(film.people["Scene Giant"].from <= 5, "parted as soon as they stand apart");
        assert_eq!(man.items.keys().collect::<Vec<_>>(), ["SM_Sword"], "no door, handle, cup or cuff");
        let runs = man.items["SM_Sword"].held();
        assert!(runs.len() == 1 && (45..=65).contains(&runs[0].0) && (145..=155).contains(&runs[0].1), "from the grip until it is let go: {runs:?}");
        let judged = judge(&film);
        assert!(judged.findings.iter().any(|f| f.kind == "held" && f.words.starts_with("SM_Sword goes") && f.thing == "SM_Glass"), "what it goes through is said");
        let said = Value::Object(answer(&film, &judged));
        assert!(said["people"]["Scene Body"].as_str().unwrap().contains("; SM_Sword in its right hand 1.") , "{said}");
        let unchecked = said["unchecked"].to_string();
        for what in ["never visible: Scene Ghost", "SKM_Crab (8 of 17)", "skin through clothes", "fingers on what they hold (SM_Sword)", "the one actor Scene: ", "without collision: SM_Altar"] {
            assert!(unchecked.contains(what), "{what}: {unchecked}");
        }
        let dir = tempfile::tempdir().unwrap();
        let film = filmed(dir.path(), &["--pair", "--seconds", "1", "--people", "giant"]).unwrap();
        assert_eq!(film.people.keys().collect::<Vec<_>>(), ["Scene Giant"]);
        assert!(film.unchecked[0] == "left out by `people`: Guard, Scene Body", "{:?}", film.unchecked);
    }

    /// The camera's own numbers put a place where the engine says it is.
    #[test]
    fn a_place_is_where_the_engine_puts_it_in_the_picture() {
        let dir = tempfile::tempdir().unwrap();
        let Some(film) = filmed(dir.path(), &["--seconds", "3"]) else { return };
        for p in film.people.values() {
            for (i, seen) in p.screen[80].iter().enumerate() {
                let (Some(seen), Some(at)) = (seen, film.project(80, p.at[80][i])) else { continue };
                assert!((seen[0] * film.size[0] - at[0]).abs() < 1.0 && (seen[1] * film.size[1] - at[1]).abs() < 1.0, "{seen:?} {at:?}");
            }
        }
    }

    /// What judging a long film costs: `cargo test -p relay-cli --bin relay a_long_film -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn a_long_film() {
        let dir = tempfile::tempdir().unwrap();
        let film = filmed(dir.path(), &["--seconds", "70"]).unwrap();
        let (mut read, mut judged) = (Vec::new(), Vec::new());
        for _ in 0..5 {
            let t = std::time::Instant::now();
            let film = Film::read(dir.path()).unwrap();
            read.push(t.elapsed().as_secs_f32());
            let t = std::time::Instant::now();
            judge(&film);
            judged.push(t.elapsed().as_secs_f32());
        }
        let answer = Value::Object(answer(&film, &judge(&film))).to_string();
        println!("{} MB read in {:.0} ms, judged in {:.0} ms, answer {} bytes\n{answer}", std::fs::metadata(dir.path().join("joints.json")).unwrap().len() >> 20, median(read) * 1e3, median(judged) * 1e3, answer.len());
    }

    #[test]
    fn a_toe_is_no_finger() {
        assert_eq!([limb("indextoe_01_r"), limb("index_01_r"), limb("bigtoe_02_l"), limb("ball_l")], [Limb::Foot, Limb::Hand, Limb::Foot, Limb::Foot]);
    }

    #[test]
    fn equal_turns_are_equal_however_they_were_rounded() {
        let q = [0.0, 0.0, -0.01494, 0.99989];
        assert!(angle(q, q) < 1e-3);
        let turned = |d: f32| [0.0, 0.0, (d.to_radians() / 2.0).sin(), (d.to_radians() / 2.0).cos()];
        assert!((angle(turned(10.0), turned(13.0)) - 3.0).abs() < 0.01 && (angle(turned(-170.0), turned(170.0)) - 20.0).abs() < 0.01);
    }
}

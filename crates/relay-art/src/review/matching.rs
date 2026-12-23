//! `art_match`: a model beside the picture it is made after. Finds the subject and the camera, then
//! says in centimetres and by part what is not as it should be, where the colours and the detail
//! differ, and how it all scores; with one small picture that shows the same.

use super::aim::{aim, wrap, Aim, Aimed, Hint, Pin, Shape};
use super::body::{Body, Kind, Stand};
use super::compare::{self, Ground, Known, Off, Side, Way};
use super::cut::{shares, shrink, Cut, Lab, Plate};
use super::measure::{cm, marks, moment, near};
use super::see::{self, Cam, Light, Paper, Photo, NONE};
use super::s;
use crate::service::{fail, inside, write_atomic, Service};
use rayon::prelude::*;
use relay_mesh::math::{add, mul, sub, V3};
use serde_json::{json, Map, Value};
use std::collections::BTreeMap;
use std::path::Path;
use std::sync::{Arc, Mutex};

type Answer = Result<Value, Value>;

/// The longest side the two are measured at, and shown at, in pixels.
const MEASURED: usize = 720;
const SHOWN: usize = 440;

/// References cut out last, by their bytes and what was said of them.
type KeptCut = ([u8; 32], Arc<(Plate, Cut)>);
static CUTS: Mutex<Vec<KeptCut>> = Mutex::new(Vec::new());

fn cut_of(bytes: &[u8], says: &Value, mask: Option<&[u8]>) -> Result<Arc<(Plate, Cut)>, String> {
    let mut h = blake3::Hasher::new();
    h.update(bytes);
    h.update(json!([says["box"], says["polygon"]]).to_string().as_bytes());
    h.update(mask.unwrap_or(&[]));
    let key = *h.finalize().as_bytes();
    if let Some((_, c)) = CUTS.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|c| c.0 == key) {
        return Ok(c.clone());
    }
    let p = Plate::read(bytes, 1280)?;
    let c = Cut::of(&p, says, mask)?;
    let made = Arc::new((p, c));
    let mut all = CUTS.lock().unwrap_or_else(|e| e.into_inner());
    all.insert(0, (key, made.clone()));
    all.truncate(4);
    Ok(made)
}

/// What was found, for the answer, the review and the brief.
pub struct Match {
    pub said: Value,
    pub paper: Paper,
}

/// Each place the agent named in the reference, and where that is on the model.
fn pins(b: &Body, st: &Stand, p: &Plate, says: &Value) -> Result<Vec<Pin>, String> {
    // In a clip named for it the limbs are where the reference has them.
    let posed = says.get("clip").is_some_and(|c| c.is_string());
    let Some(o) = says.get("landmarks").filter(|v| !v.is_null()) else { return Ok(Vec::new()) };
    let o = o.as_object().ok_or("landmarks is {\"head_top\": [x, y], \"chin\": [x, y], \"sole_l\": [x, y], ...}")?;
    let raw: Vec<(String, [f32; 2])> = o.iter().map(|(n, v)| {
        let a = v.as_array().filter(|a| a.len() == 2).ok_or_else(|| format!("landmark {n} is a place in the reference, [x, y]"))?;
        Ok((n.clone(), [a[0].as_f64().unwrap_or(f64::NAN) as f32, a[1].as_f64().unwrap_or(f64::NAN) as f32]))
    }).collect::<Result<_, String>>()?;
    let sh = shares(&raw.iter().map(|r| r.1).collect::<Vec<_>>());
    let m = marks(b, st);
    raw.into_iter().map(|(name, at)| {
        let q = p.place(at, sh);
        if !q.iter().all(|x| x.is_finite()) || q[0] < 0. || q[1] < 0. || q[0] > p.w as f32 || q[1] > p.h as f32 {
            return Err(format!("landmark {name} is outside the reference: say it in the file's pixels, or in shares of it from 0 to 1"));
        }
        let place = m.get(&name).or_else(|| b.figure.as_ref().and_then(|f| f.joint(&name)).map(|j| st.bones[j].t)).or_else(|| b.find(&name).ok().map(|p| { let (lo, hi) = super::measure::box_of(st, &p.iter().flat_map(|i| b.parts[*i].tris.iter().copied()).collect::<Vec<_>>()); mul(add(lo, hi), 0.5) }));
        let place = place.ok_or_else(|| format!("no landmark {name:?}: a body has {}; a bone or a part of the model does too", if m.0.is_empty() { "none".to_string() } else { m.0.iter().map(|x| x.0).collect::<Vec<_>>().join(" ") }))?;
        let limb = ["elbow", "wrist", "hand", "knee", "ankle", "sole", "foot", "ball", "lowerarm", "calf"].iter().any(|n| name.starts_with(n));
        Ok(Pin { name, at: place, seen: q.map(|x| x / p.h as f32), holds: if limb && !posed { 0.12 } else { 1. } })
    }).collect()
}

/// The two parts of a crop of the reference: its pixels and its mask, at a size.
fn part_of(p: &Plate, c: &Cut, b: [usize; 4], to: [usize; 2]) -> Side {
    let (w, h) = (b[2] - b[0], b[3] - b[1]);
    let at = |i: usize| (b[1] + i / w) * p.w + b[0] + i % w;
    let px: Vec<[u8; 4]> = (0..w * h).map(|i| { let q = p.rgba[at(i)]; [q[0], q[1], q[2], 255] }).collect();
    let on: Vec<[u8; 4]> = (0..w * h).map(|i| if c.mask[at(i)] { [255; 4] } else { [0, 0, 0, 255] }).collect();
    Side::new(shrink(w, h, &px, to), shrink(w, h, &on, to).iter().map(|q| q[0] >= 128).collect())
}

/// A share of 100, honest to one point.
fn score(x: f32) -> i64 {
    (x.clamp(0., 1.) * 100.).round() as i64
}

/// A place in the reference, and in mine.
type Twice = ([f32; 2], [f32; 2]);

/// A region, and the shares of a colour there: the reference's and mine.
type Shares<'a> = (&'a str, f32, f32);

/// What is off alike in several regions: how much it is worth, and each with its numbers.
type Alike<T> = (f32, Vec<T>);

/// One thing that is not as the reference has it.
struct Fault {
    /// What it is of, so that the next look knows it again.
    key: String,
    weight: f32,
    text: String,
    at: [f32; 2],
}

/// Names of the sides of a body, by where the picture's right is.
fn sides(right: V3) -> [&'static str; 2] {
    if right[0].abs() >= right[1].abs() {
        if right[0] > 0. { ["right", "left"] } else { ["left", "right"] }
    } else if right[1] > 0. { ["front", "back"] } else { ["back", "front"] }
}

pub struct Asked<'a> {
    pub says: &'a Value,
    pub moment: Option<(&'a str, f32)>,
    /// The camera found last time for the same reference, to stay with when it is as good; or, for
    /// the same build too, to be taken as it is, with the other that fitted nearly as well.
    pub before: Option<Aim>,
    pub known: Option<(Aim, Option<(Aim, f32)>)>,
}

/// A model against a reference.
pub fn of_body(b: &Body, plate: &Plate, cut: &Cut, ask: &Asked) -> Result<Match, String> {
    let st = b.stand(ask.moment)?;
    let shape = Shape::new(b, &st);
    let pins = pins(b, &st, plate, ask.says)?;
    let num = |k: &str| ask.says.get(k).and_then(Value::as_f64).map(|x| x as f32);
    let hint = Hint { turn: num("turn"), tilt: num("tilt"), lens: num("lens").filter(|l| *l > 1.) };
    let found = match ask.known {
        Some((aim, other)) => Aimed { aim, meets: 0., inner: 0., other },
        None => aim(b, &st, &shape, cut, &plate.rgba, &pins, hint, ask.before),
    };
    let wide = cut.w as f32 / cut.h as f32;
    let whole = Cam::from(found.aim.eye(&shape, wide));
    // The part of the picture both are in.
    let mut lo = [f32::MAX; 2];
    let mut hi = [f32::MIN; 2];
    for p in st.mesh.positions.iter().filter(|p| p.iter().all(|x| x.is_finite())) {
        let q = whole.see(*p);
        (0..2).for_each(|k| { lo[k] = lo[k].min(q[k]); hi[k] = hi[k].max(q[k]) });
    }
    let c = cut.bounds();
    let edge = 0.04 * (c[3] - c[1]).max(c[2] - c[0]) as f32;
    let crop = [
        (lo[0] * cut.w as f32).min(c[0] as f32) - edge, (lo[1] * cut.h as f32).min(c[1] as f32) - edge,
        (hi[0] * cut.w as f32).max(c[2] as f32) + edge, (hi[1] * cut.h as f32).max(c[3] as f32) + edge,
    ];
    let crop = [crop[0].max(0.) as usize, crop[1].max(0.) as usize, (crop[2].min(cut.w as f32) as usize).max(1), (crop[3].min(cut.h as f32) as usize).max(1)];
    if crop[2] <= crop[0] + 8 || crop[3] <= crop[1] + 8 {
        return Err("no camera was found that shows the model where the reference has its subject: give landmarks, or turn and tilt".into());
    }
    let k = (MEASURED as f32 / (crop[2] - crop[0]).max(crop[3] - crop[1]) as f32).min(1.);
    let to = [(((crop[2] - crop[0]) as f32 * k).round() as usize).max(8), (((crop[3] - crop[1]) as f32 * k).round() as usize).max(8)];
    let want = part_of(plate, cut, crop, to);
    let cam = whole.crop([crop[0] as f32 / cut.w as f32, crop[1] as f32 / cut.h as f32, crop[2] as f32 / cut.w as f32, crop[3] as f32 / cut.h as f32]);
    let g = see::seen(&st, &cam, to, None, None);
    let on: Vec<bool> = g.tri.iter().map(|t| *t != NONE).collect();
    let face = see::facing(&st, &cam, &g);
    // Lit as the reference is, as far as that can be told, so that a shade is not taken for a paint.
    let both: Vec<bool> = on.iter().zip(&want.on).map(|(a, b)| *a && *b).collect();
    let soft = |s: &Side| compare::blur(&s.lab.iter().map(|c| c[0]).collect::<Vec<_>>(), &s.on, to[0], to[1], to[1] as f32 / 90.);
    let l_want = soft(&want);
    let lit = compare::lit_from(&l_want, &face, &both).filter(|l| l.2 > 0.1);
    let light = lit.map_or(Light::default(), |l| Light { turn: l.0.clamp(-80., 80.), tilt: l.1.clamp(-10., 75.), key: 1. });
    let shot = see::photo(b, &st, &cam, to, 2, light);
    let mine = Side::new(shot.rgba.clone(), on);
    let known = Known {
        part: g.tri.iter().map(|t| if *t == NONE { u32::MAX } else { b.part[*t as usize] }).collect(),
        region: g.tri.iter().map(|t| if *t == NONE { u32::MAX } else { b.region[*t as usize] as u32 }).collect(),
        metre: g.z.iter().map(|z| if z.is_finite() { cam.pixel(to[0], *z) } else { 0. }).collect(),
    };
    let mut ground = Ground { w: to[0], h: to[1], want, mine };
    if matches!(cut.how, "colour" | "box and colour") { ground.mend() }
    let ground = ground;
    let metre = 1. / (found.aim.size * cut.h as f32 * k);
    let names = Names { b, sides: sides(cam.eye.right) };
    let mut faults = shape_faults(&ground, &known, &names, metre);
    // ---- landmarks: how far each is from where the reference has it, and lengths between them.
    let mut proportions = Vec::new();
    let mut off = Map::new();
    if !pins.is_empty() {
        let eye = &whole;
        let at = |p: &Pin| { let q = eye.see(p.at); [q[0] * wide, q[1]] };
        for p in &pins {
            let q = at(p);
            let d = [(p.seen[0] - q[0]) / found.aim.size, (p.seen[1] - q[1]) / found.aim.size];
            if d[0].hypot(d[1]) > 0.012 * shape.reach { off.insert(p.name.clone(), json!([cm(d[0]), cm(-d[1])])); }
        }
        let pin = |n: &str| pins.iter().find(|p| p.name == n);
        let mid = |a: &str, c: &str| match (pin(a), pin(c)) { (Some(a), Some(c)) => { let (x, y) = (at(a), at(c)); Some(([(a.seen[0] + c.seen[0]) / 2., (a.seen[1] + c.seen[1]) / 2.], [(x[0] + y[0]) / 2., (x[1] + y[1]) / 2.])) } (Some(a), None) | (None, Some(a)) => Some((a.seen, at(a))), _ => None };
        let one = |n: &str| pin(n).map(|p| (p.seen, at(p)));
        let shoulder = mid("shoulder_l", "shoulder_r");
        let hip = mid("hip_l", "hip_r").or(one("pelvis"));
        let mut spans: Vec<(String, Option<Twice>, Option<Twice>)> = vec![("head".into(), one("head_top"), one("chin")), ("neck".into(), one("chin"), shoulder), ("torso".into(), shoulder, hip), ("shoulders across".into(), one("shoulder_l"), one("shoulder_r")), ("hips across".into(), one("hip_l"), one("hip_r"))];
        for e in ["l", "r"] {
            for (n, a, c) in [("upper arm", "shoulder", "elbow"), ("forearm", "elbow", "wrist"), ("thigh", "hip", "knee"), ("shin", "knee", "ankle")] {
                spans.push((format!("{n} {e}"), one(&format!("{a}_{e}")), one(&format!("{c}_{e}"))));
            }
        }
        for (n, a, c) in spans {
            let (Some(a), Some(c)) = (a, c) else { continue };
            let long = |k: usize| { let (p, q) = if k == 0 { (a.0, c.0) } else { (a.1, c.1) }; (p[0] - q[0]).hypot(p[1] - q[1]) };
            let (theirs, own) = (long(0), long(1));
            if theirs < 0.008 || own < 0.008 { continue }
            let by = own / theirs - 1.;
            if by.abs() > 0.06 {
                proportions.push((by.abs() * theirs.max(own), format!("{n} {}% too {}", (by.abs() * 100.).round(), if n.ends_with("across") { if by > 0. { "wide" } else { "narrow" } } else if by > 0. { "long" } else { "short" })));
            }
        }
        proportions.sort_by(|a, b| b.0.total_cmp(&a.0));
    }
    let zones: Vec<String> = b.regions.clone();
    let more = insides(&ground, &known.region, &zones);
    faults.truncate(9);
    let meets = ground.meets();
    let mut scores = Scores { shape: 1. - (1. - meets) * 2.2, ..more.scores };
    if !pins.is_empty() && !off.is_empty() {
        // What the agent pointed at counts beside the outline.
        let far: f32 = pins.iter().map(|p| { let q = whole.see(p.at); ((q[0] * wide - p.seen[0]).hypot(q[1] - p.seen[1]) / found.aim.size / shape.reach).min(0.3) * p.holds }).sum::<f32>() / pins.iter().map(|p| p.holds).sum::<f32>().max(1e-3);
        scores.shape = scores.shape * 0.75 + 0.25 * (1. - far * 5.).max(0.);
    }
    // ---- what it is not sure of
    let mut unsure: Vec<String> = cut.notes.clone();
    let turned = |a: &Aim| format!("turn {:.0} tilt {:.0}", wrap(a.turn), a.tilt);
    if let Some((o, _)) = found.other.filter(|o| o.1 < 0.035 && hint.turn.is_none()) {
        unsure.push(format!("{} fits the outline nearly as well: if that is the view, say turn={:.0}, tilt={:.0}", turned(&o), wrap(o.turn), o.tilt));
    }
    if meets < 0.84 {
        let posed = if b.figure.as_ref().is_some_and(|f| f.joints.len() > 1) { "the pose, the cut or the proportions are" } else { "the cut or the proportions are" };
        unsure.push(format!("the outlines share {}%: {posed} another, so cm by the arms and edges are rough{}", (meets * 100.).round(), if pins.is_empty() { "; clip and time nearer to its pose, or landmarks, hold the camera" } else { "" }));
    }
    if ground.high() < 260. {
        unsure.push(format!("the reference shows its subject {} px high: finer detail cannot be told", ground.high() as usize));
    }
    let eye = &whole.eye;
    let to_at = sub(eye.at, mul(eye.back, eye.focus));
    let r3 = |p: V3| p.map(|x| near(x, 1e3));
    let mut said = json!({
        "asset": b.name,
        "score": scores.said(),
        "camera": {"turn": near(wrap(found.aim.turn), 1.), "tilt": near(found.aim.tilt, 1.), "roll": near(found.aim.roll, 1.), "lens": near(found.aim.lens(&shape, wide), 1.), "from": r3(eye.at), "to": r3(to_at)},
        "outline": {"shared": near(meets, 100.), "cut": cut.how, "sure": near(cut.sure, 100.)},
    });
    tell(&mut said, &faults, &more, &ground, metre);
    if !proportions.is_empty() { said["proportions"] = json!(proportions.into_iter().take(6).map(|p| p.1).collect::<Vec<_>>()) }
    if !off.is_empty() { said["landmarks_off_cm"] = Value::Object(off) }
    if !unsure.is_empty() { said["unsure"] = json!(unsure) }
    said["kept"] = json!({"aim": as_list(&found.aim), "other": found.other.map(|o| (as_list(&o.0), o.1)), "zones": more.zones, "faults": faults.iter().map(|f| json!([f.key, f.text])).collect::<Vec<_>>()});
    let paper = draw(&ground, &shot, &faults);
    Ok(Match { said, paper })
}

fn as_list(a: &Aim) -> [f32; 7] {
    [a.turn, a.tilt, a.roll, a.deep, a.size, a.at[0], a.at[1]]
}

fn as_aim(v: &Value) -> Option<Aim> {
    let a: Vec<f32> = v.as_array()?.iter().filter_map(|x| x.as_f64().map(|x| x as f32)).collect();
    (a.len() == 7).then(|| Aim { turn: a[0], tilt: a[1], roll: a[2], deep: a[3], size: a[4], at: [a[5], a[6]] })
}

struct Names<'a> {
    b: &'a Body,
    /// What of the body the picture's left and right are.
    sides: [&'static str; 2],
}

impl Names<'_> {
    fn of(&self, part: u32, region: u32) -> String {
        let p = &self.b.parts[part as usize].name;
        if region == u32::MAX { p.clone() } else if self.b.figure.is_some() && self.b.parts[part as usize].kind == Kind::Own && !p.to_lowercase().contains("hair") { self.b.regions[region as usize].clone() } else { format!("{p} at {}", self.b.regions[region as usize]) }
    }
}

fn shape_faults(g: &Ground, k: &Known, n: &Names, metre: f32) -> Vec<Fault> {
    let b = n.b;
    let few = b.parts.iter().filter(|p| !p.tris.is_empty()).count() < 4;
    let whole = |p: u32, w: Way| if b.figure.is_none() { !few } else { match b.parts[p as usize].kind { Kind::Solid => true, Kind::Cloth => matches!(w, Way::Up | Way::Down), Kind::Own => false } };
    let (only, apart) = g.only(k, metre);
    let off = g.outline(k, &apart, &whole);
    let high = g.high();
    let mut by: BTreeMap<(u32, u32), Vec<&Off>> = BTreeMap::new();
    off.iter().filter(|o| !o.none).for_each(|o| by.entry((o.part, o.region)).or_default().push(o));
    let mut out: Vec<Fault> = Vec::new();
    for ((part, region), all) in by {
        // How large it is in the picture, for a size to be known against.
        let mut bx = [usize::MAX, usize::MAX, 0, 0];
        for i in (0..g.w * g.h).filter(|i| k.part[*i] == part && (region == u32::MAX || k.region[*i] == region)) {
            let (x, y) = (i % g.w, i / g.w);
            bx = [bx[0].min(x), bx[1].min(y), bx[2].max(x + 1), bx[3].max(y + 1)];
        }
        let size = [(bx[2].saturating_sub(bx[0])) as f32 * metre, (bx[3].saturating_sub(bx[1])) as f32 * metre];
        let name = n.of(part, region);
        let get = |w: Way| all.iter().find(|o| o.way == w);
        let weight = |o: &Off| o.by.abs() / metre * o.long as f32 / (high * high) * 100.;
        let mut push = |what: &str, weight: f32, text: String, at: [f32; 2]| out.push(Fault { key: format!("{name} {what}"), weight, text, at });
        match (get(Way::Left), get(Way::Right)) {
            (Some(l), Some(r)) if l.by * r.by > 0. => push("width", weight(l) + weight(r), format!("{name} is {} cm too {} (yours {} cm)", cm((l.by + r.by).abs()), if l.by > 0. { "narrow" } else { "wide" }, cm(size[0])), if l.long > r.long { l.at } else { r.at }),
            (Some(l), Some(r)) => push("place", weight(l) + weight(r), format!("{name} sits {} cm too far to its {}", cm((l.by.abs() + r.by.abs()) / 2.), n.sides[usize::from(l.by > 0.)]), r.at),
            (Some(o), None) | (None, Some(o)) => push("side", weight(o), format!("{name}: its {} side is {} cm too far {}", n.sides[usize::from(o.way == Way::Right)], cm(o.by.abs()), if o.by > 0. { "in" } else { "out" }), o.at),
            _ => {}
        }
        match (get(Way::Up), get(Way::Down)) {
            (Some(u), Some(d)) if u.by * d.by > 0. => push("height", weight(u) + weight(d), format!("{name} is {} cm too {} (yours {} cm)", cm((u.by + d.by).abs()), if u.by > 0. { "short" } else { "tall" }, cm(size[1])), d.at),
            (Some(u), Some(d)) => push("level", weight(u) + weight(d), format!("{name} sits {} cm too {}", cm((u.by.abs() + d.by.abs()) / 2.), if d.by > 0. { "high" } else { "low" }), d.at),
            (Some(u), None) => push("top", weight(u), format!("{name}: its top is {} cm too {}", cm(u.by.abs()), if u.by > 0. { "low" } else { "high" }), u.at),
            (None, Some(d)) => push("end", weight(d), format!("{name} ends {} cm too {}", cm(d.by.abs()), if d.by > 0. { "high" } else { "low" }), d.at),
            _ => {}
        }
    }
    // An arm held another way is one thing, not the ten its outline would say.
    let arm = |r: u32| b.figure.as_ref().and(b.regions.get(r as usize)).filter(|n| ["upperarm", "forearm", "hand"].iter().any(|a| n.starts_with(a))).map(|n| if n.ends_with("_l") { "left" } else { "right" });
    let mut held: Vec<&str> = Vec::new();
    for o in only.iter().filter(|o| !o.want) {
        let Some(side) = arm(o.region).filter(|s| !held.contains(s)) else { continue };
        held.push(side);
        out.retain(|f| { let i = f.at[1] as usize * g.w + f.at[0] as usize; k.region.get(i).is_none_or(|r| arm(*r) != Some(side)) });
        out.push(Fault { key: format!("arm {side}"), weight: o.share * 60., text: format!("its {side} arm is not held as in the reference: clip and time of a nearer pose, or a clip that has it"), at: o.at });
    }
    for o in &only {
        if arm(o.region).is_some_and(|s| held.contains(&s)) { continue }
        let place = if o.region == u32::MAX { "the model".to_string() } else if b.figure.is_some() { b.regions[o.region as usize].clone() } else { b.parts.get(o.part as usize).map_or("the model".into(), |p| p.name.clone()) };
        let part = b.parts.get(o.part as usize).map_or("", |p| p.name.as_str());
        let size = format!("{} x {} cm", cm(o.size[0]).round(), cm(o.size[1]).round());
        // A part's end that is long past the reference's is said as that, once.
        let (key, text) = if o.want {
            (format!("missing {place} {}", o.colour), format!("the reference has something {size}, mostly {}, by {place}, and you have nothing there", o.colour))
        } else {
            (format!("extra {part} {place}"), format!("{part} stands {size} out of the reference's outline by {place}"))
        };
        out.push(Fault { key, weight: o.share * 100. * 1.2, text, at: o.at });
    }
    out.sort_by(|a, b| b.weight.total_cmp(&a.weight).then(a.key.cmp(&b.key)));
    let mut said = std::collections::BTreeSet::new();
    out.retain(|f| f.weight > 0.02 && said.insert(f.key.clone()));
    out
}

/// The four parts of a score, each 0 to 1.
#[derive(Debug, Clone, Copy, Default)]
struct Scores {
    shape: f32,
    colour: f32,
    detail: f32,
    light: f32,
}

impl Scores {
    fn said(&self) -> Value {
        let s = [self.shape, self.colour, self.detail, self.light].map(|x| x.clamp(0., 1.));
        json!({"all": score(s[0] * 0.4 + s[1] * 0.25 + s[2] * 0.2 + s[3] * 0.15), "shape": score(s[0]), "colour": score(s[1]), "detail": score(s[2]), "light": score(s[3])})
    }
}

struct Insides {
    scores: Scores,
    colour: Vec<String>,
    detail: Vec<String>,
    light: Vec<String>,
    /// Colour and detail scores by region, for the next time and the brief.
    zones: Map<String, Value>,
}

/// A colour one has more of: whose, its shares there and in the other, and what shade of it.
struct Tint {
    own: bool,
    word: &'static str,
    s: f32,
    o: f32,
    shade: Option<String>,
}

/// Names of places, a pair of sides as one: "thighs, chest".
fn both_sides(names: &[&str]) -> String {
    let mut out: Vec<String> = Vec::new();
    for n in names {
        let other = n.strip_suffix("_l").map(|b| format!("{b}_r")).or_else(|| n.strip_suffix("_r").map(|b| format!("{b}_l")));
        match other {
            Some(o) if names.contains(&o.as_str()) => { let both = format!("{}_l/r", &n[..n.len() - 2]); if !out.contains(&both) { out.push(both) } }
            _ => out.push((*n).to_string()),
        }
    }
    out.join(", ")
}

/// Region by region: colours, fineness, and the light over all.
fn insides(g: &Ground, region: &[u32], names: &[String]) -> Insides {
    let (w, h) = (g.w, g.h);
    let zone = g.spread(region);
    let both: Vec<usize> = (0..w * h).filter(|i| g.want.on[*i] && g.mine.on[*i]).collect();
    let median = |v: &[Lab], at: &mut dyn Iterator<Item = usize>| { let mut l: Vec<f32> = at.map(|i| v[i][0]).collect(); l.sort_by(f32::total_cmp); l.get(l.len() / 2).copied().unwrap_or(0.5) };
    let (mw, mm) = (median(&g.want.lab, &mut both.iter().copied()), median(&g.mine.lab, &mut both.iter().copied()));
    // As bright on the whole: how a picture is exposed is one thing, what it is painted another.
    let k = (mw / mm.max(0.05)).clamp(0.72, 1.4);
    let mine: Vec<Lab> = g.mine.lab.iter().map(|c| c.map(|x| x * k)).collect();
    let (dw, dm) = (compare::detail(&g.want, w, h), compare::detail(&g.mine, w, h));
    let total = g.want.on.iter().filter(|x| **x).count().max(1) as f32;
    struct Zone { name: String, area: f32, colour: f32, detail: f32, says: Vec<(f32, Tint)>, fine: Option<(f32, f32, usize)> }
    let zones: Vec<Zone> = (0..names.len() as u32).into_par_iter().filter_map(|z| {
        let of = |s: &Side| (0..w * h).filter(|i| zone[*i] == z && s.on[*i]).collect::<Vec<usize>>();
        let (a, m) = (of(&g.want), of(&g.mine));
        if (a.len() as f32) < (total * 0.008).max(60.) || m.len() < 60 { return None }
        let (pa, pm): (Vec<Lab>, Vec<Lab>) = (a.iter().map(|i| g.want.lab[*i]).collect(), m.iter().map(|i| mine[*i]).collect());
        let mut says = Vec::new();
        for (own, x, y) in [(false, &pa, &pm), (true, &pm, &pa)] {
            let most = compare::main_colours(x, 4).into_iter().map(|(c, _)| (c, compare::share_of(x, &c), compare::share_of(y, &c))).filter(|c| c.1 > 0.1 && c.1 - c.2 > 0.16).max_by(|p, q| (p.1 - p.2).total_cmp(&(q.1 - q.2)));
            if let Some((c, s, o)) = most {
                let by = s - o;
                let (s, o, word) = ((s * 100.).round(), (o * 100.).round(), compare::called(c));
                // The other has as much of a colour of that name: a shade of it is what differs.
                let kin: Vec<Lab> = y.iter().filter(|p| compare::called(**p) == word || compare::like(p, &c)).copied().collect();
                if kin.len() as f32 > y.len() as f32 * s / 100. * 0.6 {
                    if !own { if let Some(t) = compare::shade(&compare::blend(kin.into_iter()), &c) { says.push((by * 0.5, Tint { own, word, s, o, shade: Some(t) })) } }
                    continue;
                }
                says.push((by, Tint { own, word, s, o, shade: None }));
            }
        }
        let colour = (-(compare::moved(&pa, &pm) - 0.008).max(0.) / 0.075).exp();
        // How much goes on, size by size; what a flat paint has of it is taken as nothing.
        let mean = |v: &[f32], at: &[usize]| { let (s, n) = at.iter().map(|i| v[*i]).filter(|x| x.is_finite()).fold((0f32, 0f32), |s, x| (s.0 + x, s.1 + 1.)); if n < 40. { None } else { Some(s / n) } };
        let bands: Vec<Option<(f32, f32)>> = (0..3).map(|b| Some((mean(&dw[b], &a)?, mean(&dm[b], &m)?))).collect();
        let mut fit = (0f32, 0f32);
        let mut worst: Option<(f32, f32, usize)> = None;
        for (b, (x, y)) in bands.iter().enumerate().filter_map(|(b, v)| v.map(|v| (b, v))) {
            let r = (x + 0.0025) / (y + 0.0025);
            let heavy = [1.2, 1., 0.8][b];
            // A painting smooths what a model has: more of it is no fault as less is.
            let off = if r > 1. { r.ln() } else { -r.ln() * 0.35 };
            fit = (fit.0 + heavy * (-0.75 * (off - 0.12).max(0.)).exp(), fit.1 + heavy);
            if x.max(y) > 0.004 && worst.is_none_or(|w| r.ln().abs() > w.0.ln().abs()) { worst = Some((r, x, b)) }
        }
        let detail = if fit.1 > 0. { fit.0 / fit.1 } else { 1. };
        Some(Zone { name: names[z as usize].clone(), area: a.len() as f32 / total, colour, detail, says, fine: worst })
    }).collect();
    let area: f32 = zones.iter().map(|z| z.area).sum::<f32>().max(1e-6);
    // One paint that is off in many places is one thing to change.
    let mut sorts: BTreeMap<(String, String), Alike<Shares>> = BTreeMap::new();
    for z in &zones {
        let half = |own: bool| z.says.iter().find(|s| s.1.own == own);
        let (a, b) = (half(false), half(true));
        let worth = z.says.iter().map(|s| s.0).fold(0f32, f32::max) * z.area;
        let word = |w: &str| w.trim_start_matches("dark ").to_string();
        let key = match (a, b) {
            (Some((_, Tint { shade: Some(t), word: w, .. })), _) => (word(w), format!("={t}")),
            (a, b) => (a.map_or(String::new(), |a| word(a.1.word)), b.map_or(String::new(), |b| word(b.1.word))),
        };
        if key.0.is_empty() && key.1.is_empty() { continue }
        let e = sorts.entry(key).or_default();
        e.0 += worth;
        // Of the reference's colour what mine has, or of mine what the reference has.
        e.1.push((&z.name, a.or(b).map_or(0., |s| s.1.s), a.or(b).map_or(0., |s| s.1.o)));
    }
    let mut colour: Vec<(f32, String)> = sorts.into_iter().map(|((want, own), (worth, mut at))| {
        at.sort_by(|a, b| (b.1 - b.2).total_cmp(&(a.1 - a.2)));
        let places = both_sides(&at.iter().map(|a| a.0).collect::<Vec<_>>());
        let (s, o) = (at[0].1, at[0].2);
        let some = if at.len() > 1 { "up to " } else { "" };
        (worth, match (want.as_str(), own.as_str()) {
            (w, t) if t.starts_with('=') => format!("{places}: the reference's {w} is {} than yours", &t[1..]),
            ("", m) => format!("{places}: yours {some}{s}% {m}, the reference {o}%"),
            (w, "") => format!("{places}: the reference {some}{s}% {w}, yours {o}%"),
            (w, m) => format!("{places}: the reference {some}{s}% {w}, yours {o}%, and {m} instead"),
        })
    }).collect();
    colour.sort_by(|a, b| b.0.total_cmp(&a.0));
    let mut fine: BTreeMap<(bool, usize), Alike<(&str, f32)>> = BTreeMap::new();
    for z in &zones {
        let Some((r, _, b)) = z.fine.filter(|f| f.0 > 1.5 || f.0 < 0.58) else { continue };
        let e = fine.entry((r > 1., b)).or_default();
        e.0 += r.ln().abs() * z.area;
        e.1.push((&z.name, r.max(1. / r)));
    }
    let mut detail: Vec<(f32, String)> = fine.into_iter().map(|((want, b), (worth, mut at))| {
        at.sort_by(|a, b| b.1.total_cmp(&a.1));
        let size = ["fine", "middling", "broad"][b];
        let up = if at.len() > 1 { "up to " } else { "" };
        (worth * if want { 3. } else { 1. }, format!("{}: {} has {up}{:.1} times the {size} detail", both_sides(&at.iter().map(|a| a.0).collect::<Vec<_>>()), if want { "the reference" } else { "yours" }, at[0].1))
    }).collect();
    detail.sort_by(|a, b| b.0.total_cmp(&a.0));
    // ---- light: how the light and dark lie over all of it, whatever is painted there.
    let on: Vec<bool> = (0..w * h).map(|i| g.want.on[i] && g.mine.on[i]).collect();
    let wide = h as f32 / 45.;
    let (la, lb) = (compare::blur(&g.want.lab.iter().map(|c| c[0]).collect::<Vec<_>>(), &on, w, h, wide), compare::blur(&g.mine.lab.iter().map(|c| c[0]).collect::<Vec<_>>(), &on, w, h, wide));
    let run = compare::together(&la, &lb, &on);
    let spread = |v: &[f32]| { let mut s: Vec<f32> = both.iter().map(|i| v[*i]).collect(); s.sort_by(f32::total_cmp); if s.is_empty() { 0.1 } else { s[s.len() * 95 / 100] - s[s.len() * 5 / 100] } };
    let (ca, cb) = (spread(&la).max(0.02), spread(&lb).max(0.02));
    let contrast = (-(ca / cb).ln().abs() * 0.8).exp();
    let level = (-((mw / mm.max(0.02)).ln().abs() - 0.05).max(0.) * 1.5).exp();
    let mut light = Vec::new();
    if (mw / mm.max(0.02) - 1.).abs() > 0.14 { light.push(format!("yours is {}% {} on the whole", ((mm / mw.max(0.02) - 1.).abs() * 100.).round(), if mm < mw { "darker" } else { "lighter" })) }
    if (ca / cb).ln().abs() > 0.4 { light.push(format!("from dark to light the reference goes {:.1} times as far as yours", ca / cb)) }
    let warm = |v: &[Lab]| both.iter().map(|i| v[*i][2]).sum::<f32>() / both.len().max(1) as f32;
    let (wa, wb) = (warm(&g.want.lab), warm(&g.mine.lab));
    if (wa - wb).abs() > 0.025 { light.push(format!("the reference is {} than yours", if wa > wb { "warmer" } else { "cooler" })) }
    let sum = |f: &dyn Fn(&Zone) -> f32| zones.iter().map(|z| f(z) * z.area).sum::<f32>() / area;
    Insides {
        scores: Scores { shape: 0., colour: sum(&|z| z.colour), detail: sum(&|z| z.detail), light: (0.25 + 0.75 * run.max(0.)) * (0.5 + 0.5 * contrast) * (0.6 + 0.4 * level) },
        colour: colour.into_iter().take(5).map(|c| c.1).collect(),
        detail: detail.into_iter().take(4).map(|c| c.1).collect(),
        light,
        zones: zones.iter().map(|z| (z.name.clone(), json!([score(z.colour), score(z.detail)]))).collect(),
    }
}

/// What both kinds of match say alike.
fn tell(said: &mut Value, faults: &[Fault], more: &Insides, g: &Ground, metre: f32) {
    if !faults.is_empty() { said["shape"] = json!(faults.iter().enumerate().map(|(i, f)| format!("{}. {}", i + 1, f.text)).collect::<Vec<_>>()) }
    if !more.colour.is_empty() { said["colour"] = json!(more.colour) }
    if !more.detail.is_empty() { said["detail"] = json!(more.detail) }
    if !more.light.is_empty() { said["light"] = json!(more.light) }
    let rows = g.widths(10);
    if rows.iter().any(|(_, a, b)| (a - b).abs() > 0.03 * g.high()) {
        said["widths_cm"] = json!({"down": rows.iter().map(|r| near(r.0, 100.)).collect::<Vec<_>>(), "reference": rows.iter().map(|r| cm(r.1 * metre).round()).collect::<Vec<_>>(), "yours": rows.iter().map(|r| cm(r.2 * metre).round()).collect::<Vec<_>>()});
    }
}

/// The reference, mine beside it, and mine with what differs marked: red where only the reference
/// is, blue where only mine is, and the faults by their numbers.
fn draw(g: &Ground, shot: &Photo, faults: &[Fault]) -> Paper {
    let k = (SHOWN as f32 / g.w.max(g.h) as f32).min(1.);
    let to = [((g.w as f32 * k).round() as usize).max(1), ((g.h as f32 * k).round() as usize).max(1)];
    let top = 9;
    let mut p = Paper::new(to[0] * 3 + 8, to[1] + top);
    let small = |v: &[[u8; 4]]| shrink(g.w, g.h, v, to);
    let mask = |on: &[bool]| small(&on.iter().map(|x| if *x { [255; 4] } else { [0, 0, 0, 255] }).collect::<Vec<_>>()).iter().map(|c| c[0]).collect::<Vec<u8>>();
    let (want, mine) = (small(&g.want.px), small(&shot.rgba));
    let (a, b) = (mask(&g.want.on), mask(&g.mine.on));
    let edge = |m: &[u8], i: usize| { let (x, y) = (i % to[0], i / to[0]); m[i] >= 128 && ((x > 0 && m[i - 1] < 128) || (x + 1 < to[0] && m[i + 1] < 128) || (y > 0 && m[i - to[0]] < 128) || (y + 1 < to[1] && m[i + to[0]] < 128)) };
    for i in 0..to[0] * to[1] {
        let (x, y) = ((i % to[0]) as isize, (i / to[0] + top) as isize);
        p.dot(x, y, want[i]);
        // The cut the numbers come from, so that a wrong one is seen.
        if edge(&a, i) { p.dot(x, y, [90, 220, 255, 170]) }
        p.dot(x + to[0] as isize + 4, y, mine[i]);
        let grey = |c: [u8; 4], by: f32| { let l = ((c[0] as f32 * 0.3 + c[1] as f32 * 0.6 + c[2] as f32 * 0.1) * by + 24.) as u8; [l, l, l, c[3]] };
        let x3 = x + 2 * (to[0] as isize + 4);
        p.dot(x3, y, grey(mine[i], 0.6));
        match (a[i] >= 128, b[i] >= 128) {
            (true, false) => p.dot(x3, y, [235, 70, 60, 215]),
            (false, true) => p.dot(x3, y, [70, 130, 255, 200]),
            _ => {}
        }
        if edge(&a, i) { p.dot(x3, y, [255, 214, 90, 230]) }
    }
    for (i, t) in ["REFERENCE", "YOURS", "RED MISSING BLUE TOO MUCH"].iter().enumerate() {
        p.say(t, (i * (to[0] + 4)) as isize + 1, 1, 1, [230, 232, 236, 255]);
    }
    for (i, f) in faults.iter().enumerate().rev() {
        let (x, y) = ((f.at[0] * k) as isize + 2 * (to[0] as isize + 4), (f.at[1] * k) as isize + top as isize);
        let x = x.clamp(2 * (to[0] as isize + 4), p.w as isize - 11);
        let y = y.clamp(top as isize, p.h as isize - 15);
        p.say(&(i + 1).to_string(), x, y, 2, [255, 240, 120, 255]);
    }
    p
}

/// Two pictures, neither of them known in depth: laid over each other by their subjects.
pub fn of_pictures(mine: &(Plate, Cut), plate: &Plate, cut: &Cut) -> Result<Match, String> {
    let c = cut.bounds();
    let (cw, ch) = (c[2] - c[0], c[3] - c[1]);
    let edge = (cw.max(ch) as f32 * 0.06) as usize + 2;
    let crop = [c[0].saturating_sub(edge), c[1].saturating_sub(edge), (c[2] + edge).min(cut.w), (c[3] + edge).min(cut.h)];
    let k = (MEASURED as f32 / (crop[2] - crop[0]).max(crop[3] - crop[1]) as f32).min(1.);
    let to = [(((crop[2] - crop[0]) as f32 * k) as usize).max(8), (((crop[3] - crop[1]) as f32 * k) as usize).max(8)];
    let want = part_of(plate, cut, crop, to);
    let (p, m) = mine;
    let b = m.bounds();
    // Where mine goes: its box on the reference's, then moved and sized a little until most is shared.
    let small = 6usize;
    let test = |s: f32, ox: f32, oy: f32| {
        let (mut both, mut any) = (0u32, 0u32);
        for y in (0..to[1]).step_by(small) {
            for x in (0..to[0]).step_by(small) {
                let (u, v) = ((x as f32 - ox) / s, (y as f32 - oy) / s);
                let on = u >= 0. && v >= 0. && (u as usize) < m.w && (v as usize) < m.h && m.mask[v as usize * m.w + u as usize];
                let w = want.on[y * to[0] + x];
                both += u32::from(on && w);
                any += u32::from(on || w);
            }
        }
        both as f32 / any.max(1) as f32
    };
    let start = ch as f32 * k / (b[3] - b[1]).max(1) as f32;
    let set = |s: f32| (((c[0] + c[2]) as f32 / 2. - crop[0] as f32) * k - (b[0] + b[2]) as f32 / 2. * s, ((c[1] + c[3]) as f32 / 2. - crop[1] as f32) * k - (b[1] + b[3]) as f32 / 2. * s);
    let mut best = (0f32, start, set(start).0, set(start).1);
    best.0 = test(best.1, best.2, best.3);
    for step in [0.08f32, 0.04, 0.02, 0.01, 0.005] {
        for _ in 0..6 {
            let (_, s, ox, oy) = best;
            let d = step * to[1] as f32;
            // Sized about the middle of the picture, so that one move is one change.
            let sized = |n: f32| (n, to[0] as f32 / 2. - (to[0] as f32 / 2. - ox) * n / s, to[1] as f32 / 2. - (to[1] as f32 / 2. - oy) * n / s);
            let tries = [sized(s * (1. + step)), sized(s / (1. + step)), (s, ox + d, oy), (s, ox - d, oy), (s, ox, oy + d), (s, ox, oy - d)];
            let next = tries.par_iter().map(|t| (test(t.0, t.1, t.2), t.0, t.1, t.2)).collect::<Vec<_>>().into_iter().max_by(|a, b| a.0.total_cmp(&b.0)).unwrap_or(best);
            if next.0 <= best.0 + 1e-5 { break }
            best = next;
        }
    }
    let (_, s, ox, oy) = best;
    let side = (1. / s).max(1.) as usize;
    let take = |i: usize| -> ([u8; 4], bool) {
        let (u, v) = (((i % to[0]) as f32 + 0.5 - ox) / s, ((i / to[0]) as f32 + 0.5 - oy) / s);
        let (mut sum, mut n, mut on) = ([0u32; 3], 0u32, 0u32);
        for dy in 0..side { for dx in 0..side {
            let (x, y) = (u + dx as f32 - (side - 1) as f32 / 2., v + dy as f32 - (side - 1) as f32 / 2.);
            if x < 0. || y < 0. || x as usize >= p.w || y as usize >= p.h { continue }
            let j = y as usize * p.w + x as usize;
            (0..3).for_each(|k| sum[k] += p.rgba[j][k] as u32);
            n += 1;
            on += u32::from(m.mask[j]);
        } }
        let there = n > 0 && on * 2 >= n;
        let c = sum.map(|x| x.checked_div(n).unwrap_or(0) as u8);
        ([c[0], c[1], c[2], if there { 255 } else { 0 }], there)
    };
    let (px, on): (Vec<[u8; 4]>, Vec<bool>) = (0..to[0] * to[1]).into_par_iter().map(take).unzip();
    let shot = Photo { w: to[0], h: to[1], rgba: px.clone() };
    let g = Ground { w: to[0], h: to[1], want, mine: Side::new(px, on) };
    // No model, no parts: fifths of the height.
    let names = ["top", "upper", "middle", "lower", "bottom"].map(String::from);
    let (y0, high) = ((c[1] - crop[1]) as f32 * k, g.high());
    let region: Vec<u32> = (0..to[0] * to[1]).map(|i| if g.mine.on[i] { (((i / to[0]) as f32 - y0) / high * 5.).clamp(0., 4.) as u32 } else { u32::MAX }).collect();
    let more = insides(&g, &region, &names);
    let known = Known { part: region.iter().map(|r| if *r == u32::MAX { u32::MAX } else { 0 }).collect(), region: region.clone(), metre: vec![1. / high; to[0] * to[1]] };
    let mut faults: Vec<Fault> = g.only(&known, 1. / high).0.into_iter().map(|o| {
        let size = format!("{}% x {}% of its height", (o.size[0] * 100.).round(), (o.size[1] * 100.).round());
        let place = names.get(o.region as usize).map_or("top", String::as_str);
        if o.want { Fault { key: format!("missing {place} {}", o.colour), weight: o.share, text: format!("the reference has something {size}, mostly {}, at the {place}, and yours nothing there", o.colour), at: o.at } }
        else { Fault { key: format!("extra {place}"), weight: o.share, text: format!("yours stands {size} out of the reference's outline at the {place}"), at: o.at } }
    }).collect();
    faults.truncate(6);
    let meets = g.meets();
    let scores = Scores { shape: 1. - (1. - meets) * 2.2, ..more.scores };
    let mut said = json!({"score": scores.said(), "outline": {"shared": near(meets, 100.), "cut": cut.how, "sure": near(cut.sure.min(m.sure), 100.)}});
    // Widths as shares of the height: there is no size in a picture.
    tell(&mut said, &faults, &more, &g, 0.01 / high * 100.);
    if let Some(w) = said.as_object_mut().and_then(|o| o.remove("widths_cm")) { said["widths_of_height"] = w }
    let unsure: Vec<String> = cut.notes.iter().map(|n| format!("reference: {n}")).chain(m.notes.iter().map(|n| format!("yours: {n}"))).collect();
    if !unsure.is_empty() { said["unsure"] = json!(unsure) }
    said["kept"] = json!({"zones": more.zones, "faults": faults.iter().map(|f| json!([f.key, f.text])).collect::<Vec<_>>()});
    let paper = draw(&g, &shot, &faults);
    Ok(Match { said, paper })
}

/// A file name of its own for each thing matched.
pub fn plain(s: &str) -> String {
    s.chars().map(|c| if c.is_alphanumeric() || matches!(c, '_' | '-') { c } else { '_' }).collect()
}

/// What got better and worse since another look at the same thing.
fn since(now: &Value, then: &Value) -> Value {
    let mut by = Map::new();
    for k in ["all", "shape", "colour", "detail", "light"] {
        let d = now["score"][k].as_i64().unwrap_or(0) - then["score"][k].as_i64().unwrap_or(0);
        if d != 0 { by.insert(k.into(), json!(d)); }
    }
    let list = |v: &Value| -> Vec<(String, String)> { v["kept"]["faults"].as_array().into_iter().flatten().filter_map(|f| Some((f[0].as_str()?.to_string(), f[1].as_str()?.to_string()))).collect() };
    let (a, b) = (list(then), list(now));
    let gone: Vec<&String> = a.iter().filter(|x| b.iter().all(|y| y.0 != x.0)).map(|x| &x.1).take(4).collect();
    let new: Vec<&String> = b.iter().filter(|x| a.iter().all(|y| y.0 != x.0)).map(|x| &x.1).take(4).collect();
    let mut zones = (Vec::new(), Vec::new());
    for (n, v) in now["kept"]["zones"].as_object().into_iter().flatten() {
        for (i, what) in ["colour", "detail"].iter().enumerate() {
            let Some(d) = v[i].as_i64().zip(then["kept"]["zones"][n][i].as_i64()).map(|(a, b)| a - b) else { continue };
            if d >= 8 { zones.0.push((d, format!("{n} {what} +{d}"))) } else if d <= -8 { zones.1.push((-d, format!("{n} {what} {d}"))) }
        }
    }
    let mut out = json!({"score": by});
    for (k, mut z, f) in [("better", zones.0, gone.iter().map(|x| format!("gone: {x}")).collect::<Vec<_>>()), ("worse", zones.1, new.iter().map(|x| format!("new: {x}")).collect::<Vec<_>>())] {
        z.sort_by_key(|x| std::cmp::Reverse(x.0));
        let all: Vec<String> = f.into_iter().chain(z.into_iter().take(4).map(|z| z.1)).collect();
        if !all.is_empty() { out[k] = json!(all) }
    }
    out
}

impl Service {
    fn picture(root: &Path, rel: &str) -> Result<Vec<u8>, Value> {
        std::fs::read(inside(root, rel)?).map_err(|e| fail(format!("{rel}: {e}")))
    }

    /// The match itself, kept beside the others of its thing for the next to be compared with.
    pub(crate) fn matched(&self, root: &Path, req: &Value) -> Result<(Value, Paper), Value> {
        let rel_ref = s(req, "reference").ok_or_else(|| fail("match needs reference: a picture in the worktree"))?;
        let bytes = Self::picture(root, rel_ref)?;
        let mask = s(req, "mask").map(|m| Self::picture(root, m)).transpose()?;
        let want = cut_of(&bytes, req, mask.as_deref()).map_err(|e| fail(format!("{rel_ref}: {e}")))?;
        let model = s(req, "path").or(s(req, "recipe"));
        let hash = |b: &[u8]| blake3::hash(b).to_hex()[..12].to_string();
        // What of the request the camera hangs on, and which way of looking this is.
        let asked = json!(["box", "polygon", "mask", "landmarks", "turn", "tilt", "lens", "clip", "time"].map(|k| req[k].clone()).into_iter().chain([json!(crate::cache::ENGINE_VERSION)]).collect::<Vec<_>>());
        let (mut m, name) = if let Some(mine) = s(req, "mine") {
            let b = Self::picture(root, mine)?;
            let c = cut_of(&b, &req["mine_says"], None).map_err(|e| fail(format!("{mine}: {e}")))?;
            let stem = Path::new(mine).file_stem().and_then(|x| x.to_str()).unwrap_or("picture").to_string();
            let mut m = of_pictures(&c, &want.0, &want.1).map_err(fail)?;
            m.said["of"] = json!(hash(&b));
            (m, stem)
        } else {
            let rel = model.ok_or_else(|| fail("match needs what is yours: path (a recipe or a .glb) and asset, or mine (a finished picture)"))?;
            let b = self.thing(root, rel, s(req, "asset").or(s(req, "figure")))?;
            let file = format!(".relay-art/match/{}.json", plain(&b.name));
            let last: Option<Value> = inside(root, &file).ok().and_then(|p| std::fs::read(p).ok()).and_then(|b| serde_json::from_slice(&b).ok());
            // Another look at the same reference, asked the same: with the same camera, as far as may be.
            let looks = last.as_ref().and_then(|l| l["looks"].as_array()).cloned().unwrap_or_default();
            let mut same = looks.iter().rev().filter(|x| x["reference"] == json!(hash(&bytes)) && x["kept"]["asked"] == asked);
            let of = json!(crate::cache::hex(&b.key)[..12]);
            let known = same.clone().find(|x| x["of"] == of).and_then(|x| Some((as_aim(&x["kept"]["aim"])?, x["kept"]["other"].as_array().and_then(|o| Some((as_aim(&o[0])?, o[1].as_f64()? as f32))))));
            let before = same.next().and_then(|x| as_aim(&x["kept"]["aim"]));
            let mut m = of_body(&b, &want.0, &want.1, &Asked { says: req, moment: moment(&b, req), before, known }).map_err(fail)?;
            m.said["kept"]["asked"] = asked.clone();
            m.said["of"] = json!(crate::cache::hex(&b.key)[..12]);
            (m, b.name.clone())
        };
        m.said["reference"] = json!(hash(&bytes));
        // ---- beside the last ones
        let file = format!(".relay-art/match/{}.json", plain(&name));
        let path = inside(root, &file)?;
        let mut all: Value = std::fs::read(&path).ok().and_then(|b| serde_json::from_slice(&b).ok()).filter(|v: &Value| v["looks"].is_array()).unwrap_or_else(|| json!({"looks": []}));
        let looks = all["looks"].as_array_mut().expect("looks");
        let id = looks.last().and_then(|l| l["id"].as_u64()).unwrap_or(0) + 1;
        let then = match req.get("against") {
            Some(a) if a.is_u64() => Some(looks.iter().find(|l| l["id"] == *a).cloned().ok_or_else(|| fail(format!("no match {a} of {name}; there are {}", looks.iter().map(|l| l["id"].to_string()).collect::<Vec<_>>().join(", "))))?),
            Some(a) if *a == json!(false) => None,
            Some(a) if !a.is_null() => return Err(fail("against is the id of an earlier match (its answer says it), or false")),
            _ => looks.iter().rev().find(|l| l["reference"] == m.said["reference"] && l["of"] != m.said["of"]).cloned(),
        };
        if let Some(t) = then {
            let mut d = since(&m.said, &t);
            d["against"] = t["id"].clone();
            m.said["since"] = d;
        }
        // The same thing against the same picture is the same look.
        let same = looks.iter().position(|l| l["reference"] == m.said["reference"] && l["of"] == m.said["of"]);
        m.said["id"] = same.map_or(json!(id), |i| looks[i]["id"].clone());
        let mut keep = m.said.clone();
        keep["with"] = json!(rel_ref);
        if let Some(i) = same { looks.remove(i); }
        looks.push(keep);
        let n = looks.len();
        looks.drain(..n.saturating_sub(12));
        write_atomic(&path, all.to_string().as_bytes()).map_err(|e| fail(format!("{file}: {e}")))?;
        let mut said = m.said;
        if let Some(o) = said.as_object_mut() { for k in ["kept", "of", "reference"] { o.remove(k); } }
        said["name"] = json!(name);
        Ok((said, m.paper))
    }

    pub(crate) fn op_match(&self, root: &Path, req: &Value) -> Answer {
        let (mut v, paper) = self.matched(root, req)?;
        let out = format!(".relay-art/match/{}.png", plain(v["name"].as_str().unwrap_or("match")));
        if let Some(o) = v.as_object_mut() { o.remove("name"); }
        let png = paper.png();
        write_atomic(&inside(root, &out)?, &png).map_err(|e| fail(format!("{out}: {e}")))?;
        v["path"] = json!(out);
        v["tokens"] = json!(paper.tokens());
        if req.get("inline") == Some(&json!(true)) {
            v["png_base64"] = json!(crate::service::base64_lite::encode(&png));
        }
        Ok(v)
    }
}

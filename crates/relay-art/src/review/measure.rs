//! `art_query` for parts: the gap between two of them (`fit`), the same over a clip (`sweep`), what
//! a thing is made of (`parts`), a body's own measures (`sizes`), what differs left and right
//! (`sym`) and what a camera sees of a part (`see`). In and out are told by winding numbers, so an
//! open plate, a fold or a shell inside a shell reads as it is.

use super::body::{amounts, sprinkle, Body, Kind, Stand};
use super::see::{self, NONE};
use crate::render::eye::View;
use crate::rig::{Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Winding;
use serde_json::{json, Value};

pub const QUESTIONS: &str = "fit, sweep, parts, sizes, sym, see";

pub fn mm(x: f32) -> f64 {
    near(x * 1e3, 10.)
}

/// Rounded so that it is said short: `by` 10 is one place after the point.
pub fn near(x: f32, by: f64) -> f64 {
    (x as f64 * by).round() / by
}

pub fn cm(x: f32) -> f64 {
    near(x * 100., 10.)
}

pub fn at3(p: V3) -> [f64; 3] {
    p.map(|x| near(x, 1e3))
}

/// One side of a question, ready to be asked.
pub struct Side {
    pub tree: Bvh,
    pub round: Winding,
    pub points: Vec<(V3, V3, u32)>,
    tris: Vec<u32>,
}

impl Side {
    pub fn new(s: &Stand, tris: Vec<u32>, points: usize) -> Side {
        let t = s.tris(&tris);
        let points = sprinkle(&t, points);
        Side { round: Winding::new(t.clone()), tree: Bvh::new(t), points, tris }
    }

    pub fn of(b: &Body, s: &Stand, parts: &[usize], points: usize) -> Side {
        Side::new(s, parts.iter().flat_map(|p| b.parts[*p].tris.iter().copied()).collect(), points)
    }
}

/// How one thing lies on another.
#[derive(Debug, Clone, Default)]
pub struct Gap {
    /// Metres; below nothing is inside it.
    pub min: f32,
    pub median: f32,
    pub max: f32,
    /// The share of its surface inside the other, and the deepest.
    pub sunk: f32,
    pub at: V3,
    /// The triangle of each at the closest or deepest place.
    pub tris: (u32, u32),
}

/// How `a` lies on `b`: by `a`'s points that look at `b`, or are in it.
pub fn gap(a: &Side, b: &Side) -> Option<Gap> {
    let all: Vec<(f32, V3, u32, u32, bool)> = a.points.par_iter().with_min_len(64).filter_map(|(p, n, t)| {
        let (d, q, hit) = b.tree.nearest(*p, f32::MAX)?;
        let inside = b.round.inside(*p);
        let to = sub(q, *p);
        // A plate's outer side has its own thickness between it and what it lies on.
        let faces = d < 1e-5 || dot(to, *n) > 0.2 * d;
        (inside || faces).then_some((if inside { -d } else { d }, *p, a.tris[*t as usize], b.tris[hit as usize], inside))
    }).collect();
    let mut by: Vec<f32> = all.iter().map(|x| x.0).collect();
    by.sort_by(f32::total_cmp);
    let worst = all.iter().min_by(|x, y| x.0.total_cmp(&y.0))?;
    let sunk = all.iter().filter(|x| x.4).count() as f32 / a.points.len().max(1) as f32;
    Some(Gap { min: worst.0, median: by[by.len() / 2], max: by[by.len() - 1], sunk, at: worst.1, tris: (worst.2, worst.3) })
}

/// A figure with only some of its faces, for posing many times.
pub fn light(f: &Figure, keep: impl Fn(usize) -> bool) -> Figure {
    let mut m = f.mesh.clone();
    m.layers.retain(|l| matches!(l.name.as_str(), "was"));
    m.set_layer("tri", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new((0..m.faces() as u32).collect())));
    Figure { name: f.name.clone(), joints: f.joints.clone(), mesh: m, skin: f.skin.clone(), mats: f.mats.clone(), morphs: f.morphs.clone(), ..Default::default() }.with_faces(keep)
}

/// Times of a clip, no more than `most`, its last among them.
pub fn times(c: &Clip, most: usize) -> Vec<f32> {
    let n = c.frames.len().clamp(1, most.max(1));
    (0..n).map(|i| if n == 1 { 0. } else { c.length() * i as f32 / (n - 1) as f32 }).collect()
}

fn text<'a>(q: &'a Value, k: &str) -> Option<&'a str> {
    q.get(k).and_then(Value::as_str)
}

fn two(q: &Value, k: &str) -> Result<[String; 2], String> {
    let v: Vec<String> = q[k].as_array().into_iter().flatten().filter_map(|x| x.as_str().map(str::to_string)).collect();
    <[String; 2]>::try_from(v).map_err(|_| format!("{k} is two parts, as {{\"{k}\": [\"plate_l\", \"body\"]}}; {{\"parts\": true}} lists them"))
}

/// The time asked for, and its clip; the first clip's with only a time.
pub fn moment<'a>(b: &'a Body, q: &'a Value) -> Option<(&'a str, f32)> {
    let time = q.get("time").and_then(Value::as_f64).unwrap_or(0.) as f32;
    text(q, "clip").map(|c| (c, time)).or_else(|| q.get("time").and(b.figure.as_ref()).and_then(|f| f.clips.first()).map(|c| (c.name.as_str(), time)))
}

/// Answers one of [`QUESTIONS`] about a body; `None` when it asks none of them.
pub fn ask(b: &Body, q: &Value) -> Option<Result<Value, String>> {
    let has = |k: &str| q.get(k).is_some_and(|v| !v.is_null() && v != &json!(false));
    Some(if has("fit") { fit(b, q) } else if has("sweep") { sweep(b, q) } else if has("parts") { Ok(parts(b, q)) } else if has("sizes") { sizes(b) } else if has("sym") { sym(b, q) } else if has("see") { look(b, q) } else { return None })
}

/// Which part and place of the body a triangle is.
fn spot(b: &Body, t: u32) -> String {
    let p = &b.parts[b.part[t as usize] as usize];
    if b.figure.is_some() { format!("{} at {}", p.name, b.regions[b.region[t as usize] as usize]) } else { p.name.clone() }
}

fn said(b: &Body, g: &Gap) -> Value {
    let mut v = json!({"min_mm": mm(g.min), "median_mm": mm(g.median), "max_mm": mm(g.max), "sunk": near(g.sunk, 1e3), "at": at3(g.at)});
    v["where"] = json!(format!("{} on {}", spot(b, g.tris.0), spot(b, g.tris.1)));
    v
}

fn fit(b: &Body, q: &Value) -> Result<Value, String> {
    let [na, nb] = two(q, "fit")?;
    let (pa, pb) = (b.find(&na)?, b.find(&nb)?);
    if pa.iter().any(|p| pb.contains(p)) {
        return Err(format!("{na} and {nb} are the same part, or one holds the other"));
    }
    let s = b.stand(moment(b, q))?;
    let (a, c) = (Side::of(b, &s, &pa, 3000), Side::of(b, &s, &pb, 6000));
    let g = gap(&a, &c).ok_or_else(|| format!("{na} or {nb} has no surface"))?;
    let mut v = said(b, &g);
    // The other way round: skin that comes out through a plate is in the plate, not the plate in it.
    if let Some(r) = gap(&c, &a).filter(|r| r.sunk > 0. && r.min < -2e-4) {
        v["through"] = json!({"what": spot(b, r.tris.0), "deep_mm": mm(-r.min), "at": at3(r.at)});
    }
    Ok(json!({"fit": v}))
}

/// The closest two sets of parts come over a clip: the time, metres (below nothing is in it), where.
pub struct Swept {
    pub time: f32,
    pub least: f32,
    pub gap: Gap,
    pub track: Vec<(f32, f32)>,
}

pub fn swept(b: &Body, c: &Clip, pa: &[usize], pb: &[usize], most: usize, points: usize) -> Option<Swept> {
    let f = b.figure.as_ref()?;
    let some = light(f, |t| { let p = b.part[t] as usize; pa.contains(&p) || pb.contains(&p) });
    let was = some.mesh.u32s("tri")?.to_vec();
    let (mut ta, mut tb) = (Vec::new(), Vec::new());
    was.iter().enumerate().for_each(|(t, w)| if pa.contains(&(b.part[*w as usize] as usize)) { ta.push(t as u32) } else { tb.push(t as u32) });
    let all: Vec<(f32, Gap)> = times(c, most).par_iter().filter_map(|t| {
        let mesh = relay_mesh::Mesh { positions: std::sync::Arc::new(some.posed(&c.at(*t), &amounts(c, *t))), ..some.mesh.clone() };
        let s = Stand { mesh, bones: Vec::new() };
        let (a, d) = (Side::new(&s, ta.clone(), points), Side::new(&s, tb.clone(), points));
        let (x, y) = (gap(&a, &d)?, gap(&d, &a));
        // Whichever is deeper in the other, or comes closer to it.
        let mut g = match y { Some(y) if y.min < x.min => Gap { tris: (y.tris.1, y.tris.0), ..y }, _ => x };
        g.tris = (was[g.tris.0 as usize], was[g.tris.1 as usize]);
        Some((*t, g))
    }).collect();
    let (time, gap) = all.iter().min_by(|a, b| a.1.min.total_cmp(&b.1.min)).cloned()?;
    Some(Swept { time, least: gap.min, gap, track: all.iter().map(|(t, g)| (*t, g.min)).collect() })
}

fn sweep(b: &Body, q: &Value) -> Result<Value, String> {
    let [na, nb] = two(q, "sweep")?;
    let (pa, pb) = (b.find(&na)?, b.find(&nb)?);
    if pa.iter().any(|p| pb.contains(p)) {
        return Err(format!("{na} and {nb} are the same part, or one holds the other"));
    }
    let f = b.figure.as_ref().ok_or_else(|| format!("{} has no bones: ask `fit`", b.name))?;
    if f.clips.is_empty() {
        return Err(format!("{} has no clips: ask `fit`", b.name));
    }
    let clips: Vec<&Clip> = match text(q, "clip") {
        Some(_) => { b.stand(moment(b, q))?; f.clips.iter().filter(|c| Some(c.name.as_str()) == text(q, "clip")).collect() }
        None => f.clips.iter().collect(),
    };
    // Every frame of one clip, or enough of each of many.
    let most = if clips.len() == 1 { 120 } else { (240 / clips.len()).clamp(12, 60) };
    let mut rows = Vec::new();
    for c in clips {
        let Some(s) = swept(b, c, &pa, &pb, most, 1200) else { continue };
        let mut v = json!({"clip": c.name, "least_mm": mm(s.least), "time": near(s.time, 100.), "at": at3(s.gap.at), "where": format!("{} on {}", spot(b, s.gap.tris.0), spot(b, s.gap.tris.1))});
        if s.gap.sunk > 0. {
            v["sunk"] = json!(near(s.gap.sunk, 1e3));
        }
        let few = s.track.len().div_ceil(9).max(1);
        v["track_mm"] = json!(s.track.iter().step_by(few).map(|(_, d)| mm(*d)).collect::<Vec<_>>());
        rows.push((s.least, v));
    }
    rows.sort_by(|a, b| a.0.total_cmp(&b.0));
    let more = rows.len().saturating_sub(8);
    let mut v = json!({"sweep": rows.into_iter().take(8).map(|r| r.1).collect::<Vec<_>>()});
    if more > 0 {
        v["more"] = json!(format!("{more} clips keep further off"));
    }
    Ok(v)
}

pub fn box_of(s: &Stand, tris: &[u32]) -> (V3, V3) {
    tris.iter().flat_map(|t| s.tri(*t as usize)).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))))
}

fn parts(b: &Body, q: &Value) -> Value {
    let s = b.stand(None).expect("at rest");
    let want = text(q, "parts").and_then(|w| b.find(w).ok());
    let mut rows: Vec<Value> = Vec::new();
    for (i, p) in b.parts.iter().enumerate().filter(|(i, p)| !p.tris.is_empty() && want.as_ref().is_none_or(|w| w.contains(i))) {
        let (lo, hi) = box_of(&s, &p.tris);
        let size: [f64; 3] = std::array::from_fn(|k| cm(hi[k] - lo[k]));
        let held = p.bone.and_then(|j| b.figure.as_ref().map(|f| f.joints[j].name.clone())).unwrap_or_else(|| if b.figure.is_some() { "skin".into() } else { String::new() });
        let _ = i;
        rows.push(json!([p.name, p.mat, p.tris.len(), size, at3(mul(add(lo, hi), 0.5)), p.span.as_ref().map(|s| s.line), held]));
    }
    let more = rows.len().saturating_sub(80);
    rows.truncate(80);
    let mut v = json!({"columns": ["part", "material", "tris", "size_cm", "middle_m", "line", "held_by"], "parts": rows});
    if more > 0 {
        v["more"] = json!(more);
    }
    v
}

/// The tape round some triangles where a plane cuts them: metres round their convex outline.
pub fn girth(tris: impl Iterator<Item = [V3; 3]>, at: V3, way: V3) -> f32 {
    let n = unit(way);
    let u = unit(cross(n, if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
    let v = cross(n, u);
    let mut pts: Vec<[f32; 2]> = Vec::new();
    for t in tris {
        let d = t.map(|p| dot(sub(p, at), n));
        for k in 0..3 {
            let (a, b) = (k, (k + 1) % 3);
            if (d[a] > 0.) != (d[b] > 0.) {
                let p = sub(add(t[a], mul(sub(t[b], t[a]), d[a] / (d[a] - d[b]))), at);
                pts.push([dot(p, u), dot(p, v)]);
            }
        }
    }
    pts.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    pts.dedup();
    if pts.len() < 3 {
        return 0.;
    }
    let turn = |o: [f32; 2], a: [f32; 2], b: [f32; 2]| (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
    let half = |it: &mut dyn Iterator<Item = &[f32; 2]>| {
        let mut h: Vec<[f32; 2]> = Vec::new();
        for p in it {
            while h.len() >= 2 && turn(h[h.len() - 2], h[h.len() - 1], *p) <= 0. { h.pop(); }
            h.push(*p);
        }
        h.pop();
        h
    };
    let mut hull = half(&mut pts.iter());
    hull.extend(half(&mut pts.iter().rev()));
    (0..hull.len()).map(|i| { let (a, b) = (hull[i], hull[(i + 1) % hull.len()]); (a[0] - b[0]).hypot(a[1] - b[1]) }).sum()
}

/// Heights and spans of a body at rest that a sketch shows too, in metres.
pub struct Marks(pub Vec<(&'static str, V3)>);

/// Named places of a body in a pose: joints, and the top of its head, its chin and its soles off its skin.
pub fn marks(b: &Body, s: &Stand) -> Marks {
    let Some(f) = &b.figure else { return Marks(Vec::new()) };
    let bone = |name: &str| f.joints.iter().position(|j| crate::rig::moved::plain(&j.name) == name).map(|j| s.bones[j].t);
    let mut out: Vec<(&'static str, V3)> = Vec::new();
    // What is of the head, by its own way up.
    if let (Some(head), Some(neck)) = (bone("head"), bone("neck_01")) {
        let up = unit(sub(head, neck));
        let up = if len(up) > 0.5 { up } else { [0., 0., 1.] };
        let of = |t: &u32| b.regions[b.region[*t as usize] as usize] == "head";
        let hair = |p: &super::body::Piece| ["hair", "lash", "brow", "beard"].iter().any(|w| p.mat.to_lowercase().contains(w));
        let own = || b.parts.iter().filter(|p| p.kind == Kind::Own && !hair(p)).flat_map(|p| p.tris.iter()).filter(|t| of(t)).flat_map(|t| s.tri(*t as usize));
        if let Some(top) = own().max_by(|a, b| dot(*a, up).total_cmp(&dot(*b, up))) {
            out.push(("head_top", top));
            // The chin: the lowest point of the front half of the face, near the middle.
            let rest = b.stand(None).expect("at rest");
            let front: Vec<(V3, V3)> = b.parts.iter().filter(|p| p.kind == Kind::Own && !hair(p)).flat_map(|p| p.tris.iter()).filter(|t| of(t)).flat_map(|t| { let (a, c) = (rest.tri(*t as usize), s.tri(*t as usize)); [0, 1, 2].map(|k| (a[k], c[k])) }).collect();
            let ahead = front.iter().map(|p| p.0[1]).fold(f32::MAX, f32::min);
            let high = front.iter().map(|p| p.0[2]).fold(f32::MIN, f32::max);
            let deep = front.iter().map(|p| p.0[1]).fold(f32::MIN, f32::max) - ahead;
            let mid = front.iter().map(|p| p.0[0]).sum::<f32>() / front.len().max(1) as f32;
            if let Some(chin) = front.iter().filter(|p| p.0[1] < ahead + deep * 0.3 && (p.0[0] - mid).abs() < 0.02 + deep * 0.1 && p.0[2] < high - deep * 0.5).min_by(|a, b| a.0[2].total_cmp(&b.0[2])) {
                out.push(("chin", chin.1));
            }
        }
        out.push(("neck", neck));
    }
    for (name, joint) in [("shoulder_l", "upperarm_l"), ("shoulder_r", "upperarm_r"), ("elbow_l", "lowerarm_l"), ("elbow_r", "lowerarm_r"), ("wrist_l", "hand_l"), ("wrist_r", "hand_r"), ("pelvis", "pelvis"), ("hip_l", "thigh_l"), ("hip_r", "thigh_r"), ("knee_l", "calf_l"), ("knee_r", "calf_r"), ("ankle_l", "foot_l"), ("ankle_r", "foot_r")] {
        if let Some(p) = bone(joint) {
            out.push((name, p));
        }
    }
    for (name, place) in [("sole_l", "foot_l"), ("sole_r", "foot_r")] {
        let of = |t: &u32| b.regions[b.region[*t as usize] as usize] == place;
        let mut low: Option<V3> = None;
        let (mut mid, mut n) = ([0f32; 3], 0f32);
        for p in (0..b.part.len() as u32).filter(of).flat_map(|t| s.tri(t as usize)) {
            if low.is_none_or(|l| p[2] < l[2]) { low = Some(p) }
            mid = add(mid, p);
            n += 1.;
        }
        if let Some(l) = low { out.push((name, [mid[0] / n, mid[1] / n, l[2]])) }
    }
    Marks(out)
}

impl Marks {
    pub fn get(&self, name: &str) -> Option<V3> {
        self.0.iter().find(|m| m.0 == name).map(|m| m.1)
    }
}

fn sizes(b: &Body) -> Result<Value, String> {
    let f = b.figure.as_ref().ok_or_else(|| format!("{} is no body: {{\"bbox\": \"{}\"}} or {{\"parts\": true}} say its sizes", b.name, b.name))?;
    let s = b.stand(None)?;
    let m = marks(b, &s);
    let skin: Vec<u32> = b.find("body").map(|p| p.iter().flat_map(|i| b.parts[*i].tris.iter().copied()).collect()).unwrap_or_default();
    let tris = if skin.is_empty() { (0..b.part.len() as u32).collect() } else { skin };
    let (lo, hi) = box_of(&s, &tris);
    let mut v = serde_json::Map::new();
    let mut put = |k: &str, x: Option<f32>| if let Some(x) = x.filter(|x| x.is_finite() && *x > 0.) { v.insert(k.into(), json!(cm(x))); };
    let far = |a: &str, c: &str| Some(len(sub(m.get(a)?, m.get(c)?)));
    let high = |a: &str| Some(m.get(a)?[2] - lo[2]);
    put("height", Some(hi[2] - lo[2]));
    let head = m.get("head_top").zip(m.get("chin")).map(|(a, c)| a[2] - c[2]);
    put("head", head);
    for (k, a) in [("chin_up", "chin"), ("shoulder_up", "shoulder_l"), ("hip_up", "hip_l"), ("knee_up", "knee_l"), ("ankle_up", "ankle_l")] { put(k, high(a)); }
    put("shoulders_apart", far("shoulder_l", "shoulder_r"));
    put("hips_apart", far("hip_l", "hip_r"));
    put("upper_arm", far("shoulder_l", "elbow_l"));
    put("forearm", far("elbow_l", "wrist_l"));
    put("thigh", far("hip_l", "knee_l"));
    put("shin", far("knee_l", "ankle_l"));
    // Tape measures, across each bone at its middle.
    let g = &s.bones;
    let mut round = serde_json::Map::new();
    // Skin under a garment is not there to be measured: the tape goes over the clothes.
    let dressed: Vec<u32> = b.parts.iter().filter(|p| p.kind == Kind::Cloth).flat_map(|p| p.tris.iter().copied()).collect();
    let over = !dressed.is_empty();
    let tris: Vec<u32> = tris.into_iter().chain(dressed).collect();
    let bone = |name: &str| f.joints.iter().position(|j| crate::rig::moved::plain(&j.name) == name);
    let arm = |p: &str| ["upperarm", "forearm", "hand", "shoulder"].iter().any(|w| p.starts_with(w));
    for (name, from, to, at, limb) in [("neck", "neck_01", "head", 0.5, ""), ("chest", "spine_03", "neck_01", 0.35, ""), ("waist", "spine_01", "spine_03", 0.35, ""), ("hips", "pelvis", "spine_01", -0.6, ""), ("upper_arm", "upperarm_l", "lowerarm_l", 0.5, "upperarm_l"), ("forearm", "lowerarm_l", "hand_l", 0.3, "forearm_l"), ("wrist", "lowerarm_l", "hand_l", 0.93, "forearm_l"), ("thigh", "thigh_l", "calf_l", 0.3, "thigh_l"), ("calf", "calf_l", "foot_l", 0.3, "shin_l"), ("ankle", "calf_l", "foot_l", 0.88, "shin_l")] {
        let (Some(a), Some(c)) = (bone(from), bone(to)) else { continue };
        let way = sub(g[c].t, g[a].t);
        let p = add(g[a].t, mul(way, at));
        let mine = |t: &&u32| { let r = b.regions[b.region[**t as usize] as usize].as_str(); if limb.is_empty() { !arm(r) } else { r == limb || (limb.starts_with("upper") && r.starts_with("shoulder") && r.ends_with("_l")) } };
        let x = girth(tris.iter().filter(mine).map(|t| s.tri(*t as usize)), p, way);
        if x > 0. { round.insert(name.into(), json!(cm(x))); }
    }
    let mut out = json!({"sizes_cm": v, "round_cm": round});
    if over {
        out["round_is"] = json!("over the clothes");
    }
    if let Some(h) = head.filter(|h| *h > 0.) {
        out["heads_tall"] = json!(near((hi[2] - lo[2]) / h, 100.));
    }
    Ok(out)
}

fn sym(b: &Body, q: &Value) -> Result<Value, String> {
    let s = b.stand(None)?;
    let want = match text(q, "sym").filter(|w| !matches!(*w, "all" | "true")) { Some(w) => b.find(w)?, None => (0..b.parts.len()).collect() };
    let (lo, hi) = s.mesh.bounds().ok_or("nothing to mirror")?;
    // A body is mirrored across x = 0; a thing across its own middle, unless it stands on 0.
    let mid = (lo[0] + hi[0]) / 2.;
    let axis = q.get("x").and_then(Value::as_f64).map_or(if b.figure.is_some() || mid.abs() < 0.01 * (hi[0] - lo[0]) { 0. } else { mid }, |x| x as f32);
    let all: Vec<u32> = (0..b.part.len() as u32).collect();
    let tree = Bvh::new(s.tris(&all));
    let tol = q.get("near").and_then(Value::as_f64).unwrap_or(0.002) as f32;
    let mut rows: Vec<(f32, Value)> = want.par_iter().filter(|p| !b.parts[**p].tris.is_empty()).filter_map(|p| {
        let pts = sprinkle(&s.tris(&b.parts[*p].tris), 1500);
        let off: Vec<(f32, V3)> = pts.iter().filter_map(|(p, _, _)| tree.nearest([2. * axis - p[0], p[1], p[2]], f32::MAX).map(|(d, ..)| (d, *p))).collect();
        let worst = off.iter().copied().max_by(|a, b| a.0.total_cmp(&b.0))?;
        let share = off.iter().filter(|x| x.0 > tol).count() as f32 / off.len() as f32;
        (worst.0 > tol).then(|| (worst.0 * share, json!({"part": b.parts[*p].name, "most_mm": mm(worst.0), "share": near(share, 100.), "at": at3(worst.1)})))
    }).collect();
    rows.sort_by(|a, b| b.0.total_cmp(&a.0));
    let more = rows.len().saturating_sub(12);
    let mut v = json!({"sym": {"across_x": axis, "same": rows.is_empty(), "differ": rows.into_iter().take(12).map(|r| r.1).collect::<Vec<_>>()}});
    if more > 0 {
        v["sym"]["more"] = json!(more);
    }
    Ok(v)
}

fn num(q: &Value, k: &str, or: f32) -> f32 {
    q.get(k).and_then(Value::as_f64).map_or(or, |x| x as f32)
}

fn point(q: &Value, k: &str) -> Option<V3> {
    let a = q.get(k)?.as_array()?;
    (a.len() == 3).then(|| std::array::from_fn(|i| a[i].as_f64().unwrap_or(0.) as f32))
}

fn look(b: &Body, q: &Value) -> Result<Value, String> {
    let s = b.stand(moment(b, q))?;
    const N: usize = 640;
    let v = View { turn: num(q, "turn", 0.), tilt: num(q, "tilt", 5.), from: point(q, "from"), to: point(q, "to"), lens: num(q, "lens", 50.).clamp(5., 600.), ..View::default() };
    let eye = see::around(s.mesh.positions.iter().copied(), &v, [N, N]);
    let g = see::seen(&s, &eye, [N, N], None, None);
    let front = |t: u32| b.parts[b.part[t as usize] as usize].name.clone();
    if let Some(p) = point(q, "see") {
        let c = eye.see(p);
        let z = eye.far(p);
        if !(0. ..1.).contains(&c[0]) || !(0. ..1.).contains(&c[1]) || z <= 0. {
            return Ok(json!({"see": {"seen": false, "why": "outside the picture"}}));
        }
        let i = (c[1] * N as f32) as usize * N + (c[0] * N as f32) as usize;
        let hid = g.tri[i] != NONE && g.z[i] < z - (0.002 + eye.pixel(N, z) * 2.);
        let mut out = json!({"see": {"seen": !hid, "picture": [near(c[0], 1e3), near(c[1], 1e3)]}});
        if hid { out["see"]["behind"] = json!(front(g.tri[i])) }
        return Ok(out);
    }
    let what = text(q, "see").ok_or("see is a part or a point [x, y, z]; turn and tilt, or from and to, put the camera")?;
    let of = b.find(what)?;
    let mine = |t: u32| of.contains(&(b.part[t as usize] as usize));
    let alone = see::seen(&s, &eye, [N, N], Some(&mine), None);
    let whole = alone.tri.iter().filter(|t| **t != NONE).count();
    let seen = g.tri.iter().filter(|t| **t != NONE && mine(**t)).count();
    let mut over: std::collections::BTreeMap<String, usize> = Default::default();
    g.tri.iter().zip(&alone.tri).filter(|(a, m)| **m != NONE && **a != NONE && !mine(**a)).for_each(|(a, _)| *over.entry(front(*a)).or_default() += 1);
    let mut over: Vec<(String, usize)> = over.into_iter().collect();
    over.sort_by_key(|x| std::cmp::Reverse(x.1));
    let body = g.tri.iter().filter(|t| **t != NONE).count().max(1);
    let round = |x: f32| near(x, 1e3);
    let mut out = json!({"see": {"part": what, "seen": seen > 0, "pixels_at_640": seen, "of_what_is_seen": round(seen as f32 / body as f32), "of_itself": round(seen as f32 / whole.max(1) as f32)}});
    if !over.is_empty() {
        out["see"]["behind"] = json!(over.iter().take(3).map(|(n, c)| format!("{n} {}%", (c * 100 / whole.max(1)))).collect::<Vec<_>>());
    }
    Ok(out)
}

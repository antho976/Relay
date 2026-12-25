//! `art_trace`: lines drawn on a picture, laid on a body. The camera the picture was seen from is found from where a few
//! joints are in it, a ray goes through each place of a line, and what it meets is said as a place of the body
//! (`spine_04:.4@22`), as `f.line`, `f.cord`, `f.panel` and `at=` take it. So a design is copied off a drawing, not guessed.

use super::cut::Plate;
use super::s;
use crate::render::eye::{Eye, View};
use crate::rig::math::Trs;
use crate::rig::{globals, Figure};
use crate::service::{fail, inside, write_atomic, Service};
use crate::star_lines::{look, says};
use crate::view::{self, Sheet};
use crate::want::{enough, Left, Want};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde_json::{json, Map, Value};
use std::cell::RefCell;
use std::path::Path;

/// How near, in metres, a place said from another bone than its own has to come out.
const SAME: f32 = 0.0015;
/// Metres between two places of a line at most, and how far a jump is another limb.
const STEP: f32 = 0.035;
const JUMP: f32 = 0.07;

/// A line on the picture: its points, and which are corners.
type Drawn = Vec<([f32; 2], bool)>;

/// A joint, or a place off it, and where it is in the picture: across in shares of its height, and down.
struct Pin { name: String, at: V3, seen: [f64; 2] }

/// Where the camera is, which way it looks (degrees round and up) and the natural log of its lens.
type Aim = [f64; 6];

fn ways(a: &Aim) -> [[f64; 3]; 3] {
    let ((st, ct), (sp, cp)) = (a[3].to_radians().sin_cos(), a[4].to_radians().sin_cos());
    ([[ct, st, 0.], [-st * sp, ct * sp, cp], [st * cp, -ct * cp, sp]]) as [[f64; 3]; 3]
}

/// Where a point is seen: as a pin's `seen`. `wide` is the picture's width over its height.
fn seen(a: &Aim, wide: f64, p: V3) -> [f64; 2] {
    let [right, up, back] = ways(a);
    let q: [f64; 3] = std::array::from_fn(|k| f64::from(p[k]) - a[k]);
    let on = |v: [f64; 3]| q[0] * v[0] + q[1] * v[1] + q[2] * v[2];
    let half = 18. / a[5].exp() / wide.max(1.);
    let z = (-on(back)).max(1e-3);
    [wide / 2. + on(right) / z / half / 2., 0.5 - on(up) / z / half / 2.]
}

/// What is wrong with a camera: each pin's way off, and a lens far from what people use.
fn wrong(a: &Aim, wide: f64, pins: &[Pin], lens: Option<f64>) -> Vec<f64> {
    let mut o: Vec<f64> = pins.iter().flat_map(|p| { let s = seen(a, wide, p.at); [s[0] - p.seen[0], s[1] - p.seen[1]] }).collect();
    o.push(match lens { Some(l) => (a[5] - l.ln()) * 10., None => (a[5] - 85f64.ln()) * 0.012 });
    // Few pictures are drawn from far under or over.
    o.push(a[4] / 90. * 0.02);
    o
}

fn sum(v: &[f64]) -> f64 { v.iter().map(|x| x * x).sum() }

/// The camera that sees the pins where they are said to be, by Levenberg and Marquardt from all round the front.
fn aimed(pins: &[Pin], wide: f64, lens: Option<f64>, turn: Option<f64>) -> (Aim, f64) {
    let n = pins.len() as f32;
    let mid = mul(pins.iter().fold([0.; 3], |s, p| add(s, p.at)), 1. / n);
    let spread = |f: &dyn Fn(&Pin) -> f64| pins.iter().map(f).fold((f64::MAX, f64::MIN), |(a, b), x| (a.min(x), b.max(x)));
    let (z, y) = (spread(&|p| f64::from(p.at[2])), spread(&|p| p.seen[1]));
    let tall = ((z.1 - z.0) / (y.1 - y.0).max(1e-3)).clamp(0.02, 500.);
    let centre = [(0, 0.), (1, 0.)].map(|(k, _): (usize, f64)| pins.iter().map(|p| p.seen[k]).sum::<f64>() / pins.len() as f64);
    let turns: Vec<f64> = turn.map_or_else(|| (-4..=4).map(|k| k as f64 * 20.).collect(), |t| vec![t]);
    turns.into_iter().map(|t| {
        let f = lens.unwrap_or(85.).ln();
        let half = 18. / f.exp() / wide.max(1.);
        let far = tall / (2. * half);
        let mut a: Aim = [0., 0., 0., t, 0., f];
        let [right, up, back] = ways(&a);
        // Put so that the middle of the pins is seen where it is.
        let (dx, dy) = ((centre[0] - wide / 2.) * 2. * half * far, (0.5 - centre[1]) * 2. * half * far);
        (0..3).for_each(|k| a[k] = f64::from(mid[k]) + back[k] * far - right[k] * dx - up[k] * dy);
        let (mut damp, mut best) = (1e-3, sum(&wrong(&a, wide, pins, lens)));
        for _ in 0..120 {
            let r = wrong(&a, wide, pins, lens);
            let step = [far * 1e-4, far * 1e-4, far * 1e-4, 1e-2, 1e-2, 1e-4];
            let slope: Vec<Vec<f64>> = (0..6).map(|k| { let mut b = a; b[k] += step[k]; wrong(&b, wide, pins, lens).iter().zip(&r).map(|(x, y)| (x - y) / step[k]).collect() }).collect();
            let mut m = [[0f64; 7]; 6];
            for i in 0..6 {
                (0..6).for_each(|j| m[i][j] = slope[i].iter().zip(&slope[j]).map(|(x, y)| x * y).sum());
                m[i][6] = -slope[i].iter().zip(&r).map(|(x, y)| x * y).sum::<f64>();
                m[i][i] = m[i][i] * (1. + damp) + 1e-12;
            }
            let Some(d) = solved(m) else { damp *= 10.; continue };
            let b: Aim = std::array::from_fn(|k| a[k] + d[k]);
            let e = if (8f64.ln()..2000f64.ln()).contains(&b[5]) && b[4].abs() < 89. { sum(&wrong(&b, wide, pins, lens)) } else { f64::MAX };
            if e < best {
                let done = best - e < 1e-12;
                (a, best, damp) = (b, e, (damp / 4.).max(1e-9));
                if done { break }
            } else {
                damp *= 6.;
                if damp > 1e9 { break }
            }
        }
        (a, best)
    }).min_by(|a, b| a.1.total_cmp(&b.1)).expect("one turn or more")
}

/// Six unknowns out of six lines.
fn solved(mut m: [[f64; 7]; 6]) -> Option<[f64; 6]> {
    for i in 0..6 {
        let p = (i..6).max_by(|a, b| m[*a][i].abs().total_cmp(&m[*b][i].abs()))?;
        m.swap(i, p);
        if m[i][i].abs() < 1e-18 { return None }
        for j in 0..6 {
            if j == i { continue }
            let k = m[j][i] / m[i][i];
            (i..7).for_each(|c| m[j][c] -= m[i][c] * k);
        }
    }
    Some(std::array::from_fn(|i| m[i][6] / m[i][i]))
}

/// The faces that are looked at, standing in the pose, and each one's number in the figure.
struct Seen { tree: Bvh, face: Vec<usize>, rest: Bvh }

fn faces(f: &Figure, pose: &[Trs], on: &[String]) -> Result<Seen, String> {
    let of = |names: &[String], layer: &str| -> Option<Vec<bool>> { f.mesh.u32s(layer).map(|l| l.iter().map(|i| names.get(*i as usize).is_some_and(|n| on.contains(n))).collect()) };
    let some: Vec<Vec<bool>> = [(&f.parts, "part"), (&f.mats, "mat"), (&f.named, "named")].iter().filter_map(|(n, l)| of(n, l)).collect();
    let face: Vec<usize> = (0..f.mesh.faces()).filter(|t| on.is_empty() || some.iter().any(|s| s[*t])).collect();
    if face.is_empty() {
        let all: Vec<&str> = f.parts.iter().chain(&f.named).map(String::as_str).filter(|n| !n.is_empty()).collect();
        return Err(format!("nothing of {} is named {}; there are {}", f.name, on.join(" or "), all.join(", ")));
    }
    let at = f.posed(pose, &[]);
    let tri = |p: &[V3], t: usize| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|k| p[v[k] as usize]) };
    Ok(Seen { tree: Bvh::new(face.iter().map(|t| tri(&at, *t)).collect()), rest: Bvh::new(face.iter().map(|t| tri(&f.mesh.positions, *t)).collect()), face })
}

/// What a ray met: where that is on the body as it was made, where it is now, which bone has most of it, and the way out there as made.
fn met(f: &Figure, s: &Seen, (o, d): (V3, V3)) -> Option<(V3, V3, usize, V3)> {
    let h = s.tree.ray(o, d, 1e4)?;
    let p = add(o, mul(d, h.t));
    let [a, b, c] = s.tree.triangles()[h.tri as usize];
    let n = cross(sub(b, a), sub(c, a));
    let l = dot(n, n).max(1e-30);
    let (v, w) = (dot(cross(sub(p, a), sub(c, a)), n) / l, dot(cross(sub(b, a), sub(p, a)), n) / l);
    let [x, y, z] = s.rest.triangles()[h.tri as usize];
    let rest = add(mul(x, 1. - v - w), add(mul(y, v), mul(z, w)));
    let near = f.mesh.face_verts(s.face[h.tri as usize])[if v > 0.5 { 1 } else if w > 0.5 { 2 } else { 0 }];
    let held = f.skin[near as usize].iter().fold((0u16, 0f32), |m, x| if x.1 > m.1 { *x } else { m }).0 as usize;
    // Not a bone that only shares a turn, nor one that lies across the body it is on.
    let mut j = held;
    while let Some(up) = f.joints[j].parent.filter(|_| { let n = &f.joints[j].name; n.contains("twist") || n.starts_with("clavicle") || n.contains("ulna") || n.starts_with("breast") }) { j = up }
    Some((rest, p, j, unit(cross(sub(y, x), sub(z, x)))))
}

/// A line through its places on the picture, smooth from corner to corner: each and whether it is one that was said, and a corner.
fn eased(p: &[([f32; 2], bool)], step: f32) -> Vec<([f32; 2], bool, bool)> {
    let mut out = vec![(p[0].0, true, p[0].1)];
    for i in 0..p.len() - 1 {
        let (b, c) = (p[i].0, p[i + 1].0);
        // Past a corner, and past an end, a line goes on as it was.
        let a = if i == 0 || p[i].1 { [2. * b[0] - c[0], 2. * b[1] - c[1]] } else { p[i - 1].0 };
        let d = if i + 2 == p.len() || p[i + 1].1 { [2. * c[0] - b[0], 2. * c[1] - b[1]] } else { p[i + 2].0 };
        let n = ((c[0] - b[0]).hypot(c[1] - b[1]) / step).ceil().max(1.) as usize;
        out.extend((1..=n).map(|k| {
            let t = k as f32 / n as f32;
            let q = std::array::from_fn(|k| 0.5 * (2. * b[k] + (c[k] - a[k]) * t + (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k]) * t * t + (3. * b[k] - a[k] - 3. * c[k] + d[k]) * t * t * t));
            (q, k == n, k == n && p[i + 1].1)
        }));
    }
    out
}

fn line(v: &Value, name: &str) -> Result<Vec<([f32; 2], bool)>, String> {
    let bad = || format!("line {name} is places on the picture, [[x, y], [x, y, \"!\"], ...]: \"!\" where it has a corner");
    let all = v.as_array().ok_or_else(bad)?.iter().map(|p| {
        let a = p.as_array().filter(|a| a.len() == 2 || a.len() == 3).ok_or_else(bad)?;
        let n = |k: usize| a[k].as_f64().filter(|x| x.abs() < 1e5).map(|x| x as f32).ok_or_else(bad);
        Ok(([n(0)?, n(1)?], a.get(2).is_some_and(|c| c == "!" || c == true || c == 1)))
    }).collect::<Result<Vec<_>, String>>()?;
    if all.is_empty() { Err(bad()) } else { Ok(all) }
}

fn draw(px: &mut [u8], (w, h): (usize, usize), left: usize, all: usize, a: [f32; 2], b: [f32; 2], c: [u8; 3]) {
    let n = (b[0] - a[0]).hypot(b[1] - a[1]).ceil().max(1.) as usize * 2;
    for k in 0..=n {
        let t = k as f32 / n as f32;
        let (x, y) = ((a[0] + (b[0] - a[0]) * t).round(), (a[1] + (b[1] - a[1]) * t).round());
        for (dx, dy) in [(0., 0.), (1., 0.), (0., 1.)] {
            let (x, y) = (x + dx, y + dy);
            if x >= 0. && y >= 0. && x < w as f32 && y < h as f32 {
                let i = (y as usize * all + left + x as usize) * 4;
                px[i..i + 3].copy_from_slice(&c);
            }
        }
    }
}

impl Service {
    pub(crate) fn op_trace(&self, root: &Path, req: &Value) -> Result<Value, Value> {
        enough(Want::of(s(req, "clip")), |want, left| self.trace(root, req, want, left))
    }

    fn trace(&self, root: &Path, req: &Value, want: &Want, left: &RefCell<Left>) -> Result<Value, Value> {
        let rel = s(req, "path").ok_or_else(|| fail("trace needs path: a recipe with a figure"))?;
        let f = self.figure_for(root, rel, s(req, "figure"), want, left)?;
        let time = req.get("time").and_then(Value::as_f64).unwrap_or(0.) as f32;
        let pose = match s(req, "clip") { Some(c) => f.need(Some(c)).map_err(fail)?.at(time), None => f.rest() };
        let picture = s(req, "reference").map(|r| { let p = inside(root, r)?; let b = std::fs::read(&p).map_err(|e| fail(format!("{r}: {e}")))?; Plate::read(&b, 1000).map_err(|e| fail(format!("{r}: {e}"))) }).transpose()?;
        let size = match (&picture, req.get("size").and_then(Value::as_array)) {
            (Some(p), _) => [(p.w as f32 * p.by).round(), (p.h as f32 * p.by).round()],
            (None, Some(a)) if a.len() == 2 && a.iter().all(|x| x.as_f64().is_some_and(|x| (16. ..=65536.).contains(&x))) => [0, 1].map(|k| a[k].as_f64().unwrap_or(0.) as f32),
            _ => return Err(fail("trace needs reference, the picture, or size=[w, h] of the one the places are on, in pixels")),
        };
        if req.get("lens").is_some_and(|l| !l.is_null() && !l.as_f64().is_some_and(|l| (8. ..=2000.).contains(&l))) { return Err(fail("lens is in millimetres, 8 to 2000; left out, it is found from the joints")) }
        let wide = size[0] / size[1];
        let none = Map::new();
        let asked = |k: &str| match req.get(k) { None | Some(Value::Null) => Ok(&none), Some(v) => v.as_object().ok_or_else(|| fail(format!("{k} is {{name: ..}}"))) };
        let (joints, lines) = (asked("joints")?, asked("lines")?);
        let lines: Vec<(&String, Drawn)> = lines.iter().map(|(n, v)| line(v, n).map(|l| (n, l))).collect::<Result<_, _>>().map_err(fail)?;
        let pins: Vec<(&String, [f32; 2])> = joints.iter().map(|(n, v)| line(&json!([v]), n).map(|l| (n, l[0].0))).collect::<Result<_, _>>().map_err(fail)?;
        // Shares of the picture, or its pixels: the same for all that is said at once.
        let every: Vec<[f32; 2]> = lines.iter().flat_map(|l| l.1.iter().map(|p| p.0)).chain(pins.iter().map(|p| p.1)).collect();
        // One a little off the picture does not make pixels of them.
        let part = !every.is_empty() && every.iter().flatten().all(|x| (-1. ..=2.).contains(x));
        let put = |p: [f32; 2]| if part { p } else { [p[0] / size[0], p[1] / size[1]] };

        // ---- the camera
        let (now, rest) = (globals(&f.joints, &pose), globals(&f.joints, &f.rest()));
        let bones = crate::rig::mount::bones(&f, &rest);
        let mut off = Vec::new();
        let view = match req.get("camera").filter(|c| !c.is_null()) {
            Some(c) => crate::render::ask::view(c).map_err(fail)?,
            None => {
                let pins: Vec<Pin> = pins.iter().map(|(n, p)| {
                    let j = f.joint(n.split(['+', ':', '@']).next().unwrap_or(n)).ok_or_else(|| fail(format!("no bone named {n} in {}", f.name)))?;
                    let [x, y, z, ..] = look(&bones, n).map_err(|e| fail(e.to_string()))?.map(|x| x as f32);
                    let p = put(*p);
                    Ok(Pin { name: n.to_string(), at: now[j].point(Trs::at([x, y, z]).from(&rest[j]).t), seen: [f64::from(p[0] * wide), f64::from(p[1])] })
                }).collect::<Result<_, Value>>()?;
                if pins.len() < 4 { return Err(fail("say where the camera is, or four joints or more in the picture: joints={\"head\": [x, y], \"upperarm_l\": .., \"hand_r\": .., \"thigh_l\": ..}; \"head+0,0,.2\" is a place off one")) }
                let (lo, hi) = pins.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([0, 1].map(|k| l[k].min(p.seen[k])), [0, 1].map(|k| h[k].max(p.seen[k]))));
                if (hi[0] - lo[0]).max(hi[1] - lo[1]) < 0.03 { return Err(fail("the joints are all in one spot of the picture: their places are its pixels, or shares of it from 0 to 1, all in the same of the two")) }
                let (a, _) = aimed(&pins, f64::from(wide), req.get("lens").and_then(Value::as_f64), req.get("turn").and_then(Value::as_f64));
                off = pins.iter().map(|p| { let s = seen(&a, f64::from(wide), p.at); (p.name.clone(), [((s[0] - p.seen[0]) * f64::from(size[1])).round(), ((s[1] - p.seen[1]) * f64::from(size[1])).round()]) }).collect();
                let r3 = |x: f64| ((x * 1e3).round() / 1e3) as f32;
                let (at, back) = ([a[0], a[1], a[2]], ways(&a)[2]);
                let far = -(0..3).map(|k| (f64::from(now[0].t[k]) - at[k]) * back[k]).sum::<f64>();
                View { from: Some(at.map(r3)), to: Some(std::array::from_fn(|k| r3(at[k] - back[k] * far))), lens: (a[5].exp() * 10.).round() as f32 / 10., ..View::default() }
            }
        };
        let eye: Eye = view.fit(size.map(|x| x as u32), std::iter::empty(), view.to.unwrap_or([0.; 3]), 1.);

        // ---- the lines
        let on: Vec<String> = req.get("on").map(|v| match v { Value::String(s) => vec![s.clone()], v => v.as_array().into_iter().flatten().filter_map(|x| x.as_str().map(str::to_string)).collect() }).unwrap_or_default();
        let seen = faces(&f, &pose, &on).map_err(fail)?;
        // The same in metres from a joint as the body is made, for a solid of its own.
        let from = s(req, "from").map(|b| {
            let names: Vec<&str> = f.joints.iter().map(|x| x.name.as_str()).collect();
            f.joint(b).map(|j| crate::rig::globals(&f.joints, &f.rest())[j].t).ok_or_else(|| fail(format!("`from` is a bone the solid is put at: there is no {b:?}{}", crate::starlib::nearest(b, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default())))
        }).transpose()?;
        let mut solid = Map::new();
        let (mut out, mut notes, mut drawn) = (Map::new(), Vec::new(), Vec::new());
        for (name, l) in &lines {
            let l: Vec<([f32; 2], bool)> = l.iter().map(|p| (put(p.0), p.1)).collect();
            let all = eased(&l, 0.006);
            let (mut places, mut last, mut lost, mut leaps, mut far) = (Vec::new(), None::<V3>, 0, 0, 0f32);
            let mut points: Vec<Value> = Vec::new();
            let (mut gone, mut before, mut kept) = (0f32, None::<V3>, None::<usize>);
            for (p, own, corner) in &all {
                let Some((rest, now, j, out)) = met(&f, &seen, eye.ray(p[0], p[1], || [0.5; 2])) else { lost += usize::from(*own); before = None; continue };
                if let Some(b) = before { let d = len(sub(now, b)); gone += d; leaps += usize::from(d > JUMP); }
                before = Some(now);
                if !own && gone < STEP { continue }
                // Two said close together are both kept, and none between them that is hardly farther.
                if !own && last.is_some_and(|l: V3| len(sub(l, rest)) < STEP * 0.6) { continue }
                gone = 0.;
                last = Some(rest);
                // Said from the bone the place before it was said from, while that finds it: a line that keeps changing bones is
                // drawn by guess between them.
                let told = |j: usize| says(&bones, &f.joints[j].name, rest.map(f64::from)).map(|t| {
                    let (off, way) = crate::rig::mount::point(&bones, &seen.rest, &t).map_or((f32::MAX, 0.), |q| (len(sub(q.0, rest)), dot(q.1, out)));
                    (t, off, way)
                });
                let its = told(j);
                // Not far past its end, which on a body of another build would be elsewhere, nor at a slant, which finds the skin
                // and what is worn over it in two places.
                let near = |t: &str| t.split([':', '@']).nth(1).and_then(|x| x.parse::<f32>().ok()).is_some_and(|x| (-0.15..=1.15).contains(&x));
                let same = kept.filter(|k| *k != j).and_then(&told).filter(|t| t.1 < SAME && near(&t.0) && t.2 > its.as_ref().map_or(0., |o| o.2).min(0.92) - 0.02);
                let Some((text, off, _)) = same.or_else(|| { kept = Some(j); its }) else { lost += 1; continue };
                if off < f32::MAX { far = far.max(off) }
                places.push(if *corner { text + "!" } else { text });
                if let Some(b) = from { let p = sub(rest, b).map(|x| ((x * 1e4).round() / 1e4) as f64); points.push(if *corner { json!([p[0], p[1], p[2], "!"]) } else { json!(p) }) }
            }
            if lost > 0 { notes.push(format!("{name}: {lost} of its places are beside the body")) }
            if leaps > 0 { notes.push(format!("{name} goes from one part of the body to another behind it {leaps} times: draw it in pieces")) }
            if far > 0.012 { notes.push(format!("{name}: something of the body is before it where it is laid, up to {:.0} mm: on=[..] says what it lies on", far * 1e3)) }
            drawn.push(all.iter().map(|p| p.0).collect::<Vec<_>>());
            out.insert(name.to_string(), json!(places));
            if from.is_some() { solid.insert(name.to_string(), json!(points)); }
        }

        // ---- a picture to see it by: the reference with the body's edge and the lines, and the body with them
        let (w, h) = picture.as_ref().map_or_else(|| { let k = 1000. / size[0].max(size[1]); (((size[0] * k) as usize).max(1), ((size[1] * k) as usize).max(1)) }, |p| (p.w, p.h));
        let there: Vec<Option<(f32, u32)>> = (0..w * h).into_par_iter().map(|i| {
            let (o, d) = eye.ray(((i % w) as f32 + 0.5) / w as f32, ((i / w) as f32 + 0.5) / h as f32, || [0.5; 2]);
            seen.tree.ray(o, d, 1e4).map(|m| { let [a, b, c] = seen.tree.triangles()[m.tri as usize]; (dot(unit(cross(sub(b, a), sub(c, a))), d).abs(), m.tri) })
        }).collect();
        let mut px = vec![255u8; w * 2 * h * 4];
        for i in 0..w * h {
            let (x, y) = (i % w, i / w);
            let edge = there[i].is_some() != there[if x + 1 < w { i + 1 } else { i }].is_some() || there[i].is_some() != there[if y + 1 < h { i + w } else { i }].is_some();
            let was = picture.as_ref().map_or([60, 62, 66], |p| [p.rgba[i][0], p.rgba[i][1], p.rgba[i][2]]);
            let clay = there[i].map_or([46, 48, 52], |t| [(40. + 190. * t.0) as u8; 3]);
            let at = (y * w * 2 + x) * 4;
            px[at..at + 3].copy_from_slice(&if edge { [40, 230, 255] } else { was });
            px[at + w * 4..at + w * 4 + 3].copy_from_slice(&clay);
        }
        for (k, l) in drawn.iter().enumerate() {
            let c = [[255, 60, 160], [255, 200, 40], [90, 255, 90], [255, 120, 40], [170, 120, 255]][k % 5];
            for two in l.windows(2) { for left in [0, w] { draw(&mut px, (w, h), left, w * 2, [two[0][0] * w as f32, two[0][1] * h as f32], [two[1][0] * w as f32, two[1][1] * h as f32], c) } }
        }
        for (n, p) in &pins {
            let j = f.joint(n.split(['+', ':', '@']).next().unwrap_or(n));
            let p = put(*p);
            let at = |q: [f32; 2]| [q[0] * w as f32, q[1] * h as f32];
            let (a, b) = (at(p), j.map(|_| off.iter().find(|o| o.0 == **n).map_or(p, |o| [p[0] + o.1[0] as f32 / size[0], p[1] + o.1[1] as f32 / size[1]])).map_or(at(p), at));
            draw(&mut px, (w, h), 0, w * 2, a, b, [255, 0, 0]);
            for (dx, dy) in [(4., 0.), (0., 4.)] { draw(&mut px, (w, h), 0, w * 2, [a[0] - dx, a[1] - dy], [a[0] + dx, a[1] + dy], [255, 0, 0]) }
        }
        let sheet = Sheet { width: w as u32 * 2, height: h as u32, rgba: px, panes: Vec::new() };
        let plain = |s: &str| s.chars().map(|c| if c.is_alphanumeric() || c == '_' || c == '-' { c } else { '_' }).collect::<String>();
        let file = format!(".relay-art/views/{}.trace.png", plain(&f.name));
        write_atomic(&inside(root, &file)?, &view::png(&sheet)).map_err(|e| fail(format!("{file}: {e}")))?;
        let mut v = json!({"figure": f.name, "camera": {"from": view.from.map(round), "to": view.to.map(round), "lens": view.lens}, "size": size.map(|x| x as u32), "lines": out, "path": file, "tokens": view::tokens(&sheet)});
        if from.is_some() { v["points"] = json!(solid) }
        if !off.is_empty() { v["off_px"] = off.into_iter().map(|(n, o)| (n, json!(o))).collect::<Map<_, _>>().into() }
        if !notes.is_empty() { v["notes"] = json!(notes) }
        Ok(v)
    }
}

fn round(p: V3) -> [f64; 3] { p.map(|x| (f64::from(x) * 1e3).round() / 1e3) }

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_camera_is_found_from_where_joints_are_seen() {
        let was: Aim = [-0.95, -3.3, 1.38, -16., 4., 104f64.ln()];
        let at = [[0., 0., 1.6], [0.17, 0.02, 1.42], [-0.17, 0.02, 1.42], [0.3, 0., 0.9], [-0.28, -0.1, 0.92], [0.1, 0., 0.95], [-0.1, 0., 0.95]];
        let pins: Vec<Pin> = at.iter().map(|p| Pin { name: String::new(), at: *p, seen: seen(&was, 0.6, *p) }).collect();
        let (a, e) = aimed(&pins, 0.6, None, None);
        assert!(e < 1e-4, "{a:?} {e}");
        for p in &pins { let s = seen(&a, 0.6, p.at); assert!((s[0] - p.seen[0]).hypot(s[1] - p.seen[1]) < 2e-3, "{a:?}") }
        assert!((a[3] - was[3]).abs() < 4., "{a:?}");
    }

    #[test]
    fn a_line_keeps_its_corners() {
        let l = eased(&[([0., 0.], false), ([0.5, 0.], true), ([0.5, 0.5], false)], 0.01);
        assert!(l.iter().all(|p| p.0[1].abs() < 1e-5 || (p.0[0] - 0.5).abs() < 1e-5), "{l:?}");
        assert_eq!(l.iter().filter(|p| p.2).count(), 1);
    }
}

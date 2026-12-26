//! A place written for an engine: what stands in it, its copies, its sky, sun, fog and mist, in
//! Unreal's centimetres with Z up and Y the other way. `ue_model {art, place: true}` makes a level of it
//! (`unreal_py/art_place.py`); the manifest beside the files says all of it in words for anything else.

use super::Place;
use crate::physics::place::Level;
use crate::render::crowd::Twin;
use crate::render::sky::{SkyAsk, Weather};
use relay_mesh::math::Xf;
use relay_mesh::Mesh;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::Arc;

/// How wide the picture of a sky is: 12 points a degree, all round.
const WIDE: usize = 4096;

/// A turn and a place as Unreal has them: centimetres, and a quaternion x y z w. `m` has a size in it, given back last.
fn stands(m: &[[f64; 4]; 3]) -> ([f64; 3], [f64; 4], f64) {
    let size = (0..3).map(|r| m[r][0] * m[r][0]).sum::<f64>().sqrt().max(1e-12);
    // What lies along a slope may be bent to it and be no plain turn: its ways are set square again. A quaternion that is
    // not one long is no small fault there, it takes the whole editor down.
    let col = |k: usize| [m[0][k], m[1][k], m[2][k]];
    let cross = |a: [f64; 3], b: [f64; 3]| [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    let one = |v: [f64; 3]| { let l = v.iter().map(|x| x * x).sum::<f64>().sqrt().max(1e-12); v.map(|x| x / l) };
    let x = one(col(0));
    let z = one(cross(x, col(1)));
    let turn = [x, cross(z, x), z];
    let r = |i: usize, k: usize| turn[k][i];
    // From the largest of its four, so that nothing is divided by next to nothing.
    let four = [1. + r(0, 0) - r(1, 1) - r(2, 2), 1. - r(0, 0) + r(1, 1) - r(2, 2), 1. - r(0, 0) - r(1, 1) + r(2, 2), 1. + r(0, 0) + r(1, 1) + r(2, 2)];
    let most = (0..4).fold(0, |a, b| if four[b] > four[a] { b } else { a });
    let q = match most {
        0 => [four[0], r(0, 1) + r(1, 0), r(0, 2) + r(2, 0), r(2, 1) - r(1, 2)],
        1 => [r(0, 1) + r(1, 0), four[1], r(1, 2) + r(2, 1), r(0, 2) - r(2, 0)],
        2 => [r(0, 2) + r(2, 0), r(1, 2) + r(2, 1), four[2], r(1, 0) - r(0, 1)],
        _ => [r(2, 1) - r(1, 2), r(0, 2) - r(2, 0), r(1, 0) - r(0, 1), four[3]],
    };
    let k = 0.5 / four[most].max(1e-12).sqrt();
    let near = |x: f64| { let y = (x * 1e6).round() / 1e6; if y == 0. { 0. } else { y } };
    // In a mirror that turns Y round, a turn about Y stays and the other two go the other way.
    ([near(m[0][3] * 100.), near(-m[1][3] * 100.), near(m[2][3] * 100.)], [near(-q[0] * k), near(q[1] * k), near(-q[2] * k), near(q[3] * k)], near(size))
}

/// Where a thing that is put stands, as Unreal has it.
pub fn there(at: [f64; 3], rot: [f64; 3]) -> Value {
    let (location, quat, _) = stands(&Xf::at_rot(at, rot).0);
    json!({"location": location, "quat": quat})
}

/// Copies as ten floats each, the least byte first: where (cm), the quaternion, how large, and how much
/// lighter and warmer it is than the next (its red is `light * warm`, its green `light`, its blue `light * (2 - warm)`).
fn copies(twins: &[Twin]) -> Vec<u8> {
    twins.iter().flat_map(|t| {
        let (at, q, size) = stands(&t.xf.map(|r| r.map(f64::from)));
        let light = f64::from(t.tint[1]) / 255.;
        let warm = (f64::from(t.tint[0]) / f64::from(t.tint[1].max(1))).clamp(0., 2.);
        at.into_iter().chain(q).chain([size, light, warm]).flat_map(|x| (x as f32).to_le_bytes())
    }).collect()
}

/// What an asset of a place shines with, in its own metres: a flame or a bulb all round, a sign or a window from its face.
#[derive(Debug, Clone, PartialEq)]
pub struct Lamp {
    pub at: [f64; 3],
    /// The way its face looks; none shines all round.
    pub way: Option<[f64; 3]>,
    /// How wide and how high its face is; how far round a bulb.
    pub size: [f64; 2],
    /// How strongly it shines the way it looks: its brightness times its face.
    pub cd: [f64; 3],
    /// What share of the ways out from it are open: little for one in a room.
    pub free: f64,
}

/// What in a mesh shines, piece by piece. `glows` is each material's own brightness, and whether it is glass.
pub fn lamps(mesh: &Mesh, glows: &[([f32; 3], bool)]) -> Vec<Lamp> {
    const NEAR: f64 = 0.35;
    if glows.iter().all(|g| g.0.iter().all(|x| *x <= 0.)) { return Vec::new() }
    let slot = mesh.u32s("mat");
    let minus = |a: [f64; 3], b: [f64; 3]| [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
    let dot = |a: [f64; 3], b: [f64; 3]| a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    // Its faces: of what, their middle, and their way as long as they are large.
    let mut faces: Vec<(usize, [f64; 3], [f64; 3], f64)> = Vec::new();
    for f in 0..mesh.faces() {
        let of = slot.map_or(0, |s| s[f] as usize);
        if glows.get(of).is_none_or(|g| g.0.iter().all(|x| *x <= 0.)) { continue }
        let v: Vec<[f64; 3]> = mesh.face_verts(f).iter().map(|v| mesh.positions[*v as usize].map(f64::from)).collect();
        for k in 1..v.len().saturating_sub(1) {
            let (a, b) = (minus(v[k], v[0]), minus(v[k + 1], v[0]));
            let n = [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]].map(|x| x * 0.5);
            let area = dot(n, n).sqrt();
            if area > 1e-9 { faces.push((of, std::array::from_fn(|i| (v[0][i] + v[k][i] + v[k + 1][i]) / 3.), n, area)) }
        }
    }
    // One in a room lights the room, and little of it comes out.
    let solid: Vec<u32> = (0..mesh.faces()).filter(|f| !glows.get(slot.map_or(0, |s| s[*f] as usize)).is_some_and(|g| g.1)).flat_map(|f| mesh.face_verts(f).iter().copied()).collect();
    let shut = relay_mesh::bvh::Bvh::of(&Mesh { positions: mesh.positions.clone(), face_offsets: Arc::new((0..=solid.len() as u32 / 3).map(|i| i * 3).collect()), corner_verts: Arc::new(solid), ..Default::default() });
    let free = |at: [f64; 3]| {
        let o = at.map(|x| x as f32);
        let hit = (0..32).filter(|i| {
            let (z, a) = ((*i as f32 + 0.5) / 16. - 1., *i as f32 * 2.399_963);
            let r = (1. - z * z).sqrt();
            shut.ray(o, [r * a.cos(), r * a.sin(), z], 12.).is_some_and(|h| h.t > 0.12)
        }).count() as f64 / 32.;
        1. - hit
    };
    // What is of one stuff and near each other is one lamp: the letters of a sign, the panes of a window.
    let mut cells: std::collections::BTreeMap<(usize, [i64; 3]), Vec<usize>> = Default::default();
    for (i, f) in faces.iter().enumerate() { cells.entry((f.0, f.1.map(|x| (x / NEAR).floor() as i64))).or_default().push(i) }
    let mut out = Vec::new();
    while let Some(first) = cells.keys().next().copied() {
        let (mut open, mut own) = (vec![first], cells.remove(&first).unwrap_or_default());
        while let Some((of, [x, y, z])) = open.pop() {
            for n in 0..27 {
                let next = (of, [x + n % 3 - 1, y + n / 3 % 3 - 1, z + n / 9 - 1]);
                if let Some(more) = cells.remove(&next) { own.extend(more); open.push(next) }
            }
        }
        let glow = glows[first.0].0.map(f64::from);
        let area: f64 = own.iter().map(|i| faces[*i].3).sum();
        let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]);
        for i in &own { for k in 0..3 { lo[k] = lo[k].min(faces[*i].1[k]); hi[k] = hi[k].max(faces[*i].1[k]) } }
        let mid: [f64; 3] = std::array::from_fn(|k| (lo[k] + hi[k]) / 2.);
        // It is flat where nearly all of it looks one way or the other; that way is the one most of it looks.
        let most = own.iter().copied().max_by(|a, b| faces[*a].3.total_cmp(&faces[*b].3)).expect("a face");
        let way = faces[most].2.map(|x| x / faces[most].3);
        let (front, back) = own.iter().fold((0., 0.), |(f, b), i| { let k = dot(faces[*i].2, way); if k > 0.9 * faces[*i].3 { (f + k, b) } else if k < -0.9 * faces[*i].3 { (f, b - k) } else { (f, b) } });
        if front + back > 0.6 * area && area > 0.004 {
            let far = |s: f64| own.iter().map(|i| s * dot(minus(faces[*i].1, mid), way)).fold(0., f64::max) + 0.04;
            let side = if way[2].abs() > 0.8 { [1., 0., 0.] } else { let l = way[0].hypot(way[1]); [-way[1] / l, way[0] / l, 0.] };
            let up = [way[1] * side[2] - way[2] * side[1], way[2] * side[0] - way[0] * side[2], way[0] * side[1] - way[1] * side[0]];
            let span = |d: [f64; 3]| own.iter().map(|i| dot(minus(faces[*i].1, mid), d).abs()).fold(0., f64::max) * 2.;
            for (s, a) in [(1., front), (-1., back)] {
                let at: [f64; 3] = std::array::from_fn(|k| mid[k] + way[k] * s * far(s));
                // Half of the ways out are behind a sign's own face.
                let free = (free(at) * 2.).min(1.);
                if a < 0.1 * area || free < 0.1 { continue }
                out.push(Lamp { at, way: Some(way.map(|x| x * s)), size: [span(side).max(0.05), span(up).max(0.05)], cd: glow.map(|g| g * a), free });
            }
        } else {
            // Tubes on both faces of a board: each face has a light of its own before it, for one between them would be in the board.
            let ext: [f64; 3] = std::array::from_fn(|k| hi[k] - lo[k]);
            let k = (0..3).min_by(|a, b| ext[*a].total_cmp(&ext[*b])).expect("three");
            let on = |s: f64| own.iter().filter(move |i| (faces[**i].1[k] - mid[k]) * s > 0.);
            let apart = ext[k] > 0.03 && ext[k] < 0.6 * ext.iter().copied().fold(0., f64::max) && own.iter().all(|i| (faces[*i].1[k] - mid[k]).abs() > 0.2 * ext[k]);
            let mut from = mid.map(|x| x as f32);
            from[k] = hi[k] as f32 + 0.01;
            let mut back = [0f32; 3];
            back[k] = -1.;
            if apart && shut.ray(from, back, ext[k] as f32).is_some_and(|h| (h.t as f64) < ext[k]) {
                for s in [-1f64, 1.] {
                    let a: f64 = on(s).map(|i| faces[*i].3).sum();
                    let mut at = mid;
                    at[k] = if s < 0. { lo[k] } else { hi[k] } + s * 0.12;
                    let free = (free(at) * 2.).min(1.);
                    if free < 0.1 { continue }
                    let r = (a / (4. * std::f64::consts::PI)).sqrt();
                    out.push(Lamp { at, way: None, size: [r, r], cd: glow.map(|g| g * a / 4.), free });
                }
                continue;
            }
            let r = (area / (4. * std::f64::consts::PI)).sqrt();
            // Under it and not within: a bulb would keep its own light in.
            let at = [mid[0], mid[1], lo[2] - 0.03];
            let free = free(at);
            if free < 0.1 { continue }
            out.push(Lamp { at, way: None, size: [r, r], cd: glow.map(|g| g * area / 4.), free });
        }
    }
    out
}

/// How many of its lamps a place is lit by, and how many of those throw shadows: a game draws each of them again for that.
const LIT: usize = 32;
const SHADED: usize = 6;

/// The lamps of all that stands in it, as lights for the engine. What is lost in the light of the sky is none.
fn lights(level: &Level, of: &HashMap<String, Vec<Lamp>>, sky: f64) -> Vec<Value> {
    let eye = level.eye.map_or([0.; 3], |e| e.0);
    let mut all: Vec<(f64, Value)> = Vec::new();
    for p in &level.placed {
        let Some(lamps) = of.get(&p.mesh).filter(|l| !l.is_empty()) else { continue };
        let xf = Xf::at_rot(p.at, p.rot).0;
        let turned = |v: [f64; 3], w: f64| -> [f64; 3] { std::array::from_fn(|r| xf[r][0] * v[0] + xf[r][1] * v[1] + xf[r][2] * v[2] + xf[r][3] * w) };
        for l in lamps {
            let at = turned(l.at, 1.);
            let most = l.cd.iter().copied().fold(0., f64::max);
            // As far as it is brighter than what the sky lights.
            let reach = (most / (sky * 0.6).max(0.0008)).sqrt();
            if reach < 0.8 { continue }
            let far = (0..3).map(|k| (at[k] - eye[k]).powi(2)).sum::<f64>().sqrt();
            let round = |x: f64, by: f64| { let y = (x * by).round() / by; if y == 0. { 0. } else { y } };
            let cm = |v: [f64; 3], k: f64, by: f64| [round(v[0] * k, by), round(-v[1] * k, by), round(v[2] * k, by)];
            let mut v = json!({"location": cm(at, 100., 10.), "candela": round(most, 1e4), "color": l.cd.map(|c| round(c / most, 1e3)), "size": l.size.map(|x| round(x * 100., 10.)), "reach": round(reach.min(18.) * 100., 1.)});
            if let Some(w) = l.way { v["way"] = json!(cm(turned(w, 0.), 1., 1e4)) }
            all.push((most * l.free * l.free / (far + 4.), v));
        }
    }
    all.sort_by(|a, b| b.0.total_cmp(&a.0));
    all.truncate(LIT);
    all.into_iter().enumerate().map(|(i, (_, mut v))| { if i < SHADED { v["shadow"] = json!(true) } v }).collect()
}

/// What a place is, and its files. `low`: its lowest ground. `had`: what was written of it last time, for a sky that is the same.
#[allow(clippy::type_complexity)]
pub fn written(name: &str, place: &Place, level: &Level, low: f32, shine: &HashMap<String, Vec<Lamp>>, had: Option<&Value>) -> Result<(Vec<(String, Vec<u8>)>, Value), String> {
    let mut files = Vec::new();
    let mut said = json!({"scene": name, "land": place.land});
    if let Some((at, look, lens)) = level.eye {
        let cm = |p: [f64; 3]| [p[0] * 100., -p[1] * 100., p[2] * 100.].map(|x| (x * 100.).round() / 100. + 0.);
        said["eye"] = json!({"location": cm(at), "look": cm(look), "fov": ((18. / lens).atan().to_degrees() * 2. * 1e3).round() / 1e3});
    }
    let mut many = Vec::new();
    for s in level.strewn.iter().filter(|s| !s.twins.is_empty()) {
        let file = format!("{name}_{}.copies", s.mesh);
        many.push(json!({"asset": s.mesh, "file": file, "n": s.twins.len()}));
        files.push((file, copies(&s.twins)));
    }
    if !many.is_empty() { said["copies"] = json!(many) }
    if !level.spray.is_empty() {
        said["mist"] = level.spray.iter().map(|(p, r, much)| {
            let at = [p[0], -p[1], p[2]].map(|x| (x as f64 * 100.).round());
            json!({"location": at, "radius": (r * 100.).round(), "much": (*much as f64 * 1e3).round() / 1e3})
        }).collect();
    }
    if let Some(sky) = &place.sky {
        let mut ask = SkyAsk::read(sky)?;
        ask.sun = level.sun.unwrap_or(ask.sun);
        // What a mist is does not change the picture of the sky.
        let key = blake3::hash(format!("{} {WIDE} {}", crate::cache::ENGINE_VERSION, serde_json::to_string(&SkyAsk { air: None, ..ask.clone() }).expect("a sky")).as_bytes()).to_hex()[..16].to_string();
        let w = Weather::new(&ask);
        let mut s = w.told(low, level.open.unwrap_or([1.; 2]));
        let file = format!("T_{name}_Sky.exr");
        s["file"] = json!(file);
        s["key"] = json!(key);
        if had.is_none_or(|h| h["sky"]["key"] != s["key"] || h["sky"]["file"] != s["file"]) {
            files.push((file, w.picture(WIDE)));
        }
        // What lies in the open has the whole sky over it.
        let over = (0..3).map(|k| (s["shade"][k].as_f64().unwrap_or(0.) + s["sun"]["lux"][k].as_f64().unwrap_or(0.) * 0.3) * [0.2126, 0.7152, 0.0722][k]).sum::<f64>();
        let lit = lights(level, shine, over);
        if !lit.is_empty() { said["lights"] = json!(lit) }
        said["sky"] = s;
    }
    Ok((files, said))
}

#[cfg(test)]
mod tests {
    use super::*;

    /// How the engine turns a way by a quaternion.
    fn turned(q: [f64; 4], v: [f64; 3]) -> [f64; 3] {
        let cross = |a: [f64; 3], b: [f64; 3]| [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
        let u = [q[0], q[1], q[2]];
        let t = cross(u, v).map(|x| x * 2.);
        let c = cross(u, t);
        std::array::from_fn(|k| v[k] + q[3] * t[k] + c[k])
    }

    #[test]
    fn a_sign_shines_both_ways_and_a_bulb_all_round() {
        let quad = |x: f32, turn: bool| { let v = [[-0.5, x, 0.], [0.5, x, 0.], [0.5, x, 0.4], [-0.5, x, 0.4]]; if turn { [v[3], v[2], v[1], v[0]] } else { v } };
        let mesh = |quads: &[[[f32; 3]; 4]]| Mesh { positions: Arc::new(quads.iter().flatten().copied().collect()), face_offsets: Arc::new((0..=quads.len() as u32).map(|i| i * 4).collect()), corner_verts: Arc::new((0..quads.len() as u32 * 4).collect()), ..Default::default() }.triangulate();
        let l = lamps(&mesh(&[quad(-0.05, false), quad(0.05, true)]), &[([10., 0., 0.], false)]);
        assert_eq!(l.len(), 2);
        assert!(l.iter().all(|l| (l.cd[0] - 4.).abs() < 1e-3 && l.way.unwrap()[1] * l.at[1] > 0.05), "{l:?}");
        // A cube is as near to a ball as it gets.
        let c = |k: usize, s: f32| -> [[f32; 3]; 4] { [[-1f32, -1.], [1., -1.], [1., 1.], [-1., 1.]].map(|q| { let mut p = [0f32; 3]; p[k] = 0.05 * s; p[(k + 1) % 3] = 0.05 * q[0] * s; p[(k + 2) % 3] = 0.05 * q[1]; p }) };
        let l = lamps(&mesh(&[c(0, 1.), c(0, -1.), c(1, 1.), c(1, -1.), c(2, 1.), c(2, -1.)]), &[([60.; 3], false)]);
        assert!(l.len() == 1 && l[0].way.is_none() && (l[0].cd[0] - 60. * 0.06 / 4.).abs() < 1e-3 && l[0].at[2] < -0.05, "{l:?}");
        assert!(lamps(&mesh(&[quad(0., false)]), &[([0.; 3], false)]).is_empty());
    }

    #[test]
    fn what_is_bent_to_a_slope_is_still_one_turn() {
        for rot in [[0., 0., 0.], [12., -35., 170.], [40., 10., -95.]] {
            let xf = Xf::at_rot([3., 4., 5.], rot).0;
            // Its foot leans half as far again as it is long, and it is lower than wide.
            let m: [[f64; 4]; 3] = std::array::from_fn(|r| [xf[r][0] * 2.9, xf[r][1] * 2.9 + xf[r][0] * 0.9, xf[r][2] * 1.4, xf[r][3]]);
            let q = stands(&m).1;
            assert!((q.iter().map(|x| x * x).sum::<f64>() - 1.).abs() < 1e-4, "{rot:?}: {q:?}");
        }
    }

    #[test]
    fn a_thing_stands_there_as_it_does_here() {
        for rot in [[0., 0., 0.], [0., 0., 40.], [180., 0., 0.], [12., -35., 170.], [90., 10., -95.], [0., 180., 20.]] {
            let xf = Xf::at_rot([3., 4., 5.], rot);
            let m: [[f64; 4]; 3] = std::array::from_fn(|r| std::array::from_fn(|c| xf.0[r][c] * if c < 3 { 1.7 } else { 1. }));
            let (at, q, size) = stands(&m);
            for p in [[1., 0., 0.], [0., 1., 0.], [0.3, -0.8, 2.]] {
                // A corner of the mesh, by the way the engine goes and by the way this crate goes and then into its numbers.
                let there = turned(q, [p[0] * 100., -p[1] * 100., p[2] * 100.]).map(|x| x * size);
                let here: [f64; 3] = std::array::from_fn(|r| (0..3).map(|k| m[r][k] * p[k]).sum::<f64>() + m[r][3]);
                let want = [here[0] * 100., -here[1] * 100., here[2] * 100.];
                assert!((0..3).all(|k| (there[k] + at[k] - want[k]).abs() < 1e-2), "{rot:?} {p:?}: {there:?} {want:?}");
            }
        }
    }
}

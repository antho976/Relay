//! A place written for an engine: what stands in it, its copies, its sky, sun, fog and mist, in
//! Unreal's centimetres with Z up and Y the other way. `ue_model {art, place: true}` makes a level of it
//! (`unreal_py/art_place.py`); the manifest beside the files says all of it in words for anything else.

use super::Place;
use crate::physics::place::Level;
use crate::render::crowd::Twin;
use crate::render::sky::{SkyAsk, Weather};
use relay_mesh::math::Xf;
use serde_json::{json, Value};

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

/// What a place is, and its files. `low`: its lowest ground. `had`: what was written of it last time, for a sky that is the same.
#[allow(clippy::type_complexity)]
pub fn written(name: &str, place: &Place, level: &Level, low: f32, had: Option<&Value>) -> Result<(Vec<(String, Vec<u8>)>, Value), String> {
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
        let mut s = w.told(low);
        let file = format!("T_{name}_Sky.exr");
        s["file"] = json!(file);
        s["key"] = json!(key);
        if had.is_none_or(|h| h["sky"]["key"] != s["key"] || h["sky"]["file"] != s["file"]) {
            files.push((file, w.picture(WIDE)));
        }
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

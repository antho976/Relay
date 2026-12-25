//! Where a picture of a place is seen from when it is not the place's own eye: on the ground there and never under it,
//! with what is strewn by distance (`far=`, `thin=`) counted from where the camera now stands.

use super::eye::View;
use super::mood::Spot;
use crate::physics::place::Level;
use crate::place::Eye;
use crate::recipe::Recipe;
use relay_mesh::math::{add, len, mul, sub, Xf, V3};
use relay_mesh::Mesh;
use serde_json::{json, Map, Value};

/// How high the ground is there: the highest of it.
pub fn floor(land: &Mesh, p: [f64; 2]) -> Option<f64> {
    let q = p.map(|x| x as f32);
    let mut best = None::<f32>;
    for f in 0..land.faces() {
        let v = land.face_verts(f);
        for k in 1..v.len().saturating_sub(1) {
            let [a, b, c] = [v[0], v[k], v[k + 1]].map(|i| land.positions[i as usize]);
            if (0..2).any(|i| q[i] < a[i].min(b[i]).min(c[i]) || q[i] > a[i].max(b[i]).max(c[i])) { continue }
            let all = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
            if all.abs() < 1e-12 { continue }
            let u = ((q[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (q[1] - a[1])) / all;
            let w = ((b[0] - a[0]) * (q[1] - a[1]) - (q[0] - a[0]) * (b[1] - a[1])) / all;
            if u < -1e-4 || w < -1e-4 || u + w > 1.0002 { continue }
            let z = a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * w;
            best = Some(best.map_or(z, |b| b.max(z)));
        }
    }
    best.map(f64::from)
}

/// What says where a camera stands.
pub const PLACED: [&str; 8] = ["from", "to", "on", "near", "turn", "tilt", "across", "flat"];

/// One of several cameras that only has a name, or a lens, stands where the place's own eye does.
pub fn own_eye(said: &mut Map<String, Value>, e: &Eye) {
    let Some(Value::Array(all)) = said.get_mut("camera") else { return };
    for c in all.iter_mut().filter_map(Value::as_object_mut).filter(|c| !c.keys().any(|k| PLACED.contains(&k.as_str()))) {
        c.insert("from".into(), e.z.map_or_else(|| json!(e.at), |z| json!([e.at[0], e.at[1], z])));
        // As level as its own picture is, unless it says how high it looks.
        c.insert("to".into(), e.look_z.map_or_else(|| json!([e.look[0], e.look[1], null]), |z| json!([e.look[0], e.look[1], z])));
        if e.z.is_none() { c.insert("up".into(), json!(e.up)); }
        c.entry("lens").or_insert(json!(e.lens));
    }
}

/// `from` and `to` of a camera may be places on the map, (x, y): one stands `up` over the ground there, the other looks at it.
pub fn on_ground(said: &mut Map<String, Value>, land: &Mesh, up: f64) {
    match said.get_mut("camera") {
        Some(Value::Array(all)) => all.iter_mut().filter_map(Value::as_object_mut).for_each(|c| one(c, land, up)),
        Some(Value::Object(c)) => one(c, land, up),
        _ => {}
    }
}

/// The same asks with every place on the map made one in the air, so that a recipe's own can be read before there is a ground.
pub fn as_if(said: &Map<String, Value>) -> Map<String, Value> {
    let mut said = said.clone();
    let lift = |c: &mut Map<String, Value>| {
        let mut any = false;
        for k in ["from", "to", "focus"] { if let Some(a) = c.get_mut(k).and_then(Value::as_array_mut).filter(|a| a.len() == 2) { a.push(json!(0.)); any = true } }
        if any { c.remove("up"); }
    };
    match said.get_mut("camera") {
        Some(Value::Array(all)) => all.iter_mut().filter_map(Value::as_object_mut).for_each(lift),
        Some(Value::Object(c)) => lift(c),
        _ => {}
    }
    said
}

fn one(c: &mut Map<String, Value>, land: &Mesh, up: f64) {
    let up = c.remove("up").and_then(|v| v.as_f64()).unwrap_or(up);
    for (k, over) in [("from", up), ("to", 0.), ("focus", 0.)] {
        let Some(p) = c.get(k).and_then(Value::as_array).filter(|a| a.len() == 2).and_then(|a| Some([a[0].as_f64()?, a[1].as_f64()?])) else { continue };
        if let Some(z) = floor(land, p) { c.insert(k.into(), json!([p[0], p[1], z + over])); }
    }
    // Straight on, as high as it stands.
    let level = c.get("from").and_then(|f| f.get(2)).cloned();
    if let (Some(z), Some(to)) = (level, c.get_mut("to").and_then(Value::as_array_mut).filter(|a| a.len() == 3 && a[2].is_null())) { to[2] = z }
}

/// Whether the ground stands between an eye and what is so far round a place.
fn hidden(land: &Mesh, eye: V3, to: V3, r: f32) -> bool {
    let far = len(sub(eye, to));
    let end = 1. - (r / far.max(1e-6)).clamp(0.05, 0.9);
    (0..14).any(|i| {
        let t = end * i as f32 / 13.;
        let p = add(eye, mul(sub(to, eye), t));
        // At the eye it may be lifted a little.
        floor(land, [p[0] as f64, p[1] as f64]).is_some_and(|z| z > p[2] as f64 + if i == 0 { 1. } else { 0. })
    })
}

/// The camera of a picture of a place, worked out: `None` when it is one that takes in all of it.
/// The answer says in words what was changed.
pub fn settle(v: &mut View, l: &Level, land: &Mesh, size: [u32; 2], box_of: &dyn Fn(&str) -> Option<[V3; 2]>) -> (Option<Eye>, Option<String>) {
    let mut said = None;
    let corners = |b: [V3; 2]| -> [V3; 8] { std::array::from_fn(|i| std::array::from_fn(|k| b[i >> k & 1][k])) };
    if let Some(on) = v.on.clone().filter(|_| !v.flat) {
        let some: Option<Vec<V3>> = match &on {
            Spot::At(p) => Some(vec![*p]),
            Spot::Of(n, off) if *off == [0.; 3] => box_of(n).and_then(|b| {
                let there = l.placed.iter().find(|p| p.mesh == *n).map(|p| corners(b).map(|q| Xf::at_rot(p.at, p.rot).point(q)));
                // Of what is only strewn, the one nearest the place's own eye.
                let eye = l.eye.map_or([0.; 3], |e| e.0.map(|x| x as f32));
                there.or_else(|| {
                    let all = l.strewn.iter().find(|s| s.mesh == *n)?;
                    let far = |t: &super::crowd::Twin| len(sub(std::array::from_fn(|k| t.xf[k][3]), eye));
                    let t = all.twins.iter().min_by(|a, b| far(a).total_cmp(&far(b)))?;
                    Some(corners(b).map(|q| std::array::from_fn(|r| t.xf[r][0] * q[0] + t.xf[r][1] * q[1] + t.xf[r][2] * q[2] + t.xf[r][3])))
                }).map(|c| c.to_vec())
            }),
            _ => None,
        };
        let Some(some) = some else { return (None, None) };
        let (lo, hi) = some.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
        let mid = mul(add(lo, hi), 0.5);
        let near = v.near.or(matches!(on, Spot::At(_)).then_some(3.));
        let round: Vec<V3> = match near { Some(r) => (0..6).map(|k| { let mut q = mid; q[k / 2] += if k % 2 == 0 { r } else { -r }; q }).collect(), None => some };
        let r = round.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max).max(1e-3);
        let mut at = v.fit(size, round.iter().copied(), mid, r).at;
        // A hill between them: up, till it is seen over.
        if v.from.is_none() {
            let asked = v.tilt;
            while v.tilt < 66. && hidden(land, at, mid, r) { v.tilt += 6.; at = v.fit(size, round.iter().copied(), mid, r).at }
            if v.tilt > asked { said = Some(format!("the ground hid it from the camera at tilt {asked:.0}: it looks from tilt {:.0}", v.tilt)) }
        }
        (v.from, v.to, v.on, v.near) = (Some(v.from.unwrap_or(at)), Some(mid), None, None);
    }
    let (Some(from), Some(to), false) = (v.from, v.to, v.flat) else { return (None, None) };
    // Under the ground there is nothing to see.
    let least = (len(sub(from, to)) * 0.08).clamp(0.12, 1.2);
    let p = [from[0] as f64, from[1] as f64];
    if let Some(z) = floor(land, p).filter(|z| (from[2] as f64) < z + least as f64) {
        v.from = Some([from[0], from[1], z as f32 + least]);
        said = said.or(Some(format!("the camera would have been {} the ground at ({:.1}, {:.1}): it stands {least:.1} m over it", if (from[2] as f64) < z { "under" } else { "on" }, p[0], p[1])));
    }
    let up = v.from.map_or(0., |f| f[2] as f64);
    (Some(Eye { at: p, up: 0., z: Some(up), look: [to[0] as f64, to[1] as f64], look_z: Some(to[2] as f64), lens: v.lens as f64 }), said)
}

/// The recipe with what is strewn by distance counted from those eyes, of each place from the nearest; nothing when that changes nothing.
pub fn seen_from(r: &Recipe, eyes: Vec<Eye>) -> Option<Recipe> {
    let p = r.place.as_ref()?;
    let own = p.eye.as_ref()?;
    if !p.items.iter().any(|i| matches!(i, crate::place::Item::Strew(s) if s.far.is_some() || s.thin.is_some())) { return None }
    let same = |e: &Eye| {
        let turned = (e.ahead() - own.ahead() + 540.).rem_euclid(360.) - 180.;
        (e.at[0] - own.at[0]).hypot(e.at[1] - own.at[1]) < 0.5 && turned.abs() < 1. && e.lens >= own.lens * 0.98
    };
    if eyes.iter().all(same) { return None }
    let mut r = r.clone();
    if let Some(p) = &mut r.place { p.seen = eyes }
    Some(r)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_camera_is_lifted_out_of_the_ground_and_a_place_on_the_map_stands_on_it() {
        let land = Mesh::from_faces(vec![[-9., -9., 0.], [9., -9., 0.], [9., 9., 18.], [-9., 9., 18.]], &[&[0, 1, 2, 3]]);
        assert!((floor(&land, [1., 0.]).unwrap() - 9.).abs() < 1e-3 && floor(&land, [10., 0.]).is_none());
        let mut said = json!({"camera": {"from": [0, 0], "to": [0, 5], "up": 2}}).as_object().unwrap().clone();
        on_ground(&mut said, &land, 1.);
        assert_eq!(said["camera"]["from"][2].as_f64().map(|z| z.round()), Some(11.));
        assert!((said["camera"]["to"][2].as_f64().unwrap() - 14.).abs() < 1e-3 && said["camera"].get("up").is_none());
        let mut v = View { from: Some([0., 5., 3.]), to: Some([0., 8., 17.]), ..View::default() };
        let (eye, note) = settle(&mut v, &Level::default(), &land, [64, 64], &|_| None);
        assert!(v.from.unwrap()[2] > 14.1, "{:?}", v.from);
        assert!(note.unwrap().contains("under the ground") && eye.unwrap().z.unwrap() > 14.1);
        // What lies behind a ridge is looked at from over it.
        let ridge = Mesh::from_faces(vec![[-50., -50., 0.], [50., -50., 0.], [50., -10., 12.], [-50., -10., 12.], [50., 0., 0.], [-50., 0., 0.]], &[&[0, 1, 2, 3], &[3, 2, 4, 5]]);
        let mut v = View { on: Some(Spot::At([0., 0., 1.])), near: Some(2.), turn: 0., tilt: 2., lens: 85., ..View::default() };
        let (_, note) = settle(&mut v, &Level::default(), &ridge, [64, 64], &|_| None);
        assert!(note.unwrap().contains("tilt") && v.tilt > 20. && !hidden(&ridge, v.from.unwrap(), v.to.unwrap(), 2.), "{} {:?}", v.tilt, v.from);
    }
}

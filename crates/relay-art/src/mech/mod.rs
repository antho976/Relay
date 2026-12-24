//! Robots ready made: `f.robot("mech")` gives a figure its bones, its parts in their stuffs and its paint, and
//! `clip.robot("walk")` moves it (docs/ART.md, "Robots"). Every part hangs on one bone, as a machine's does; hoses bend.

pub mod android;
pub mod drone;
pub mod kit;
pub mod moves;
pub mod paint;
pub mod told;
pub mod robot;
pub mod spider;
pub mod walker;

pub use robot::{kind, Built, Kind, Robot, KINDS};
use crate::recipe::{Shape, Solid};
use crate::rig::math::{between, norm, qmul, turn, Trs};
use crate::rig::{globals, Clip, Figure};
use relay_mesh::math::{len, mul, sub, unit};
use relay_mesh::Mesh;
use serde::Serialize;

/// One part of it: all that is of one stuff on one bone.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Piece {
    pub robot: Robot,
    pub piece: u32,
}

/// From here on a piece is all there is of one stuff, whatever bone it is on.
pub const WHOLE: u32 = 1 << 20;

impl Piece {
    pub fn stuff(&self) -> &'static str {
        if self.piece >= WHOLE { return kit::STUFFS.iter().find(|s| s.0 as u32 == self.piece - WHOLE).map_or("Armor", |s| s.1) }
        self.robot.built().parts.get(self.piece as usize).map_or("Armor", |p| p.1.name())
    }
}

pub fn make(p: &Piece) -> Result<Mesh, String> {
    let b = p.robot.built();
    if p.piece >= WHOLE {
        let mut all = Mesh::default();
        for q in b.parts.iter().filter(|q| q.1 as u32 == p.piece - WHOLE) { let m = q.2.mesh(); if all.faces() == 0 { all = m } else { all.append(&m) } }
        return if all.faces() == 0 { Err("there is nothing of it in that stuff".into()) } else { Ok(all) };
    }
    Ok(b.parts.get(p.piece as usize).ok_or("no such part")?.2.mesh())
}

/// The fewest triangles a kind can be built with.
pub fn least(kind: &str) -> u32 { match kind { "drone" => 8_000, "spider" => 24_000, "humanoid" => 20_000, _ => 23_000 } }

/// The robot a part of a figure is of.
pub fn of(s: &Shape) -> Option<&Robot> {
    let Shape::Solid(s) = s else { return None };
    let Solid::Model(o) = &**s else { return None };
    match &**o { crate::model::Op::Forged(f) => match &f.what { crate::forge::Thing::Robot(p) => Some(&p.robot), _ => None }, _ => None }
}

/// Every ram brought into line in a finished clip: of two bones named `piston_<what>_a` and `piston_<what>_b` (and a side),
/// each is turned to where the other is, as a cylinder and its rod are, whatever moved what they hang on.
pub fn rams(f: &Figure, c: &mut Clip) {
    let pairs: Vec<(usize, usize)> = f.joints.iter().enumerate().filter_map(|(i, j)| {
        let n = j.name.strip_prefix("piston_")?;
        let other = if let Some(x) = n.strip_suffix("_a") { format!("piston_{x}_b") } else { let k = n.rfind("_a_")?; format!("piston_{}_b_{}", &n[..k], &n[k + 3..]) };
        Some((i, f.joint(&other)?))
    }).collect();
    if !f.joints.iter().any(|j| j.name.starts_with("light_")) { return }
    // What slides on purpose, a barrel or a light drawn in, is not a bone pulled off its length.
    c.roam.away.extend(f.joints.iter().enumerate().filter(|(_, j)| j.name.starts_with("light_") || j.name.starts_with("barrel")).map(|j| j.0));
    let rest = globals(&f.joints, &f.rest());
    for p in &mut c.frames {
        let g = globals(&f.joints, p);
        for (a, b) in &pairs {
            for (i, j) in [(*a, *b), (*b, *a)] {
                let (was, now) = (sub(rest[j].t, rest[i].t), sub(g[j].t, g[i].t));
                let Some(up) = f.joints[i].parent.filter(|_| len(was) > 1e-6 && len(now) > 1e-6) else { continue };
                // As it would stand with its bone, then the shortest way round to the other end.
                let own = g[up].then(&f.joints[i].rest);
                let carried = norm(qmul(own.r, crate::rig::math::inv(rest[i].r)));
                let r = norm(qmul(between(unit(turn(carried, was)), unit(now)), own.r));
                p[i] = Trs { r, ..own }.from(&g[up]);
            }
        }
    }
}

/// For a manifest: a box round what hangs on each bone that has much of it, in the bone's own axes, for the engine's own
/// simple collision. `(bone, middle, half its size)`, metres.
pub fn boxes(f: &Figure) -> Vec<(String, [f32; 3], [f32; 3])> {
    let rest = globals(&f.joints, &f.rest());
    let mut all = vec![([f32::MAX; 3], [f32::MIN; 3]); f.joints.len()];
    for (p, h) in f.mesh.positions.iter().zip(&f.skin).filter(|x| x.1[0].1 > 0.99) {
        // A ram, a light: what they hang on has them in its own.
        let mut j = h[0].0 as usize;
        while ["piston_", "light_", "aerial_"].iter().any(|w| f.joints[j].name.starts_with(w)) { match f.joints[j].parent { Some(k) if !f.joints[j].name.starts_with("piston_") => j = k, _ => { j = usize::MAX; break } } }
        let Some((lo, hi)) = all.get_mut(j) else { continue };
        for k in 0..3 { let x = p[k] - rest[j].t[k]; lo[k] = lo[k].min(x); hi[k] = hi[k].max(x) }
    }
    let size = f.mesh.bounds().map_or(1., |(a, b)| len(sub(b, a)));
    all.into_iter().zip(&f.joints).filter(|((lo, hi), _)| lo[0] < hi[0] && len(sub(*hi, *lo)) > size * 0.035).map(|((lo, hi), j)| (j.name.clone(), mul(relay_mesh::math::add(lo, hi), 0.5), mul(sub(hi, lo), 0.5))).collect()
}

/// The same for a manifest, for a figure that robot() made; nothing of any other.
pub fn collision(f: &Figure) -> Option<serde_json::Value> {
    f.joints.iter().any(|j| j.name.starts_with("light_")).then(|| serde_json::json!(boxes(f).into_iter().map(|(b, at, half)| serde_json::json!({"bone": b, "at": at, "half": half})).collect::<Vec<_>>()))
}

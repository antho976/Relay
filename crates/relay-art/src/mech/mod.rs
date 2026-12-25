//! Robots ready made: `f.robot("mech")` gives a figure its bones, its parts in their stuffs and its paint, and
//! `clip.robot("walk")` moves it (docs/ART.md, "Robots"). Every part hangs on one bone, as a machine's does; hoses bend.

pub mod android;
pub mod drone;
pub mod hold;
pub mod kit;
pub mod moves;
pub mod paint;
pub mod told;
pub mod robot;
pub mod spider;
pub mod walker;

pub use robot::{kind, Built, Kind, Robot, KINDS};
use crate::recipe::{Shape, Solid};
use crate::rig::{globals, Clip, Figure};
use relay_mesh::math::{len, mul, sub};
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
        if all.faces() == 0 { return Err("there is nothing of it in that stuff".into()) }
        // An asset asks for UVs of each part; a figure lays its own.
        crate::shapes::lay_box_uv(&mut all, 0, 1., (0., 0.));
        return Ok(all);
    }
    Ok(b.parts.get(p.piece as usize).ok_or("no such part")?.2.mesh())
}

/// The fewest triangles a kind can be built with.
pub fn least(kind: &str) -> u32 { match kind { "drone" => 13_000, "spider" => 31_000, "humanoid" => 24_000, _ => 29_000 } }

/// The robot a part of a figure is of.
pub fn of(s: &Shape) -> Option<&Robot> {
    let Shape::Solid(s) = s else { return None };
    let Solid::Model(o) = &**s else { return None };
    match &**o { crate::model::Op::Forged(f) => match &f.what { crate::forge::Thing::Robot(p) => Some(&p.robot), _ => None }, _ => None }
}

/// Every ram and every hose of a finished clip laid as its two ends have it ([`hold::Held`]), whatever moved what they hang on.
pub fn rams(f: &Figure, c: &mut Clip) {
    if !f.joints.iter().any(|j| j.name.starts_with("light_")) { return }
    // What slides on purpose, a barrel, a hose or a light drawn in, is not a bone pulled off its length.
    c.roam.away.extend(f.joints.iter().enumerate().filter(|(_, j)| ["light_", "barrel", "hose_", "missile_"].iter().any(|w| j.name.starts_with(w))).map(|j| j.0));
    let held = hold::Held::of(&f.joints.iter().map(|j| (j.name.as_str(), j.parent, j.rest)).collect::<Vec<_>>());
    for p in &mut c.frames { held.lay(p) }
}

/// For a manifest: a box round what hangs on each bone that has much of it, in the bone's own axes, for the engine's own
/// simple collision. `(bone, middle, half its size)`, metres.
pub fn boxes(f: &Figure) -> Vec<(String, [f32; 3], [f32; 3])> {
    let rest = globals(&f.joints, &f.rest());
    let mut all = vec![([f32::MAX; 3], [f32::MIN; 3]); f.joints.len()];
    for (p, h) in f.mesh.positions.iter().zip(&f.skin).filter(|x| x.1[0].1 > 0.99) {
        // A ram, a light: what they hang on has them in its own.
        let mut j = h[0].0 as usize;
        while ["piston_", "light_", "aerial_", "hose_", "missile_"].iter().any(|w| f.joints[j].name.starts_with(w)) { match f.joints[j].parent { Some(k) if !f.joints[j].name.starts_with("piston_") => j = k, _ => { j = usize::MAX; break } } }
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

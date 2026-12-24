//! Vehicles whole (docs/ART.md, "Vehicles"): bodywork, wheels, cabins, hulls and sails, each moving part on a bone of its
//! own that stands where it turns, in three states: clean, dirty, wrecked.

pub mod car;
pub mod gear;
pub mod rig;
pub mod shell;

use crate::recipe::{Shape, Solid};
use relay_mesh::Mesh;
use rig::Rig;
use serde::Serialize;
use std::sync::{Arc, Mutex};

/// What there is, how many triangles it usually has, and other words for it.
pub const KINDS: [(&str, u32, &[&str]); 1] = [
    ("car", 90_000, &["hatchback"]),
];
pub const STATES: [&str; 3] = ["clean", "dirty", "wrecked"];

/// What decides the shape of one.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Spec { pub kind: String, pub wrecked: bool, pub seed: u64, pub tris: u32 }

/// All of it that is on one bone and of one stuff.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Piece { pub of: Spec, pub part: u16 }

fn build(s: &Spec) -> Rig {
    let usual = KINDS.iter().find(|k| k.0 == s.kind).map_or(60_000, |k| k.1);
    let mut b = Rig::new((usual as f64 / s.tris.max(1) as f64).sqrt());
    match s.kind.as_str() {
        _ => car::hatchback(&mut b),
    }
    b
}

/// One vehicle's parts, from what is kept of those made a moment ago: each part asks for all of it.
pub fn built(s: &Spec) -> Arc<Rig> {
    static KEPT: Mutex<Vec<(Spec, Arc<Rig>)>> = Mutex::new(Vec::new());
    let kept = || KEPT.lock().unwrap_or_else(|e| e.into_inner());
    let mut k = kept();
    // Held while it is made: every part of it is asked for at once.
    if let Some(i) = k.iter().position(|x| x.0 == *s) { let x = k.remove(i); k.push(x.clone()); return x.1 }
    let made = Arc::new(build(s));
    if k.len() >= 3 { k.remove(0); }
    k.push((s.clone(), made.clone()));
    made
}

pub fn make(p: &Piece) -> Result<Mesh, String> {
    let b = built(&p.of);
    let part = b.parts.get(p.part as usize).ok_or("no such part")?;
    if part.2.t.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    Ok(part.2.mesh())
}

/// What a shape is a part of, when it is one of a vehicle.
pub fn of(s: &Shape) -> Option<&Piece> {
    let Shape::Solid(s) = s else { return None };
    match &**s {
        Solid::Model(o) => match &**o { crate::model::Op::Vehicle(p) => Some(p), _ => None },
        Solid::Moved { of: s, .. } => of(s),
        _ => None,
    }
}

//! Vehicles whole (docs/ART.md, "Vehicles"): bodywork, wheels, cabins, hulls and sails, each moving part on a bone of its
//! own that stands where it turns, in three states: clean, dirty, wrecked.

pub mod armour;
pub mod bike;
pub mod boat;
pub mod car;
pub mod coat;
pub mod fit;
pub mod gear;
pub mod hover;
pub mod hull;
pub mod moves;
pub mod rig;
pub mod shell;
pub mod ship;
pub mod space;
pub mod told;
pub mod truck;
pub mod wreck;

use crate::recipe::{Shape, Solid};
use relay_mesh::Mesh;
use rig::Rig;
use serde::Serialize;
use std::sync::{Arc, Mutex};

/// What there is, about how many triangles it has as it is meant, and other words for it.
pub const KINDS: [(&str, u32, &[&str]); 9] = [
    ("car", 194_000, &["hatchback"]),
    ("pickup", 188_000, &["pickup truck"]),
    ("truck", 213_000, &["lorry"]),
    ("motorbike", 86_000, &["motorcycle", "bike"]),
    ("armoured", 147_000, &["armored", "carrier", "apc"]),
    ("rowboat", 55_000, &["rowing boat"]),
    ("ship", 232_000, &["sailing ship"]),
    ("hovercraft", 165_000, &[]),
    ("spaceship", 186_000, &["starfighter"]),
];

/// How many it gets when nothing is said: as many as a game's budget for one thing seen close allows.
pub fn usual(kind: &str) -> u32 { KINDS.iter().find(|k| k.0 == kind).map_or(60_000, |k| k.1).min(180_000) }

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum State { #[default] Clean, Dirty, Wrecked }

pub const STATES: [(&str, State); 3] = [("clean", State::Clean), ("dirty", State::Dirty), ("wrecked", State::Wrecked)];

/// How it is painted: nothing its shape hangs on.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Painted { pub state: State, pub paint: Option<[f64; 3]>, pub second: Option<[f64; 3]>, /** Its pictures' size; 0 for none. */ pub pixels: u32 }

/// What decides the shape of one, and its look.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Spec { pub kind: String, pub wrecked: bool, pub seed: u64, pub tris: u32, #[serde(skip)] pub look: Painted }

impl Spec { fn shape(&self) -> (&str, bool, u64, u32) { (&self.kind, self.wrecked, self.seed, self.tris) } }

/// All of it that is on one bone and of one stuff.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Piece { pub of: Spec, pub part: u16 }

fn drawn(kind: &str, coarse: f64) -> Rig {
    let mut b = Rig::new(coarse);
    match kind {
        "pickup" => car::pickup(&mut b),
        "truck" => truck::lorry(&mut b),
        "motorbike" => bike::motorbike(&mut b),
        "armoured" => armour::carrier(&mut b),
        "rowboat" => boat::rowing(&mut b),
        "ship" => ship::sailing(&mut b),
        "hovercraft" => hover::hovercraft(&mut b),
        "spaceship" => space::spaceship(&mut b),
        _ => car::hatchback(&mut b),
    }
    b
}

fn build(s: &Spec) -> Rig {
    let meant = KINDS.iter().find(|k| k.0 == s.kind).map_or(60_000, |k| k.1) as f64;
    let want = f64::from(s.tris.max(1));
    // Up to a third can go by thinning what is not seen first; only past that is it drawn with fewer points.
    let few = meant / want;
    let mut coarse = if few < 1. { few.sqrt().max(0.5) } else { (few / 1.5).sqrt().clamp(1., 2.2) };
    let mut b = drawn(&s.kind, coarse);
    while b.tris() as f64 > want * 1.55 && coarse < 2.2 { coarse = (coarse * 1.4).min(2.2); b = drawn(&s.kind, coarse) }
    if s.wrecked { wreck::wreck(&mut b, &s.kind, s.seed) } else { wreck::wiped(&mut b) }
    b.share = (want * 1.05 / b.tris().max(1) as f64).min(1.);
    b
}

/// One vehicle's parts, from what is kept of those made a moment ago: each part asks for all of it.
pub fn built(s: &Spec) -> Arc<Rig> {
    static KEPT: Mutex<Vec<(Spec, Arc<Rig>)>> = Mutex::new(Vec::new());
    let kept = || KEPT.lock().unwrap_or_else(|e| e.into_inner());
    let mut k = kept();
    // Held while it is made: every part of it is asked for at once.
    if let Some(i) = k.iter().position(|x| x.0.shape() == s.shape()) { let x = k.remove(i); k.push(x.clone()); return x.1 }
    let made = Arc::new(build(s));
    if k.len() >= 3 { k.remove(0); }
    k.push((s.clone(), made.clone()));
    made
}

pub fn make(p: &Piece) -> Result<Mesh, String> {
    let b = built(&p.of);
    let part = b.parts.get(p.part as usize).ok_or("no such part")?;
    if part.2.t.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    let m = part.2.mesh();
    let n = part.2.t.len();
    // Little things keep all they have: there is nothing in them to spare.
    let share = b.share_of(part.1);
    let mut m = if share > 0.97 || n < 40 { m } else { crate::solid::fewer(&m, ((n as f64 * share) as usize).max(24), 0.).unwrap_or(m) };
    // Points at one place are joined when a model is finished, and what is joined cannot move apart:
    // what hangs on each bone stands a few thousandths of a millimetre from the rest.
    let bone = b.parts.iter().position(|q| q.0 == part.0).unwrap_or(0) as f32;
    Arc::make_mut(&mut m.positions).iter_mut().for_each(|p| { p[0] += bone * 4e-6; p[1] += bone * 3e-6 });
    Ok(m)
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

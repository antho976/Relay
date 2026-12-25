//! Vehicles whole (docs/ART.md, "Vehicles"): bodywork, wheels, cabins, hulls and sails, each moving part on a bone of its
//! own that stands where it turns, in three states: clean, dirty, wrecked.

pub mod armour;
pub mod bay;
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
    ("car", 204_000, &["hatchback"]),
    ("pickup", 196_000, &["pickup truck"]),
    ("truck", 221_000, &["lorry"]),
    ("motorbike", 100_000, &["motorcycle", "bike"]),
    ("armoured", 172_000, &["armored", "carrier", "apc"]),
    ("rowboat", 55_000, &["rowing boat"]),
    ("ship", 256_000, &["sailing ship"]),
    ("hovercraft", 172_000, &[]),
    ("spaceship", 187_000, &["starfighter"]),
];

/// How many it gets when nothing is said: within what the checks allow one thing (120,000).
pub fn usual(kind: &str) -> u32 { KINDS.iter().find(|k| k.0 == kind).map_or(60_000, |k| k.1).min(116_000) }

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
    // More than half can go by thinning, where it shows least; only past that is it drawn with fewer points.
    let few = meant / want;
    let mut coarse = if few < 1. { few.sqrt().max(0.5) } else { (few / 2.3).sqrt().clamp(1., 2.2) };
    let mut b = drawn(&s.kind, coarse);
    while b.tris() as f64 > want * 2.9 && coarse < 2.2 { coarse = (coarse * 1.4).min(2.2); b = drawn(&s.kind, coarse) }
    if s.wrecked { wreck::wreck(&mut b, &s.kind, s.seed) } else { wreck::wiped(&mut b) }
    (b.off, b.left) = off(&b, want);
    b
}

/// How far from what was drawn a part may be, against another: near for painted sheets, over which light runs, and for
/// what is seen from a seat; far for what is under it.
fn leeway(bone: &str, m: rig::M) -> f64 {
    use rig::M;
    if bone.starts_with("steering") { return 0.4 }
    // The two halves of a ram have to stay in one another.
    if bone.starts_with("ram_") || bone.starts_with("rod_") { return 0.2 }
    match m { M::Paint | M::Second | M::Glass | M::Clear | M::Sail => 0.35, M::Plate => 0.12, M::Cabin | M::Seat | M::Glow | M::Lamp => 0.6, M::Steel => 1.5, M::Ink => 0.1, _ => 1. }
}

/// A part with no more triangles than it takes to stay within `off` of what was drawn. Little things keep all they have.
fn thinned(m: Mesh, bone: &str, of: rig::M, off: f64) -> Mesh {
    if off < 1e-6 || m.faces() < 40 { return m }
    // A ram's halves and a cable keep their length however few there are to be: they have to reach.
    let most = if bone.starts_with("ram_") || bone.starts_with("rod_") { 0.004 } else { f64::MAX };
    crate::solid::fewer(&m, 12, (off * leeway(bone, of)).min(most) as f32).unwrap_or(m)
}

/// How far that has to be for all of it to have `want` triangles: the same everywhere, so they stay where there is shape; and how many are left.
fn off(b: &Rig, want: f64) -> (f64, usize) {
    if b.tris() as f64 <= want { return (0., b.tris()) }
    let all: Vec<(&str, rig::M, Mesh)> = b.parts.iter().filter(|p| !p.2.t.is_empty()).map(|p| (p.0.as_str(), p.1, p.2.mesh())).collect();
    // On threads of its own: `built` holds its lock meanwhile, and one of rayon's that waits here could take up another
    // part, ask for that lock and wait for itself.
    let few = |off: f64, i: usize| all.iter().skip(i).step_by(4).map(|(n, m, k)| thinned(k.clone(), n, *m, off).faces()).sum::<usize>();
    let count = |off: f64| std::thread::scope(|s| (0..4).map(|i| s.spawn(move || few(off, i))).collect::<Vec<_>>().into_iter().map(|t| t.join().unwrap_or(0)).sum::<usize>());
    let (mut lo, mut hi) = (1e-5f64, 0.2f64);
    for _ in 0..9 { let mid = (lo * hi).sqrt(); if count(mid) as f64 > want { lo = mid } else { hi = mid } }
    (hi, count(hi))
}

/// One vehicle's parts, from what is kept of those made a moment ago: each part asks for all of it.
pub fn built(s: &Spec) -> Arc<Rig> {
    static KEPT: Mutex<Vec<(Spec, Arc<Rig>)>> = Mutex::new(Vec::new());
    let kept = || KEPT.lock().unwrap_or_else(|e| e.into_inner());
    let mut k = kept();
    // Held while it is made: every part of it is asked for at once.
    if let Some(i) = k.iter().position(|x| x.0.shape() == s.shape()) { let x = k.remove(i); k.push(x.clone()); return x.1 }
    let made = Arc::new(build(s));
    if k.len() >= 6 { k.remove(0); }
    k.push((s.clone(), made.clone()));
    made
}

pub fn make(p: &Piece) -> Result<Mesh, String> {
    let b = built(&p.of);
    let part = b.parts.get(p.part as usize).ok_or("no such part")?;
    if part.2.t.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    let m = part.2.mesh();
    let mut m = thinned(m, &part.0, part.1, b.off);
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

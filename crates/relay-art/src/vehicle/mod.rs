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
pub mod lined;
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
use rig::{Fit, Rig};
use serde::Serialize;
use shell::{cross, dot, len, sub, Shell};
use std::collections::{BTreeMap, HashMap, HashSet};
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

/// All of it that is on one bone and of one stuff; past the last of those, the inner side of each. Those are parts of their
/// own, or the paint would take every bend of a sheet with one close behind it for an edge, and wear it.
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
    for (_, _, s) in &mut b.parts { righted(s) }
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
    b.want = want;
    b
}

/// How far it is thinned, and what of it then gets another side.
fn fitted(b: &Rig) -> Fit {
    // Fewer than it may have: what one can look into is given another side after.
    let mut aim = b.want * 0.94;
    let mut fit = Fit { off: 0., left: 0, open: Vec::new() };
    for _ in 0..3 {
        (fit.off, fit.left) = off(b, aim);
        fit.open = lined::lined(&mut kept(b, fit.off));
        let more = fit.open.iter().flat_map(|o| &o.1).map(Vec::len).sum::<usize>();
        fit.left += more;
        if fit.left as f64 <= b.want { break }
        aim = (b.want - 1.1 * more as f64).max(b.want * 0.5);
    }
    fit
}

/// Every part as it is once triangles have gone.
fn kept(b: &Rig, off: f64) -> Vec<(String, rig::M, Shell)> {
    let some = |i: usize| b.parts.iter().enumerate().skip(i).step_by(4).map(|(n, p)| (n, (p.0.clone(), p.1, thinned(&parted(&p.2), &p.0, p.1, off)))).collect::<Vec<_>>();
    let some = &some;
    let mut all: Vec<_> = std::thread::scope(|s| (0..4).map(|i| s.spawn(move || some(i))).collect::<Vec<_>>().into_iter().flat_map(|t| t.join().unwrap_or_default()).collect());
    all.sort_by_key(|x| x.0);
    all.into_iter().map(|x| x.1).collect()
}

/// The pieces a part is in: which each face is of, what each holds and its surface, and which are not shut.
struct Pieces { of: Vec<u32>, sum: BTreeMap<u32, (f64, f64)>, torn: HashSet<u32> }

fn pieces(s: &Shell) -> Pieces {
    let mut place: HashMap<[i64; 3], u32> = HashMap::new();
    let at: Vec<u32> = s.p.iter().map(|p| { let n = place.len() as u32; *place.entry(p.map(|x| (x * 1e6).round() as i64)).or_insert(n) }).collect();
    let mut up: Vec<u32> = (0..place.len() as u32).collect();
    fn root(up: &mut [u32], mut x: u32) -> u32 { while up[x as usize] != x { up[x as usize] = up[up[x as usize] as usize]; x = up[x as usize] } x }
    for t in &s.t { for v in &t[1..] { let (a, b) = (root(&mut up, at[t[0] as usize]), root(&mut up, at[*v as usize])); up[a.max(b) as usize] = a.min(b) } }
    let of: Vec<u32> = s.t.iter().map(|t| root(&mut up, at[t[0] as usize])).collect();
    let mut sum: BTreeMap<u32, (f64, f64)> = BTreeMap::new();
    let mut sides: HashMap<(u32, u32), i32> = HashMap::new();
    for (t, k) in s.t.iter().zip(&of) {
        let [a, b, c] = t.map(|v| s.p[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        let x = sum.entry(*k).or_default();
        x.0 += dot(a, n) / 6.;
        x.1 += len(n) / 2.;
        for i in 0..3 { let (a, b) = (at[t[i] as usize], at[t[(i + 1) % 3] as usize]); *sides.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } }
    }
    let torn = sides.iter().filter(|x| *x.1 != 0).map(|x| root(&mut up, x.0 .0)).collect();
    Pieces { of, sum, torn }
}

/// Turns every shut piece that was drawn inside out the right way round.
fn righted(s: &mut Shell) {
    let p = pieces(s);
    let wrong = |k: &u32| !p.torn.contains(k) && p.sum[k].0 < -1e-10;
    let mut turned: HashSet<u32> = HashSet::new();
    for (t, k) in s.t.iter_mut().zip(&p.of) { if wrong(k) { t.swap(1, 2); turned.extend(*t) } }
    for v in turned { let n = &mut s.n[v as usize]; *n = n.map(|x| 0. - x) }
}

/// A part's pieces by how thick they are, each heap with how far its surface may stand off: a plate that loses its thickness
/// is two sides in one place, of which either may be the one that is seen.
fn parted(s: &Shell) -> Vec<(f64, Shell)> {
    let Pieces { of, sum, torn } = pieces(s);
    // Twice what it holds by its surface is how thick a plate is.
    let most = |k: u32| {
        let (holds, bare) = sum[&k];
        let may = 0.3 * 2. * holds.abs() / bare.max(1e-12);
        // In steps, so that there are few heaps.
        if torn.contains(&k) || may > 0.008 { 9 } else { (may / 0.000125).log2().floor().clamp(0., 6.) as usize }
    };
    let mut heaps: BTreeMap<usize, Shell> = BTreeMap::new();
    let mut new: HashMap<(usize, u32), u32> = HashMap::new();
    for ((t, soft), k) in s.t.iter().zip(&s.soft).zip(&of) {
        let h = most(*k);
        let o = heaps.entry(h).or_default();
        let t = t.map(|v| *new.entry((h, v)).or_insert_with(|| o.own(s.p[v as usize], s.n[v as usize])));
        o.t.push(t);
        o.soft.push(*soft);
    }
    heaps.into_iter().map(|(h, s)| (if h == 9 { f64::MAX } else { 0.000125 * f64::powi(2., h as i32) }, s)).collect()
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
fn thinned(heaps: &[(f64, Shell)], bone: &str, of: rig::M, off: f64) -> Shell {
    // A ram's halves and a cable keep their length however few there are to be: they have to reach.
    let most = if bone.starts_with("ram_") || bone.starts_with("rod_") { 0.004 } else { f64::MAX };
    // And the ropes that hold a foresail keep their points, or they could not bend as it draws them along.
    let whole = of == rig::M::Rope && bone.starts_with("jib_");
    let mut out = Shell::default();
    for (may, s) in heaps {
        if whole || off < 1e-6 || s.t.len() < 40 { out.add(s); continue }
        // What is made of a thousand thin boards has to give some of them up too.
        let by = (off * leeway(bone, of)).min(most);
        match crate::solid::fewer(&s.mesh(), 12, by.min(may.max(by * 0.25)) as f32) { Ok(m) => out.add(&Shell::of(&m)), Err(_) => out.add(s) }
    }
    out
}

/// How far that has to be for all of it to have `want` triangles: the same everywhere, so they stay where there is shape; and how many are left.
fn off(b: &Rig, want: f64) -> (f64, usize) {
    if b.tris() as f64 <= want { return (0., b.tris()) }
    type Heaps = Vec<(f64, Shell)>;
    let all: Vec<(&str, rig::M, Heaps)> = b.parts.iter().filter(|p| !p.2.t.is_empty()).map(|p| (p.0.as_str(), p.1, parted(&p.2))).collect();
    // On threads of its own: `built` holds its lock meanwhile, and one of rayon's that waits here could take up another
    // part, ask for that lock and wait for itself.
    let few = |off: f64, i: usize| all.iter().skip(i).step_by(4).map(|(n, m, k)| thinned(k, n, *m, off).t.len()).sum::<usize>();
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
    let (n, inner) = (p.part as usize % b.parts.len().max(1), p.part as usize >= b.parts.len());
    let part = b.parts.get(n).ok_or("no such part")?;
    if part.2.t.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    let fit = b.fit();
    let mut s = if fit.off < 1e-6 { part.2.clone() } else { thinned(&parted(&part.2), &part.0, part.1, fit.off) };
    if inner {
        let mut sides = Shell::default();
        for (by, open) in &fit.open { let back = lined::turned(&s, &open[n], *by); s.add(&back); sides.add(&back) }
        s = sides;
    }
    let mut m = s.mesh();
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

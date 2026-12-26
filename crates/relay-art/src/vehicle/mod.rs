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
pub fn usual(kind: &str) -> u32 { KINDS.iter().find(|k| k.0 == kind).map_or(60_000, |k| k.1).min(118_000) }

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
    b.keep = ((want / f64::from(usual(&s.kind)) - 0.4) / 0.55).clamp(0., 1.);
    b
}

/// How far it is thinned, and what of it then gets another side.
fn fitted(b: &Rig) -> Fit {
    let eyes: Vec<shell::P> = b.points.iter().filter(|p| ["seat", "driver", "pilot"].iter().any(|n| p.name.starts_with(n))).flat_map(|p| [p.at, shell::add(p.at, [0., 0., 0.6])]).collect();
    let (seen, dot) = lined::shown(&b.parts, &eyes);
    let heaps: Vec<_> = b.parts.iter().zip(&seen).map(|(p, seen)| parted(&p.2, p.1, seen, dot)).collect();
    let mut fit = Fit { off: 0., left: 0, open: Vec::new(), heaps, keep: b.keep };
    // Fewer than it may have: what one can look into is given another side after. How many those are shows only then.
    let mut more = b.want * 0.05;
    for _ in 0..4 {
        (fit.off, fit.left) = off(b, &fit, (b.want * 0.997 - more).max(b.want * 0.5));
        // So few are wanted that there is no room for every little thing.
        while fit.left as f64 > b.want && fit.keep > 0. { fit.keep = (fit.keep - 0.5).max(0.); (fit.off, fit.left) = off(b, &Fit { off: 0., ..fit.clone() }, b.want * 0.95) }
        fit.open = lined::lined(&mut kept(b, &fit));
        let all = fit.open.iter().flat_map(|o| &o.1).map(Vec::len).sum::<usize>();
        fit.left += all;
        let of = fit.left as f64 / b.want;
        if of <= 1. && (of > 0.985 || fit.off == 0.) { break }
        more = all as f64 * if of > 1. { 1.03 } else { 1.01 };
    }
    fit
}

/// Every part as it is once triangles have gone.
fn kept(b: &Rig, fit: &Fit) -> Vec<(String, rig::M, Shell)> {
    let some = |i: usize| b.parts.iter().zip(&fit.heaps).enumerate().skip(i).step_by(4).map(|(n, (p, h))| (n, (p.0.clone(), p.1, if fit.off < 1e-6 { p.2.clone() } else { thinned(h, &p.0, p.1, fit.off, fit.keep) }))).collect::<Vec<_>>();
    let some = &some;
    let mut all: Vec<_> = std::thread::scope(|s| (0..4).map(|i| s.spawn(move || some(i))).collect::<Vec<_>>().into_iter().flat_map(|t| t.join().unwrap_or_default()).collect());
    all.sort_by_key(|x| x.0);
    all.into_iter().map(|x| x.1).collect()
}

/// The pieces a part is in: which each face is of, what each holds and its surface, which are not shut, of each how
/// much of its surface is round, and that over how far from its middle it is so; and how long each is.
struct Pieces { long: HashMap<u32, f64>, of: Vec<u32>, sum: BTreeMap<u32, (f64, f64)>, torn: HashSet<u32>, round: BTreeMap<u32, (f64, f64)> }

fn pieces(s: &Shell) -> Pieces {
    let mut place: HashMap<[i64; 3], u32> = HashMap::new();
    let at: Vec<u32> = s.p.iter().map(|p| { let n = place.len() as u32; *place.entry(p.map(|x| (x * 1e6).round() as i64)).or_insert(n) }).collect();
    let mut up: Vec<u32> = (0..place.len() as u32).collect();
    fn root(up: &mut [u32], mut x: u32) -> u32 { while up[x as usize] != x { up[x as usize] = up[up[x as usize] as usize]; x = up[x as usize] } x }
    for t in &s.t { for v in &t[1..] { let (a, b) = (root(&mut up, at[t[0] as usize]), root(&mut up, at[*v as usize])); up[a.max(b) as usize] = a.min(b) } }
    let of: Vec<u32> = s.t.iter().map(|t| root(&mut up, at[t[0] as usize])).collect();
    let mut sum: BTreeMap<u32, (f64, f64)> = BTreeMap::new();
    let mut sides: HashMap<(u32, u32), i32> = HashMap::new();
    // The first face at each side, and how sharply each bends most from one beside it.
    let mut first: HashMap<(u32, u32), usize> = HashMap::new();
    let ways: Vec<shell::P> = s.t.iter().map(|t| { let [a, b, c] = t.map(|v| s.p[v as usize]); cross(sub(b, a), sub(c, a)) }).collect();
    let mut turns = vec![0f64; s.t.len()];
    for (j, (t, k)) in s.t.iter().zip(&of).enumerate() {
        let n = ways[j];
        let x = sum.entry(*k).or_default();
        x.0 += dot(s.p[t[0] as usize], n) / 6.;
        x.1 += len(n) / 2.;
        for i in 0..3 {
            let (a, b) = (at[t[i] as usize], at[t[(i + 1) % 3] as usize]);
            let side = (a.min(b), a.max(b));
            *sides.entry(side).or_default() += if a < b { 1 } else { -1 };
            let Some(o) = first.insert(side, j) else { continue };
            let (l, p, q) = (len(sub(s.p[t[i] as usize], s.p[t[(i + 1) % 3] as usize])), len(n), len(ways[o]));
            if l < 1e-9 || p < 1e-12 || q < 1e-12 { continue }
            // What is round bends a little from one face to the next as wide; a corner bends more, a bevel is narrower.
            let bend = (dot(n, ways[o]) / (p * q)).clamp(-1., 1.).acos();
            if (0.01..0.6).contains(&bend) && p.max(q) < 2.5 * p.min(q) { let turn = bend * 2. * l / (p + q); for f in [j, o] { turns[f] = turns[f].max(turn) } }
        }
    }
    let mut round: BTreeMap<u32, (f64, f64)> = BTreeMap::new();
    for ((n, k), turn) in ways.iter().zip(&of).zip(&turns) { if *turn > 0.5 { let r = round.entry(*k).or_default(); r.0 += len(*n) / 2.; r.1 += len(*n) / 2. * turn } }
    let torn = sides.iter().filter(|x| *x.1 != 0).map(|x| root(&mut up, x.0 .0)).collect();
    let mut ends: HashMap<u32, [shell::P; 2]> = HashMap::new();
    for (t, k) in s.t.iter().zip(&of) { for v in t { let p = s.p[*v as usize]; let e = ends.entry(*k).or_insert([p, p]); for i in 0..3 { e[0][i] = e[0][i].min(p[i]); e[1][i] = e[1][i].max(p[i]) } } }
    let long = ends.into_iter().map(|(k, [a, b])| (k, len(sub(b, a)))).collect();
    Pieces { long, of, sum, torn, round }
}

/// Turns every shut piece that was drawn inside out the right way round.
fn righted(s: &mut Shell) {
    let p = pieces(s);
    let wrong = |k: &u32| !p.torn.contains(k) && p.sum[k].0 < -1e-10;
    let mut turned: HashSet<u32> = HashSet::new();
    for (t, k) in s.t.iter_mut().zip(&p.of) { if wrong(k) { t.swap(1, 2); turned.extend(*t) } }
    for v in turned { let n = &mut s.n[v as usize]; *n = n.map(|x| 0. - x) }
}

/// Pieces of a part that may be thinned alike: how far their surface may stand off at most, and how much sooner than others;
/// which of them is at each place, and of each the least and the most surface it may be left with.
#[derive(Clone)]
pub struct Heap { may: f64, loose: f64, of: Shell, at: HashMap<[u32; 3], u32>, room: Vec<[f64; 2]> }

/// A place as a mesh has it.
fn place(p: shell::P) -> [u32; 3] { p.map(|x| (x as f32 + 0.).to_bits()) }

fn bare(s: &Shell, t: &[u32; 3]) -> f64 { let [a, b, c] = t.map(|v| s.p[v as usize]); len(cross(sub(b, a), sub(c, a))) / 2. }

/// Some of its faces, with the points they need.
fn only(s: &Shell, is: impl Fn(&[u32; 3]) -> bool) -> Shell {
    let (mut o, mut new) = (Shell::default(), HashMap::new());
    for (t, soft) in s.t.iter().zip(&s.soft).filter(|x| is(x.0)) {
        let t = t.map(|v| *new.entry(v).or_insert_with(|| o.own(s.p[v as usize], s.n[v as usize])));
        o.t.push(t);
        o.soft.push(*soft);
    }
    o
}

impl Heap {
    /// With no more triangles than it takes to stay within `by`. What is thinner than that would be gone, a rope or a bar and
    /// the one beside it not, and a small hole would be shut: a piece that loses too much of itself, or gains, is thinned
    /// again by itself, nearer. `keep` is how strictly: 1 wholly, 0 not at all.
    fn fewer(&self, by: f64, keep: f64) -> Shell {
        let of = |s: &Shell, t: &[u32; 3]| self.at.get(&place(s.p[t[0] as usize])).copied().unwrap_or(0);
        let (mut out, mut left, mut by) = (Shell::default(), self.of.clone(), by);
        for _ in 0..4 {
            let Ok(m) = crate::solid::fewer(&left.mesh(), 12, by as f32) else { by /= 2.; continue };
            let now = Shell::of(&m);
            let mut has = vec![0.; self.room.len()];
            now.t.iter().for_each(|t| has[of(&now, t) as usize] += bare(&now, t));
            let poor: Vec<bool> = has.iter().zip(&self.room).map(|(a, [b, c])| *a < b * keep || a * keep > *c).collect();
            out.add(&only(&now, |t| !poor[of(&now, t) as usize]));
            left = only(&left, |t| poor[of(&left, t) as usize]);
            if left.t.is_empty() { return out }
            by /= 2.;
        }
        out.add(&left);
        out
    }
}

/// A part's pieces in heaps. A plate that loses its thickness is two sides in one place, of which either may be the one that
/// is seen; what is round and in sight, as a wheel, a pipe or a lamp, keeps enough sides to look it; and what hardly
/// anybody ever sees gives up its triangles first. `seen` is how much is seen of each face, on dots
/// `dot` wide.
fn parted(s: &Shell, m: rig::M, seen: &[f64], dot: f64) -> Vec<Heap> {
    let Pieces { long, of, sum, torn, round } = pieces(s);
    let mut sight: HashMap<u32, f64> = HashMap::new();
    of.iter().zip(seen).for_each(|(k, a)| *sight.entry(*k).or_default() += a);
    let kind = |k: u32| {
        let (holds, bare) = sum[&k];
        let part = sight[&k] / bare.max(1e-12);
        let loose = if part <= 0. { 3u8 } else if part < 0.02 { 2 } else if part < 0.06 { 1 } else { 0 };
        // Twice what it holds by its surface is how thick a plate is, and of a bar how far its side is from its middle. A plate
        // has more surface than a bar as long. A pad lies on what is behind it, and of a bar as thin as a dot nobody sees the sides, unless it is part of a letter.
        let thick = 2. * holds.abs() / bare.max(1e-12);
        let bar = bare < 3. * std::f64::consts::TAU * thick * long[&k];
        let share = if m == rig::M::Seat || bar && thick < 1.5 * dot && !matches!(m, rig::M::Plate | rig::M::Ink) { 1. } else if bar { 0.5 } else { 0.4 };
        let mut may = if torn.contains(&k) || loose == 3 { f64::MAX } else { share * thick };
        if may > 0.008 { may = f64::MAX }
        // Something as large as a ship is looked at from farther off.
        if let Some((area, turns)) = round.get(&k) { let r = area / turns;
            if loose == 0 && r > 0.015 && *area > 0.02_f64.max(0.25 * bare) && m != rig::M::Seat { may = may.min((0.01 * r.sqrt()).max(dot - 0.006)) }
        }
        // In steps, so that there are few heaps.
        (if may > 0.008 { 13 } else { ((may / 0.000125).log2() * 2.).floor().clamp(0., 12.) as u8 }, loose)
    };
    let kinds: HashMap<u32, (u8, u8)> = sum.keys().map(|k| (*k, kind(*k))).collect();
    let mut heaps: BTreeMap<(u8, u8), Heap> = BTreeMap::new();
    let mut new: HashMap<((u8, u8), u32), u32> = HashMap::new();
    let mut nth: HashMap<u32, u32> = HashMap::new();
    for ((t, soft), k) in s.t.iter().zip(&s.soft).zip(&of) {
        let h = kinds[k];
        let o = heaps.entry(h).or_insert_with(|| Heap { may: if h.0 == 13 { f64::MAX } else { 0.000125 * 2f64.powf(f64::from(h.0) / 2.) }, loose: [1., 1.6, 3., 6.][h.1 as usize], of: Shell::default(), at: HashMap::new(), room: Vec::new() });
        let k = *nth.entry(*k).or_insert_with(|| { o.room.push([if h.1 == 3 && sum[k].1 > 200. * dot * dot { 0.5 } else { 0.7 }, 1.05].map(|x| x * sum[k].1)); o.room.len() as u32 - 1 });
        let t = t.map(|v| *new.entry((h, v)).or_insert_with(|| { let p = s.p[v as usize]; o.at.insert(place(p), k); o.of.own(p, s.n[v as usize]) }));
        o.of.t.push(t);
        o.of.soft.push(*soft);
    }
    heaps.into_values().collect()
}

/// How far from what was drawn a part may be, against another: near for painted sheets, over which light runs, and for
/// what is seen from a seat; far for what is under it.
fn leeway(bone: &str, m: rig::M) -> f64 {
    use rig::M;
    if bone.starts_with("steering") { return 0.4 }
    // The two halves of a ram have to stay in one another; the spring round them need not.
    if m == M::Second && bone.starts_with("rod_") { return 0.6 }
    if bone.starts_with("ram_") || bone.starts_with("rod_") { return 0.2 }
    match m { M::Paint | M::Second | M::Glass | M::Clear | M::Sail => 0.35, M::Plate => 0.12, M::Cabin | M::Seat | M::Glow | M::Lamp => 0.6, M::Steel => 1.5, M::Ink => 0.1, _ => 1. }
}

/// A part with no more triangles than it takes to stay within `off` of what was drawn. Little things keep all they have.
fn thinned(heaps: &[Heap], bone: &str, of: rig::M, off: f64, keep: f64) -> Shell {
    // A ram's halves and a cable keep their length however few there are to be: they have to reach.
    let most = if bone.starts_with("ram_") || bone.starts_with("rod_") { 0.004 } else { f64::MAX };
    // And the ropes that hold a foresail keep their points, or they could not bend as it draws them along.
    let whole = of == rig::M::Rope && bone.starts_with("jib_");
    let mut out = Shell::default();
    for h in heaps {
        let Heap { may, loose, of: s, .. } = h;
        if whole || off < 1e-6 || s.t.len() < 40 { out.add(s); continue }
        // What is made of a thousand thin boards has to give some of them up too.
        let by = (off * leeway(bone, of) * loose).min(most);
        out.add(&h.fewer(by.min(may.max(by * 0.25)), keep));
    }
    out
}

/// How far that has to be for all of it to have `want` triangles: the same everywhere, so they stay where there is shape; and how
/// many are left. `fit` says how far it was the last time, or 0.
fn off(b: &Rig, fit: &Fit, want: f64) -> (f64, usize) {
    let (last, keep) = (fit.off, fit.keep);
    if b.tris() as f64 <= want { return (0., b.tris()) }
    let all: Vec<(&str, rig::M, &Vec<Heap>)> = b.parts.iter().zip(&fit.heaps).filter(|p| !p.1.is_empty()).map(|(p, h)| (p.0.as_str(), p.1, h)).collect();
    // On threads of its own: `built` holds its lock meanwhile, and one of rayon's that waits here could take up another
    // part, ask for that lock and wait for itself.
    let few = |off: f64, i: usize| all.iter().skip(i).step_by(4).map(|(n, m, k)| thinned(k, n, *m, off, keep).t.len()).sum::<usize>();
    let count = |off: f64| std::thread::scope(|s| (0..4).map(|i| s.spawn(move || few(off, i))).collect::<Vec<_>>().into_iter().map(|t| t.join().unwrap_or(0)).sum::<usize>());
    // Near what it was, when there is a last time.
    for (mut lo, mut hi, steps) in [(last * 0.75, last * 1.35, 5), (1e-5, 0.2, 10)] {
        if last < 1e-5 && steps == 5 { continue }
        for _ in 0..steps { let mid = (lo * hi).sqrt(); if count(mid) as f64 > want { lo = mid } else { hi = mid } }
        let n = count(hi);
        if n as f64 <= want || steps == 10 { return (hi, n) }
    }
    (last, b.tris())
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
    let mut s = if fit.off < 1e-6 { part.2.clone() } else { thinned(&fit.heaps[n], &part.0, part.1, fit.off, fit.keep) };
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

#[cfg(test)]
mod tests {
    use super::*;
    use shell::P;

    /// Where each piece begins and ends.
    fn ends(s: &Shell, of: &[u32]) -> BTreeMap<u32, [P; 2]> {
        let mut all = BTreeMap::new();
        for p in s.t.iter().zip(of).flat_map(|(t, k)| t.map(|v| (*k, s.p[v as usize]))) {
            let e: &mut [P; 2] = all.entry(p.0).or_insert([p.1; 2]);
            for i in 0..3 { e[0][i] = e[0][i].min(p.1[i]); e[1][i] = e[1][i].max(p.1[i]) }
        }
        all
    }

    #[test]
    fn what_is_round_stays_round() {
        // One with all it is drawn with would tell nothing: these give up near half of it.
        for kind in ["car", "truck", "armoured", "hovercraft"] {
            let b = build(&Spec { kind: kind.into(), wrecked: false, seed: 1, tris: usual(kind), look: Painted::default() });
            let fit = b.fit();
            let share = fit.left as f64 / b.want;
            assert!(share > 0.95 && share <= 1., "{kind} has {} triangles of the {} it may have", fit.left, b.want);
            let (mut n, mut poor) = (0, Vec::new());
            for (((bone, m, was), (_, _, now)), seen) in b.parts.iter().zip(kept(&b, fit)).zip(lined::shown(&b.parts, &[]).0) {
                let (p, q) = (pieces(was), pieces(&now));
                let (from, to) = (ends(was, &p.of), ends(&now, &q.of));
                let mut sight: HashMap<u32, f64> = HashMap::new();
                p.of.iter().zip(&seen).for_each(|(k, a)| *sight.entry(*k).or_default() += a);
                for (k, (area, turns)) in &p.round {
                    // Wheels, pipes, lamps: from the size of a hand, shut, in sight, and round for most of what they are.
                    let (bare, r) = (p.sum[k].1, area / turns);
                    if !(0.02..0.5).contains(&r) || *area < 0.6 * bare || bare < 0.02 || p.torn.contains(k) || sight[k] < 0.06 * bare { continue }
                    let far = |x: &[P; 2]| len(sub(x[0], from[k][0])) + len(sub(x[1], from[k][1]));
                    let Some((near, _)) = to.iter().min_by(|a, b| far(a.1).total_cmp(&far(b.1))) else { continue };
                    // One with six sides has lost a twentieth of what is round of it, one with sixteen half a hundredth.
                    let left = q.sum[near].1 / bare;
                    if left < 0.962 { poor.push(format!("{kind}: something round of {m:?} on {bone}, {:.0} mm from its middle, keeps {:.1} % of its surface", r * 1000., left * 100.)) }
                    n += 1;
                }
            }
            assert!(poor.is_empty(), "{poor:#?}");
            assert!(n > 10, "{kind} has only {n} round things");
        }
    }

    #[test]
    fn what_is_thin_stays_there() {
        // The ship has the most ropes and bars, the spaceship the smallest marks and holes.
        for kind in ["ship", "spaceship"] {
            let b = build(&Spec { kind: kind.into(), wrecked: false, seed: 1, tris: usual(kind), look: Painted::default() });
            let (mut n, mut lost) = (0, Vec::new());
            for ((bone, m, was), (_, _, now)) in b.parts.iter().zip(kept(&b, b.fit())) {
                let p = pieces(was);
                let at: HashMap<[u32; 3], u32> = was.t.iter().zip(&p.of).flat_map(|(t, k)| t.map(|v| (place(was.p[v as usize]), *k))).collect();
                let mut has: BTreeMap<u32, f64> = p.sum.iter().filter(|x| x.1 .1 > 1e-6).map(|(k, _)| (*k, 0.)).collect();
                for t in &now.t { if let Some(a) = has.get_mut(&at[&place(now.p[t[0] as usize])]) { *a += bare(&now, t) } }
                let from = ends(was, &p.of);
                for (k, a) in has {
                    let left = a / p.sum[&k].1;
                    if !(0.49..1.06).contains(&left) { lost.push(format!("{kind}: of something of {m:?} on {bone} at {:.2?} there is {:.0} % left", from[&k][0], left * 100.)) }
                    n += 1;
                }
            }
            assert!(lost.is_empty(), "{} of {n}: {:#?}", lost.len(), &lost[..lost.len().min(12)]);
        }
    }
}

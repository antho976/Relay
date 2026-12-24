//! Bone that grows out of a skin: plates with cracks between them, thick where there is most of it and thin islands
//! toward its edge, where the skin rises to them. Each plate is one stiff piece as the body bends, and from some a
//! spike grows. Where the plates are is worked out from places in space brought down onto the skin, so that a body of
//! few triangles and the fine one its pictures are made of have the same.

use super::horn::Horn;
use super::soup::mixed;
use super::{ease, Frame, Site};
use crate::hide::ground::{Foot, Ground};
use crate::hide::marks::chance;
use crate::hide::places::Where;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;
use std::collections::{BTreeSet, HashMap};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Crust {
    /// One of [`KINDS`].
    pub kind: String,
    /// How much of the place it covers.
    pub much: f64,
    /// Metres across a plate, and how far it stands out.
    pub size: f64,
    pub thick: f64,
    /// How many of its plates have a spike, 0 to 1, and how long the longest is.
    pub spikes: f64,
    pub long: f64,
    /// Metres round a place on a bone that it reaches.
    pub reach: f64,
    pub color: Option<[f64; 3]>,
    pub mat: String,
}

/// What a kind is: metres across a plate and thick, how wide its cracks are and its edge is rounded (of its width),
/// how far it stands up at its upper end, and how much it is cracked itself.
pub struct Kind {
    pub name: &'static str,
    pub size: f64,
    pub thick: f64,
    gap: f32,
    edge: f32,
    tilt: f32,
    cracks: f32,
}

pub const KINDS: [Kind; 3] = [
    Kind { name: "plates", size: 0.046, thick: 0.011, gap: 0.10, edge: 0.20, tilt: 0.25, cracks: 1. },
    Kind { name: "scutes", size: 0.021, thick: 0.005, gap: 0.05, edge: 0.16, tilt: 0.75, cracks: 0.2 },
    Kind { name: "knobs", size: 0.024, thick: 0.009, gap: 0.22, edge: 0.42, tilt: 0., cracks: 0.35 },
];

pub fn kind(n: &str) -> Option<&'static Kind> {
    KINDS.iter().find(|k| k.name == n)
}

/// The most triangles it adds to the body itself and to the fine one: at one place, and at all of them together.
const LIGHT: [f32; 2] = [14_000., 30_000.];
const FINE: [f32; 2] = [420_000., 1_100_000.];

/// The middle of a plate, on the skin.
struct Seed {
    at: V3,
    up: V3,
    /// How far from the skin it was, squared and weighed: one from far off has less of it, or none.
    off: f32,
    /// How much of a plate it is, 0 for bare skin.
    much: f32,
    hang: Vec<(u16, f32)>,
    /// Its own numbers.
    rand: [f32; 4],
}

/// What it does at a place: how far out, how much of a plate it is (0 skin, to 0.4 beside one, from 0.5 on one), which
/// one, and how far that is one stiff piece there.
#[derive(Default, Clone, Copy)]
struct Says {
    out: f32,
    mark: f32,
    of: usize,
    stiff: f32,
}

struct Bed {
    seeds: Vec<Seed>,
    /// The seeds in a box and in those beside it.
    boxes: Boxes,
    wide: f32,
    thick: f32,
    seed: u32,
    kind: &'static Kind,
    fine: bool,
}

type Boxes = HashMap<[i32; 3], Vec<u32>>;

/// Each into its box and those beside it, so that one look finds all that are near.
fn beside(at: impl Iterator<Item = (u32, V3)>, w: f32) -> Boxes {
    let mut m = Boxes::new();
    for (i, p) in at {
        let b = boxed(p, w);
        for x in -1..=1 { for y in -1..=1 { for z in -1..=1 { m.entry([b[0] + x, b[1] + y, b[2] + z]).or_default().push(i) } } }
    }
    m
}

/// What a plate hangs on: nearly all on the bone that has most of it, since one that is half on each of two bent bones shrinks between them.
fn stiff(mut h: Vec<(u16, f32)>) -> Vec<(u16, f32)> {
    let most = h.iter().fold(0f32, |a, h| a.max(h.1));
    h.iter_mut().for_each(|h| h.1 = (h.1 / most).powi(4));
    h.retain(|h| h.1 > 0.02);
    let sum: f32 = h.iter().map(|h| h.1).sum();
    h.iter_mut().for_each(|h| h.1 /= sum);
    h
}

fn boxed(p: V3, w: f32) -> [i32; 3] {
    p.map(|x| (x / w).floor() as i32)
}

/// A number for a box of space.
fn number(b: [i32; 3], seed: u32) -> u32 {
    b.iter().fold(seed ^ 0x9e37_79b9, |h, x| (h ^ *x as u32).wrapping_mul(0x0100_0193).rotate_left(13).wrapping_mul(0x85eb_ca6b))
}

/// How far apart the nearest and the next of places strewn in space are from `p`, in boxes: 0 on the line between two.
fn cracks(p: V3, w: f32, seed: u32) -> f32 {
    let b = boxed(p, w);
    let (mut a, mut c) = (f32::MAX, f32::MAX);
    for x in -1..=1 { for y in -1..=1 { for z in -1..=1 {
        let o = [b[0] + x, b[1] + y, b[2] + z];
        let n = number(o, seed);
        let q: V3 = std::array::from_fn(|k| (o[k] as f32 + chance(n, k as u32)) * w);
        let d = len(sub(p, q));
        if d < a { (a, c) = (d, a) } else if d < c { c = d }
    } } }
    (c - a) / w
}

/// Smooth noise in space, -1 to 1.
fn noise(p: V3, w: f32, seed: u32) -> f32 {
    let b = boxed(p, w);
    let t: V3 = std::array::from_fn(|k| ease(p[k] / w - b[k] as f32));
    let mut s = 0.;
    for i in 0..8u32 {
        let o = [b[0] + (i & 1) as i32, b[1] + (i >> 1 & 1) as i32, b[2] + (i >> 2) as i32];
        let k = (0..3).map(|k| if i >> k & 1 == 1 { t[k] } else { 1. - t[k] }).product::<f32>();
        s += k * (chance(number(o, seed), 3) * 2. - 1.);
    }
    s
}

impl Bed {
    fn at(&self, p: V3, up: V3) -> Says {
        let near: Vec<(usize, f32)> = self.boxes.get(&boxed(p, self.wide * 1.5)).into_iter().flatten().map(|i| *i as usize).filter(|i| dot(self.seeds[*i].up, up) > -0.3).map(|i| (i, { let d = sub(p, self.seeds[i].at); dot(d, d) + self.seeds[i].off })).collect();
        let k = self.kind;
        let mut s = Says::default();
        let (mut swell, mut plate, mut bed) = (0f32, 0f32, 0f32);
        for (i, d) in &near {
            let a = &self.seeds[*i];
            if a.much <= 0. { continue }
            // How far over its border: less than 0 on it.
            let mut over = f32::MIN;
            // And how far over that to where no plate is beside it: there it has no edge, but runs out into the skin.
            let mut bare = f32::MIN;
            for (j, e) in near.iter().filter(|x| x.0 != *i) {
                let b = &self.seeds[*j];
                let far = (d - e) / (2. * len(sub(b.at, a.at)).max(0.35 * self.wide));
                over = over.max(far);
                bare = bare.max(far - 1.1 * self.wide * f32::from(b.much > 0.));
            }
            if over > self.wide { continue }
            let m = a.much * (1. - ease(over.max(0.) / (0.62 * self.wide)));
            swell = swell.max(m);
            let x = (-over / self.wide - k.gap / 2.) / k.edge;
            if bare >= 0. { continue }
            let rough = 0.30 * noise(p, self.wide * 0.33, 81) + 0.16 * noise(p, self.wide * 0.12, 82);
            let thin = (-bare / self.wide / 0.52 + rough).clamp(0., 1.);
            // The bed of a crack between two is of the same bone.
            let there = 0.30 + 0.70 * ease(thin * 1.7);
            if x <= 0. { bed = bed.max(0.58 * there * (1. - ease((over / self.wide / k.gap - 0.5) / 0.7))); continue }
            let full = (1. - (1. - x.min(1.)).powi(2)).max(0.).sqrt() * (0.12 + 0.88 * ease(thin));
            let v = sub(p, a.at);
            let up = (v[2] / (0.5 * self.wide)).clamp(-1., 1.);
            let own = a.much * (0.55 + 0.45 * a.rand[0]) * full * (1. - k.tilt * 0.5 * (1. - up));
            if own >= plate {
                plate = own;
                s.of = *i;
                s.stiff = there * ease(x * 1.4);
                s.mark = there * (0.58 + 0.42 * x.min(1.));
            }
        }
        s.mark = s.mark.max(0.4 * swell).max(bed);
        if s.stiff > 0. && self.fine {
            // Its own cracks, on some more than on others, and worn pits.
            let q = add(p, mul([noise(p, self.wide * 0.3, 71), noise(p, self.wide * 0.3, 72), noise(p, self.wide * 0.3, 73)], self.wide * 0.09));
            let some = ease((noise(p, self.wide * 1.3, self.seed ^ 74) + 0.45) / 0.7) * k.cracks;
            let line = |w: f32, at: f32, n: u32| 1. - ease(cracks(q, self.wide * w, self.seed ^ n) / at);
            let cut = 0.50 * line(0.52, 0.075, 75) + 0.26 * line(0.24, 0.10, 76);
            plate *= 1. - cut * some;
            plate += 0.055 * noise(p, self.wide * 0.16, 77) + 0.03 * noise(p, self.wide * 0.055, 78);
            s.mark -= 0.12 * cut * some;
        }
        s.out = self.thick * (0.36 * swell + 0.78 * plate.max(0.));
        s
    }
}

/// Lays it over what `of` says of the skin; with the spikes it grows. Gives the names of the parts it made.
pub fn lay(site: &mut Site, c: &Crust, g: &Ground, of: &[Where], places: usize) -> Result<Vec<String>, String> {
    let kind = kind(&c.kind).ok_or("no such crust")?;
    let (wide, thick) = (c.size as f32, c.thick as f32);
    let on = |f: &Foot| -> f32 { let h = g.hang(f); of.iter().map(|w| w.on(g, f, &h)).fold(0., f32::max) };
    // ---- where plates may be: places strewn in boxes by the skin there, each brought down onto it
    let mut there: BTreeSet<[i32; 3]> = BTreeSet::new();
    let faces: Vec<[u32; 3]> = g.tris().collect();
    for t in &faces {
        let p = t.map(|v| g.mesh.positions[v as usize]);
        let (lo, hi): (V3, V3) = (std::array::from_fn(|k| p.iter().map(|p| p[k]).fold(f32::MAX, f32::min)), std::array::from_fn(|k| p.iter().map(|p| p[k]).fold(f32::MIN, f32::max)));
        let (a, b) = (boxed(sub(lo, [0.5 * wide; 3]), wide), boxed(add(hi, [0.5 * wide; 3]), wide));
        if (0..3).map(|k| (b[k] - a[k]) as i64 + 1).product::<i64>() > 512 { continue }
        for x in a[0]..=b[0] { for y in a[1]..=b[1] { for z in a[2]..=b[2] { there.insert([x, y, z]); } } }
        if there.len() > 400_000 { return Err(format!("crust() `size` is {wide}, too small for a body this large: over 400000 plates")) }
    }
    use rayon::prelude::*;
    let level = 0.86 - 0.66 * c.much as f32;
    let there: Vec<[i32; 3]> = there.into_iter().collect();
    let seeds: Vec<Seed> = there.par_iter().filter_map(|b| {
        let n = number(*b, site.seed);
        let p: V3 = std::array::from_fn(|k| (b[k] as f32 + 0.12 + 0.76 * chance(n, k as u32)) * wide);
        let f = g.near(p, 0.8 * wide)?;
        let off = len(sub(f.at, p));
        let rand: [f32; 4] = std::array::from_fn(|k| chance(n, 10 + k as u32));
        // A plate or none: half of one is a stain.
        let much = ease((on(&f) + 0.5 * (rand[1] - 0.5) - level) / 0.34);
        let much = if much < 0.24 { 0. } else { much };
        Some(Seed { at: f.at, up: f.up, off: 5. * off * off + 0.42 * wide * wide * rand[2] * rand[2], much, hang: stiff(g.held(&f)), rand })
    }).collect();
    let live = seeds.iter().filter(|s| s.much > 0.).count();
    if live == 0 { return Err("crust() found no skin there to grow out of: a place that is there, or a larger `much` or `reach`".into()) }
    let of_all = |f: &dyn Fn(&Seed) -> bool| beside(seeds.iter().enumerate().filter(|s| f(s.1)).map(|(i, s)| (i as u32, s.at)), wide * 1.5);
    let (boxes, living) = (of_all(&|_| true), of_all(&|s| s.much > 0.));
    let bed = Bed { seeds, boxes, wide, thick, seed: site.seed, kind, fine: site.fine };
    // ---- the skin as fine there as its plates are seen, and out by what they are thick
    let far = |p: V3| living.get(&boxed(p, wide * 1.5)).into_iter().flatten().map(|i| len(sub(p, bed.seeds[*i as usize].at))).fold(f32::MAX, f32::min);
    let area: f32 = faces.par_iter().map(|t| {
        let [a, b, c] = t.map(|v| g.mesh.positions[v as usize]);
        if far(mul(add(add(a, b), c), 1. / 3.)) < 0.8 * wide { len(cross(sub(b, a), sub(c, a))) / 2. } else { 0. }
    }).collect::<Vec<f32>>().iter().sum();
    let (usual, most) = if site.fine { (0.026, FINE) } else { (0.15, LIGHT) };
    let cell = (wide * usual).max((3.4 * area / most[0].min(most[1] / places as f32)).sqrt());
    site.s.finer(&|p| { let far = far(p); if far == f32::MAX { far } else { cell + 0.45 * (far - 0.95 * wide).max(0.) } });
    let skin: Vec<bool> = { let mut s = vec![false; site.s.p.len()]; site.s.t.iter().filter(|t| t.part == 0).for_each(|t| t.v.iter().for_each(|v| s[*v as usize] = true)); s };
    let says: Vec<Says> = site.s.p.par_iter().enumerate().map(|(v, p)| if skin[v] && p.up != [0.; 3] { bed.at(p.at, p.up) } else { Says::default() }).collect();
    for (v, (p, s)) in site.s.p.iter_mut().zip(&says).enumerate() {
        if s.out <= 0. && s.mark <= 0. { continue }
        p.at = add(p.at, mul(p.up, s.out));
        if s.mark > p.crust[0] { p.crust = [s.mark, bed.seeds[s.of].rand[2]] }
        if s.stiff > 0. { p.hang = mixed(&p.hang, &bed.seeds[s.of].hang, s.stiff) }
        site.s.touched[v] = true;
    }
    // ---- spikes, up and out from the middle of thick plates
    let part = site.part;
    let (seed, frame) = (site.seed, site.frame);
    let mut any = false;
    for (i, a) in bed.seeds.iter().enumerate() {
        if a.rand[3] >= c.spikes as f32 || a.off > 0.5 * wide * wide { continue }
        let long = c.long as f32 * (0.22 + 0.78 * a.rand[0] * a.rand[0]) * ease((a.much - 0.35) / 0.5);
        if long < 0.12 * c.long as f32 { continue }
        let h = Horn { kind: "spur".into(), long: long as f64, thick: (0.36 * long + 0.34 * wide) as f64, bend: 18. + 22. * a.rand[2] as f64, turn: 0., lean: 24., to: None, many: 1, uneven: 0.35, mat: c.mat.clone() };
        site.frame = Frame::new(add(a.at, mul(a.up, bed.at(a.at, a.up).out * 0.8)), unit(a.up), 0.);
        site.seed = seed.wrapping_add(1 + i as u32 * 131);
        super::horn::grow(site, &h, a.up[0] < 0.)?;
        any = true;
    }
    (site.seed, site.frame, site.part) = (seed, frame, part);
    Ok(if any { vec![c.mat.clone()] } else { Vec::new() })
}

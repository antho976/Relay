//! What lies on a figure rather than in its skin: blood, wet, sweat, mud, grime, dust, and the
//! colours of the dead (`f.stain(...)`). Drops, streaks and runs are laid over the outermost of
//! what is there, skin or cloth, each run walked down over it, and painted as coats over every
//! material they reach, in the order the recipe says them.

use super::ground::{Foot, Ground};
use super::marks::{chance, ease, flat, on, smooth, Dot, Here, Is, Line, Marks, Spot, Stroke};
use super::places::{word, Where};
use super::{HideRecipe, Work};
use crate::recipe::Span;
use crate::rig::human::build::HumanRecipe;
use crate::rig::{Figure, Hang};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::{Layer, Paint, Texture};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::sync::Arc;

/// `f.stain(kind, at, ...)`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct StainRecipe {
    pub kind: String,
    pub at: Vec<String>,
    pub much: f64,
    pub reach: Option<f64>,
    /// The way it flew or was wiped, degrees from up, clockwise as one looks at it; none: down for a smear, outward for drops.
    pub turn: Option<f64>,
    /// 0 fresh to 1 dried.
    pub dry: f64,
    /// Of the liquid, linear.
    pub color: Option<[f64; 3]>,
    /// Of the drops, 1 is usual.
    pub size: f64,
    pub both: bool,
    pub seed: u32,
    /// The materials it lies on, when not all.
    pub on: Vec<String>,
    #[serde(skip)]
    pub span: Span,
}

pub const KINDS: [&str; 11] = ["blood", "spatter", "runs", "smear", "soaked", "wet", "sweat", "mud", "grime", "dust", "dead"];

/// Where each kind lies when no place is said.
pub fn usual_place(kind: &str) -> &'static str {
    match kind { "mud" => "feet", "blood" | "spatter" | "runs" | "smear" | "soaked" => "", _ => "all" }
}

/// Eyes keep clear of it.
fn takes(name: &str) -> bool {
    !matches!(name, "Eye" | "Eyeball" | "Lash" | "Lashes")
}

/// How a kind is made of drops, runs and streaks: how many a square metre, and how much of the place is covered whole.
struct Make {
    drops: f32,
    /// Radii in millimetres, few of the largest, and how tall for that.
    wide: [f32; 2],
    tall: f32,
    /// Large ones with an uneven edge, a square metre.
    blots: f32,
    runs: f32,
    streaks: f32,
    /// How much longer than wide, along the way it flew.
    long: f32,
    /// In patches, 0 even to 1.
    patchy: f32,
}

fn make(kind: &str) -> Make {
    let none = Make { drops: 0., wide: [0.2, 2.], tall: 0.14, blots: 0., runs: 0., streaks: 0., long: 0.6, patchy: 0.6 };
    match kind {
        "blood" => Make { drops: 15_000., wide: [0.2, 4.2], blots: 150., runs: 110., long: 1.0, patchy: 1.0, ..none },
        "spatter" => Make { drops: 24_000., wide: [0.16, 3.6], blots: 16., runs: 10., long: 2.6, patchy: 1.0, ..none },
        "runs" => Make { drops: 500., wide: [0.3, 2.0], blots: 25., runs: 260., ..none },
        "smear" => Make { drops: 900., wide: [0.2, 1.6], streaks: 5200., long: 1.6, ..none },
        "soaked" => Make { drops: 2500., wide: [0.25, 3.0], runs: 45., patchy: 0.8, ..none },
        "wet" => Make { drops: 26_000., wide: [0.35, 2.3], tall: 0.42, runs: 55., long: 0.25, patchy: 0.5, ..none },
        "sweat" => Make { drops: 60_000., wide: [0.18, 1.0], tall: 0.5, runs: 14., long: 0.15, patchy: 0.6, ..none },
        "mud" => Make { drops: 3500., wide: [0.6, 7.0], tall: 0.3, blots: 30., long: 0.8, ..none },
        _ => none,
    }
}

/// Clumps some centimetres wide, 0 to 1, for what does not fall evenly.
fn clump(p: V3, size: f32, seed: u32) -> f32 {
    let at = |p: V3, seed: u32| {
        let c = p.map(f32::floor);
        let t: V3 = std::array::from_fn(|k| ease(p[k] - c[k]));
        let mut sum = 0.;
        for i in 0..8u32 {
            let b: [u32; 3] = std::array::from_fn(|k| (i >> k) & 1);
            let h = (0..3).fold(seed, |h, k| h.rotate_left(9) ^ ((c[k] as i32 + b[k] as i32) as u32).wrapping_mul([73_856_093, 19_349_663, 83_492_791][k]));
            sum += chance(h, 3) * (0..3).map(|k| if b[k] == 1 { t[k] } else { 1. - t[k] }).product::<f32>();
        }
        sum
    };
    0.65 * at(p.map(|x| x / size), seed) + 0.35 * at(p.map(|x| x / size * 2.3), seed ^ 0x77)
}

/// Up over the skin, turned: the frame a `turn` is said in.
fn way(up: V3, turn: f32) -> V3 {
    let y = if up[2].abs() > 0.96 { [0., -up[2].signum(), 0.] } else { [0., 0., 1.] };
    let y = flat(y, up);
    let x = cross(y, up);
    let (s, c) = turn.to_radians().sin_cos();
    add(mul(y, c), mul(x, s))
}

/// Everything one call lays on a figure.
fn laid(w: &mut Work, h: &StainRecipe, at: &Where, seed: u32) {
    let (g, k) = (w.g, make(&h.kind));
    let (s, much, size) = (g.s, h.much as f32, h.size as f32);
    let mm = 1e-3 * s * size;
    let per = 1. / (s * s * size * size);
    let clear = matches!(h.kind.as_str(), "wet" | "sweat");
    let (middle, reach, rim) = match at { Where::Round { at, r, rim, .. } => (Some(*at), *r, *rim), _ => (None, 0., 0.) };
    let here = |i: u32, salt: u32| -> Option<(Foot, f32)> {
        let own = |j: u32| chance(seed ^ salt, i * 8 + j);
        let f = match at {
            Where::Word(_) => g.any(seed ^ salt, i),
            Where::Round { at, up, r, .. } => {
                // Thick in the middle and thrown past the edge a little.
                let (t, off) = (own(0) * std::f32::consts::TAU, rim + own(1).powf(0.75) * r * 1.15);
                let a = way(*up, 0.);
                g.near(on(on(*at, a, off * t.cos()), cross(*up, a), off * t.sin()), (r + rim) * 0.8)?
            }
        };
        let on = match at { Where::Word(_) => at.on(g, &f, &g.hang(&f)), Where::Round { r, up, .. } => if dot(f.up, *up) < -0.35 { 0. } else { (1.15 - (len(sub(f.at, middle?)) - rim).max(0.) / r).clamp(0., 1.).powf(0.7) } };
        let c = clump(f.at, 0.045 * s, seed ^ 0xb1);
        let on = on * (1. - k.patchy + k.patchy * ease((c - 0.42) / 0.22) * 1.6);
        (own(2) < on).then_some((f, on))
    };
    let area = match at { Where::Word(_) => g.area(), Where::Round { r, .. } => std::f32::consts::PI * r * (r + 2. * rim) * 1.3 };
    let many = |n: f32| (n * per * much * 2. * area).clamp(0., 250_000.).round() as u32;
    // Which way a drop at a place flew: as said, or out from the middle.
    let flew = |f: &Foot, own: f32| match (h.turn, middle) {
        (Some(t), _) => way(f.up, t as f32 + 24. * (own - 0.5)),
        (None, Some(m)) if len(sub(f.at, m)) > 1e-4 => flat(sub(f.at, m), f.up),
        _ => way(f.up, 360. * own),
    };
    let drops: Vec<Dot> = (0..many(k.drops)).into_par_iter().filter_map(|i| {
        let (f, _) = here(i, 0x11)?;
        let own = |j: u32| chance(seed ^ 0x3c, i * 8 + j);
        // Mist, many small, a few large.
        let r = mm * k.wide[0] * (k.wide[1] / k.wide[0]).powf(own(0).powf(2.6));
        let far = middle.map_or(0.5, |m| ((len(sub(f.at, m)) - rim) / reach).clamp(0., 1.2));
        let long = 1. + k.long * own(1) * own(1) * (0.4 + far);
        Some(Dot { spot: Spot::Drop, at: f.at, up: f.up, way: flew(&f, own(2)), long, r: r / long.sqrt(), tall: (r * k.tall).min(0.55e-3 * s.max(1.)) * if clear { 1. } else { 0.5 + 0.5 * own(3) }, seed: seed ^ i.wrapping_mul(2_654_435_761) })
    }).collect();
    // A blot is some drops run into one another.
    let blots: Vec<Dot> = (0..many(k.blots)).into_par_iter().flat_map_iter(|i| {
        let own = |j: u32| chance(seed ^ 0x91, i * 80 + j);
        let r = mm * (3. + 15. * own(0).powi(2));
        here(i, 0x22).into_iter().flat_map(move |(f, _)| (0..16u32).filter_map(move |j| {
            let own = |k: u32| chance(seed ^ 0x91 ^ (j * 7919), i * 80 + 8 + k);
            // Close round its middle, and thrown off it.
            let to = on(f.at, way(f.up, 360. * own(0)), if j == 0 { 0. } else { r * (0.45 + 1.7 * own(1).powi(2)) });
            let f = g.near(to, r)?;
            Some(Dot { spot: Spot::Drop, at: f.at, up: f.up, way: way(f.up, 360. * own(2)), long: 1. + 0.5 * own(3), r: r * if j == 0 { 0.8 } else { 0.08 + 0.5 * own(4) * own(4) }, tall: 0.3e-3 * s, seed: seed ^ (i * 16 + j).wrapping_mul(2_654_435_761) })
        }))
    }).collect();
    // Down over the skin from where enough of it lies.
    let runs: Vec<(Stroke, Option<Dot>)> = (0..many(k.runs)).into_par_iter().filter_map(|i| {
        let (f, _) = here(i, 0x33)?;
        let own = |j: u32| chance(seed ^ 0x57, i * 64 + j);
        let wide = mm * (0.7 + 2.0 * own(0) * own(0)) * if clear { 1.2 } else if h.kind == "runs" { 1.9 } else { 1.3 };
        let long = (0.02 + 0.16 * own(1) * own(1)) * s * (0.5 + much) * if h.kind == "runs" { 1.7 } else { 1. };
        run(g, &f, wide, long, seed ^ i.wrapping_mul(40_503), if clear { 0.35 } else { 0.16 })
    }).collect();
    let streaks: Vec<Stroke> = (0..many(k.streaks) / 40).into_par_iter().flat_map_iter(|i| {
        // One wipe is a hand's width of thin streaks side by side.
        let own = |j: u32| chance(seed ^ 0xa3, i * 16 + j);
        let turn = h.turn.unwrap_or(180.) as f32 + 34. * (own(0) - 0.5);
        let long = (0.05 + 0.13 * own(1)) * s * size;
        let broad = (0.016 + 0.05 * own(2)) * s * size;
        here(i, 0x44).into_iter().flat_map(move |(f, _)| {
            let side = cross(f.up, way(f.up, turn));
            (0..40u32).filter_map(move |j| {
                let own = |k: u32| chance(seed ^ 0xa3 ^ (i * 977), j * 8 + k);
                let across = own(0) * 2. - 1.;
                let mut at = g.near(on(f.at, side, across * broad / 2.), broad)?;
                let l = long * (0.35 + 0.65 * own(1)) * (1. - 0.45 * across * across);
                let step = (l / 16.).max(1e-4);
                let mut p = vec![at.at];
                for q in 0..16 {
                    let d = way(at.up, turn + 10. * (chance(seed ^ i, q / 4 + 90) - 0.5) + 30. * (q as f32 / 16. - 0.5) * (chance(seed ^ i, 77) - 0.5));
                    let Some(n) = g.step(&at, d, step) else { break };
                    at = n;
                    p.push(at.at);
                }
                if p.len() < 5 { return None }
                let m = p.len() as f32 - 1.;
                let wide = mm * (0.35 + 1.3 * own(2) * own(2));
                // Thick where it was put on, thin where it ran out.
                let k = |i: usize| 1. - i as f32 / m;
                Some(Stroke { line: Line::Streak, wide: (0..p.len()).map(|i| wide * (0.55 + 0.45 * k(i))).collect(), deep: (0..p.len()).map(|i| 0.12 + 0.88 * k(i).powf(0.8)).collect(), at: p, seed: seed ^ (i * 40 + j) })
            })
        })
    }).collect();
    w.dots.extend(drops);
    w.dots.extend(blots);
    for (s, d) in runs { w.strokes.push(s); w.dots.extend(d) }
    w.strokes.extend(streaks);
}

/// One run: down as the skin lies, wandering, to where it dries or would fall off, with a bead at its end.
fn run(g: &Ground, from: &Foot, wide: f32, long: f32, seed: u32, tall: f32) -> Option<(Stroke, Option<Dot>)> {
    let step = (0.004 * g.s).min(long / 5.);
    let (mut at, mut side) = (*from, 0f32);
    let mut p = vec![at.at];
    let mut d = [0., 0., -1.];
    for k in 0..(long / step) as u32 {
        side = side * 0.75 + (chance(seed, k) - 0.5) * 0.55;
        let down = sub([0., 0., -1.], mul(at.up, -at.up[2]));
        // On a flat top it stands; it clings on under an edge, until that is a ceiling.
        if len(down) < 0.12 || at.up[2] < -0.94 { break }
        d = unit(add(mul(d, 0.35), add(unit(down), mul(cross(at.up, unit(down)), side))));
        // Over the lip of a fold it goes on below it.
        let Some(n) = g.step(&at, d, step).or_else(|| g.near(add(on(at.at, d, step), [0., 0., -step]), 1.6 * step).filter(|n| n.at[2] < at.at[2] - 0.3 * step && dot(n.up, at.up) > -0.5)) else { break };
        at = n;
        p.push(at.at);
    }
    if p.len() < 5 { return None }
    let p = smooth(&p, 2);
    let m = p.len() as f32 - 1.;
    let own = |i: usize| 0.8 + 0.4 * chance(seed ^ 0x19, i as u32 / 5);
    let t = |i: usize| i as f32 / m;
    let w: Vec<f32> = (0..p.len()).map(|i| wide * own(i) * (1.15 - 0.45 * t(i))).collect();
    let deep = (0..p.len()).map(|i| w[i] * tall * (0.55 + 0.45 * t(i))).collect();
    let end = Dot { spot: Spot::Drop, at: at.at, up: at.up, way: flat(d, at.up), long: 1.5, r: wide * 1.05, tall: wide * (tall * 2.2), seed };
    Some((Stroke { line: Line::Run, at: p, wide: w, deep, seed }, Some(end)))
}

/// The marks of one call, on the mesh the pictures are made from. `is` says which faces take it.
pub fn made(f: &Figure, mesh: &Mesh, hangs: &[Hang], human: Option<&HumanRecipe>, h: &StainRecipe, key: [u8; 32], is: impl Fn(usize) -> bool) -> Result<Marks, (Span, String)> {
    let face = match human { Some(h) => crate::rig::human::face(h).ok(), None => super::guessed(f) };
    let g = Ground::new(f, mesh, hangs, face, is);
    if g.is_empty() { return Ok(Marks::new(key, &[], Vec::new())) }
    let mut w = Work { g: &g, bones: super::said(f), strokes: Vec::new(), dots: Vec::new(), pores: Vec::new() };
    let asked = HideRecipe { at: h.at.clone(), reach: h.reach, ..HideRecipe::one("stain", "all", h.much, h.both, h.seed, h.span.clone()) };
    let found: Vec<Where> = w.find(&asked).map_err(|e| (h.span.clone(), e.replace("skin()", "stain()")))?.into_iter().map(|f| f.of).collect();
    for (i, at) in found.iter().enumerate() { laid(&mut w, h, at, h.seed.wrapping_mul(7919).wrapping_add(i as u32 * 101)) }
    let dead = h.kind == "dead";
    let skin = mesh.positions.par_iter().map(|p| {
        let Some(f) = g.near(*p, 1e-4) else { return Here::default() };
        let hang = g.hang(&f);
        let on = found.iter().map(|w| w.on(&g, &f, &hang)).fold(0f32, f32::max);
        // Where the blood has gone from, or sunk to: eyes, lips, ears, the ends of the limbs.
        let ends = if dead { ["eyes", "lips", "ears", "toes", "knuckles"].iter().map(|n| word(&g, n, &f, &hang)).fold(0., f32::max) } else { 0. };
        Here { is: [on, ends * on, 0., 0., 0., 0., 0., 0.], ..Here::default() }
    }).collect();
    let Work { strokes, dots, .. } = w;
    let mut m = Marks::new(key, &strokes, dots);
    m.skin = skin;
    Ok(m)
}

/// The coats a call lays over a material, its marks in them.
fn coats(h: &StainRecipe, m: &Arc<Marks>) -> Vec<Layer> {
    let say = |is: Is| Field::Hide { of: Some(m.clone()), is };
    let n = |kind: Kind, size: f64, s: u32| Field::Noise(Pattern { seed: h.seed.wrapping_mul(131).wrapping_add(s), ..Pattern::new(kind, size) });
    let num = Field::Num;
    let (much, dry) = (h.much, h.dry);
    let at = || say(Is::Pore);
    let up = |z: f64| Field::Facing([0., 0., z]);
    let tint = |c: [f64; 3], mask: Field| Layer { color: Some(Paint::One(c)), multiply: true, mask: Some(mask), ..Default::default() };
    // Broken up by noise, so that no edge is the edge of the place.
    let patch = |share: f64, a: f64, b: f64, s: u32| (at() * (0.55 + share) + (n(Kind::Fbm, a, s) - num(0.5)) * 1.1 + (n(Kind::Fbm, b, s + 1) - num(0.5)) * 0.35).step(0.47, 0.56) * at().step(0.0, 0.08);
    match h.kind.as_str() {
        "blood" | "spatter" | "runs" | "smear" | "soaked" => {
            let c = h.color.unwrap_or([0.30, 0.010, 0.008]);
            let by = |k: f64| c.map(|x| x * k);
            // Dried blood goes brown, any other liquid only darker.
            let old = if h.color.is_some() { by(0.5) } else { [0.095, 0.024, 0.014] };
            let pool = || if h.kind == "soaked" { patch(much, 0.06, 0.014, 41) } else { num(0.) };
            let cover = || (say(Is::Ink) + pool()).step(0.0, 1.0);
            let thick = || (say(Is::Red) + pool() * (n(Kind::Fbm, 0.02, 44) * 0.7 + num(0.35)) + (n(Kind::Fbm, 0.006, 45) - num(0.5)) * 0.35).step(0., 1.);
            let aged = || match dry { d if d <= 0.02 => num(0.), d if d >= 0.98 => num(1.), d => n(Kind::Fbm, 0.05, 46).step(0.62 - 0.5 * d + 0.06, 0.62 - 0.5 * d + 0.16) };
            let mut v = vec![
                // What soaks in round it.
                tint([0.80, 0.42, 0.36], cover() * 0.6),
                Layer { color: Some(Paint::Ramp(thick(), vec![by(1.25), by(0.75), by(0.26), by(0.12)])), rough: Some(num(0.07) + n(Kind::Fbm, 0.008, 47) * 0.10), metal: Some(num(0.)), height: Some(say(Is::Tall) + pool() * 1.5e-4), mask: Some(cover() * (num(0.80) + thick() * 0.2)), ..Default::default() },
            ];
            if dry > 0.02 {
                // Flaked where it is thick, darker at its rim, and dull.
                let flakes = || n(Kind::Cracks, 0.0032, 48).step(0.10, 0.02) * thick().step(0.35, 0.75);
                v.push(Layer { color: Some(Paint::Ramp(thick(), vec![old.map(|x| x * 1.5), old, old.map(|x| x * 0.42)])), rough: Some(num(0.52) + n(Kind::Fbm, 0.003, 49) * 0.3), height: Some(flakes() * -9e-5 + n(Kind::Fbm, 0.0012, 50) * 5e-5), mask: Some(cover() * aged() * 0.94), ..Default::default() });
                v.push(tint([0.45, 0.36, 0.34], (say(Is::Dark) * 0.75 + flakes() * cover() * 0.8) * aged()));
            }
            v
        }
        "wet" | "sweat" => {
            let sweat = h.kind == "sweat";
            let film = || at() * (n(Kind::Fbm, 0.03, 61).step(0.72 - 0.6 * much, 0.86 - 0.55 * much)) * if sweat { 0.75 } else { 1. };
            vec![
                tint(if sweat { [0.95, 0.93, 0.92] } else { [0.80, 0.77, 0.76] }, film() * 0.8),
                Layer { rough: Some(num(if sweat { 0.24 } else { 0.11 }) + n(Kind::Fbm, 0.004, 62) * 0.08), mask: Some(film() * 0.92), ..Default::default() },
                Layer { height: Some(say(Is::Tall)), rough: Some(num(0.03)), mask: Some(say(Is::Ink)), ..Default::default() },
                tint([0.86, 0.85, 0.85], say(Is::Dark) * 0.5),
            ]
        }
        "mud" => {
            let c = h.color.unwrap_or([0.090, 0.058, 0.036]);
            let by = |k: f64| c.map(|x| x * k);
            // Caked on in places, a thin smear of it between and at its edge.
            let cover = || (patch(much * 0.55, 0.055, 0.010, 71) + say(Is::Ink)).step(0., 1.);
            let wet = 1. - dry;
            let lumps = || n(Kind::Fbm, 0.022, 73) * 0.7 + n(Kind::Fbm, 0.005, 74) * 0.3;
            let split = || n(Kind::Cracks, 0.014, 75).step(0.07, 0.01) * lumps().step(0.38, 0.6) * dry;
            vec![
                Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.008, 78), vec![by(0.7), by(1.5)])), rough: Some(num(0.9 - 0.4 * wet)), mask: Some((at() * (0.6 + 0.9 * much) + (n(Kind::Fbm, 0.035, 76) - num(0.5)) * 1.3 + (n(Kind::Fbm, 0.005, 79) - num(0.5)) * 0.5).step(0.25, 1.05) * 0.8), ..Default::default() },
                Layer { color: Some(Paint::Ramp(lumps(), vec![by(0.55), by(1.), by(1.0 + 0.9 * dry)])), rough: Some(num(0.92 - 0.66 * wet) + n(Kind::Fbm, 0.004, 77) * 0.08), metal: Some(num(0.)), height: Some((lumps() * 1.7e-3 + num(3e-4)) * cover() + split() * -7e-4 + say(Is::Tall) * 0.6), mask: Some(cover() * 0.97), fill: 0.6, ..Default::default() },
                tint([0.35, 0.33, 0.32], split() * cover()),
            ]
        }
        "grime" => {
            let c = h.color.unwrap_or([0.055, 0.040, 0.028]);
            // In a hollow of the shape it lies in patches, or the hollow would be a band painted on; in a fold it goes along the line.
            let folds = || (Field::Cavity(0.014).step(0.14, 0.80) * (n(Kind::Fbm, 0.011, 84).step(0.34, 0.66) * 0.85 + num(0.15)) + Field::Sunk { wide: 0.0035, by: 0.00025 } * 0.9).step(0., 1.);
            let film = || n(Kind::Fbm, 0.045, 81).step(0.66 - 0.35 * much, 0.92 - 0.3 * much) * (n(Kind::Fbm, 0.006, 82) * 0.8 + num(0.2));
            let mask = |k: f64| (folds() * (0.35 + 0.6 * much) + film() * (0.25 + 0.65 * much)).step(0., 1.) * at() * k;
            vec![
                tint([0.52, 0.42, 0.34], mask(0.85)),
                Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.01, 83), vec![c.map(|x| x * 0.6), c.map(|x| x * 1.3)])), rough: Some(num(0.86)), mask: Some(mask(0.62)), ..Default::default() },
            ]
        }
        "dust" => {
            let c = h.color.unwrap_or([0.40, 0.345, 0.28]);
            let lies = up(1.).step(-0.35, 0.95) * 0.75 + Field::Cavity(0.02).step(0.1, 0.7) * 0.5;
            let mask = (lies * (n(Kind::Fbm, 0.03, 91).step(0.15, 0.75) * 0.75 + num(0.25))).step(0., 1.) * at() * (1.15 * much).min(1.);
            vec![Layer { color: Some(Paint::One(c)), rough: Some(num(0.95)), mask: Some(mask * 0.85), ..Default::default() }]
        }
        // The dead: grey under a wax, marbled where the blood stopped, livid where it sank to.
        _ => {
            let of = |k: f64| at() * (k * much).min(1.);
            let patches = |size: f64, s: u32, a: f64, b: f64| n(Kind::Fbm, size, s).step(a, b);
            let web = |size: f64, w: f64, s: u32| Field::Noise(Pattern { seed: h.seed.wrapping_mul(131).wrapping_add(s), warp: 0.9, ..Pattern::new(Kind::Cracks, size) }).step(w, 0.);
            vec![
                Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.09, 101), vec![[0.205, 0.215, 0.190], [0.330, 0.315, 0.265], [0.270, 0.240, 0.235]])), mask: Some(of(0.80)), ..Default::default() },
                tint([0.70, 0.50, 0.60], patches(0.10, 102, 0.50, 0.72) * (up(-1.).step(-0.6, 0.7) * 0.6 + num(0.4)) * of(0.95)),
                tint([0.62, 0.66, 0.48], patches(0.13, 103, 0.56, 0.76) * of(0.75)),
                tint([0.50, 0.46, 0.60], (web(0.055, 0.085, 104) + web(0.022, 0.09, 105) * 0.55) * patches(0.08, 106, 0.44, 0.62) * of(0.75)),
                tint([1.30, 1.24, 1.02], patches(0.035, 107, 0.55, 0.80) * of(0.45)),
                tint([0.52, 0.42, 0.50], say(Is::Grain) * (0.85 * much).min(0.85)),
                tint([0.60, 0.34, 0.36], n(Kind::Fbm, 0.004, 108).step(0.62, 0.78) * patches(0.05, 109, 0.5, 0.7) * of(0.6)),
                Layer { rough: Some(num(0.36) + n(Kind::Fbm, 0.02, 110) * 0.14), mask: Some(of(0.8)), ..Default::default() },
            ]
        }
    }
}

/// A texture with one call's coats over all it reaches, or over `skins` alone for the dead.
pub fn filled(t: &Texture, h: &StainRecipe, m: Arc<Marks>, skins: &[String]) -> Texture {
    let mut t = t.clone();
    let coats = coats(h, &m);
    for (name, mat) in &mut t.mats {
        if !on_it(h, name, skins) { continue }
        if h.kind == "dead" {
            // Of the skin, under the underwear painted on it.
            let i = mat.layers.iter().position(|l| { let mut any = false; l.fields().for_each(|f| f.each(&mut |x| any |= matches!(x, Field::Under { .. }))); any }).unwrap_or(mat.layers.len());
            mat.layers.splice(i..i, coats.iter().cloned());
        } else {
            mat.layers.extend(coats.iter().cloned());
        }
    }
    t
}

/// Whether a call lies on a material.
pub fn on_it(h: &StainRecipe, name: &str, skins: &[String]) -> bool {
    if !h.on.is_empty() { return h.on.iter().any(|o| o == name) }
    if h.kind == "dead" { return skins.iter().any(|s| s == name) }
    // A maw's own flesh is wet and red as it is; what lies round a maw is on the skin round it.
    takes(name) && name != "Flesh" && !(matches!(h.kind.as_str(), "wet" | "sweat" | "grime" | "dust") && matches!(name, "Mouth" | "Teeth"))
}

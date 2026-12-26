//! Trees and bushes. A broad one grows as a real one fills its room: places in its crown still without
//! light pull the nearest twig toward them until none is left (space colonisation); what a limb carries
//! says how thick it is. Firs grow in whorls and palms from one head. Leaves are leaves, bent and
//! folded, not pictures on cards: Nanite, Lumen and a path tracer all see their true edge.

use crate::model::curve::{between, inner, long, minus, outer, plus, small, times, turned, upright, way};
use crate::model::{Dice, Skin};
use crate::tex::leafage::{self, Tile, BOUGH, BOUGHS, SHOOT, SHOOTS, SPRIGS, TUFTS};
use crate::tex::noise;
use relay_mesh::math::{D3, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::f64::consts::{PI, TAU};
use std::sync::Arc;

pub const KINDS: [&str; 13] = ["oak", "birch", "maple", "poplar", "willow", "pine", "spruce", "palm", "dead", "bush", "umbrella", "cloud", "giant"];
/// The shapes a crown is told to have, and what its leaves are.
pub const CROWNS: [&str; 7] = ["round", "umbrella", "cone", "layers", "column", "weeping", "spread"];
pub const LEAVES: [&str; 5] = ["oval", "maple", "narrow", "needles", "none"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Tree {
    pub kind: String,
    pub high: f64,
    /// Its crown's width.
    pub wide: f64,
    pub seed: u64,
    /// How many leaves, times its own.
    pub leaves: f64,
    /// Which way it leans, as metres at its top.
    pub lean: [f64; 2],
    /// What was said of it besides; nothing: as its kind is.
    #[serde(skip_serializing_if = "Own::none")]
    pub own: Own,
    /// How many triangles it has at most, its wood and its leaves together.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub tris: Option<u32>,
}

/// What a tree has at most when no word is said of it and it is not one of the outdoors: what the checks let pass by themselves.
pub const MODEST: u32 = 110_000;

impl Tree {
    pub fn needles(&self) -> bool { self.kind == "spruce" || habit(self).leaf == Leaf::Tuft }

    /// The picture its leaves have on them, where the leaf of a palm has none.
    pub fn leafage(&self) -> Option<leafage::Leafage> {
        use leafage::Leafage::*;
        Some(match self.kind.as_str() { "spruce" => Spruce, "palm" => return None, _ => match habit(self).leaf { Leaf::Tuft => Pine, Leaf::None => return None, _ => Broad } })
    }
}

/// What a tree has that is not as its kind has it.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Own {
    pub crown: Option<String>,
    pub leaf: Option<String>,
    /// The share of its height that is bare trunk.
    pub clear: Option<f64>,
    /// How often its trunk winds round itself, how far its roots run over the ground, how crooked it is, how thick:
    /// the last two times its own.
    pub twist: Option<f64>,
    pub roots: Option<f64>,
    pub gnarl: Option<f64>,
    pub thick: Option<f64>,
    /// How wide its trunk is split, with something in the split.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub heart: Option<f64>,
}

impl Own {
    fn none(&self) -> bool { *self == Own::default() }
}

#[derive(Clone, Copy, PartialEq)]
enum Leaf { Oval, Lobed, Narrow, Tuft, None }

#[derive(Clone, Copy, PartialEq)]
enum Crown { Round, Umbrella, Cone, Layers, Spread }

/// How a broad tree of a kind grows; lengths as shares of its height.
struct Habit {
    /// Bare up to here, and its trunk runs on whole up to there.
    clear: f64,
    leader: f64,
    /// Where its crown is widest, and how square its shoulders are.
    belly: f64,
    full: f64,
    /// How thick its foot is, and how much of that is kept up through each fork.
    thick: f64,
    pipe: f64,
    rises: f64,
    /// Grown squat and drawn up by so much, so its limbs climb.
    tall: f64,
    gnarl: f64,
    points: usize,
    stems: usize,
    leaf: Leaf,
    /// A leaf's length in metres, how many of them, how many a shoot, and how long a shoot is.
    size: f64,
    count: f64,
    each: usize,
    shoot: f64,
    hangs: f64,
    crown: Crown,
    /// Turns its trunk winds through, and how far its roots run, as a share of its height.
    twist: f64,
    roots: f64,
    /// How many clumps its leaves stand in, with light between them; 0: spread through its crown.
    clumps: usize,
}

fn kind_of(kind: &str) -> Habit {
    let oak = Habit { clear: 0.20, leader: 0.36, belly: 0.40, full: 0.5, thick: 0.040, pipe: 2.15, rises: 0.10, tall: 1., gnarl: 0.34, points: 2300, stems: 1, leaf: Leaf::Oval, size: 0.23, count: 66000., each: 12, shoot: 0.05, hangs: 0.15, crown: Crown::Round, twist: 0., roots: 0., clumps: 46 };
    match kind {
        "birch" => Habit { clear: 0.20, leader: 0.93, belly: 0.30, full: 0.62, thick: 0.015, pipe: 2.1, rises: 0.25, tall: 1.5, gnarl: 0.16, points: 1500, size: 0.125, count: 52000., each: 14, shoot: 0.062, hangs: 0.9, clumps: 38, ..oak },
        "maple" => Habit { clear: 0.17, leader: 0.5, belly: 0.38, full: 0.45, thick: 0.030, rises: 0.22, tall: 1.25, gnarl: 0.18, points: 2300, size: 0.24, count: 60000., clumps: 54, ..oak },
        "poplar" => Habit { clear: 0.07, leader: 0.95, belly: 0.35, full: 0.5, thick: 0.016, rises: 0.3, tall: 2.9, gnarl: 0.10, points: 1900, size: 0.155, count: 46000., each: 11, shoot: 0.032, hangs: -0.25, clumps: 64, ..oak },
        "willow" => Habit { clear: 0.18, leader: 0.4, belly: 0.55, full: 0.45, thick: 0.045, rises: 0.25, gnarl: 0.24, points: 900, leaf: Leaf::Narrow, size: 0.19, count: 30000., each: 30, shoot: 0.42, hangs: 7., clumps: 0, ..oak },
        "pine" => Habit { clear: 0.46, leader: 0.88, belly: 0.55, full: 0.42, thick: 0.020, rises: 0.12, tall: 0.8, gnarl: 0.36, points: 900, leaf: Leaf::Tuft, size: 0.27, count: 6200., each: 3, shoot: 0.024, hangs: -0.3, clumps: 22, ..oak },
        "dead" => Habit { clear: 0.22, leader: 0.6, thick: 0.034, rises: 0.16, tall: 1.2, gnarl: 0.55, points: 900, leaf: Leaf::None, count: 0., clumps: 0, ..oak },
        "bush" => Habit { clear: 0.02, leader: 0.12, belly: 0.40, full: 0.45, thick: 0.014, pipe: 2.3, rises: 0.3, tall: 1.3, gnarl: 0.3, points: 600, stems: 6, size: 0.054, count: 12000., each: 11, shoot: 0.19, hangs: 0.5, clumps: 11, ..oak },
        // A twisted trunk that forks low, and one flat dome of needles on top of all its limbs.
        "umbrella" => Habit { clear: 0.72, leader: 0.30, belly: 0.10, full: 0.5, thick: 0.036, pipe: 2.2, rises: 0.05, gnarl: 0.8, points: 2600, leaf: Leaf::Tuft, size: 0.185, count: 26000., each: 7, shoot: 0.062, hangs: -0.5, crown: Crown::Umbrella, twist: 1.2, roots: 0.22, ..oak },
        "cloud" => Habit { clear: 0.22, leader: 0.80, thick: 0.030, rises: 0.02, gnarl: 0.8, points: 1300, leaf: Leaf::Tuft, size: 0.17, count: 13000., each: 7, shoot: 0.055, hangs: -0.5, crown: Crown::Layers, twist: 0.7, roots: 0.12, ..oak },
        // Bare forks over half the sky.
        "giant" => Habit { clear: 0.52, leader: 0.36, thick: 0.052, pipe: 1.95, rises: 0.03, gnarl: 0.62, points: 2600, leaf: Leaf::None, count: 0., crown: Crown::Spread, twist: 1.1, roots: 0.30, ..oak },
        _ => oak,
    }
}

/// How one tree grows: as its kind, but for what was said of it.
fn habit(s: &Tree) -> Habit {
    let (mut h, o) = (kind_of(&s.kind), &s.own);
    let (green, narrow) = (kind_of("oak"), kind_of("willow"));
    if let Some(c) = &o.crown {
        let like = match c.as_str() { "umbrella" => "umbrella", "layers" => "cloud", "spread" => "giant", "column" => "poplar", "weeping" => "willow", _ => "oak" };
        let k = kind_of(like);
        (h.clear, h.leader, h.belly, h.full, h.rises, h.tall, h.crown) = (k.clear, k.leader, k.belly, k.full, k.rises, k.tall, k.crown);
        if c == "cone" { (h.clear, h.leader, h.belly, h.full, h.rises, h.crown) = (0.12, 0.96, 0.05, 1., 0.05, Crown::Cone) }
        if c == "weeping" { (h.shoot, h.hangs) = (k.shoot, k.hangs) }
    }
    if let Some(l) = &o.leaf {
        let of = |h: Habit, k: &Habit, leaf: Leaf| Habit { leaf, size: k.size, count: k.count, each: k.each, ..h };
        h = match l.as_str() { "needles" => { let k = kind_of(if h.crown == Crown::Umbrella { "umbrella" } else { "cloud" }); Habit { shoot: k.shoot, hangs: k.hangs, ..of(h, &k, Leaf::Tuft) } } "narrow" => of(h, &Habit { count: 17000., each: 12, size: 0.17, ..narrow }, Leaf::Narrow), "maple" => of(h, &Habit { size: 0.19, ..green }, Leaf::Lobed), "none" => Habit { leaf: Leaf::None, ..h }, _ => of(h, &green, Leaf::Oval) };
        if h.leaf != Leaf::Tuft && h.shoot < 0.03 { h.shoot = 0.045 }
    }
    if let Some(c) = o.clear { h.clear = c; if matches!(h.crown, Crown::Umbrella | Crown::Spread) { h.leader = c * 0.45 } }
    (h.twist, h.roots) = (o.twist.unwrap_or(h.twist), o.roots.unwrap_or(h.roots));
    h.gnarl *= o.gnarl.unwrap_or(1.);
    h.thick *= o.thick.unwrap_or(1.);
    h
}

/// Places joined each to the one it grew from, which always comes before it.
struct Wood {
    p: Vec<D3>,
    from: Vec<u32>,
    /// Tips each one carries.
    carries: Vec<f64>,
    /// Where its leaves stand together, how far each reaches and a number of its own.
    clumps: Vec<(D3, f64, f64)>,
}

impl Wood {
    fn put(&mut self, p: D3, from: usize) -> usize { self.p.push(p); self.from.push(from as u32); self.p.len() - 1 }
}

fn crown(h: &Habit, t: f64) -> f64 {
    if !(0. ..=1.).contains(&t) { return 0. }
    if h.crown == Crown::Cone { return (1. - t).powf(0.9) * (t / 0.06).min(1.) }
    let x = if t < h.belly { (h.belly - t) / h.belly } else { (t - h.belly) / (1. - h.belly) };
    (1. - x * x).max(0.).powf(h.full)
}

fn wood(s: &Tree, h: &Habit) -> Wood {
    let mut d = Dice::new(s.seed, 0x7EE);
    let (high, wide) = (s.high / h.tall, s.wide / 2.);
    let n = |p: D3, k: u32| noise::smooth(p.map(|x| x as f32), s.seed as u32 ^ k, [0; 3]) as f64;
    let step = high.max(wide * 1.2) * 0.027;
    let base = h.clear * high;
    let lean = |z: f64| -> D3 { let t = (z / high).max(0.).powf(1.6); [s.lean[0] * t, s.lean[1] * t, 0.] };
    // Its crown bulges where a limb has done well.
    let within = |p: D3| -> f64 {
        let t = (p[2] - base) / (high - base);
        let c = lean(p[2]);
        let (x, y) = (p[0] - c[0], p[1] - c[1]);
        let a = y.atan2(x);
        let r = wide * crown(h, t) * (1. + 0.42 * n([a.cos() * 1.3, a.sin() * 1.3, t * 2.6], 3));
        if r <= 1e-6 { 9. } else { x.hypot(y) / r }
    };
    let mut pull: Vec<D3> = Vec::new();
    // Flat clouds of leaves, each out to a side of its own, smaller the higher; the last on its top.
    let pads: Vec<(D3, f64)> = if h.crown != Crown::Layers { Vec::new() } else {
        let n = 6 + (s.seed % 3) as usize;
        (0..n).map(|i| {
            let t = i as f64 / (n - 1) as f64;
            let (a, out) = (i as f64 * 2.4 + d.from(-0.5, 0.5), wide * (0.72 - 0.66 * t) * d.from(0.85, 1.1));
            let z = base + (high * 0.95 - base) * t.powf(0.9);
            let c = lean(z);
            ([a.cos() * out + c[0], a.sin() * out + c[1], z], wide * (0.44 - 0.12 * t) * d.from(0.85, 1.15))
        }).collect()
    };
    // What a broad crown is made of: clumps of leaves near its skin, none too close to another, so light falls in between them.
    let mut clumps: Vec<(D3, f64, f64)> = Vec::new();
    if h.crown == Crown::Round && h.clumps > 0 {
        let r = wide * (3.0 / h.clumps as f64).sqrt();
        for turn in 0..h.clumps * 120 {
            if clumps.len() >= h.clumps { break }
            let p = [d.from(-1.3, 1.3) * wide, d.from(-1.3, 1.3) * wide, d.from(base, high)];
            let (c, own, much) = (lean(p[2]), d.next(), d.next());
            let p = [p[0] + c[0], p[1] + c[1], p[2]];
            let out = within(p);
            let own_r = r * (0.66 + 0.80 * much * much);
            // None over its top. Its skin first, then what room is left inside it.
            if p[2] + own_r * 0.62 > high { continue }
            if out > 1. - own_r * 0.45 / wide || out < if turn < h.clumps * 70 { 0.62 } else { 0.25 } { continue }
            if clumps.iter().all(|(q, l, _)| long([(p[0] - q[0]), p[1] - q[1], (p[2] - q[2]) * 1.35]) > (own_r + l) * 0.72) { clumps.push((p, own_r, own)) }
        }
        // Each a low dome: most of its places lie on top of it, some round its rim, none under it.
        let all: f64 = clumps.iter().map(|c| c.1 * c.1).sum();
        for (c, r, _) in &clumps {
            for _ in 0..(h.points as f64 * r * r / all.max(1e-9)).ceil() as usize {
                let (a, z) = (d.from(0., TAU), d.from(-0.22, 1.));
                let (flat, r) = ((1. - z * z).max(0.).sqrt(), r * d.from(0.62, 1.));
                let p = [c[0] + a.cos() * flat * r, c[1] + a.sin() * flat * r, c[2] + z * r * 0.66];
                if p[2] > base * 0.8 { pull.push(p) }
            }
        }
    }
    let points = if clumps.is_empty() { h.points } else { 0 };
    for _ in 0..points * 40 {
        if pull.len() >= points { break }
        match h.crown {
            Crown::Umbrella | Crown::Spread => {
                // Nearly all of them right under the dome's skin: what carries it is bare below.
                let (a, r) = (d.from(0., TAU), d.next().powf(if h.crown == Crown::Spread { 0.75 } else { 0.5 }));
                let bulge = 1. + 0.22 * n([a.cos() * 1.2, a.sin() * 1.2, 0.3], 3);
                let top = (1. - r * r).max(0.).sqrt() * (high - base) * (0.82 + 0.18 * n([a.cos() * r * 2.2, a.sin() * r * 2.2, 0.7], 4)).min(1.);
                let z = base + top * if h.crown == Crown::Spread { 1. - 0.85 * d.next().powi(2) } else { 1. - 0.45 * d.next().powi(2) };
                let c = lean(z);
                pull.push([a.cos() * r * wide * bulge + c[0], a.sin() * r * wide * bulge + c[1], z]);
                continue;
            }
            Crown::Layers => {
                let (c, r) = pads[(d.next() * pads.len() as f64) as usize % pads.len()];
                let (a, u) = (d.from(0., TAU), d.next().sqrt());
                pull.push([c[0] + a.cos() * u * r, c[1] + a.sin() * u * r, c[2] + r * 0.30 * (1. - u * u) * d.next().sqrt()]);
                continue;
            }
            _ => {}
        }
        let p = [d.from(-1.5, 1.5) * wide, d.from(-1.5, 1.5) * wide, d.from(base, high)];
        let c = lean(p[2]);
        let p = [p[0] + c[0], p[1] + c[1], p[2]];
        let r = within(p);
        // More of them near the light.
        if r < 1. && d.next() < 0.25 + 0.75 * r * r { pull.push(p) }
    }
    let mut w = Wood { p: Vec::new(), from: Vec::new(), carries: Vec::new(), clumps };
    for i in 0..h.stems {
        // Up through the bare part, wandering.
        let (a, out) = (TAU * i as f64 / h.stems as f64 + d.from(-0.4, 0.4), if h.stems > 1 { wide * 0.10 } else { 0. });
        let foot = [a.cos() * out, a.sin() * out, 0.];
        let mut at = w.put(foot, w.p.len());
        let up = if h.stems > 1 { way([a.cos() * 0.6, a.sin() * 0.6, 1.]) } else { [0., 0., 1.] };
        let top = high * h.leader;
        let m = (top / step).ceil().max(2.) as usize;
        for j in 1..=m {
            let z = top * j as f64 / m as f64;
            let sway = h.gnarl * high * 0.05 * (z / top).powf(0.8) * if h.twist > 0. { 1.9 } else { 1. };
            let c = lean(z * up[2]);
            let q = [z / high * 3.1 + i as f64 * 7.3, 0.5, 0.];
            at = w.put([foot[0] + up[0] * z + c[0] + sway * n(q, 11) * 1.6, foot[1] + up[1] * z + c[1] + sway * n(q, 12) * 1.6, up[2] * z], at);
        }
    }
    // A flat crown is carried by a few great limbs that leave the trunk low and sweep up under it.
    if matches!(h.crown, Crown::Umbrella | Crown::Spread) {
        let top = w.p.len() - 1;
        let m = 4 + (s.seed % 3) as usize;
        let turn = d.from(0., TAU);
        for i in 0..m {
            let a = turn + TAU * i as f64 / m as f64 + d.from(-0.35, 0.35);
            let (out, up) = (wide * d.from(0.34, 0.62), base + (high - base) * d.from(0.0, 0.25));
            let c = lean(up);
            let from = top - (i % 3).min(top.saturating_sub(1));
            let (p0, p2) = (w.p[from], [a.cos() * out + c[0], a.sin() * out + c[1], up]);
            // First up beside the others, then out.
            let p1 = [p0[0] + (p2[0] - p0[0]) * 0.22, p0[1] + (p2[1] - p0[1]) * 0.22, p0[2] + (p2[2] - p0[2]) * 0.72];
            let steps = (long(minus(p2, p0)) * 1.1 / step).ceil().max(3.) as usize;
            let mut at = from;
            for j in 1..=steps {
                let t = j as f64 / steps as f64;
                let q = [t * 2.6 + i as f64 * 5.1, 0.3, 0.9];
                let sway = h.gnarl * high * 0.055 * (t * (1. - t) * 4.).sqrt();
                let p = plus(plus(times(p0, (1. - t).powi(2)), times(p1, 2. * t * (1. - t))), times(p2, t * t));
                at = w.put([p[0] + sway * n(q, 14), p[1] + sway * n(q, 15), p[2] + sway * 0.6 * n(q, 16)], at);
            }
        }
    }
    let stood = w.p.len();
    // Each place that wants light, with the nearest wood there is.
    let mut near: Vec<(f64, u32)> = pull.iter().map(|p| w.p.iter().enumerate().map(|(i, q)| (long(minus(*p, *q)), i as u32)).min_by(|a, b| a.0.total_cmp(&b.0)).unwrap_or((1e9, 0))).collect();
    let reach = step * 9.;
    let close = step * 1.9;
    let mut born: std::collections::HashMap<usize, Vec<usize>> = Default::default();
    for turn in 0..260 {
        let mut to: std::collections::BTreeMap<u32, D3> = Default::default();
        for (p, (r, i)) in pull.iter().zip(&near) {
            if *r < if turn < 12 { reach * 2.5 } else { reach } { let e = to.entry(*i).or_default(); *e = plus(*e, way(minus(*p, w.p[*i as usize]))) }
        }
        if to.is_empty() || w.p.len() > 14_000 { break }
        let first = w.p.len();
        for (i, sum) in to {
            let i = i as usize;
            let own = way(minus(w.p[i], w.p[w.from[i] as usize]));
            let p = w.p[i];
            let q = times(p, 1.4 / step / 6.);
            let wild = [n(q, 21), n(q, 22), n(q, 23)];
            let dir = way(plus(plus(way(sum), times(own, 0.45)), plus([0., 0., h.rises * 0.35], times(wild, h.gnarl * 1.5))));
            let new = plus(p, times(dir, step));
            // Never twice the same way.
            if born.get(&i).is_some_and(|k| k.iter().any(|j| long(minus(w.p[*j], new)) < step * 0.45)) { continue }
            let j = w.put(new, i);
            born.entry(i).or_default().push(j);
        }
        if w.p.len() == first { break }
        let mut left = Vec::with_capacity(pull.len());
        let mut kept = Vec::with_capacity(pull.len());
        for (p, mut e) in pull.iter().zip(near) {
            for (j, q) in w.p.iter().enumerate().skip(first) { let r = long(minus(*p, *q)); if r < e.0 { e = (r, j as u32) } }
            if e.0 > close { left.push(*p); kept.push(e) }
        }
        (pull, near) = (left, kept);
        if pull.is_empty() { break }
    }
    // Wood eases into its curves.
    let trunk = stood;
    let mut kids: Vec<Vec<u32>> = vec![Vec::new(); w.p.len()];
    for i in 0..w.p.len() { if w.from[i] as usize != i { kids[w.from[i] as usize].push(i as u32) } }
    for _ in 0..3 {
        let old = w.p.clone();
        for i in trunk.min(w.p.len())..w.p.len() {
            let a = old[w.from[i] as usize];
            let b = match kids[i].len() { 0 => continue, m => times(kids[i].iter().fold([0.; 3], |s, k| plus(s, old[*k as usize])), 1. / m as f64) };
            w.p[i] = plus(times(old[i], 0.5), times(plus(a, b), 0.25));
        }
    }
    // It is as high as it was asked, leaves and all: how far growth gets is luck, and other luck where sines are rounded otherwise.
    let over = if h.leaf == Leaf::None { 0. } else { h.size * (s.high / 9.).powf(0.45).min(1.4) * 0.6 + s.high * h.shoot.min(0.08) * 0.4 };
    let top = w.p.iter().map(|p| p[2]).fold(step, f64::max);
    let tall = ((s.high - over).max(s.high * 0.7) / top).clamp(h.tall * 0.7, h.tall * 1.45);
    w.p.iter_mut().for_each(|p| p[2] *= tall);
    w.clumps.iter_mut().for_each(|c| c.0[2] *= tall);
    w.carries = vec![0.; w.p.len()];
    for i in (0..w.p.len()).rev() {
        if kids[i].is_empty() { w.carries[i] = 1. }
        let f = w.from[i] as usize;
        if f != i { w.carries[f] += w.carries[i] }
    }
    w
}

/// A limb: places along it with how thick it is at each.
struct Limb { p: Vec<D3>, r: Vec<f64>, trunk: bool }

fn limbs(s: &Tree, h: &Habit, w: &Wood) -> Vec<Limb> {
    let foot = s.high * h.thick;
    let roots: Vec<usize> = (0..w.p.len()).filter(|i| w.from[*i] as usize == *i).collect();
    let all: f64 = roots.iter().map(|r| w.carries[*r]).fold(1., f64::max);
    let r = |i: usize| (foot * (w.carries[i] / all).powf(1. / h.pipe)).max(s.high * 0.0007);
    let mut heir = vec![u32::MAX; w.p.len()];
    for i in 0..w.p.len() { let f = w.from[i] as usize; if f != i && (heir[f] == u32::MAX || w.carries[heir[f] as usize] < w.carries[i]) { heir[f] = i as u32 } }
    let mut out = Vec::new();
    for i in 0..w.p.len() {
        let f = w.from[i] as usize;
        if f != i && heir[f] == i as u32 { continue }
        let mut l = Limb { p: Vec::new(), r: Vec::new(), trunk: f == i };
        // It starts in the middle of what it grew from.
        if f != i { l.p.push(w.p[f]); l.r.push((r(i) * 1.25).min(r(f) * 0.9)) }
        let mut at = i;
        loop {
            l.p.push(w.p[at]);
            l.r.push(r(at));
            if heir[at] == u32::MAX { break }
            at = heir[at] as usize;
        }
        // Tapered between forks and at its end.
        let n = l.r.len();
        for _ in 0..2 { for k in 1..n.saturating_sub(1) { l.r[k] = (l.r[k - 1] + 2. * l.r[k] + l.r[k + 1]) / 4. } }
        if n > 1 { l.r[n - 1] *= 0.4 }
        out.push(l);
    }
    out
}

/// Roots that run out over the ground, dip into it and come up again, each forking on its way.
fn roots(s: &Tree, h: &Habit) -> Vec<Limb> {
    let mut out = Vec::new();
    if h.roots <= 0. { return out }
    let mut d = Dice::new(s.seed, 0x4007);
    let foot = s.high * h.thick;
    let n = 7 + (s.seed % 3) as usize;
    let turn = d.from(0., TAU);
    // Asked for more they run farther, but never as far as the tree is high.
    let reach = s.high * h.roots / (1. + 1.6 * h.roots);
    for i in 0..n {
        let a = turn + TAU * i as f64 / n as f64 + d.from(-0.3, 0.3);
        let (long_, thick) = (reach * d.from(0.6, 1.25), foot * d.from(0.26, 0.42));
        let mut grow = |from: D3, a: f64, long_: f64, thick: f64, first: bool, d: &mut Dice| -> Vec<(D3, f64)> {
            let steps = 22;
            let (mut p, mut a, mut l) = (from, a, Limb { p: Vec::new(), r: Vec::new(), trunk: first });
            let (w1, w2) = (d.from(0., TAU), d.from(0., TAU));
            for j in 0..=steps {
                let t = j as f64 / steps as f64;
                // Thick where it leaves the trunk and soon thin; knobbed, as what has grown round stones is.
                let knob = 1. + 0.30 * noise::smooth([(t * 11.) as f32, (w1 * 3.) as f32, 0.5], s.seed as u32 ^ 0x4007, [0; 3]) as f64;
                let r = thick * (0.58 * (1. - t).powi(5) + 0.42 * (1. - t).powf(0.8)) * knob + thick * 0.05;
                l.p.push(p);
                l.r.push(r);
                a += (0.24 * (t * 9. + w1).sin() + 0.14 * (t * 23. + w2).sin()) * h.gnarl.min(1.2);
                p = plus(p, [a.cos() * long_ / steps as f64, a.sin() * long_ / steps as f64, 0.]);
                // Half out of the ground, now more and now less; its end goes in.
                p[2] = (from[2] * (1. - t * 3.6).max(0.).powi(2)).max(0.) + r * (0.15 + 0.75 * (t * 13. + w2).sin()) - thick * 1.6 * t.powi(3)
                    // And always a little down: on a slope a level one would stand out into the air.
                    - long_ * 0.17 * t.powf(1.5);
            }
            let kept = l.p.iter().copied().zip(l.r.iter().copied()).collect();
            out.push(l);
            kept
        };
        let main = grow([a.cos() * foot * 0.55, a.sin() * foot * 0.55, foot * d.from(0.35, 0.8)], a, long_, thick, true, &mut d);
        for (at, side) in [(4, 1.), (7, -1.), (11, 1.)] {
            if d.next() < 0.25 { continue }
            let (p, r) = main[at];
            grow(p, a + side * d.from(0.45, 0.9), long_ * d.from(0.35, 0.6), r * 0.8, false, &mut d);
        }
    }
    out
}

/// How much wind moves a place of the wood: nothing at the foot, all of it at a twig's end.
fn swayed(s: &Tree, p: D3, r: f64, foot: f64) -> f32 {
    ((p[2] / s.high).clamp(0., 1.).powf(1.3) * (1. - (r / foot).min(1.).sqrt() * 0.9)) as f32
}

/// How deep the clefts in the bark of a kind are.
fn cleft(kind: &str) -> f64 {
    match kind { "oak" | "willow" | "dead" => 1., "poplar" | "pine" => 0.8, "maple" => 0.45, _ => 0. }
}

/// Old bark at a place round a stem and along it, 1 and more on its ribs, down to 0 in the clefts: long ribs that part and
/// meet again, high all over but along lines, and each its own height.
pub fn ribs([x, y]: [f64; 2], along: f64, r: f64, seed: u32) -> f64 {
    let (wide, tall) = (0.085 + 0.05 * r.min(1.), 0.62);
    let q = [(x / wide) as f32, (y / wide) as f32, (along / tall) as f32];
    let n = |k: f32, x: u32| noise::smooth([q[0] * k, q[1] * k, q[2] * k], seed ^ x, [0; 3]) as f64;
    let rib = 1. - (1. - (n(1., 21).abs() * 4.2).min(1.)).powi(2) * 0.75 - (1. - (n(2.1, 22).abs() * 3.4).min(1.)).powi(2) * 0.30;
    rib - 0.8 + 0.5 * n(0.6, 23)
}

/// The wood as a skin, in fewer sides and shorter of twigs the farther it is seen from.
/// The split down a trunk at `t` of the way along it: which way it looks and half how wide it is, as angles.
fn gape(s: &Tree, li: usize, trunk: bool, t: f64) -> (f64, f64) {
    let wide = s.own.heart.unwrap_or(0.);
    let n = |x: f64, k: f32| noise::smooth([x as f32, k + li as f32 * 3.1, 0.3], s.seed as u32 ^ 0x6A9, [0; 3]) as f64;
    let e = |a: f64, b: f64, x: f64| { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) };
    // It opens over the roots and closes before the forks; in a bough it starts at the fork.
    let there = if trunk { e(0.02, 0.10, t) * (1. - e(0.66, 0.92, t)) } else { 1. - e(0.15, 0.55, t) };
    let half = (0.07 + 0.30 * wide) * there * (1. + 0.8 * n(t * 11., 0.5) + 0.5 * n(t * 29., 7.5)).clamp(0.25, 1.7);
    (-TAU / 4. + 1.3 * n(t * 2.6, 3.5) + 0.35 * n(t * 9., 5.5), half)
}

/// How deep the split is there, 0 to 1 of its depth.
fn deep(a: f64, (mid, half): (f64, f64)) -> f64 {
    if half < 0.004 { return 0. }
    let x = ((a - mid + TAU / 2.).rem_euclid(TAU) - TAU / 2.).abs() / half;
    (1. - x * x).max(0.).powf(0.4) * (half / 0.05).min(1.)
}

/// How deep it goes, as a share of how thick the trunk is there.
const SPLIT: f64 = 0.40;

#[allow(clippy::too_many_arguments)]
fn bark(s: &Tree, limbs: &[Limb], foot: f64, (flare, splay): (f64, &[f64]), twist: f64, level: u8, heart: bool, k: &mut Skin) {
    let least = foot * [0., 0.09, 0.22, 0.6][level.min(3) as usize];
    let fold = [1., 0.6, 0.4, 0.3][level.min(3) as usize];
    k.soft = true;
    let coarse = if s.tris.is_some_and(|n| n < 200_000) { 1.35 } else { 1. };
    for (li, l) in limbs.iter().enumerate() {
        if l.r[0] < least && !l.trunk { continue }
        // Only as many places as its bends need.
        let mut keep = vec![0];
        let mut from = 0;
        for i in 1..l.p.len() - 1 {
            let span = long(minus(l.p[i + 1], l.p[from]));
            let bend = 1. - inner(way(minus(l.p[i], l.p[from])), way(minus(l.p[i + 1], l.p[i])));
            if bend > 0.012 * (1. + level as f64 * 2.) || span > s.high * 0.12 || ((l.trunk || twist > 0. && l.r[i] > foot * 0.22) && level == 0) { keep.push(i); from = i }
            if l.r[i] < least { break }
        }
        if l.p.len() > 1 { keep.push(l.p.len() - 1) }
        let (mut p, mut r): (Vec<D3>, Vec<f64>) = keep.iter().map(|i| (l.p[*i], l.r[*i])).unzip();
        if l.trunk {
            // More places near its foot, and the foot itself in the ground.
            let mut q = vec![(p[0], r[0])];
            let first = way(minus(p[1], p[0]));
            let near = long(minus(p[1], p[0]));
            for t in [0.22, 0.5, 0.9, 1.5, 2.4, 3.8] { if t * foot < near * 0.9 { q.push((plus(p[0], times(first, t * foot)), r[0])) } }
            q.extend(p.iter().copied().zip(r.iter().copied()).skip(1));
            (p, r) = q.into_iter().unzip();
        }
        if twist > 0. && level == 0 && r[0] > foot * 0.30 {
            // What winds is seen to only with places enough along it: one more between each two, on the curve they make.
            for _ in 0..2 {
                let n = p.len();
                let at = |i: isize| p[i.clamp(0, n as isize - 1) as usize];
                let (mut q, mut s) = (Vec::with_capacity(n * 2), Vec::with_capacity(n * 2));
                for i in 0..n {
                    q.push(p[i]);
                    s.push(r[i]);
                    if i + 1 == n { break }
                    let k = i as isize;
                    q.push(minus(times(plus(p[i], p[i + 1]), 0.5625), times(plus(at(k - 1), at(k + 2)), 0.0625)));
                    s.push((r[i] + r[i + 1]) / 2.);
                }
                (p, r) = (q, s);
            }
        }
        // A thick stem near the ground is seen from an arm's length: its bark is ribs with deep clefts between them.
        let split = if level > 0 || r[0] < 0.17 || p[0][2] > 5. || twist > 0. { 0. } else { cleft(&s.kind) * (0.012 + 0.036 * r[0].min(1.)) };
        if split > 0. {
            let (mut q, mut t) = (vec![p[0]], vec![r[0]]);
            for i in 1..p.len() {
                let l = long(minus(p[i], p[i - 1]));
                let step = ((0.075 + 0.035 * (p[i][2] - 2.5).max(0.)) * coarse).min(1.5);
                let n = (l / step).ceil().clamp(1., 400.) as usize;
                for j in 1..=n { let f = j as f64 / n as f64; q.push(plus(times(p[i - 1], 1. - f), times(p[i], f))); t.push(r[i - 1] + (r[i] - r[i - 1]) * f) }
            }
            (p, r) = (q, t);
        }
        let line = crate::model::curve::frames(&p, false, None);
        if line.len() != p.len() || p.len() < 2 { continue }
        // Round the stem ways are measured from the side its first ring has.
        let splay: Vec<f64> = splay.iter().map(|b| { let w = [b.cos(), b.sin(), 0.]; inner(w, line[0].y).atan2(inner(w, line[0].x)) }).collect();
        let seg = (((4. + if l.trunk { 24. } else { 12. } * (r[0] / foot).sqrt()) * fold).round() as usize).clamp(3, 28);
        // What winds round itself is made of strands, and shows them.
        let wound = twist > 0. && level < 2 && r[0] > foot * 0.30;
        let seg = if s.own.heart.is_some() && level < 2 && (l.trunk || r[0] > foot * 0.3) { seg.max(if level == 0 { 84 } else { 44 }) } else if wound && level == 0 { seg.max(30) } else if split > 0. { ((TAU * r[0] / 0.030 / coarse).round() as usize).clamp(seg, 220) } else { seg };
        let mut vs = vec![0f32];
        let around = TAU * r[0];
        for j in 1..=seg { vs.push((around * j as f64 / seg as f64) as f32) }
        let us: Vec<f32> = line.iter().map(|f| f.run as f32 + (li % 23) as f32 * 0.37).collect();
        let first = k.p.len();
        let whole = line[line.len() - 1].run.max(1e-9);
        let holds = s.own.heart.is_some_and(|h| l.trunk || h > 0.35 && r[0] > foot * 0.3);
        let far_out = |f: &crate::model::curve::Frame, r: f64, a: f64| -> f64 {
            let mut r = r;
            if wound {
                let far = f.at[2] / s.high * twist * TAU * 1.6 + li as f64;
                let strand = |n: f64, turn: f64| (0.5 + 0.5 * ((a + turn) * n).cos()).powf(0.7);
                r *= 0.70 + 0.40 * strand(3., far) + 0.18 * strand(5., far * 1.35 + 0.8);
            }
            if l.trunk {
                let z = (f.at[2] - l.p[0][2]) / foot;
                // Its roots run out from its foot.
                let lobe = if splay.is_empty() { (0.5 + 0.5 * (a * 5. + s.seed as f64 * 0.7 + 0.8 * (a * 2.).sin()).cos()).powf(1.6) } else {
                    splay.iter().map(|b| { let off = (a - b + PI).rem_euclid(TAU) - PI; (-(off / 0.34).powi(2)).exp() }).fold(0., f64::max)
                };
                r *= 1. + flare * ((-z * 0.9).exp() * (0.15 + 1.5 * lobe) + (-z * 0.28).exp() * 0.22 * (0.4 + lobe)) + 0.09 * noise::smooth([(a.cos() * 1.6) as f32, (a.sin() * 1.6) as f32, z as f32 * 0.35], s.seed as u32 ^ 5, [0; 3]) as f64;
            }
            let (sn, cs) = a.sin_cos();
            if split > 0. {
                r += split * ribs([cs * r, sn * r], f.run, r, s.seed as u32) * (r / 0.2).min(1.);
            }
            r
        };
        let out_at = |f: &crate::model::curve::Frame, r: f64, a: f64| { let (sn, cs) = a.sin_cos(); small(plus(f.at, plus(times(f.x, cs * r), times(f.y, sn * r)))) };
        if heart {
            // What is in the split: it fills the bottom of it, smooth, and goes with it.
            if !holds { continue }
            let mut last: Option<(Vec<u32>, f32)> = None;
            for (f, r) in line.iter().zip(&r) {
                let g = gape(s, li, l.trunk, f.run / whole);
                if g.1 < 0.012 { last = None; continue }
                let row: Vec<u32> = (0..9).map(|j| {
                    let a = g.0 + g.1 * 0.94 * (j as f64 / 4. - 1.);
                    let r = far_out(f, *r, a);
                    k.blown(out_at(f, r * (1. - SPLIT * 0.74 * deep(a, g)), a), swayed(s, f.at, r, foot))
                }).collect();
                let v = (f.run / foot) as f32;
                if let Some((was, v0)) = &last { for j in 0..8 { let (x, y) = (j as f32 / 8., (j + 1) as f32 / 8.); k.quad([was[j], was[j + 1], row[j + 1], row[j]], [[x, *v0], [y, *v0], [y, v], [x, v]]) } }
                last = Some((row, v));
            }
            continue;
        }
        let rings: Vec<Vec<V3>> = line.iter().zip(&r).map(|(f, r)| {
            let g = if holds { gape(s, li, l.trunk, f.run / whole) } else { (0., 0.) };
            (0..seg).map(|j| {
                let a = TAU * j as f64 / seg as f64;
                let r = far_out(f, *r, a);
                out_at(f, if holds { r * (1. - SPLIT * deep(a, g)) } else { r }, a)
            }).collect()
        }).collect();
        k.rings(&rings, &us, &vs, false);
        k.wind.resize(first, 0.);
        for (f, r) in line.iter().zip(&r) { let w = swayed(s, f.at, *r, foot); k.wind.extend(std::iter::repeat_n(w, seg)) }
    }
}

/// Leaves as they are laid, with the way each is lit as a part of the whole crown.
#[derive(Default)]
pub struct Leaves { pub k: Skin, pub ways: Vec<V3>, pub own: Vec<f32> }

impl Leaves {
    /// One leaf from `at` along `dir`, its face `up`: `long` and `wide`, folded along its middle and bent down.
    #[allow(clippy::too_many_arguments)]
    pub fn leaf(&mut self, at: D3, dir: D3, up: D3, size: [f64; 2], bend: f64, lobes: bool, lit: D3, wind: [f32; 2], own: f32, plain: bool) {
        let side = way(outer(dir, up));
        let up = way(outer(side, dir));
        let [l, w] = size;
        // Each is folded and bent as much as it is, some nearly flat and some like a boat, and one side of it higher.
        let much = (own as f64 * 13.7).fract();
        let (fold, bend, lean) = (0.5 + 1.7 * much, bend * (0.55 + 1.1 * much), 0.16 * ((own as f64 * 31.3).fract() - 0.5));
        let put = |t: f64, x: f64, z: f64| plus(at, plus(times(dir, l * t), plus(times(side, w * x), times(up, l * (z * fold + lean * x * t - bend * t * t)))));
        // Along it, how wide it is, and how the light falls on it: some of its own way, most of the crown's.
        let own_way = |x: f64| small(way(plus(times(lit, 0.75), plus(times(up, 0.55), times(side, x * 0.5)))));
        let mut v = |t: f64, x: f64, z: f64| { let i = self.k.blown(small(put(t, x, z)), wind[0] + (wind[1] - wind[0]) * t as f32); self.ways.push(own_way(x)); (i, [t as f32, 0.5 + x as f32]) };
        let mut tris: Vec<[(u32, [f32; 2]); 3]> = Vec::new();
        let (b, e) = (v(0., 0., 0.), v(1., 0., 0.02));
        if plain {
            let (r, q) = (v(0.45, 0.5, 0.10), v(0.45, -0.5, 0.10));
            tris.extend([[b, r, e], [b, e, q]]);
        } else if lobes {
            // Three lobes a side drawn as two teeth.
            let m = v(0.5, 0., 0.);
            for s in [1., -1.] {
                let (a, c, d) = (v(0.30, 0.42 * s, 0.07), v(0.52, 0.22 * s, 0.04), v(0.72, 0.50 * s, 0.09));
                let mut f = vec![[b, a, m], [a, c, m], [m, c, d], [m, d, e]];
                if s < 0. { f.iter_mut().for_each(|t| t.swap(1, 2)) }
                tris.extend(f);
            }
        } else {
            // An egg's outline, drawn out to its tip, folded along its middle.
            for s in [1., -1.] {
                let (a, c, d) = (v(0.16, 0.34 * s, 0.05), v(0.44, 0.50 * s, 0.08), v(0.76, 0.27 * s, 0.05));
                let mut f = vec![[b, a, c], [b, c, e], [c, d, e]];
                if s < 0. { f.iter_mut().for_each(|t| t.swap(1, 2)) }
                tris.extend(f);
            }
        }
        for t in tris { self.k.tri(t.map(|x| x.0), t.map(|x| x.1)); self.own.push(own) }
    }

    /// A strip with a picture of a shoot, a bough or a tuft on it, cut out by its needles: from `at` along `dir`, its face `up`,
    /// `size` long and wide, hanging `droop` of its length at its end and its two sides `fold` of their width.
    #[allow(clippy::too_many_arguments)]
    pub fn spray(&mut self, at: D3, dir: D3, up: D3, size: [f64; 2], [droop, fold]: [f64; 2], segs: usize, tile: Tile, flip: bool, lit: D3, wind: [f32; 2], own: f32) {
        let side = way(outer(dir, up));
        let up = way(outer(side, dir));
        let [l, w] = size;
        let row = |s: &mut Leaves, i: usize| -> [(u32, [f32; 2]); 3] {
            let t = i as f64 / segs as f64;
            let mid = plus(at, plus(times(dir, l * t), [0., 0., -droop * l * t * t]));
            [-1., 0., 1.].map(|x: f64| {
                let p = plus(mid, plus(times(side, w / 2. * x * (1. - 0.12 * fold)), times(up, -fold * w / 2. * x.abs())));
                // Lit as a part of the whole crown, a little by how it lies itself.
                let n = way(plus(times(lit, 0.85), plus(times(up, 0.45), times(side, x * 0.45))));
                s.ways.push(small(n));
                (s.k.blown(small(p), wind[0] + (wind[1] - wind[0]) * (t as f32 + 0.3 * x.abs() as f32).min(1.)), leafage::on(tile, t, if flip { -x } else { x }))
            })
        };
        let mut last = row(self, 0);
        for i in 1..=segs {
            let next = row(self, i);
            for j in 0..2 {
                for t in [[last[j], next[j], next[j + 1]], [last[j], next[j + 1], last[j + 1]]] { self.k.tri(t.map(|x| x.0), t.map(|x| x.1)); self.own.push(own) }
            }
            last = next;
        }
    }

    /// Long needles at a twig's end: a few strips through one line, each with a picture of all of them.
    #[allow(clippy::too_many_arguments)]
    pub fn tuft(&mut self, at: D3, dir: D3, size: f64, strips: usize, lit: D3, wind: [f32; 2], own: f32, turn: f64) {
        for i in 0..strips {
            let up = turned(upright(dir), dir, turn + PI * i as f64 / strips as f64);
            let k = ((turn * 7.3).abs() as usize + i) % 4;
            self.spray(at, dir, up, [size, size], [0.04, 0.22], 1, TUFTS[k], i % 2 == 1, lit, wind, own);
        }
    }

    /// Two-sided, each leaf a number of its own for the wind and the colour.
    pub fn mesh(mut self) -> Mesh {
        self.k.softs = vec![1.; self.k.tris.len()];
        let n = self.k.p.len();
        let Skin { p, tris, uv, wear, mut wind, softs, .. } = self.k;
        let mut m = Mesh::from_triangles(p, &tris);
        wind.resize(n, 0.);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(wear)));
        m.set_layer("soft", Domain::Face, Data::F32(Arc::new(softs)));
        m.set_layer("phase", Domain::Face, Data::F32(Arc::new(self.own)));
        m.set_layer("normal", Domain::Point, Data::V3(Arc::new(self.ways)));
        m.set_layer(crate::model::WIND, Domain::Point, Data::F32(Arc::new(wind)));
        m
    }
}

/// How many of the leaves are left from afar, and how much larger each is.
const FEWER: [(f64, f64); 4] = [(1., 1.), (0.42, 1.42), (0.15, 2.2), (0.045, 3.9)];

/// `fit`: how many of them are made and how much larger each is, and whether each is as plain as can be.
fn leaves(s: &Tree, h: &Habit, w: &Wood, level: u8, fit: (f64, f64, bool)) -> Leaves {
    let mut d = Dice::new(s.seed, 0x1EAF);
    let mut out = Leaves::default();
    if h.leaf == Leaf::None { return out }
    let (share, larger) = FEWER[level.min(3) as usize];
    let (share, larger, full) = (share * fit.0, larger * fit.1, level == 0 && !fit.2);
    let foot = s.high * h.thick;
    // Twigs' ends first, then the thin wood behind them.
    let mut spots: Vec<(usize, f64)> = Vec::new();
    for i in 0..w.p.len() {
        if w.from[i] as usize == i || w.p[i][2] < s.high * h.clear * 0.9 { continue }
        let c = w.carries[i];
        if c <= 1. { spots.push((i, 1.)) }
        if c <= 4. || c <= 9. && i % 2 == 0 { spots.push((i, 0.)) }
    }
    if spots.is_empty() { return out }
    let base = s.high * h.clear;
    let broad = !w.clumps.is_empty();
    // A tall tree has more leaves, not leaves like plates; past what a model should hold they grow to fill it all the same.
    let (scale, more) = if broad && s.high > 9. { let l = (s.high / 9.).powf(0.22); (l, (s.high / 14.).powf(1.55)) } else { ((s.high / if s.kind == "bush" { 1.4 } else { 9. }).powf(0.45), if broad && s.kind != "bush" { 0.5 * (s.high / 9.).powf(1.1) } else { 1. }) };
    let most = 3.2_f64;
    let (scale, more) = if more > most { (scale * (more / most).sqrt(), most) } else { (scale, more) };
    let shoots = (h.count * more * s.leaves / h.each as f64).max(1.) as usize;
    // The clump each spot stands in; one far from all of them stays bare, and one sees between them.
    let mine: Vec<Option<(D3, f64, f64)>> = spots.iter().map(|(i, _)| w.clumps.iter().map(|c| { let e = minus(w.p[*i], c.0); (long([e[0], e[1], e[2] / h.tall.max(1.).sqrt()]) / c.1, *c) }).min_by(|a, b| a.0.total_cmp(&b.0)).filter(|c| c.0 < 1.45).map(|c| c.1)).collect();
    if broad {
        let mut k = 0;
        spots.retain(|_| { k += 1; mine[k - 1].is_some() });
    }
    let mine: Vec<(D3, f64, f64)> = mine.into_iter().flatten().collect();
    if spots.is_empty() { return out }
    // Needles of a flat crown lie in pads: shoots go out level all round a twig's end and turn up, and the wood under them is bare.
    let pads = h.leaf == Leaf::Tuft && matches!(h.crown, Crown::Umbrella | Crown::Layers);
    for q in 0..shoots {
        // Every spot in turn, so that none is bare while another is full; the same ones from afar, less of them.
        let (i, end) = spots[(q * 7919) % spots.len()];
        let p = w.p[i];
        let own = way(minus(p, w.p[w.from[i] as usize]));
        // A flat crown is lit as one dome, from its middle far below.
        let axis: D3 = match h.crown { Crown::Umbrella => [s.lean[0], s.lean[1], base - s.wide * 0.35], Crown::Layers => [p[0] * 0.7, p[1] * 0.7, p[2] - s.wide * 0.16], _ => [s.lean[0] * 0.5, s.lean[1] * 0.5, base + (p[2] - base) * 0.55] };
        let out_way = way(minus(p, axis));
        // One of a clump is lit as a part of its dome, which is a part of the crown.
        let clump = mine.get((q * 7919) % spots.len());
        let out_way = clump.map_or(out_way, |c| way(plus(times(way(minus(p, [c.0[0], c.0[1], c.0[2] - c.1 * 0.45])), 0.8), times(out_way, 0.45))));
        let any = way([d.from(-1., 1.), d.from(-1., 1.), d.from(-0.7, 1.)]);
        let mut dir = way(plus(plus(times(own, 0.5 + end), times(out_way, 0.45)), plus(times(any, 1.15 - end * 0.7), [0., 0., 0.12])));
        if pads { dir = way(plus(plus(times([any[0], any[1], 0.], 1.3), times(own, 0.35)), [0., 0., 0.10 + 0.25 * any[2].max(0.)])) }
        let shoot = s.high * h.shoot * d.from(0.6, 1.15);
        let start = plus(p, times(any, s.high * 0.004));
        let keep = d.next() < share;
        let phase = d.next() as f32;
        let phase = clump.map_or(phase, |c| c.2 as f32 * 0.55 + phase * 0.45);
        let sway = 0.35 + 0.4 * (p[2] / s.high).clamp(0., 1.) as f32;
        // Down the shoot, which hangs as it goes.
        let n = h.each;
        let mut at = start;
        let mut spine = vec![at];
        let seg = if h.hangs > 2. { 8 } else { 4 };
        let mut ways_ = vec![dir];
        for _ in 0..seg { at = plus(at, times(dir, shoot / seg as f64)); spine.push(at); dir = way(plus(dir, [0., 0., -h.hangs * 0.5 / seg as f64 * (1.2 + dir[2].max(-0.9))])); ways_.push(dir) }
        // None through the ground.
        if at[2] < s.high * 0.03 && h.hangs > 2. { continue }
        let bits: Vec<[f64; 6]> = (0..n).map(|_| std::array::from_fn(|_| d.next())).collect();
        if !keep { continue }
        if level == 0 && (h.leaf != Leaf::Tuft || pads) {
            let r = s.high * 0.0006 + 0.0015;
            let f: Vec<(D3, D3, D3)> = [0, seg].iter().map(|j| { let y = upright(ways_[*j]); (spine[*j], outer(ways_[*j], y), y) }).collect();
            let was = out.k.tris.len();
            crate::model::curve::bar(&mut out.k, &f, &[r * 1.6, r * 0.6], 3, &[0.5, 0.54], 0.49, false, false);
            let n = out.k.p.len();
            out.k.wind.resize(n, sway);
            out.ways.resize(n, small(out_way));
            out.own.extend(std::iter::repeat_n(phase, out.k.tris.len() - was));
        }
        for (j, b) in bits.iter().enumerate() {
            let t = ((j as f64 + 0.7) / n as f64).min(1.) * seg as f64;
            let k = (t as usize).min(seg - 1);
            let (p, along) = (between(spine[k], spine[k + 1], t - k as f64), ways_[k]);
            let a = j as f64 * 2.399_963 + b[0] * 0.9 + phase as f64 * TAU;
            let round = turned(upright(along), along, a);
            let last = j + 1 == n;
            let open = if last { 0.1 } else { 0.75 + 0.5 * b[1] };
            let lie = way(plus(times(along, f64::cos(open)), times(round, f64::sin(open))));
            // It turns its face up to the light and out of the crown.
            let up = way(plus(plus([0., 0., 1.0], times(out_way, 0.55)), times([b[2] - 0.5, b[3] - 0.5, b[4] - 0.5], 1.3)));
            let up = if inner(up, lie).abs() > 0.95 { upright(lie) } else { up };
            let l = h.size * scale * larger * (0.72 + 0.5 * b[5]);
            if p[2] + lie[2].min(0.) * l < s.high * 0.004 { continue }
            let wind = [sway, (sway + 0.35).min(1.)];
            let own = (phase * 0.6 + b[5] as f32 * 0.4).clamp(0., 1.);
            match h.leaf {
                Leaf::Tuft => out.tuft(p, way(plus(lie, [0., 0., 0.5])), l * 1.12, if full { 3 } else { 2 }, out_way, wind, own, a),
                // A sprig of them, cut out of a picture, folded and hanging as it does.
                _ => {
                    let (row, lie, droop) = match h.leaf { Leaf::Lobed => (1, lie, 0.10), Leaf::Narrow => (2, way(plus(lie, [0., 0., -0.6])), 0.05), _ => (0, lie, 0.10) };
                    let size = l * if row == 2 { 1.25 } else { 1.65 };
                    out.spray(p, lie, up, [size, size * 0.96], [droop + 0.22 * b[1], 0.10 + 0.42 * b[4]], if full { 2 } else { 1 }, SPRIGS[row][((b[3] * 3.) as usize).min(2)], b[2] < 0.5, out_way, wind, own);
                }
            }
        }
    }
    let _ = foot;
    out
}

/// A fir: a straight stem and whorls of boughs, each a flat spray of shoots that hangs and turns up at its end.
fn fir(s: &Tree, level: u8, part: u8) -> (Skin, Leaves) {
    // Where its boughs are, the same from any distance, and how each is made.
    let (mut d, mut e) = (Dice::new(s.seed, 0xF1), Dice::new(s.seed, 0xF2));
    // No two grew up alike: one broad and one narrow, one bare for a man's height or three, one thin to the side its neighbour stood on.
    let mut h = Dice::new(s.seed, 0xF3);
    let (high, wide) = (s.high, s.wide / 2. * h.from(0.86, 1.16));
    let (clear, shy, by, rough) = (0.045 + 0.13 * h.next().powi(2), h.from(0., TAU), h.from(0.05, 0.38), h.from(0.06, 0.20));
    let foot = high * 0.017;
    let n = 24;
    let sway = |z: f64| -> D3 { let t = (z / high).max(0.); [s.lean[0] * t.powf(1.6) + 0.006 * high * (t * 7. + s.seed as f64).sin() * t, s.lean[1] * t.powf(1.6) + 0.006 * high * (t * 5. + 1.).sin() * t, z] };
    let stem = Limb { p: (0..=n).map(|i| sway(high * i as f64 / n as f64)).collect(), r: (0..=n).map(|i| foot * (1. - i as f64 / n as f64).powf(0.85) + high * 0.0006).collect(), trunk: true };
    let mut all = vec![stem];
    let mut out = Leaves::default();
    let (share, larger) = [(1., 1.), (0.80, 1.35), (1., 1.), (1., 1.)][level.min(3) as usize];
    let mut z = high * clear;
    let mut whorl = 0;
    while z < high * 0.985 {
        let t = z / high;
        let k = if t > 0.9 { 4 } else { 6 + (whorl % 2) };
        let turn = d.from(0., TAU);
        let grown = 1. + rough * h.from(-1., 1.);
        for i in 0..k {
            let a = turn + TAU * i as f64 / k as f64 + d.from(-0.25, 0.25);
            let l = wide * ((1. - t).powf(0.82) * (0.45 + 0.55 * ((t - clear) * 7. + 0.3).clamp(0., 1.)) + 0.02) * d.from(0.78, 1.12) * if t < 0.92 { grown * (1. - by * (0.5 + 0.5 * (a - shy).cos()).powi(2)) } else { 1. };
            // Up at the top, level at the middle, hanging at the foot.
            let rise = -0.38 + 1.05 * t.powf(1.4) + d.from(-0.08, 0.08);
            let keep = d.next() < share || t > 0.93;
            let phase = d.next();
            let out_way = [a.cos(), a.sin(), 0.];
            let side = [-a.sin(), a.cos(), 0.];
            let m = 6;
            let at0 = sway(z + d.from(-0.01, 0.01) * high);
            let p: Vec<D3> = (0..=m).map(|j| { let u = j as f64 / m as f64; plus(at0, plus(times(out_way, l * u), [0., 0., l * (rise * u - 0.30 * u * (1. - t) * (1. - 0.75 * u * u) + 0.10 * u * u * u)])) }).collect();
            if !keep { continue }
            let r = foot * 0.17 * (l / wide).max(0.12);
            if level < 2 { all.push(Limb { r: (0..=m).map(|j| r * (1. - 0.85 * j as f64 / m as f64)).collect(), p: p.clone(), trunk: false }) }
            let up = way(plus([0., 0., 1.], times(out_way, 0.25)));
            let lit = way(plus(times(out_way, 0.75), [0., 0., 0.75]));
            let luck = |k: f64| ((phase * 97.3 + k) * 0.618_034).fract();
            // What makes it dark within: under the shoots hang the older ones, one picture to a bough. Near by that is a sheet as long as
            // a man, seen from its edge as a grey streak: there each shoot has twigs of its own that hang.
            if part == 1 && t < 0.93 && level > 0 {
                let (from, to) = (between(p[0], p[1], 0.35), minus(p[m], p[0]));
                let v = long(to) * if level > 1 { 0.86 } else { 0.74 };
                let deep = way(plus(times(out_way, 0.25), [0., 0., 0.5]));
                out.spray(plus(from, [0., 0., -0.030 * l]), way(plus(to, [0., 0., -(0.16 + 0.16 * luck(7.)) * l])), way(plus(up, times(side, 1.5 * (luck(8.) - 0.5)))), [v, v * BOUGH * 1.15], [0.22 * (1. - t), 0.75], if level < 2 { 2 } else { 1 }, BOUGHS[(i + 1) % 2], luck(9.) < 0.5, deep, [0.2, 0.45], (phase * 0.4) as f32);
            }
            if level > 1 {
                if part == 0 { continue }
                // From afar a bough is one picture of a bough, or two through each other.
                let (from, to) = (p[0], minus(p[m], p[0]));
                let wide_ = l * BOUGH * if level == 2 { 1.30 } else { 1.65 };
                out.spray(from, way(to), way(plus(up, times(side, 0.8 * (luck(3.) - 0.5)))), [long(to) * 1.06, wide_], [0.10 * (1. - t), 0.55], if level == 2 { 2 } else { 1 }, BOUGHS[i % 2], luck(5.) < 0.5, lit, [0.25 + 0.25 * t as f32, 0.6 + 0.25 * t as f32], phase as f32);
                continue;
            }
            // Round the stem itself short twigs stand from the bough's own foot, over and under it: it is seen through them here and there and not from top to bottom.
            if part == 1 && t > 0.10 && t < 0.97 && luck(11.) < 0.45 + 0.55 * t {
                let near = high * 0.030 * (1.2 - 0.6 * t) * (0.8 + 0.5 * luck(12.));
                for (s, k) in [(1., 13.), (-1., 14.)] {
                    // They go out from it and lie as shoots do: turned to it they were a slatted board beside it.
                    let dir = way(plus(plus(times(out_way, 1.1), times(side, 1.1 * s * luck(k))), [0., 0., s * 0.40 - 0.10]));
                    out.spray(at0, dir, way(plus([0., 0., 1.], times(side, 0.7 * (luck(k + 3.) - 0.5)))), [near * 1.2, near * 0.48], [0.18, 0.45], 1, SHOOTS[(luck(k + 5.) * 3.) as usize % 3], s < 0., lit, [0.05, 0.2], phase as f32);
                }
            }
            // Shoots both sides of it, longest a third of the way out, and one at its end. Deep in the crown, where no light
            // comes, they are bare twigs, more of them the lower the bough.
            let gap = high * 0.0125 * larger;
            let c = ((l / gap) as usize).max(2);
            let dark = 0.30 * (1. - t).powi(2) * (l / wide).min(1.);
            for j in 0..=c {
                let u = (0.06 + 0.94 * j as f64 / c as f64).min(1.);
                let x = u * m as f64;
                let q = (x as usize).min(m - 1);
                let (at, along) = (between(p[q], p[q + 1], x - q as f64), way(minus(p[q + 1], p[q])));
                for sd in [1., -1.] {
                    if j == c && sd < 0. { continue }
                    let reach = if j == c { gap * 3.0 } else { (l * 0.40 * (1. - u).powf(0.7) * (0.55 + 0.45 * (u * 5.).min(1.)) + gap * 1.7).min(high * 0.10) } * e.from(0.8, 1.15);
                    let (roll, hang, bare, own) = (e.from(-1., 1.), e.from(0., 1.), e.next(), e.next());
                    let swept = if j == c { 0.10 } else { 0.62 + 0.35 * hang };
                    let falls = (0.10 + 0.34 * hang) * (1. - 0.75 * t);
                    let dir = if j == c { along } else { way(plus(plus(times(along, swept), times(side, sd)), [0., 0., -falls])) };
                    let wind = 0.25 + 0.5 * (t * 0.5 + u * 0.5) as f32;
                    if u < dark || bare < 0.06 * (1. - t) {
                        // What is left of one: a crooked thin twig that forks once.
                        if level == 0 && j != c && bare < 0.75 {
                            let l = reach * (0.35 + 0.5 * hang);
                            let k = |f: f64, b: f64| plus(at, plus(times(dir, l * f), plus(times(along, l * b), [0., 0., -0.22 * l * f * f])));
                            let r = high * 0.00035 + 0.0012;
                            all.push(Limb { p: vec![at, k(0.35, 0.05), k(0.7, -0.02), k(1., 0.08)], r: vec![r * 1.5, r * 1.2, r * 0.8, r * 0.4], trunk: false });
                            all.push(Limb { p: vec![k(0.35, 0.05), k(0.55, 0.20), k(0.72, 0.42)], r: vec![r, r * 0.7, r * 0.35], trunk: false });
                        }
                        continue;
                    }
                    if part == 0 { continue }
                    // It rolls about its own length: seen from the side some of them show their face.
                    let up = way(plus(up, times(outer(dir, up), 0.62 * roll)));
                    // A long shoot is several, each growing out of the one before it; no picture is stretched.
                    let bits = if level == 0 { ((reach / (gap * 2.3)).round() as usize).clamp(1, 4) } else { 1 };
                    let v = reach / bits as f64;
                    for b in 0..bits {
                        let f = b as f64 / bits as f64;
                        let from = plus(at, plus(times(dir, reach * f), [0., 0., -falls * 0.5 * reach * f * f]));
                        let dir = way(plus(dir, [0., 0., -falls * 0.9 * f]));
                        let k = ((own * 64.) as usize + b) % 4;
                        // The old ones deep inside, those with young ends outside.
                        let tile = SHOOTS[if u + 0.3 * own < 0.45 { [0, 2, 3, 2][k] } else { [0, 1, 2, 1][k] }];
                        out.spray(from, dir, up, [v * 1.32, (v * 1.32 * SHOOT * 1.12).max(gap * 0.9)], [0.10 + 0.14 * hang * (1. - t), 0.30 + 0.35 * own], 1, tile, roll < 0., lit, [wind, (wind + 0.25).min(1.)], (0.55 * phase + 0.45 * own) as f32);
                        // The twigs that hang from it, older and darker, a hand or two long: no two from one height.
                        if level == 0 && t < 0.93 && (b + (own * 8.) as usize).is_multiple_of(2) {
                            let s = if ((own * 16.) as usize).is_multiple_of(2) { 1. } else { -1. };
                            let k = ((own * 32. + b as f64) * 0.618).fract();
                            let to = way(plus(plus(times(dir, 0.55 + 0.4 * k), times(outer(dir, up), s * (0.25 + 0.5 * roll.abs()))), [0., 0., -(0.55 + 0.75 * k)]));
                            let l = (v * 1.15).min(gap * 2.6) * (0.75 + 0.45 * k);
                            out.spray(plus(from, times(dir, v * 0.35)), to, way(plus(up, times(out_way, 0.8))), [l, l * SHOOT * 1.1], [0.12, 0.55], 1, SHOOTS[[0, 2, 3, 2][(k * 4.) as usize % 4]], s < 0., way(plus(lit, [0., 0., -0.6])), [wind * 0.8, (wind + 0.2).min(1.)], (0.45 * phase) as f32);
                        }
                    }
                }
            }
        }
        whorl += 1;
        z += high * (0.040 - 0.018 * t) * d.from(0.85, 1.15) * if level > 2 { 1.35 } else { 1. };
    }
    // Its leader: one upright shoot with needles all round it.
    if part == 1 {
        let l = high * 0.055;
        for i in 0..2 { out.spray(sway(high * 0.945), [0., 0., 1.], turned([1., 0., 0.], [0., 0., 1.], PI / 2. * i as f64), [l, l * SHOOT], [0., 0.25], 1, SHOOTS[1], i == 1, [0., 0., 1.], [0.6, 0.7], 0.9) }
    }
    let mut k = Skin::default();
    if part == 0 { bark(s, &all, foot, (0.55, &[]), 0., level, false, &mut k) }
    (k, out)
}

/// A palm: one stem, ringed where its old leaves were, and a head of fronds.
fn palm(s: &Tree, level: u8, part: u8) -> (Skin, Leaves) {
    let mut d = Dice::new(s.seed, 0xFA1);
    let foot = s.high * 0.024;
    let a = d.from(0., TAU);
    let bow = s.high * d.from(0.05, 0.16);
    let top = s.high * 0.80;
    let n = 40;
    let at = |t: f64| -> D3 { let b = bow * t * t; [a.cos() * b + s.lean[0] * t * t, a.sin() * b + s.lean[1] * t * t, top * t] };
    let mut out = Leaves::default();
    let mut k = Skin::default();
    if part == 0 {
        let stem = Limb { p: (0..=n).map(|i| at(i as f64 / n as f64)).collect(), r: (0..=n).map(|i| { let t = i as f64 / n as f64; foot * (0.62 + 0.38 * (1. - t).powi(2) + if i % 2 == 0 { 0.05 } else { 0. } + if t > 0.94 { 0.22 } else { 0. }) }).collect(), trunk: true };
        bark(s, &[stem], foot, (0.5, &[]), 0., level, false, &mut k);
        return (k, out);
    }
    let head = at(1.);
    let count = ((26. * s.leaves) as usize).clamp(3, 80);
    for i in 0..count {
        let t = i as f64 / count as f64;
        let a = i as f64 * 2.399_963 + d.from(-0.12, 0.12);
        // The young ones stand; the old ones hang.
        let rise = 1.25 - 1.75 * t + d.from(-0.1, 0.1);
        let l = s.wide / 2. * d.from(0.92, 1.1) * (1.05 - 0.25 * (1. - t));
        frond(&mut out, head, a, rise, l, 0.85 + 0.35 * t, [28, 16, 9, 6][level.min(3) as usize], 0.30, d.next(), 0);
    }
    (k, out)
}

/// A rib that rises and falls over, with narrow leaves down both its sides.
#[allow(clippy::too_many_arguments)]
pub fn frond(out: &mut Leaves, from: D3, a: f64, rise: f64, l: f64, falls: f64, n: usize, reach: f64, phase: f64, lace: usize) {
    // None hangs straight out: each turns a little aside on its way, and its own leaves are not all alike.
    let own = |k: f64| ((phase * 97.3 + k) * 0.618_034).fract() - 0.5;
    let turn = |t: f64| a + own(1.) * 0.9 * t * t;
    let sides: Vec<D3> = (0..=14).map(|i| { let a = turn(i as f64 / 14.); [-a.sin(), a.cos(), 0.] }).collect();
    let mut p = vec![from];
    let mut e = rise;
    let steps = 14;
    let mut ways_ = Vec::new();
    for i in 0..steps {
        let a = turn(i as f64 / steps as f64);
        let dir = [a.cos() * e.cos(), a.sin() * e.cos(), e.sin()];
        ways_.push(dir);
        p.push(plus(p[i], times(dir, l / steps as f64)));
        e -= falls * 2. / steps as f64 * (0.4 + 1.1 * i as f64 / steps as f64);
    }
    ways_.push(ways_[steps - 1]);
    let wind = |t: f64| 0.3 + 0.6 * t as f32;
    let was = out.k.tris.len();
    let r = l * 0.0085;
    let f: Vec<(D3, D3, D3)> = (0..=steps).step_by(2).map(|i| (p[i], sides[i], way(outer(ways_[i], sides[i])))).map(|(p, x, y)| (p, x, times(y, -1.))).collect();
    let f: Vec<(D3, D3, D3)> = f.into_iter().map(|(p, x, y)| (p, times(x, -1.), y)).collect();
    let m = f.len();
    crate::model::curve::bar(&mut out.k, &f, &(0..m).map(|i| r * (1.05 - i as f64 / m as f64)).collect::<Vec<_>>(), 3, &(0..m).map(|i| 0.5 + 0.001 * i as f32).collect::<Vec<_>>(), 0.49, false, false);
    for i in 0..m { let t = i as f64 / (m - 1) as f64; out.k.wind.extend([wind(t); 3]); out.ways.extend([small(way(plus([0., 0., 1.], times(ways_[i * 2], 0.3)))); 3]) }
    out.own.extend(std::iter::repeat_n(phase as f32, out.k.tris.len() - was));
    for i in 0..n {
        let t = 0.14 + 0.86 * (i as f64 + 0.5) / n as f64;
        let x = t * steps as f64;
        let k = (x as usize).min(steps - 1);
        let (at, along, side) = (between(p[k], p[k + 1], x - k as f64), ways_[k], sides[k]);
        let up = way(outer(along, side));
        let up = if up[2] < 0. { times(up, -1.) } else { up };
        // Longest a third of the way out.
        let long_ = l * reach * (0.35 + 0.65 * (PI * t.powf(0.75)).sin()) * (1. - 0.35 * t);
        let w = (l * 0.86 / n as f64) * 1.05;
        for sd in [1., -1.] {
            let (u, v) = (own(i as f64 * 2. + sd + 5.), own(i as f64 * 3.7 + sd * 2. + 9.));
            let long_ = long_ * (1. + 0.34 * u);
            let dir = way(plus(plus(times(along, 0.55 + 0.5 * t + 0.25 * v), times(side, sd)), times(up, 0.20 + 0.45 * u)));
            let lit = way(plus(plus(times(up, 1.), times(side, sd * 0.35)), [0., 0., 0.4]));
            // A fern's are leaves of leaves near by; a palm's are blades.
            let (wind, own) = ([wind(t), (wind(t) + 0.1).min(1.)], (phase * 0.8 + 0.2 * (v + 0.5)) as f32);
            if lace > 0 { super::leaf::pinna(out, at, dir, up, [long_ * 1.06, w * 0.64], ((lace as f64 * (0.35 + 0.65 * long_ / (l * reach))).round() as usize).max(3), lit, wind, own, u + 0.5) } else { out.leaf(at, dir, up, [long_, w], 0.38, false, lit, wind, own, true) }
        }
    }
}

/// Its wood (0) or its leaves (1).
pub fn tree(s: &Tree, part: u8, level: u8) -> Result<Mesh, String> {
    let (k, l) = match s.kind.as_str() {
        "spruce" => fir(s, level, part),
        "palm" => palm(s, level, part),
        _ => {
            let h = habit(s);
            let w = wood(s, &h);
            let mut k = Skin::default();
            let under = roots(s, &h);
            // Those that come out of the trunk itself: its foot runs out into each.
            let splay: Vec<f64> = under.iter().filter(|l| l.trunk).map(|l| l.p[0][1].atan2(l.p[0][0])).collect();
            let flare = (if s.kind == "bush" { 0. } else { 0.6 }, &splay[..]);
            // Asked for in few triangles, a third or so are its wood's.
            let most = s.tris.map(|n| (n as f64 * [1., 0.45, 0.18, 0.06][level.min(3) as usize]) as usize);
            let wood_most = most.map_or(usize::MAX, |n| if h.leaf == Leaf::None { n } else { n * 2 / 5 });
            if part == 2 {
                bark(s, &limbs(s, &h, &w), s.high * h.thick, flare, h.twist, level, true, &mut k);
                (k, Leaves::default())
            } else if part == 0 {
                let mut all = limbs(s, &h, &w);
                all.extend(under.into_iter().map(|l| Limb { trunk: false, ..l }));
                for level in level..level.max(3) + 1 {
                    k = Skin::default();
                    bark(s, &all, s.high * h.thick, flare, h.twist, level, false, &mut k);
                    if k.tris.len() <= wood_most { break }
                }
                (k, Leaves::default())
            } else {
                let mut l = leaves(s, &h, &w, level, (1., 1., false));
                let room = most.map_or(usize::MAX, |n| n * 3 / 5);
                if l.k.tris.len() > room && room > 0 {
                    // Plain ones first, and of these as many as there is room for, each so much larger that they hide as much.
                    l = leaves(s, &h, &w, level, (1., 1., true));
                    let mut share = 1.;
                    for _ in 0..4 {
                        if l.k.tris.len() <= room { break }
                        share *= room as f64 / l.k.tris.len() as f64 * 0.98;
                        l = leaves(s, &h, &w, level, (share, f64::powf(share, -0.45), true));
                    }
                }
                (k, l)
            }
        }
    };
    let m = if part != 1 { k.mesh() } else { l.mesh() };
    if m.faces() == 0 { return Err(format!("the {} came to nothing; give it another seed", s.kind)) }
    Ok(m)
}

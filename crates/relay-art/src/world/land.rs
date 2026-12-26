//! Land: raised by a map of uplift, cut by its own rivers (the stream-power law, solved downstream to
//! up, so valleys branch and all of it drains), its slopes let slide, from a coarse map to a fine one.
//! What comes out is a height for each place and where water runs, soil lies and rock is bare.

use crate::sculpt::grid::smoothstep;
use crate::sculpt::net::MARK;
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::math::{unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::cmp::Reverse;
use std::collections::BinaryHeap;
use std::sync::Arc;

pub const KINDS: [&str; 7] = ["mountains", "hills", "valley", "canyon", "island", "volcano", "dunes"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Land {
    /// Metres a side, and from its lowest to its highest place.
    pub size: f64,
    pub high: f64,
    pub kind: String,
    pub seed: u64,
    /// Heights a side.
    pub res: u32,
    /// How long water has run over it: 1 is its own way, 0 not at all.
    pub erode: f64,
    /// Where it is to be high, 0 to 1, so many a side: the maker's own plan in place of the seed's.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub plan: Option<(u32, Vec<f32>)>,
    /// Places made level to build on: x, y, how far round, and over how far it runs out.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub pads: Vec<[f64; 4]>,
    /// Streams, pools, a lake and paths, laid on it when it is done.
    #[serde(skip_serializing_if = "super::course::Marks::none")]
    pub marks: super::course::Marks,
    /// Triangles of its model, about.
    pub tris: u32,
}

/// `n` a side, row by row from the least x and y.
pub struct Map {
    pub n: usize,
    /// Metres from one to the next.
    pub step: f32,
    pub h: Vec<f32>,
    /// How much runs over a place, how much soil lies there and how bare its rock is, 0 to 1.
    pub flow: Vec<f32>,
    pub soil: Vec<f32>,
    pub rock: Vec<f32>,
    /// Where water stands or has just been, and where a path goes; none of either on land without them.
    pub wet: Vec<f32>,
    pub way: Vec<f32>,
    pub laid: super::course::Laid,
}

fn fbm(x: f32, y: f32, octaves: u32, seed: u32) -> f32 {
    let (mut s, mut by, mut f, mut all) = (0., 1., 1., 0.);
    for o in 0..octaves { s += by * noise::smooth([x * f, y * f, o as f32 * 3.7 + 0.31], seed.wrapping_add(o * 131), [0; 3]); all += by; by *= 0.5; f *= 2.03; }
    s / all * 1.5
}

/// Between what is around a place on a square map.
fn cubic(h: &[f32], n: usize, x: f32, y: f32) -> f32 {
    let (x, y) = (x.clamp(0., (n - 1) as f32), y.clamp(0., (n - 1) as f32));
    let (i, j) = ((x as usize).min(n - 2), (y as usize).min(n - 2));
    let (u, v) = (x - i as f32, y - j as f32);
    let at = |i: isize, j: isize| h[j.clamp(0, n as isize - 1) as usize * n + i.clamp(0, n as isize - 1) as usize];
    let w = |t: f32| [((-0.5 * t + 1.) * t - 0.5) * t, (1.5 * t - 2.5) * t * t + 1., ((-1.5 * t + 2.) * t + 0.5) * t, (0.5 * t - 0.5) * t * t];
    let (a, b) = (w(u), w(v));
    (0..4).map(|q| b[q] * (0..4).map(|p| a[p] * at(i as isize + p as isize - 1, j as isize + q as isize - 1)).sum::<f32>()).sum()
}

fn grown(h: &[f32], n: usize, to: usize) -> Vec<f32> {
    let k = (n - 1) as f32 / (to - 1) as f32;
    (0..to * to).into_par_iter().map(|o| cubic(h, n, (o % to) as f32 * k, (o / to) as f32 * k)).collect()
}

/// How a kind of land is made.
struct Way {
    /// How fast water cuts, against how fast it is raised.
    cut: f32,
    /// The steepest it stays, as rise over run.
    steep: f32,
    /// How soft its ground creeps, 0 to 1.
    creep: f32,
    /// Rounds on the coarse map.
    rounds: usize,
    /// It is raised while it is cut; or it stood high and water has only begun.
    rising: bool,
    /// How deep its slopes are gullied.
    gully: f32,
    /// How broken the rock of what is steep is.
    crag: f32,
}

/// Where it is raised, 0 to 1.
fn plan(l: &Land, u: f32, v: f32) -> f32 {
    let s = l.seed as u32 ^ (l.seed >> 32) as u32;
    let (x, y) = (u - 0.5, v - 0.5);
    let warp = |k: u32| fbm(u * 2.2, v * 2.2, 3, s ^ k) * 0.16;
    let (wx, wy) = (x + warp(5), y + warp(9));
    let edge = 1. - (x.abs().max(y.abs()) * 2.);
    if let Some((n, p)) = &l.plan { return cubic(p, *n as usize, u * (*n - 1) as f32, v * (*n - 1) as f32).clamp(0., 1.) }
    match l.kind.as_str() {
        "hills" => (0.55 + 0.6 * fbm(u * 2.6, v * 2.6, 3, s)).clamp(0.08, 1.),
        "valley" => {
            // High on both sides of a way that winds through.
            let mid = fbm(u * 1.6, 0.4, 2, s ^ 3) * 0.2;
            let off = ((y - mid).abs() * 2.6 - 0.10).max(0.);
            (off * off * (3. - 2. * off.min(1.)) * (0.75 + 0.5 * fbm(u * 3., v * 3., 3, s))).clamp(0.01, 1.)
        }
        "island" => {
            // Its shore runs in and out; round it the ground goes on down under the sea.
            let r = (wx * wx + wy * wy).sqrt() * 2.25 + fbm(u * 5., v * 5., 3, s ^ 21) * 0.16;
            let up = (1. - r).max(0.);
            (0.035 * (edge * 2.).clamp(0., 1.) + up.powf(1.15) * (1. + 0.6 * fbm(u * 3., v * 3., 3, s))).clamp(0., 1.)
        }
        "volcano" => {
            let r = (wx * 0.35 + x * 0.65).hypot(wy * 0.35 + y * 0.65) * 2.15;
            // Steeper the higher it is, and never quite level at its foot.
            (1. - r).max(0.).powf(2.1) * (1. + 0.16 * fbm(u * 6., v * 6., 3, s ^ 23)) + 0.02 * fbm(u * 4., v * 4., 3, s ^ 24)
        }
        "canyon" => 0.86 + 0.16 * fbm(u * 2.4, v * 2.4, 3, s),
        _ => {
            // A range: ridges of high ground, low at two of its sides.
            let ridge = 1. - fbm(u * 1.7 + warp(31), v * 1.7 + warp(33), 3, s).abs() * 1.7;
            ((0.30 + 0.85 * ridge.max(0.).powf(1.5)) * (edge * 3.6).clamp(0.18, 1.)).clamp(0.03, 1.)
        }
    }
}

fn way(l: &Land) -> Way {
    match l.kind.as_str() {
        "hills" => Way { cut: 0.7, steep: 0.55, creep: 0.5, rounds: 70, rising: true, gully: 0.05, crag: 0. },
        "valley" => Way { cut: 1., steep: 1.15, creep: 0.05, rounds: 90, rising: true, gully: 0.15, crag: 1. },
        "canyon" => Way { cut: 1.1, steep: 2.4, creep: 0.02, rounds: 40, rising: false, gully: 0.08, crag: 0. },
        "island" => Way { cut: 0.9, steep: 0.95, creep: 0.12, rounds: 90, rising: true, gully: 0.13, crag: 0.6 },
        "volcano" => Way { cut: 0.35, steep: 0.80, creep: 0.12, rounds: 10, rising: false, gully: 0.15, crag: 0.45 },
        _ => Way { cut: 1., steep: 1.25, creep: 0.03, rounds: 110, rising: true, gully: 0.17, crag: 1. },
    }
}

/// How water finds its way: the ground with its hollows filled, the places from low to high, and the
/// one each runs to (itself where it leaves).
struct Run {
    full: Vec<f32>,
    order: Vec<u32>,
    to: Vec<u32>,
}

const ROUND: [(isize, isize); 8] = [(1, 0), (0, 1), (-1, 0), (0, -1), (1, 1), (-1, 1), (-1, -1), (1, -1)];

fn runs(h: &[f32], n: usize, step: f32, out: &[bool]) -> Run {
    // Low to high from where water leaves, every hollow filled to its brim and a hair more (Barnes' flood).
    let low = h.iter().copied().fold(f32::MAX, f32::min);
    let key = |z: f32, i: u32| Reverse(((((z - low).max(0.) + 1.).to_bits() as u64) << 32) | i as u64);
    let hair = step * 1e-4;
    let mut full = vec![f32::MAX; h.len()];
    let mut order = Vec::with_capacity(h.len());
    let mut heap = BinaryHeap::with_capacity(n * 8);
    for (i, o) in out.iter().enumerate() { if *o { full[i] = h[i]; heap.push(key(h[i], i as u32)) } }
    while let Some(Reverse(k)) = heap.pop() {
        let i = k as u32 as usize;
        order.push(i as u32);
        let (x, y) = ((i % n) as isize, (i / n) as isize);
        for (dx, dy) in ROUND {
            let (a, b) = (x + dx, y + dy);
            if a < 0 || b < 0 || a >= n as isize || b >= n as isize { continue }
            let j = b as usize * n + a as usize;
            if full[j] < f32::MAX { continue }
            full[j] = h[j].max(full[i] + hair);
            heap.push(key(full[j], j as u32));
        }
    }
    let to: Vec<u32> = (0..h.len()).into_par_iter().map(|i| {
        if out[i] { return i as u32 }
        let (x, y) = ((i % n) as isize, (i / n) as isize);
        let (mut best, mut at) = (0f32, i as u32);
        for (k, (dx, dy)) in ROUND.iter().enumerate() {
            let (a, b) = (x + dx, y + dy);
            if a < 0 || b < 0 || a >= n as isize || b >= n as isize { continue }
            let j = b as usize * n + a as usize;
            // The numbers of the place keep even ground from draining in rows.
            let fall = (full[i] - full[j]) * if k < 4 { 1. } else { std::f32::consts::FRAC_1_SQRT_2 } * (0.94 + 0.12 * noise::unit(noise::hash(i as i32, k as i32, 5, 9)));
            if fall > best { (best, at) = (fall, j as u32) }
        }
        at
    }).collect();
    Run { full, order, to }
}

/// Where water goes from each place of a finished land.
pub fn drains(m: &Map) -> Vec<u32> {
    let n = m.n;
    let out: Vec<bool> = (0..n * n).map(|i| { let (x, y) = (i % n, i / n); x == 0 || y == 0 || x == n - 1 || y == n - 1 }).collect();
    runs(&m.h, n, m.step, &out).to
}

/// How much land drains through each place, in square metres.
fn drained(r: &Run, step: f32) -> Vec<f32> {
    let mut a = vec![step * step; r.to.len()];
    for i in r.order.iter().rev() { let t = r.to[*i as usize]; if t != *i { a[t as usize] += a[*i as usize] } }
    a
}

/// Slopes steeper than they can be let some of themselves down, some rounds of it. Says what came to rest where.
fn slide(h: &mut Vec<f32>, n: usize, step: f32, steep: impl Fn(usize) -> f32 + Sync, creep: f32, rounds: usize, laid: &mut [f32]) {
    let mut new = h.clone();
    for _ in 0..rounds {
        new.par_chunks_mut(n).zip(laid.par_chunks_mut(n)).enumerate().for_each(|(y, (row, laid))| {
            for x in 0..n {
                let i = y * n + x;
                let mut sum = 0.;
                for (k, (dx, dy)) in ROUND.iter().enumerate() {
                    let (a, b) = (x as isize + dx, y as isize + dy);
                    if a < 0 || b < 0 || a >= n as isize || b >= n as isize { continue }
                    let j = b as usize * n + a as usize;
                    let far = step * if k < 4 { 1. } else { std::f32::consts::SQRT_2 };
                    let d = h[j] - h[i];
                    let most = far * (steep(i) + steep(j)) * 0.5;
                    let over = (d.abs() - most).max(0.) * d.signum();
                    sum += (over * 0.11 + d * creep * 0.07) * if k < 4 { 1. } else { 0.7 };
                }
                row[x] = h[i] + sum;
                laid[x] += sum.max(0.);
            }
        });
        std::mem::swap(h, &mut new);
    }
}

/// Gullies down every slope: waves whose crests run downhill, each lot turned by the ones before it, so
/// that small ones branch off the large. `long` is how far from one to the next, in places of the map; `hard`: 0 round as in
/// earth, 1 as rock breaks, two flat sides that meet in an edge.
fn gullies(h: &mut [f32], n: usize, step: f32, long: f32, hard: f32, by: impl Fn(usize, f32) -> f32 + Sync, seed: u32) {
    let old = h.to_vec();
    let at = |x: isize, y: isize| old[y.clamp(0, n as isize - 1) as usize * n + x.clamp(0, n as isize - 1) as usize];
    h.par_iter_mut().enumerate().for_each(|(i, z)| {
        let (x, y) = ((i % n) as isize, (i / n) as isize);
        // The way down, as the ground at large has it.
        let r = (long * 0.35).max(1.) as isize;
        let g = [(at(x + r, y) - at(x - r, y)) / (2 * r) as f32 / step, (at(x, y + r) - at(x, y - r)) / (2 * r) as f32 / step];
        let slope = g[0].hypot(g[1]);
        let k = by(i, slope);
        if k <= 0. || slope < 1e-4 { return }
        let side = [-g[1] / slope, g[0] / slope];
        let p = [x as f32 / long, y as f32 / long];
        let c = [p[0].floor(), p[1].floor()];
        let (mut re, mut im) = (0f32, 0f32);
        for b in -1..=2 { for a in -1..=2 {
            let q = [c[0] + a as f32, c[1] + b as f32];
            let id = noise::hash(q[0] as i32, q[1] as i32, long as i32, seed);
            let o = [p[0] - q[0] - noise::unit(id) + 0.5, p[1] - q[1] - noise::unit(noise::hash(id as i32, 1, 2, seed)) + 0.5];
            let w = (1. - (o[0] * o[0] + o[1] * o[1]) / 2.4).max(0.).powi(2);
            let t = (o[0] * side[0] + o[1] * side[1]) * std::f32::consts::TAU + noise::unit(noise::hash(id as i32, 3, 4, seed)) * 2.;
            re += w * t.cos();
            im += w * t.sin();
        } }
        let l = re.hypot(im).max(0.25);
        // Sharp crests and round beds.
        let wave = re / l;
        let wave = wave + ((1. - wave.clamp(-1., 1.).acos() * std::f32::consts::FRAC_2_PI) - wave) * hard;
        *z += (wave * 0.5 - (1. - wave.abs()) * 0.25) * k * long * step;
    });
}

/// Ground in beds, hard and soft by turns: steps a canyon's sides fall in.
fn beds(z: f32, x: f32, y: f32, high: f32, seed: u32) -> f32 {
    let wave = fbm(x * 1.5, y * 1.5, 2, seed ^ 91) * 0.25;
    let t = (z / high * 6.5 + wave).max(0.);
    let (i, f) = (t.floor(), t - t.floor());
    let hard = 0.35 + 0.4 * noise::unit(noise::hash(i as i32, 3, 3, seed));
    // Up a cliff, then along a bench that rises a little.
    let g = if f < hard { f / hard * 0.24 } else { 0.24 + (f - hard) / (1. - hard) * 0.76 };
    let g = smoothstep(0., 1., g) * 0.55 + g * 0.45;
    (i + g - wave) / 6.5 * high
}

/// What is steep is rock, and rock does not lie even: buttresses with gullies between them, smaller ones on their sides, each
/// broken in flat faces along its joints, beds that stand as cliffs over ledges, and fans of rubble at the foot. Without it a
/// mountain is what sand would be, a heap as steep as it holds.
fn crags(h: &mut Vec<f32>, n: usize, step: f32, high: f32, much: f32, seed: u32) {
    let wide = (high * 0.16).clamp(step * 6., (n - 1) as f32 * step * 0.12);
    // How steep it is at large, for a gully's own sides count for nothing; and which way.
    let ways = |h: &[f32], r: usize| -> Vec<[f32; 2]> {
        (0..n * n).into_par_iter().map(|i| {
            let (x, y) = (i % n, i / n);
            let (a, b, c, d) = ((x + r).min(n - 1), x.saturating_sub(r), (y + r).min(n - 1), y.saturating_sub(r));
            [(h[y * n + a] - h[y * n + b]) / ((a - b) as f32 * step), (h[c * n + x] - h[d * n + x]) / ((c - d) as f32 * step)]
        }).collect()
    };
    let steep: Vec<f32> = ways(h, ((wide * 0.3 / step) as usize).clamp(1, 40)).into_par_iter().map(|g| smoothstep(0.42, 0.95, g[0].hypot(g[1]))).collect();
    let at = |i: usize| [(i % n) as f32 * step, (i / n) as f32 * step];
    let mut long = wide * 1.7;
    for (o, k) in [0.40f32, 0.22, 0.10].into_iter().enumerate() {
        if long < step * 4. { break }
        // Deep in one part of a wall and shallow in the next.
        let own = |i: usize| { let p = at(i); 0.55 + 0.9 * (0.5 + 0.7 * noise::smooth([p[0] / wide * 0.35, p[1] / wide * 0.35, 0.7 + o as f32], seed ^ 0x31, [0; 3])).clamp(0., 1.) };
        gullies(h, n, step, long / step, 0.85, |i, s| much * k * steep[i] * own(i) * s.min(1.), seed ^ 0x71 ^ (o as u32 * 977));
        long *= 0.42;
    }
    // Faces: what lies about one middle is one plane, leaned a little its own way, and a step where two meet that lie apart.
    let mut l = wide * 0.62;
    for (o, k) in [0.85f32, 0.8, 0.7].into_iter().enumerate() {
        if l < step * 3. { break }
        let old = h.clone();
        let way = ways(&old, ((l * 0.35 / step) as usize).max(1));
        let s = seed ^ 0xFACE ^ (o as u32 * 7919);
        h.par_iter_mut().enumerate().for_each(|(i, z)| {
            let m = steep[i];
            if m <= 0.02 { return }
            let p = at(i);
            // Its sides are cracks, never quite straight.
            let q = [p[0] / l + 0.16 * noise::smooth([p[0] / l * 1.9, p[1] / l * 1.9, 0.1], s, [0; 3]), p[1] / l + 0.16 * noise::smooth([p[0] / l * 1.9, p[1] / l * 1.9, 0.9], s, [0; 3])];
            let c = [q[0].floor() as i32, q[1].floor() as i32];
            // Farther down it than across it, as rock splits; the nearest and the next, with what lies between them drawn together.
            let g = way[i];
            let sl = g[0].hypot(g[1]).max(1e-4);
            let d = [g[0] / sl, g[1] / sl];
            let (mut sum, mut all) = (0f32, 0f32);
            let mut met = [(f32::MAX, 0f32); 9];
            let mut near = f32::MAX;
            for b in -1..=1 { for a in -1..=1 {
                let id = [c[0] + a, c[1] + b];
                let r = noise::hash(id[0], id[1], o as i32, s);
                let u = |k: i32| noise::unit(noise::hash(r as i32, k, 1, s));
                let mid = [id[0] as f32 + 0.5 + (u(1) - 0.5) * 0.9, id[1] as f32 + 0.5 + (u(2) - 0.5) * 0.9];
                let e = [q[0] - mid[0], q[1] - mid[1]];
                let (down, side) = (e[0] * d[0] + e[1] * d[1], e[1] * d[0] - e[0] * d[1]);
                let dist = (down * 0.72).hypot(side * 1.25);
                let j = (((mid[1] * l / step).round().max(0.) as usize).min(n - 1)) * n + ((mid[0] * l / step).round().max(0.) as usize).min(n - 1);
                let w = way[j];
                let flat = old[j] + (w[0] * (0.82 + 0.5 * u(3)) + (u(4) - 0.5) * 0.55 * sl) * (p[0] - (j % n) as f32 * step) + (w[1] * (0.82 + 0.5 * u(5)) + (u(6) - 0.5) * 0.55 * sl) * (p[1] - (j / n) as f32 * step);
                met[((b + 1) * 3 + a + 1) as usize] = (dist, flat);
                near = near.min(dist);
            } }
            let soft = (step * 0.9 / l).max(0.02);
            for (dist, flat) in met { let w = (-(dist - near) / soft).exp(); sum += flat * w; all += w }
            // No face stands so far off that it would be a wall of its own.
            let to = (sum / all - old[i]).clamp(-l * 0.6, l * 0.6);
            *z += to * k * m * much;
        });
        l *= 0.40;
    }
    // Beds, tilted a little, thick and thin: a cliff, then a ledge that catches snow and scree.
    let (tx, ty) = ((noise::unit(noise::hash(1, 2, 3, seed)) - 0.5) * 0.36, (noise::unit(noise::hash(4, 5, 6, seed)) - 0.5) * 0.36);
    for (k, (thick, by)) in [(high * 0.085, 0.95f32), (high * 0.030, 0.85)].into_iter().enumerate() {
        if thick < step * 1.5 { continue }
        h.par_iter_mut().enumerate().for_each(|(i, z)| {
            let m = steep[i];
            if m <= 0. { return }
            let p = at(i);
            let bent = thick * (1.1 * noise::smooth([p[0] / thick * 0.12, p[1] / thick * 0.12, 0.3], seed ^ 0x83 ^ k as u32, [0; 3]) + 0.35 * noise::smooth([p[0] / thick * 0.6, p[1] / thick * 0.6, 0.8], seed ^ 0x85, [0; 3]));
            let off = p[0] * tx + p[1] * ty + bent;
            let t = (*z + off) / thick;
            let (b, f) = (t.floor(), t - t.floor());
            let hard = 0.30 + 0.45 * noise::unit(noise::hash(b as i32, 9, k as i32, seed));
            let g = if f < hard { f / hard * 0.80 } else { 0.80 + (f - hard) / (1. - hard) * 0.20 };
            // Where it has fallen away there is no ledge.
            let whole = smoothstep(-0.35, 0.25, noise::smooth([p[0] / thick * 0.22, p[1] / thick * 0.22, b * 0.37], seed ^ 0x87, [0; 3]));
            *z += (g - f) * thick * by * much * m * whole;
        });
    }
    // What stands steeper than rock can comes down.
    slide(h, n, step, |_| 2.6, 0., 3, &mut vec![0.; n * n]);
}

/// A desert's ground: waves with a long side to the wind and a short steep one away from it.
fn dunes(l: &Land, n: usize) -> Vec<f32> {
    let s = l.seed as u32 ^ (l.seed >> 32) as u32;
    let long = 9.;
    (0..n * n).into_par_iter().map(|i| {
        let (u, v) = ((i % n) as f32 / (n - 1) as f32, (i / n) as f32 / (n - 1) as f32);
        let one = |k: f32, turn: f32, seed: u32| {
            let (sn, cs) = turn.sin_cos();
            let (a, b) = (u * cs + v * sn, v * cs - u * sn);
            // Crests wander, run out, and start again.
            let t = a * k + fbm(a * 2.4, b * 2.2, 3, seed) * 1.5;
            let f = t - t.floor();
            let c = 0.72;
            let up = if f < c { let x = f / c; x * x * (3. - 2. * x) * 0.92 + 0.08 * x } else { let x = (1. - f) / (1. - c); x * (0.86 + 0.14 * x) };
            up * (0.35 + 0.65 * (0.5 + fbm(a * 3. + t.floor() * 0.37, b * 2.6, 2, seed ^ 41)).clamp(0., 1.))
        };
        let big = one(long, 0.25, s);
        let small = one(long * 3.1, 0.6, s ^ 77);
        let ground = 0.5 + 0.5 * fbm(u * 1.4, v * 1.4, 2, s ^ 5);
        (big * 0.62 + small * 0.10 * (0.3 + big) + ground * 0.42) * l.high as f32
    }).collect()
}

/// The land as it was last raised: its model, its heights and what stands on it all ask for it.
pub fn map(l: &Land) -> Result<Arc<Map>, String> {
    static LAST: super::last::Last<Map> = super::last::Last::new(2);
    LAST.get(&Land { tris: 0, ..l.clone() }, || raise(l))
}

impl Map {
    /// How high it is at a place, x and y from its middle in metres.
    pub fn at(&self, x: f64, y: f64) -> f32 {
        let half = self.step * (self.n - 1) as f32 / 2.;
        cubic(&self.h, self.n, (x as f32 + half) / self.step, (y as f32 + half) / self.step)
    }
}

fn raise(l: &Land) -> Result<Map, String> {
    let res = l.res.clamp(33, 8193) as usize;
    // Halves again and again down to a map water can be run over a hundred times.
    let full = (res - 1).next_power_of_two() + 1;
    let mut n = full;
    while n > 129 { n = (n - 1) / 2 + 1 }
    let (size, high) = (l.size as f32, l.high as f32);
    let seed = l.seed as u32 ^ (l.seed >> 32) as u32;
    let w = way(l);
    let mut step = size / (n - 1) as f32;
    let mut soil: Vec<f32>;
    let mut h: Vec<f32>;
    const M: f32 = 0.45;
    if l.kind == "dunes" && l.plan.is_none() {
        n = full;
        step = size / (n - 1) as f32;
        h = dunes(l, n);
        soil = vec![0.; n * n];
        slide(&mut h, n, step, |_| 0.66, 0.0, 12, &mut soil);
        soil.iter_mut().for_each(|s| *s = 1.);
    } else {
        let base = |n: usize| -> Vec<f32> { (0..n * n).into_par_iter().map(|i| plan(l, (i % n) as f32 / (n - 1) as f32, (i / n) as f32 / (n - 1) as f32)).collect() };
        // Water leaves at the sides, but where they are high.
        let leaves = |n: usize| -> Vec<bool> {
            let rim: Vec<f32> = (0..n).flat_map(|i| [plan(l, i as f32 / (n - 1) as f32, 0.), plan(l, i as f32 / (n - 1) as f32, 1.), plan(l, 0., i as f32 / (n - 1) as f32), plan(l, 1., i as f32 / (n - 1) as f32)]).collect();
            let mut s = rim.clone();
            s.sort_unstable_by(f32::total_cmp);
            let share = match l.kind.as_str() { "valley" => 0.10, "canyon" => 0.05, "mountains" => 0.55, _ => 1. };
            let cut = s[((s.len() - 1) as f32 * share) as usize];
            (0..n * n).map(|i| { let (x, y) = (i % n, i / n); (x == 0 || y == 0 || x == n - 1 || y == n - 1) && plan(l, x as f32 / (n - 1) as f32, y as f32 / (n - 1) as f32) <= cut }).collect()
        };
        let mut up = base(n);
        let mut out = leaves(n);
        let rough = |i: usize, n: usize, k: u32| noise::smooth([(i % n) as f32 * 0.43, (i / n) as f32 * 0.43, 0.2], seed ^ k, [0; 3]);
        // So that a stream from across the map cuts ten times what one at its head does.
        let k = 0.16 * w.cut * (l.erode.clamp(0., 4.) as f32).max(1e-3);
        h = if w.rising && l.erode > 0. { (0..n * n).map(|i| 0.02 * size * 1e-3 * (1. + rough(i, n, 1))).collect() } else { up.iter().enumerate().map(|(i, u)| (u + 0.012 * rough(i, n, 1)) * high).collect() };
        let mut lift = if w.rising { size / n as f32 * 0.5 } else { 0. };
        let base_low = if w.rising { 0. } else { -0.02 * high };
        let rounds = if l.erode > 0. { w.rounds } else { 0 };
        let mut laid = vec![0f32; n * n];
        let deepen = |h: &mut Vec<f32>, n: usize, step: f32, up: &[f32], out: &[bool], lift: f32, laid: &mut [f32], keep: f32| {
            let r = runs(h, n, step, out);
            let a = drained(&r, step);
            for &i in &r.order {
                let i = i as usize;
                let t = r.to[i] as usize;
                if t == i { if !w.rising { h[i] = h[i].min(h[i] * 0.94 + base_low * 0.06) } continue }
                // A hollow fills with what is washed into it.
                let z = h[i] + (r.full[i] - h[i]) * 0.7 + lift * up[i];
                laid[i] += r.full[i] - h[i];
                let far = step * if i.abs_diff(t) == 1 || i.abs_diff(t) == n { 1. } else { std::f32::consts::SQRT_2 };
                // A canyon's hard beds hold water up.
                let hard = if l.kind == "canyon" { let b = (z / high * 7.).rem_euclid(1.); if b < 0.4 { 0.45 } else { 1.5 } } else { 1. };
                let f = k * hard * a[i].powf(M) / far * keep;
                h[i] = (z + f * h[t].min(z)) / (1. + f);
            }
        };
        for _ in 0..rounds {
            deepen(&mut h, n, step, &up, &out, lift, &mut laid, 1.);
            // What is raised is drawn up or down to its height below: so are its slopes.
            let k = if w.rising { h.iter().copied().fold(0f32, f32::max) / high } else { 1. };
            slide(&mut h, n, step, |_| w.steep * k.max(1e-4), w.creep, 1, &mut laid);
        }
        if w.rising && rounds > 0 {
            // As high as was asked; what raises it is as much more.
            let most = h.iter().copied().fold(0., f32::max).max(1e-6);
            h.iter_mut().for_each(|x| *x *= high / most);
            lift *= high / most;
        }
        laid.fill(0.);
        while n < full {
            let to = (n - 1) * 2 + 1;
            h = grown(&h, n, to);
            laid = grown(&laid, n, to);
            n = to;
            step = size / (n - 1) as f32;
            up = base(n);
            out = leaves(n);
            // Ground is as uneven as it is steep.
            let old = h.clone();
            h.par_iter_mut().enumerate().for_each(|(i, z)| {
                let (x, y) = (i % n, i / n);
                let s = (old[y * n + (x + 1).min(n - 1)] - old[y * n + x.saturating_sub(1)]).hypot(old[(y + 1).min(n - 1) * n + x] - old[y.saturating_sub(1) * n + x]) * 0.5;
                *z += rough(i, n, n as u32) * s * 0.30;
            });
            if l.erode > 0. {
                // Some ground holds steeper than the rest.
                let hold: Vec<f32> = (0..n * n).into_par_iter().map(|i| { let (u, v) = ((i % n) as f32 / (n - 1) as f32, (i / n) as f32 / (n - 1) as f32); w.steep * (0.95 + 0.5 * fbm(u * 9., v * 9., 3, seed ^ 47)).clamp(0.6, 1.5) }).collect();
                let deep = w.gully * (l.erode as f32).min(2.);
                let on = |_: usize, s: f32| deep * smoothstep(0.10, 0.8, s / w.steep.min(1.2)) * s.min(1.2);
                if n == 257 { gullies(&mut h, n, step, 22., 0., on, seed ^ 0x61) }
                gullies(&mut h, n, step, 11., 0., on, seed ^ 0x62 ^ n as u32);
                let (cut, let_) = if !w.rising && n > 257 { (0, 3) } else { match n { 0..=257 => (12, 2), 258..=513 => (5, 2), 514..=1025 => (2, 2), _ => (1, 3) } };
                // Each round stands for as long as ground of that height takes to come and go.
                for _ in 0..cut {
                    deepen(&mut h, n, step, &up, &out, lift * 0.5, &mut laid, 0.5);
                    slide(&mut h, n, step, |i| hold[i], w.creep.max(0.12), 1, &mut laid);
                }
                slide(&mut h, n, step, |i| hold[i], w.creep.max(0.25), let_, &mut laid);
            }
        }
        if w.crag > 0. && l.erode > 0. {
            crags(&mut h, n, step, high, w.crag, seed);
        }
        if l.kind == "canyon" {
            h.par_iter_mut().enumerate().for_each(|(i, z)| *z = beds(*z, (i % n) as f32 / n as f32, (i / n) as f32 / n as f32, high, seed));
            slide(&mut h, n, step, |_| 3., 0.05, 3, &mut laid);
        }
        if l.kind == "volcano" && l.plan.is_none() {
            // Its top fell in: a rim, broken lower at one side, and a floor.
            let (ci, r0) = ((n as f32 - 1.) / 2., 0.085);
            let top = h.iter().copied().fold(0., f32::max);
            h.par_iter_mut().enumerate().for_each(|(i, z)| {
                let (u, v) = (((i % n) as f32 - ci) / n as f32, ((i / n) as f32 - ci) / n as f32);
                let a = v.atan2(u);
                let r = u.hypot(v) / (r0 * (1. + 0.16 * fbm(a.cos() * 1.5, a.sin() * 1.5, 3, seed ^ 8)));
                let bowl = top * (0.60 + 0.30 * r * r + 0.05 * fbm(u * 60., v * 60., 3, seed ^ 4) + 0.04 * (a - 1.).cos());
                if r < 1.6 { *z = z.min(bowl) }
            });
            slide(&mut h, n, step, |_| 1.2, 0.1, 4, &mut laid);
        }
        soil = laid;
    }
    // Level places, with what they were run out into.
    for [x, y, r, run] in &l.pads {
        let (cx, cy) = ((x / l.size + 0.5) as f32 * (n - 1) as f32, (y / l.size + 0.5) as f32 * (n - 1) as f32);
        let (r, run) = (*r as f32 / step, (*run as f32 / step).max(1.));
        let to = cubic(&h, n, cx, cy);
        h.par_iter_mut().enumerate().for_each(|(i, z)| {
            let d = ((i % n) as f32 - cx).hypot((i / n) as f32 - cy);
            let t = 1. - smoothstep(r, r + run, d);
            *z += (to - *z) * t;
        });
    }
    let (lo, hi) = h.par_iter().map(|z| (*z, *z)).reduce(|| (f32::MAX, f32::MIN), |a, b| (a.0.min(b.0), a.1.max(b.1)));
    // From 0 at its lowest, as high as was asked.
    let k = if hi > lo { high / (hi - lo) } else { 1. };
    h.par_iter_mut().for_each(|z| *z = (*z - lo) * k);
    if n != res { h = grown(&h, n, res); soil = grown(&soil, n, res); n = res; step = size / (n - 1) as f32 }
    let mut whole = Map { n, step, h, flow: Vec::new(), soil: Vec::new(), rock: Vec::new(), wet: Vec::new(), way: Vec::new(), laid: Default::default() };
    if !l.marks.none() { super::course::lay(&mut whole, &l.marks, seed)? }
    let Map { mut h, wet, way, laid, .. } = whole;
    // What water is there, on the ground as it now lies.
    let out: Vec<bool> = (0..n * n).map(|i| { let (x, y) = (i % n, i / n); x == 0 || y == 0 || x == n - 1 || y == n - 1 }).collect();
    let r = runs(&h, n, step, &out);
    let a = drained(&r, step);
    // Water still finds its way off every ledge: what would hold a puddle is full of what came down.
    if w.crag > 0. && l.erode > 0. && l.marks.none() { h.copy_from_slice(&r.full) }
    let all = (size * size * 0.25).ln();
    let first = (step * step * 24.).ln();
    let flow: Vec<f32> = a.par_iter().map(|a| ((a.ln() - first) / (all - first)).clamp(0., 1.)).collect();
    let slope = |i: usize| { let (x, y) = (i % n, i / n); let (a, b) = ((x + 1).min(n - 1), x.saturating_sub(1)); let (c, d) = ((y + 1).min(n - 1), y.saturating_sub(1)); ((h[y * n + a] - h[y * n + b]) / ((a - b) as f32 * step)).hypot((h[c * n + x] - h[d * n + x]) / ((c - d) as f32 * step)) };
    let rock: Vec<f32> = (0..n * n).into_par_iter().map(|i| smoothstep(0.55, 0.95, slope(i) + 0.12 * noise::smooth([(i % n) as f32 * 0.11, (i / n) as f32 * 0.11, 0.6], seed ^ 61, [0; 3]))).collect();
    let deep = (high * 0.02).max(1e-6);
    let soil: Vec<f32> = soil.par_iter().zip(&rock).map(|(s, r)| (s / deep).clamp(0., 1.) * (1. - r)).collect();
    Ok(Map { n, step, h, flow, soil, rock, wet, way, laid })
}

/// Fewer places a side of the same land.
fn thinner(m: &Map, n: usize) -> Map {
    let g = |v: &[f32]| if v.is_empty() { Vec::new() } else { grown(v, m.n, n) };
    Map { n, step: m.step * (m.n - 1) as f32 / (n - 1) as f32, h: g(&m.h), flow: g(&m.flow), soil: g(&m.soil), rock: g(&m.rock), wet: g(&m.wet), way: g(&m.way), laid: m.laid.clone() }
}

/// Right triangles halved wherever the ground is farther from them than `most` (the map of errors from the
/// smallest up, so that no two that touch disagree): each three places of the map.
struct Halved { n: usize, off: Vec<f32> }

impl Halved {
    fn of(m: &Map) -> Halved {
        let n = m.n;
        let side = n - 1;
        let mut off = vec![0f32; n * n];
        // As far off in what is painted by as in height, each in its own measure.
        // A height is off by as far as the ground is aside, less the steeper it is; and where water runs or people go it is held closer, or the
        // ground between two far places would stand over the stream in it.
        // So are the banks, where an eye stands: with a corner every seven metres they were flat boards laid to the water.
        let bank: Vec<f32> = if m.wet.is_empty() { Vec::new() } else { super::course::off(&m.wet, n, m.step) };
        let held = |c: usize| {
            if !m.wet.is_empty() && m.wet[c] + m.way[c] > 0.01 { return 5. }
            if bank.get(c).is_some_and(|d| *d < 16.) { return 4. }
            let (x, y) = (c % n, c / n);
            let s = ((m.h[y * n + (x + 1).min(side)] - m.h[y * n + x.saturating_sub(1)]).powi(2) + (m.h[(y + 1).min(side) * n + x] - m.h[y.saturating_sub(1) * n + x]).powi(2)) / (4. * m.step * m.step);
            1. / (1. + s).sqrt()
        };
        let gap = |a: usize, b: usize, c: usize| ((m.h[a] + m.h[b]) / 2. - m.h[c]).abs() * held(c) + (((m.flow[a] + m.flow[b]) / 2. - m.flow[c]).abs() * 0.5 + ((m.rock[a] + m.rock[b]) / 2. - m.rock[c]).abs() * 0.35 + if m.wet.is_empty() { 0. } else { ((m.wet[a] + m.wet[b]) / 2. - m.wet[c]).abs() + ((m.way[a] + m.way[b]) / 2. - m.way[c]).abs() }) * m.step * 0.5;
        let all = side * side * 2 - 2;
        let parents = all - side * side;
        for i in (0..all).rev() {
            // Where the triangle of this number lies, from the whole square down.
            let mut id = i + 2;
            let (mut a, mut b, mut c) = if id & 1 == 1 { ([0, 0], [side, side], [side, 0]) } else { ([side, side], [0, 0], [0, side]) };
            let top = usize::BITS - 1 - id.leading_zeros();
            for k in 1..top { let _ = k; id >>= 1; let m = [(a[0] + b[0]) >> 1, (a[1] + b[1]) >> 1]; if id & 1 == 1 { (b, a) = (a, c) } else { (a, b) = (b, c) } c = m }
            let k = |p: [usize; 2]| p[1] * n + p[0];
            let mid = [(a[0] + b[0]) >> 1, (a[1] + b[1]) >> 1];
            let mut e = off[k(mid)].max(gap(k(a), k(b), k(mid)));
            if i < parents {
                for q in [a, b] { e = e.max(off[k([(q[0] + c[0]) >> 1, (q[1] + c[1]) >> 1])]) }
            }
            off[k(mid)] = e;
        }
        Halved { n, off }
    }

    fn cut(&self, most: f32, f: &mut dyn FnMut([[usize; 2]; 3])) {
        let s = self.n - 1;
        let mut todo = vec![[[0, 0], [s, s], [s, 0]], [[s, s], [0, 0], [0, s]]];
        while let Some([a, b, c]) = todo.pop() {
            let m = [(a[0] + b[0]) >> 1, (a[1] + b[1]) >> 1];
            if a[0].abs_diff(c[0]) + a[1].abs_diff(c[1]) > 1 && self.off[m[1] * self.n + m[0]] > most { todo.push([c, a, m]); todo.push([b, c, m]) } else { f([a, b, c]) }
        }
    }

    /// About so many triangles, no more.
    fn tris(&self, count: usize) -> Vec<[u32; 3]> {
        let (mut lo, mut hi) = (0f32, self.off.iter().copied().fold(0f32, f32::max));
        let many = |e: f32| { let mut c = 0; self.cut(e, &mut |_| c += 1); c };
        if many(0.) > count { for _ in 0..18 { let e = (lo + hi) / 2.; if many(e) > count { lo = e } else { hi = e } } } else { hi = 0. }
        let mut out = Vec::new();
        self.cut(hi, &mut |t| {
            let [a, b, c] = t.map(|p| (p[1] * self.n + p[0]) as u32);
            let up = (t[1][0] as i64 - t[0][0] as i64) * (t[2][1] as i64 - t[0][1] as i64) - (t[1][1] as i64 - t[0][1] as i64) * (t[2][0] as i64 - t[0][0] as i64);
            out.push(if up > 0 { [a, b, c] } else { [a, c, b] });
        });
        out
    }
}

/// How far out of its even face steep rock stands at a place, in metres: blocks, each its own way out and a little askew, down to
/// `least` metres wide, on beds that lie nearly level. By where it is in all three ways, so that a wall too steep for a map of
/// heights to say anything about is broken as rock is and does not hang in folds like cloth.
fn stands_out(p: V3, wide: f32, least: f32, tilt: [f32; 2], seed: u32) -> f32 {
    let mut sum = 0.;
    let mut l = wide;
    let mut o = 0;
    while l > least {
        let s = seed ^ 0xB10C ^ (o * 7919);
        let z = p[2] + p[0] * tilt[0] + p[1] * tilt[1];
        let w = |k: f32| 0.22 * noise::smooth([p[0] / l * 1.3, p[1] / l * 1.3, z / l * 1.3 + k], s, [0; 3]);
        // Taller than wide in one place, slabs in the next.
        let tall = 1.25 + 0.7 * noise::smooth([p[0] / l * 0.21, p[1] / l * 0.21, z / l * 0.21], s ^ 5, [0; 3]);
        let q = [p[0] / l + w(0.3), p[1] / l + w(5.1), z / (l * tall) + 0.5 * w(9.7)];
        let c = q.map(|x| x.floor() as i32);
        let (mut near, mut next, mut out) = (f32::MAX, f32::MAX, 0f32);
        for k in -1..=1 { for j in -1..=1 { for i in -1..=1 {
            let id = [c[0] + i, c[1] + j, c[2] + k];
            let h = noise::hash(id[0], id[1], id[2], s);
            let u = |b: u32| ((h >> b) & 1023) as f32 / 1023. - 0.5;
            let e: V3 = [q[0] - id[0] as f32 - 0.5 - u(0) * 0.8, q[1] - id[1] as f32 - 0.5 - u(10) * 0.8, q[2] - id[2] as f32 - 0.5 - u(20) * 0.5];
            // Squarer than round.
            let d = e.iter().map(|x| { let x = x * x; x * x }).sum::<f32>().sqrt().sqrt();
            if d < near {
                next = near;
                near = d;
                let t = noise::hash(h as i32, 3, 1, s);
                let v = |b: u32| ((t >> b) & 1023) as f32 / 1023. - 0.5;
                out = v(0) * 0.62 + (e[0] * v(10) + e[1] * v(20) + e[2] * -0.35) * 0.55;
            } else if d < next { next = d }
        } } }
        // A crack between two.
        let crack = 1. - smoothstep(0., 0.10, next - near);
        sum += (out - crack * 0.12) * l * 0.34;
        l *= 0.42;
        o += 1;
    }
    sum
}

/// One point of a land's model: where it is, which way rock stands out there and how much it may, and what the land has there (flow,
/// soil, rock, wet, way, high).
#[derive(Clone, Copy)]
struct Spot { p: V3, out: V3, much: f32, has: [f32; 6] }

impl Spot {
    fn between(a: &Spot, b: &Spot) -> Spot {
        let m = |x: V3, y: V3| -> V3 { std::array::from_fn(|k| (x[k] + y[k]) * 0.5) };
        Spot { p: m(a.p, b.p), out: m(a.out, b.out), much: (a.much + b.much) * 0.5, has: std::array::from_fn(|k| (a.has[k] + b.has[k]) * 0.5) }
    }
}

/// Splits what is longer than `most` metres where rock is steep, the longest side first, so that no triangle is a splinter. A map of heights
/// has a point for so many metres of ground, and on a wall hardly any.
fn finer(spots: &mut Vec<Spot>, tris: &mut Vec<[u32; 3]>, most: f32) {
    let long = |s: &[Spot], a: u32, b: u32| { let (a, b) = (s[a as usize].p, s[b as usize].p); (0..3).map(|k| (a[k] - b[k]).powi(2)).sum::<f32>() };
    let key = |a: u32, b: u32| if a < b { (a, b) } else { (b, a) };
    for _ in 0..7 {
        // Each triangle's longest side first of the three; of two as long the one both its triangles would name.
        let s = &*spots;
        tris.par_iter_mut().for_each(|t| {
            let l = |k: usize| { let (a, b) = (t[k], t[(k + 1) % 3]); (long(s, a, b), key(a, b)) };
            let k = (0..3).max_by(|a, b| l(*a).partial_cmp(&l(*b)).expect("numbers")).expect("three");
            t.rotate_left(k);
        });
        let mut mids: std::collections::HashMap<(u32, u32), u32> = std::collections::HashMap::new();
        for t in tris.iter() {
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                if long(s, a, b) > most * most && s[a as usize].much.max(s[b as usize].much) > 0.02 { mids.insert(key(a, b), 0); }
            }
        }
        if mids.is_empty() { break }
        // Where one side is split the longest is too.
        loop {
            let more: Vec<(u32, u32)> = tris.par_iter().filter(|t| !mids.contains_key(&key(t[0], t[1])) && (mids.contains_key(&key(t[1], t[2])) || mids.contains_key(&key(t[2], t[0])))).map(|t| key(t[0], t[1])).collect();
            if more.is_empty() { break }
            more.into_iter().for_each(|k| { mids.insert(k, 0); });
        }
        let mut all: Vec<(u32, u32)> = mids.keys().copied().collect();
        all.sort_unstable();
        for k in all { mids.insert(k, spots.len() as u32); let m = Spot::between(&spots[k.0 as usize], &spots[k.1 as usize]); spots.push(m) }
        let of = |a: u32, b: u32| mids.get(&key(a, b)).copied();
        *tris = tris.par_iter().flat_map_iter(|&[a, b, c]| {
            let Some(m) = of(a, b) else { return vec![[a, b, c]] };
            let mut out = Vec::with_capacity(4);
            match of(b, c) { Some(q) => out.extend([[m, b, q], [m, q, c]]), None => out.push([m, b, c]) }
            match of(c, a) { Some(q) => out.extend([[m, c, q], [m, q, a]]), None => out.push([m, c, a]) }
            out
        }).collect();
    }
}

/// As a model about its middle: many triangles where it is broken and few where it is even.
pub fn mesh(l: &Land, level: u8) -> Result<Mesh, String> {
    let whole = map(l)?;
    let less;
    let n = (whole.n - 1).next_power_of_two().min(1024) + 1;
    let m: &Map = if whole.n != n { less = thinner(&whole, n); &less } else { &whole };
    let half = l.size as f32 / 2.;
    let high = l.high as f32;
    let seed = l.seed as u32 ^ (l.seed >> 32) as u32;
    let crag = if l.erode > 0. { way(l).crag } else { 0. };
    let wide = (high * 0.10).max(m.step * 5.).min((m.step * 5.).max(46.));
    let reach = ((wide * 0.18 / m.step) as usize).clamp(2, 8);
    let count = (l.tris as usize >> (2 * level as usize)).max(200);
    let spot = |i: usize| -> Spot {
        let (x, y) = (i % n, i / n);
        let z = |x: usize, y: usize| m.h[y * n + x];
        let r = reach;
        let (a, b, c, d) = ((x + r).min(n - 1), x.saturating_sub(r), (y + r).min(n - 1), y.saturating_sub(r));
        let g = [(z(a, y) - z(b, y)) / ((a - b) as f32 * m.step), (z(x, c) - z(x, d)) / ((c - d) as f32 * m.step)];
        // Its sides stay where the land beside it goes on, and its water and its paths where they were laid.
        let rim = (x.min(y).min(n - 1 - x).min(n - 1 - y) as f32 / 4.).min(1.);
        let (wet, way) = if m.wet.is_empty() { (0., 0.) } else { (m.wet[i], m.way[i]) };
        let much = crag * smoothstep(0.62, 1.25, g[0].hypot(g[1])) * rim * (1. - 3. * (wet + way)).max(0.);
        Spot { p: [x as f32 * m.step - half, y as f32 * m.step - half, m.h[i]], out: unit([-g[0], -g[1], 0.7]), much, has: [m.flow[i], m.soil[i], m.rock[i], wet, way, m.h[i] / high.max(1e-6)] }
    };
    let used = |tris: Vec<[u32; 3]>| -> (Vec<Spot>, Vec<u32>, Vec<[u32; 3]>) {
        // The points that are used, each with what the whole land has there.
        let mut to = vec![u32::MAX; n * n];
        let mut from: Vec<u32> = Vec::new();
        let tris = tris.iter().map(|t| t.map(|v| { if to[v as usize] == u32::MAX { to[v as usize] = from.len() as u32; from.push(v) } to[v as usize] })).collect();
        (from.par_iter().map(|i| spot(*i as usize)).collect(), from, tris)
    };
    let cut = Halved::of(m);
    let (mut spots, mut from, mut tris) = used(cut.tris(if crag > 0. { count * 11 / 20 } else { count }));
    let area = |s: &[Spot], t: &[u32; 3]| { let [a, b, c] = t.map(|i| s[i as usize].p); let (e, f): (V3, V3) = (std::array::from_fn(|k| b[k] - a[k]), std::array::from_fn(|k| c[k] - a[k])); 0.5 * ((e[1] * f[2] - e[2] * f[1]).powi(2) + (e[2] * f[0] - e[0] * f[2]).powi(2) + (e[0] * f[1] - e[1] * f[0]).powi(2)).sqrt() };
    let steep: f32 = tris.par_iter().filter(|t| t.iter().any(|i| spots[*i as usize].much > 0.02)).map(|t| area(&spots, t)).sum();
    if steep > 0. {
        // As fine as what is left of its triangles goes.
        let mut most = (steep / (count as f32 * 0.55) / 0.30).sqrt();
        let (was, first) = (spots.clone(), tris.clone());
        loop {
            finer(&mut spots, &mut tris, most);
            if tris.len() <= count { break }
            (spots, tris) = (was.clone(), first.clone());
            most *= 1.12;
        }
        let u = |a: i32| (noise::unit(noise::hash(a, a + 1, a + 2, seed)) - 0.5) * 0.36;
        let tilt = [u(1), u(4)];
        spots.par_iter_mut().filter(|s| s.much > 0.).for_each(|s| {
            let out = stands_out(s.p, wide, most * 1.3, tilt, seed) * s.much;
            s.p = std::array::from_fn(|k| s.p[k] + s.out[k] * out);
        });
    } else if crag > 0. { (spots, from, tris) = used(cut.tris(count)) }
    let of = |k: usize, by: f32| Data::F32(Arc::new(spots.iter().map(|s| s.has[k].clamp(0., 1.) * by).collect()));
    // By the map where that is what it stands on, and by its own triangles where it is broken.
    let mut ways = vec![[0f32; 3]; spots.len()];
    for t in &tris {
        let [a, b, c] = t.map(|i| spots[i as usize].p);
        let (e, f): (V3, V3) = (std::array::from_fn(|k| b[k] - a[k]), std::array::from_fn(|k| c[k] - a[k]));
        let g = [e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]];
        for i in t { (0..3).for_each(|k| ways[*i as usize][k] += g[k]) }
    }
    ways.par_iter_mut().enumerate().for_each(|(i, w)| {
        let own = unit(*w);
        *w = if i < from.len() && spots[i].much < 0.5 {
            let (x, y) = (from[i] as usize % n, from[i] as usize / n);
            let z = |x: usize, y: usize| m.h[y.min(n - 1) * n + x.min(n - 1)];
            let map = unit([-(z(x + 1, y) - z(x.saturating_sub(1), y)), -(z(x, y + 1) - z(x, y.saturating_sub(1))), 2. * m.step]);
            unit(std::array::from_fn(|k| map[k] + (own[k] - map[k]) * spots[i].much * 2.))
        } else { own };
    });
    let mut o = Mesh::from_triangles(spots.iter().map(|s| s.p).collect(), &tris);
    let uv: Vec<[f32; 2]> = tris.iter().flatten().map(|v| { let p = spots[*v as usize].p; [p[0] + half, half - p[1]] }).collect();
    let f = o.faces();
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    o.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; f])));
    o.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![1.; f])));
    o.set_layer("normal", Domain::Point, Data::V3(Arc::new(ways)));
    for (k, name) in ["flow", "soil", "rock"].into_iter().enumerate() { o.set_layer(&format!("{MARK}{name}"), Domain::Point, of(k, 1.)) }
    if !m.wet.is_empty() {
        // Said in the colour of its points: B how wet, A how much of a path, halved so that a full A still says there is neither.
        o.set_layer(crate::finish::OWN[2], Domain::Point, of(3, 1.));
        o.set_layer(crate::model::WIND, Domain::Point, of(4, 0.5));
    }
    o.set_layer(&format!("{MARK}high"), Domain::Point, of(5, 1.));
    Ok(o)
}

/// One byte or two a place, as a grey picture whose top row is the farthest in y: Unreal's Y runs the other way.
fn gray(m: &Map, v: impl Fn(usize) -> f32 + Sync, deep: bool) -> Result<Vec<u8>, String> {
    let n = m.n;
    let rows = |i: usize| (n - 1 - i / n) * n + i % n;
    let data: Vec<u8> = if deep {
        (0..n * n).into_par_iter().flat_map_iter(|i| ((v(rows(i)).clamp(0., 1.) * 65535. + 0.5) as u16).to_be_bytes()).collect()
    } else {
        (0..n * n).into_par_iter().map(|i| (v(rows(i)).clamp(0., 1.) * 255. + 0.5) as u8).collect()
    };
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, n as u32, n as u32);
    e.set_color(png::ColorType::Grayscale);
    e.set_depth(if deep { png::BitDepth::Sixteen } else { png::BitDepth::Eight });
    e.set_compression(png::Compression::Fast);
    let mut w = e.write_header().map_err(|e| e.to_string())?;
    w.write_image_data(&data).map_err(|e| e.to_string())?;
    w.finish().map_err(|e| e.to_string())?;
    Ok(out)
}

/// A file's name and what is in it.
type Files = Vec<(String, Vec<u8>)>;

/// The land as an engine's own terrain takes it: heights in 16 bits, a mask for each kind of ground, and
/// the scale and place that make it as large as the recipe says.
pub fn written(name: &str, l: &Land) -> Result<(Files, serde_json::Value), String> {
    let m = map(l)?;
    let high = l.high as f32;
    // Grass where it is neither bare, nor scree, nor a stream's bed.
    let grass = |i: usize| (1. - m.rock[i]) * (1. - m.soil[i] * 0.7) * (1. - smoothstep(0.45, 0.75, m.flow[i]));
    let mut files = vec![(format!("{name}_Height.png"), gray(&m, |i| m.h[i] / high, true)?)];
    let mut masks = serde_json::Map::new();
    for (what, v) in [("Rock", &(|i: usize| m.rock[i]) as &(dyn Fn(usize) -> f32 + Sync)), ("Soil", &|i: usize| m.soil[i]), ("Flow", &|i: usize| m.flow[i]), ("Grass", &grass)] {
        let file = format!("{name}_{what}.png");
        files.push((file.clone(), gray(&m, v, false)?));
        masks.insert(what.into(), file.into());
    }
    let near = |x: f64| (x * 1e4).round() / 1e4;
    // Unreal's heights run over 512 m at a Z scale of 100, with the middle grey at the actor's own height.
    Ok((files, serde_json::json!({
        "landscape": name, "file": format!("{name}_Height.png"), "masks": masks, "res": m.n, "size_m": l.size, "height_m": l.high,
        "unreal": {"scale": [near(m.step as f64 * 100.), near(m.step as f64 * 100.), near(l.high / 512. * 100.)], "location": [near(-l.size * 50.), near(-l.size * 50.), near(l.high * 50.)]},
    })))
}

//! What a stuff's skin is like: how far each point goes in or out, by where it is and which way it
//! faces. Sizes are metres, and nothing here is finer than the net can hold.

use super::grid::smoothstep;
use super::net::{Net, Sharp};
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, dot, mul, unit, V3};

pub enum Stuff {
    /// Uneven: nothing is flat that was made by hand.
    Lumps { size: f32, deep: f32, seed: u32 },
    /// Strokes of a chisel, slanting over each flat side.
    Tooled { deep: f32, wide: f32, seed: u32 },
    Pits { size: f32, deep: f32, share: f32, seed: u32 },
    /// Eaten away in patches, their floors uneven: rust.
    Eaten { size: f32, deep: f32, share: f32, seed: u32 },
    Dents { size: f32, deep: f32, share: f32, seed: u32 },
    /// `grain`: along that axis; `ends`: more of them towards these two.
    Cracks { size: f32, deep: f32, share: f32, grain: Option<usize>, ends: Option<[f32; 2]>, seed: u32 },
    /// Wood's: what is hard in it stands out as it wears.
    Grain { deep: f32, axis: usize, seed: u32 },
    /// Bites out of sharp edges, and the edges a little blunt.
    Nicks { size: f32, deep: f32, soft: f32, seed: u32 },
    /// Rougher where it is broken.
    Raw { size: f32, deep: f32 },
}

fn n(p: V3, size: f32, seed: u32) -> f32 {
    noise::smooth(mul(p, 1. / size), seed, [0; 3])
}

/// Over itself, down to what the net can hold; about -1 to 1.
fn fbm(p: V3, size: f32, octaves: u32, seed: u32, cell: f32) -> f32 {
    let (mut s, mut all, mut by, mut size) = (0., 0., 1., size);
    for i in 0..octaves {
        if i > 0 && size < cell * 3. {
            break;
        }
        s += by * n(p, size, seed + i * 131);
        all += by;
        by *= 0.55;
        size *= 0.5;
    }
    s / all * 1.5
}

/// A place: where, which way it faces, and whether it is broken.
struct At {
    p: V3,
    n: V3,
    broken: f32,
}

/// A sharp edge near a place: how far, where on it, how sharp (0 to 1), and which way it points.
type Edge = (f32, V3, f32, V3);

/// Bites out of the edges near a place: which way and how far it goes with them, and how rubbed it is.
/// A point beside an edge goes with it: moved the way it faces alone, the edge would pass it by and fold.
fn nicks(near: &[Edge], p: V3, [size, deep, soft]: [f32; 3], seed: u32, cell: f32) -> (V3, f32) {
    let wide = (size * 0.55).max(cell * 3.);
    let mut each: Vec<(f32, f32, V3)> = Vec::with_capacity(near.len());
    let mut rub = 0f32;
    for (off, on, keen, way) in near {
        let by = (1. - off / (wide * 1.4)).max(0.);
        // By where on the edge it is, so that a bite goes through it from one side to the other.
        let hit = smoothstep(0.2, 0.42, n(*on, size * 0.55, seed) + 0.25 * n(*on, size * 3., seed + 4)) * keen;
        let wavy = 0.5 + 0.5 * fbm(p, size * 2.5, 2, seed + 1, cell);
        rub = rub.max(smoothstep(wide * (0.7 + 1.4 * wavy), wide * 0.25, *off) * smoothstep(-0.5, 0.4, fbm(p, size * 5., 3, seed + 2, cell))).max(hit * by);
        each.push((by, deep * hit + soft * by * (0.4 + 1.2 * wavy), *way));
    }
    // Edges that point the same way count once, and those of a thin side together.
    let back = each.iter().fold([0.; 3], |s, (by, deep, way)| {
        let like: f32 = each.iter().map(|(b, _, w)| b * dot(*way, *w).max(0.)).sum();
        if *by <= 0. { s } else { add(s, mul(*way, -deep * by * by / like.max(1e-6))) }
    });
    (back, rub.min(1.))
}

impl Stuff {
    /// Out by so much, how low it lies, and how rubbed it is.
    fn at(&self, a: &At, cell: f32) -> [f32; 3] {
        let (p, whole) = (a.p, 1. - a.broken);
        match *self {
            Stuff::Lumps { size, deep, seed } => [deep * (0.75 * fbm(p, size, 3, seed, cell) + 0.35 * fbm(p, size * 0.22, 3, seed + 7, cell)), 0., 0.],
            Stuff::Tooled { deep, wide, seed } => {
                let k = (0..3).max_by(|x, y| a.n[*x].abs().total_cmp(&a.n[*y].abs())).unwrap_or(2);
                let flat = smoothstep(0.93, 0.985, a.n[k].abs()) * whole;
                if flat <= 0. {
                    return [0.; 3];
                }
                let turn = 0.75 + 0.5 * noise::unit(noise::hash(k as i32, (a.n[k] > 0.) as i32, 3, seed));
                let (u, v) = (p[(k + 1) % 3], p[(k + 2) % 3]);
                let (across, along) = (u * turn.cos() + v * turn.sin(), v * turn.cos() - u * turn.sin());
                let x = across / wide + 0.5 * n(p, wide * 6., seed + 1) + 0.12 * n(p, wide * 1.3, seed + 2);
                let row = x.floor();
                let y = along / (wide * 5.5) + 7. * noise::unit(noise::hash(row as i32, 1, k as i32, seed)) + 0.25 * n(p, wide * 4., seed + 3);
                let blow = noise::unit(noise::hash(row as i32, y.floor() as i32, k as i32, seed + 4));
                // Each blow digs in and lifts out; its floor is round, its ridges sharp.
                let (f, g) = (x - row, y - y.floor());
                let dig = (4. * f * (1. - f)).powf(0.8) * smoothstep(0., 0.12, g) * smoothstep(1., 0.45, g) * (0.35 + 0.65 * blow);
                let left = smoothstep(-0.42, 0.2, fbm(p, wide * 16., 3, seed + 5, cell)) * flat;
                [-deep * dig * left, dig * left * 0.55, 0.]
            }
            Stuff::Pits { size, deep, share, seed } => {
                let near = smoothstep(-0.35, 0.35, n(p, size * 7., seed + 9));
                if near * share <= 0. {
                    return [0.; 3];
                }
                let bend = 0.16 * n(p, size * 0.42, seed + 3);
                let one = |size: f32, seed: u32| {
                    if size < cell * 3. {
                        return 0.;
                    }
                    let (d, _, id) = noise::cells(mul(p, 1. / size), seed, [0; 3]);
                    if noise::unit(id) > share * near { return 0. }
                    let r = 0.2 + 0.26 * noise::unit(id.wrapping_mul(0x9e37_79b9));
                    smoothstep(r, r * 0.25, d + bend) * (0.4 + 0.6 * r / 0.46)
                };
                let pit = one(size, seed).max(0.55 * one(size * 0.47, seed + 1));
                [-deep * pit, (pit * 1.3).min(1.), 0.]
            }
            Stuff::Eaten { size, deep, share, seed } => {
                // Ragged: its fine layers are nearly as strong as its large ones.
                let (mut s, mut all, mut by, mut w) = (0., 0., 1., size);
                for i in 0..6 {
                    if w < cell * 2.5 {
                        break;
                    }
                    s += by * n(p, w, seed + i * 131);
                    all += by * by;
                    by *= 0.8;
                    w *= 0.47;
                }
                let gone = smoothstep(0.52 - share * 0.8, 0.72 - share * 0.8, s / all.max(1e-6).sqrt() + 0.4 * n(p, size * 4., seed + 9));
                [-deep * gone * (0.7 + 0.5 * n(p, (size * 0.12).max(cell * 3.), seed + 5)), gone * 0.8, 0.]
            }
            Stuff::Dents { size, deep, share, seed } => {
                let (d, _, id) = noise::cells(mul(p, 1. / size), seed, [0; 3]);
                if noise::unit(id) > share {
                    return [0.; 3];
                }
                let r = 0.24 + 0.24 * noise::unit(id.wrapping_mul(0x9e37_79b9));
                let dent = smoothstep(r, 0., d + 0.05 * n(p, size * 0.4, seed + 2));
                [-deep * dent, dent * 0.25, 0.]
            }
            Stuff::Cracks { size, deep, share, grain, ends, seed } => {
                let mut q = p;
                if let Some(g) = grain {
                    q[g] *= 0.09;
                }
                // Bent far, then jagged.
                let by = if grain.is_some() { 0.09 } else { 0.17 };
                let bend = |k: u32| by * n(q, size * 0.6, seed + 20 + k) + by * 0.42 * n(q, size * 0.16, seed + 30 + k) + by * 0.2 * n(q, (size * 0.05).max(cell * 3.), seed + 40 + k);
                let w = add(mul(q, 1. / size), [bend(0), bend(1), bend(2)]);
                let (d, e, _) = noise::cells(w, seed, [0; 3]);
                let mut open = n(q, size * 1.15, seed + 50) * 0.9 + share - 0.5 + 0.1 * n(q, size * 0.3, seed + 51);
                if let (Some(g), Some([lo, hi])) = (grain, ends) {
                    let off = (p[g] - lo).min(hi - p[g]).max(0.) / (hi - lo).max(1e-6);
                    open += 0.45 * (1. - off * 5.).max(0.);
                    // Across its end only the few that run in from the sides.
                    open -= 0.25 * smoothstep(0.6, 0.9, a.n[g].abs());
                }
                let open = smoothstep(0., 0.32, open);
                if open <= 0. {
                    return [0.; 3];
                }
                let half = (deep * 0.42 * (0.35 + 0.65 * open)).max(cell * 1.25) / size;
                let line = (1. - (e - d) / (2. * half)).max(0.) * open;
                // Its lips are a little worn.
                let lip = smoothstep(6., 1., (e - d) / (2. * half)) * open;
                [-deep * line - deep * 0.09 * lip, (line * 1.8 + lip * 0.25).min(1.), 0.]
            }
            Stuff::Grain { deep, axis, seed } => {
                let end = smoothstep(0.5, 0.85, a.n[axis].abs());
                let mut q = p;
                q[axis] *= 0.045;
                // Rings cut lengthwise, and the fibres in them.
                let wave = add(q, [0.012 * n(q, 0.05, seed + 1), 0.012 * n(q, 0.05, seed + 2), 0.012 * n(q, 0.05, seed + 3)]);
                let ring = 1. - fbm(wave, (0.021f32).max(cell * 5.), 2, seed + 4, cell).abs() * 1.7;
                let fibre = fbm(q, (0.008f32).max(cell * 3.), 3, seed + 5, cell);
                let h = 0.75 * ring.max(-0.6) + 0.55 * fibre;
                [deep * h * (1. - 0.7 * end) - deep * 0.5, smoothstep(0.15, -0.75, h) * 0.6 * (1. - end), 0.]
            }
            Stuff::Nicks { .. } => [0.; 3],
            Stuff::Raw { size, deep } => [a.broken * deep * (0.7 * fbm(p, size, 4, 171, cell) + 0.5 * (1. - 2. * fbm(p, size * 2.2, 2, 172, cell).abs())), 0., 0.],
        }
    }
}

/// How far each point goes the way it faces, and first which way and how far with its edge; and its marks: low, and rubbed.
pub struct Moves {
    pub out: Vec<f32>,
    pub back: Option<Vec<V3>>,
    pub low: Vec<f32>,
    pub edge: Vec<f32>,
}

pub fn moves(net: &Net, ways: &[V3], stuff: &[Stuff], sharp: &[Sharp], cell: f32) -> Moves {
    let broken = net.mark("broken");
    let nick = stuff.iter().find_map(|s| match s { Stuff::Nicks { size, deep, soft, seed } => Some(([*size, *deep, *soft], *seed)), _ => None }).filter(|_| !sharp.is_empty());
    // Edges by which way they point: the nearest of each may move a place.
    let mut by: std::collections::BTreeMap<[i32; 3], Vec<&Sharp>> = Default::default();
    if nick.is_some() {
        sharp.iter().for_each(|s| by.entry(unit(add(s.n[0], s.n[1])).map(|x| (x * 1.4).round() as i32)).or_default().push(s));
    }
    let by: Vec<(Bvh, Vec<&Sharp>)> = by.into_values().map(|v| (Bvh::new(v.iter().map(|s| [s.ends[0], s.ends[1], s.ends[1]]).collect()), v)).collect();
    let reach = nick.map_or(0., |([size, ..], _)| (size * 0.55).max(cell * 3.) * 2.2);
    let all: Vec<([f32; 3], V3)> = (0..net.p.len()).into_par_iter().with_min_len(256).map(|v| {
        let p = net.p[v];
        let at = At { p, n: ways[v], broken: broken.map_or(0., |b| b[v]) };
        let mut s = stuff.iter().fold([0f32; 3], |s, x| { let g = x.at(&at, cell); [s[0] + g[0], s[1].max(g[1]), s[2].max(g[2])] });
        let mut back = [0f32; 3];
        if let Some((how, seed)) = nick {
            let near: Vec<Edge> = by.iter().filter_map(|(t, of)| t.nearest(p, reach).map(|(d, on, k)| { let n = of[k as usize].n; (d, on, ((1. - dot(n[0], n[1])) * 1.1).clamp(0., 1.), unit(add(n[0], n[1]))) })).collect();
            if !near.is_empty() {
                let (b, rub) = nicks(&near, p, how, seed, cell);
                (back, s[2]) = (b, s[2].max(rub));
            }
        }
        (s, back)
    }).collect();
    let row = |k: usize| all.iter().map(|x| x.0[k]).collect::<Vec<f32>>();
    Moves { out: row(0), back: nick.is_some().then(|| all.iter().map(|x| x.1).collect()), low: row(1), edge: row(2) }
}

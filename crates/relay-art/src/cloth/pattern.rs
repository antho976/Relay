//! Cloth before it falls: pieces cut from a flat pattern, whose lengths are what the cloth keeps
//! and whose places in metres are its UVs, laid out in space where the fall starts.

use super::solve::*;
use crate::recipe::Fabric;
use std::collections::HashMap;

/// Cut and laid, not yet a body: triangles, and where each corner is on the flat cloth.
#[derive(Default, Clone)]
pub struct Pattern {
    pub at: Vec<V>,
    pub tris: Vec<[u32; 3]>,
    pub flat: Vec<[[f64; 2]; 3]>,
    /// Each triangle's side lengths (ab, bc, ca) when they are not the flat's.
    pub sides: Option<Vec<[f64; 3]>>,
    pub held: Vec<u32>,
    pub air: Option<f64>,
    /// Threads run along the flat's axes, so it gives on the slant.
    pub woven: bool,
    /// Lines of points a trim can follow, each with whether it closes.
    pub lines: Vec<(&'static str, Vec<u32>, bool)>,
    /// Extra length across chosen lines, a share: `seam` puckers a cushion's edge.
    pub drawn: Vec<([u32; 2], f64)>,
    /// The points of a garment's sleeves.
    pub arms: Vec<u32>,
    /// Where a garment is cut longer than it lies.
    pub slack: Option<std::sync::Arc<super::slack::Slack>>,
    /// What folded cloth goes along with as it moves.
    pub ride: Option<std::sync::Arc<super::sew::Ride>>,
    /// The middle of each pressed pleat's own face at the hem, on the flat cloth.
    pub faces: Vec<[f64; 2]>,
}

fn side(a: [f64; 2], b: [f64; 2]) -> f64 {
    ((a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2)).sqrt()
}

/// The triangles along an edge: which, and which of its sides.
type Sides = Vec<(usize, usize)>;

impl Pattern {
    pub fn sides(&self, t: usize) -> [f64; 3] {
        match &self.sides {
            Some(s) => s[t],
            None => { let f = self.flat[t]; [side(f[0], f[1]), side(f[1], f[2]), side(f[2], f[0])] }
        }
    }

    /// The cloth as the solver takes it. `extra`: how much heavier the border is.
    pub fn body(&self, f: &Fabric, step: f64, extra: f64) -> Body {
        let n = self.at.len();
        // Cloth cut to a body bends sharper than one thread by itself: it was worn before.
        let stiff = if self.slack.as_ref().is_some_and(|s| s.cut()) { 0.6 } else { 1. };
        let mut mass = vec![0f64; n];
        // Each edge with its triangles: which, and the corner across.
        let mut index: HashMap<[u32; 2], u32> = HashMap::with_capacity(self.tris.len() * 3 / 2);
        let mut edges: Vec<([u32; 2], Sides)> = Vec::with_capacity(self.tris.len() * 3 / 2);
        for (t, v) in self.tris.iter().enumerate() {
            let [a, b, c] = self.sides(t);
            let s = (a + b + c) / 2.;
            let area = (s * (s - a) * (s - b) * (s - c)).max(0.).sqrt();
            v.iter().for_each(|v| mass[*v as usize] += area / 3. * f.weight);
            for k in 0..3 {
                let e = [v[k].min(v[(k + 1) % 3]), v[k].max(v[(k + 1) % 3])];
                let i = *index.entry(e).or_insert_with(|| { edges.push((e, Vec::with_capacity(2))); edges.len() as u32 - 1 });
                edges[i as usize].1.push((t, k));
            }
        }
        let drawn: HashMap<[u32; 2], f64> = self.drawn.iter().map(|(e, k)| ([e[0].min(e[1]), e[0].max(e[1])], *k)).collect();
        let mut ties = Vec::with_capacity(edges.len());
        let mut bends = Vec::with_capacity(edges.len());
        for (e, of) in &edges {
            let mut rest = of.iter().map(|(t, k)| self.sides(*t)[*k]).sum::<f64>() / of.len() as f64;
            // Along the threads as stiff as they are; on the slant they only turn on each other.
            let k = if self.woven {
                let (t, k) = of[0];
                let (p, q) = (self.flat[t][k], self.flat[t][(k + 1) % 3]);
                let l = side(p, q).max(1e-12);
                let (x, y) = ((q[0] - p[0]) / l, (q[1] - p[1]) / l);
                let straight = (x * x - y * y).powi(2);
                f.stretch * straight + f.shear * (1. - straight)
            } else {
                f.stretch * 0.5
            };
            rest *= drawn.get(e).copied().unwrap_or(1.);
            if of.len() == 1 && extra > 0. {
                e.iter().for_each(|v| mass[*v as usize] += rest * 0.5 * step * f.weight * extra);
            }
            ties.push(Tie { v: *e, rest, k });
            if let [(t, k), (u, j)] = of[..] {
                let (s, r) = (self.sides(t), self.sides(u));
                let area = |s: [f64; 3]| { let p = (s[0] + s[1] + s[2]) / 2.; (p * (p - s[0]) * (p - s[1]) * (p - s[2])).max(1e-16).sqrt() };
                let (a0, a1) = (area(s), area(r));
                // In each triangle the edge runs from its first point to the next.
                let (x0, x1) = (self.tris[t][k], self.tris[t][(k + 1) % 3]);
                let (o0, o1) = (self.tris[t][(k + 2) % 3], self.tris[u][(j + 2) % 3]);
                let ends = |s: [f64; 3], k: usize, area: f64| { let (e, b, c) = (s[k], s[(k + 1) % 3], s[(k + 2) % 3]); [(e * e + c * c - b * b) / (4. * area), (e * e + b * b - c * c) / (4. * area)] };
                let (c, mut d) = (ends(s, k, a0), ends(r, j, a1));
                if self.tris[u][j] != x0 {
                    d.swap(0, 1);
                }
                bends.push(Bend { v: [x0, x1, o0, o1], w: [c[1] + d[1], c[0] + d[0], -c[0] - c[1], -d[0] - d[1]], k: 3. * f.bend * stiff / (a0 + a1) });
            }
        }
        let mut held = vec![false; n];
        self.held.iter().for_each(|v| held[*v as usize] = true);
        mass.iter_mut().for_each(|m| *m = m.max(1e-9));
        let mut tethers = Vec::new();
        if self.sides.is_none() && self.air.is_none() && !self.held.is_empty() {
            let mut flat = vec![[0f64; 2]; n];
            self.tris.iter().zip(&self.flat).for_each(|(t, f)| (0..3).for_each(|k| flat[t[k] as usize] = f[k]));
            // Held further apart than it was cut, all of it gives that much. Tethers as long as it was cut would leave the whole of the pull to one row half way.
            let some: Vec<usize> = self.held.iter().step_by(self.held.len().div_ceil(160)).chain(self.held.last()).map(|h| *h as usize).collect();
            let far = some.iter().enumerate().flat_map(|(i, a)| some[i + 1..].iter().map(move |b| (*a, *b))).filter_map(|(a, b)| {
                let d = side(flat[a], flat[b]);
                (d > step * 4.).then(|| len(sub(self.at[a], self.at[b])) / d)
            }).fold(1f64, f64::max);
            for v in (0..n).filter(|v| !held[*v]) {
                if let Some((h, d)) = self.held.iter().map(|h| (*h, side(flat[v], flat[*h as usize]))).min_by(|a, b| a.1.total_cmp(&b.1)) {
                    tethers.push((v as u32, h, d * 1.004 * far));
                }
            }
        }
        let pull = self.slack.as_ref().map(|s| { let mut arm = vec![false; n]; self.arms.iter().for_each(|v| arm[*v as usize] = true); self.at.iter().zip(arm).map(|(p, a)| s.pull(*p, a)).collect() }).unwrap_or_default();
        Body { at: self.at.clone(), tris: self.tris.clone(), ties, bends, mass, held, seams: Vec::new(), air: self.air, tethers, pull, step }
    }

    /// Thrown down, not laid: waves over the flat cloth and places where it is pushed together, that
    /// fall into wrinkles. 1 is as untidy as a blanket pulled up in a hurry.
    pub fn rumple(&mut self, by: f64, seed: u64) {
        let r = |i: u32, k: u32| crate::shapes::part_random("rumple", (seed as u32) << 6 | i, k);
        let (lo, hi) = self.at.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        let size = (hi[0] - lo[0]).max(hi[1] - lo[1]);
        struct Wave { way: [f64; 2], from: f64, high: f64 }
        let wave = |i: u32, long: f64, high: f64| {
            let a = r(i, 0) * std::f64::consts::TAU;
            let k = std::f64::consts::TAU / (long * (0.7 + 0.6 * r(i, 1)));
            Wave { way: [a.cos() * k, a.sin() * k], from: r(i, 2) * std::f64::consts::TAU, high: high * (0.6 + 0.8 * r(i, 3)) }
        };
        // Folds of a hand's width and more, and slower pushes along the cloth.
        let folds: Vec<Wave> = (0..9).map(|i| { let long = (size * 0.16).max(0.12) * (1. + i as f64 * 0.22); wave(i, long, 0.028 * long * by) }).collect();
        let pushes: Vec<Wave> = (9..15).map(|i| { let long = size * 0.7; wave(i, long, 0.012 * long * by) }).collect();
        let sum = |w: &[Wave], x: f64, y: f64| w.iter().map(|w| w.high * (w.way[0] * x + w.way[1] * y + w.from).sin()).sum::<f64>();
        // What the waves use up of its length.
        let steep: f64 = folds.iter().map(|w| w.high * w.high * (w.way[0] * w.way[0] + w.way[1] * w.way[1]) / 2.).sum();
        let less = 1. - steep / 4.;
        for p in &mut self.at {
            let (x, y) = (p[0], p[1]);
            *p = [x * less + sum(&pushes[..3], x, y), y * less + sum(&pushes[3..], x, y), p[2] + sum(&folds, x, y)];
        }
        let low = self.at.iter().map(|p| p[2]).fold(f64::MAX, f64::min);
        self.at.iter_mut().for_each(|p| p[2] -= low);
    }

    /// Unmoved by a hair, a sheet that falls flat stays flat: real cloth never lies quite even.
    pub fn uneven(&mut self, by: f64) {
        let held: std::collections::HashSet<u32> = self.held.iter().copied().collect();
        for (i, p) in self.at.iter_mut().enumerate() {
            if !held.contains(&(i as u32)) {
                let r = |k: u64| { let mut z = (i as u64 * 3 + k).wrapping_mul(0x9E37_79B9_7F4A_7C15); z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9); z ^= z >> 27; (z >> 11) as f64 / (1u64 << 53) as f64 - 0.5 };
                *p = add(*p, [r(0) * by, r(1) * by, r(2) * by]);
            }
        }
    }
}

/// A grid w by h with its corner at (0, 0); points in rows. The slants alternate.
pub fn rect(w: f64, h: f64, step: f64) -> (Pattern, [usize; 2]) {
    let (nx, ny) = (((w / step).round() as usize).max(2), ((h / step).round() as usize).max(2));
    let mut p = Pattern { woven: true, ..Default::default() };
    let at = |i: usize, j: usize| [w * i as f64 / nx as f64, h * j as f64 / ny as f64];
    let v = |i: usize, j: usize| (j * (nx + 1) + i) as u32;
    for j in 0..=ny {
        for i in 0..=nx {
            let [x, y] = at(i, j);
            p.at.push([x, y, 0.]);
        }
    }
    for j in 0..ny {
        for i in 0..nx {
            let q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)];
            let cut: [[usize; 3]; 2] = if (i + j) % 2 == 0 { [[0, 1, 2], [0, 2, 3]] } else { [[0, 1, 3], [1, 2, 3]] };
            for c in cut {
                p.tris.push(c.map(|k| v(q[k].0, q[k].1)));
                p.flat.push(c.map(|k| at(q[k].0, q[k].1)));
            }
        }
    }
    let row = |j: usize| (0..=nx).map(|i| v(i, j)).collect::<Vec<_>>();
    let col = |i: usize| (0..=ny).map(|j| v(i, j)).collect::<Vec<_>>();
    p.lines = vec![("bottom", row(0), false), ("right", col(nx), false), ("top", row(ny), false), ("left", col(0), false)];
    (p, [nx, ny])
}

/// A loop walked in even steps, its sharp corners kept.
fn walked(o: &[[f64; 2]], step: f64) -> Vec<[f64; 2]> {
    let n = o.len();
    let turn = |i: usize| {
        let (a, b, c) = (o[(i + n - 1) % n], o[i], o[(i + 1) % n]);
        let (p, q) = ([b[0] - a[0], b[1] - a[1]], [c[0] - b[0], c[1] - b[1]]);
        (p[0] * q[1] - p[1] * q[0]).atan2(p[0] * q[0] + p[1] * q[1]).abs()
    };
    let mut keep: Vec<usize> = (0..n).filter(|&i| turn(i) > 0.6).collect();
    if keep.is_empty() {
        keep.push(0);
    }
    let mut out = Vec::new();
    for (k, &from) in keep.iter().enumerate() {
        let to = keep[(k + 1) % keep.len()];
        let mut line = vec![o[from]];
        let mut i = from;
        loop {
            i = (i + 1) % n;
            line.push(o[i]);
            if i == to {
                break;
            }
        }
        let long: f64 = line.windows(2).map(|w| side(w[0], w[1])).sum();
        let m = ((long / step).round() as usize).max(1);
        for s in 0..m {
            let mut d = long * s as f64 / m as f64;
            for w in line.windows(2) {
                let l = side(w[0], w[1]);
                if d <= l || l == 0. {
                    let t = if l > 0. { d / l } else { 0. };
                    out.push([w[0][0] + (w[1][0] - w[0][0]) * t, w[0][1] + (w[1][1] - w[0][1]) * t]);
                    break;
                }
                d -= l;
            }
        }
    }
    out
}

fn within(p: [f64; 2], loops: &[Vec<[f64; 2]>]) -> bool {
    let mut odd = false;
    for l in loops {
        for i in 0..l.len() {
            let (a, b) = (l[i], l[(i + 1) % l.len()]);
            if (a[1] > p[1]) != (b[1] > p[1]) && p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0] {
                odd = !odd;
            }
        }
    }
    odd
}

/// Any outline with holes, points about `step` apart. The first `n` points are the outline's.
pub fn outline(outer: &[[f64; 2]], holes: &[Vec<[f64; 2]>], step: f64) -> Result<(Pattern, usize), String> {
    let mut loops = vec![walked(outer, step)];
    loops.extend(holes.iter().map(|h| walked(h, step)));
    let area: f64 = (0..loops[0].len()).map(|i| { let (a, b) = (loops[0][i], loops[0][(i + 1) % loops[0].len()]); a[0] * b[1] - b[0] * a[1] }).sum();
    if area < 0. {
        loops[0].reverse();
    }
    let mut pts: Vec<[f64; 2]> = loops.concat();
    let rim = pts.len();
    let (lo, hi) = pts.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    let far = |p: [f64; 2]| loops.iter().flat_map(|l| (0..l.len()).map(move |i| (l[i], l[(i + 1) % l.len()]))).map(|(a, b)| {
        let d = [b[0] - a[0], b[1] - a[1]];
        let t = (((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-18)).clamp(0., 1.);
        side(p, [a[0] + d[0] * t, a[1] + d[1] * t])
    }).fold(f64::MAX, f64::min);
    let (nx, ny) = (((hi[0] - lo[0]) / step).round().max(1.) as usize, ((hi[1] - lo[1]) / step).round().max(1.) as usize);
    for j in 1..ny {
        for i in 1..nx {
            // Off the grid by a little, so no way of cutting the squares is favoured.
            let r = |s: f64| { let z = ((i * 127 + j * 311) as f64 * s).sin() * 43758.5453; (z - z.floor() - 0.5) * step * 0.12 };
            let p = [lo[0] + (hi[0] - lo[0]) * i as f64 / nx as f64 + r(12.9898), lo[1] + (hi[1] - lo[1]) * j as f64 / ny as f64 + r(78.233)];
            if within(p, &loops) && far(p) > step * 0.6 {
                pts.push(p);
            }
        }
    }
    let d = delaunator::triangulate(&pts.iter().map(|p| delaunator::Point { x: p[0], y: p[1] }).collect::<Vec<_>>());
    let mut p = Pattern { woven: true, ..Default::default() };
    for t in d.triangles.as_chunks::<3>().0 {
        let mut t = t.map(|v| v as u32);
        let c = t.map(|v| pts[v as usize]);
        let two = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[1][1] - c[0][1]) * (c[2][0] - c[0][0]);
        if two.abs() < step * step * 1e-3 || !within([(c[0][0] + c[1][0] + c[2][0]) / 3., (c[0][1] + c[1][1] + c[2][1]) / 3.], &loops) {
            continue;
        }
        if two < 0. {
            t.swap(1, 2);
        }
        p.tris.push(t);
        p.flat.push(t.map(|v| pts[v as usize]));
    }
    if p.tris.is_empty() {
        return Err(format!("the outline is too small for a step of {step} m"));
    }
    p.at = pts.iter().map(|q| [q[0], q[1], 0.]).collect();
    let n = loops[0].len();
    p.lines.push(("hem", (0..n as u32).collect(), true));
    let mut from = n;
    for l in &loops[1..] {
        p.lines.push(("hole", (from as u32..(from + l.len()) as u32).collect(), true));
        from += l.len();
    }
    debug_assert_eq!(from, rim);
    Ok((p, n))
}

/// Two sheets sewn all round, lying flat on each other round the origin.
pub fn pillow(w: f64, h: f64, step: f64, fill: f64, pucker: f64) -> Pattern {
    let (one, [nx, ny]) = rect(w, h, step);
    let n = one.at.len() as u32;
    let rim = |v: u32| { let (i, j) = (v as usize % (nx + 1), v as usize / (nx + 1)); i == 0 || j == 0 || i == nx || j == ny };
    let mut to = vec![0u32; n as usize];
    let mut p = Pattern { woven: true, ..Default::default() };
    let high = step * 0.35;
    for v in 0..n {
        let [x, y, _] = one.at[v as usize];
        p.at.push([x - w / 2., y - h / 2., if rim(v) { 0. } else { high }]);
    }
    for v in 0..n {
        to[v as usize] = if rim(v) { v } else { p.at.push([one.at[v as usize][0] - w / 2., one.at[v as usize][1] - h / 2., -high]); p.at.len() as u32 - 1 };
    }
    p.tris = one.tris.clone();
    p.flat = one.flat.clone();
    for (t, f) in one.tris.iter().zip(&one.flat) {
        p.tris.push([t[0], t[2], t[1]].map(|v| to[v as usize]));
        p.flat.push([f[0], f[2], f[1]].map(|q| [q[0] + w + 0.03, q[1]]));
    }
    let l = |k: usize| one.lines[k].1.clone();
    let (mut bottom, mut right, mut top, mut left) = (l(0), l(1), l(2), l(3));
    top.reverse();
    left.reverse();
    [&mut bottom, &mut right, &mut top, &mut left].into_iter().for_each(|x| { x.pop(); });
    let seam = [bottom, right, top, left].concat();
    p.drawn = (0..seam.len()).map(|i| ([seam[i], seam[(i + 1) % seam.len()]], 1. - pucker)).collect();
    p.lines = vec![("seam", seam, true)];
    // What two sheets of that size hold blown up tight (the teabag problem; Robin 2004).
    let (a, b) = (w.min(h), w.max(h));
    p.air = Some(fill * a.powi(3) * (b / (std::f64::consts::PI * a) - 0.142 * (1. - 10f64.powf(-b / a))));
    p
}

/// A boxed cushion round the origin: a top and a bottom with a band between them, sewn at two seams.
pub fn cushion(w: f64, d: f64, h: f64, r: f64, step: f64, fill: f64, pucker: f64) -> Result<Pattern, String> {
    let ring: Vec<[f64; 2]> = crate::starlib::rr_points(w, d, r.max(1e-3), 8, 0., 0.).into_iter().map(|p| [p.0, p.1]).collect();
    let (one, n) = outline(&ring, &[], step)?;
    let count = one.at.len() as u32;
    let mut p = Pattern { woven: true, ..Default::default() };
    p.at = one.at.iter().map(|q| [q[0], q[1], h / 2.]).chain(one.at.iter().map(|q| [q[0], q[1], -h / 2.])).collect();
    for (t, f) in one.tris.iter().zip(&one.flat) {
        p.tris.extend([*t, [t[0], t[2], t[1]].map(|v| v + count)]);
        p.flat.extend([*f, [f[0], f[2], f[1]].map(|q| [q[0] + w + 0.03, q[1]])]);
    }
    let rows = ((h / step).round() as usize).max(2);
    let n = n as u32;
    // The band, row by row down from the top seam.
    let mut up: Vec<u32> = (0..n).collect();
    let q = |i: u32| { let [x, y, _] = one.at[(i % n) as usize]; [x, y] };
    let round: Vec<f64> = (0..=n).scan(0., |s, i| { let at = *s; *s += side(q(i), q(i + 1)); Some(at) }).collect();
    for j in 1..=rows {
        let z = h / 2. - h * j as f64 / rows as f64;
        let down: Vec<u32> = if j == rows { (count..count + n).collect() } else {
            (0..n).map(|i| { let q = one.at[i as usize]; p.at.push([q[0], q[1], z]); p.at.len() as u32 - 1 }).collect()
        };
        let y = |j: usize| d + 0.03 + h - h * j as f64 / rows as f64;
        for i in 0..n {
            let k = (i + 1) % n;
            let q = [down[i as usize], down[k as usize], up[k as usize], up[i as usize]];
            let (a, b) = (round[i as usize], round[i as usize + 1]);
            let f = [[a, y(j)], [b, y(j)], [b, y(j - 1)], [a, y(j - 1)]];
            let cut: [[usize; 3]; 2] = if (i as usize + j).is_multiple_of(2) { [[0, 1, 2], [0, 2, 3]] } else { [[0, 1, 3], [1, 2, 3]] };
            for c in cut {
                p.tris.push(c.map(|k| q[k]));
                p.flat.push(c.map(|k| f[k]));
            }
        }
        up = down;
    }
    for from in [0, count] {
        let seam: Vec<u32> = (from..from + n).collect();
        p.drawn.extend((0..n as usize).map(|i| ([seam[i], seam[(i + 1) % n as usize]], 1. - pucker)));
        p.lines.push(("seam", seam, true));
    }
    p.air = Some(volume(&p.at, &p.tris) * fill);
    Ok(p)
}

/// Hung from a rail along x at the origin, down z, `w` of cloth gathered in `span`. No two folds
/// are alike, and they open and drift toward the hem.
pub fn curtain(w: f64, h: f64, span: f64, folds: u32, step: f64, seed: u64) -> Pattern {
    let (mut p, [nx, ny]) = rect(w, h, step);
    let r = |k: u64| crate::shapes::part_random("curtain", seed as u32, k as u32) * std::f64::consts::TAU;
    let tau = std::f64::consts::TAU;
    let line = |t: f64, k: f64, deep: f64| -> [f64; 2] {
        let ph = folds as f64 * tau * (t + (0.030 * (t * 8.5 + r(0)).sin() + 0.014 * (t * 21. + r(1)).sin()) * 5. / folds.max(5) as f64);
        let amp = deep * (1. + 0.35 * (t * 11. + r(2)).sin() + 0.2 * (t * 27. + r(3)).sin());
        [(t - 0.5) * span, amp * ((ph + 0.55 * k * (t * 9. + r(4)).sin()).sin() + 0.2 * (2. * ph + r(5) + k).sin())]
    };
    // As deep as uses up the cloth there is.
    let long = |deep: f64| (0..512).map(|i| side(line(i as f64 / 512., 0., deep), line((i + 1) as f64 / 512., 0., deep))).sum::<f64>();
    let (mut a, mut b) = (0., w);
    for _ in 0..40 {
        let m = (a + b) / 2.;
        if long(m) < w { a = m } else { b = m }
    }
    // Points along the line as far apart as on the cloth.
    for j in 0..=ny {
        let k = 1. - j as f64 / ny as f64;
        let many = nx * 24;
        let mut run = vec![0.; many + 1];
        for i in 0..many {
            run[i + 1] = run[i] + side(line(i as f64 / many as f64, k, a), line((i + 1) as f64 / many as f64, k, a));
        }
        let mut m = 0;
        for i in 0..=nx {
            let want = run[many] * i as f64 / nx as f64;
            while m + 1 < many && run[m + 1] < want {
                m += 1;
            }
            let t = (m as f64 + (want - run[m]) / (run[m + 1] - run[m]).max(1e-12)) / many as f64;
            let [x, y] = line(t.clamp(0., 1.), k, a);
            p.at[j * (nx + 1) + i] = [x * (1. + 0.06 * k), y, -h * k];
        }
    }
    p.held = p.lines[2].1.clone();
    p
}

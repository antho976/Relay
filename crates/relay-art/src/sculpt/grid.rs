//! A body as numbers on a grid: how far each place is from its skin, less than 0 inside. Taking
//! away, wearing round and running over are then sums and the larger of two numbers, so whatever
//! is done to it, its skin comes back closed, whole and never through itself.

use super::net::Net;
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};

/// The most places a grid has: 4 bytes each, and as much again while it is worn.
const MOST: f64 = 1.1e8;

pub struct Grid {
    /// Places along x, y and z.
    pub n: [usize; 3],
    pub lo: V3,
    pub cell: f32,
    pub d: Vec<f32>,
    /// What was done where, 0 to 255: `broken`, `edge` and `run`.
    marks: Vec<(&'static str, Vec<u8>)>,
}

/// The cell a body of this size can be laid out in.
pub fn cell_for(lo: V3, hi: V3, pad: V3, cell: f32) -> f32 {
    let size: f64 = (0..3).map(|k| ((hi[k] - lo[k] + 2. * pad[k]) / cell) as f64 + 8.).product();
    if size > MOST { cell * (size / MOST).cbrt() as f32 * 1.01 } else { cell }
}

pub fn smoothstep(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

fn lo_of(lo: &V3, k: usize, i: usize, cell: f32) -> f32 {
    lo[k] + i as f32 * cell
}

/// Two bodies run together over about `k`.
pub fn melt(a: f32, b: f32, k: f32) -> f32 {
    let h = (k - (a - b).abs()).max(0.) / k;
    a.min(b) - h * h * k * 0.25
}

impl Grid {
    /// `pad`: room left round it for what is put on. `band`: how far off its skin numbers are true.
    pub fn of(net: &Net, cell: f32, pad: V3, band: f32) -> Result<Grid, String> {
        let (lo, hi) = net.bounds();
        let band = band.max(cell * 4.);
        let pad = pad.map(|p| p + cell * 3.5);
        // Never on the lines things are drawn on, so that a flat side falls between two places.
        let lo: V3 = std::array::from_fn(|k| lo[k] - pad[k] - cell * [0.137, 0.211, 0.173][k]);
        let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + pad[k] - lo[k]) / cell).ceil() as usize + 1);
        Grid::laid(net, cell, lo, n, band)
    }

    /// A body told by its numbers.
    pub fn filled(n: [usize; 3], lo: V3, cell: f32, d: Vec<f32>) -> Grid {
        Grid { n, lo, cell, d, marks: Vec::new() }
    }

    /// The same on a grid given, so that several bodies can lie on one.
    pub fn laid(net: &Net, cell: f32, lo: V3, n: [usize; 3], band: f32) -> Result<Grid, String> {
        let tree = Bvh::new(net.tris.par_iter().map(|t| t.map(|v| net.p[v as usize])).collect());
        let wide = tree.wide();
        let (nx, ny, nz) = (n[0], n[1], n[2]);
        let at = |i: usize, j: usize, k: usize| -> V3 { [lo[0] + i as f32 * cell, lo[1] + j as f32 * cell, lo[2] + k as f32 * cell] };
        let mut d = vec![band; nx * ny * nz];
        const B: usize = 8;
        let bad: Vec<V3> = d.par_chunks_mut(nx * ny * B).enumerate().flat_map_iter(|(kb, slab)| {
            let k0 = kb * B;
            let layers = slab.len() / (nx * ny);
            // How far: by blocks, most of which are near nothing.
            let half = (B - 1) as f32 / 2. * cell;
            for j0 in (0..ny).step_by(B) {
                for i0 in (0..nx).step_by(B) {
                    let mid = add(at(i0, j0, k0), [half; 3]);
                    if tree.nearest(mid, band + half * 1.75).is_none() {
                        continue;
                    }
                    for k in 0..layers {
                        for j in j0..(j0 + B).min(ny) {
                            let mut last = band;
                            for i in i0..(i0 + B).min(nx) {
                                let most = (last + cell * 1.001).min(band);
                                last = tree.nearest(at(i, j, k0 + k), most).map_or(most, |h| h.0);
                                slab[(k * ny + j) * nx + i] = last;
                            }
                        }
                    }
                }
            }
            // Which side: how many times a line along x has gone in, less how many times out.
            let mut bad = Vec::new();
            let mut met: Vec<(f32, i32)> = Vec::new();
            for k in 0..layers {
                for j in 0..ny {
                    let row = &mut slab[(k * ny + j) * nx..][..nx];
                    let from = at(0, j, k0 + k);
                    let mut fine = false;
                    for turn in 0..6 {
                        let off = [0., 0.31, -0.43, 0.57, -0.71, 0.83][turn] * 2e-3 * cell;
                        let o = [from[0] - cell, from[1] + off, from[2] - off * 1.7];
                        met.clear();
                        wide.passes(o, [1., 0., 0.], (nx + 2) as f32 * cell, |m| {
                            let t = tree.triangles()[m.tri as usize];
                            let x = (t[1][1] - t[0][1]) * (t[2][2] - t[0][2]) - (t[1][2] - t[0][2]) * (t[2][1] - t[0][1]);
                            met.push((m.t - cell, if x < 0. { 1 } else { -1 }));
                            true
                        });
                        if met.iter().map(|m| m.1).sum::<i32>() == 0 {
                            fine = true;
                            break;
                        }
                    }
                    if !fine {
                        bad.push(from);
                        continue;
                    }
                    met.sort_unstable_by(|a, b| a.0.total_cmp(&b.0).then(b.1.cmp(&a.1)));
                    let (mut m, mut deep) = (0, 0);
                    for (i, d) in row.iter_mut().enumerate() {
                        while m < met.len() && met[m].0 <= i as f32 * cell {
                            deep += met[m].1;
                            m += 1;
                        }
                        if deep > 0 {
                            *d = -*d;
                        }
                    }
                }
            }
            bad
        }).collect();
        if bad.len() > 8 {
            return Err("its inside cannot be told from its outside".into());
        }
        // A line no try got through whole takes its neighbour's sides.
        for b in bad {
            let (j, k) = (((b[1] - lo[1]) / cell).round() as usize, ((b[2] - lo[2]) / cell).round() as usize);
            for i in 0..nx {
                let to = (k * ny + j) * nx + i;
                let from = if j > 0 { to - nx } else { to + nx };
                d[to] = d[to].abs() * d[from].signum();
            }
        }
        Ok(Grid { n, lo, cell, d, marks: Vec::new() })
    }

    /// A body whose skin is moved out by `h` at each of its points: as far as its own skin will go, and
    /// where two parts of it would meet they are one.
    pub fn pushed(net: &Net, h: &[f32], cell: f32) -> Result<Grid, String> {
        let most = h.par_iter().map(|h| h.abs()).reduce(|| 0., f32::max);
        let (lo, hi) = net.bounds();
        let cell = cell_for(lo, hi, [most; 3], cell);
        let band = most + cell * 3.;
        let mut g = Grid::of(net, cell, [most; 3], band)?;
        let tree = Bvh::new(net.tris.par_iter().map(|t| t.map(|v| net.p[v as usize])).collect());
        let (nx, layer) = (g.n[0], g.n[0] * g.n[1]);
        g.d.par_chunks_mut(layer).enumerate().for_each(|(k, d)| {
            for (o, d) in d.iter_mut().enumerate().filter(|(_, d)| d.abs() < band) {
                let p = [lo_of(&g.lo, 0, o % nx, cell), lo_of(&g.lo, 1, o / nx, cell), lo_of(&g.lo, 2, k, cell)];
                if let Some((_, q, t)) = tree.nearest(p, d.abs() * 1.01 + cell * 0.01) {
                    let v = net.tris[t as usize];
                    let s = super::net::shares(q, v.map(|v| net.p[v as usize]));
                    *d -= (0..3).map(|k| h[v[k] as usize] * s[k]).sum::<f32>();
                }
            }
        });
        Ok(g)
    }

    /// Takes a mark's bytes out, to be put back once written on.
    fn take(&mut self, name: &'static str) -> Vec<u8> {
        match self.marks.iter().position(|m| m.0 == name) {
            Some(i) => self.marks.swap_remove(i).1,
            None => vec![0; self.d.len()],
        }
    }

    /// The number at a place, between its eight neighbours.
    pub fn value(&self, p: V3) -> f32 {
        self.between(p, |i| self.d[i])
    }

    fn between(&self, p: V3, get: impl Fn(usize) -> f32) -> f32 {
        let mut o = 0;
        let mut f = [0f32; 3];
        let step = [1, self.n[0], self.n[0] * self.n[1]];
        for k in 0..3 {
            let x = ((p[k] - self.lo[k]) / self.cell).clamp(0., self.n[k] as f32 - 1.001);
            f[k] = x - x.floor();
            o += x as usize * step[k];
        }
        let l = |a: f32, b: f32, t: f32| a + (b - a) * t;
        let row = |o: usize| l(get(o), get(o + 1), f[0]);
        let plane = |o: usize| l(row(o), row(o + step[1]), f[1]);
        l(plane(o), plane(o + step[2]), f[2])
    }

    /// The numbers spread by a bell curve `s` metres wide.
    fn blurred(&self, s: f32) -> Vec<f32> {
        let s = s / self.cell;
        // A wide bell is felt by strides: the numbers change slowly.
        let step = (s / 2.5).floor().max(1.) as isize;
        let r = ((s * 2.6) / step as f32).ceil() as isize;
        let w: Vec<f32> = (-r..=r).map(|i| (-0.5 * (i as f32 * step as f32 / s).powi(2)).exp()).collect();
        let all: f32 = w.iter().sum();
        let taps: Vec<(isize, f32)> = (-r..=r).zip(&w).map(|(i, w)| (i * step, w / all)).collect();
        let [nx, ny, nz] = self.n;
        let layer = nx * ny;
        let pad = (r * step) as usize;
        let mut a = vec![0f32; self.d.len()];
        // Up and down, whole layers at a time; then across each layer, and along each row.
        a.par_chunks_mut(layer).enumerate().for_each_init(|| (vec![0f32; layer], vec![0f32; nx + 2 * pad]), |(tmp, wide), (k, out)| {
            for (o, w) in &taps {
                let from = (k as isize + o).clamp(0, nz as isize - 1) as usize * layer;
                out.iter_mut().zip(&self.d[from..from + layer]).for_each(|(a, b)| *a += b * w);
            }
            tmp.fill(0.);
            for j in 0..ny {
                let to = &mut tmp[j * nx..(j + 1) * nx];
                for (o, w) in &taps {
                    let from = (j as isize + o).clamp(0, ny as isize - 1) as usize * nx;
                    to.iter_mut().zip(&out[from..from + nx]).for_each(|(a, b)| *a += b * w);
                }
            }
            for j in 0..ny {
                let row = &tmp[j * nx..(j + 1) * nx];
                wide[..pad].fill(row[0]);
                wide[pad..pad + nx].copy_from_slice(row);
                wide[pad + nx..].fill(row[nx - 1]);
                let to = &mut out[j * nx..(j + 1) * nx];
                to.fill(0.);
                for (o, w) in &taps {
                    let from = (pad as isize + o) as usize;
                    to.iter_mut().zip(&wide[from..from + nx]).for_each(|(a, b)| *a += b * w);
                }
            }
        });
        a
    }

    /// Outward edges worn round: about `r`, by `uneven` more here and less there.
    pub fn worn(&mut self, r: f32, uneven: f32, seed: u32) {
        let soft = self.blurred(r * 0.52);
        let (far, near) = (1. / (r * 14.), 1. / (r * 3.6));
        let mut edge = self.take("edge");
        let (nx, layer, lo, cell) = (self.n[0], self.n[0] * self.n[1], self.lo, self.cell);
        self.d.par_chunks_mut(layer).zip(soft.par_chunks(layer)).zip(edge.par_chunks_mut(layer)).enumerate().for_each(|(k, ((d, soft), edge))| {
            for (i, ((d, soft), edge)) in d.iter_mut().zip(soft).zip(edge).enumerate() {
                let by = soft - *d;
                // Only near the skin, and only where it stands out.
                if by <= 0. || *d > cell * 2. || *d < -r * 1.6 - cell * 3. {
                    continue;
                }
                let p = [lo[0] + (i % nx) as f32 * cell, lo[1] + (i / nx) as f32 * cell, lo[2] + k as f32 * cell];
                let much = 1. + uneven * (1.5 * noise::smooth(mul(p, far), seed, [0; 3]) + 1.1 * noise::smooth(mul(p, near), seed ^ 0x51, [0; 3]));
                let by = by * much.clamp(0.12, 2.4);
                *d += by;
                *edge = (*edge).max((smoothstep(0.02, 0.24, by / r) * 255.) as u8);
            }
        });
        self.marks.push(("edge", edge));
    }

    /// Takes away wherever one of these says so: more than 0 is gone. Each has a ball it stays in.
    pub fn broken(&mut self, bites: &[Bite]) {
        let mut broken = self.take("broken");
        let (n, lo, cell) = (self.n, self.lo, self.cell);
        let layer = n[0] * n[1];
        self.d.par_chunks_mut(layer).zip(broken.par_chunks_mut(layer)).enumerate().for_each(|(k, (d, broken))| {
            let z = lo[2] + k as f32 * cell;
            for b in bites {
                let h = z - b.at[2];
                if h.abs() > b.far {
                    continue;
                }
                let wide = (b.far * b.far - h * h).sqrt();
                let span = |k: usize| { let c = (b.at[k] - lo[k]) / cell; let w = wide / cell; ((c - w).ceil().max(0.) as usize, ((c + w).floor() + 1.).clamp(0., n[k] as f32) as usize) };
                let ((i0, i1), (j0, j1)) = (span(0), span(1));
                for j in j0..j1 {
                    for i in i0..i1 {
                        let o = j * n[0] + i;
                        if d[o] > cell * 2. {
                            continue;
                        }
                        let p = [lo[0] + i as f32 * cell, lo[1] + j as f32 * cell, z];
                        // Rough only near where it breaks: the rest is known without.
                        let flat = b.flat(p);
                        if flat < -b.rough * 2.6 - cell * 4. {
                            continue;
                        }
                        let cut = flat + b.bumps(p);
                        if cut > d[o] {
                            broken[o] = broken[o].max((smoothstep(0., cell * 1.2, cut - d[o]) * 255.) as u8);
                            d[o] = cut;
                        }
                    }
                }
            }
        });
        self.marks.push(("broken", broken));
    }

    /// Runs over it, and with `pool` the puddle it stands in.
    pub fn run_over(&mut self, runs: &[Vec<Drop>], pool: Option<Pool>) {
        let mut mark = self.take("run");
        let (n, lo, cell) = (self.n, self.lo, self.cell);
        let layer = n[0] * n[1];
        let bounds: Vec<(V3, V3)> = runs.iter().map(|r| r.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), d| (std::array::from_fn(|k| lo[k].min(d.at[k] - d.r * 1.6 - cell)), std::array::from_fn(|k| hi[k].max(d.at[k] + d.r * 1.6 + cell))))).collect();
        // How far each place of the ground is from what stands on it.
        let ground = pool.as_ref().map(|p| self.off_ground(p.z + cell * 1.5));
        self.d.par_chunks_mut(layer).zip(mark.par_chunks_mut(layer)).enumerate().for_each(|(k, (d, mark))| {
            let z = lo[2] + k as f32 * cell;
            let mut put = |o: usize, v: f32, k: f32, d: &mut [f32]| {
                if v < d[o] + k {
                    mark[o] = mark[o].max((smoothstep(-cell, cell, d[o] - v) * 255.) as u8);
                    d[o] = melt(d[o], v, k);
                }
            };
            for (r, (a, b)) in runs.iter().zip(&bounds) {
                if z < a[2] || z > b[2] {
                    continue;
                }
                let span = |k: usize| (((a[k] - lo[k]) / cell).max(0.) as usize, (((b[k] - lo[k]) / cell).ceil() as usize + 1).min(n[k]));
                let ((i0, i1), (j0, j1)) = (span(0), span(1));
                // Each stretch with how thick it is before and after, so that it swells without a ring.
                let some: Vec<([Drop; 2], [f32; 4])> = (1..r.len()).filter(|i| { let (a, b) = (&r[i - 1], &r[*i]); let r = a.r.max(b.r) * 1.6 + cell; z > a.at[2].min(b.at[2]) - r && z < a.at[2].max(b.at[2]) + r }).map(|i| ([r[i - 1], r[i]], [r[i.saturating_sub(2)].r, r[i - 1].r, r[i].r, r[(i + 1).min(r.len() - 1)].r])).collect();
                if some.is_empty() {
                    continue;
                }
                for j in j0..j1 {
                    for i in i0..i1 {
                        let p = [lo[0] + i as f32 * cell, lo[1] + j as f32 * cell, z];
                        let v = some.iter().map(|([a, b], q)| {
                            let (e, g) = (sub(b.at, a.at), sub(p, a.at));
                            let t = (dot(g, e) / dot(e, e).max(1e-12)).clamp(0., 1.);
                            let thick = q[1] + 0.5 * t * (q[2] - q[0] + t * (2. * q[0] - 5. * q[1] + 4. * q[2] - q[3] + t * (3. * (q[1] - q[2]) + q[3] - q[0])));
                            (len(sub(g, mul(e, t))), thick)
                        }).fold((f32::MAX, 0f32), |m, x| if x.0 < m.0 { x } else { m });
                        let v = v.0 - v.1;
                        put(j * n[0] + i, v, r[0].r * 0.45, d);
                    }
                }
            }
            if let (Some(pool), Some(off)) = (&pool, &ground) {
                let up = z - pool.z;
                if up < -2. * cell || up > pool.high * 3. {
                    return;
                }
                for (o, off) in off.iter().enumerate() {
                    let p = [lo[0] + (o % n[0]) as f32 * cell, lo[1] + (o / n[0]) as f32 * cell];
                    let more: f32 = pool.falls.iter().map(|(q, r)| r * (-((p[0] - q[0]).powi(2) + (p[1] - q[1]).powi(2)) / (r * r * 6.)).exp()).sum();
                    let q = [p[0] / pool.wide * 0.9, p[1] / pool.wide * 0.9, 0.37];
                    let wide = pool.wide * (0.75 + 0.6 * noise::smooth(q, pool.seed, [0; 3]) + 0.07 * noise::smooth(mul(q, 2.7), pool.seed + 1, [0; 3])).max(0.25) + more.min(pool.wide * 0.7);
                    // A drop's edge: steep where it ends, nearly flat within.
                    let t = off / wide;
                    let high = pool.high * (1. + 0.35 * noise::smooth(mul(q, 1.9), pool.seed + 2, [0; 3]));
                    let v = if t < 1. { up - high * (1. - t.max(0.).powi(3)).sqrt().max(0.02) } else { up.max(0.).hypot(off - wide) };
                    put(o, v.max((off - wide) * 0.8), pool.high * 0.8, d);
                    // It lies on the ground, and never in it.
                    d[o] = d[o].max(-up);
                }
            }
        });
        self.marks.push(("run", mark));
    }

    /// Metres from the body at height `z`, over the ground.
    fn off_ground(&self, z: f32) -> Vec<f32> {
        let (nx, ny) = (self.n[0], self.n[1]);
        const FAR: f32 = 1e12;
        let mut f: Vec<f32> = (0..nx * ny).map(|o| if self.value([self.lo[0] + (o % nx) as f32 * self.cell, self.lo[1] + (o / nx) as f32 * self.cell, z]) < 0. { 0. } else { FAR }).collect();
        // The lower envelope of parabolas, row by row and then column by column: exact.
        fn line(f: &[f32], out: &mut [f32]) {
            let n = f.len();
            let (mut v, mut z) = (vec![0usize; n], vec![0f32; n + 1]);
            let mut k = 0;
            (z[0], z[1]) = (f32::MIN, f32::MAX);
            let meet = |q: usize, p: usize| ((f[q] as f64 + (q * q) as f64 - f[p] as f64 - (p * p) as f64) / (2. * (q as f64 - p as f64))) as f32;
            for q in 1..n {
                let mut s = meet(q, v[k]);
                while s <= z[k] && k > 0 {
                    k -= 1;
                    s = meet(q, v[k]);
                }
                k += 1;
                (v[k], z[k], z[k + 1]) = (q, s, f32::MAX);
            }
            k = 0;
            for (q, o) in out.iter_mut().enumerate() {
                while z[k + 1] < q as f32 {
                    k += 1;
                }
                *o = (q as f32 - v[k] as f32).powi(2) + f[v[k]];
            }
        }
        let mut row = vec![0f32; nx];
        for j in 0..ny {
            line(&f[j * nx..(j + 1) * nx], &mut row);
            f[j * nx..(j + 1) * nx].copy_from_slice(&row);
        }
        let (mut col, mut got) = (vec![0f32; ny], vec![0f32; ny]);
        for i in 0..nx {
            (0..ny).for_each(|j| col[j] = f[j * nx + i]);
            line(&col, &mut got);
            (0..ny).for_each(|j| f[j * nx + i] = got[j]);
        }
        f.iter().map(|x| x.sqrt().min(1e4) * self.cell).collect()
    }

    /// Its skin: one point in each cell it passes through, where the planes about it meet.
    /// `whole`: it was one piece, so what came loose of it is no part of it any more.
    pub fn net(&mut self, whole: bool) -> Net {
        self.tidy();
        let [nx, ny, nz] = self.n;
        let layer = nx * ny;
        let d = &self.d;
        let grad = |o: usize| -> V3 { [d[o + 1] - d[o - 1], d[o + nx] - d[o - nx], d[o + layer] - d[o - layer]] };
        // The points of each layer of cells, by cell.
        let points: Vec<Vec<(u32, V3)>> = (1..nz - 2).into_par_iter().map(|k| {
            let mut out = Vec::new();
            for j in 1..ny - 2 {
                for i in 1..nx - 2 {
                    let o = (k * ny + j) * nx + i;
                    let c = [o, o + 1, o + nx, o + nx + 1, o + layer, o + layer + 1, o + layer + nx, o + layer + nx + 1];
                    let within = c.iter().filter(|c| d[**c] < 0.).count();
                    if within == 0 || within == 8 {
                        continue;
                    }
                    let mut met: [(V3, V3); 12] = [Default::default(); 12];
                    let mut count = 0;
                    for (a, b, axis) in [(0, 1, 0), (2, 3, 0), (4, 5, 0), (6, 7, 0), (0, 2, 1), (1, 3, 1), (4, 6, 1), (5, 7, 1), (0, 4, 2), (1, 5, 2), (2, 6, 2), (3, 7, 2)] {
                        let (x, y) = (d[c[a]], d[c[b]]);
                        if (x < 0.) == (y < 0.) {
                            continue;
                        }
                        let t = x / (x - y);
                        let mut p = [(a & 1) as f32, (a >> 1 & 1) as f32, (a >> 2) as f32];
                        p[axis] += t;
                        let (g, h) = (grad(c[a]), grad(c[b]));
                        met[count] = (p, unit(std::array::from_fn(|k| g[k] + (h[k] - g[k]) * t)));
                        count += 1;
                    }
                    let met = &met[..count];
                    let mid = mul(met.iter().fold([0.; 3], |s, m| add(s, m.0)), 1. / count as f32);
                    let p = corner(met, mid);
                    out.push(((j * nx + i) as u32, std::array::from_fn(|a| self.lo[a] + ([i, j, k][a] as f32 + p[a]) * self.cell)));
                }
            }
            out
        }).collect();
        let mut first = vec![0u32; points.len() + 1];
        for (i, p) in points.iter().enumerate() {
            first[i + 1] = first[i] + p.len() as u32;
        }
        let p: Vec<V3> = points.iter().flatten().map(|p| p.1).collect();
        let cells: Vec<Vec<u32>> = points.iter().map(|l| l.iter().map(|c| c.0).collect()).collect();
        drop(points);
        const NONE: u32 = u32::MAX;
        // A square over every line between two neighbours that the skin crosses.
        let quads: Vec<[u32; 4]> = (1..nz - 2).into_par_iter().chunks(8).flat_map_iter(|ks| {
            let mut out = Vec::new();
            let map = |k: usize, to: &mut Vec<u32>| {
                to.fill(NONE);
                if k >= 1 && k < nz - 2 {
                    cells[k - 1].iter().enumerate().for_each(|(i, c)| to[*c as usize] = first[k - 1] + i as u32);
                }
            };
            let (mut under, mut here) = (vec![NONE; layer], vec![NONE; layer]);
            map(ks[0] - 1, &mut under);
            for k in ks {
                map(k, &mut here);
                for c in &cells[k - 1] {
                    // The three lines that start at this cell's first corner.
                    let i = *c as usize;
                    let o = k * layer + i;
                    let a = d[o] < 0.;
                    for (step, q) in [(1, [under[i - nx], under[i], here[i], here[i - nx]]), (nx, [under[i - 1], here[i - 1], here[i], under[i]]), (layer, [here[i - nx - 1], here[i - nx], here[i], here[i - 1]])] {
                        let b = d[o + step] < 0.;
                        if a == b || q.contains(&NONE) {
                            continue;
                        }
                        out.push(if a { q } else { [q[0], q[3], q[2], q[1]] });
                    }
                }
                std::mem::swap(&mut under, &mut here);
            }
            out
        }).collect();
        let tris: Vec<[u32; 3]> = quads.par_iter().flat_map_iter(|q| {
            let at = q.map(|v| p[v as usize]);
            let short = len(sub(at[0], at[2])) <= len(sub(at[1], at[3]));
            if short { [[q[0], q[1], q[2]], [q[0], q[2], q[3]]] } else { [[q[0], q[1], q[3]], [q[1], q[2], q[3]]] }
        }).collect();
        let marks = self.marks.iter().map(|(name, v)| (name.to_string(), p.par_iter().map(|p| self.between(*p, |i| v[i] as f32 / 255.)).collect())).collect();
        let mut net = Net { p, tris, marks };
        let least = if whole { (net.tris.len() / 25).max(160) } else { 160 };
        net.drop_crumbs(least);
        net
    }

    /// Fills away the places where the skin would touch itself at an edge or a point, so that it is one sheet.
    fn tidy(&mut self) {
        let [nx, ny, nz] = self.n;
        let layer = nx * ny;
        let out = self.cell * 0.02;
        for _ in 0..24 {
            let d = &self.d;
            let gone: Vec<usize> = (1..nz - 2).into_par_iter().flat_map_iter(|k| {
                let mut gone = Vec::new();
                for j in 1..ny - 2 {
                    for i in 1..nx - 2 {
                        let o = (k * ny + j) * nx + i;
                        let c = [o, o + 1, o + nx, o + nx + 1, o + layer, o + layer + 1, o + layer + nx, o + layer + nx + 1];
                        let bits = c.iter().enumerate().fold(0u8, |s, (i, c)| s | (((d[*c] < 0.) as u8) << i));
                        if bits == 0 || bits == 255 {
                            continue;
                        }
                        let within = |i: usize| bits >> i & 1 == 1;
                        let shallow = |a: usize, b: usize| if (d[a], a) > (d[b], b) { a } else { b };
                        // Two of a square's corners across from each other.
                        for (u, v) in [(1, 2), (1, 4), (2, 4)] {
                            let (a, b, e, f) = (within(0), within(u), within(v), within(u + v));
                            if a == f && b == e && a != b {
                                gone.push(if a { shallow(c[0], c[u + v]) } else { shallow(c[u], c[v]) });
                            }
                        }
                        // Two of a cube's.
                        for a in 0..4 {
                            let two = 1u8 << a | 1 << (7 - a);
                            if bits == two {
                                gone.push(shallow(c[a], c[7 - a]));
                            } else if bits == !two {
                                // A tunnel between two corners: one beside the first opens it.
                                gone.push([a ^ 1, a ^ 2, a ^ 4].map(|i| c[i]).into_iter().fold(c[a ^ 1], shallow));
                            }
                        }
                    }
                }
                gone
            }).collect();
            if gone.is_empty() {
                return;
            }
            gone.into_iter().for_each(|o| self.d[o] = out);
        }
    }
}

/// Where planes through these places meet, pulled to their middle and kept in the cell.
fn corner(met: &[(V3, V3)], mid: V3) -> V3 {
    let pull = 0.06f32 * met.len() as f32;
    let (mut a, mut b) = ([pull, pull, pull, 0., 0., 0.], [0f32; 3]);
    for (p, n) in met {
        let e = dot(*n, sub(*p, mid));
        for (k, (i, j)) in [(0, 0), (1, 1), (2, 2), (0, 1), (0, 2), (1, 2)].into_iter().enumerate() {
            a[k] += n[i] * n[j];
        }
        (0..3).for_each(|k| b[k] += n[k] * e);
    }
    let [xx, yy, zz, xy, xz, yz] = a;
    let (c0, c1, c2) = (yy * zz - yz * yz, xz * yz - xy * zz, xy * yz - xz * yy);
    let det = xx * c0 + xy * c1 + xz * c2;
    if det.abs() < 1e-9 {
        return mid;
    }
    let x = [c0 * b[0] + c1 * b[1] + c2 * b[2], c1 * b[0] + (xx * zz - xz * xz) * b[1] + (xy * xz - xx * yz) * b[2], c2 * b[0] + (xy * xz - xx * yz) * b[1] + (xx * yy - xy * xy) * b[2]];
    std::array::from_fn(|k| (mid[k] + x[k] / det).clamp(1e-3, 0.999))
}

/// A piece broken off: past a plane that bends up out of the body as it goes on, rough as stone breaks.
pub struct Bite {
    pub at: V3,
    pub n: V3,
    /// Along the edge it is on.
    pub along: V3,
    pub deep: f32,
    /// How far it goes along the edge, and across it; 0 for all the way.
    pub wide: [f32; 2],
    /// Nothing is taken farther off than this.
    pub far: f32,
    pub rough: f32,
    /// Splinters along `n`, about this wide; 0 for none.
    pub splinter: f32,
    pub seed: u32,
}

impl Bite {
    fn flat(&self, p: V3) -> f32 {
        let q = sub(p, self.at);
        let h = dot(q, self.n);
        if self.wide[0] <= 0. {
            return h;
        }
        let u = dot(q, self.along);
        let v = len(sub(sub(q, mul(self.n, h)), mul(self.along, u)));
        let off = (u / self.wide[0]).hypot(v / self.wide[1]);
        h + self.deep - 1.5 * self.deep * (off - 0.45).max(0.).powf(1.6)
    }

    fn bumps(&self, p: V3) -> f32 {
        let q = sub(p, self.at);
        if self.splinter > 0. {
            // Fibres part at different lengths: thick ones, thin ones on them, each to a point.
            let h = dot(q, self.n);
            let across = sub(q, mul(self.n, h));
            let bend = noise::smooth(mul(across, 0.22 / self.splinter), self.seed + 9, [0; 3]);
            let fibre = |size: f32, seed: u32| {
                let lean = [0, 1, 2].map(|k| 0.25 * noise::smooth(mul(q, 0.3 / size), seed + 20 + k, [0; 3]));
                let (a, _, id) = noise::cells(add(mul(across, 1. / size), lean), seed, [0; 3]);
                noise::unit(id).powi(2) * (1. - 1.35 * a).max(0.)
            };
            return self.rough * (0.55 * bend + 0.25 - 1.7 * fibre(self.splinter, self.seed) - 0.75 * fibre(self.splinter * 0.42, self.seed + 1) - 0.3 * fibre(self.splinter * 0.2, self.seed + 2));
        }
        // Scoops side by side, their ridges sharp: how stone and clay come apart.
        let scoop = |size: f32, seed: u32| { let a = noise::cells(mul(q, 1. / size), seed, [0; 3]).0; 0.42 - a * a };
        let size = self.rough * 6.5;
        let bend = noise::smooth(mul(q, 0.32 / size), self.seed + 5, [0; 3]);
        self.rough * (1.1 * bend + 0.95 * scoop(size, self.seed) + 0.38 * scoop(size * 0.37, self.seed + 1) + 0.16 * noise::smooth(mul(q, 7. / size), self.seed + 2, [0; 3]))
    }
}

/// A place on a run, and how thick it is there.
#[derive(Clone, Copy)]
pub struct Drop {
    pub at: V3,
    pub r: f32,
}

/// What stands round a foot: how high its ground is, how high and wide it lies, and where runs feed it.
pub struct Pool {
    pub z: f32,
    pub high: f32,
    pub wide: f32,
    pub falls: Vec<([f32; 2], f32)>,
    pub seed: u32,
}

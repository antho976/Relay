//! What a fine tile is drawn with: planes of one number a pixel that meet themselves at every
//! edge. Heights and widths are true metres. No sine, no power but by whole numbers: the same bytes
//! on any machine. And no threads of its own: several tiles are drawn side by side instead, so that
//! one waited for ([`super::ready`]) never waits on itself.

use super::SIDE;
use crate::tex::noise::{self, hash, unit, Rich};

pub type Plane = Vec<f32>;
pub const MM: f32 = 1e-3;
const N: usize = SIDE;

/// One tile as it is drawn: how high it stands in metres, and what is added to its tone and its roughness.
pub struct Plot {
    pub long: f32,
    pub wide: f32,
    pub seed: u32,
    pub h: Plane,
    pub tone: Plane,
    pub rough: Plane,
}

/// Short lines strewn evenly: pores, scratches, fibres.
#[derive(Clone, Copy)]
pub struct Strokes {
    pub n: usize,
    /// Metres, from and to.
    pub long: [f32; 2],
    pub wide: [f32; 2],
    /// How far each may lean from the grain (across over along); 9 is any way at all.
    pub lean: f32,
    /// How far it is bent, its middle off the line between its ends, as a share of its length.
    pub bend: f32,
    pub salt: u32,
}

pub fn each(f: impl Fn(usize) -> f32) -> Plane {
    (0..N * N).map(f).collect()
}

pub fn ease(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// A round back: 1 in the middle, 0 at -1 and 1.
pub fn dome(x: f32) -> f32 {
    (1. - x * x).max(0.).sqrt()
}

fn rnd(i: usize, k: u32, salt: u32) -> f32 {
    unit(hash(i as i32, k as i32, 77, salt))
}

impl Plot {
    pub fn new(size: [f32; 2], seed: u32) -> Plot {
        Plot { long: size[0], wide: size[1], seed, h: vec![0.; N * N], tone: vec![0.; N * N], rough: vec![0.; N * N] }
    }

    /// Metres a pixel, along and across.
    pub fn px(&self) -> [f32; 2] {
        [self.long / N as f32, self.wide / N as f32]
    }

    /// How many of a size go into the tile, a whole number each way.
    fn count(&self, size: [f32; 2]) -> [i32; 2] {
        [((self.long / size[0]).round() as i32).max(1), ((self.wide / size[1]).round() as i32).max(1)]
    }

    /// Where a pixel lies in cells of a size.
    fn lies(n: [i32; 2]) -> impl Fn(usize) -> [f32; 3] + Copy {
        move |i| [((i % N) as f32 + 0.5) / N as f32 * n[0] as f32, ((i / N) as f32 + 0.5) / N as f32 * n[1] as f32, 0.37]
    }

    /// Layered noise with features of `size` metres along and across, its spread one.
    pub fn cloud(&self, size: [f32; 2], octaves: u32, gain: f32, warp: f32, salt: u32) -> Plane {
        let n = self.count(size);
        let r = Rich { octaves, gain, warp, seed: self.seed.wrapping_mul(131).wrapping_add(salt), px: n[0].max(n[1]) as f32 / N as f32 };
        let lies = Self::lies(n);
        let mut out = vec![0.; N * N];
        out.chunks_mut(N).enumerate().for_each(|(y, row)| noise::rich(|x| lies(y * N + x), r, [n[0], n[1], 0], row));
        out
    }

    /// Cells grown together, about `size` across: how far from a cell's middle (0 to 1), how far from its
    /// nearest edge (0 there), and a number of its own, 0 to 1. `by` moves each place first, in cells.
    pub fn cells(&self, size: [f32; 2], by: Option<(&Plane, &Plane, f32)>, salt: u32) -> Vec<[f32; 3]> {
        let n = self.count(size);
        let lies = Self::lies(n);
        let seed = self.seed.wrapping_mul(977).wrapping_add(salt);
        (0..N * N).map(|i| {
            let mut p = lies(i);
            if let Some((a, b, k)) = by { p[0] += a[i] * k; p[1] += b[i] * k; }
            // Flat: every cell's middle in one plane.
            let (xi, yi) = (p[0].floor(), p[1].floor());
            let (mut one, mut two, mut own) = (9f32, 9f32, 0u32);
            for dy in -1..=1 {
                for dx in -1..=1 {
                    let (cx, cy) = (xi as i32 + dx, yi as i32 + dy);
                    let k = hash(cx.rem_euclid(n[0]), cy.rem_euclid(n[1]), 5, seed);
                    let (hx, hy) = ((k & 4095) as f32 / 4095., (k >> 12 & 4095) as f32 / 4095.);
                    let (ex, ey) = (cx as f32 + 0.08 + 0.84 * hx - p[0], cy as f32 + 0.08 + 0.84 * hy - p[1]);
                    let d = ex * ex + ey * ey;
                    if d < one { (one, two, own) = (d, one, k) } else if d < two { two = d }
                }
            }
            [one.sqrt(), two.sqrt() - one.sqrt(), unit(hash(own as i32, 3, 9, seed))]
        }).collect()
    }

    /// Strewn lines, each 1 along its middle and nothing at its sides and ends, some fainter than others.
    /// `where_`: a plane that says how likely one is there (0 to 1).
    pub fn strokes(&self, s: Strokes, where_: Option<&Plane>) -> Plane {
        let mut out = vec![0f32; N * N];
        let px = self.px();
        let salt = self.seed.wrapping_mul(613).wrapping_add(s.salt);
        for i in 0..s.n {
            // Even over the tile without a grid: steps of the plastic number, each a little off.
            let at = [(i as f64 * 0.754_877_666_246_693 + rnd(i, 1, salt) as f64 * 0.06).fract() as f32, (i as f64 * 0.569_840_290_998_053 + rnd(i, 2, salt) as f64 * 0.06).fract() as f32];
            if where_.is_some_and(|w| w[(at[1] * N as f32) as usize % N * N + (at[0] * N as f32) as usize % N] < rnd(i, 3, salt)) {
                continue;
            }
            let (a, b) = (rnd(i, 4, salt), rnd(i, 5, salt));
            let half = 0.5 * (s.long[0] + (s.long[1] - s.long[0]) * a * a);
            let thin = 0.5 * (s.wide[0] + (s.wide[1] - s.wide[0]) * b * b);
            let way = if s.lean >= 9. {
                // Any way: a place in a square, the corners left out.
                (0..8).map(|k| [rnd(i, 20 + 2 * k, salt) * 2. - 1., rnd(i, 21 + 2 * k, salt) * 2. - 1.]).find(|w| (0.01..1.).contains(&(w[0] * w[0] + w[1] * w[1]))).unwrap_or([1., 0.])
            } else {
                [1., (rnd(i, 6, salt) * 2. - 1.) * s.lean]
            };
            let l = (way[0] * way[0] + way[1] * way[1]).sqrt();
            let way = [way[0] / l, way[1] / l];
            let bend = (rnd(i, 7, salt) * 2. - 1.) * s.bend * 2. / half.max(1e-9);
            let bold = 0.35 + 0.65 * rnd(i, 8, salt);
            // One thinner than a pixel is as wide as one, and so much the fainter.
            let over = (px[0] * way[1]).abs().max((px[1] * way[0]).abs()) * 0.75;
            let (w, bold) = (thin.max(over), bold * (thin / over).min(1.));
            let sway = bend.abs() * half * half;
            let reach = [half * way[0].abs() + (w + sway) * way[1].abs() + w, half * way[1].abs() + (w + sway) * way[0].abs() + w];
            let (rx, ry) = ((reach[0] / px[0]).ceil() as i32 + 1, (reach[1] / px[1]).ceil() as i32 + 1);
            let (cx, cy) = (at[0] * N as f32, at[1] * N as f32);
            for y in -ry..=ry {
                for x in -rx..=rx {
                    let (qx, qy) = (cx as i32 + x, cy as i32 + y);
                    let d = [(qx as f32 + 0.5 - cx) * px[0], (qy as f32 + 0.5 - cy) * px[1]];
                    let along = d[0] * way[0] + d[1] * way[1];
                    let t = along / (half + w);
                    if t.abs() >= 1. { continue }
                    let across = d[1] * way[0] - d[0] * way[1] + bend * along * along;
                    let q = across / (w * (1. - t * t * t * t).max(0.05));
                    if q.abs() >= 1. { continue }
                    let o = &mut out[qy.rem_euclid(N as i32) as usize * N + qx.rem_euclid(N as i32) as usize];
                    *o = o.max(bold * (1. - q * q) * (1. - t * t * t * t));
                }
            }
        }
        out
    }

    /// Round holes with ragged rims, `size` metres across from and to, most of them small: 1 at their bottoms.
    pub fn pits(&self, n: usize, size: [f32; 2], salt: u32) -> Plane {
        let mut out = vec![0f32; N * N];
        let px = self.px();
        let rag = self.cloud([size[1] * 0.45, size[1] * 0.45], 3, 0.7, 0., salt ^ 0x3333);
        let salt = self.seed.wrapping_mul(419).wrapping_add(salt);
        for i in 0..n {
            let at = [(i as f64 * 0.754_877_666_246_693 + rnd(i, 1, salt) as f64 * 0.09).fract() as f32 * N as f32, (i as f64 * 0.569_840_290_998_053 + rnd(i, 2, salt) as f64 * 0.09).fract() as f32 * N as f32];
            let k = rnd(i, 3, salt);
            let r = 0.5 * (size[0] + (size[1] - size[0]) * k * k * k);
            // Longer one way than the other, and turned.
            let (a, b) = (rnd(i, 4, salt) * 2. - 1., rnd(i, 5, salt) * 2. - 1.);
            let l = (a * a + b * b).sqrt().max(1e-3);
            let (way, long) = ([a / l, b / l], 1. + 0.7 * rnd(i, 6, salt));
            let bold = 0.45 + 0.55 * rnd(i, 7, salt);
            let (rx, ry) = ((r * 1.9 / px[0]).ceil() as i32 + 1, (r * 1.9 / px[1]).ceil() as i32 + 1);
            for y in -ry..=ry {
                for x in -rx..=rx {
                    let (qx, qy) = (at[0] as i32 + x, at[1] as i32 + y);
                    let d = [(qx as f32 + 0.5 - at[0]) * px[0], (qy as f32 + 0.5 - at[1]) * px[1]];
                    let (e, f) = ((d[0] * way[0] + d[1] * way[1]) / (r * long), (d[1] * way[0] - d[0] * way[1]) * long.sqrt() / r);
                    let o = qy.rem_euclid(N as i32) as usize * N + qx.rem_euclid(N as i32) as usize;
                    let t = (e * e + f * f).sqrt() + 0.17 * rag[o];
                    if t < 1. { out[o] = out[o].max(bold * ease(1., 0.35, t)) }
                }
            }
        }
        out
    }

    /// A plane made soft over `r` metres (a box three times over).
    pub fn blur(&self, a: &Plane, r: f32) -> Plane {
        let px = self.px();
        let mut a = a.clone();
        for _ in 0..3 {
            a = rows(&a, ((r / px[0]) as usize).min(N / 2 - 1));
            a = turned(&rows(&turned(&a), ((r / px[1]) as usize).min(N / 2 - 1)));
        }
        a
    }

    /// Takes out of a plane all that is broader than `r` metres, so that a wall of tiles shows no pattern of its own.
    pub fn fine(&self, a: &mut Plane, r: f32) {
        let b = self.blur(a, r);
        a.iter_mut().zip(&b).for_each(|(a, b)| *a -= b);
    }
}

/// The mean of so many pixels to each side, along the rows.
fn rows(a: &Plane, r: usize) -> Plane {
    if r == 0 { return a.clone() }
    let mut out = vec![0.; N * N];
    out.chunks_mut(N).zip(a.chunks(N)).for_each(|(out, a)| {
        let mut sum: f64 = (0..=2 * r).map(|k| a[(k + N - r) % N] as f64).sum();
        for (x, o) in out.iter_mut().enumerate() {
            *o = (sum / (2 * r + 1) as f64) as f32;
            sum += a[(x + r + 1) % N] as f64 - a[(x + N - r) % N] as f64;
        }
    });
    out
}

fn turned(a: &Plane) -> Plane {
    each(|i| a[i % N * N + i / N])
}

// ------------------------------------------------------------------ threads

/// How threads lie over and under each other. Warp threads run along the tile, wefts across it.
pub struct Weave<'a> {
    /// Threads over the tile's length (wefts) and over its width (warps).
    pub n: [i32; 2],
    /// Whether warp `i` lies over weft `j`; it repeats within the tile.
    pub up: &'a dyn Fn(i32, i32) -> bool,
    /// How much of its place a thread fills, 0 to 1 and a little over.
    pub fill: [f32; 2],
    /// Metres from the lowest to the highest.
    pub deep: f32,
    /// How unlike each other the threads are: 0 a machine's, 1 spun by hand.
    pub wild: f32,
    /// The twist of a thread's fibres: how many turns go over the length of one crossing, 0 for silk.
    pub twist: f32,
    /// How plainly single fibres are seen.
    pub fibre: f32,
    /// How much lighter the warp is than the weft (denim: less than nothing).
    pub warp: f32,
}

pub fn weave(p: &mut Plot, w: &Weave) {
    let [nx, ny] = w.n;
    let seed = p.seed;
    let got: Vec<[f32; 3]> = (0..N * N).map(|k| {
        let (x, y) = (((k % N) as f32 + 0.5) / N as f32, ((k / N) as f32 + 0.5) / N as f32);
        // Threads are not quite in their places.
        let sway = |along: f32, across: f32, n: i32, m: i32, salt: u32| across * n as f32 + w.wild * 0.22 * noise::smooth([along * (m / 5).max(1) as f32, across * (n / 2).max(1) as f32, 0.5], seed ^ salt, [(m / 5).max(1), (n / 2).max(1), 0]);
        let (a, b) = (sway(x, y, ny, nx, 11), sway(y, x, nx, ny, 23));
        let (i, j) = (a.floor() as i32, b.floor() as i32);
        let (u, v) = (a - i as f32 - 0.5, b - j as f32 - 0.5);
        let up = |i: i32, j: i32| (w.up)(i.rem_euclid(ny), j.rem_euclid(nx));
        let over = up(i, j);
        // One thread: across it -.5 to .5, along it in crossings, its number, how many there are, its share of its place.
        let thread = |c: f32, along: f32, own: i32, n: i32, long: i32, fill: f32, salt: u32| -> [f32; 3] {
            let own = own.rem_euclid(n);
            // Thick here and thin there, and dyed so: one that is so all along is a line through every tile, and those are a plaid.
            let slub = 1. + w.wild * (0.30 * noise::smooth([along / 7., own as f32 * 7.31, 0.5], seed ^ salt, [(long / 7).max(1), 0, 0]) + 0.14 * noise::smooth([along / 4., own as f32 * 5.93, 0.5], seed ^ salt ^ 0x2f, [(long / 4).max(1), 0, 0]));
            let slub = if long < 14 { 1. } else { slub };
            let q = c / (0.5 * fill * slub);
            let round = dome(q);
            // Its fibres run round it, seen as slanted lines.
            let f = [along * 2., c * 9. + along * w.twist * 2. + own as f32 * 5.17, 0.5];
            let fine = noise::smooth(f, seed ^ salt ^ 0x51, [2 * long, 0, 0]) + 0.6 * noise::smooth([along * 5., c * 19. + along * w.twist * 4. + own as f32 * 3.3, 0.5], seed ^ salt ^ 0x77, [5 * long, 0, 0]);
            [round, fine, 0.6 * noise::smooth([along / 5., own as f32 * 3.77, 0.5], seed ^ salt ^ 0x3d, [(long / 5).max(1), 0, 0])]
        };
        let (warp, weft) = (thread(u, b, i, ny, nx, w.fill[0], 101), thread(v, a, j, nx, ny, w.fill[1], 202));
        // How far along its run over the others the one on top is: it dives at both ends.
        let run = |go: &dyn Fn(i32) -> bool, t: f32| -> f32 {
            let (mut back, mut on) = (0, 0);
            while back < 16 && go(-back - 1) == over { back += 1 }
            while on < 16 && go(on + 1) == over { on += 1 }
            ((back as f32 + t + 0.5) / (back + on + 1) as f32) * 2. - 1.
        };
        let t = if over { run(&|k| up(i, j + k), v) } else { run(&|k| up(i + k, j), u) };
        let arch = 0.42 + 0.58 * (1. - t * t * t * t);
        let (top, under, tint) = if over { (warp, weft, w.warp) } else { (weft, warp, -w.warp) };
        let (h, low) = (top[0] * arch, under[0] * 0.30);
        let on_top = h >= low;
        let it = if on_top { top } else { under };
        let high = h.max(low);
        let shade = ease(0.10, 0.75, high);
        [high * w.deep + it[1] * w.deep * 0.10 * w.fibre * it[0], (if on_top { tint } else { -tint }) + 0.34 * (shade - 0.8) + it[1] * 0.16 * w.fibre + it[2] * 0.16 * w.wild, 0.10 * (1. - shade) - 0.05 * it[1] * w.fibre]
    }).collect();
    for (i, g) in got.iter().enumerate() {
        (p.h[i], p.tone[i], p.rough[i]) = (g[0], g[1], g[2]);
    }
}

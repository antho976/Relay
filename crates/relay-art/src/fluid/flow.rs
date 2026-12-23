//! Air that moves: a box of cells with how fast the air goes and how hot it is in each. Hot air
//! rises, what is pushed together is pushed apart again (a pressure found on grids of halving size),
//! and what goes round is kept going. Everything is counted in cells and steps, so a wisp from a
//! stick and the smoke of a house are the same numbers.
//!
//! Each step reads one state and writes another, a layer of cells at a time, so any number of
//! threads gives the same bytes.

use super::four::F4;
use rayon::prelude::*;

/// Speed in cells a step, and heat.
pub type Cell = [f32; 4];

pub struct Flow {
    pub n: [usize; 3],
    pub v: Vec<Cell>,
    /// Air goes in and out at the floor too; closed, it goes along it.
    open: bool,
    other: Vec<Cell>,
    third: Vec<Cell>,
    from: Vec<Cell>,
    levels: Vec<Level>,
    /// Where air swells, by a round place, how wide, and how much in a step: what burns takes more room.
    pub swells: Option<([f32; 3], f32, f32)>,
}

/// One grid of the pressure's: what is pushed together there, and the pressure that parts it.
struct Level {
    n: [usize; 3],
    p: Vec<f32>,
    b: Vec<f32>,
    t: Vec<f32>,
}

/// What moves the air in one step.
#[derive(Debug, Clone, Default)]
pub struct Push {
    /// How much hot air rises.
    pub rise: f32,
    /// How strongly what goes round is kept so.
    pub curl: f32,
    pub cool: f32,
    pub drag: f32,
    pub wind: [f32; 3],
}

/// Looks up places between cells (in cells; a cell's middle is at a half).
#[derive(Clone, Copy)]
pub struct Look<'a> {
    v: &'a [Cell],
    /// A cell up, and a cell in.
    sy: usize,
    sz: usize,
    top: F4,
}

impl<'a> Look<'a> {
    pub fn new(v: &'a [Cell], n: [usize; 3]) -> Look<'a> {
        assert_eq!(v.len(), n[0] * n[1] * n[2]);
        Look { v, sy: n[0], sz: n[0] * n[1], top: F4::of(&[n[0] as f32 - 1.001, n[1] as f32 - 1.001, n[2] as f32 - 1.001, 0.]) }
    }

    /// The first of the eight cells round a place, and how far it is on from that one.
    #[inline(always)]
    fn place(&self, p: F4) -> (usize, [f32; 4]) {
        let q = p.sub(F4::all(0.5)).max(F4::all(0.)).min(self.top);
        let (i, w) = q.whole();
        (i[0] as usize + self.sy * i[1] as usize + self.sz * i[2] as usize, q.sub(w).to())
    }

    #[inline(always)]
    pub fn at4(&self, p: F4) -> F4 {
        let (a, f) = self.place(p);
        let fx = F4::all(f[0]);
        let row = |o: usize| { let c = &self.v[a + o..a + o + 2]; F4::of(&c[0]).mix(F4::of(&c[1]), fx) };
        let fy = F4::all(f[1]);
        let (near, far) = (row(0).mix(row(self.sy), fy), row(self.sz).mix(row(self.sz + self.sy), fy));
        near.mix(far, F4::all(f[2]))
    }

    /// The least and the most of the eight.
    #[inline(always)]
    fn range(&self, p: F4) -> (F4, F4) {
        let (a, _) = self.place(p);
        let c = &self.v[a..a + 2];
        let (x, y) = (F4::of(&c[0]), F4::of(&c[1]));
        let (mut lo, mut hi) = (x.min(y), x.max(y));
        for o in [self.sy, self.sz, self.sz + self.sy] {
            let c = &self.v[a + o..a + o + 2];
            let (x, y) = (F4::of(&c[0]), F4::of(&c[1]));
            (lo, hi) = (lo.min(x).min(y), hi.max(x).max(y));
        }
        (lo, hi)
    }
}

impl Flow {
    /// Still, cold air. Sides that are multiples of 8 are quickest.
    pub fn new(n: [usize; 3], open: bool) -> Flow {
        let n = n.map(|x| x.max(4));
        let all = n[0] * n[1] * n[2];
        let mut levels = Vec::new();
        let mut m = n;
        loop {
            let c = m[0] * m[1] * m[2];
            levels.push(Level { n: m, p: vec![0.; c], b: vec![0.; c], t: vec![0.; c] });
            if m.iter().any(|x| *x % 2 != 0 || *x <= 4) {
                break;
            }
            m = m.map(|x| x / 2);
        }
        Flow { n, v: vec![[0.; 4]; all], open, other: vec![[0.; 4]; all], third: vec![[0.; 4]; all], from: vec![[0.; 4]; all], levels, swells: None }
    }

    /// Changes cells by their middles, a layer at a time on all threads.
    pub fn each(&mut self, by: impl Fn([f32; 3], &mut Cell) + Sync) {
        let [w, h, _] = self.n;
        self.v.par_chunks_mut(w * h).enumerate().for_each(|(z, layer)| {
            for (i, c) in layer.iter_mut().enumerate() {
                by([(i % w) as f32 + 0.5, (i / w) as f32 + 0.5, z as f32 + 0.5], c);
            }
        });
    }

    pub fn step(&mut self, push: &Push) {
        self.pushed(push);
        self.parted(1);
        self.carried();
    }

    /// Hot air rises, whirls are kept, and all of it slows and cools.
    fn pushed(&mut self, push: &Push) {
        let n = self.n;
        let [w, h, d] = n;
        let v = &self.v;
        let id = |x: usize, y: usize, z: usize| x + w * (y + h * z);
        // How fast and about what the air goes round.
        self.third.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            let (z0, z1) = (z.saturating_sub(1), (z + 1).min(d - 1));
            for y in 0..h {
                let (y0, y1) = (y.saturating_sub(1), (y + 1).min(h - 1));
                for x in 0..w {
                    let (x0, x1) = (x.saturating_sub(1), (x + 1).min(w - 1));
                    let (a, b) = (&v[id(x1, y, z)], &v[id(x0, y, z)]);
                    let (c, e) = (&v[id(x, y1, z)], &v[id(x, y0, z)]);
                    let (f, g) = (&v[id(x, y, z1)], &v[id(x, y, z0)]);
                    let r = [(c[2] - e[2]) - (f[1] - g[1]), (f[0] - g[0]) - (a[2] - b[2]), (a[1] - b[1]) - (c[0] - e[0])].map(|x| x * 0.5);
                    out[x + y * w] = [r[0], r[1], r[2], (r[0] * r[0] + r[1] * r[1] + r[2] * r[2]).sqrt()];
                }
            }
        });
        let (curl, keep, cool) = (&self.third, 1. - push.drag, 1. - push.cool);
        self.v.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            let (z0, z1) = (z.saturating_sub(1), (z + 1).min(d - 1));
            for y in 0..h {
                let (y0, y1) = (y.saturating_sub(1), (y + 1).min(h - 1));
                for x in 0..w {
                    let (x0, x1) = (x.saturating_sub(1), (x + 1).min(w - 1));
                    let c = &mut out[x + y * w];
                    let g = [curl[id(x1, y, z)][3] - curl[id(x0, y, z)][3], curl[id(x, y1, z)][3] - curl[id(x, y0, z)][3], curl[id(x, y, z1)][3] - curl[id(x, y, z0)][3]];
                    let l = (g[0] * g[0] + g[1] * g[1] + g[2] * g[2]).sqrt();
                    let r = curl[id(x, y, z)];
                    let k = if l > 1e-6 { push.curl / l } else { 0. };
                    let add = [(g[1] * r[2] - g[2] * r[1]) * k, (g[2] * r[0] - g[0] * r[2]) * k, (g[0] * r[1] - g[1] * r[0]) * k + push.rise * c[3]];
                    for i in 0..3 {
                        c[i] = (c[i] + add[i] - push.wind[i]) * keep + push.wind[i];
                    }
                    c[3] *= cool;
                }
            }
        });
    }

    /// Takes out what flows together or apart: air is not squeezed.
    fn parted(&mut self, rounds: usize) {
        let n = self.n;
        let [w, h, d] = n;
        let id = |x: usize, y: usize, z: usize| x + w * (y + h * z);
        let (v, open, swells) = (&self.v, self.open, self.swells);
        self.levels[0].b.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            for y in 0..h {
                for x in 0..w {
                    let c = v[id(x, y, z)];
                    let at = |k: usize, far: bool, i: usize| if far { c[k] } else { v[i][k] };
                    let along = at(0, x + 1 == w, id((x + 1).min(w - 1), y, z)) - at(0, x == 0, id(x.max(1) - 1, y, z));
                    let across = at(1, y + 1 == h, id(x, (y + 1).min(h - 1), z)) - at(1, y == 0, id(x, y.max(1) - 1, z));
                    // Nothing goes through a floor.
                    let below = if z == 0 { if open { c[2] } else { -c[2] } } else { v[id(x, y, z - 1)][2] };
                    let up = at(2, z + 1 == d, id(x, y, (z + 1).min(d - 1))) - below;
                    out[x + y * w] = (along + across + up) * 0.5;
                    if let Some((c, r, much)) = swells {
                        let d = [x as f32 + 0.5 - c[0], y as f32 + 0.5 - c[1], z as f32 + 0.5 - c[2]];
                        out[x + y * w] -= much * (1.5 - (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt() / r).clamp(0., 1.);
                    }
                }
            }
        });
        // From nothing each time: what one round leaves undone must not be done twice.
        self.levels[0].p.par_iter_mut().for_each(|p| *p = 0.);
        for _ in 0..rounds {
            cycle(&mut self.levels, open);
        }
        let p = &self.levels[0].p;
        self.v.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            for y in 0..h {
                for x in 0..w {
                    let i = id(x, y, z);
                    let g = |out: bool, j: usize| if out { 0. } else { p[j] };
                    let below = if z == 0 { if open { 0. } else { p[i] } } else { p[i - w * h] };
                    let c = &mut out[x + y * w];
                    c[0] -= (g(x + 1 == w, i + 1) - g(x == 0, i.wrapping_sub(1))) * 0.5;
                    c[1] -= (g(y + 1 == h, i + w) - g(y == 0, i.wrapping_sub(w))) * 0.5;
                    c[2] -= (g(z + 1 == d, i + w * h) - below) * 0.5;
                }
            }
        });
    }

    /// The air carries its own speed and heat along: looked up where each cell's air came from, there
    /// and back again, and what that loses is put back (MacCormack), within what was there.
    fn carried(&mut self) {
        let n = self.n;
        let [w, h, _] = n;
        let v = &self.v;
        let look = Look::new(v, n);
        let mid = |i: usize, z: usize| F4::of(&[(i % w) as f32 + 0.5, (i / w) as f32 + 0.5, z as f32 + 0.5, 0.]);
        // Half a step by its own speed, then the whole by the speed there.
        self.other.par_chunks_mut(w * h).zip(self.from.par_chunks_mut(w * h)).enumerate().for_each(|(z, (out, from))| {
            for (i, (c, q)) in out.iter_mut().zip(from).enumerate() {
                let p = mid(i, z);
                let at = p.sub(look.at4(p.sub(F4::of(&v[z * w * h + i]).mul(F4::all(0.5)))));
                (*c, *q) = (look.at4(at).to(), at.to());
            }
        });
        let (there, from) = (&self.other, &self.from);
        let again = Look::new(there, n);
        let top = n.map(|n| n as f32);
        self.third.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            for (i, c) in out.iter_mut().enumerate() {
                let (p, k) = (mid(i, z), z * w * h + i);
                let own = F4::of(&v[k]);
                let back = again.at4(p.add(look.at4(p.add(own.mul(F4::all(0.5))))));
                let q = &from[k];
                let (lo, hi) = look.range(F4::of(q));
                *c = F4::of(&there[k]).add(own.sub(back).mul(F4::all(0.5))).max(lo).min(hi).to();
                // Air drawn in from outside is cold.
                if (0..3).any(|k| q[k] < 0. || q[k] > top[k]) {
                    c[3] = 0.;
                }
            }
        });
        std::mem::swap(&mut self.v, &mut self.third);
    }
}

/// Each cell towards the mean of its six neighbours, less what flows together there. Outside is no
/// pressure at all, but under a closed floor, where it is as in the cell.
fn smooth(l: &mut Level, times: usize, open: bool) {
    const W: f32 = 0.86;
    let [w, h, d] = l.n;
    for _ in 0..times {
        let (p, b) = (&l.p, &l.b);
        l.t.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            let base = z * w * h;
            for y in 0..h {
                let i = base + y * w;
                let row = &p[i..i + w];
                let none = [0f32; 512];
                let (south, north) = (if y > 0 { &p[i - w..i] } else { &none[..w] }, if y + 1 < h { &p[i + w..i + 2 * w] } else { &none[..w] });
                let below = if z > 0 { &p[i - w * h..i - w * h + w] } else if open { &none[..w] } else { row };
                let above = if z + 1 < d { &p[i + w * h..i + w * h + w] } else { &none[..w] };
                let (o, b) = (&mut out[y * w..(y + 1) * w], &b[i..i + w]);
                for x in 0..w {
                    let (l, r) = (if x > 0 { row[x - 1] } else { 0. }, if x + 1 < w { row[x + 1] } else { 0. });
                    let sum = l + r + south[x] + north[x] + below[x] + above[x];
                    o[x] = row[x] + ((sum - b[x]) / 6. - row[x]) * W;
                }
            }
        });
        std::mem::swap(&mut l.p, &mut l.t);
    }
}

/// One round over the grids: smoothed, what is left asked of the next coarser, and its answer put back.
fn cycle(levels: &mut [Level], open: bool) {
    let [l, rest @ ..] = levels else { return };
    if rest.is_empty() {
        smooth(l, 24, open);
        return;
    }
    smooth(l, 3, open);
    let [w, h, d] = l.n;
    let id = |x: usize, y: usize, z: usize| x + w * (y + h * z);
    {
        let (p, b) = (&l.p, &l.b);
        l.t.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            for y in 0..h {
                for x in 0..w {
                    let i = id(x, y, z);
                    let g = |inside: bool, j: usize| if inside { p[j] } else { 0. };
                    let below = if z > 0 { p[i - w * h] } else if open { 0. } else { p[i] };
                    let sum = g(x > 0, i.wrapping_sub(1)) + g(x + 1 < w, i + 1) + g(y > 0, i.wrapping_sub(w)) + g(y + 1 < h, i + w) + below + g(z + 1 < d, i + w * h);
                    out[x + y * w] = b[i] - (sum - 6. * p[i]);
                }
            }
        });
    }
    {
        let c = &mut rest[0];
        let [cw, ch, _] = c.n;
        let r = &l.t;
        c.p.iter_mut().for_each(|p| *p = 0.);
        c.b.par_chunks_mut(cw * ch).enumerate().for_each(|(z, out)| {
            for (i, o) in out.iter_mut().enumerate() {
                let (x, y) = (i % cw * 2, i / cw * 2);
                let mut s = 0.;
                for k in 0..8 {
                    s += r[id(x + (k & 1), y + (k >> 1 & 1), z * 2 + (k >> 2))];
                }
                *o = s * 0.5;
            }
        });
    }
    cycle(rest, open);
    {
        let c = &rest[0];
        let [cw, ch, cd] = c.n;
        // Three quarters of the coarse cell a fine one is in, a quarter of the next, each way.
        let near = |x: usize, n: usize| -> (usize, Option<usize>) { let i = x / 2; (i, if x.is_multiple_of(2) { i.checked_sub(1) } else { Some(i + 1).filter(|i| *i < n) }) };
        l.p.par_chunks_mut(w * h).enumerate().for_each(|(z, out)| {
            let (z0, z1) = near(z, cd);
            for y in 0..h {
                let (y0, y1) = near(y, ch);
                for x in 0..w {
                    let (x0, x1) = near(x, cw);
                    let at = |x: Option<usize>, y: Option<usize>, z: Option<usize>| match (x, y, z) { (Some(x), Some(y), Some(z)) => c.p[x + cw * (y + ch * z)], _ => 0. };
                    let line = |y: Option<usize>, z: Option<usize>| at(Some(x0), y, z) * 0.75 + at(x1, y, z) * 0.25;
                    let face = |z: Option<usize>| line(Some(y0), z) * 0.75 + line(y1, z) * 0.25;
                    let z1 = if z == 0 && !open { Some(z0) } else { z1 };
                    out[x + y * w] += face(Some(z0)) * 0.75 + face(z1) * 0.25;
                }
            }
        });
    }
    smooth(l, 3, open);
}

/// A small box of whirling air that meets itself on all sides, of speed 1 on average: what stirs a
/// flow finer than its cells. It has no more in than out anywhere, being the curl of a field.
pub struct Stir {
    side: usize,
    v: Vec<Cell>,
}

impl Stir {
    pub fn new(seed: u32) -> Stir {
        const N: usize = 32;
        let id = |x: usize, y: usize, z: usize| (x % N) + N * ((y % N) + N * (z % N));
        let mut a: Vec<Cell> = (0..N * N * N).map(|i| {
            let r = |k: u32| crate::render::sample::hash(i as u32 ^ crate::render::sample::hash(seed ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32 - 0.5;
            [r(1), r(2), r(3), 0.]
        }).collect();
        // Made soft, so that its whirls are some four cells across.
        for step in [1, 1, N, N, N * N, N * N] {
            let (x, y, z) = (step % N, step / N % N, step / N / N);
            a = (0..N * N * N).map(|i| {
                let (px, py, pz) = (i % N, i / N % N, i / N / N);
                let (l, m, r) = (a[id(px + N - x, py + N - y, pz + N - z)], a[i], a[id(px + x, py + y, pz + z)]);
                std::array::from_fn(|k| l[k] * 0.25 + m[k] * 0.5 + r[k] * 0.25)
            }).collect();
        }
        let mut v: Vec<Cell> = (0..N * N * N).map(|i| {
            let (x, y, z) = (i % N, i / N % N, i / N / N);
            let d = |axis: usize, k: usize| {
                let o = [(axis == 0) as usize, (axis == 1) as usize, (axis == 2) as usize];
                a[id(x + o[0], y + o[1], z + o[2])][k] - a[id(x + N - o[0], y + N - o[1], z + N - o[2])][k]
            };
            [d(1, 2) - d(2, 1), d(2, 0) - d(0, 2), d(0, 1) - d(1, 0), 0.]
        }).collect();
        let all = (v.iter().map(|c| c[0] * c[0] + c[1] * c[1] + c[2] * c[2]).sum::<f32>() / v.len() as f32).sqrt().max(1e-9);
        v.iter_mut().for_each(|c| *c = c.map(|x| x / all));
        Stir { side: N, v }
    }

    #[inline(always)]
    pub fn at(&self, p: [f32; 3]) -> [f32; 3] {
        // A box of a power of two repeats by its last bits; first moved up, so that there is no less than 0.
        let m = self.side - 1;
        let q = F4::of(&[p[0] + 4096., p[1] + 4096., p[2] + 4096., 0.]).max(F4::all(0.));
        let (i, w) = q.whole();
        let f = q.sub(w).to();
        let i = i.map(|x| x as usize);
        let (a, b) = ([i[0] & m, i[1] & m, i[2] & m], [(i[0] + 1) & m, (i[1] + 1) & m, (i[2] + 1) & m]);
        let c = |x: usize, y: usize, z: usize| F4::of(&self.v[x + self.side * (y + self.side * z)]);
        let (fx, fy) = (F4::all(f[0]), F4::all(f[1]));
        let face = |z: usize| c(a[0], a[1], z).mix(c(b[0], a[1], z), fx).mix(c(a[0], b[1], z).mix(c(b[0], b[1], z), fx), fy);
        let r = face(a[2]).mix(face(b[2]), F4::all(f[2])).to();
        [r[0], r[1], r[2]]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn apart(f: &Flow) -> f32 {
        let [w, h, d] = f.n;
        let id = |x: usize, y: usize, z: usize| x + w * (y + h * z);
        let (mut s, mut c) = (0., 0.);
        for z in 2..d - 2 {
            for y in 2..h - 2 {
                for x in 2..w - 2 {
                    let e = (f.v[id(x + 1, y, z)][0] - f.v[id(x - 1, y, z)][0] + f.v[id(x, y + 1, z)][1] - f.v[id(x, y - 1, z)][1] + f.v[id(x, y, z + 1)][2] - f.v[id(x, y, z - 1)][2]) * 0.5;
                    s += e * e;
                    c += 1.;
                }
            }
        }
        (s / c as f32).sqrt()
    }

    #[test]
    fn hot_air_rises_and_none_is_squeezed() {
        let run = || {
            let mut f = Flow::new([32, 32, 48], false);
            for _ in 0..40 {
                f.each(|p, c| if (p[0] - 16.).hypot(p[1] - 16.) < 4. && p[2] < 5. { c[3] = 1. });
                f.step(&Push { rise: 0.06, curl: 0.1, cool: 0.005, drag: 0.002, wind: [0.; 3] });
            }
            f
        };
        let f = run();
        let top = f.v.iter().map(|c| c[2]).fold(0., f32::max);
        assert!((0.4..4.).contains(&top), "{top} cells a step");
        assert!(apart(&f) < 0.03, "{}", apart(&f));
        // Heat went up with it.
        let high = f.v[32 * 32 * 12..].iter().map(|c| c[3]).fold(0., f32::max);
        assert!(high > 0.1, "{high}");
        assert!(f.v.iter().flatten().all(|x| x.is_finite()));
        let one = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(run);
        assert!(one.v == f.v, "the same on one thread");
    }

    #[test]
    fn a_stir_is_even_and_meets_itself() {
        let s = Stir::new(3);
        let a = s.at([31.9, 5., 7.]);
        let b = s.at([-0.1, 5., 7.]);
        assert!(a.iter().zip(b).all(|(a, b)| (a - b).abs() < 1e-4));
        let all: f32 = (0..500).map(|i| { let v = s.at([i as f32 * 0.37, i as f32 * 0.73, i as f32 * 0.11]); v.iter().map(|x| x * x).sum::<f32>() }).sum::<f32>() / 500.;
        assert!((0.3..1.5).contains(&all), "{all}");
    }
}

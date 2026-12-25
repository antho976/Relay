//! Hair as a picture sees it: strands as lines with a width, in a tree of their own, and the way light goes on from
//! one: off its outside, through it, and round its inside and back (Marschner 2003, as Chiang 2016 has it).
//!
//! Light goes through very many hairs before it is done. Followed one by one that is slow and full of specks, so
//! what has gone through other hairs first is reckoned (Zinke 2008): how many lie on the way is read off a grid of
//! how dense the hair is, and how light spreads and is stained by as many is known beforehand. With `exact` each
//! hair is met; a test holds the one to the other.

use super::material::{Material, Strips};
use super::scene::{packed, unpacked};
use crate::groom::{ease, mix, Look, Strands, Tint};
use std::sync::Arc;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;
use std::f32::consts::{PI, TAU};

/// A strand's parts each in one of four lanes: where they begin and end, how thick, and which they are.
#[derive(Clone, Copy)]
struct Pack {
    a: [[f32; 4]; 3],
    b: [[f32; 4]; 3],
    r: [f32; 4],
    id: [u32; 4],
    /// The way the strand goes at each end, so that it is round where its parts are not; and how much of it this is.
    ways: [[u32; 4]; 2],
    span: [f32; 4],
}

#[derive(Clone, Copy)]
struct Node {
    lo: [[f32; 4]; 3],
    hi: [[f32; 4]; 3],
    to: [u32; 4],
}

const LEAF: u32 = 1 << 31;
const NONE: u32 = u32::MAX;
/// Bits of a part's number that say how far along its strand it is.
const ALONG: u32 = 12;

/// Where a ray met a strand: how far off, which, how far along it from its root, how far from its middle to the side
/// (-1 to 1), and the way it goes.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Meets {
    pub t: f32,
    pub strand: u32,
    pub along: f32,
    pub h: f32,
    pub way: V3,
    pub wide: f32,
}

/// What each strand has of its own, and the groom it is of.
#[derive(Clone, Copy)]
struct Own {
    groom: u16,
    tint: Tint,
}

/// A thing of a picture that has strips of hair on it ([`super::material::Strips`]): they say how dense it is, as strands do.
pub struct Sheaf<'a> {
    pub mesh: &'a Mesh,
    pub xf: Xf,
    pub mats: &'a [Material],
}

/// The hair a strip shows where a ray met it: of which kind, its colour, and the light it gives itself.
#[derive(Debug, Clone, Copy)]
pub struct Shown {
    pub kind: u32,
    pub color: V3,
    pub glow: V3,
}

/// What a groom's strands are like.
pub struct Kind {
    look: Look,
    thin: f32,
    lobes: Lobes,
    /// How a hair spreads and keeps light, by how dark it is and how slanted it is met.
    table: Vec<Spread>,
}

pub struct Hair {
    nodes: Vec<Node>,
    packs: Vec<Pack>,
    own: Vec<Own>,
    kinds: Vec<Kind>,
    named: Vec<Strips>,
    grid: Grid,
    /// Each ray meets each hair: slow, and to check against.
    pub exact: bool,
}

/// One groom's strands put where they are drawn.
pub struct Tress<'a> {
    pub strands: &'a Strands,
    pub look: &'a Look,
    /// Each strand's own colour, by its number; empty where all are of the look's.
    pub tones: &'a [V3],
    pub seed: u32,
    /// The large lock each strand is of, for streaks.
    pub lock: &'a [u32],
    /// How much it is by itself, 0 for a full head of hair and 1 for a brow.
    pub thin: f32,
}

/// What a groom's strands are like, wherever they lie: as [`Tress`] has it.
pub struct Looks<'a> {
    pub look: &'a Look,
    pub tones: &'a [V3],
    pub seed: u32,
    pub thin: f32,
}

/// How dense hair is, a cell each: the shade a metre of it throws, and the way it goes there.
#[derive(Clone)]
struct Grid {
    lo: V3,
    cell: f32,
    n: [usize; 3],
    at: Vec<[f32; 4]>,
    /// How much of the light a place sends out all round gets out of the hair.
    open: Vec<f32>,
}

/// Of light that meets a hair: how much goes on ahead and how much comes back, and how far each strays along it.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct Spread {
    pub on: f32,
    pub back: f32,
    pub on_wide: f32,
    pub back_wide: f32,
}

/// How smooth a hair is, along it and round it.
#[derive(Debug, Clone, Copy)]
pub struct Lobes {
    v: [f32; 4],
    s: f32,
    round: f32,
    tilt: [[f32; 2]; 3],
    /// How much of what a smooth hair would throw off its outside this one does: its scales let the rest in.
    glance: f32,
}

const IOR: f32 = 1.55;
/// How much of a colour's strength one hair has of what a head of them is to have.
const STAIN: f32 = 0.84;
const GLANCE: f32 = 0.5;
const DARKS: usize = 40;
const SLANTS: usize = 12;

fn lum(c: V3) -> f32 { c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722 }

/// Schlick would be too light at the edge of so thin a thing: the whole of Fresnel.
fn fresnel(c: f32) -> f32 {
    let c = c.clamp(0., 1.);
    let s2 = (1. - c * c) / (IOR * IOR);
    let t = (1. - s2).max(0.).sqrt();
    let a = (IOR * c - t) / (IOR * c + t);
    let b = (c - IOR * t) / (c + IOR * t);
    (a * a + b * b) / 2.
}

/// The first Bessel function's logarithm, whole.
fn log_i0(x: f32) -> f32 {
    if x > 12. { return x + 0.5 * (-(TAU).ln() + (1. / x).ln() + 1. / (8. * x)) }
    let (mut sum, mut x2i, mut fact, mut four) = (0f32, 1f32, 1f32, 1f32);
    for i in 0..10 {
        if i > 1 { fact *= i as f32 }
        sum += x2i / (four * fact * fact);
        x2i *= x * x;
        four *= 4.;
    }
    sum.ln()
}

/// How much light goes from one slant to another along a hair that strays by `v`.
fn along(cos_i: f32, cos_o: f32, sin_i: f32, sin_o: f32, v: f32) -> f32 {
    let a = cos_i * cos_o / v;
    let b = sin_i * sin_o / v;
    if v <= 0.1 {
        (log_i0(a) - b - 1. / v + std::f32::consts::LN_2 + (1. / (2. * v)).ln()).exp()
    } else {
        ((-b).exp() * log_i0(a).exp()) / ((1. / v).sinh() * 2. * v)
    }
}

fn whole(x: f32, s: f32) -> f32 { 1. / (1. + (-x / s).exp()) }

/// How much light goes round a hair by an angle from where it would.
fn about(x: f32, s: f32) -> f32 {
    let x = x.abs();
    let e = (-x / s).exp();
    e / (s * (1. + e) * (1. + e)) / (whole(PI, s) - whole(-PI, s))
}

fn turned(mut x: f32) -> f32 {
    while x > PI { x -= TAU }
    while x < -PI { x += TAU }
    x
}

/// How far round a ray comes out that was turned back `p` times in it.
fn round(p: usize, into: f32, within: f32) -> f32 { 2. * p as f32 * within - 2. * into + p as f32 * PI }

impl Lobes {
    pub fn new(rough: f32, uneven: f32) -> Lobes {
        let v0 = (0.726 * rough + 0.812 * rough * rough + 3.7 * rough.powi(20)).powi(2);
        let s = (PI / 8.).sqrt() * (0.265 * uneven + 1.194 * uneven * uneven + 5.372 * uneven.powi(22));
        // The scales on a hair stand off it by two degrees, toward the tip.
        let mut tilt = [[0f32; 2]; 3];
        tilt[0] = [2f32.to_radians().sin(), 2f32.to_radians().cos()];
        for i in 1..3 { let [a, b] = tilt[i - 1]; tilt[i] = [2. * b * a, b * b - a * a] }
        Lobes { v: [v0, 0.25 * v0, 4. * v0, 4. * v0], s: s.max(0.01), round: 1., tilt, glance: 1. }
    }

    /// Of the light a hair met at `h` gives: how much by its outside, through it, and back round its inside, and the rest.
    fn shares(&self, cos_o: f32, sin_o: f32, h: f32, dark: V3) -> ([V3; 4], f32, f32) {
        let cos_g = (1. - h * h).max(0.).sqrt();
        let sin_t = sin_o / IOR;
        let cos_t = (1. - sin_t * sin_t).max(0.).sqrt();
        let e = (IOR * IOR - sin_o * sin_o).max(0.).sqrt() / cos_o.max(1e-4);
        let sin_gt = (h / e).clamp(-1., 1.);
        let cos_gt = (1. - sin_gt * sin_gt).max(0.).sqrt();
        let go: V3 = dark.map(|d| (-d * 2. * cos_gt / cos_t.max(1e-4)).exp());
        let f = fresnel(cos_o * cos_g);
        let off = f * self.glance;
        let a1 = go.map(|t| (1. - off) * (1. - f) * t);
        let a2: V3 = std::array::from_fn(|k| a1[k] * go[k] * f);
        let rest: V3 = std::array::from_fn(|k| a2[k] * f * go[k] / (1. - go[k] * f).max(1e-4));
        ([[off; 3], a1, a2, rest], h.clamp(-1., 1.).asin(), sin_gt.asin())
    }

    /// The slant light comes out at for each part, by its scales.
    fn slanted(&self, p: usize, sin_o: f32, cos_o: f32) -> (f32, f32) {
        let (s, c) = match p {
            0 => (sin_o * self.tilt[1][1] - cos_o * self.tilt[1][0], cos_o * self.tilt[1][1] + sin_o * self.tilt[1][0]),
            1 => (sin_o * self.tilt[0][1] + cos_o * self.tilt[0][0], cos_o * self.tilt[0][1] - sin_o * self.tilt[0][0]),
            2 => (sin_o * self.tilt[2][1] + cos_o * self.tilt[2][0], cos_o * self.tilt[2][1] - sin_o * self.tilt[2][0]),
            _ => (sin_o, cos_o),
        };
        (s, c.abs())
    }

    /// How much of the light from `i` a hair sends to `o`, both seen from it with its own way first; its slant is in
    /// it. `more`: how much further than its own it strays, for light that has been through others.
    pub fn answer(&self, o: V3, i: V3, h: f32, dark: V3, more: f32) -> V3 {
        let (sin_o, sin_i) = (o[0].clamp(-1., 1.), i[0].clamp(-1., 1.));
        let (cos_o, cos_i) = ((1. - sin_o * sin_o).sqrt(), (1. - sin_i * sin_i).sqrt());
        let phi = i[2].atan2(i[1]) - o[2].atan2(o[1]);
        let (ap, into, within) = self.shares(cos_o, sin_o, h, dark);
        let mut out = [0f32; 3];
        for p in 0..4 {
            let (s, c) = self.slanted(p, sin_o, cos_o);
            let m = along(cos_i, c, sin_i, s, self.v[p] + more);
            let n = if p < 3 { about(turned(phi - round(p, into, within)), self.s) } else { 1. / TAU };
            (0..3).for_each(|k| out[k] += m * ap[p][k] * n);
        }
        out
    }

    /// A way light goes on from it, and what of it does, for the chance it had.
    fn bounce(&self, o: V3, h: f32, dark: V3, pick: f32, u: [f32; 3]) -> (V3, V3) {
        let sin_o = o[0].clamp(-1., 1.);
        let cos_o = (1. - sin_o * sin_o).sqrt();
        let (ap, into, within) = self.shares(cos_o, sin_o, h, dark);
        let w = ap.map(lum);
        let sum: f32 = w.iter().sum::<f32>().max(1e-9);
        let (mut p, mut x) = (3, pick * sum);
        for (k, v) in w.iter().enumerate() { if x < *v { p = k; break } x -= v }
        let (s, c) = self.slanted(p, sin_o, cos_o);
        let v = self.v[p];
        let cos_t = 1. + v * (u[0].max(1e-5) + (1. - u[0].max(1e-5)) * (-2. / v).exp()).ln();
        let sin_t = (1. - cos_t * cos_t).max(0.).sqrt();
        let sin_i = (-cos_t * s + sin_t * (TAU * u[1]).cos() * c).clamp(-1., 1.);
        let cos_i = (1. - sin_i * sin_i).sqrt();
        let dphi = if p < 3 {
            let k = whole(PI, self.s) - whole(-PI, self.s);
            let x = -self.s * (1. / (u[2] * k + whole(-PI, self.s)).clamp(1e-6, 1. - 1e-6) - 1.).ln();
            round(p, into, within) + x.clamp(-PI, PI)
        } else { TAU * u[2] };
        let phi = o[2].atan2(o[1]) + dphi;
        let i = [sin_i, cos_i * phi.cos(), cos_i * phi.sin()];
        // All its parts could have sent it there.
        let (mut f, mut pdf) = ([0f32; 3], 0f32);
        for q in 0..4 {
            let (s, c) = self.slanted(q, sin_o, cos_o);
            let m = along(cos_i, c, sin_i, s, self.v[q]);
            let n = if q < 3 { about(turned(dphi - round(q, into, within)), self.s) } else { 1. / TAU };
            (0..3).for_each(|k| f[k] += m * n * ap[q][k]);
            pdf += m * n * w[q] / sum;
        }
        (i, if pdf > 1e-9 { f.map(|x| x / pdf) } else { [0.; 3] })
    }

    /// How a hair so dark, met at so much of a slant, spreads light: the mean over all of its width.
    fn spread(&self, dark: f32, sin_o: f32) -> Spread {
        const N: usize = 32;
        let cos_o = (1. - sin_o * sin_o).sqrt();
        let mut out = Spread::default();
        for i in 0..N {
            let h = (i as f32 + 0.5) / N as f32 * 2. - 1.;
            let (ap, into, within) = self.shares(cos_o, sin_o, h, [dark; 3]);
            for (p, a) in ap.iter().enumerate() {
                // What comes out within a quarter turn of where it was seen from goes back.
                let near = if p < 3 {
                    let mid = turned(round(p, into, within));
                    let k = whole(PI, self.s) - whole(-PI, self.s);
                    let part = |a: f32, b: f32| (whole(b.clamp(-PI, PI), self.s) - whole(a.clamp(-PI, PI), self.s)) / k;
                    [-TAU, 0., TAU].iter().map(|t| part(-PI / 2. - mid + t, PI / 2. - mid + t)).sum::<f32>().clamp(0., 1.)
                } else { 0.5 };
                let (b, f) = (a[0] * near / N as f32, a[0] * (1. - near) / N as f32);
                out.on += f;
                out.back += b;
                out.on_wide += f * self.v[p];
                out.back_wide += b * self.v[p];
            }
        }
        out.on_wide /= out.on.max(1e-6);
        out.back_wide /= out.back.max(1e-6);
        out
    }

    fn table(&self) -> Vec<Spread> {
        (0..DARKS * SLANTS).into_par_iter().map(|i| {
            let (d, s) = (i % DARKS, i / DARKS);
            let x = d as f32 / DARKS as f32;
            self.spread(3. * x * x / (1. - x), (s as f32 / (SLANTS - 1) as f32 * 1.45).sin())
        }).collect()
    }
}

/// How dark a hair is within for a mass of such hair to be seen in a colour (Chiang 2016). A head's hair is no mass:
/// light comes through it and shines on it, and a colour picked from a picture has that in it. So dark hair is darker.
/// `thin`: hair with few others behind it, a brow or a beard, has to be as dark by itself.
/// Where little light gets, it has been through more hairs and is stained by each: so that hair is of its colour in the
/// mean, and not mustard in its shade, one hair has a little less of it.
fn darkness(c: V3, uneven: f32, thin: f32) -> V3 {
    let l = lum(c).max(1e-6);
    let c = mul(c.map(|x| (x.max(0.) / l).powf(STAIN) * l), 0.6 + 0.4 * l);
    let k = darkens(uneven, thin);
    c.map(|c| (c.clamp(0.002, 0.985).ln() / k).powi(2))
}

/// What each hair leaves of the light on its way to what lies under it. Half as strongly stained as it goes on in hair, or
/// a scalp under brown hair would glow like a coal.
fn under(on: V3) -> V3 { let l = lum(on); on.map(|x| 0.92 * mix(x, l, 0.5)) }

/// What that is reckoned by for hair like it: the card has it in its list.
fn darkens(b: f32, thin: f32) -> f32 {
    (5.969 - 0.215 * b + 2.532 * b * b - 10.73 * b.powi(3) + 5.574 * b.powi(4) + 0.245 * b.powi(5)) / mix(1., 2.8, thin).sqrt()
}

impl Kind {
    fn new(look: &Look, thin: f32) -> Kind {
        let shine = look.shine.max(0.05);
        let rough = (0.23 / shine.powf(0.6) * (1. - 0.45 * look.wet)).clamp(0.08, 0.7);
        let uneven = (0.32 * (1. - 0.45 * look.wet)).clamp(0.12, 0.6);
        let mut lobes = Lobes::new(rough, uneven);
        lobes.round = uneven;
        // As much as all of it, and light brown hair is grey wherever it is lit.
        lobes.glance = mix(GLANCE * look.shine, 1., look.wet).clamp(0., 1.);
        Kind { table: lobes.table(), lobes, look: look.clone(), thin }
    }

    fn at(&self, dark: f32, sin: f32) -> Spread {
        // The one that goes with 3 x x / (1 - x).
        let x = ((dark * dark + 12. * dark).sqrt() - dark) / 6. * DARKS as f32;
        let y = sin.abs().min(1.).asin() / 1.45 * (SLANTS - 1) as f32;
        let (i, j) = ((x as usize).min(DARKS - 2), (y as usize).min(SLANTS - 2));
        let (u, v) = ((x - i as f32).min(1.), (y - j as f32).min(1.));
        let g = |a: usize, b: usize| self.table[b * DARKS + a];
        let one = |f: fn(&Spread) -> f32| mix(mix(f(&g(i, j)), f(&g(i + 1, j)), u), mix(f(&g(i, j + 1)), f(&g(i + 1, j + 1)), u), v);
        Spread { on: one(|s| s.on), back: one(|s| s.back), on_wide: one(|s| s.on_wide), back_wide: one(|s| s.back_wide) }
    }
}

impl Grid {
    fn of(tresses: &[Tress], sheaves: &[Sheaf]) -> Grid {
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        let mut about = |p: &V3| for k in 0..3 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) };
        for t in tresses { t.strands.at.iter().for_each(&mut about) }
        #[allow(clippy::type_complexity)]
        let strips: Vec<Vec<([V3; 3], [[f32; 2]; 3], &Material, f32)>> = sheaves.iter().map(Sheaf::strips).collect();
        for (t, ..) in strips.iter().flatten() { t.iter().for_each(&mut about) }
        let size = sub(hi, lo).map(|x| x.max(1e-5));
        // Fine enough for a lock to shade the next, and no more than some millions of cells.
        let long = size[0].max(size[1]).max(size[2]);
        // What strips say is no finer than they are.
        let (parts, room) = if tresses.is_empty() { (200., 6e5) } else { (400., 2.5e6) };
        let cell = (long / parts).max((size[0] * size[1] * size[2] / room).cbrt());
        // Room at its edges, as each part is shared out among the cells round it.
        let lo = lo.map(|x| x - cell);
        let n = size.map(|s| (s / cell).ceil() as usize + 3);
        let mut at = vec![[0f32; 4]; n[0] * n[1] * n[2]];
        // Some layers a thread, each of which goes through all hair in the same order: a cell's sum is the same however many there are.
        let layers = n[2].div_ceil(rayon::current_num_threads().clamp(1, 16)).max(1);
        at.par_chunks_mut(layers * n[0] * n[1]).enumerate().for_each(|(slab, at)| {
            let (from, to) = (slab * layers, slab * layers + at.len() / (n[0] * n[1]));
            // Whether any of what lies between two heights is shared out here.
            let here = |a: f32, b: f32| { let z = |x: f32| (x - lo[2]) / cell - 0.5; z(a.min(b)) <= to as f32 && z(a.max(b)) >= from as f32 - 2. || to + 2 > n[2] || from < 2 };
            // So much shade, thrown by what goes a way, at a place: shared out among the cells round it.
            let mut put = |q: V3, shade: f32, way: V3| {
                let x: V3 = std::array::from_fn(|k| ((q[k] - lo[k]) / cell - 0.5).clamp(0., (n[k] - 2) as f32));
                let b = x.map(|x| x as usize);
                if b[2] >= to || b[2] + 1 < from { return }
                for o in 0..8 {
                    let o = [o & 1, o >> 1 & 1, o >> 2];
                    if !(from..to).contains(&(b[2] + o[2])) { continue }
                    let w: f32 = (0..3).map(|k| { let f = x[k] - b[k] as f32; if o[k] == 1 { f } else { 1. - f } }).product::<f32>() * shade;
                    let c = &mut at[((b[2] + o[2] - from) * n[1] + b[1] + o[1]) * n[0] + b[0] + o[0]];
                    c[0] += w;
                    (0..3).for_each(|k| c[k + 1] += w * way[k]);
                }
            };
            for t in tresses {
                for (s, w) in t.strands.at.chunks_exact(t.strands.n).zip(&t.strands.wide) {
                    for (i, p) in s.windows(2).enumerate() {
                        if !here(p[0][2], p[1][2]) { continue }
                        let d = sub(p[1], p[0]);
                        let l = len(d);
                        if l <= 0. { continue }
                        let many = (l / (0.6 * cell)).ceil().max(1.);
                        let shade = 2. * w * tapered((i as f32 + 0.5) / (t.strands.n - 1) as f32) * l / many;
                        for k in 0..many as usize {
                            let q = add(p[0], mul(d, (k as f32 + 0.5) / many));
                            put(q, shade, mul(d, 1. / l));
                        }
                    }
                }
            }
            for (t, uv, m, dense) in strips.iter().flatten() {
                let (e, g) = (sub(t[1], t[0]), sub(t[2], t[0]));
                let area = len(cross(e, g)) / 2.;
                let Some([across, down]) = runs(t, uv) else { continue };
                let many = (area / (0.4 * cell * cell)).ceil().clamp(1., 64.);
                for k in 0..many as u32 {
                    // Evenly over it, by the two shares that fill a plane best.
                    let (mut u, mut v) = ((0.5 + 0.754_877_7 * k as f32).fract(), (0.5 + 0.569_840_3 * k as f32).fract());
                    if u + v > 1. { (u, v) = (1. - u, 1. - v) }
                    let w: [f32; 2] = std::array::from_fn(|i| uv[0][i] * (1. - u - v) + uv[1][i] * u + uv[2][i] * v);
                    put(add(t[0], add(mul(e, u), mul(g, v))), area / many * dense * m.there(w), m.runs(w, across, down));
                }
            }
        });
        let room = cell * cell * cell;
        at.par_iter_mut().for_each(|c| {
            if c[0] > 0. {
                let k = 1. / c[0];
                *c = [c[0] / room, c[1] * k, c[2] * k, c[3] * k];
            }
        });
        let open = opened(&at, n, cell);
        past_nothing(&mut at, n);
        Grid { lo, cell, n, at, open }
    }

    fn openness(&self, p: V3) -> f32 {
        let c: [usize; 3] = std::array::from_fn(|k| (((p[k] - self.lo[k]) / self.cell).max(0.) as usize).min(self.n[k] - 1));
        self.open[(c[2] * self.n[1] + c[1]) * self.n[0] + c[0]]
    }

    /// How many hairs a ray goes through, up to a distance; `luck` where in the first cell it is looked.
    fn through(&self, o: V3, d: V3, far: f32, luck: f32) -> f32 {
        let hi: V3 = std::array::from_fn(|k| self.lo[k] + self.n[k] as f32 * self.cell);
        let (mut a, mut b) = (0f32, far);
        for k in 0..3 {
            let i = 1. / d[k];
            let (x, y) = ((self.lo[k] - o[k]) * i, (hi[k] - o[k]) * i);
            (a, b) = (a.max(x.min(y)), b.min(x.max(y)));
        }
        if a.is_nan() || b.is_nan() || a >= b { return 0. }
        let step = self.cell;
        let mut t = a + step * luck;
        // Looked at a little aside, another way each time, so that its cells do not show.
        let aside = |k: f32| ((luck * k).fract() - 0.5) * step;
        let o: V3 = [o[0] + aside(17.31), o[1] + aside(43.73), o[2] + aside(97.13)];
        let (mut sum, per) = (0., 1. / self.cell);
        while t < b {
            let c: [usize; 3] = std::array::from_fn(|k| (((o[k] + d[k] * t - self.lo[k]) * per) as usize).min(self.n[k] - 1));
            let g = &self.at[(c[2] * self.n[1] + c[1]) * self.n[0] + c[0]];
            if g[0] > 0. {
                let s = dot(d, [g[1], g[2], g[3]]);
                sum += g[0] * (1. - s * s).max(0.).sqrt();
                // Past this nothing is left of the light.
                if sum * step > 40. { break }
                t += step;
            } else { t += step * g[1].max(1.) }
        }
        sum * step
    }
}

/// Tells each cell with nothing in it, in the place of a way, how many cells off the nearest is that has something: no way
/// leads to one in fewer steps, so a ray need not look at those between.
fn past_nothing(at: &mut [[f32; 4]], n: [usize; 3]) {
    let mut far: Vec<u8> = at.iter().map(|c| if c[0] > 0. { 0 } else { u8::MAX }).collect();
    let (row, sheet) = (n[0] as isize, (n[0] * n[1]) as isize);
    let before: Vec<([isize; 3], isize)> = (-1..=0).flat_map(|z| (-1..=1).flat_map(move |y| (-1..=1).map(move |x| [x, y, z]))).filter(|[x, y, z]| (*z, *y, *x) < (0, 0, 0)).map(|o| (o, o[2] * sheet + o[1] * row + o[0])).collect();
    // Once from each end: every shortest way is made of steps to a cell's neighbours, those gone through before it first.
    for sign in [1isize, -1] {
        for k in 0..far.len() {
            let i = if sign > 0 { k } else { far.len() - 1 - k };
            if far[i] <= 1 { continue }
            let p = [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])];
            let inner = (0..3).all(|k| p[k] > 0 && p[k] + 1 < n[k]);
            let least = before.iter().filter(|(o, _)| inner || (0..3).all(|k| (p[k] as isize + sign * o[k]) >= 0 && (p[k] as isize + sign * o[k]) < n[k] as isize)).map(|(_, by)| far[(i as isize + sign * by) as usize]).min().unwrap_or(u8::MAX);
            far[i] = far[i].min(least.saturating_add(1));
        }
    }
    at.par_iter_mut().zip(far).filter(|x| x.1 > 0).for_each(|(c, f)| c[1] = f as f32);
}

/// Of each cell, how much light gets out along the axes, the mean of the six ways.
fn opened(at: &[[f32; 4]], n: [usize; 3], cell: f32) -> Vec<f32> {
    let step = [1, n[0], n[0] * n[1]];
    // Half of what is met turns it round, so much more is needed to hold it.
    let left = |met: f32| 1. / (1. + 0.73 * met);
    let mut out = vec![0f32; at.len()];
    // Along x and y a sheet of z at a time, along z a row of x at a time.
    out.par_chunks_mut(step[2]).enumerate().for_each(|(z, sheet)| {
        let from = &at[z * step[2]..(z + 1) * step[2]];
        for (k, other) in [(0, 1), (1, 0)] {
            for i in 0..n[other] {
                let cell_at = |j: usize| i * step[other] + j * step[k];
                for back in [false, true] {
                    let mut met = 0.;
                    for j in 0..n[k] {
                        let c = cell_at(if back { n[k] - 1 - j } else { j });
                        let own = from[c][0] * cell * 0.785;
                        sheet[c] += left(met + own * 0.5) / 6.;
                        met += own;
                    }
                }
            }
        }
    });
    for back in [false, true] {
        let mut met = vec![0f32; step[2]];
        for j in 0..n[2] {
            let z = if back { n[2] - 1 - j } else { j };
            let (from, to) = (&at[z * step[2]..(z + 1) * step[2]], &mut out[z * step[2]..(z + 1) * step[2]]);
            for ((m, f), t) in met.iter_mut().zip(from).zip(to) {
                let own = f[0] * cell * 0.785;
                *t += left(*m + own * 0.5) / 6.;
                *m += own;
            }
        }
    }
    out
}

/// How much of its width a strand has a share of the way along it.
pub(crate) fn tapered(u: f32) -> f32 { 1. - 0.75 * ease((u - 0.55) / 0.45) }

/// One straight piece of a strand.
#[derive(Clone, Copy)]
#[cfg_attr(feature = "gpu", derive(bytemuck::Pod, bytemuck::Zeroable))]
#[repr(C)]
pub(super) struct Part {
    a: V3,
    b: V3,
    r: f32,
    id: u32,
    ways: [u32; 2],
    span: f32,
}

/// Hair in its parts, and how dense it lies: all but the tree the processor needs to find a part by. The graphics card
/// grows its own ([`super::gpu`]).
pub struct Comb {
    lie: Arc<Lie>,
    own: Vec<Own>,
    kinds: Vec<Kind>,
    /// The strips the last of the kinds are of.
    named: Vec<Strips>,
}

/// Where hair lies, whatever its colour: what every camera and every colour of the same hair have in common.
pub struct Lie {
    parts: Vec<Part>,
    grid: Grid,
    /// Of each groom's strands, which of it each is and of which lock.
    of: Vec<(Vec<u32>, Vec<u32>)>,
}

impl Lie {
    pub fn of(tresses: &[Tress], sheaves: &[Sheaf]) -> Lie {
        let mut parts: Vec<Part> = Vec::new();
        let mut first = 0u32;
        for t in tresses {
            let n = t.strands.n;
            let made: Vec<Vec<Part>> = t.strands.at.par_chunks(n * 256).zip(t.strands.wide.par_chunks(256)).enumerate().map(|(c, (at, wide))| {
                let mut out = Vec::new();
                for (k, (s, w)) in at.chunks_exact(n).zip(wide).enumerate() {
                    let strand = first + (c * 256 + k) as u32;
                    let way = |i: usize| packed(unit(sub(s[(i + 1).min(n - 1)], s[i.max(1) - 1])));
                    // Points on a line with their neighbours are left out, but for a part no longer than makes a slim box.
                    let mut from = 0;
                    while from < n - 1 {
                        let mut to = from + 1;
                        while to < n - 1 {
                            let next = to + 1;
                            let (a, d) = (s[from], sub(s[next], s[from]));
                            let l = len(d);
                            if l > 0.012 { break }
                            let e = if l > 0. { mul(d, 1. / l) } else { [0.; 3] };
                            if (from + 1..next).any(|j| { let q = sub(s[j], a); len(sub(q, mul(e, dot(q, e)))) > 0.35 * w }) { break }
                            to = next;
                        }
                        let u = (from + to) as f32 / 2. / (n - 1) as f32;
                        out.push(Part { a: s[from], b: s[to], r: w * tapered(u), id: strand << ALONG | (from as f32 / (n - 1) as f32 * 4095.) as u32, ways: [way(from), way(to)], span: (to - from) as f32 / (n - 1) as f32 });
                        from = to;
                    }
                }
                out
            }).collect();
            parts.reserve(made.iter().map(Vec::len).sum());
            made.into_iter().for_each(|m| parts.extend(m));
            first += t.strands.which.len() as u32;
        }
        parts.retain(|p| p.a.iter().chain(&p.b).all(|x| x.is_finite()) && p.a != p.b);
        Lie { parts, grid: Grid::of(tresses, sheaves), of: tresses.iter().map(|t| (t.strands.which.clone(), t.lock.to_vec())).collect() }
    }

    pub fn bytes(&self) -> usize { self.parts.len() * size_of::<Part>() + self.grid.at.len() * 20 + self.of.iter().map(|o| o.0.len() * 8).sum::<usize>() }
}

/// How dense hair is, as it lies in its lists.
#[cfg(feature = "gpu")]
pub(super) struct Dense<'a> {
    pub lo: V3,
    pub cell: f32,
    pub n: [usize; 3],
    pub at: &'a [[f32; 4]],
    pub open: &'a [f32],
}

impl Comb {
    pub fn new(tresses: &[Tress], sheaves: &[Sheaf]) -> Option<Comb> {
        let looks: Vec<Looks> = tresses.iter().map(|t| Looks { look: t.look, tones: t.tones, seed: t.seed, thin: t.thin }).collect();
        Comb::of(Arc::new(Lie::of(tresses, sheaves)), &looks, sheaves)
    }

    /// Hair that lies there already, with its colours.
    pub fn of(lie: Arc<Lie>, looks: &[Looks], sheaves: &[Sheaf]) -> Option<Comb> {
        let all: usize = lie.of.iter().map(|o| o.0.len()).sum();
        let mut named: Vec<Strips> = Vec::new();
        for s in sheaves.iter().flat_map(|s| s.mats).filter_map(|m| m.strips) { if !named.contains(&s) { named.push(s) } }
        if all == 0 && named.is_empty() { return None }
        let mut own = Vec::with_capacity(all);
        for (g, (t, (which, lock))) in looks.iter().zip(&lie.of).enumerate() {
            own.extend(which.iter().zip(lock).map(|(i, lock)| Own { groom: g as u16, tint: t.look.tint(t.seed, *i, *lock).of(t.tones.get(*i as usize).copied()) }));
        }
        let mut kinds: Vec<Kind> = looks.iter().map(|t| Kind::new(t.look, t.thin)).collect();
        kinds.extend(named.iter().map(|s| Kind::new(&Look { shine: s.shine, wet: s.wet, ..Default::default() }, s.thin)));
        Some(Comb { lie, own, kinds, named })
    }

    /// Tells each material that is strips of hair which kind of this hair it is.
    pub fn name<'a>(&self, mats: impl Iterator<Item = &'a mut Material>) { named(&self.named, self.kinds.len(), mats) }

    /// With a tree to find each part by.
    pub fn grown(self, exact: bool) -> Hair {
        let (mut parts, grid) = match Arc::try_unwrap(self.lie) { Ok(l) => (l.parts, l.grid), Err(l) => (l.parts.clone(), l.grid.clone()) };
        let (nodes, packs) = tree(&mut parts);
        Hair { nodes, packs, own: self.own, kinds: self.kinds, named: self.named, grid, exact }
    }

    /// As the shader reads it (gpu/wgsl/hair.wgsl): its parts, two words a strand, twenty-five numbers and a table a kind, and
    /// how dense it is.
    #[cfg(feature = "gpu")]
    #[allow(clippy::type_complexity)]
    pub(super) fn lists(&self) -> (&[Part], Vec<[u32; 2]>, Vec<([f32; 25], Vec<[f32; 4]>)>, Dense<'_>) {
        let own = self.own.par_iter().map(|o| { let (streak, gray, bright) = o.tint.parts(); [o.groom as u32 | (streak as u32) << 16 | ((gray * 255.).round() as u32) << 17, bright.to_bits()] }).collect();
        let kinds = self.kinds.iter().map(|k| {
            let l = &k.look;
            let has = l.root.is_some() as u32 | (l.tip.is_some() as u32) << 1 | (l.streak.is_some() as u32) << 2 | (l.glow.is_some() as u32) << 3;
            let (root, tip, streak, glow) = (l.root.unwrap_or_default(), l.tip.unwrap_or_default(), l.streak.map_or([0.; 3], |s| s.0), l.glow.unwrap_or_default());
            let mut out = [0f32; 25];
            for (at, c, x) in [(0, l.color, has as f32), (4, root, 1. - 0.55 * l.wet), (8, tip, k.lobes.s), (12, streak, darkens(k.lobes.round, k.thin)), (16, glow.0, glow.1)] {
                out[at..at + 3].copy_from_slice(&c);
                out[at + 3] = x;
            }
            out[20..24].copy_from_slice(&k.lobes.v);
            out[24] = k.lobes.glance;
            (out, k.table.iter().map(|s| [s.on, s.back, s.on_wide, s.back_wide]).collect())
        }).collect();
        let grid = &self.lie.grid;
        (&self.lie.parts, own, kinds, Dense { lo: grid.lo, cell: grid.cell, n: grid.n, at: &grid.at, open: &grid.open })
    }
}

impl Hair {
    pub fn new(tresses: &[Tress], exact: bool) -> Option<Hair> {
        Some(Comb::new(tresses, &[])?.grown(exact))
    }

    /// As [`Comb::name`].
    pub fn name<'a>(&self, mats: impl Iterator<Item = &'a mut Material>) { named(&self.named, self.kinds.len(), mats) }

    pub fn bytes(&self) -> usize {
        self.nodes.len() * size_of::<Node>() + self.packs.len() * size_of::<Pack>() + self.own.len() * size_of::<Own>() + self.grid.at.len() * 20
    }

    pub fn parts(&self) -> usize { self.packs.iter().map(|p| p.id.iter().filter(|i| **i != NONE).count()).sum() }

    /// All the strands a ray meets between two distances, nearest or not, until `more` says no: it is given each
    /// and says how far to look on.
    #[inline]
    fn walk(&self, o: V3, d: V3, least: f32, far: f32, mut meets: impl FnMut(&Pack, usize, f32, f32, f32) -> f32) {
        let mut far = far;
        let inv = d.map(|x| 1. / if x.abs() < 1e-12 { 1e-12f32.copysign(x) } else { x });
        let back = d.map(|x| x.is_sign_negative());
        // Two ways across the ray: a strand is met where it passes it by less than its width.
        let u = unit(cross(d, if d[2].abs() < 0.8 { [0., 0., 1.] } else { [1., 0., 0.] }));
        let v = cross(d, u);
        let mut stack = [(0u32, 0f32); 96];
        let mut n = 1;
        while n > 0 {
            n -= 1;
            let (at, near) = stack[n];
            if near > far { continue }
            if at & LEAF != 0 {
                let p = &self.packs[(at & !LEAF) as usize];
                let along = |e: &[[f32; 4]; 3], w: &V3| -> [f32; 4] { std::array::from_fn(|l| (e[0][l] - o[0]) * w[0] + (e[1][l] - o[1]) * w[1] + (e[2][l] - o[2]) * w[2]) };
                let (ax, ay, az) = (along(&p.a, &u), along(&p.a, &v), along(&p.a, &d));
                let (bx, by, bz) = (along(&p.b, &u), along(&p.b, &v), along(&p.b, &d));
                let s: [f32; 4] = std::array::from_fn(|l| {
                    let (ex, ey) = (bx[l] - ax[l], by[l] - ay[l]);
                    let t = -(ax[l] * ex + ay[l] * ey) / (ex * ex + ey * ey + 1e-20);
                    let t = if t > 0. { t } else { 0. };
                    if t < 1. { t } else { 1. }
                });
                let dist: [f32; 4] = std::array::from_fn(|l| { let (x, y) = (ax[l] + (bx[l] - ax[l]) * s[l], ay[l] + (by[l] - ay[l]) * s[l]); x * x + y * y });
                let z: [f32; 4] = std::array::from_fn(|l| az[l] + (bz[l] - az[l]) * s[l]);
                for l in 0..4 {
                    if dist[l] < p.r[l] * p.r[l] && z[l] > least && z[l] < far && p.id[l] != NONE {
                        let side = ax[l] * (by[l] - ay[l]) - ay[l] * (bx[l] - ax[l]);
                        far = meets(p, l, z[l], s[l], dist[l].sqrt() / p.r[l] * side.signum());
                        if far <= least { return }
                    }
                }
                continue;
            }
            let node = &self.nodes[at as usize];
            let (mut a, mut b) = ([least; 4], [far; 4]);
            for k in 0..3 {
                let (near, over) = if back[k] { (&node.hi[k], &node.lo[k]) } else { (&node.lo[k], &node.hi[k]) };
                for l in 0..4 {
                    let (x, y) = ((near[l] - o[k]) * inv[k], (over[l] - o[k]) * inv[k]);
                    a[l] = if x > a[l] { x } else { a[l] };
                    b[l] = if y < b[l] { y } else { b[l] };
                }
            }
            let start = n;
            for l in 0..4 {
                if a[l] <= b[l] && node.to[l] != NONE {
                    stack[n] = (node.to[l], a[l]);
                    n += 1;
                }
            }
            // The nearest last, so that it is looked at first.
            for i in start + 1..n {
                let mut j = i;
                while j > start && stack[j - 1].1 < stack[j].1 { stack.swap(j - 1, j); j -= 1 }
            }
        }
    }

    pub fn first(&self, o: V3, d: V3, least: f32, far: f32) -> Option<Meets> {
        let mut best: Option<(u32, [f32; 4], [u32; 2], f32)> = None;
        self.walk(o, d, least, far, |p, l, t, s, h| {
            best = Some((p.id[l], [t, s, h, p.span[l]], [p.ways[0][l], p.ways[1][l]], p.r[l]));
            t
        });
        best.map(|(id, [t, s, h, span], [a, b], r)| Meets { t, strand: id >> ALONG, along: (id & ((1 << ALONG) - 1)) as f32 / 4095. + s * span, h: h.clamp(-0.999, 0.999), way: unit(lerp(unpacked(a), unpacked(b), s)), wide: r })
    }

    /// What is left of light that goes to a place that is no hair: each strand on its way keeps some and stains it.
    pub fn shade(&self, o: V3, d: V3, far: f32) -> V3 {
        let mut left = [1f32; 3];
        // Strips are in the way themselves.
        if self.packs.is_empty() { return left }
        // Where no one strand's shadow shows any more, how many there are is enough; and most ways meet none.
        if !self.exact {
            let n = self.grid.through(o, d, far, 0.5);
            if n <= 0. { return left }
            if n > 7. {
                let kind = &self.kinds[0];
                let dark = darkness(kind.look.color, kind.lobes.round, kind.thin);
                return under(dark.map(|k| kind.at(k, 0.2).on)).map(|k| (-n * (1. - k)).exp());
            }
        }
        let mut last = NONE;
        self.walk(o, d, 1e-5, far, |p, l, _, _, _| {
            let id = p.id[l] >> ALONG;
            // Two parts of one strand where they join are one.
            if id != last {
                last = id;
                if self.exact { left = [0.; 3] } else {
                    let own = &self.own[id as usize];
                    let kind = &self.kinds[own.groom as usize];
                    let c = kind.look.at(own.tint, (p.id[l] & ((1 << ALONG) - 1)) as f32 / 4095.).0;
                    let dark = darkness(c, kind.lobes.round, kind.thin);
                    let on = under(dark.map(|k| kind.at(k, 0.2).on));
                    (0..3).for_each(|k| left[k] *= on[k]);
                }
            }
            if left[0].max(left[1]).max(left[2]) < 4e-3 { left = [0.; 3]; -1. } else { far }
        });
        left
    }

    /// How many hairs lie on a way from one so wide, itself not among them.
    pub fn many(&self, o: V3, d: V3, far: f32, luck: f32, own: f32) -> f32 { (self.grid.through(o, d, far, luck) - own / self.grid.cell).max(0.) }

    /// What a strand is like where it was met, at `at`, seen along `d`.
    pub fn met(&self, m: &Meets, at: V3, d: V3) -> Strand<'_> {
        let own = &self.own[m.strand as usize];
        let kind = &self.kinds[own.groom as usize];
        let (color, glow) = kind.look.at(own.tint, m.along);
        self.lies(kind, color, glow, m, at, d)
    }

    /// The same of a hair painted on a strip.
    pub fn shown(&self, s: &Shown, m: &Meets, at: V3, d: V3) -> Strand<'_> { self.lies(&self.kinds[s.kind as usize], s.color.map(|c| c.clamp(0.003, 0.95)), s.glow, m, at, d) }

    fn lies<'a>(&'a self, kind: &'a Kind, color: V3, glow: V3, m: &Meets, at: V3, d: V3) -> Strand<'a> {
        let o = mul(d, -1.);
        // Its own way, a side of it toward the eye, and the other.
        let side = unit(sub(o, mul(m.way, dot(o, m.way))));
        let side = if len(side) < 0.5 { unit(cross(m.way, [0.31, 0.7, 0.64])) } else { side };
        let axes = [m.way, side, cross(m.way, side)];
        let v = [dot(o, axes[0]), dot(o, axes[1]), dot(o, axes[2])];
        Strand { kind, dark: darkness(color, kind.lobes.round, kind.thin), color, glow, axes, v, h: m.h, open: self.grid.openness(at) }
    }
}

/// A strand where a ray met it.
pub struct Strand<'a> {
    kind: &'a Kind,
    pub color: V3,
    pub glow: V3,
    dark: V3,
    axes: [V3; 3],
    /// The way to where it is seen from, by its axes.
    v: V3,
    h: f32,
    open: f32,
}

impl Strand<'_> {
    /// The side of it that is seen.
    pub fn facing(&self) -> V3 { self.axes[1] }

    fn own(&self, w: V3) -> V3 { [dot(w, self.axes[0]), dot(w, self.axes[1]), dot(w, self.axes[2])] }

    /// What of the light from a way it sends to the eye, `n` other hairs before it on that way; `u` for what is left to luck.
    pub fn answer(&self, way: V3, n: f32, exact: bool, u: f32) -> V3 {
        let i = self.own(way);
        let l = &self.kind.lobes;
        if exact { return l.answer(self.v, i, self.h, self.dark, 0.) }
        // So much of it comes straight, met by no other.
        let clear = (-n).exp();
        let mut out = if clear > 1e-3 { mul(l.answer(self.v, i, self.h, self.dark, 0.), clear) } else { [0.; 3] };
        // Each hair on its way sent on a part of the rest, a little aslant, from all over the half it came from.
        let slant = ((i[0].clamp(-1., 1.).asin() - self.v[0].clamp(-1., 1.).asin()) / 2.).sin();
        let s: [Spread; 3] = self.dark.map(|d| self.kind.at(d, slant));
        let wide = n * s[1].on_wide;
        // How many it met is luck: the mean over it, less what met none.
        let passed: V3 = std::array::from_fn(|k| (-n * (1. - s[k].on)).exp());
        let scattered: V3 = std::array::from_fn(|k| (passed[k] - clear).max(0.));
        if scattered[0].max(scattered[1]).max(scattered[2]) > 1e-4 {
            let turn = (u - 0.5) * PI;
            let (sin, cos) = turn.sin_cos();
            let j = [i[0], i[1] * cos - i[2] * sin, i[1] * sin + i[2] * cos];
            let f = l.answer(self.v, j, self.h, self.dark, wide.min(2.));
            (0..3).for_each(|k| out[k] += scattered[k] * f[k] * 1.15);
        }
        // And what goes from hair to hair until it finds the way out, by then from everywhere: as in any dense
        // stuff, its numbers fitted to what each hair met by itself comes to (the test below).
        let cos_i = (1. - i[0] * i[0]).max(0.).sqrt();
        for k in 0..3 {
            let all = (s[k].on + s[k].back).min(0.995);
            let less = (2. * (1. - all)).sqrt();
            let deep = (less * n).min(30.);
            let there = 1. / (deep.cosh() + 0.155 * n * if deep > 1e-3 { deep.sinh() / deep } else { 1. });
            let again = 1. / (1. - all * (1. - self.open)) - 1.;
            out[k] += there * all.powf(2.6) * again * 0.39 * cos_i / (PI * PI);
        }
        out
    }

    /// A way on from it, and what goes there.
    pub fn bounce(&self, pick: f32, u: [f32; 3]) -> (V3, V3) {
        let (i, k) = self.kind.lobes.bounce(self.v, self.h, self.dark, pick, u);
        (add(add(mul(self.axes[0], i[0]), mul(self.axes[1], i[1])), mul(self.axes[2], i[2])), k)
    }

    /// What each hair on a way leaves of the light, as a power.
    pub fn leaves(&self) -> V3 { self.dark.map(|d| self.kind.at(d, 0.2).on - 1.) }
}

fn named<'a>(of: &[Strips], kinds: usize, mats: impl Iterator<Item = &'a mut Material>) {
    for s in mats.filter_map(|m| m.strips.as_mut()) { s.kind = of.iter().position(|o| *o == Strips { kind: None, ..*s }).map(|k| (kinds - of.len() + k) as u32) }
}

/// The two ways of a triangle's picture along it, across and down: a lock is drawn on its picture from its root down.
pub fn runs(t: &[V3; 3], uv: &[[f32; 2]; 3]) -> Option<[V3; 2]> {
    let (e, g) = (sub(t[1], t[0]), sub(t[2], t[0]));
    let (a, b) = ([uv[1][0] - uv[0][0], uv[1][1] - uv[0][1]], [uv[2][0] - uv[0][0], uv[2][1] - uv[0][1]]);
    let det = a[0] * b[1] - b[0] * a[1];
    if det.abs() <= 1e-20 { return None }
    let s = det.signum();
    Some([unit(std::array::from_fn(|k| (e[k] * b[1] - g[k] * a[1]) * s)), unit(std::array::from_fn(|k| (e[k] * b[0] - g[k] * a[0]) * s))])
}

/// A mesh with strips of hair on it as a picture takes it: what each of their corners says of the way it faces is the way their
/// hair goes there, down its picture. Hair that bends by steps shines in patches: here it is smooth from one piece of a strip
/// to the next. `None`: it has no strips.
pub fn combed(m: &Mesh, mats: &[Material]) -> Option<Mesh> {
    let uv = m.v2s("uv").filter(|_| mats.iter().any(|m| m.strips.is_some()))?;
    let (mat, normal) = (m.u32s("mat"), m.v3s("normal"));
    let on = |f: usize| mats.get(mat.map_or(0, |x| x[f] as usize)).is_some_and(|m| m.strips.is_some());
    let mut down = vec![[0f32; 3]; m.positions.len()];
    let all = m.corners() / 3;
    for f in (0..all).filter(|f| on(*f)) {
        let v: [usize; 3] = std::array::from_fn(|k| m.corner_verts[f * 3 + k] as usize);
        let t = v.map(|v| m.positions[v]);
        let Some([_, d]) = runs(&t, &std::array::from_fn(|k| uv[f * 3 + k])) else { continue };
        let d = mul(d, len(cross(sub(t[1], t[0]), sub(t[2], t[0]))).max(1e-12));
        v.iter().for_each(|v| down[*v] = add(down[*v], d));
    }
    let ways: Vec<V3> = (0..all).flat_map(|f| {
        let v: [usize; 3] = std::array::from_fn(|k| m.corner_verts[f * 3 + k] as usize);
        let face = || { let [a, b, c] = v.map(|v| m.positions[v]); unit(cross(sub(b, a), sub(c, a))) };
        if on(f) { v.map(|v| unit(down[v])) } else { normal.map_or_else(|| [face(); 3], |n| std::array::from_fn(|k| n[f * 3 + k])) }
    }).collect();
    let mut out = m.clone();
    out.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(std::sync::Arc::new(ways)));
    Some(out)
}

impl Sheaf<'_> {
    /// Its strips where they are: each corner's place and that in the picture, their material and how dense that is.
    #[allow(clippy::type_complexity)]
    fn strips(&self) -> Vec<([V3; 3], [[f32; 2]; 3], &Material, f32)> {
        let m = self.mesh;
        let (Some(uv), Some(mat)) = (m.v2s("uv"), Some(m.u32s("mat"))) else { return Vec::new() };
        (0..m.corners() / 3).filter_map(|f| {
            let of = self.mats.get(mat.map_or(0, |x| x[f] as usize))?;
            let s = of.strips?;
            Some((std::array::from_fn(|k| self.xf.point(m.positions[m.corner_verts[f * 3 + k] as usize])), std::array::from_fn(|k| uv[f * 3 + k]), of, s.dense))
        }).collect()
    }
}

/// A material for what stands for hair where no strand is drawn.
pub fn plain(name: &str, look: &Look) -> Material {
    Material { name: name.into(), color: look.color, ..Default::default() }
}

// ------------------------------------------------------------------ the tree

fn tree(parts: &mut [Part]) -> (Vec<Node>, Vec<Pack>) {
    struct Two { lo: V3, hi: V3, kids: Option<Box<[Two; 2]>>, at: [u32; 2] }
    fn boxed(p: &[Part]) -> (V3, V3) {
        p.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), p| (std::array::from_fn(|k| lo[k].min(p.a[k].min(p.b[k]) - p.r)), std::array::from_fn(|k| hi[k].max(p.a[k].max(p.b[k]) + p.r))))
    }
    fn area(lo: &V3, hi: &V3) -> f32 { let d = sub(*hi, *lo); if d[0] < 0. { 0. } else { d[0] * d[1] + d[1] * d[2] + d[2] * d[0] } }
    fn split(p: &mut [Part], first: u32, deep: u32) -> Two {
        let (lo, hi) = boxed(p);
        if p.len() <= 4 { return Two { lo, hi, kids: None, at: [first, p.len() as u32] } }
        let mid = |x: &Part, k: usize| (x.a[k] + x.b[k]) * 0.5;
        let (mut clo, mut chi) = ([f32::MAX; 3], [f32::MIN; 3]);
        for x in p.iter() { for k in 0..3 { clo[k] = clo[k].min(mid(x, k)); chi[k] = chi[k].max(mid(x, k)) } }
        const BINS: usize = 16;
        let mut best = (f32::MAX, 0, 0f32);
        for k in 0..3 {
            let wide = chi[k] - clo[k];
            if wide <= 1e-9 { continue }
            let mut bins = [([f32::MAX; 3], [f32::MIN; 3], 0u32); BINS];
            for x in p.iter() {
                let b = &mut bins[(((mid(x, k) - clo[k]) / wide * BINS as f32) as usize).min(BINS - 1)];
                for j in 0..3 { b.0[j] = b.0[j].min(x.a[j].min(x.b[j]) - x.r); b.1[j] = b.1[j].max(x.a[j].max(x.b[j]) + x.r) }
                b.2 += 1;
            }
            let mut right = [(0f32, 0u32); BINS];
            let mut acc = ([f32::MAX; 3], [f32::MIN; 3], 0u32);
            for i in (1..BINS).rev() {
                for j in 0..3 { acc.0[j] = acc.0[j].min(bins[i].0[j]); acc.1[j] = acc.1[j].max(bins[i].1[j]) }
                acc.2 += bins[i].2;
                right[i] = (area(&acc.0, &acc.1), acc.2);
            }
            let mut acc = ([f32::MAX; 3], [f32::MIN; 3], 0u32);
            for i in 0..BINS - 1 {
                for j in 0..3 { acc.0[j] = acc.0[j].min(bins[i].0[j]); acc.1[j] = acc.1[j].max(bins[i].1[j]) }
                acc.2 += bins[i].2;
                if acc.2 == 0 || right[i + 1].1 == 0 { continue }
                let cost = area(&acc.0, &acc.1) * acc.2.div_ceil(4) as f32 + right[i + 1].0 * right[i + 1].1.div_ceil(4) as f32;
                if cost < best.0 { best = (cost, k, clo[k] + wide * (i + 1) as f32 / BINS as f32) }
            }
        }
        let n = if best.0 < f32::MAX {
            let (_, k, at) = best;
            let wide = chi[k] - clo[k];
            let cut = ((at - clo[k]) / wide * BINS as f32).round() as usize;
            let mut i = 0;
            for j in 0..p.len() { if (((mid(&p[j], k) - clo[k]) / wide * BINS as f32) as usize).min(BINS - 1) < cut { p.swap(i, j); i += 1 } }
            if i == 0 || i == p.len() { p.len() / 2 } else { i }
        } else { p.len() / 2 };
        let (a, b) = p.split_at_mut(n);
        let kids = if a.len() + b.len() > 4096 && deep < 40 {
            let (x, y) = rayon::join(|| split(a, first, deep + 1), || split(b, first + n as u32, deep + 1));
            [x, y]
        } else { [split(a, first, deep + 1), split(b, first + n as u32, deep + 1)] };
        Two { lo, hi, kids: Some(Box::new(kids)), at: [0; 2] }
    }
    if parts.is_empty() { return (vec![Node { lo: [[f32::MAX; 4]; 3], hi: [[f32::MIN; 4]; 3], to: [NONE; 4] }], Vec::new()) }
    let root = split(parts, 0, 0);
    let (mut nodes, mut packs) = (Vec::new(), Vec::new());
    fn flat(t: &Two, parts: &[Part], nodes: &mut Vec<Node>, packs: &mut Vec<Pack>) -> u32 {
        let Some(k) = &t.kids else {
            let mut p = Pack { a: [[0.; 4]; 3], b: [[0.; 4]; 3], r: [0.; 4], id: [NONE; 4], ways: [[0; 4]; 2], span: [0.; 4] };
            for (l, x) in parts[t.at[0] as usize..(t.at[0] + t.at[1]) as usize].iter().enumerate() {
                for c in 0..3 { p.a[c][l] = x.a[c]; p.b[c][l] = x.b[c] }
                (p.r[l], p.id[l], p.span[l]) = (x.r, x.id, x.span);
                (p.ways[0][l], p.ways[1][l]) = (x.ways[0], x.ways[1]);
            }
            packs.push(p);
            return LEAF | (packs.len() - 1) as u32;
        };
        // The larger half opened until there are four.
        let mut four: Vec<&Two> = vec![&k[0], &k[1]];
        while four.len() < 4 {
            let Some(i) = (0..four.len()).filter(|i| four[*i].kids.is_some()).max_by(|a, b| area(&four[*a].lo, &four[*a].hi).total_cmp(&area(&four[*b].lo, &four[*b].hi))) else { break };
            let t = four.remove(i);
            let k = t.kids.as_ref().expect("it has halves");
            four.push(&k[0]);
            four.push(&k[1]);
        }
        let own = nodes.len();
        nodes.push(Node { lo: [[f32::MAX; 4]; 3], hi: [[f32::MIN; 4]; 3], to: [NONE; 4] });
        for (l, t) in four.iter().enumerate() {
            let to = flat(t, parts, nodes, packs);
            let n = &mut nodes[own];
            for c in 0..3 { n.lo[c][l] = t.lo[c]; n.hi[c][l] = t.hi[c] }
            n.to[l] = to;
        }
        own as u32
    }
    let at = flat(&root, parts, &mut nodes, &mut packs);
    if at & LEAF != 0 {
        let mut n = Node { lo: [[f32::MAX; 4]; 3], hi: [[f32::MIN; 4]; 3], to: [NONE; 4] };
        for c in 0..3 { n.lo[c][0] = root.lo[c]; n.hi[c][0] = root.hi[c] }
        n.to[0] = at;
        nodes.push(n);
    }
    (nodes, packs)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_empty_cell_says_how_far_the_next_full_one_is() {
        let n = [9, 7, 11];
        let mut at = vec![[0f32; 4]; n[0] * n[1] * n[2]];
        for i in [5, 130, 131, 402, 640] { at[i] = [2., 0., 1., 0.] }
        past_nothing(&mut at, n);
        let place = |i: usize| [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])];
        let full: Vec<_> = (0..at.len()).filter(|i| at[*i][0] > 0.).map(place).collect();
        assert_eq!(full.len(), 5);
        for i in 0..at.len() {
            let far = full.iter().map(|f| (0..3).map(|k| f[k].abs_diff(place(i)[k])).max().unwrap()).min().unwrap();
            assert_eq!(at[i], if far == 0 { [2., 0., 1., 0.] } else { [0., far as f32, 0., 0.] }, "{i}");
        }
        let mut none = vec![[0f32; 4]; 8];
        past_nothing(&mut none, [2; 3]);
        assert!(none.iter().all(|c| c[1] == 255.));
    }
    use crate::groom::luck;
    use crate::render::light::{Light, World};
    use crate::render::sample::Sampler;
    use crate::render::scene::Scene;
    use crate::render::trace::Rules;

    /// A curtain of straight hair, 6 cm each way and `deep` thick, so that `n` lie on a way through it.
    fn curtain(n: f32, deep: f32) -> Strands {
        let (wide, size, points) = (45e-6, 0.06, 12);
        let many = (n * size / (2. * wide)) as u32;
        let mut s = Strands { n: points, ..Default::default() };
        for i in 0..many {
            let (x, y) = ((luck(3, i, 0) - 0.5) * size, (luck(3, i, 1) - 0.5) * deep);
            let (a, b) = ((luck(3, i, 2) - 0.5) * 0.012, (luck(3, i, 3) - 0.5) * 0.008);
            s.at.extend((0..points).map(|k| { let u = k as f32 / (points - 1) as f32 - 0.5; [x + a * u, y + b * u, -u * size] }));
            s.wide.push(wide);
            s.which.push(i);
        }
        s
    }

    fn look(c: V3) -> Look { Look { color: c, vary: 0., ..Default::default() } }

    /// How bright the middle of the curtain is, seen from the front, by a lamp round it or under an even sky.
    fn seen(s: &Strands, l: &Look, lamp: Option<f32>, exact: bool, rays: u32) -> V3 {
        let lock = vec![0; s.wide.len()];
        let hair = Hair::new(&[Tress { strands: s, look: l, tones: &[], seed: 1, lock: &lock, thin: 0. }], exact);
        let list = lamp.map(|a| { let a = a.to_radians(); Light::area([2. * a.sin(), -2. * a.cos(), 0.7], [0.; 3], [0.5; 2], true, [60.; 3]) }).into_iter().collect();
        let mut scene = Scene::new(&[], list, std::sync::Arc::new(World::even(if lamp.is_some() { [0.; 3] } else { [1.; 3] })), None);
        scene.hair = hair.map(Box::new);
        let rules = Rules { depth: 12, caustics: false, clamp: 1e9, world: false, behind: [0.; 3] };
        let sum = (0..rays).into_par_iter().map(|i| {
            let mut r = Sampler::new(i % 97, i / 97, 5, i % 16);
            let [a, b] = r.two();
            scene.path([(a - 0.5) * 0.03, -1., (b - 0.5) * 0.03], [0., 1., 0.], &rules, &mut r).light
        }).reduce(|| [0.; 3], add);
        mul(sum, 1. / rays as f32)
    }

    #[test]
    fn light_through_others_is_reckoned_as_if_each_were_met() {
        let (mut sum, mut n) = (0f32, 0.);
        for c in [[0.012, 0.009, 0.008], [0.102, 0.042, 0.016], [0.5, 0.33, 0.16], [0.8, 0.8, 0.8]] {
            for deep in [3., 12.] {
                let s = curtain(deep, 0.012);
                for lamp in [Some(25.), Some(60.), Some(165.), None] {
                    let [a, b] = [true, false].map(|exact| seen(&s, &look(c), lamp, exact, 12_000));
                    if lum(a) < 0.01 { continue }
                    let off = (lum(b) / lum(a)).ln();
                    assert!(off.abs() < 0.5, "{c:?} {deep} deep, lit from {lamp:?}: {a:.3?} hair by hair, {b:.3?} reckoned");
                    (sum, n) = (sum + off, n + 1.);
                }
            }
        }
        // Neither lighter nor darker on the whole.
        assert!((sum / n).abs() < 0.12, "{}", sum / n);
    }

    #[test]
    fn a_hair_sends_on_what_it_gets() {
        for rough in [0.12, 0.3, 0.6] {
            let l = Lobes::new(rough, 0.3);
            for (dark, least, most) in [([0.; 3], 0.97, 1.03), ([1.; 3], 0.05, 0.6)] {
                let mut sum = 0.;
                let n = 60_000;
                for i in 0..n {
                    let (z, a, h) = (luck(1, i, 0) * 2. - 1., luck(1, i, 1) * TAU, luck(1, i, 2) * 2. - 1.);
                    let r = (1f32 - z * z).sqrt();
                    sum += l.answer(unit([0.3, 1., 0.2]), [z, r * a.cos(), r * a.sin()], h * 0.999, dark, 0.)[0] * 4. * PI / n as f32;
                }
                assert!((least..most).contains(&sum), "{rough} {dark:?} {sum}");
            }
        }
    }

    #[test]
    fn a_ray_meets_the_strand_that_is_nearest() {
        let s = curtain(2., 0.02);
        let lock = vec![0; s.wide.len()];
        let hair = Hair::new(&[Tress { strands: &s, look: &look([0.5; 3]), tones: &[], seed: 1, lock: &lock, thin: 0. }], true).unwrap();
        for i in 0..400 {
            let (o, to) = ([(luck(8, i, 0) - 0.5) * 0.05, -0.3, (luck(8, i, 1) - 0.5) * 0.05], [(luck(8, i, 2) - 0.5) * 0.05, 0., (luck(8, i, 3) - 0.5) * 0.05]);
            let d = unit(sub(to, o));
            let mut best = (f32::MAX, 0);
            for (k, p) in s.at.chunks_exact(s.n).enumerate() {
                for w in p.windows(2) {
                    let (e, f) = (sub(w[1], w[0]), sub(w[0], o));
                    let (n, side) = (cross(d, e), 0.);
                    let _ = side;
                    let t = dot(cross(f, e), n) / dot(n, n);
                    let q = add(o, mul(d, t));
                    let u = (dot(sub(q, w[0]), e) / dot(e, e)).clamp(0., 1.);
                    if len(sub(q, add(w[0], mul(e, u)))) < s.wide[k] * tapered(0.) * 0.25 && t < best.0 { best = (t, k) }
                }
            }
            let got = hair.first(o, d, 0., 9.);
            // Those that only graze one are left out of what is checked.
            if best.0 < 1. { assert!(got.is_some_and(|g| g.t < best.0 + 1e-4), "{i} {best:?} {got:?}") }
        }
    }
}

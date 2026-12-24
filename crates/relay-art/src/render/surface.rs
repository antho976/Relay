//! What light does where it meets a surface: a clear coat over metal, plastic, matte or glass, with
//! microfacets (GGX) sampled by what is seen of them (Dupuy and Benyoub 2023).
//!
//! Nothing is lost on the way. Light that microfacets throw at each other is put back (Turquin 2019)
//! from a table of what one bounce gives, so a rough white metal is as white as a smooth one, and
//! what the coat and the shine take is what is left out below them. A white thing in even white
//! light is then exactly as bright as that light: the furnace test in `tests/render.rs`.
//!
//! Ways are in the surface's own space, z out of it on the side the light left it by.

use super::sample::{cosine, disc};
use relay_mesh::math::{add, dot, each, mul, unit, V3};
use std::sync::OnceLock;

/// Below this a surface is a mirror (or clear glass), and light leaves it one way only.
pub const MIRROR: f32 = 0.0009;

/// A surface at one point: textures read, shares worked out.
#[derive(Debug, Clone, Copy)]
pub struct Surface {
    pub color: V3,
    pub metal: f32,
    /// Roughness squared, as microfacets take it.
    pub alpha: f32,
    /// How much a surface that is not metal shines straight on; from its `ior`.
    pub shine: f32,
    pub coat: f32,
    pub coat_alpha: f32,
    pub glass: f32,
    /// Index of refraction of what is ahead over what light comes from: over 1 going in.
    pub ior: f32,
    pub thin: bool,
    /// Its matte part has been dealt with: it only shines.
    pub bare: bool,
    /// How much of what its matte part sends on goes out on the other side: thin cloth, leaves.
    pub over: f32,
    /// A nap that is brightest at its edge.
    pub sheen: V3,
}

/// Where light goes on, and what of it.
#[derive(Debug, Clone, Copy)]
pub struct Bounce {
    pub way: V3,
    /// What is left of the light: the surface's answer over the chance it was asked.
    pub keep: V3,
    /// The chance of this way; 0 for a mirror, which has no other.
    pub pdf: f32,
    pub alpha: f32,
    pub glass: bool,
}

#[inline]
fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

/// `f` of each of five layers ([`each`] for why).
#[inline(always)]
fn layers(a: [f32; 5], f: impl Fn(f32) -> f32) -> [f32; 5] {
    [f(a[0]), f(a[1]), f(a[2]), f(a[3]), f(a[4])]
}

fn lerp(a: f32, b: f32, t: f32) -> f32 {
    a + (b - a) * t
}

/// How much of the light a flat border throws back, exactly. `ior` is ahead over behind.
pub fn fresnel(cos: f32, ior: f32) -> f32 {
    let c = cos.abs().min(1.);
    let g2 = ior * ior - 1. + c * c;
    if g2 <= 0. {
        return 1.;
    }
    let g = g2.sqrt();
    let a = (g - c) / (g + c);
    let b = (c * (g + c) - 1.) / (c * (g - c) + 1.);
    (0.5 * a * a * (1. + b * b)).min(1.)
}

fn five(x: f32) -> f32 {
    let x = (1. - x).clamp(0., 1.);
    let y = x * x;
    y * y * x
}

/// How densely microfacets face `h`.
fn facets(h: V3, a: f32) -> f32 {
    let q = (h[0] * h[0] + h[1] * h[1]) / (a * a) + h[2] * h[2];
    1. / (std::f32::consts::PI * a * a * q * q)
}

/// Smith's lambda: how much of the way `v` the facets hide.
fn hidden(v: V3, a: f32) -> f32 {
    let t2 = (v[0] * v[0] + v[1] * v[1]) / (v[2] * v[2]).max(1e-12);
    ((1. + a * a * t2).sqrt() - 1.) * 0.5
}

/// A facet as it is seen from `v` (above the surface).
fn facet(v: V3, a: f32, u: [f32; 2]) -> V3 {
    let s = unit([v[0] * a, v[1] * a, v[2]]);
    let (phi, z) = (u[0] * std::f32::consts::TAU, (1. - u[1]) * (1. + s[2]) - s[2]);
    let r = (1. - z * z).clamp(0., 1.).sqrt();
    let h = add([r * phi.cos(), r * phi.sin(), z], s);
    unit([h[0] * a, h[1] * a, h[2].max(1e-7)])
}

/// The chance of [`facet`] giving `h`.
fn facet_pdf(v: V3, h: V3, a: f32) -> f32 {
    facets(h, a) * dot(v, h).max(0.) / ((1. + hidden(v, a)) * v[2].max(1e-7))
}

// ------------------------------------------------------------------ what one bounce gives

const SIDE: usize = 32;

/// What a white surface gives back in one bounce, by the angle seen from and the roughness: the
/// share that is so at any angle, and the share only at a glancing one.
struct Table(Vec<[f32; 2]>);

fn grid(i: usize) -> f32 {
    (i as f32 + 0.5) / SIDE as f32
}

/// The same table, for one that reads it elsewhere.
#[cfg(feature = "gpu")]
pub(super) fn given() -> &'static [[f32; 2]] {
    &table().0
}

fn table() -> &'static Table {
    static T: OnceLock<Table> = OnceLock::new();
    // On this thread alone: a worker that waits here for others could be handed work that needs this.
    T.get_or_init(|| {
        Table((0..SIDE * SIDE).map(|i| {
            let (cos, rough) = (grid(i % SIDE), (i / SIDE) as f32 / (SIDE - 1) as f32);
            let (v, a) = ([(1. - cos * cos).sqrt(), 0., cos], (rough * rough).max(MIRROR));
            let (mut all, mut far) = (0., 0.);
            const N: u32 = 256;
            for k in 0..N {
                let u = [(k as f32 + 0.5) / N as f32, (k.reverse_bits() >> 8) as f32 / 16_777_216.];
                let h = facet(v, a, [u[1], u[0]]);
                let l = back(v, h);
                if l[2] > 0. {
                    let g = (1. + hidden(v, a)) / (1. + hidden(v, a) + hidden(l, a));
                    all += g;
                    far += g * five(dot(v, h));
                }
            }
            [(all - far) / N as f32, far / N as f32]
        }).collect())
    })
}

/// Read between the table's points.
fn look<const N: usize>(t: &[[f32; N]], cos: f32, rough: f32) -> [f32; N] {
    let at = |x: f32| {
        let x = x.clamp(0., SIDE as f32 - 1.001);
        (x as usize, x.fract())
    };
    let ((i, fi), (j, fj)) = (at(cos * SIDE as f32 - 0.5), at(rough * (SIDE - 1) as f32));
    std::array::from_fn(|k| lerp(lerp(t[j * SIDE + i][k], t[j * SIDE + i + 1][k], fi), lerp(t[(j + 1) * SIDE + i][k], t[(j + 1) * SIDE + i + 1][k], fi), fj))
}

/// What rough glass keeps of the light in one bounce, going in and coming out, for one `ior`.
pub struct GlassTable {
    ior: f32,
    t: Vec<[f32; 2]>,
}

impl GlassTable {
    pub fn new(ior: f32) -> GlassTable {
        use rayon::prelude::*;
        let t = (0..SIDE * SIDE).into_par_iter().map(|i| {
            let (cos, rough) = (grid(i % SIDE), (i / SIDE) as f32 / (SIDE - 1) as f32);
            let (v, a) = ([(1. - cos * cos).sqrt(), 0., cos], (rough * rough).max(MIRROR));
            [ior, 1. / ior].map(|n| {
                const N: u32 = 512;
                (0..N).map(|k| {
                    let u = [(k.reverse_bits() >> 8) as f32 / 16_777_216., (k as f32 + 0.5) / N as f32];
                    let h = facet(v, a, u);
                    let f = fresnel(dot(v, h), n);
                    let g = |l: V3, on: bool| if on { (1. + hidden(v, a)) / (1. + hidden(v, a) + hidden(l, a)) } else { 0. };
                    let r = back(v, h);
                    let t = bent(v, h, n).map_or(0., |t| g(t, t[2] < 0.));
                    f * g(r, r[2] > 0.) + (1. - f) * t
                }).sum::<f32>() / N as f32
            })
        }).collect();
        GlassTable { ior, t }
    }

    #[cfg(feature = "gpu")]
    pub(super) fn parts(&self) -> (f32, &[[f32; 2]]) {
        (self.ior, &self.t)
    }

    fn keeps(&self, cos: f32, rough: f32, ior: f32) -> f32 {
        let [i, o] = look(&self.t, cos, rough);
        // Glass inside something else is between the two; the table is for one of them in air.
        (if (ior > 1.) == (self.ior > 1.) { i } else { o }).max(0.05)
    }
}

fn back(v: V3, h: V3) -> V3 {
    let k = 2. * dot(v, h);
    [h[0] * k - v[0], h[1] * k - v[1], h[2] * k - v[2]]
}

/// `v` bent through a border facing `h` (on the side of `v`); none where all of it is thrown back.
fn bent(v: V3, h: V3, ior: f32) -> Option<V3> {
    let (e, c) = (1. / ior, dot(v, h));
    let k = 1. - e * e * (1. - c * c);
    if k <= 0. {
        return None;
    }
    let s = e * c - k.sqrt();
    Some([h[0] * s - v[0] * e, h[1] * s - v[1] * e, h[2] * s - v[2] * e])
}

// ------------------------------------------------------------------ the surface

/// The shares of the light each layer deals with, seen from one side.
struct Shares {
    coat: f32,
    metal: f32,
    shine: f32,
    matte: V3,
    glass: f32,
    /// Chance of each being sampled: coat, metal, shine, matte, glass.
    pick: [f32; 5],
}

impl Surface {
    pub fn matte(color: V3) -> Surface {
        Surface { color, metal: 0., alpha: 1., shine: 0., coat: 0., coat_alpha: 1., glass: 0., ior: 1.5, thin: false, bare: false, over: 0., sheen: [0.; 3] }
    }

    /// What a shine of `f0` gives back of the light from `cos`, with what the facets throw at each other.
    fn gives(cos: f32, alpha: f32, f0: f32) -> f32 {
        let [near, far] = look(&table().0, cos, alpha.sqrt());
        (f0 * near + far) * Surface::more(near + far, f0)
    }

    fn more(once: f32, f0: f32) -> f32 {
        1. + f0 * (1. - once) / once.max(0.05)
    }

    fn shares(&self, cos: f32) -> Shares {
        let coat = if self.coat > 0. { self.coat * Surface::gives(cos, self.coat_alpha, 0.04) } else { 0. };
        let under = 1. - coat;
        let metal = under * self.metal;
        let rest = under * (1. - self.metal);
        let glass = rest * self.glass;
        let solid = rest * (1. - self.glass);
        let shine = if self.shine > 0. { Surface::gives(cos, self.alpha, self.shine) } else { 0. };
        let matte = if self.bare { [0.; 3] } else { mul(self.color, solid * (1. - shine)) };
        // The nap takes the place of what is under it, so no light is made: more of it the more it is seen from the side.
        let nap = self.sheen[0].max(self.sheen[1]).max(self.sheen[2]);
        let matte = if nap > 0. && !self.bare {
            let k = nap * (0.06 + 0.94 * (1. - cos).clamp(0., 1.).powi(3));
            std::array::from_fn(|i| lerp(matte[i], self.sheen[i] / nap * solid * (1. - shine), k))
        } else { matte };
        let w = [coat, metal * lum(self.color).max(0.05), solid * shine, lum(matte), glass];
        let sum: f32 = w.iter().sum::<f32>().max(1e-6);
        // Each layer that is there is tried often enough not to be found by luck.
        let some = layers(w, |x| if x > 0. { (x / sum).max(0.1) } else { 0. });
        let sum: f32 = some.iter().sum::<f32>().max(1e-6);
        Shares { coat: self.coat, metal, shine: if self.shine > 0. { solid } else { 0. }, matte, glass, pick: layers(some, |x| x / sum) }
    }

    /// What its matte part sends on of the light that falls on it, and about how much all the rest does.
    pub fn halves(&self, cos: f32) -> (V3, f32) {
        let s = self.shares(cos.max(1e-4));
        let coat = if s.coat > 0. { s.coat * Surface::gives(cos, self.coat_alpha, 0.04) } else { 0. };
        let shine = if s.shine > 0. { s.shine * Surface::gives(cos, self.alpha, self.shine) } else { 0. };
        (s.matte, coat + s.metal * lum(self.color) + shine + s.glass)
    }

    /// Whether light leaves only one way from every layer, so that no lamp can be aimed for.
    pub fn is_mirror(&self) -> bool {
        self.alpha < MIRROR && (self.metal >= 1. || self.glass >= 1.) && (self.coat <= 0. || self.coat_alpha < MIRROR)
    }

    /// What of the light from `l` is sent to `v` (with the slant of `l`), and the chance of
    /// [`Surface::bounce`] taking `l`. Mirrors answer nothing: only their own way counts.
    pub fn answer(&self, v: V3, l: V3, glass: Option<&GlassTable>) -> (V3, f32) {
        let mut out = ([0.; 3], 0.);
        if v[2] <= 0. || l[2] == 0. {
            return out;
        }
        let s = self.shares(v[2]);
        if l[2] > 0. {
            let h = unit(add(v, l));
            let c = dot(v, h).clamp(0., 1.);
            let mut lobe = |alpha: f32, pick: f32, f: V3, f0: V3, w: f32| {
                if pick <= 0. || alpha < MIRROR {
                    return;
                }
                let d = facets(h, alpha);
                let (hv, hl) = (hidden(v, alpha), hidden(l, alpha));
                let [near, far] = look(&table().0, v[2], alpha.sqrt());
                let k = w * d / (4. * v[2] * (1. + hv + hl));
                for i in 0..3 {
                    out.0[i] += k * f[i] * Surface::more(near + far, f0[i]);
                }
                out.1 += pick * d / (4. * v[2] * (1. + hv));
            };
            let far = five(c);
            let flat = |f0: f32| [f0 + (1. - f0) * far; 3];
            lobe(self.coat_alpha, s.pick[0], flat(0.04), [0.04; 3], s.coat);
            lobe(self.alpha, s.pick[1], each(self.color, |f| f + (1. - f) * far), self.color, s.metal);
            lobe(self.alpha, s.pick[2], flat(self.shine), [self.shine; 3], s.shine);
            let cos = l[2] * std::f32::consts::FRAC_1_PI * if self.over > 0. { 1. - self.over } else { 1. };
            for i in 0..3 {
                out.0[i] += s.matte[i] * cos;
            }
            out.1 += s.pick[3] * cos;
        }
        if l[2] < 0. && self.over > 0. {
            let cos = -l[2] * std::f32::consts::FRAC_1_PI * self.over;
            (0..3).for_each(|i| out.0[i] += s.matte[i] * cos);
            out.1 += s.pick[3] * cos;
        }
        if s.pick[4] > 0. && self.alpha >= MIRROR {
            let (f, p) = self.through(v, l, glass);
            out.0.iter_mut().zip(f).for_each(|(o, f)| *o += f * s.glass);
            out.1 += p * s.pick[4];
        }
        out
    }

    /// How a facet of the glass splits light: thrown back, let through. A thin pane has two sides,
    /// between which it goes to and fro.
    pub fn split(&self, cos: f32) -> f32 {
        if self.thin {
            let f = fresnel(cos, self.ior.max(1. / self.ior));
            2. * f / (1. + f)
        } else {
            fresnel(cos, self.ior)
        }
    }

    /// What glass takes the colour of light by, at one of its borders: both together make its colour.
    fn stain(&self) -> V3 {
        if self.thin { self.color } else { self.color.map(f32::sqrt) }
    }

    fn through(&self, v: V3, l: V3, glass: Option<&GlassTable>) -> (V3, f32) {
        let a = self.alpha;
        let once = if self.thin {
            let [near, far] = look(&table().0, v[2], a.sqrt());
            near + far
        } else {
            glass.map_or(1., |g| g.keeps(v[2], a.sqrt(), self.ior))
        };
        // A pane blurs what is behind it as it does what it mirrors.
        let same = l[2] > 0.;
        let m = if self.thin && !same { [l[0], l[1], -l[2]] } else { l };
        if same || self.thin {
            let h = unit(add(v, m));
            let (d, f) = (facets(h, a), self.split(dot(v, h)));
            let share = if same { f } else { 1. - f };
            let p = d / (4. * v[2] * (1. + hidden(v, a))) * share;
            let g = (1. + hidden(v, a)) / (1. + hidden(v, a) + hidden(m, a));
            let c = if same { [1.; 3] } else { self.stain() };
            return (c.map(|c| c * p * g / once), p);
        }
        // Bent: the facet that takes `v` to `l`.
        let mut h = [v[0] + l[0] * self.ior, v[1] + l[1] * self.ior, v[2] + l[2] * self.ior];
        if h[2] < 0. {
            h = mul(h, -1.);
        }
        let h = unit(h);
        let (cv, cl) = (dot(v, h), dot(l, h));
        if cv <= 0. || cl >= 0. {
            return ([0.; 3], 0.);
        }
        let f = fresnel(cv, self.ior);
        let q = cv + self.ior * cl;
        let turn = self.ior * self.ior * -cl / (q * q).max(1e-9);
        let p = facet_pdf(v, h, a) * turn * (1. - f);
        let g = (1. + hidden(v, a)) / (1. + hidden(v, a) + hidden(l, a));
        (self.stain().map(|c| c * p * g / once), p)
    }

    /// Where the light goes on from here, by chance. `pick` chooses the layer.
    pub fn bounce(&self, v: V3, mut pick: f32, u: [f32; 2], side: f32, glass: Option<&GlassTable>) -> Option<Bounce> {
        if v[2] <= 0. {
            return None;
        }
        let s = self.shares(v[2]);
        let mut layer = 4;
        for (i, p) in s.pick.iter().enumerate() {
            if pick < *p {
                layer = i;
                break;
            }
            pick -= p;
        }
        let share = s.pick[layer];
        if share <= 0. {
            return None;
        }
        let (alpha, w) = match layer {
            0 => (self.coat_alpha, s.coat),
            1 => (self.alpha, s.metal),
            2 => (self.alpha, s.shine),
            3 => (1., 1.),
            _ => (self.alpha, s.glass),
        };
        let one = |way: V3, keep: V3, glass: bool| (way[2] != 0.).then_some(Bounce { way, keep: mul(keep, w / share), pdf: 0., alpha: 0., glass });
        let up = [0., 0., 1.];
        if layer == 4 && alpha < MIRROR {
            let f = self.split(v[2]);
            if side < f {
                return one(back(v, up), [1.; 3], true);
            }
            let way = if self.thin { mul(v, -1.) } else { bent(v, up, self.ior)? };
            return one(way, self.stain(), true);
        }
        if layer < 3 && alpha < MIRROR {
            let f = five(v[2]);
            let f0 = match layer { 0 => [0.04; 3], 1 => self.color, _ => [self.shine; 3] };
            return one(back(v, up), f0.map(|x| x + (1. - x) * f), false);
        }
        let way = match layer {
            3 if self.over > 0. && side < self.over => { let w = cosine(u); [w[0], w[1], -w[2]] }
            3 => cosine(u),
            _ => {
                let h = facet(v, alpha, u);
                if layer < 4 || side < self.split(dot(v, h)) {
                    let l = back(v, h);
                    if l[2] <= 0. {
                        return None;
                    }
                    l
                } else if self.thin {
                    let l = back(v, h);
                    if l[2] <= 0. {
                        return None;
                    }
                    [l[0], l[1], -l[2]]
                } else {
                    bent(v, h, self.ior).filter(|l| l[2] < 0.)?
                }
            }
        };
        let (f, pdf) = self.answer(v, way, glass);
        (pdf > 0.).then(|| Bounce { way, keep: mul(f, 1. / pdf), pdf, alpha, glass: layer == 4 })
    }
}

/// Two ways across `n`, all three square to each other (Duff and others 2017).
pub fn frame(n: V3) -> [V3; 2] {
    let s = 1f32.copysign(n[2]);
    let a = -1. / (s + n[2]);
    let b = n[0] * n[1] * a;
    [[1. + s * n[0] * n[0] * a, s * b, -s * n[0]], [b, s + n[1] * n[1] * a, -n[1]]]
}

/// A way in a cone round z whose edge is at `cos`.
pub fn cone(cos: f32, u: [f32; 2]) -> V3 {
    let [x, y] = disc(u);
    let r2 = x * x + y * y;
    // `1 - z` first: it is far below what 1 can be told apart from for the sun.
    let down = r2 * (1. - cos);
    let k = if r2 > 0. { (down * (2. - down) / r2).max(0.).sqrt() } else { 0. };
    [x * k, y * k, 1. - down]
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::render::sample::Sampler;

    /// All a surface sends on of even white light, by its own bounces and by asking every way evenly.
    fn all(s: &Surface, cos: f32, g: Option<&GlassTable>) -> [f32; 3] {
        let v = [(1. - cos * cos).sqrt(), 0., cos];
        let n = 1 << 14;
        let (mut by, mut even, mut chance) = (0f64, 0f64, 0f64);
        for i in 0..n {
            let mut r = Sampler::new(1, 1, 7, i);
            let (p, u, side) = (r.one(), r.two(), r.one());
            if let Some(b) = s.bounce(v, p, u, side, g) {
                by += lum(b.keep) as f64;
            }
            let (f, pdf) = s.answer(v, super::super::sample::ball(r.two()), g);
            even += (lum(f) * 4. * std::f32::consts::PI) as f64;
            chance += (pdf * 4. * std::f32::consts::PI) as f64;
        }
        [by, even, chance].map(|x| (x / n as f64) as f32)
    }

    #[test]
    fn a_white_surface_gives_back_all_the_light_whatever_it_is() {
        let white = Surface::matte([1.; 3]);
        let g = GlassTable::new(1.5);
        for rough in [0.1f32, 0.3, 0.6, 1.] {
            let a = rough * rough;
            for (what, s) in [
                ("matte", white),
                ("plastic", Surface { alpha: a, shine: 0.04, ..white }),
                ("metal", Surface { alpha: a, metal: 1., ..white }),
                ("coated", Surface { alpha: a, metal: 0.5, shine: 0.04, coat: 1., coat_alpha: 0.01, ..white }),
                ("glass", Surface { alpha: a, glass: 1., ..white }),
                ("glass, out", Surface { alpha: a, glass: 1., ior: 1. / 1.5, ..white }),
                ("pane", Surface { alpha: a, glass: 1., thin: true, ..white }),
                ("veil", Surface { alpha: a, shine: 0.04, over: 0.45, ..white }),
                ("velvet", Surface { alpha: a, shine: 0.04, sheen: [1.; 3], ..white }),
            ] {
                for cos in [0.15, 0.5, 0.95] {
                    let [by, even, _] = all(&s, cos, Some(&g));
                    assert!((by - 1.).abs() < 0.03, "{what} at {rough}, {cos}: {by}");
                    // What it says of any way is what its own bounces carry.
                    if rough > 0.2 {
                        assert!((even - by).abs() < 0.06, "{what} at {rough}, {cos}: {even} asked, {by} bounced");
                    }
                }
            }
        }
    }

    #[test]
    fn the_chance_of_a_way_is_what_bounces_go_by() {
        // Bounces counted in a grid of ways against the chance said for each.
        let g = GlassTable::new(1.5);
        let some = Surface { alpha: 0.2, shine: 0.04, metal: 0.3, coat: 0.5, coat_alpha: 0.1, glass: 0.4, ..Surface::matte([0.8, 0.5, 0.3]) };
        for s in [some, Surface { thin: true, ..some }, Surface { ior: 1. / 1.5, ..some }, Surface { over: 0.4, glass: 0., sheen: [0.5, 0.4, 0.2], ..some }] {
            let v = unit([0.6, 0.2, 0.5]);
            const N: u32 = 1 << 16;
            let (mut count, mut said) = ([[0f32; 12]; 8], [[0f32; 12]; 8]);
            let bin = |w: V3| (((w[2] * 0.4999 + 0.5) * 8.) as usize, ((w[1].atan2(w[0]) / std::f32::consts::TAU + 0.5) * 11.999) as usize);
            for i in 0..N {
                let mut r = Sampler::new(3, 1, 7, i);
                let (p, u, side) = (r.one(), r.two(), r.one());
                if let Some(b) = s.bounce(v, p, u, side, Some(&g)) {
                    let (a, b) = bin(b.way);
                    count[a][b] += 1. / N as f32;
                }
                let w = super::super::sample::ball(r.two());
                let (a, b) = bin(w);
                said[a][b] += s.answer(v, w, Some(&g)).1 * 4. * std::f32::consts::PI / N as f32;
            }
            for (c, s) in count.iter().flatten().zip(said.iter().flatten()) {
                assert!((c - s).abs() < 0.006 + 0.12 * s, "{c} bounced, {s} said");
            }
        }
    }

    #[test]
    fn a_frame_is_square_and_a_cone_stays_in_its_edge() {
        for n in [[0., 0., 1.], [0., 0., -1.], unit([1., 2., -3.]), unit([-0.3, 0.1, 0.9])] {
            let [a, b] = frame(n);
            for (x, y) in [(a, b), (a, n), (b, n)] {
                assert!(dot(x, y).abs() < 1e-5);
            }
            let c = relay_mesh::math::cross(a, b);
            assert!((dot(c, n) - 1.).abs() < 1e-5, "{n:?}");
        }
        for i in 0..64 {
            let w = cone(0.99999, Sampler::new(1, 2, 3, i).two());
            assert!(w[2] >= 0.999989 && (dot(w, w) - 1.).abs() < 1e-5);
        }
    }
}

//! A sky with weather in it: the air's own light by where the sun stands, and clouds with volume lit by
//! it. It lights a picture, is what is seen behind it, and is written out as a `.hdr` for an engine.
//!
//! The air is worked out as Hillaire does (2020: light thrown about once along the way, and many times
//! over as one even share). Clouds are either heaped (balls piled on a flat foot, their skin broken up by
//! rounder and rounder bumps, as cumulus is) or lie in layers that the wind has torn.

use super::ask::Opts;
use super::eye::Eye;
use super::light::{way_of, Light, World};
use super::sample::hash;
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use serde::Serialize;
use serde_json::Value;
use std::f32::consts::{PI, TAU};
use std::sync::{Arc, Mutex, OnceLock};

type Res<T> = Result<T, String>;

/// `art_spec("sky")`.
pub const SPEC: &str = r##"A sky with weather: the air's own light for where the sun is, clouds with volume, and what lies between near and far.
p.sky("cumulus", sun=(40, 25))      of a place: every picture of it has this
render(.., sky="dusk") or sky={"kind": "dusk", "sun": [30, 4], ..}      of one picture. It takes the place of light, env and background
kind     fair (small clouds) cumulus (large lit heaps) towering dawn dusk torn (layers in shreds) overcast storm clear night
sun      (turn, height) in degrees: turn 0 straight ahead of the place's eye (without a place: +Y), + to the right, 180 behind it
clouds   0..1 how much of the sky they take   size  times the usual   high  metres to their foot   seed   wind degrees they are drawn out along
warm     -1..1   power  times as bright   stars 0..1   hazy 0..4 how much dust is in the air (1 the kind's own)
ranges   0..3 mountains along the horizon, three rows of them, each paler: 1 behind a valley or among mountains, unless said; 0 none
hold     True: a low sun stays behind the hill that hides it; else it goes to the nearest place from which it reaches the land before the eye
air      how far off things fade: "clear" "soft" "misty" "valley" (mist lies low) "sea" (a level sea of fog) or
         {far: metres till two thirds are hidden, mist: metres high it lies, thick: metres through it one sees, level: its height,
          uneven 0..1, billows m, color, rays: 0..1 how much shadows show in it}; False: none"##;

pub const KINDS: &[&str] = &["fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night"];
pub const AIRS: &[&str] = &["clear", "soft", "misty", "valley", "sea"];

/// What lies between near and far.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct AirAsk {
    /// Metres till two thirds of a thing are hidden.
    pub far: f32,
    /// Mist that lies low: how high it goes, how far one sees in it, and the height it lies at (the lowest
    /// ground when none). `flat` has a top like water.
    pub mist: f32,
    pub thick: f32,
    pub level: Option<f32>,
    pub flat: f32,
    pub uneven: f32,
    pub billows: Option<f32>,
    pub color: Option<V3>,
    pub rays: f32,
}

fn nought(x: &f32) -> bool { *x == 0. }

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct SkyAsk {
    pub kind: String,
    /// Degrees to the right of straight ahead, and over the horizon.
    pub sun: [f32; 2],
    pub clouds: f32,
    pub size: f32,
    pub high: Option<f32>,
    pub seed: u32,
    pub wind: f32,
    pub warm: f32,
    pub power: f32,
    pub stars: f32,
    pub hazy: f32,
    pub air: Option<AirAsk>,
    /// How high mountains stand along the horizon, in three rows one behind the other: 1 as they do at the end of a great valley.
    #[serde(skip_serializing_if = "nought")]
    pub ranges: f32,
    /// Its sun stays where it was said, behind a hill too.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub hold: bool,
    /// The way straight ahead is, in degrees from +Y to the right. The place's eye says it.
    pub ahead: f32,
}

/// What a kind of sky is made of.
struct Kind {
    sun: [f32; 2],
    /// Heaped clouds: how much of the sky they take, how wide one is, and how much higher than wide.
    heaps: f32,
    wide: f32,
    tall: f32,
    /// Layers: how much of the sky, how high, how thick.
    layer: f32,
    high: f32,
    thick: f32,
    /// The thinnest, high over all.
    veil: f32,
    dust: f32,
    air: &'static str,
}

fn kind(s: &str) -> Kind {
    let k = Kind { sun: [35., 38.], heaps: 0., wide: 1400., tall: 0.7, layer: 0., high: 3000., thick: 500., veil: 0.2, dust: 1., air: "clear" };
    match s {
        "fair" => Kind { heaps: 0.45, wide: 1300., tall: 0.42, veil: 0.24, ..k },
        "cumulus" => Kind { sun: [58., 34.], heaps: 0.75, wide: 3300., tall: 0.60, veil: 0.3, air: "soft", ..k },
        "towering" => Kind { sun: [62., 26.], heaps: 0.75, wide: 4600., tall: 0.95, veil: 0.35, air: "soft", ..k },
        "dawn" => Kind { sun: [-38., 5.], heaps: 0.62, wide: 3400., tall: 0.40, layer: 0.26, high: 4200., thick: 420., veil: 0.25, dust: 1.6, air: "sea" },
        "dusk" => Kind { sun: [12., 3.5], heaps: 0., layer: 0.62, high: 3600., thick: 620., veil: 0.5, dust: 2.4, air: "valley", ..k },
        "torn" => Kind { sun: [30., 22.], layer: 0.62, high: 2400., thick: 700., veil: 0.3, dust: 1.3, air: "soft", ..k },
        "overcast" => Kind { sun: [30., 40.], layer: 0.97, high: 1500., thick: 900., veil: 0., dust: 1.6, air: "misty", ..k },
        "storm" => Kind { sun: [60., 24.], layer: 0.86, high: 1700., thick: 1300., veil: 0., dust: 1.6, air: "misty", ..k },
        "night" => Kind { sun: [35., 40.], layer: 0.34, high: 5200., thick: 190., veil: 0.3, ..k },
        _ => Kind { veil: 0.06, ..k },
    }
}

fn air(s: &str) -> AirAsk {
    let k = AirAsk { far: 9000., mist: 0., thick: 120., level: None, flat: 0., uneven: 0.6, billows: None, color: None, rays: 0.7 };
    match s {
        "soft" => AirAsk { far: 3200., ..k },
        "misty" => AirAsk { far: 700., mist: 60., thick: 420., ..k },
        // What is a kilometre off keeps its light and its shade; the mist lies in banks, and leaves ground between them.
        "valley" => AirAsk { far: 2600., mist: 28., thick: 230., uneven: 1., billows: Some(210.), ..k },
        "sea" => AirAsk { far: 3600., mist: 30., thick: 14., flat: 1., uneven: 0.5, ..k },
        _ => k,
    }
}

fn one_of(what: &str, said: &str, there: &[&str]) -> Res<()> {
    if there.contains(&said) { return Ok(()) }
    Err(match crate::starlib::nearest(said, there) {
        Some(n) => format!("no {what} named {said:?}; did you mean {n:?}?"),
        None => format!("no {what} named {said:?}; there are {}", there.join(", ")),
    })
}

impl AirAsk {
    fn read(v: &Value, own: &str) -> Res<Option<AirAsk>> {
        let named = |s: &str| one_of("air", s, AIRS).map(|_| air(s));
        Ok(Some(match v {
            Value::Null | Value::Bool(true) => air(own),
            Value::Bool(false) => return Ok(None),
            Value::String(s) => named(s)?,
            Value::Number(n) => AirAsk { far: n.as_f64().filter(|x| *x > 0.).ok_or("sky `air` is metres till two thirds of a thing are hidden, above 0")? as f32, ..air("clear") },
            v => {
                let o = Opts::of(v, "sky `air`", &["like", "far", "mist", "thick", "level", "flat", "uneven", "billows", "color", "rays"])?;
                let k = match o.text("like")? { Some(s) => named(s)?, None => air(own) };
                AirAsk {
                    far: o.part("far", k.far, 1., 1e6)?, mist: o.part("mist", k.mist, 0., 1e4)?, thick: o.part("thick", k.thick, 0.1, 1e6)?, level: o.get("level").map(|_| o.num("level", 0.)).transpose()?,
                    flat: o.part("flat", k.flat, 0., 1.)?, uneven: o.part("uneven", k.uneven, 0., 1.)?, billows: o.get("billows").map(|_| o.part("billows", 1., 0.01, 1e5)).transpose()?, color: o.color("color")?, rays: o.part("rays", k.rays, 0., 1.)?,
                }
            }
        }))
    }
}

impl SkyAsk {
    pub fn read(v: &Value) -> Res<SkyAsk> {
        let named;
        let v = match v { Value::String(s) => { named = serde_json::json!({"kind": s}); &named } v => v };
        let o = Opts::of(v, "sky", &["kind", "sun", "clouds", "size", "high", "seed", "wind", "warm", "power", "stars", "hazy", "air", "ahead", "hold", "ranges"])?;
        let name = o.text("kind")?.unwrap_or("cumulus").to_string();
        one_of("sky", &name, KINDS)?;
        let k = kind(&name);
        let sun = match o.get("sun") {
            None => k.sun,
            Some(v) => super::ask::nums::<2>(v).filter(|s| (-90. ..=90.).contains(&s[1])).ok_or_else(|| format!("sky `sun` is (turn, height) in degrees: how far to the right of straight ahead, and how high over the horizon (90 overhead), not {v}"))?,
        };
        Ok(SkyAsk {
            sun, clouds: o.part("clouds", 0.5, 0., 1.)?, size: o.part("size", 1., 0.05, 20.)?, high: o.get("high").map(|_| o.part("high", 1000., 50., 15000.)).transpose()?, seed: o.part("seed", 1., 0., 4e9)? as u32, wind: o.num("wind", 65.)?,
            warm: o.part("warm", 0., -1., 1.)?, power: o.part("power", 1., 0., 1000.)?, stars: o.part("stars", if name == "night" { 1. } else if name == "dawn" { 0.4 } else { 0. }, 0., 1.)?, hazy: o.part("hazy", 1., 0., 4.)?,
            air: AirAsk::read(o.get("air").unwrap_or(&Value::Null), k.air)?, ahead: o.num("ahead", 0.)?, hold: o.flag("hold", false)?, ranges: o.part("ranges", 0., 0., 3.)?, kind: name,
        })
    }

    /// The way to the sun.
    pub fn way(&self) -> V3 {
        let (s, c) = (self.sun[0] + self.ahead).to_radians().sin_cos();
        let (z, h) = self.sun[1].to_radians().sin_cos();
        [s * h, c * h, z]
    }
}

// ------------------------------------------------------------------ the air (kilometres)

const GROUND: f32 = 6360.;
const TOP: f32 = 6460.;
/// What a kilometre of clean air at the ground throws about, red to blue; what ozone takes.
const CLEAN: V3 = [5.802e-3, 13.558e-3, 33.1e-3];
const OZONE: V3 = [0.65e-3, 1.881e-3, 0.085e-3];
const DUST: f32 = 3.996e-3;

fn each(f: impl Fn(usize) -> f32) -> V3 {
    std::array::from_fn(f)
}

fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

/// How far to a ball round the earth's middle from inside it, by the height and the way's cosine to up.
fn out(r: f32, mu: f32, ball: f32) -> f32 {
    -r * mu + (r * r * (mu * mu - 1.) + ball * ball).max(0.).sqrt()
}

/// Whether a way meets the ground, and how far on.
fn down(r: f32, mu: f32) -> Option<f32> {
    let h = r * r * (mu * mu - 1.) + GROUND * GROUND;
    (mu < 0. && h >= 0.).then(|| (-r * mu - h.sqrt()).max(0.))
}

struct Skyward {
    dust: f32,
    /// How much light gets through from a height, by the way's cosine; and what is thrown about many times.
    lets: Vec<V3>,
    many: Vec<V3>,
}

const LH: usize = 32;
const LM: usize = 128;
const MH: usize = 16;

impl Skyward {
    fn new(dust: f32) -> Skyward {
        let mut s = Skyward { dust, lets: Vec::new(), many: Vec::new() };
        s.lets = (0..LH * LM).into_par_iter().map(|i| {
            let (r, mu) = (GROUND + ((i / LM) as f32 / (LH - 1) as f32).powi(2) * (TOP - GROUND), Self::mu((i % LM) as f32 / (LM - 1) as f32));
            if down(r, mu).is_some() { return [0.; 3] }
            let far = out(r, mu, TOP);
            const N: usize = 48;
            let mut sum = [0f32; 3];
            for k in 0..N {
                // Closer together near where it starts, which is the thickest of it.
                let (a, b) = ((k as f32 / N as f32).powi(2) * far, ((k + 1) as f32 / N as f32).powi(2) * far);
                let t = (a + b) / 2.;
                let e = s.stops(((r * r + t * t + 2. * r * t * mu).sqrt() - GROUND).max(0.));
                sum = each(|c| sum[c] + e[c] * (b - a));
            }
            sum.map(|x| (-x).exp())
        }).collect();
        s.many = (0..MH * MH).into_par_iter().map(|i| {
            let (r, mus) = (GROUND + 0.01 + (i / MH) as f32 / (MH - 1) as f32 * 40., (i % MH) as f32 / (MH - 1) as f32 * 2. - 1.);
            let sun = [(1. - mus * mus).max(0.).sqrt(), 0., mus];
            const WAYS: usize = 64;
            let (mut l, mut f) = ([0f32; 3], [0f32; 3]);
            for k in 0..WAYS {
                let z = 1. - (k as f32 + 0.5) / WAYS as f32 * 2.;
                let (sn, cs) = (k as f32 * 2.399_963).sin_cos();
                let d = [(1. - z * z).sqrt() * cs, (1. - z * z).sqrt() * sn, z];
                let (a, b) = s.once(r, d, sun, true);
                l = add(l, a);
                f = add(f, b);
            }
            each(|c| l[c] / WAYS as f32 / (1. - (f[c] / WAYS as f32).min(0.95)))
        }).collect();
        s
    }

    /// Most of the table is for ways near the horizon.
    fn mu(u: f32) -> f32 {
        let x = u * 2. - 1.;
        x * x * x.signum()
    }

    fn stops(&self, h: f32) -> V3 {
        let (r, m, o) = Self::thick(h);
        each(|c| CLEAN[c] * r + DUST * 1.11 * self.dust * m + OZONE[c] * o)
    }

    fn thick(h: f32) -> (f32, f32, f32) {
        ((-h / 8.).exp(), (-h / 1.2).exp(), (1. - (h - 25.).abs() / 15.).max(0.))
    }

    /// How much of the sun gets to a height.
    fn through(&self, h: f32, mu: f32) -> V3 {
        let y = (h.max(0.) / (TOP - GROUND)).sqrt().min(1.) * (LH - 1) as f32;
        let x = (mu.abs().sqrt() * mu.signum() * 0.5 + 0.5) * (LM - 1) as f32;
        let (i, j) = ((x as usize).min(LM - 2), (y as usize).min(LH - 2));
        let (u, v) = (x - i as f32, y - j as f32);
        let p = |a: usize, b: usize| self.lets[(j + b) * LM + i + a];
        each(|c| (p(0, 0)[c] * (1. - u) + p(1, 0)[c] * u) * (1. - v) + (p(0, 1)[c] * (1. - u) + p(1, 1)[c] * u) * v)
    }

    fn over(&self, h: f32, mus: f32) -> V3 {
        let y = (h / 40.).clamp(0., 1.) * (MH - 1) as f32;
        let x = (mus * 0.5 + 0.5).clamp(0., 1.) * (MH - 1) as f32;
        let (i, j) = ((x as usize).min(MH - 2), (y as usize).min(MH - 2));
        let (u, v) = (x - i as f32, y - j as f32);
        let p = |a: usize, b: usize| self.many[(j + b) * MH + i + a];
        each(|c| (p(0, 0)[c] * (1. - u) + p(1, 0)[c] * u) * (1. - v) + (p(0, 1)[c] * (1. - u) + p(1, 1)[c] * u) * v)
    }

    /// The light that comes along a way, for a sun of 1. `even`: thrown all ways alike, with how much of an
    /// even light all round would be thrown on in its second; else as it is, and what is left of what is behind.
    fn once(&self, r: f32, d: V3, sun: V3, even: bool) -> (V3, V3) {
        let mu = d[2];
        let hit = down(r, mu);
        let far = hit.unwrap_or_else(|| out(r, mu, TOP));
        let n = if even { 20 } else { 40 };
        let cos = dot(d, sun);
        let (pr, pm) = if even { (1. / (4. * PI), 1. / (4. * PI)) } else { (3. / (16. * PI) * (1. + cos * cos), forward(0.78, cos)) };
        let (mut l, mut left, mut f) = ([0f32; 3], [1f32; 3], [0f32; 3]);
        for k in 0..n {
            let (a, b) = ((k as f32 / n as f32).powi(2) * far, ((k + 1) as f32 / n as f32).powi(2) * far);
            let t = a + (b - a) * 0.4;
            let q = [d[0] * t, d[1] * t, r + d[2] * t];
            let rr = len(q);
            let h = (rr - GROUND).max(0.);
            let (tr, tm, _) = Self::thick(h);
            let e = self.stops(h);
            let mus = dot(q, sun) / rr;
            // The earth's own shadow has a soft edge.
            let lit = self.through(h, mus);
            let many = if even || self.many.is_empty() { [0.; 3] } else { self.over(h, mus) };
            for c in 0..3 {
                let (sr, sm) = (CLEAN[c] * tr, DUST * self.dust * tm);
                let go = (-e[c] * (b - a)).exp();
                let some = (1. - go) / e[c].max(1e-9) * left[c];
                l[c] += some * ((sr * pr + sm * pm) * lit[c] + (sr + sm) * many[c]);
                f[c] += some * (sr + sm);
                left[c] *= go;
            }
        }
        if hit.is_some() {
            let g = self.through(0., sun[2]);
            l = each(|c| l[c] + left[c] * g[c] * sun[2].max(0.) * 0.2 / PI);
        }
        (l, if even { f } else { left })
    }
}

/// How much goes on ahead at a cosine (Henyey and Greenstein).
fn forward(g: f32, cos: f32) -> f32 {
    let d = (1. + g * g - 2. * g * cos).max(1e-4);
    (1. - g * g) / (4. * PI * d * d.sqrt())
}

// ------------------------------------------------------------------ clouds (metres)

/// A block of noise that meets itself on every side: in its first smooth hills, in its second how far it is
/// to the nearest of scattered points (0 at one), both 0 to 1.
struct Grain {
    v: Vec<[f32; 2]>,
}

const GN: usize = 96;
/// How many points a side the second has.
const CELLS: i32 = 8;

fn grain() -> &'static Grain {
    static G: OnceLock<Grain> = OnceLock::new();
    // The first to ask may be a thread of many: made there with a plain lock, they would wait for each other for ever.
    crate::threads::once(&G, || {
        let v = (0..GN * GN * GN).into_par_iter().map(|i| {
            let p = [i % GN, i / GN % GN, i / (GN * GN)].map(|x| x as f32 / GN as f32);
            let (mut s, mut by, mut all) = (0., 1., 0.);
            for o in 0..3 {
                let n = 6 << o;
                s += crate::tex::noise::smooth(p.map(|x| x * n as f32), 0x5eed + o as u32, [n; 3]) * by;
                all += by;
                by *= 0.5;
            }
            let q = p.map(|x| x * CELLS as f32);
            let c = q.map(|x| x as i32);
            let mut near = 9f32;
            for z in -1..=1 { for y in -1..=1 { for x in -1..=1 {
                let at = [c[0] + x, c[1] + y, c[2] + z];
                let id = at.map(|a| a.rem_euclid(CELLS));
                let h = crate::tex::noise::hash(id[0], id[1], id[2], 0x77);
                let o = [h & 1023, h >> 10 & 1023, h >> 20 & 1023].map(|x| x as f32 / 1023. * 0.86 + 0.07);
                let d: f32 = (0..3).map(|k| (at[k] as f32 + o[k] - q[k]).powi(2)).sum();
                near = near.min(d);
            } } }
            [(s / all * 0.75 + 0.5).clamp(0., 1.), near.sqrt().min(1.)]
        }).collect();
        Grain { v }
    })
}

impl Grain {
    /// At a place given in blocks.
    #[inline]
    fn at(&self, p: V3) -> [f32; 2] {
        let q = p.map(|x| (x - x.floor()) * GN as f32);
        let i = q.map(|x| (x as usize).min(GN - 1));
        let f: V3 = each(|k| q[k] - i[k] as f32);
        let j = i.map(|x| if x + 1 == GN { 0 } else { x + 1 });
        let at = |x: usize, y: usize, z: usize| self.v[x + GN * (y + GN * z)];
        let mix = |a: [f32; 2], b: [f32; 2], t: f32| [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
        let row = |y: usize, z: usize| mix(at(i[0], y, z), at(j[0], y, z), f[0]);
        mix(mix(row(i[1], i[2]), row(j[1], i[2]), f[1]), mix(row(i[1], j[2]), row(j[1], j[2]), f[1]), f[2])
    }
}

/// One heaped cloud: balls on a flat foot, all of it in a ball of its own.
struct Heap {
    mid: V3,
    reach: f32,
    foot: f32,
    top: f32,
    /// How large its bumps are.
    grain: f32,
    seed: V3,
    x: Vec<[f32; 8]>,
    y: Vec<[f32; 8]>,
    z: Vec<[f32; 8]>,
    r: Vec<[f32; 8]>,
}

impl Heap {
    fn grown(at: [f32; 2], wide: f32, tall: f32, foot: f32, seed: u32) -> Heap {
        let mut n = 0u32;
        let mut luck = || { n += 1; crate::tex::noise::unit(hash(seed ^ n.wrapping_mul(0x9e37_79b9))) };
        let mut balls: Vec<[f32; 4]> = Vec::new();
        let long = luck() * TAU;
        let (sn, cs) = long.sin_cos();
        // A wide low heap on one foot, and out of it some towers, the highest near the middle.
        for i in 0..14 {
            let (a, r) = (i as f32 * 2.399_963 + luck(), ((i as f32 + 0.5) / 14.).sqrt());
            let (x, y) = (a.cos() * r * wide * 0.62, a.sin() * r * wide * 0.40);
            let k = wide * (0.21 - 0.09 * r) * (0.8 + 0.4 * luck());
            balls.push([x * cs - y * sn, x * sn + y * cs, k * 0.45, k]);
        }
        let towers = 3 + (luck() * 4.) as usize;
        for t in 0..towers {
            let along = if t == 0 { luck() * 0.3 - 0.15 } else { (t as f32 / towers as f32 - 0.5) * 1.35 + luck() * 0.25 };
            let side = (luck() - 0.5) * 0.4;
            let mid = [(along * cs - side * sn) * wide * 0.6, (along * sn + side * cs) * wide * 0.6];
            let h = tall * wide * if t == 0 { 1. } else { 0.25 + 0.55 * luck() * (1. - along.abs()).max(0.2) };
            let foot = wide * if t == 0 { 0.27 } else { 0.16 + 0.10 * luck() };
            let mut z = foot * 0.35;
            let (mut lx, mut ly) = (0., 0.);
            while z < h {
                // Each ball smaller than the one it sits on, the last still a good part of the first.
                let r = foot * (1. - 0.62 * (z / h).powf(1.4)) * (0.88 + 0.24 * luck());
                balls.push([mid[0] + lx, mid[1] + ly, z, r]);
                // Buds on its sides.
                for _ in 0..4 {
                    let (a, up) = (luck() * TAU, luck() * 1.3 - 0.35);
                    let k = r * (0.30 + 0.34 * luck());
                    let f = (1. - up * up).max(0.1).sqrt();
                    balls.push([mid[0] + lx + a.cos() * f * r * 0.9, mid[1] + ly + a.sin() * f * r * 0.9, z + up * r * 0.9, k]);
                }
                z += r * (0.55 + 0.3 * luck());
                lx += (luck() - 0.5) * r * 0.8;
                ly += (luck() - 0.5) * r * 0.8;
            }
        }
        balls.retain(|b| b[3] > wide * 0.02);
        let top = balls.iter().map(|b| b[2] + b[3]).fold(0., f32::max);
        let reach = balls.iter().map(|b| (b[0] * b[0] + b[1] * b[1] + (b[2] - top / 2.).powi(2)).sqrt() + b[3]).fold(0., f32::max) * 1.06;
        while !balls.len().is_multiple_of(8) { balls.push([0., 0., -1e7, 0.]); }
        let col = |k: usize, by: f32| balls.as_chunks::<8>().0.iter().map(|c| std::array::from_fn(|i| c[i][k] + by)).collect::<Vec<[f32; 8]>>();
        Heap { mid: [at[0], at[1], foot + top / 2.], reach, foot, top: foot + top, grain: wide, seed: [luck() * 7., luck() * 7., luck() * 7.], x: col(0, at[0]), y: col(1, at[1]), z: col(2, foot), r: col(3, 0.) }
    }

    /// How far it is to its balls (below 0 within one).
    #[inline]
    fn far(&self, p: V3) -> f32 {
        let mut best = [f32::MAX; 8];
        for (((x, y), z), r) in self.x.iter().zip(&self.y).zip(&self.z).zip(&self.r) {
            for i in 0..8 {
                let (a, b, c) = (x[i] - p[0], y[i] - p[1], z[i] - p[2]);
                let d = (a * a + b * b + c * c).sqrt() - r[i];
                best[i] = if d < best[i] { d } else { best[i] };
            }
        }
        best.iter().copied().fold(f32::MAX, f32::min)
    }

    /// How deep in it a place is, metres, its skin broken up as finely as `least` metres.
    #[inline]
    fn deep(&self, p: V3, least: f32) -> f32 {
        let d = self.far(p);
        let most = self.grain * 0.11;
        if d > most { return -(d - most * 0.8) }
        let g = grain();
        let q: V3 = each(|k| p[k] / self.grain + self.seed[k]);
        // Drawn about a little, then bump on bump, each lot rounder outside than in.
        let w = g.at([q[0] * 0.21, q[1] * 0.21, q[2] * 0.21]);
        let q = [q[0] + w[0] * 0.10, q[1] + w[1] * 0.08, q[2] + w[0] * 0.07];
        let mut s = 0.;
        let mut k = 3.1;
        let mut by = 0.125;
        while self.grain / k > least && by > 0.003 {
            let n = g.at(q.map(|x| x * k / CELLS as f32));
            // Round outside, creased where two meet.
            let b = 1. - n[1] * n[1] * 1.15;
            s += (b - 0.62 + (n[0] - 0.5) * 0.4) * by;
            k *= 2.13;
            by *= 0.56;
        }
        let up = (p[2] - self.foot) / (self.top - self.foot);
        // Its foot is level and frayed.
        let foot = (p[2] - self.foot) + (w[0] - 0.5) * self.grain * 0.05 + s * self.grain * 0.25;
        (-(d) + s * self.grain * (0.55 + 0.6 * up.clamp(0., 1.))).min(foot)
    }
}

/// Clouds in a layer that the wind has drawn out and torn.
struct Layer {
    high: f32,
    thick: f32,
    much: f32,
    /// How wide its shreds are, and the wind.
    wide: f32,
    wind: [f32; 2],
    seed: V3,
}

impl Layer {
    /// How much is there, 0 to 1.
    fn at(&self, p: V3, least: f32) -> f32 {
        let g = grain();
        let along = p[0] * self.wind[0] + p[1] * self.wind[1];
        let side = p[1] * self.wind[0] - p[0] * self.wind[1];
        let q = [along / self.wide * 0.42 + self.seed[0], side / self.wide + self.seed[1], self.seed[2]];
        let w = g.at([q[0] * 0.13, q[1] * 0.13, 0.3 + self.seed[2]]);
        let q = [q[0] + (w[0] - 0.5) * 1.6, q[1] + (w[1] - 0.5) * 1.1, q[2]];
        // Large shapes, and shreds in them.
        let a = g.at([q[0] / 6., q[1] / 6., q[2]])[0];
        let b = g.at([q[0] / 2.1, q[1] / 2.1, q[2] + 0.4])[0];
        let there = (a * 0.66 + b * 0.34 - 0.5) * 2.1 + (self.much * 2. - 1.) * 0.78;
        if there <= 0. { return 0. }
        let z = (p[2] - self.high) / self.thick;
        // Flat under, heaped on top.
        let high = there.min(1.) * (0.35 + 0.65 * w[1]);
        let z = if z < 0. { z * 3.4 } else { z };
        let mut d = high - z.abs();
        if d <= -0.35 { return 0. }
        // Where there is little of it bumps only wear it away, or scraps with an edge would hang in the open sky; and the finer
        // they are the longer the wind has drawn them.
        let some = (there * 1.7).min(1.);
        let mut k = 1.1;
        let mut by = 0.40;
        let mut long = 1.;
        while self.wide / k > least && by > 0.03 {
            let n = g.at([q[0] * k * long / 3., q[1] * k / 3., p[2] / self.wide * k / 3. + self.seed[1]]);
            let more = (0.52 - n[1]) * by + (n[0] - 0.5) * by * 0.7;
            d += if more > 0. { more * some } else { more };
            k *= 2.2;
            by *= 0.62;
            long *= 0.72;
        }
        // Thin at its edge, and only the thick of it hides what is behind.
        let d = d.clamp(0., 1.);
        d * (0.35 + 1.4 * d) * (0.12 + 0.88 * some * some)
    }
}

/// A sky, ready to be looked at.
pub struct Weather {
    pub ask: SkyAsk,
    pub way: V3,
    /// The sun on a place that faces it, and the light of all the rest from straight above on the mean.
    pub sun: V3,
    pub shade: V3,
    air: Skyward,
    /// The sun over the clouds.
    on_clouds: V3,
    heaps: Vec<Heap>,
    layer: Option<Layer>,
    veil: f32,
    /// How low the sun is, 0 to 1.
    low: f32,
    by: V3,
    /// The clear sky for quick looking: by turn from the sun and height.
    clear: Vec<V3>,
    /// Where the night's light is.
    moon: bool,
    /// What the lamps of a town throw on the foot of its clouds.
    under: V3,
}

const CW: usize = 96;
const CH: usize = 128;
/// How high the eye is over the ground, in kilometres.
const EYE: f32 = 0.15;
/// What a metre of a heaped cloud stops, and of a layer.
const DENSE: f32 = 0.045;
const THIN: f32 = 0.009;

impl Weather {
    /// [`Weather::new`], and the light all round it, `wide` across: as they were found the last time.
    pub fn kept(ask: &SkyAsk, wide: usize) -> (Arc<Weather>, Arc<World>) {
        static ALL: Shelf<(Arc<Weather>, Arc<World>)> = Mutex::new(Vec::new());
        kept(&ALL, 6, format!("{wide} {ask:?}"), || { let w = Weather::new(ask); let round = w.world(wide); (Arc::new(w), Arc::new(round)) })
    }

    /// [`Weather::plate`], as it was found the last time.
    pub fn plate_kept(&self, eye: &Eye, size: [u32; 2]) -> Plate {
        static ALL: Shelf<Plate> = Mutex::new(Vec::new());
        // A film has a new one for each of its pictures: the few last are enough, and take little room.
        kept(&ALL, 6, format!("{size:?} {eye:?} {:?}", self.ask), || self.plate(eye, size))
    }

    pub fn new(ask: &SkyAsk) -> Weather {
        let k = kind(&ask.kind);
        let way = ask.way();
        let moon = ask.kind == "night";
        let air = Skyward::new(k.dust * ask.hazy);
        let (s, c) = ask.wind.to_radians().sin_cos();
        let luck = |i: u32| crate::tex::noise::unit(hash(ask.seed ^ 0xc10d ^ i.wrapping_mul(0x9e37_79b9)));
        let much = |own: f32| if ask.clouds <= 0.5 { own * ask.clouds * 2. } else { own + (1. - own) * (ask.clouds - 0.5) * 2. };
        let mut heaps = Vec::new();
        if k.heaps > 0. && ask.clouds > 0. {
            let wide = k.wide * ask.size;
            let step = wide * 1.7;
            let n = ((52_000. / step) as i32).min(22);
            let share = much(k.heaps);
            let foot = ask.high.unwrap_or(900. + 0.12 * wide);
            for y in -n..=n { for x in -n..=n {
                let h = hash(ask.seed ^ hash((x + 999) as u32 ^ hash((y + 999) as u32)));
                let l = |k: u32| crate::tex::noise::unit(hash(h ^ k));
                let at = [(x as f32 + 0.5 + (l(1) - 0.5) * 0.9) * step, (y as f32 + 0.5 + (l(2) - 0.5) * 0.9) * step];
                // They come in groups, with open sky between.
                let group = grain().at([at[0] / 60_000. + luck(1), at[1] / 60_000. + luck(2), luck(3)])[0];
                if l(3) > share * (0.35 + 1.3 * ((group - 0.35) / 0.3).clamp(0., 1.)) || at[0].hypot(at[1]) < step * 1.7 { continue }
                let size = 0.5 + 0.9 * l(4) * l(4) + 0.25 * l(5);
                heaps.push(Heap::grown(at, wide * size, k.tall * (0.65 + 0.6 * l(6)), foot * (0.97 + 0.06 * l(7)), h));
            } }
        }
        // A night that is shut has rain over it: that hangs low and is lit from under by the lamps of a town, not a high sheet drawn out by the wind.
        let k = if moon && ask.clouds > 0.85 { Kind { high: 750., thick: 700., layer: 0.97, ..k } } else { k };
        let under = moon && ask.clouds > 0.85;
        let layer = (k.layer > 0. && ask.clouds > 0.).then(|| Layer { high: ask.high.unwrap_or(k.high), thick: k.thick * ask.size.sqrt(), much: much(k.layer), wide: if under { 2300. } else { 1700. } * ask.size, wind: [s, c], seed: [luck(4) * 9., luck(5) * 9., luck(6) * 9.] });
        let mut w = Weather { ask: ask.clone(), way, sun: [0.; 3], shade: [0.; 3], air, on_clouds: [0.; 3], heaps, layer, veil: k.veil * (ask.clouds * 2.).min(1.), low: if moon { 0. } else { 1. - crate::sculpt::grid::smoothstep(2., 16., ask.sun[1]) }, by: [1.; 3], clear: Vec::new(), moon, under: [0.; 3] };
        // As bright as an eye that is used to it finds it: a dusk is darker than noon, but not a thousand times.
        let seen = Vec::from_iter((0..CW * CH).into_par_iter().map(|i| w.air.once(GROUND + EYE, w.spot((i % CW) as f32 / (CW - 1) as f32, (i / CW) as f32 / (CH - 1) as f32), way, false).0).collect::<Vec<_>>());
        w.clear = seen;
        let (mut all, mut sum) = ([0f32; 3], 0f32);
        for i in 0..256 {
            let z = (i as f32 + 0.5) / 256.;
            let (sn, cs) = (i as f32 * 2.399_963).sin_cos();
            let l = w.open([(1. - z * z).sqrt() * cs, (1. - z * z).sqrt() * sn, z]);
            all = add(all, mul(l, z));
            sum += z;
        }
        let sky = mul(all, PI / sum);
        let sun = w.air.through(EYE, way[2]);
        let whole = lum(add(sky, mul(sun, way[2].max(0.02))));
        let mut by = (8.2 / whole.max(1e-6)) * (whole / 0.75).min(1.).powf(0.95);
        if moon { by *= 0.055 }
        by *= ask.power;
        let warm = ask.warm;
        w.by = [by * (1. + 0.28 * warm), by * (1. + 0.02 * warm), by * (1. - 0.30 * warm)];
        // A low sun is rather rose than yellow.
        w.by = [w.by[0] * (1. + 0.08 * w.low), w.by[1] * (1. - 0.06 * w.low), w.by[2] * (1. + 0.05 * w.low)];
        if moon { w.by = [w.by[0] * 0.62, w.by[1] * 0.86, w.by[2] * 1.32] }
        // Under a sky that is shut, light has been thrown about in cloud until it has no colour of its own: grey by day, blue when the sun is low.
        let shut = crate::sculpt::grid::smoothstep(0.80, 0.95, k.layer) * (ask.clouds * 2.).min(1.) * 0.92;
        let grey = |v: V3| -> V3 { let l = lum(v); let to = [0.96 - 0.20 * w.low, 1.0 - 0.02 * w.low, 1.06 + 0.30 * w.low]; each(|c| v[c] + (l * to[c] - v[c]) * shut) };
        w.sun = each(|c| sun[c] * w.by[c]);
        w.shade = each(|c| sky[c] / PI * w.by[c]);
        w.clear.iter_mut().for_each(|p| *p = each(|c| p[c] * w.by[c]));
        // By the moon an eye hardly sees colour, and what the moon falls on is lighter than the sky.
        if moon {
            let dim = |v: V3| -> V3 { let l = lum(v); each(|c| (v[c] + (l * [0.78, 1.0, 1.42][c] - v[c]) * 0.6) * 0.38) };
            w.shade = dim(w.shade);
            w.clear.iter_mut().for_each(|p| *p = dim(*p));
        }
        let h = w.layer.as_ref().map_or(2500., |l| l.high);
        w.on_clouds = { let t = w.air.through(h / 1000., way[2]); each(|c| t[c] * w.by[c]) };
        if shut > 0. {
            let (sun, shade, on) = (grey(w.sun), grey(w.shade), grey(w.on_clouds));
            let clear: Vec<V3> = w.clear.iter().map(|p| grey(*p)).collect();
            (w.sun, w.shade, w.on_clouds, w.clear) = (sun, shade, on, clear);
        }
        if under { let l = lum(w.shade); w.under = [l * 2.3, l * 1.35, l * 0.70] }
        w
    }

    /// The way of a place in the table of the clear sky.
    fn spot(&self, u: f32, v: f32) -> V3 {
        let turn = u * u * PI + self.way[0].atan2(self.way[1]);
        let z = Self::rise(v);
        let h = (1. - z * z).max(0.).sqrt();
        [turn.sin() * h, turn.cos() * h, z]
    }

    fn rise(v: f32) -> f32 {
        let x = v * 1.12 - 0.12;
        x.abs() * x
    }

    /// The clear sky, with nothing in it.
    pub fn open(&self, d: V3) -> V3 {
        let turn = d[0].atan2(d[1]) - self.way[0].atan2(self.way[1]);
        let turn = (turn + PI).rem_euclid(TAU) - PI;
        let x = (turn.abs() / PI).sqrt() * (CW - 1) as f32;
        let v = (d[2].abs().sqrt() * d[2].signum() + 0.12) / 1.12;
        let y = v.clamp(0., 1.) * (CH - 1) as f32;
        let (i, j) = ((x as usize).min(CW - 2), (y as usize).min(CH - 2));
        let (u, v) = (x - i as f32, y - j as f32);
        let p = |a: usize, b: usize| self.clear[(j + b) * CW + i + a];
        each(|c| (p(0, 0)[c] * (1. - u) + p(1, 0)[c] * u) * (1. - v) + (p(0, 1)[c] * (1. - u) + p(1, 1)[c] * u) * v)
    }

    /// The sky just over the horizon that way: what far things fade to.
    pub fn edge(&self, d: V3) -> V3 {
        let h = d[0].hypot(d[1]).max(1e-6);
        self.open(unit([d[0] / h, d[1] / h, 0.035]))
    }

    /// Light a place in a cloud sends to the eye, `cos` to the sun: past `t` of cloud on the way to it, and as
    /// deep as `a` from the open sky.
    #[inline]
    fn sent(&self, cos: f32, t: f32, a: f32, up: f32) -> V3 {
        // Thrown on and on it goes farther and more evenly (Wrenninge).
        let mut s = 0.;
        let (mut e, mut l, mut g) = (1f32, 1f32, 1f32);
        for _ in 0..5 {
            // So little of it goes straight on that a thin edge before a low sun is bright, and no line drawn round the cloud.
            s += l * (-t * e).exp() * (0.72 * forward(0.72 * g, cos).min(0.19) + 0.28 * forward(-0.28 * g, cos));
            e *= 0.38;
            l *= 0.66;
            g *= 0.55;
        }
        let shade = 0.25 + 0.75 * (-a * 0.30).exp();
        let low = 0.55 + 0.45 * up;
        each(|c| self.on_clouds[c] * s * 3.0 + self.shade[c] * shade * low * 0.72 + self.under[c] * (1. - up) * (1. - up))
    }

    /// How thick a cloud is so deep under its skin: frayed at first, and thinnest at its foot's rim.
    #[inline]
    fn skin(&self, deep: f32, h: &Heap, p: V3) -> f32 {
        let k = (deep / (h.grain * 0.16).clamp(140., 420.) * 1.5).min(1.);
        if k >= 1. { return 1. }
        let n = grain().at(p.map(|x| x / 520. + h.seed[0]));
        (k * (1.5 - n[1] * 1.1) - (n[1] - 0.45) * 0.5 * (1. - k)).clamp(0., 1.)
    }

    /// The clouds along a way: their light, and how much of what is behind them gets through. `fine`: how
    /// wide what is looked at is, a metre off; `u`: where between two steps it starts.
    pub(super) fn clouds(&self, d: V3, fine: f32, u: f32) -> (V3, f32) {
        let (mut light, mut left) = ([0f32; 3], 1f32);
        if d[2] < -0.01 { return (light, left) }
        let cos = dot(d, self.way);
        let curve = 0.5 / (GROUND * 1000.);
        let at = |t: f32| -> V3 { let (x, y) = (d[0] * t, d[1] * t); [x, y, EYE * 1000. + d[2] * t + (x * x + y * y) * curve] };
        // Those on the way, near to far.
        let mut met: Vec<(f32, f32, Option<&Heap>)> = self.heaps.iter().filter_map(|h| {
            let mid = [h.mid[0], h.mid[1], h.mid[2] - EYE * 1000. - (h.mid[0] * h.mid[0] + h.mid[1] * h.mid[1]) * curve];
            let b = dot(mid, d);
            let q = h.reach * h.reach - (dot(mid, mid) - b * b);
            (q > 0. && b + q.sqrt() > 0.).then(|| ((b - q.sqrt()).max(0.), b + q.sqrt(), Some(h)))
        }).collect();
        if let Some(l) = &self.layer {
            let z = |h: f32| { let (a, b, c) = ((1. - d[2] * d[2]) * curve, d[2], EYE * 1000. - h); if a > 1e-12 { (-b + (b * b - 4. * a * c).max(0.).sqrt()) / (2. * a) } else { -c / b.max(1e-4) } };
            let (a, b) = (z(l.high - l.thick * 0.35), z(l.high + l.thick));
            if a < 120_000. { met.push((a, b.min(140_000.), None)) }
        }
        met.sort_by(|a, b| a.0.total_cmp(&b.0));
        for (from, to, heap) in met {
            let mut t = from;
            let mut first = true;
            let mut mist = |t: f32, some: V3, go: f32, left: &mut f32| {
                // What is far off is seen through the air before it.
                let clear = (-t * 0.000_020 * (0.5 + self.air.dust * 0.5)).exp();
                let back = self.edge(d);
                (0..3).for_each(|c| light[c] += *left * (1. - go) * (some[c] * clear + back[c] * (1. - clear)));
                *left *= go;
            };
            match heap {
                Some(h) => {
                    let mut steps = 0;
                    while t < to && left > 0.01 && steps < 160 {
                        steps += 1;
                        let p = at(t);
                        let least = (t * fine * 1.5).max(18.);
                        let deep = h.deep(p, least);
                        if deep <= 0. {
                            t += (-deep * 0.8).max(least * 0.8);
                            first = true;
                            continue;
                        }
                        let step = (12. + deep * 0.35).max(least * 0.5);
                        let step = if std::mem::take(&mut first) { step * (0.3 + 0.7 * u) } else { step };
                        // A small one is thin: light comes through all of it, and no bright line runs round a dark middle.
                        let dense = DENSE * (h.grain / 3000.).clamp(0.16, 1.);
                        let thick = self.skin(deep, h, p) * dense;
                        // Towards the sun, farther apart as it goes.
                        let (mut toward, mut s, mut go) = (0f32, 0f32, 22f32);
                        for _ in 0..8 {
                            let q = add(p, mul(self.way, s + go * 0.5));
                            let e = h.deep(q, least * 2. + go * 0.3);
                            toward += (e / 75. + 0.15).clamp(0., 1.) * dense * go;
                            s += go;
                            go *= 1.6;
                            if toward > 14. || e < -h.grain * 0.5 { break }
                        }
                        let up = ((p[2] - h.foot) / (h.top - h.foot)).clamp(0., 1.);
                        let some = self.sent(cos, toward, deep * dense * 1.6, up);
                        mist(t, some, (-thick * step).exp(), &mut left);
                        t += step;
                    }
                }
                None => {
                    let l = self.layer.as_ref().expect("a layer that was met");
                    t += (to - from).min(l.thick) * 0.05 * u;
                    let mut steps = 0;
                    while t < to && left > 0.01 && steps < 220 {
                        steps += 1;
                        let p = at(t);
                        let least = (t * fine * 1.5).max(30.);
                        let much = l.at(p, least);
                        let step = (l.thick * 0.10).max(t * 0.006) * if much > 0. { 1. } else { 1.7 };
                        if much > 0. {
                            let (mut toward, mut s, mut go) = (0f32, 0f32, l.thick * 0.16);
                            for _ in 0..5 {
                                let q = add(p, mul(self.way, s + go * 0.5));
                                toward += l.at(q, least * 2.5) * THIN * go;
                                s += go;
                                go *= 1.7;
                            }
                            let up = ((p[2] - l.high) / l.thick + 0.3).clamp(0., 1.);
                            let some = self.sent(cos, toward, much * 2., up);
                            mist(t, some, (-much * THIN * step).exp(), &mut left);
                        }
                        t += step;
                    }
                }
            }
            if left < 0.01 { break }
        }
        (light, left)
    }

    /// All that is seen that way. `fine` and `u` as for the clouds; `sharp`: with what is too small to light by (the sun's own disc, stars).
    pub fn see(&self, d: V3, fine: f32, u: f32, sharp: bool) -> V3 {
        self.seen(d, fine, u, sharp, sharp)
    }

    /// `stars_too`: with them; `disc`: with the sun's own.
    pub(super) fn seen(&self, d: V3, fine: f32, u: f32, stars_too: bool, disc: bool) -> V3 {
        let mut l = self.open(d);
        if d[2] < 0. {
            // The ground far off, and over it the air.
            let far = EYE * 1000. / (-d[2]).max(1e-4);
            let g = add(mul(self.sun, self.way[2].max(0.) / PI), self.shade);
            if self.ask.ranges > 0. {
                // Before mountains lies a plain with woods on it, as far through the air as its place is, and never as pale as the sky: a bare
                // bright strip under far peaks is a sheet of water where nobody said one.
                let h = d[0].hypot(d[1]).max(1e-6);
                let q = grain().at([d[0] / h * far / 9000. + 0.3, d[1] / h * far / 9000. + 0.6, 0.45])[0] * 0.6 + grain().at([d[0] / h * far / 2600., d[1] / h * far / 2600., 0.15])[0] * 0.4;
                let wood = crate::sculpt::grid::smoothstep(0.42, 0.56, q);
                let own: V3 = each(|c| { let open = [0.105, 0.115, 0.062][c]; g[c] * (open + ([0.040, 0.054, 0.032][c] - open) * wood) });
                let k = 0.24 + 0.62 * (-far / 7000. * (0.6 + 0.4 * self.air.dust.min(2.))).exp();
                let e = self.edge(d);
                let seen: V3 = each(|c| own[c] * k + e[c] * [0.80, 0.85, 0.95][c] * (1. - k));
                // It goes up into the mountains' feet, with no line between.
                let on = crate::sculpt::grid::smoothstep(0., 0.016, -d[2]);
                if on >= 1. { return seen }
                let foot = self.ranged(unit([d[0] / h, d[1] / h, 0.0004]), fine, e);
                return each(|c| foot[c] * (1. - on) + seen[c] * on);
            }
            let k = (-far * 0.000_25 * (0.5 + self.air.dust)).exp();
            let g = [g[0] * 0.13, g[1] * 0.14, g[2] * 0.10];
            // As the sky is just over the line, so that there is none.
            let h = d[0].hypot(d[1]).max(1e-6);
            let e = self.open(unit([d[0] / h, d[1] / h, 0.001 + (-d[2] * 0.4).min(0.034)]));
            return each(|c| g[c] * k + e[c] * (1. - k));
        }
        if stars_too && self.ask.stars > 0. {
            // They are lost where the sky itself is bright.
            let dark = (-lum(l) * if self.moon { 9. } else { 5.5 }).exp();
            let s = stars(d, fine) * self.ask.stars * dark * (d[2] * 5.).min(1.);
            l = add(l, [s * 0.9, s * 0.95, s * 1.1]);
        }
        let cos = dot(d, self.way);
        if disc && cos > 0.9999 {
            let (edge, wide) = (0.27f32.to_radians().cos(), 0.36f32.to_radians().cos());
            let k = ((cos - wide) / (edge - wide)).clamp(0., 1.);
            l = add(l, mul(self.disc(), k));
        }
        if disc && cos > 0.6 {
            // The air and the eye throw some of it about: a disc with a sharp edge on an even sky is no sun.
            let a = cos.clamp(-1., 1.).acos().to_degrees();
            let much = (0.60 * (-a / 0.9).exp() + 0.17 * (-a / 4.).exp() + 0.040 * (-a / 13.).exp()) * (0.6 + 0.4 * self.air.dust.min(2.5)) * if self.moon { 0.35 } else { 1. } * (1. - self.hid());
            l = add(l, mul(self.sun, much));
        }
        if self.veil > 0. && d[2] > 0.015 {
            // Ice, drawn out by the wind: too thin to have a side.
            let t = 8200. / (d[2] + 0.035);
            let (s, c) = (self.ask.wind + 24.).to_radians().sin_cos();
            let (x, y) = (d[0] * t, d[1] * t);
            let (a, b) = ((x * s + y * c) / 46_000. + self.ask.seed as f32 * 0.37, (y * s - x * c) / 6_200.);
            let g = grain();
            let w = g.at([a * 0.5, b * 0.35, 0.17]);
            let (a, b) = (a + (w[0] - 0.5) * 0.12, b + (w[1] - 0.5) * 0.10 + (w[0] - 0.5) * 0.26);
            let at = |k: f32, long: f32, z: f32| g.at([a * k, b * k * long, z])[0];
            // Where it is at all, and the threads it is made of.
            let n = at(0.5, 0.6, 0.6) * 0.62 + at(1.1, 1.2, 0.2) * 0.38;
            // The finest only overhead: far off they are thinner than a point of the picture.
            let near = (d[2] * 3.).min(1.);
            let thread = at(0.9, 1.5, 0.4) * 0.52 + at(1.9, 2.3, 0.8) * 0.30 + (at(4.1, 3.0, 0.1) * near + 0.5 * (1. - near)) * 0.18;
            let soft = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
            let k = soft((n - 0.56 + self.veil * 0.34) * 1.7) * (0.35 + 0.65 * soft((thread - 0.12) * 1.35));
            let k = k * 0.27 * (d[2] * 9.).min(1.);
            let lit = self.sent(cos, 0.4, 0.2, 1.);
            let clear = (-t * 0.000_012 * (0.5 + self.air.dust * 0.5)).exp();
            let lit: V3 = each(|c| lit[c] * clear + l[c] * (1. - clear));
            l = each(|c| l[c] * (1. - k) + lit[c] * k);
        }
        let (c, left) = self.clouds(d, fine, u);
        let mut l = add(c, mul(l, left));
        if self.ask.ranges > 0. && d[2] < 0.2 * self.ask.ranges { l = self.ranged(d, fine, l) }
        // An eye, and a painter, sees a low sun's colours stronger than they are.
        let k = 1. + 0.55 * self.low;
        let y = lum(l);
        each(|c| (y + (l[c] - y) * k).max(0.))
    }

    /// How high a row of mountains stands over the horizon that way, as a slope; and its faces there.
    fn ridge(&self, a: f32, row: usize) -> f32 {
        let (s, c) = a.sin_cos();
        let g = grain();
        let f = [1.15, 1.9, 3.1][row];
        let seed = self.ask.seed as f32 * 0.31 + row as f32 * 2.7;
        // Massifs with passes between them, and peaks on their backs.
        let big = g.at([c * f * 0.33 + seed, s * f * 0.33, 0.37 + seed])[0];
        let (mut h, mut by, mut k, mut last) = (0., 0.52, 0.8, 1.);
        for i in 0..6 {
            let n = g.at([c * f * k + seed, s * f * k + 0.7 * i as f32, 0.11 + 0.3 * i as f32])[0];
            let r = (1. - (2. * n - 1.).abs() * 2.2).max(0.);
            h += r * by * last;
            last = (0.35 + r).min(1.);
            by *= 0.48;
            k *= 2.05;
        }
        let swell = ((big - 0.32) * 2.6).clamp(0.12, 1.1);
        [0.088, 0.060, 0.034][row] * self.ask.ranges * swell * (0.30 + 0.85 * h)
    }

    /// The mountains along the horizon over what is behind them: each row paler than the one before it, lit from where the sun is.
    fn ranged(&self, d: V3, fine: f32, behind: V3) -> V3 {
        let flat = d[0].hypot(d[1]).max(1e-6);
        let (a, up) = (d[1].atan2(d[0]), d[2] / flat);
        let mut l = behind;
        let fade = self.edge(d);
        let g = grain();
        for row in 0..3 {
            let top = self.ridge(a, row);
            let there = ((top - up) / fine.max(2e-4) + 0.5).clamp(0., 1.);
            if there <= 0. { continue }
            // Spurs run down from the crest, each with a side to the light and one from it.
            let t = (up / top.max(1e-4)).clamp(0., 1.);
            let e = 0.0022 * (row as f32 * 0.6 + 1.);
            let spur = |a: f32| { let (s, c) = a.sin_cos(); let q = [c * 9. + (1. - t) * 0.35, s * 9. + (1. - t) * 0.5, 0.6 + row as f32]; g.at(q)[0] * 0.65 + g.at(q.map(|x| x * 2.7))[0] * 0.35 };
            let turn = (((self.ridge(a + e, row) - self.ridge(a - e, row)) * 2.2 + (spur(a + e) - spur(a - e)) * 0.055) / (2. * e)).clamp(-1.6, 1.6);
            let side = [-d[1] / flat, d[0] / flat];
            let n = unit([-d[0] / flat * 0.75 - side[0] * turn, -d[1] / flat * 0.75 - side[1] * turn, 0.75]);
            let sun = dot(n, self.way).max(0.);
            // Forest at its foot, rock over it, snow where it is high and not too steep.
            let high = up / (0.088 * self.ask.ranges);
            let snow = crate::sculpt::grid::smoothstep(0.52, 0.66, high + (spur(a) - 0.5) * 0.45);
            let wood = 1. - crate::sculpt::grid::smoothstep(0.10, 0.30, high + (spur(a * 1.3) - 0.5) * 0.3);
            let own: V3 = each(|c| { let rock = [0.17, 0.155, 0.145][c]; let x = rock + ([0.050, 0.068, 0.040][c] - rock) * wood; x + ([0.72, 0.76, 0.82][c] - x) * snow });
            let lit: V3 = each(|c| own[c] * (self.sun[c] * sun / PI + self.shade[c] * (0.55 + 0.45 * n[2])));
            // So much of its own is left past the air before it; least low down, where the haze lies, but the plain at its foot is no bright line.
            let left = ([0.20f32, 0.36, 0.56][row]).powf(0.6 + 0.4 * self.air.dust.min(2.)) * (0.5 + 0.5 * crate::sculpt::grid::smoothstep(0., 0.05, up));
            let seen: V3 = each(|c| lit[c] * left + fade[c] * [0.86, 0.90, 0.97][c] * (1. - left));
            l = each(|c| l[c] * (1. - there) + seen[c] * there);
        }
        l
    }

    /// How bright the sun's disc is to look at.
    pub(super) fn disc(&self) -> V3 {
        if self.moon { return mul(self.sun, 2.2) }
        // So bright that its colour is lost to an eye: kept as strong as what it lights, a low sun is an orange hole in its own glow.
        let l = lum(self.sun);
        each(|c| (self.sun[c] * 0.35 + l * [0.75, 0.66, 0.50][c]) * 40.)
    }

    /// Its sun, for a picture to be lit by.
    pub fn light(&self) -> Light {
        // Through cloud its light comes from all of it.
        let hid = self.hid();
        let mut l = Light::sun(self.way, 0.6 + 6. * hid, mul(self.sun, 1. - hid));
        l.seen = false;
        l
    }

    /// How much of the sun a closed layer keeps back.
    pub(super) fn hid(&self) -> f32 {
        let much = self.layer.as_ref().map_or(0., |l| l.much);
        crate::sculpt::grid::smoothstep(0.78, 1., much) * 0.94
    }

    /// All round, for light: `wide` across.
    pub fn world(&self, wide: usize) -> World {
        World::of(wide, wide / 2, self.round(wide, false))
    }

    /// The same as a picture, the middle column +Y.
    pub fn round(&self, wide: usize, sharp: bool) -> Vec<V3> {
        let fine = TAU / wide as f32;
        (0..wide * wide / 2).into_par_iter().with_min_len(64).map(|i| {
            let (x, y) = (i % wide, i / wide);
            let u = crate::tex::noise::unit(hash(i as u32 ^ 0x51));
            self.see(way_of((x as f32 + 0.5) / wide as f32, (y as f32 + 0.5) / (wide / 2) as f32), fine, u, sharp)
        }).collect()
    }

    /// As an eye sees it, as finely as its picture is.
    pub fn plate(&self, eye: &Eye, size: [u32; 2]) -> Plate {
        // Stars are as fine as the picture: at half of it each is a square.
        let less = if size[0] * size[1] > if self.ask.stars > 0. { 4_000_000 } else { 1_300_000 } { 2 } else { 1 };
        let n = size.map(|s| (s as usize).div_ceil(less).max(2));
        let fine = 2. * eye.half[0] / n[0] as f32;
        let mut px: Vec<V3> = (0..n[0] * n[1]).into_par_iter().with_min_len(64).map(|i| {
            let (x, y) = ((i % n[0]) as f32 + 0.5, (i / n[0]) as f32 + 0.5);
            let (sx, sy) = eye.slope(x / n[0] as f32, y / n[1] as f32);
            let d = if eye.flat { mul(eye.back, -1.) } else { unit(add(mul(eye.back, -1.), add(mul(eye.right, sx), mul(eye.up, sy)))) };
            // Each place starts elsewhere in its first step, evenly over any few that lie together.
            let u = (0.754_877_7 * (i % n[0]) as f32 + 0.569_840_3 * (i / n[0]) as f32).fract();
            self.see(d, fine, u, true)
        }).collect();
        // What that leaves uneven goes with its neighbours.
        let old = px.clone();
        px.par_iter_mut().enumerate().for_each(|(i, p)| {
            let (x, y) = (i % n[0], i / n[0]);
            let (mut s, mut w) = ([0f32; 3], 0f32);
            for b in y.saturating_sub(1)..(y + 2).min(n[1]) { for a in x.saturating_sub(1)..(x + 2).min(n[0]) {
                let q = old[b * n[0] + a];
                let k = if a == x && b == y { 1. } else { 0.6 } / (1. + 6. * (lum(q) - lum(old[i])).abs() / (lum(old[i]) + 0.05));
                s = add(s, mul(q, k));
                w += k;
            } }
            *p = mul(s, 1. / w);
        });
        Plate { n, px: px.into(), eye: eye.clone() }
    }

    /// A Radiance `.hdr` of all of it, `wide` across.
    pub fn hdr(&self, wide: usize) -> Vec<u8> {
        write_hdr(wide, wide / 2, &self.round(wide, true))
    }
}

type Shelf<T> = Mutex<Vec<(String, T)>>;

/// What was found for the same sky lately, the last asked for first: clouds take seconds, and most of what is changed
/// between two pictures of a place is not its sky.
fn kept<T: Clone>(on: &Shelf<T>, most: usize, key: String, make: impl FnOnce() -> T) -> T {
    let find = || { let mut all = on.lock().unwrap_or_else(|e| e.into_inner()); let i = all.iter().position(|x| x.0 == key)?; let x = all.remove(i); all.insert(0, x.clone()); Some(x.1) };
    if let Some(x) = find() { return x }
    let made = make();
    let mut all = on.lock().unwrap_or_else(|e| e.into_inner());
    all.insert(0, (key, made.clone()));
    all.truncate(most);
    made
}

/// What an eye sees behind all else.
#[derive(Clone)]
pub struct Plate {
    n: [usize; 2],
    px: Arc<Vec<V3>>,
    eye: Eye,
}

impl Plate {
    /// How many points it has across and down, and these.
    #[cfg(feature = "gpu")]
    pub(super) fn parts(&self) -> ([usize; 2], &[V3]) {
        (self.n, &self.px)
    }

    pub fn see(&self, d: V3) -> Option<V3> {
        let [u, v] = self.eye.see(add(self.eye.at, d));
        if !(0. ..=1.).contains(&u) || !(0. ..=1.).contains(&v) { return None }
        let (x, y) = ((u * self.n[0] as f32 - 0.5).clamp(0., self.n[0] as f32 - 1.001), (v * self.n[1] as f32 - 0.5).clamp(0., self.n[1] as f32 - 1.001));
        let (i, j) = (x as usize, y as usize);
        let (fx, fy) = (x - i as f32, y - j as f32);
        let p = |a: usize, b: usize| self.px[(j + b) * self.n[0] + i + a];
        Some(each(|c| (p(0, 0)[c] * (1. - fx) + p(1, 0)[c] * fx) * (1. - fy) + (p(0, 1)[c] * (1. - fx) + p(1, 1)[c] * fx) * fy))
    }

    pub fn bytes(&self) -> usize {
        self.px.len() * 12
    }
}

/// How bright the stars are that way.
/// `fine`: how wide a point of the picture is; a star is never less than about one, and as much fainter, or it would be there in one picture and gone in the next.
fn stars(d: V3, fine: f32) -> f32 {
    let mut s = 0.;
    // Cells on the ball's own three axes: each may hold one.
    for (n, share, power) in [(46f32, 0.07f32, 40f32), (120., 0.09, 12.), (210., 0.12, 5.)] {
        let q = d.map(|x| x * n);
        let c = q.map(|x| x.floor() as i32);
        let h = crate::tex::noise::hash(c[0], c[1], c[2], 0x57a2);
        if crate::tex::noise::unit(h) > share { continue }
        let o: V3 = each(|k| c[k] as f32 + 0.2 + 0.6 * crate::tex::noise::unit(hash(h ^ k as u32)));
        let way = unit(o);
        let off = len(sub(way, d));
        // Many faint ones and few bright.
        let b = crate::tex::noise::unit(hash(h ^ 77)).powi(9);
        // A point: smaller than what any picture tells apart, and bright by its light alone.
        let own = 0.00026 + 0.00016 * b;
        let r = own.max(0.55 * fine.min(0.004));
        s += (-(off / r).powi(2)).exp() * (0.025 + b) * power * 0.35 * own / r;
    }
    s
}

/// A Radiance `.hdr`, its rows packed.
pub fn write_hdr(wide: usize, high: usize, px: &[V3]) -> Vec<u8> {
    let mut b = format!("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {high} +X {wide}\n").into_bytes();
    for row in px.chunks_exact(wide) {
        let e: Vec<[u8; 4]> = row.iter().map(|p| {
            let m = p[0].max(p[1]).max(p[2]);
            if m < 1e-32 { return [0; 4] }
            let x = m.log2().floor() as i32 + 1;
            let k = 256. / 2f32.powi(x);
            [(p[0].max(0.) * k) as u8, (p[1].max(0.) * k) as u8, (p[2].max(0.) * k) as u8, (x + 128).clamp(0, 255) as u8]
        }).collect();
        if !(8..32768).contains(&wide) {
            e.iter().for_each(|p| b.extend(p));
            continue;
        }
        b.extend([2, 2, (wide >> 8) as u8, wide as u8]);
        for k in 0..4 {
            let mut x = 0;
            while x < wide {
                let same = e[x..].iter().take(127).take_while(|p| p[k] == e[x][k]).count();
                if same > 3 {
                    b.extend([128 + same as u8, e[x][k]]);
                    x += same;
                } else {
                    // As many as go on without four alike.
                    let n = (x..wide.min(x + 128)).find(|i| i + 3 < wide && (1..4).all(|j| e[i + j][k] == e[*i][k])).unwrap_or(wide.min(x + 128)) - x;
                    b.push(n as u8);
                    b.extend(e[x..x + n].iter().map(|p| p[k]));
                    x += n;
                }
            }
        }
    }
    b
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_written_sky_reads_back() {
        let px: Vec<V3> = (0..64 * 32).map(|i| [(i % 64) as f32 * 0.1, if i % 64 < 40 { 0.5 } else { 3. }, (i / 64) as f32]).collect();
        let b = write_hdr(64, 32, &px);
        let w = World::read_hdr(&b).unwrap();
        for (i, p) in px.iter().enumerate() {
            let q = w.see(way_of(((i % 64) as f32 + 0.5) / 64., ((i / 64) as f32 + 0.5) / 32.));
            assert!((0..3).all(|k| (q[k] - p[k]).abs() <= 0.02 * p.iter().copied().fold(0.1, f32::max)), "{i}: {q:?} {p:?}");
        }
    }

    #[test]
    fn a_low_sun_is_red_and_a_high_one_white() {
        let sun = |h: f32| Weather::new(&SkyAsk { sun: [0., h], clouds: 0., ..SkyAsk::read(&serde_json::json!("clear")).unwrap() });
        let (low, high) = (sun(3.), sun(60.));
        assert!(low.sun[0] / low.sun[2] > 3. && high.sun[0] / high.sun[2] < 1.4, "{:?} {:?}", low.sun, high.sun);
        // Blue overhead, brighter at its foot.
        let up = high.open([0., 0., 1.]);
        assert!(up[2] > up[0] * 2., "{up:?}");
        assert!(lum(high.edge([0., 1., 0.])) > lum(up));
    }
}

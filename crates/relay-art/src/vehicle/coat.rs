//! What a vehicle's stuffs look like, painted: clean with the wear of use on its edges, dirty with mud below and dust
//! above, or burnt, rusted and bleached.

use super::rig::{Rig, M};
use super::shell::P;
use super::{Spec, State};
use crate::recipe::{Recipe, Shape, Span};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::stuff::Stuff;
use crate::tex::{Green, Layer, Mat, Out, Paint, Rgb, Set, Texture};

/// (kind, its paint, its second colour, whether the paint shines, how high mud goes).
const LOOKS: [(&str, &str, &str, bool, f64); 9] = [
    ("car", "#8f1418", "#17181a", true, 0.62),
    ("pickup", "#27402f", "#17181a", true, 0.85),
    ("truck", "#1d4374", "#d7d8d6", true, 1.05),
    ("armoured", "#5a5c46", "#8d9683", false, 1.45),
    ("motorbike", "#12386e", "#c9cbcc", true, 0.55),
    ("rowboat", "#e4e1d3", "#1c4560", false, 0.24),
    ("ship", "#b07d24", "#b9b19a", false, 3.3),
    ("hovercraft", "#c9520e", "#e6e5df", true, 1.0),
    ("spaceship", "#c9ccce", "#9c2a18", false, 0.5),
];

pub fn look(kind: &str) -> (Rgb, Rgb, bool, f64) {
    let l = LOOKS.iter().find(|l| l.0 == kind).unwrap_or(&LOOKS[0]);
    (hex(l.1).expect("a colour of this file"), hex(l.2).expect("a colour of this file"), l.3, l.4)
}

fn c(s: &str) -> Rgb { hex(s).expect("a colour of this file") }
fn shade(c: Rgb, by: f64, gray: f64) -> Rgb { let m = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; c.map(|x| ((x + (m - x) * gray) * by).clamp(0., 1.)) }
fn to(a: Rgb, b: Rgb, t: f64) -> Rgb { [0, 1, 2].map(|k| a[k] + (b[k] - a[k]) * t) }
fn num(x: f64) -> Field { Field::Num(x) }
fn cloud(size: f64, gain: f64, warp: f64, seed: u32) -> Field { Field::Noise(Pattern { octaves: 0, rough: gain, warp, seed, ..Pattern::new(Kind::Fbm, size) }) }
/// Grit, more or less of it from place to place.
fn grit(size: f64, seed: u32) -> Field { cloud(size, 0.74, 0.2, seed).step(0.20, 0.80) }
/// Streaks that run down.
fn runs(size: f64, seed: u32) -> Field { Field::Noise(Pattern { octaves: 0, rough: 0.6, warp: 0.12, stretch: [1., 1., 11.], seed, ..Pattern::new(Kind::Fbm, size) }) }
fn scratches(size: f64, wide: f64, share: f64, seed: u32) -> Field { Field::Noise(Pattern { wide, share, seed, ..Pattern::new(Kind::Scratches, size) }) }
fn spots(size: f64, share: f64, seed: u32) -> Field { Field::Noise(Pattern { share, warp: 0.35, seed, ..Pattern::new(Kind::Spots, size) }) }
fn upward() -> Field { Field::Facing([0., 0., 1.]) }
/// 1 at a height and under it, 0 from another.
fn under(low: f64, high: f64) -> Field { Field::Axis(2).step(high, low) }
fn one(color: Rgb, rough: f64, metal: f64, mask: Field) -> Layer { Layer { color: Some(Paint::One(color)), rough: Some(num(rough)), metal: Some(num(metal)), mask: Some(mask), ..Layer::default() } }
fn stain(color: Rgb, mask: Field) -> Layer { Layer { color: Some(Paint::One(color)), mask: Some(mask), multiply: true, ..Layer::default() } }

/// Streaks that run on and on down, or back along what flies, thin across.
fn drips(size: f64, along: usize, seed: u32) -> Field { let mut stretch = [1.; 3]; stretch[along] = 70.; Field::Noise(Pattern { octaves: 0, rough: 0.62, warp: 0.02, stretch, seed, ..Pattern::new(Kind::Fbm, size) }) }

/// Where water runs down from: rails, seams and roofs' edges, as heights; on what flies, gaps along it.
fn seams(kind: &str) -> &'static [(f64, f64)] {
    match kind {
        "armoured" => &[(1.93, 0.55), (1.36, 0.40)],
        "rowboat" => &[(0.50, 0.26), (0.33, 0.20)],
        "ship" => &[(7.0, 1.4), (5.75, 1.3), (4.35, 1.2)],
        "hovercraft" => &[(2.50, 0.7), (1.62, 0.5), (1.08, 0.2)],
        "spaceship" => &[(-3.85, 0.9), (-2.25, 0.9), (-0.75, 1.0), (0.85, 1.0), (2.45, 1.0)],
        _ => &[],
    }
}

/// A place water runs down from on what drives: from `y[0]` to `y[1]` along it, at a height at y = 0 and rising by `slope`
/// a metre, so far down at most; how much of it there is.
struct Lip { y: [f64; 2], z: f64, slope: f64, long: f64, much: f64 }
/// The seals of their windows, the rails of a box, handles, flaps and lamps.
fn lips(kind: &str) -> Vec<Lip> {
    let l = |y0: f64, y1: f64, z: f64, slope: f64, long: f64, much: f64| Lip { y: [y0, y1], z, slope, long, much };
    match kind {
        "car" => vec![l(-0.90, 2.3, 0.938, 0.028, 0.46, 0.), l(-0.10, 0.035, 0.798, 0., 0.34, 0.16), l(0.77, 0.90, 0.798, 0., 0.34, 0.16), l(1.56, 1.68, 0.70, 0., 0.24, 0.12)],
        "pickup" => vec![l(-0.95, 1.05, 1.110, 0., 0.50, 0.), l(1.05, 2.8, 1.128, 0., 0.46, 0.), l(-0.105, 0.03, 0.972, 0., 0.34, 0.16), l(0.77, 0.905, 0.972, 0., 0.34, 0.16), l(1.36, 1.56, 0.90, 0., 0.26, 0.12)],
        "truck" => vec![l(-1.60, 3.9, 3.310, 0., 1.9, 0.), l(-3.02, -2.10, 1.790, 0., 0.60, 0.), l(-3.9, -3.02, 1.640, 0., 0.45, 0.), l(-3.3, -1.86, 2.700, 0., 0.55, 0.), l(-2.33, -2.16, 1.680, 0., 0.45, 0.16)],
        _ => vec![],
    }
}

/// The same on its tail: from `x[0]` to `x[1]` out from its middle, at a height at the first and rising by `slope` a metre.
fn tail_lips(kind: &str) -> &'static [([f64; 2], f64, f64, f64, f64)] {
    match kind {
        // Under the band of light, the plate and the lamps.
        "car" => &[([0., 0.545], 0.766, 0., 0.15, 0.02), ([0., 0.262], 0.555, 0., 0.13, 0.05), ([0.665, 0.80], 0.748, 0.45, 0.20, 0.06)],
        _ => &[],
    }
}

struct Of<'a> { kind: &'a str, state: State, seed: u32, mud: f64, /** Where its wheels are; how high, so how large. */ wheels: Vec<P>, rubber: bool }

impl Of<'_> {
    /// Dirty from the road.
    fn road(&self) -> bool { self.state == State::Dirty && matches!(self.kind, "car" | "pickup" | "truck" | "motorbike") }
    fn boat(&self) -> bool { matches!(self.kind, "rowboat" | "ship") }
    /// 0 clean, 1 dirty, 2 wrecked.
    fn n(&self) -> usize { self.state as usize }
    fn pick(&self, v: [f64; 3]) -> f64 { v[self.n()] }
    /// Pushes what lies on everything: dust from above, mud from below, soot where it burnt.
    fn weather(&self, v: &mut Vec<Layer>, takes: f64, bright: bool) {
        let s = self.seed;
        let k = if self.kind == "ship" { 5. } else { 1. };
        // What gathers in corners even of a clean one.
        let hid = (Field::Ao(0.04 * k).turned().step(0.25, 0.9) * 0.8).max(Field::Cavity(0.012 * k) * 0.8) + (cloud(0.05 * k, 0.65, 0.3, s + 1) + num(-0.5)) * 0.6;
        v.push(one(c("#221d17"), 0.9, 0., hid.step(0.15, 0.95) * if self.kind == "spaceship" { self.pick([0.10, 0.85, 0.9]) } else { self.pick([0.26, 0.85, 0.9]) } * takes));
        if self.state == State::Clean { return }
        let wreck = self.state == State::Wrecked;
        let wet = self.boat();
        // Dust: settled on what faces up, rubbed thin in patches, run down the sides by rain.
        let road = self.road();
        let dust = c(if wet { "#8d8975" } else if road && matches!(self.kind, "truck" | "motorbike") { "#7d6b4e" } else { "#8f7f64" });
        // On what drives it lies thick on the tops, thin on the sides, and hands wipe it off round what they pull.
        let lie = if road { upward().step(0.05, 0.92) * 0.80 + num(0.15) } else { upward().step(-0.35, 0.85) * 0.62 + num(0.22) };
        let held: &[(f64, f64)] = match self.kind { "car" => &[(-0.03, 0.80), (0.835, 0.80)], "pickup" => &[(-0.04, 0.975), (0.84, 0.975)], "truck" => &[(-2.25, 1.70)], _ => &[] };
        let lie = if road { held.iter().fold(lie, |l, (y, z)| l * (num(1.) + Field::Ball { at: [0., *y, *z], r: [4., 0.17, 0.10] }.step(1.15, 0.55) * -0.75)) } else { lie };
        let patch = cloud(0.42 * k, 0.62, 0.5, s + 2).step(0.22, 0.72) * 0.55 + num(0.45);
        let fine = cloud(0.018 * k, 0.72, 0.2, s + 3).step(0.18, 0.78) * 0.5 + num(0.5);
        // What it lies on goes brown under it first, or blue paint would look lilac through it.
        if road && !bright { v.push(stain(c("#b9a37a"), lie.clone().step(0.05, 0.75) * patch.clone() * 0.85 * takes)) }
        if bright { } else if !(wet && !wreck) { v.push(one(dust, 0.93, 0., lie * patch * fine * takes * if wreck { 0.62 } else { 0.74 })) } else { v.push(one(dust, 0.9, 0., lie * patch * fine * takes * 0.30)) }
        let side = upward().step(0.55, 0.05);
        // A film the road throws up, thinner with height, over all that stands.
        if !wet && self.kind != "spaceship" && !bright { v.push(one(to(dust, c("#6e5c44"), 0.4), 0.93, 0., under(self.mud * 0.55, self.mud * 2.1) * side.clone() * (cloud(0.30, 0.64, 0.5, s + 16).step(0.20, 0.75) * 0.65 + grit(0.030, s + 17) * 0.35) * 0.50 * takes)) }
        // The box of a lorry stands in what its own wheels throw: most behind them and on its doors, less the higher.
        if road && self.kind == "truck" {
            let last = self.wheels.iter().map(|w| w[1]).fold(f64::MIN, f64::max);
            let y = Field::Axis(1);
            let z = Field::Axis(2);
            let side = z.clone().step(2.35, 1.05) * (y.clone().step(last - 0.7, last + 0.7) * 0.62 + y.clone().step(0.2, -1.5) * 0.30 + num(0.40)) * side.clone();
            let doors = z.step(3.05, 1.10) * Field::Facing([0., 1., 0.]).step(0.5, 0.9) * y.step(2., 3.);
            let grain = cloud(0.55, 0.62, 0.5, s + 18) * 0.55 + cloud(0.06, 0.7, 0.2, s + 19) * 0.35 + grit(0.016, s + 20) * 0.22;
            let much = side.max(doors);
            v.push(one(c("#6b5a41"), 0.94, 0., (much.clone() + (grain + num(-0.5)) * 0.9).step(0.16, 0.80) * much.step(0.02, 0.25) * 0.94 * takes));
        }
        // Streaks: each begins at a seam and thins out below it.
        let from = |axis: u8, k: f64| seams(self.kind).iter().map(|(z, l)| Field::Axis(axis).step(z - k * l, *z) * Field::Axis(axis).step(z + k * 0.004, z - k * 0.004)).reduce(Field::max);
        if self.kind == "spaceship" {
            if let Some(f) = from(1, -1.) { v.push(stain(c("#54493d"), f * drips(0.045, 1, s + 4).step(0.44, 0.74) * 0.85 * takes)) }
        } else if !lips(self.kind).is_empty() {
            // Some columns bring much, some little, some nothing; each ends where it has run out, none at one height.
            let brings = drips(0.024, 2, s + 4) * 0.46 + drips(0.075, 2, s + 13) * 0.30 + drips(0.42, 2, s + 14) * 0.34;
            let down_from = |l: &Lip| Field::Axis(1) * l.slope + num(l.z) + Field::Axis(2) * -1.;
            // All of a side that is not a top: also the shoulder that leans out under a window.
            let steep = if road { upward().step(0.93, 0.70) } else { side.clone() };
            // A wreck has sunk away from under its rails: there it comes out of the dark by and by.
            let start = if wreck && self.kind == "truck" { [-0.02, 0.60] } else { [-0.003, 0.003] };
            let out = Field::Axis(0).max(Field::Axis(0) * -1.);
            // A wreck's tail is bent away from where these are.
            for (i, (x, z, slope, long, much)) in tail_lips(self.kind).iter().filter(|_| !wreck).enumerate() {
                let down = (out.clone() + num(-x[0])) * *slope + num(*z) + Field::Axis(2) * -1.;
                let here = out.clone().step(x[0] - 0.004, x[0] + 0.004) * out.clone().step(x[1], x[1] - 0.02) * Field::Axis(1).step(1.80, 1.84) * down.clone().step(-0.003, 0.003);
                // A few come down, most of the edge stays dry: each its own length.
                let run = brings.clone() + num(*much) + down.clone() * (-0.22 / long) + (cloud(0.05, 0.6, 0.2, s + 25 + i as u32) + num(-0.5)) * 0.16;
                v.push(stain(shade(to(dust, [0.35; 3], 0.4), 0.62, 0.), run.step(0.515, 0.62) * here * (down.step(1.15 * long, 0.) * 0.75 + num(0.25)) * 0.86 * takes));
            }
            for (i, l) in lips(self.kind).iter().enumerate() {
                let down = down_from(l);
                let here = Field::Axis(1).step(l.y[0], l.y[0] + 0.03) * (num(1.) - Field::Axis(1).step(l.y[1] - 0.03, l.y[1])) * down.clone().step(start[0], start[1]);
                let run = brings.clone() + num(l.much) + down * (-0.22 / l.long) + (cloud(0.05, 0.6, 0.2, s + 15 + i as u32) + num(-0.5)) * 0.10;
                // Dark where it begins, thinner as it runs out.
                let (thin, deep, much) = if road { (down_from(l).step(1.15 * l.long, 0.) * 0.65 + num(0.35), 0.62, 0.86) } else { (num(1.), 0.66, 0.80) };
                v.push(stain(shade(to(dust, [0.35; 3], 0.4), deep, 0.), run.step(0.505, 0.61) * here * steep.clone() * thin * much * takes));
            }
        } else if let Some(f) = from(2, 1.) { v.push(stain(shade(to(dust, [0.35; 3], 0.4), 0.72, 0.), f * drips(0.028 * k, 2, s + 4).step(0.47, 0.74) * side.clone() * 0.85 * takes)) }
        // Mud thrown up: solid at the foot, then splashes, then drops.
        let (mud, pale) = if wet { (c("#2c3320"), c("#5b6244")) } else { (c("#3a2a1b"), c("#7d6448")) };
        // Behind each wheel a fan of it; on a wheel it goes all round, thinner towards the middle.
        if !self.rubber && !bright {
            // What the brakes shed and the road threw lies on the whole of it, thicker where nothing wipes it.
            if let Some(on) = self.wheels.iter().map(|w| Field::Ball { at: *w, r: [w[2] * 0.62, w[2] * 1.05, w[2] * 1.05] }.step(1.02, 0.96)).reduce(Field::max) { v.push(one(c("#5a4a38"), 0.92, 0., on * (cloud(0.035, 0.72, 0.3, s + 12).step(0.12, 0.62) * 0.55 + Field::Cavity(0.02) * 0.5 + num(0.12)) * takes)) }
        }
        let mut up = under(self.mud * 0.12, self.mud) * 1.05;
        for w in &self.wheels {
            let r = w[2];
            up = up.max(Field::Ball { at: [w[0], w[1] + r * 1.25, r * 1.15], r: [r * 1.2, r * 1.15, r * 1.25] }.step(1.05, 0.35) * 0.95);
        }
        for w in &self.wheels {
            let r = w[2];
            let on = Field::Ball { at: *w, r: [r * 0.62, r * 1.05, r * 1.05] }.step(1.02, 0.96);
            let round = if self.rubber { num(0.60) } else { Field::Ball { at: *w, r: [r * 3., r, r] }.step(0.18, 0.80) * 0.70 };
            up = up * (num(1.) + on.clone() * -1.) + round * on;
        }
        let field = up.clone() + (cloud(0.17 * k, 0.60, 0.5, s + 5) + num(-0.5)) * 1.5 + (cloud(0.022 * k, 0.70, 0.2, s + 6) + num(-0.5)) * 0.8;
        let cut = if wreck { 0.72 } else { 0.56 };
        let mask = field.step(cut, cut + 0.16) * takes;
        v.push(Layer { color: Some(Paint::Ramp(cloud(0.06 * k, 0.66, 0.3, s + 7), vec![mud, to(mud, pale, 0.45), pale])), rough: Some(num(0.95)), metal: Some(num(0.)), height: Some(cloud(0.011, 0.68, 0.2, s + 8) * 9e-4), mask: Some(mask), ..Layer::default() });
        if !wet { v.push(one(to(mud, pale, 0.6), 0.95, 0., (spots(0.020, 0.42, s + 9).step(0.25, 0.6).max(spots(0.007, 0.5, s + 10).step(0.3, 0.6))) * under(self.mud * 0.5, self.mud * 1.7) * cloud(0.3, 0.55, 0.3, s + 11).step(0.42, 0.62) * 0.9 * takes)) }
        if wreck { v.extend(self.burnt(takes)) }
    }
    /// Fire: where it began bare grey metal that rusts, round that all black, then paint in blisters, brown at last; soot goes up.
    fn burnt(&self, takes: f64) -> Vec<Layer> {
        let s = self.seed;
        let k = if self.kind == "ship" { 3. } else { 1. };
        let all = super::wreck::burnt(self.kind);
        let near = |rise: f64, tall: f64, a: f64, b: f64| all.iter().map(|(p, r)| Field::Ball { at: [p[0], p[1], p[2] + rise * r], r: [*r, *r, r * tall] }.step(a, b)).reduce(Field::max);
        let (Some(heat), Some(over)) = (near(0., 0.9, 1.15, 0.05), near(0.75, 1.5, 1.05, 0.15)) else { return vec![] };
        let heat = heat + (cloud(0.34 * k, 0.55, 0.5, s + 21) + num(-0.5)) * 0.42 + (cloud(0.03 * k, 0.70, 0., s + 22) + num(-0.5)) * 0.14;
        let blisters = spots(0.016 * k, 0.55, s + 24).step(0.15, 0.6).max(spots(0.007 * k, 0.55, s + 25).step(0.2, 0.6));
        let mut v = vec![
            // Soot, licked upward from it in tongues.
            stain(c("#1d1a18"), over * (cloud(0.20 * k, 0.6, 0.4, s + 26) * 0.5 + drips(0.10 * k, 2, s + 27) * 0.6).step(0.34, 0.66) * 0.90 * takes),
            stain(c("#7a5a3c"), heat.clone().step(0.16, 0.36) * 0.75 * takes),
            // Paint in blisters, burst here and there.
            Layer { height: Some(blisters.clone() * 6e-4), ..one(c("#3a2c22"), 0.85, 0., heat.clone().step(0.30, 0.46) * (blisters * 0.75 + num(0.25)) * 0.95 * takes) },
            one(c("#100e0d"), 0.96, 0., heat.clone().step(0.44, 0.58) * 0.96 * takes),
        ];
        if !self.boat() {
            // Where it was hottest nothing of the paint is left.
            let bare = heat.step(0.66, 0.80) * takes;
            v.push(Layer { color: Some(Paint::Ramp(cloud(0.09, 0.66, 0.4, s + 28), vec![c("#4b4a4a"), c("#6d6c6b"), c("#7f7a74"), c("#5b5654")])), rough: Some(num(0.72)), metal: Some(num(0.65)), mask: Some(bare.clone()), ..Layer::default() });
            v.push(one(c("#6b3d22"), 0.95, 0., bare * (cloud(0.05, 0.72, 0.4, s + 29) * 0.7 + cloud(0.4, 0.6, 0.3, s + 30) * 0.4).step(0.50, 0.66) * 0.9));
        }
        v
    }
    /// Rust that begins at edges and chips and spreads.
    fn rust(&self, much: f64) -> Vec<Layer> { self.rusts(much, true) }
    /// With pits of its own all about, or from its joints and scratches alone.
    fn rusts(&self, much: f64, pitted: bool) -> Vec<Layer> {
        let s = self.seed;
        if much <= 0. { return vec![] }
        let place = Field::Edge(0.012) * 0.45 + Field::Cavity(0.03) * 0.30 + cloud(0.34, 0.70, 0.5, s + 31) * 0.50 + cloud(1.7, 0.6, 0.6, s + 36) * 0.45 + (cloud(0.07, 0.72, 0.3, s + 37) + num(-0.5)) * 0.45 + (cloud(0.02, 0.76, 0.2, s + 32) + num(-0.5)) * 0.55;
        // Small pits of their own all about, more of them round the large ones.
        let pits = spots(0.009, 0.30, s + 38).step(0.25, 0.8) * place.clone().step(1.02 - 0.55 * much - 0.34, 1.02 - 0.55 * much - 0.06);
        let cut = 1.02 - 0.55 * much;
        let tone = cloud(0.045, 0.72, 0.3, s + 33);
        vec![
            // It bleeds down the paint under it.
            stain(c("#9a5a31"), (place.clone().step(cut - 0.28, cut + 0.05) * runs(0.022, s + 34).step(0.36, 0.72)) * 0.8),
            Layer { color: Some(Paint::Ramp(tone, vec![c("#23140e"), c("#40241a"), c("#5f3420"), c("#82492a"), c("#9c6039")])), rough: Some(num(0.93)), metal: Some(num(0.)), height: Some(cloud(0.006, 0.74, 0., s + 35) * 3.5e-4), mask: Some(if pitted { place.step(cut, cut + 0.09).max(pits) } else { place.step(cut, cut + 0.09) }), grain: crate::tex::grain::number("rust").map(|n| (n, 1.)), fill: 0.7, ..Layer::default() },
        ]
    }
    /// Its number, sprayed on through a stencil, so that it is there however few triangles lie under it.
    fn numbers(&self) -> Layer {
        let mask = super::armour::numbers().iter().map(|(f, h)| {
            let (at, run, face, h) = (f.o, f.x, f.z, *h);
            let k = (0..3usize).find(|i| run[*i].abs() > 0.5).unwrap_or(1);
            let up = if face[2] > 0.5 { 1usize } else { 2 };
            // Up a slope a figure is as tall as on the flat.
            let lean = if up == 1 { 0.94 } else { 0.97 };
            let u = (Field::Axis(k as u8) + num(-at[k])) * (run[k] / h);
            let v = (Field::Axis(up as u8) + num(-at[up])) * (1. / (h * 0.86 * lean));
            let soft = 0.0022 / h;
            let bars = super::armour::stretches().into_iter().map(|(q, on)| {
                // Inside all four of its sides; where the stroke goes on a little past its end, or a line would show there.
                (0..4).map(|i| {
                    let (a, b) = (q[i], q[(i + 1) % 4]);
                    let (d, l) = ([b[0] - a[0], b[1] - a[1]], (b[0] - a[0]).hypot(b[1] - a[1]));
                    let past = if i == 1 && on[1] || i == 3 && on[0] { 2. * soft } else { 0. };
                    (u.clone() * (-d[1] / l) + v.clone() * (d[0] / l) + num((d[1] * a[0] - d[0] * a[1]) / l)).step(-soft - past, soft - past)
                }).reduce(|a, b| a * b).unwrap_or(num(0.))
            }).reduce(Field::max).unwrap_or(num(0.));
            let there = Field::Ball { at, r: [if k == 0 { h * 1.4 } else { 0.10 }, h * 1.4, if up == 1 { 0.22 } else { h } ] }.step(1., 0.98);
            bars * there * Field::Facing(face).step(0.5, 0.7)
        }).reduce(Field::max).unwrap_or(num(0.));
        let thin = cloud(0.02, 0.7, 0.3, self.seed + 55).step(0.24 + 0.16 * self.pick([0., 0.5, 1.]), 0.40 + 0.16 * self.pick([0., 0.5, 1.]));
        one(shade(c("#c9c8bb"), self.pick([1., 0.92, 0.78]), 0.), self.pick([0.6, 0.7, 0.85]), 0., mask * thin * 0.94)
    }

    /// Sheet metal, painted: primer and bare metal where its edges were knocked.
    fn paint(&self, color: Rgb, shines: bool) -> Vec<Layer> {
        let s = self.seed;
        let wear = self.pick([if self.kind == "armoured" { 0.30 } else { 0.16 }, 0.42, 0.9]);
        let on_wood = self.boat();
        let k = if self.kind == "ship" { 4. } else { 1. };
        let color = match self.state { State::Clean => color, State::Dirty => shade(color, 0.94, 0.06), State::Wrecked => shade(color, 0.82, 0.30) };
        let r = if shines { self.pick([0.34, 0.42, 0.66]) } else { self.pick([0.52, 0.62, 0.82]) };
        let uneven = if shines && self.state == State::Clean { vec![shade(color, 0.985, 0.), color, shade(color, 1.015, 0.)] } else { vec![shade(color, 0.84, 0.04), color, shade(color, 1.12, 0.10)] };
        let mut v = vec![Layer {
            color: Some(Paint::Ramp(cloud(0.5 * k, 0.6, 0.4, s + 41) * 0.7 + cloud(0.05 * k, 0.65, 0.2, s + 42) * 0.3, uneven)),
            rough: Some(num(r - 0.04) + cloud(0.09 * k, 0.62, 0.3, s + 43) * if shines { 0.06 } else { 0.14 }),
            metal: Some(num(0.)),
            height: Some(cloud(0.004, 0.5, 0., s + 44) * if on_wood { 1.2e-4 } else { 6e-6 }),
            grain: crate::tex::grain::number(if shines { "none" } else { "paint" }).map(|n| (n, 1.)),
            ..Layer::default()
        }];
        if shines { v.extend(self.creases()) }
        // Where two sheets meet the rims of both are dark: the light that falls in there does not come out.
        if self.kind == "car" && self.state == State::Clean { v.push(one(c("#0d0808"), 0.85, 0., Field::Edge(0.007).step(0.10, 0.40) * Field::Ao(0.030).turned().step(0.10, 0.30))) }
        if self.state == State::Wrecked {
            // Bleached by the sun where it faces it.
            v.push(one(to(shade(color, 1.5, 0.5), [0.55; 3], 0.25), 0.88, 0., upward().step(-0.1, 0.9) * cloud(0.25 * k, 0.66, 0.4, s + 45).step(0.36, 0.7) * 0.55));
        }
        // Chips: at every edge that is touched, and in patches of the flats.
        let rag = (cloud(0.016 * k, 0.70, 0.4, s + 46) + num(-0.5)) * 1.25;
        let touched = cloud(0.24 * k, 0.58, 0.4, s + 47).step(0.30, 0.66) * 0.6 + num(0.45);
        let flat = spots(0.030 * k, 0.30, s + 48).step(0.1, 0.9) * cloud(0.30 * k, 0.6, 0.4, s + 49).step(0.66 - 0.26 * wear, 0.80 - 0.26 * wear);
        let gone = (Field::Edge((0.0035 + 0.007 * wear) * k) * touched + rag.clone() * 0.8).max(flat * (0.35 + 0.75 * wear) + rag * 0.5);
        let cut = 1.02 - 0.62 * wear;
        let (primer, base) = if on_wood { (c("#a99a82"), c("#6f5136")) } else { (c("#77716a"), c("#8a8b8c")) };
        v.push(Layer { height: Some(num(-5e-5)), ..one(primer, 0.78, 0., gone.clone().step(cut - 0.03, cut)) });
        v.push(Layer { height: Some(num(-4e-5)), ..one(base, if on_wood { 0.85 } else { 0.42 }, if on_wood { 0. } else { 1. }, gone.step(cut + 0.07, cut + 0.10)) });
        // Where sheet was folded sharp the paint sprang off along the fold.
        if self.state == State::Wrecked && !on_wood { v.push(one(c("#a3a4a5"), 0.40, 1., (Field::Edge(0.020) + (cloud(0.022, 0.70, 0.3, s + 51) + num(-0.5)) * 0.42).step(0.24, 0.34) * 0.90)) }
        if wear > 0.3 { v.push(one(to(shade(color, 1.7, 0.4), [0.6; 3], 0.2), 0.7, 0., scratches(0.09 * k, 0.0006 * k, 0.5 * wear, s + 50) * 0.6)) }
        if self.kind == "armoured" {
            // Plates of several castings and paintings: some faded, some new, all bleached on top and rubbed where boots go.
            // Side: slabs in a row, and the bins under them; the turret came from another works than the hull.
            let (y, z) = (|a: f64, e: f64| Field::Axis(1).step(a - 0.002, a + 0.002) * Field::Axis(1).step(e + 0.002, e - 0.002), |a: f64, e: f64| Field::Axis(2).step(a - 0.002, a + 0.002) * Field::Axis(2).step(e + 0.002, e - 0.002));
            let flank = Field::Facing([1., 0., 0.]).max(Field::Facing([-1., 0., 0.])).step(0.45, 0.55);
            let on = 1.36;
            let mut tone = |by: f64, gray: f64, much: f64, m: Field| v.push(one(shade(color, by, gray), r + 0.04, 0., m * (cloud(0.35, 0.62, 0.4, s + 55).step(0.10, 0.55) * 0.35 + num(0.65)) * much));
            for (i, (by, gray)) in [(0.66, 0.0), (1.42, 0.22), (0.86, 0.35), (0.52, 0.05), (1.26, 0.0)].into_iter().enumerate() { let y0 = -1.30 + 0.83 * i as f64; tone(by, gray, 0.80, y(y0, y0 + 0.83) * z(on + 0.06, 2.0) * flank.clone()) }
            for (i, w) in [-2.45, -1.15, -0.05, 1.10, 2.25, 2.95].windows(2).enumerate() { let (by, gray) = [(1.34, 0.15), (0.70, 0.), (1.10, 0.35), (0.58, 0.10), (1.40, 0.10)][i]; tone(by, gray, 0.80, y(w[0], w[1]) * z(1.06, 1.415) * flank.clone()) }
            tone(0.74, 0.25, 0.90, Field::Ball { at: [0., 0.4, 2.35], r: [1.1, 1.6, 0.36] }.step(1.0, 0.98));
            for (x, by) in [(0.52, 0.58), (-0.52, 1.45)] { tone(by, 0.1, 0.85, Field::Ball { at: [x, -0.92, 2.03], r: [0.29, 0.29, 0.10] }.step(1.0, 0.98)) }
            tone(1.40, 0.18, 0.80, Field::Axis(1).step(-2.62, -2.63) * z(0.9, 1.56) * upward().step(0.4, 0.6));
            v.push(one(to(shade(color, 1.55, 0.35), [0.42, 0.39, 0.30], 0.25), r + 0.12, 0., upward().step(0.10, 0.95) * cloud(0.42, 0.62, 0.5, s + 56).step(0.34, 0.72) * 0.34));
            v.push(stain(c("#a9a48f"), runs(0.05, s + 57).step(0.50, 0.80) * upward().step(0.62, 0.05) * 0.42));
        }
        if !on_wood && self.kind != "spaceship" { v.extend(self.rust(self.pick([0., 0.16, 0.78]))) }
        if self.kind == "spaceship" && self.state == State::Wrecked {
            // What it slid on: scored along to bare metal, earth ground into the scores.
            let low = under(0.10, 0.72) * Field::Facing([0., 0., -1.]).step(-0.25, 0.45);
            let score = drips(0.030, 1, s + 53) * 0.62 + drips(0.011, 1, s + 54) * 0.42 + low.clone() * 0.42;
            v.push(stain(c("#4a4036"), score.clone().step(0.62, 0.74) * low.clone() * 0.8));
            v.push(Layer { height: Some(num(-2e-4)), ..one(c("#9a9b9d"), 0.44, 1., score.step(0.74, 0.79) * low) });
        }
        if self.kind == "spaceship" {
            // Each of its plates a little of its own tone.
            v.push(stain(c("#c4c8cc"), Field::Part.step(0.35, 0.75) * 0.45));
        }
        v
    }
    /// The lines pressed into a car's sheets: under the windows, over the sill, along the bonnet. Each swells to an edge and turns in sharply.
    fn creases(&self) -> Vec<Layer> {
        const HUBS: [[f64; 2]; 2] = [[-1.33, 0.325], [1.31, 0.325]];
        // A pickup's are soft and few, a car's sharp from lamp to lamp.
        let (side, bonnet, ends, arch) = match self.kind { "car" => ([0.742, 0.405], 0.50, [-1.95, 1.98], 0.367), "pickup" => ([0.900, 0.600], 0.62, [-2.05, 2.45], 0.), _ => return vec![] };
        let car = self.kind == "car";
        let (out0, run) = if car { ([0.55, 0.80], 0.25) } else { ([0.62, 0.86], 0.45) };
        // It climbs to a sharp edge, then the sheet turns in under it.
        let edge = |u: Field, at: f64, rise: f64, fall: f64, tall: f64| (u.clone().step(at - rise, at) * (num(1.) - u.step(at, at + fall))) * tall;
        let (x, y) = (Field::Axis(0), Field::Axis(1));
        let wide = x.clone().max(x * -1.);
        let out = Field::Facing([1., 0., 0.]).max(Field::Facing([-1., 0., 0.])).step(out0[0], out0[1]);
        let flank = out.clone() * y.clone().step(ends[0], ends[0] + run) * (num(1.) - y.clone().step(ends[1] - run, ends[1]));
        let z = Field::Axis(2) + y.clone() * -0.022;
        let top = upward().step(0.72, 0.90) * (num(1.) - y.clone().step(ends[0] + 0.40, ends[0] + 0.75));
        let layer = |h: Field| Layer { height: Some(h), ..Layer::default() };
        if !car { return vec![layer(edge(z, side[0], 0.10, 0.011, 0.0050) * flank.clone()), layer(edge(Field::Axis(2) * -1., -side[1], 0.07, 0.011, 0.0045) * flank), layer(edge(wide + y * -0.10, bonnet, 0.13, 0.011, 0.0045) * top)] }
        // The low one runs from arch to arch.
        let doors = out.clone() * y.clone().step(HUBS[0][0] + 0.42, -0.60) * (num(1.) - y.clone().step(0.55, HUBS[1][0] - 0.42));
        let mut v = vec![
            layer(edge(z.clone() * -1., -side[0], 0.040, 0.11, 0.0125) * flank.clone()),
            layer(edge(Field::Axis(2) * -1., -side[1], 0.10, 0.030, 0.0115) * doors.clone()),
            layer(edge(wide + y * -0.10, bonnet, 0.14, 0.060, 0.0040) * top),
        ];
        // Under an edge there is a little less light, so that it is seen where nothing bright is mirrored.
        let shade_ = |z: Field, at: f64, deep: f64, on: Field| stain([0.62, 0.55, 0.55], z.clone().step(at - deep, at - 0.004) * (num(1.) - z.step(at - 0.002, at + 0.002)) * on * 0.75);
        v.push(shade_(z, side[0], 0.085, flank));
        v.push(shade_(Field::Axis(2), side[1], 0.045, doors));
        // Round each wheel the sheet is rolled out to a flat lip.
        for [y, z] in HUBS {
            let far = Field::Ball { at: [0., y, z], r: [400., 1., 1.] };
            v.push(layer((num(1.) - far.step(arch + 0.034, arch + 0.046)) * out.clone() * 0.0065));
        }
        v
    }
    /// What one sits among in a clean one: matt, even, a little darker in its folds.
    fn within(&self, color: &str, rough: f64) -> Vec<Layer> {
        let (color, s) = (c(color), self.seed);
        vec![Layer {
            color: Some(Paint::Ramp(cloud(0.12, 0.6, 0.3, s + 71), vec![shade(color, 0.92, 0.), shade(color, 1.08, 0.)])),
            rough: Some(num(rough) + cloud(0.03, 0.6, 0.2, s + 72) * 0.06),
            metal: Some(num(0.)),
            ..Layer::default()
        }]
    }
    fn ready(&self, name: &str, color: &str, set: impl FnOnce(&mut Look)) -> Vec<Layer> {
        let mut l = Look { color: hex(color), wear: self.pick([0.12, 0.45, 0.75]), dirt: self.pick([0.12, 0.6, 0.8]), age: self.pick([0.1, 0.35, 0.85]), seed: self.seed, ..Look::default() };
        set(&mut l);
        made(name, &l).map(|m| m.layers).unwrap_or_default()
    }

    fn of(&self, m: M, paint: Rgb, second: Rgb, shines: bool) -> Vec<Layer> {
        let big = self.kind == "ship";
        let mut v = match m {
            M::Paint if self.kind == "armoured" => { let mut v = self.paint(paint, shines); v.push(self.numbers()); v }
            M::Paint => self.paint(paint, shines),
            M::Second => self.paint(second, false),
            M::Trim | M::Ink => self.ready("plastic", if self.boat() { "#1c1a18" } else { "#1a1b1d" }, |l| { l.rough = Some(if self.boat() { 0.72 } else { 0.55 }); if big { l.scale = 4. } }),
            M::Metal if big => self.ready("brass", "#b98b3a", |l| { l.age = self.pick([0.15, 0.5, 0.9]); l.scale = 3. }),
            M::Metal if self.road() || self.kind == "motorbike" && self.state == State::Wrecked => self.chrome(),
            M::Metal => { let mut v = self.ready("steel", "#c3c5c8", |l| { l.rough = Some(self.pick([0.24, 0.36, 0.55])); l.rust = Some(0.) }); v.extend(self.rust(self.pick([0., 0.05, 0.62]))); v }
            M::Steel => { let mut v = self.ready("steel", "#56575a", |l| { l.rough = Some(0.5); l.rust = Some(0.) }); v.extend(self.rust(self.pick([0., 0.32, 0.85]))); v }
            M::Rubber => self.ready("rubber", "#1c1c1d", |_| {}),
            M::Cabin if self.state == State::Clean => self.within(match self.kind { "armoured" => "#34363a", "truck" => "#6f6961", _ => "#5c5e61" }, 0.76),
            M::Seat if self.state == State::Clean && self.kind != "motorbike" => self.within(if self.kind == "truck" { "#94836a" } else { "#6b655d" }, 0.90),
            M::Cabin => self.ready("plastic", "#26272a", |l| l.rough = Some(0.68)),
            M::Seat => self.ready("leather", if self.kind == "motorbike" { "#1a1817" } else { "#2c2724" }, |l| l.rough = Some(0.6)),
            M::Wood if self.kind == "armoured" => self.ready("wood", "#9a7c52", |l| { l.kind = Some("weathered".into()); l.rough = Some(0.8) }),
            M::Wood => { let mut v = self.ready("wood", if big { "#5f4229" } else { "#6f4526" }, |l| { l.kind = Some(if self.state == State::Wrecked { "weathered" } else { "mahogany" }.into()); if self.state == State::Wrecked { l.color = hex("#7b6248") } else if self.kind == "rowboat" && self.state == State::Dirty { l.kind = Some("weathered".into()); l.color = hex("#77593d"); l.wear = 0.7 }; l.rough = Some(self.pick([0.40, 0.58, 0.85])); l.scale = if big { 3. } else { 1. } });
                // The boards of a flat stern run across it.
                let across = Field::Facing([0., 1., 0.]).max(Field::Facing([0., -1., 0.])).step(0.70, 0.92);
                let k = if big { 5. } else { 1. };
                v.push(stain(c("#4a2a14"), drips(0.0045 * k, 0, self.seed + 81).step(0.42, 0.70) * across.clone() * 0.55));
                v.push(stain(c("#6e4120"), drips(0.030 * k, 0, self.seed + 82).step(0.40, 0.72) * across * 0.60));
                v
            }
            M::Deck => self.ready("wood", if big { "#8d7450" } else { "#a27b4c" }, |l| { l.kind = Some(if self.state == State::Wrecked { "weathered" } else { "pine" }.into()); if self.kind == "rowboat" && self.state == State::Dirty { l.kind = Some("weathered".into()); l.color = hex("#8b7354"); l.wear = 0.75 } l.rough = Some(self.pick([0.6, 0.7, 0.88])); l.scale = if big { 2.5 } else { 1. } }),
            M::Sail => self.sail(),
            M::Rope => self.ready("rope", "#8a744f", |_| {}),
            M::Glass => vec![one(c("#b9c6c1"), 0.02, 0., num(1.))],
            M::Lamp => vec![one([0.92, 0.94, 1.], 0.2, 0., num(1.))],
            M::Red => vec![one(c("#8c0a08"), 0.16, 0., num(1.))],
            M::Amber => vec![one(c("#c8620a"), 0.16, 0., num(1.))],
            M::Plate => {
                let mut v = vec![one(c("#dcdcd4"), 0.42, 0., num(1.))];
                // What is painted red there and no lamp: extinguishers, a cross on its box, the bows on a bumper.
                let red: &[(P, P)] = match self.kind { "armoured" => &[([0.46, 1.05, 1.31], [0.22, 0.40, 0.50])], "hovercraft" => &[([-0.98, 0.66, 1.33], [0.16, 0.30, 0.45]), ([0.94, 0.62, 1.68], [0.10, 0.06, 0.10])], "pickup" => &[([0.47, -2.7, 0.46], [0.14, 0.8, 0.30]), ([-0.47, -2.7, 0.46], [0.14, 0.8, 0.30])], _ => &[] };
                v.extend(red.iter().map(|&(at, r)| one(c("#74211a"), 0.50, 0., Field::Ball { at, r }.step(1.02, 0.96))));
                v
            }
            M::Glow | M::Clear => vec![one(c("#0b1a28"), 0.12, 0., num(1.))],
        };
        if self.kind == "motorbike" && self.state == State::Dirty && matches!(m, M::Paint | M::Second | M::Lamp | M::Amber | M::Red | M::Glass) {
            // It has no body that would keep the road off its bright parts: a film on all of it, thick on top, and splashes that
            // thin out upward from the wheels.
            let s = self.seed;
            let film = upward().step(-0.6, 0.8) * 0.45 + cloud(0.09, 0.66, 0.4, s + 91).step(0.25, 0.75) * 0.40 + num(0.12);
            if m == M::Paint {
                // On paint it lies thick or it is rubbed off: a thin veil of it over blue would look lilac.
                v.push(stain(c("#b9a37a"), film.clone().step(0.30, 0.62) * 0.90));
                v.push(one(c("#75664c"), 0.88, 0., film.step(0.44, 0.78) * 0.92));
            } else { v.push(one(c("#8a7a60"), 0.88, 0., film * if m == M::Glass { 0.35 } else { 0.80 })) }
            let up = under(0.30, 1.02);
            v.push(one(c("#6b563c"), 0.95, 0., (spots(0.012, 0.50, s + 92).step(0.25, 0.55).max(spots(0.005, 0.55, s + 93).step(0.3, 0.6)) + up.clone() * 0.35 + num(-0.30)).step(0.30, 0.55) * up * 0.92));
        }
        // Mud does not stay on what a wiper goes over or what is within.
        let takes = match m { M::Cabin | M::Seat => if self.state == State::Clean { 0. } else { 0.35 }, M::Glass => 0.55, M::Glow => 0.3, M::Sail => 0.0, M::Rope => 0.5, M::Rubber if self.state == State::Wrecked && !self.boat() => if self.kind == "motorbike" { 0.16 } else { 0.34 }, _ => 1. };
        let bright = m == M::Metal && (self.road() || self.kind == "motorbike" && self.state == State::Wrecked);
        if takes > 0. { self.weather(&mut v, takes, bright) }
        v
    }

    /// Bright metal gone dirty: it still shines where it was rubbed, and between that a brown film sticks to it, black in the
    /// corners. Nothing lies half on it, or it would look like chalk.
    fn chrome(&self) -> Vec<Layer> {
        let s = self.seed;
        let wreck = self.state == State::Wrecked;
        let mut v = self.ready("steel", if wreck { "#85888a" } else { "#a9acae" }, |l| { l.rough = Some(if wreck { 0.36 } else { 0.24 }); l.rust = Some(0.); l.dirt = 0.; l.wear = 0.2; l.age = 0.1 });
        let low = under(self.mud * 0.5, self.mud * 1.6);
        let film = upward().step(-0.3, 0.9) * 0.26 + Field::Ao(0.05).turned().step(0.15, 0.80) * 0.42 + Field::Cavity(0.014) * 0.30 + low * 0.16 + cloud(0.11, 0.66, 0.6, s + 95) * 0.62 + (cloud(0.013, 0.72, 0.2, s + 96) + num(-0.5)) * 0.30;
        // Dulled round the film, as by a wet rag gone over it.
        v.push(Layer { rough: Some(num(if wreck { 0.62 } else { 0.50 })), mask: Some(film.clone().step(0.30, 0.52) * 0.85), ..Layer::default() });
        v.push(stain(c("#a09584"), film.clone().step(0.34, 0.60) * 0.75));
        if wreck { v.extend(self.rusts(0.62, false)) }
        let cut = if wreck { 0.74 } else { 0.71 };
        v.push(one(c("#514a3e"), 0.90, 0., film.clone().step(cut, cut + 0.16) * 0.94));
        v.push(one(c("#2a231a"), 0.94, 0., (Field::Ao(0.025).turned().step(0.35, 0.95) + (cloud(0.02, 0.7, 0.2, s + 97) + num(-0.5)) * 0.5).step(0.45, 0.62) * 0.92));
        if !wreck { v.extend(self.rusts(0.10, false)) }
        v
    }

    /// Canvas in cloths sewn side by side.
    fn sail(&self) -> Vec<Layer> {
        let s = self.seed;
        let base = c(["#d8ccb0", "#c2b28f", "#9f9072"][self.n()]);
        let aft = (Field::Facing([0., 1., 0.]).max(Field::Facing([0., -1., 0.])) + Field::Facing([1., 0., 0.]).max(Field::Facing([-1., 0., 0.])) * -1.).step(-0.06, 0.06);
        let across = |axis: u8, period: f64| Field::Wave { of: Box::new(Field::Axis(axis)), period };
        let mut v = vec![
            Layer { color: Some(Paint::Ramp(cloud(1.6, 0.62, 0.4, s + 61) * 0.6 + cloud(0.12, 0.7, 0.2, s + 62) * 0.4, vec![shade(base, 0.82, 0.05), base, shade(base, 1.10, 0.03)])), rough: Some(num(0.92)), metal: Some(num(0.)), height: Some(cloud(0.02, 0.6, 0., s + 63) * 4e-4), grain: crate::tex::grain::number("linen").map(|n| (n, 2.)), ..Layer::default() },
            // Seams: two cloths thick, so darker, with the stitches' shade beside.
            // Those of a sail set along the ship run the other way about.
            stain(c("#a8977a"), across(0, 0.62).step(0.955, 0.985) * aft.clone() * 0.75),
            stain(c("#a8977a"), across(1, 0.62).step(0.955, 0.985) * (num(1.) + aft * -1.) * 0.75),
            stain(c("#c9bb9e"), across(2, 3.1).step(0.985, 0.995) * 0.6),
        ];
        if self.state != State::Clean { v.push(stain(c("#8d7c5c"), runs(0.35, s + 64).step(0.52, 0.85) * self.pick([0., 0.65, 0.85]))) }
        if self.state != State::Clean { v.push(stain(c("#5b5442"), cloud(2.6, 0.62, 0.6, s + 65).step(0.40, 0.85) * self.pick([0., 0.55, 0.75]))) }
        if self.state == State::Wrecked { v.extend(self.burnt(0.8)) }
        v
    }
}

/// What a stuff of one is called. In plain colours those that look alike are one, for an asset may have twelve.
pub fn given(s: &Spec, m: M) -> String {
    let m = if s.look.pixels > 0 { m } else { match m { M::Clear => M::Glass, M::Seat | M::Cabin | M::Rubber => M::Trim, M::Steel => M::Metal, m => m } };
    name(&s.kind, s.look.state, m)
}

/// What a stuff of a vehicle in some state is called: one that is clean shines, and has other names than one that is not.
pub fn name(kind: &str, state: State, m: M) -> String {
    let shines = look(kind).2;
    let m = if m != M::Ink { m } else if kind == "ship" { M::Metal } else { M::Trim };
    match (m, state) {
        (M::Paint, State::Clean) if shines => "Paint".into(),
        (M::Paint, _) => "OldPaint".into(),
        (M::Glass, State::Dirty) => "DustyPane".into(),
        (M::Glass, State::Wrecked) => "BrokenPane".into(),
        (M::Lamp | M::Glow | M::Red | M::Amber, State::Wrecked) => format!("Dead{}", m.name()),
        _ => m.name().into(),
    }
}

/// What a picture cannot say of them: a clear coat, glass, light.
pub fn stuffs(mats: &[String], all: &mut Vec<Stuff>, span: &Span) {
    for n in mats {
        if all.iter().any(|s| s.name == *n) { continue }
        let s = Stuff { name: n.clone(), span: span.clone(), ..Stuff::default() };
        all.push(match n.as_str() {
            "Paint" => Stuff { coat: 1., coat_rough: Some(0.03), ..s },
            "RedLamp" => Stuff { coat: 1., coat_rough: Some(0.02), glow: Some([1., 0.03, 0.02]), power: Some(0.35), ..s },
            "AmberLamp" => Stuff { coat: 1., coat_rough: Some(0.02), glow: Some([1., 0.32, 0.02]), power: Some(0.22), ..s },
            "DeadRedLamp" | "DeadAmberLamp" => Stuff { coat: 0.5, coat_rough: Some(0.2), ..s },
            "Pane" => Stuff { color: Some([0.66, 0.74, 0.72]), rough: Some(0.), metal: Some(0.), glass: 1., ior: Some(1.5), depth: Some(0.), ..s },
            "Wiped" => Stuff { color: Some([0.66, 0.74, 0.72]), rough: Some(0.), metal: Some(0.), glass: 1., ior: Some(1.5), depth: Some(0.), ..s },
            "BrokenPane" => Stuff { color: Some([0.62, 0.70, 0.67]), rough: Some(0.12), metal: Some(0.), glass: 0.9, ior: Some(1.5), depth: Some(0.), ..s },
            "DustyPane" => Stuff { color: Some([0.56, 0.54, 0.47]), rough: Some(0.09), metal: Some(0.), glass: 0.88, ior: Some(1.5), depth: Some(0.), ..s },
            "Lamp" => Stuff { color: Some([0.9, 0.92, 1.]), rough: Some(0.2), metal: Some(0.), glow: Some([1., 0.97, 0.90]), power: Some(1.6), ..s },
            "DeadLamp" => Stuff { color: Some([0.35, 0.34, 0.30]), rough: Some(0.5), metal: Some(0.), ..s },
            "Glow" => Stuff { color: Some([0.01, 0.03, 0.06]), rough: Some(0.12), metal: Some(0.), glow: Some([0.16, 0.55, 1.]), power: Some(1.1), ..s },
            "DeadGlow" => Stuff { color: Some([0.02, 0.022, 0.025]), rough: Some(0.35), metal: Some(0.), ..s },
            _ => continue,
        });
    }
}

/// Which of a rig's stuffs a picture is painted for; the rest is said whole by [`stuffs`].
fn painted(m: M) -> bool { !matches!(m, M::Glass | M::Lamp | M::Glow | M::Clear | M::Ink) }

pub fn texture(rig: &Rig, s: &Spec, span: Span) -> Texture {
    let (kind, state, size, colors) = (s.kind.as_str(), s.look.state, s.look.pixels, &s.look);
    let (paint, second, shines, mud) = look(kind);
    let (paint, second) = (colors.paint.unwrap_or(paint), colors.second.unwrap_or(second));
    let wheels: Vec<P> = if state == State::Dirty { rig.bones.iter().filter(|b| b.name.starts_with("wheel_")).map(|b| b.at).collect() } else { vec![] };
    let of = |m: M| Of { kind, state, seed: (s.seed as u32).wrapping_mul(131).wrapping_add(7), mud, wheels: wheels.clone(), rubber: m == M::Rubber };
    let mut ms: Vec<M> = rig.parts.iter().filter(|p| !p.2.t.is_empty() && painted(p.1)).map(|p| p.1).collect();
    ms.sort();
    ms.dedup();
    let mats: Vec<(String, Mat)> = ms.iter().map(|m| (name(kind, state, *m), Mat { layers: of(*m).of(*m, paint, second, shines) })).collect();
    // What is hidden or black needs fewer pixels.
    let dense = ms.iter().filter_map(|m| { let k = match m { M::Trim | M::Steel => 0.6, M::Cabin | M::Seat => 0.6, M::Rubber => 0.8, M::Red | M::Amber => 0.8, _ => return None }; Some((name(kind, state, *m), k)) }).collect();
    // A vehicle is thousands of small pieces: wide gaps between them would leave the pieces themselves no pixels.
    let margin = (size / 512).clamp(2, 64);
    let mut sets: Vec<Set> = Vec::new();
    let mut set = |called: &str, of: &[M], size: u32| {
        let own: Vec<String> = of.iter().map(|m| name(kind, state, *m)).filter(|n| mats.iter().any(|m| m.0 == *n)).collect();
        if !own.is_empty() { sets.push(Set { name: called.into(), mats: own, size, margin: (size / 512).clamp(2, 64) }) }
    };
    // Paint that shines has a set to itself.
    if shines && state == State::Clean || kind == "rowboat" { set("Body", &[M::Paint], size) } else { set("Body", &[M::Paint, M::Second], size) }
    // What it is built of, what it rolls on, and in the first set all the rest. Black tyres lie apart from bright metal: a
    // sparser version reaches a little past a piece's edge.
    match kind {
        // A bar or a rope of hers is thinner than a pixel and takes on what lies beside it, so like lies beside like.
        "ship" => {
            set("Timber", &[M::Wood, M::Deck], size);
            set("Sails", &[M::Sail], size);
            set("Iron", &[M::Trim, M::Steel], (size / 2).max(size.min(256)));
            set("Rigging", &[M::Rope], (size / 2).max(size.min(256)));
        }
        "rowboat" => set("Band", &[M::Second], (size / 2).max(size.min(256))),
        _ => { if matches!(kind, "truck" | "armoured") { set("Black", &[M::Trim, M::Ink], (size / 2).max(size.min(256))) } set("Running", &[M::Steel, M::Metal], size); set("Rubber", &[M::Rubber], (size / 2).max(size.min(256))) }
    }
    Texture { mats, over: vec![], size, auto: false, quick: None, margin, light: false, plain: false, high: vec![], cage: None, dense, keep: false, grain: 1., green: Green::Unreal, out: Out::Glb, lightmap: false, sets, span }
}


/// Gives every asset and figure that holds a vehicle, and was told no other look, its own.
pub fn settle(r: &mut Recipe, all: &mut Vec<Stuff>) {
    let mut names: Vec<(String, Rgb, f64, f64, Span)> = Vec::new();
    let mut give = |shapes: Vec<(&Shape, &Span)>, texture: &mut Option<Texture>| {
        let Some((of, span)) = shapes.iter().find_map(|(s, at)| super::of(s).map(|p| (p.of.clone(), (*at).clone()))) else { return };
        let rig = super::built(&of);
        let (paint, second, ..) = look(&of.kind);
        for m in rig.parts.iter().map(|p| p.1) {
            let (color, rough, metal) = match m { M::Paint => (of.look.paint.unwrap_or(paint), 0.4, 0.), M::Second => (of.look.second.unwrap_or(second), 0.5, 0.), M::Trim | M::Cabin | M::Clear | M::Ink => (c("#1b1c1e"), 0.6, 0.), M::Metal => (c("#c3c5c8"), 0.3, 1.), M::Steel => (c("#56575a"), 0.5, 1.), M::Rubber => (c("#1c1c1d"), 0.85, 0.), M::Seat => (c("#2c2724"), 0.7, 0.), M::Wood => (c("#6f4526"), 0.55, 0.), M::Deck => (c("#a27b4c"), 0.65, 0.), M::Sail => (c("#d8ccb0"), 0.92, 0.), M::Rope => (c("#8a744f"), 0.95, 0.), M::Red => (c("#8c0a08"), 0.16, 0.), M::Amber => (c("#c8620a"), 0.16, 0.), M::Plate => (c("#dcdcd4"), 0.42, 0.), M::Glass | M::Lamp | M::Glow => ([1.; 3], 0.1, 0.) };
            let n = given(&of, m);
            if !names.iter().any(|x| x.0 == n) { names.push((n, color, rough, metal, span.clone())) }
        }
        if texture.is_none() && of.look.pixels > 0 { *texture = Some(self::texture(&rig, &of, span)) }
    };
    for a in &mut r.assets { let s = a.parts.iter().map(|p| (&p.shape, &p.span)).collect(); give(s, &mut a.texture) }
    for f in &mut r.figures { let s = f.parts.iter().map(|p| (&p.part.shape, &p.part.span)).collect(); give(s, &mut f.texture) }
    let bare = r.assets.iter().map(|a| &a.texture).chain(r.figures.iter().map(|f| &f.texture)).any(|t| t.is_none());
    for (n, color, rough, metal, span) in names {
        let had = all.len();
        stuffs(std::slice::from_ref(&n), all, &span);
        if bare && !all.iter().any(|s| s.name == n) { all.push(Stuff { name: n, color: Some(color), rough: Some(rough), metal: Some(metal), span, ..Stuff::default() }) }
        else if bare && all.len() > had { let s = &mut all[had]; if s.color.is_none() { s.color = Some(color); s.rough = Some(rough); s.metal = Some(metal) } }
    }
}

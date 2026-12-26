//! Materials ready made: what stone, steel, wood, leather or cloth looks like close to and worn,
//! each a few coats an agent can add its own to. Sizes are the real ones, in metres, so a thing
//! twice as large gets more grain and not larger grain. Each has tone, roughness and height at
//! three scales or more (the block, the hand, the grain), and [`Of::aged`] or its like lays use on
//! top by the shape: what is broken, rubbed, hidden, or faces up.

use super::field::{Field, Kind, Lie, Pattern};
use super::paint::{between, light};
use super::sewn::{self, Work};
use super::{Layer, Mat, Paint, Rgb};

mod more;
mod wild;

mod cloth;
mod leather;
mod metal;
mod skin;
mod stone;
mod wet;
mod wood;

pub use cloth::WEAVES;

/// What a tool that works a shape says of it, point by point (mesh layers `mark:<name>`), and the ready materials read.
pub const MARKS: [&str; 11] = ["broken", "edge", "low", "run", "use", "beaten", "held", "ground", "bend", "sweat", "struck"];

use metal::{metal, rust, steel, Kept};

/// What every ready material may be told. `None` is its own way.
#[derive(Debug, Clone)]
pub struct Look {
    /// Which stone, wood or clay: [`KINDS`].
    pub kind: Option<String>,
    pub color: Option<Rgb>,
    /// 0 is new, 1 much used.
    pub wear: f64,
    pub dirt: f64,
    /// What years do that nobody touched: stains, weather, patina.
    pub age: f64,
    pub moss: Option<f64>,
    /// Wet through in places, 0 to 1.
    pub damp: f64,
    pub rough: Option<f64>,
    /// How large its grain is, times the real one.
    pub scale: f64,
    pub seed: u32,
    /// Rust on iron and steel; the green or brown on copper, brass and bronze.
    pub rust: Option<f64>,
    /// The colours fire leaves on steel.
    pub heat: f64,
    /// Cloth: plain, twill, denim or knit.
    pub weave: String,
    /// What shows where paint is gone: another material's name.
    pub under: String,
    /// Wood: how wide the boards are that a wide thing is joined of, in metres; 0 for one of a piece.
    pub boards: Option<f64>,
}

impl Default for Look {
    fn default() -> Look {
        Look { kind: None, color: None, wear: 0.4, dirt: 0.4, age: 0.4, moss: None, damp: 0., rough: None, scale: 1., seed: 1, rust: None, heat: 0., boards: None, weave: "plain".into(), under: "steel".into() }
    }
}

pub const NAMES: [&str; 62] = [
    "stone", "limestone", "sandstone", "granite", "marble", "slate", "concrete", "plaster", "brick", "wood", "steel", "iron", "brass", "bronze", "copper", "gold", "mail", "paint", "leather", "cloth", "webbing", "silk", "satin",
    "clay", "ceramic", "porcelain", "lacquer", "wax", "bone", "plastic", "rubber", "skin", "hair", "rust", "earth",
    "bark", "leaf", "grass", "moss", "snow", "crystal", "rope", "land",
    "flesh", "fang", "horn", "eyeball",
    "crag", "turf", "scree", "sand", "mud", "snowfield", "masonry", "dripstone", "litter", "cobbles",
    "paper", "glass", "bread", "lava", "blood",
];

/// What `kind=` may be, by material.
pub const KINDS: [(&str, &[&str]); 6] = [("steel", &["polished", "plate", "brushed", "black", "blued", "browned", "parkerized"]), ("bark", &["oak", "birch", "pine", "palm", "dead"]), ("leaf", &["summer", "spring", "autumn", "dry", "needle", "willow"]), ("land", &["temperate", "alpine", "desert", "coast", "volcanic"]), ("stone", &["limestone", "sandstone", "granite", "marble", "slate", "concrete"]), ("wood", &["oak", "pine", "walnut", "ash", "mahogany", "weathered"])];

pub fn hex(c: &str) -> Option<Rgb> {
    let c = c.strip_prefix('#')?;
    let n = u32::from_str_radix(c, 16).ok()?;
    let of = |r: u32, g: u32, b: u32| [r, g, b].map(|x| light(x as f64 / 255.));
    match c.len() {
        6 => Some(of(n >> 16, n >> 8 & 255, n & 255)),
        3 => Some(of((n >> 8) * 17, (n >> 4 & 15) * 17, (n & 15) * 17)),
        _ => None,
    }
}

fn h(c: &str) -> Rgb {
    hex(c).expect("a colour of this file")
}

/// Lighter or darker, and nearer grey.
fn shade(c: Rgb, by: f64, gray: f64) -> Rgb {
    let m = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    c.map(|x| ((x + (m - x) * gray) * by).clamp(0., 1.))
}

fn to(c: Rgb, d: Rgb, t: f64) -> Rgb {
    std::array::from_fn(|k| c[k] + (d[k] - c[k]) * t)
}

struct Of<'a>(&'a Look);

/// Grime of old, its colour in linear light, and what grows on stone.
const DIRT: &str = "#2a251d";

impl Of<'_> {
    fn pattern(&self, kind: Kind, size: f64, k: u32) -> Pattern {
        Pattern { seed: self.0.seed.wrapping_mul(97).wrapping_add(k), ..Pattern::new(kind, size * self.0.scale) }
    }

    fn n(&self, kind: Kind, size: f64, k: u32) -> Field {
        Field::Noise(self.pattern(kind, size, k))
    }

    /// Noise from `size` down to the pixels: `gain` .5 is cloud and .75 is stone; half of it lies
    /// over .5, a sixth over .66, one in forty over .82.
    fn cloud(&self, size: f64, gain: f64, warp: f64, k: u32) -> Field {
        self.long(size, [1.; 3], gain, warp, k)
    }

    /// The same, longer along x, y and z.
    fn long(&self, size: f64, stretch: [f64; 3], gain: f64, warp: f64, k: u32) -> Field {
        Field::Noise(Pattern { octaves: 0, rough: gain, warp, stretch, ..self.pattern(Kind::Fbm, size, k) })
    }

    /// Thin lines that wander and branch: 1 on one.
    fn vein(&self, size: f64, gain: f64, warp: f64, k: u32) -> Field {
        Field::Noise(Pattern { octaves: 0, rough: gain, warp, ..self.pattern(Kind::Ridge, size, k) })
    }

    /// Grains: `.step(.58, .8)` is the light ones, `.step(.42, .2)` the dark.
    fn grit(&self, size: f64, share: f64, k: u32) -> Field {
        Field::Noise(Pattern { share, ..self.pattern(Kind::Grit, size, k) })
    }

    /// Holes with ragged rims.
    fn holes(&self, size: f64, share: f64, k: u32) -> Field {
        Field::Noise(Pattern { share, warp: 0.35, ..self.pattern(Kind::Spots, size, k) })
    }

    /// Fibres down to the pixels.
    fn hair(&self, size: f64, long: f64, gain: f64, warp: f64, k: u32) -> Field {
        Field::Noise(Pattern { stretch: [long, 1., 1.], octaves: 0, rough: gain, warp, ..self.pattern(Kind::Fibres, size, k) })
    }

    /// Lines along the piece's own surface, the way its grain runs there ([`Pattern::laid`]): a brush's, a pile's, a thread's.
    /// `long` under 1 is across it.
    fn laid(&self, size: f64, long: f64, gain: f64, warp: f64, k: u32) -> Field {
        let stretch = if long >= 1. { [long, 1., 1.] } else { [1., 1. / long, 1.] };
        Field::Noise(Pattern { octaves: 0, rough: gain, warp, stretch, laid: Lie::Combed, ..self.pattern(Kind::Fbm, size, k) })
    }

    /// Long thin lines along the grain of each piece: through the solid they would break up wherever a side leans.
    fn drawn(&self, size: f64, long: f64, gain: f64, warp: f64, k: u32) -> Field {
        Field::Noise(Pattern { octaves: 0, rough: gain, warp, stretch: [long, 1., 1.], laid: Lie::Piece, ..self.pattern(Kind::Fbm, size, k) })
    }

    fn scratches(&self, size: f64, wide: f64, share: f64, k: u32) -> Field {
        Field::Noise(Pattern { wide, share, ..self.pattern(Kind::Scratches, size, k) })
    }

    /// Edges where hands, feet and cloth pass, broken up by the grain itself: 0 to 1, none at wear 0. Some
    /// lengths of an edge are touched all day and others hardly, and it goes over into the flat by degrees.
    fn worn(&self, wide: f64, patch: f64) -> Field {
        let w = self.0.wear.clamp(0., 1.);
        // Nothing rubs an edge that lies in shelter; what is held, dragged or lifted by says so itself (`mark:use`).
        let reached = Field::Ao(0.05).step(0.42, 0.90) * 0.75 + Field::Num(0.25);
        let edge = (Field::Edge(wide * (0.8 + 1.1 * w)).max(Field::mark("edge") * 0.9) * reached).max(Field::mark("use") * 0.95);
        let touched = self.cloud(0.10, 0.52, 0.2, 73).step(0.34, 0.62) * 0.5 + Field::Num(0.55);
        (edge * touched + (self.cloud(patch, 0.70, 0.3, 71) + Field::Num(-0.5)) * 1.2).step(0.74 - 0.52 * w, 1.30 - 0.52 * w) * (w * 3.).min(1.)
    }

    /// Where a hand, a strap or the next thing in a crate can get at an edge: 1 on the outer corners of the whole thing, next to nothing in a
    /// recess or on a ring that lies low on a panel.
    fn proud(&self) -> Field {
        (Field::Proud(0.020).step(0.10, 0.75) * 0.88 + Field::Num(0.12)).max(Field::mark("use")).max(Field::mark("edge") * 0.9)
    }

    /// Which lengths of an edge are touched: half of them at the usual wear, each a hand long and running out by degrees, and the rest as they were made.
    fn lengths(&self, k: u32) -> Field {
        let w = self.0.wear.clamp(0., 1.);
        self.cloud(0.095, 0.48, 0.3, k).step(0.50 - 0.22 * w, 0.82 - 0.22 * w).max(Field::mark("use").step(0.3, 0.8))
    }

    /// Bright along the very edge where something slides over it: a hair wide with a sharp side, and nowhere else. 0 at wear 0.
    fn rubbed(&self, wide: f64, k: u32) -> Field {
        let w = self.0.wear.clamp(0., 1.);
        let on = self.proud() * (self.lengths(k) * 0.80 + Field::Num(0.20));
        // Broader here and to nothing there, as a hand slides: a line of one width with blunt ends is a stripe of paint.
        let slides = (self.cloud(0.022, 0.55, 0.3, k + 2) + Field::Num(-0.5)) * 0.75;
        (Field::Rim(wide * (0.5 + 1.1 * w)) * on * 1.05 + slides * Field::Rim(wide * (0.5 + 1.1 * w)).step(0., 0.3) + (self.cloud(0.0045, 0.66, 0.2, k + 1) + Field::Num(-0.5)) * 0.45).step(0.46 - 0.22 * w, 0.54 - 0.22 * w) * (w * 4.).min(1.)
    }

    /// Where nothing rubs and no rain falls: corners, shade, pits and tool marks, 0 to 1.
    fn hidden(&self, reach: f64) -> Field {
        let shape = (Field::Ao(reach).turned().step(0.1, 0.75) * 0.9).max(Field::Cavity(reach * 0.35) * 0.9).max(Field::mark("low") * 0.85) + Field::Sunk { wide: reach * 0.12, by: reach * 0.012 } * 0.35;
        (shape + (self.cloud(reach * 0.6, 0.66, 0.4, 72) + Field::Num(-0.5)) * 0.9).step(0.12, 0.85) * self.0.dirt.clamp(0., 1.)
    }

    /// Patches of a middling size, ragged to the last pixel: about `share` of the surface.
    fn patches(&self, size: f64, share: f64, k: u32) -> Field {
        // The place on the bell where so much of it is over.
        let cut = 0.5 + 0.16 * (0.5 - share).signum() * (-2. * share.clamp(1e-3, 1.).min(1. - share.min(0.999)).ln()).sqrt() * 0.8;
        (self.cloud(size, 0.68, 0.2, k) + (self.cloud(size * 0.09, 0.74, 0., k + 1) + Field::Num(-0.5)) * 0.55).step(cut - 0.09, cut + 0.17)
    }

    /// A coat with a fine tile of its own ([`super::grain`]): what is under it no longer shows its.
    fn on(&self, tile: &str, l: Layer) -> Layer {
        Layer { grain: super::grain::number(tile).map(|n| (n, self.0.scale.clamp(0.25, 4.))), ..l }
    }

    /// What a fine tile draws where there is one: painted only with `grain=False`.
    fn fine(&self, p: Pattern) -> Field {
        Field::Noise(Pattern { fine: true, ..p })
    }

    fn rough(&self, own: f64) -> f64 {
        self.0.rough.unwrap_or(own)
    }

    /// What the years do to any stone, brick, plaster or fired clay whose own colour is `c`.
    fn aged(&self, c: Rgb, moss: f64) -> Vec<Layer> {
        stone::aged(self, c, moss)
    }
}

impl Of<'_> {
    /// Water, soaked in and standing on it.
    fn wet(&self, soaks: f64) -> Vec<Layer> { wet::wet(self, soaks) }
}

/// How much water a stuff takes in: 0 for metal and glaze, 1 for earth.
fn soaks(name: &str) -> f64 {
    match name {
        "steel" | "iron" | "brass" | "bronze" | "copper" | "gold" | "mail" | "porcelain" | "ceramic" | "lacquer" | "plastic" | "crystal" | "wax" => 0.,
        "paint" | "rubber" | "leaf" | "skin" | "hair" | "marble" => 0.25,
        "leather" | "granite" | "slate" | "bone" | "rust" => 0.7,
        _ => 1.,
    }
}

/// Water gathers below what hangs over and runs off what faces up.
fn up_down() -> Field {
    Field::Facing([0., 0., 1.]).step(0.5, -0.8) * 0.12
}

fn one(c: Rgb) -> Option<Paint> {
    Some(Paint::One(c))
}

/// Metal thread woven into a braid: over all of a thing, or a line of it sewn on a little in from each of its edges.
pub fn lace(c: Rgb, all: bool) -> Vec<Layer> {
    use super::sewn::{Is, Kind as Side};
    let off = |k| Field::Sewn { kind: k, is: Is::Off };
    let line = |k| off(k).step(0.0032, 0.0044) * off(k).step(0.0138, 0.0126);
    let mask = if all { Field::Num(1.) } else { line(Side::Hem).max(line(Side::Edge)) };
    // Threads side by side, slanting over one another.
    let rib = Field::noise(Kind::Weave, 0.0021, 41);
    let (worn, dull) = (Field::noise(Kind::Fbm, 0.02, 42), Field::noise(Kind::Fbm, 0.006, 43));
    vec![
        Layer { color: Some(Paint::Ramp(rib.clone() * 0.7 + dull.clone() * 0.3, vec![shade(c, 0.34, 0.), shade(c, 0.8, 0.), shade(c, 1.12, 0.05)])), rough: Some(dull * 0.2 + Field::Num(0.34)), metal: Some(Field::Num(0.85)), height: Some(rib * 3.5e-4 + Field::Num(4e-4)), mask: Some(mask.clone()), ..Default::default() },
        // Tarnished here and there, and the silk under it showing.
        Layer { color: one(shade(c, 0.42, 0.2)), rough: Some(Field::Num(0.7)), metal: Some(Field::Num(0.4)), mask: Some(worn.step(0.52, 0.80) * 0.6 * mask), ..Default::default() },
    ]
}

/// A coat of one colour under a mask.
fn coat(color: Rgb, rough: f64, metal: f64, mask: Field) -> Layer {
    Layer { color: one(color), rough: Some(Field::Num(rough)), metal: Some(Field::Num(metal)), mask: Some(mask), ..Default::default() }
}

fn stain(color: Rgb, mask: Field) -> Layer {
    Layer { color: one(color), mask: Some(mask), multiply: true, ..Default::default() }
}

/// Fields added up round their middles: each `(field, how much)` moves the sum off .5.
fn sum(of: Vec<(Field, f64)>) -> Field {
    let mid: f64 = of.iter().map(|x| x.1 * 0.5).sum();
    Field::Op { how: super::field::How::Add, of: std::iter::once(Field::Num(0.5 - mid)).chain(of.into_iter().map(|(f, k)| f * k)).collect() }
}

/// Dark flecks and light ones of one lot of grains.
fn flecks(grit: Field, dark: Rgb, light: Rgb, by: f64) -> [Layer; 2] {
    [
        Layer { color: one(dark), mask: Some(grit.clone().step(0.42, 0.18) * by), ..Default::default() },
        Layer { color: one(light), mask: Some(grit.step(0.58, 0.85) * by), ..Default::default() },
    ]
}

/// The six stones: each its own body, then the same years over all.
fn stone(o: &Of, kind: &str) -> Vec<Layer> {
    let l = o.0;
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    match kind {
        "sandstone" => stone::sandstone(o),
        "granite" => stone::granite(o),
        "marble" => {
            let c = own("#c9c4b9");
            let r = o.rough(0.24);
            // Sheets of grey that were folded in while the stone was soft: broad ones with a soft edge that lie
            // deep, lines in the middle of them, thinner ones that leave them, and hairs.
            let veins = |size: f64, warp: f64, k| Field::Noise(Pattern { octaves: 0, rough: 0.47, warp, stretch: [2.4, 1.5, 1.], ..o.pattern(Kind::Veins, size, k) });
            let (big, some, hair) = (veins(0.13, 0.42, 342), veins(0.065, 0.45, 344), veins(0.028, 0.5, 346));
            let near = big.clone().step(0.35, 0.85);
            // The long ones: where a folded sheet comes to the surface it draws a line that goes on right across, thin here and wide there,
            // with a grey bank beside it.
            let fold = |size: f64, k| o.long(size, [2.6, 1.4, 1.], 0.52, 0.55, k);
            let (sheet, leaf) = (fold(0.21, 354), fold(0.085, 355));
            let line = |f: &Field, w: f64| f.clone().curve(&[[0.5 - w, 0.], [0.5 - w * 0.25, 1.], [0.5 + w * 0.1, 1.], [0.5 + w * 0.5, 0.]]);
            // Some lengths of a vein are dark and others are lost in the stone.
            let there = o.cloud(0.11, 0.6, 0.3, 347).step(0.32, 0.66);
            let mut v = vec![
                o.on("marble", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.6, 0.9, 341), 0.55), (o.cloud(0.018, 0.7, 0.2, 348), 0.30)]), vec![shade(c, 0.62, 0.3), shade(c, 0.86, 0.12), c, shade(c, 1.09, 0.), shade(c, 1.16, 0.)])), rough: Some(between(o.cloud(0.06, 0.65, 0., 349), r - 0.06, r + 0.09)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.05, 0.5, 0., 350) * 1e-4), ..Default::default() }),
                // Light comes back out of it warmer where it is thin.
                Layer { color: one(to(shade(c, 1.05, 0.), h("#f0d9bb"), 0.5)), mask: Some(Field::Thin(0.03).step(0.1, 0.9) * 0.4), ..Default::default() },
                Layer { color: one(to(shade(c, 0.46, 0.6), h("#6a7077"), 0.4)), mask: Some((big.clone().step(0.45, 1.05) * (there.clone() * 0.3 + Field::Num(0.1))).max(line(&sheet, 0.075) * (there.clone() * 0.45 + Field::Num(0.12)))), ..Default::default() },
                Layer { color: one(to(c, h("#a8895c"), 0.55)), mask: Some(big.clone().step(0.45, 0.85) * o.cloud(0.07, 0.6, 0.4, 351).step(0.58, 0.82) * 0.35), ..Default::default() },
                Layer { color: one(to(shade(c, 0.24, 0.6), h("#4b4f55"), 0.5)), mask: Some(line(&sheet, 0.015) * (there.clone() * 0.6 + Field::Num(0.25))), ..Default::default() },
                Layer { color: one(to(shade(c, 0.36, 0.5), h("#5c5e61"), 0.4)), mask: Some((some.step(0.84, 0.98) * near.clone() * 0.5).max(line(&leaf, 0.013) * 0.75) * (there * 0.85 + Field::Num(0.1))), ..Default::default() },
                Layer { color: one(h("#76695a")), rough: Some(Field::Num(r + 0.08)), height: Some(Field::Num(-3e-5)), mask: Some(hair.step(0.90, 0.99) * (near * 0.8 + Field::Num(0.15)) * 0.5), ..Default::default() },
                Layer { rough: Some(Field::Num(r + 0.22)), height: Some(Field::Num(-1e-5)), mask: Some(o.scratches(0.03, 0.0003, 0.55 * l.wear, 352) * 0.6), ..Default::default() },
                // Feet and hands take the polish off.
                dull_in(r + 0.3, o.patches(0.2, 0.3 * l.wear, 353) * 0.6),
            ];
            let aged = Of(&Look { age: l.age * 0.45, dirt: l.dirt * 0.8, ..l.clone() }).aged(c, l.moss.unwrap_or(0.));
            v.extend(aged);
            v
        }
        "slate" => {
            let c = own("#4d4e4d");
            // It splits in sheets: flat ground, then a step down to the next.
            let sheet = o.long(0.16, [1.6, 1., 1.], 0.5, 0.35, 361);
            let steps = Field::Op { how: super::field::How::Add, of: [0.36, 0.46, 0.55, 0.66].map(|x| sheet.clone().step(x, x + 0.012)).to_vec() };
            let grain = o.long(0.011, [3., 1., 1.], 0.56, 0.2, 362);
            let mut v = vec![
                o.on("slate", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.22, 0.6, 0.5, 363), 0.7), (grain.clone(), 0.6), (steps.clone() * 0.25, 0.5)]), vec![shade(c, 0.5, 0.), shade(c, 0.78, 0.), c, shade(c, 1.3, 0.1), shade(c, 1.7, 0.3)])), rough: Some(between(grain.clone(), o.rough(0.66) - 0.14, o.rough(0.66) + 0.14)), metal: Some(Field::Num(0.)), height: Some(steps.clone() * 7e-4 + grain.clone() * 4.5e-4), ..Default::default() }),
                // Iron in it, coming out as rust.
                stain(h("#9c7b5e"), (o.cloud(0.14, 0.66, 0.2, 364) + (o.cloud(0.007, 0.76, 0., 365) + Field::Num(-0.5)) * 0.7 + (grain.clone() + Field::Num(-0.5)) * 0.3).step(0.70, 0.95) * (0.25 + 0.6 * l.age)),
                Layer { color: one(shade(c, 2., 0.3)), mask: Some(o.vein(0.24, 0.45, 0.6, 366).step(0.975, 1.) * o.cloud(0.2, 0.5, 0., 367).step(0.52, 0.66) * 0.75), ..Default::default() },
                Layer { color: one(shade(c, 1.9, 0.2)), mask: Some(Field::Raised { wide: 0.006, by: 4e-4 } * o.cloud(0.03, 0.65, 0., 368).step(0.4, 0.7) * (0.5 * l.wear)), ..Default::default() },
            ];
            v.extend(o.aged(c, l.moss.unwrap_or(0.06)));
            v
        }
        "concrete" => {
            let c = own("#918d85");
            let sand = o.cloud(0.0026, 0.78, 0., 381);
            let bubbles = o.holes(0.0045, 0.30, 396).max(Field::Noise(Pattern { share: 0.10, warp: 0.3, ..o.pattern(Kind::Spots, 0.010, 382) })).step(0.35, 0.75) * o.cloud(0.25, 0.5, 0.2, 383).step(0.40, 0.62);
            let cracks = o.vein(0.7, 0.55, 0.3, 384).step(0.988, 0.998) * o.cloud(0.45, 0.5, 0.2, 385).step(0.58, 0.64);
            let mut v = vec![
                o.on("concrete", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.55, 0.58, 0.6, 386), 0.75), (o.cloud(0.06, 0.72, 0.4, 387), 0.55), (sand.clone(), 0.35)]), vec![shade(c, 0.55, 0.), shade(c, 0.82, 0.), c, shade(c, 1.2, 0.), shade(c, 1.45, 0.1)])), rough: Some(between(o.cloud(0.08, 0.68, 0.3, 388), o.rough(0.84) - 0.14, o.rough(0.84) + 0.1)), metal: Some(Field::Num(0.)), height: Some(sand * 2.6e-4 + o.cloud(0.07, 0.62, 0., 389) * 9e-4), ..Default::default() }),
            ];
            v.extend(flecks(o.grit(0.007, 0.35, 390), shade(c, 0.35, 0.), shade(c, 1.7, 0.1), 0.42));
            v.push(Layer { color: one(shade(c, 0.35, 0.)), height: Some(Field::Num(-9e-4)), mask: Some(bubbles * 0.85), ..Default::default() });
            // The skin of cement rubbed off its stones.
            v.push(o.on("limestone", Layer { color: Some(Paint::Ramp(o.n(Kind::Crystals, 0.009, 391), vec![shade(c, 0.55, 0.), shade(c, 1.3, 0.1), to(c, h("#8a7560"), 0.5)])), rough: Some(Field::Num(0.92)), height: Some(o.cloud(0.007, 0.7, 0., 392) * 1.6e-3 + Field::Num(-1.4e-3)), mask: Some((o.worn(0.02, 0.05).max(Field::mark("broken")) + o.patches(0.18, 0.05 * l.wear, 393) * 0.7) * 0.85), ..Default::default() }));
            v.push(Layer { color: one(shade(c, 0.22, 0.)), height: Some(Field::Num(-1.6e-3)), mask: Some(cracks * (0.4 + 0.6 * l.age)), ..Default::default() });
            // Lime that water brought out.
            v.push(Layer { color: one(to(shade(c, 1.6, 0.4), h("#dcd9d0"), 0.4)), mask: Some(o.long(0.09, [1., 1., 3.5], 0.62, 0.4, 395).step(0.68, 0.9) * (0.7 * l.age)), ..Default::default() });
            v.extend(o.aged(c, l.moss.unwrap_or(0.)));
            v
        }
        _ => stone::limestone(o),
    }
}

fn dull_in(rough: f64, mask: Field) -> Layer {
    Layer { rough: Some(Field::Num(rough)), mask: Some(mask), ..Default::default() }
}

/// Copper's own rust: first a brown that is nearly black, and in the middle of that a dry green dust,
/// both lying where water sits, in the corners and under edges, and rubbed off what stands out.
fn verdigris(o: &Of, by: f64) -> Vec<Layer> {
    if by <= 0. {
        return Vec::new();
    }
    let cut = 1.0 - 0.46 * by;
    // A little of it is only where water stands: joints, corners, round studs. On an open face it needs years.
    let shy = (1.15 - by).clamp(0., 1.);
    let joint = Field::Cavity(0.012) * 0.5 + Field::mark("low") * 0.34 + Field::Ao(0.05).turned().step(0.06, 0.7) * 0.45;
    let wet = joint.clone().most(0.7) + Field::Num(-0.24 * shy) + Field::Facing([0., 0., 1.]).step(0., 1.) * 0.06 + Field::Edge(0.006) * (-0.5 * o.0.wear);
    let place = o.cloud(0.08, 0.68, 0.2, 21) * 1.1 + Field::Num(-0.05) + wet + (o.cloud(0.0045, 0.74, 0., 24) + Field::Num(-0.5)) * 0.6;
    // What the rain washed out of the joints, dried in runs below them.
    let runs = Field::Noise(Pattern { octaves: 3, rough: 0.6, stretch: [1., 1., 9.], ..o.pattern(Kind::Fbm, 0.016, 26) }).step(0.46, 0.72) * (Field::Cavity(0.035) * 0.8 + Field::Ao(0.10).turned() * 0.7 + o.cloud(0.16, 0.5, 0.3, 27).step(0.55, 0.8) * 0.4).most(1.) * Field::Facing([0., 0., 1.]).step(0.9, 0.5);
    let dust = sum(vec![(o.cloud(0.0035, 0.74, 0., 22), 1.0), (o.cloud(0.03, 0.6, 0.3, 25), 0.5), (place.clone().step(cut, cut + 0.4), 0.35)]);
    vec![
        Layer { color: one(h("#5d4a38")), rough: Some(Field::Num(0.62)), metal: Some(Field::Num(0.6)), mask: Some(place.clone().step(cut - 0.40, cut + 0.02) * 0.85), multiply: true, ..Default::default() },
        Layer { color: one(h("#5f6d5e")), rough: Some(Field::Num(0.78)), metal: Some(Field::Num(0.25)), mask: Some(runs * (0.75 * by).min(0.6)), ..Default::default() },
        o.on("verdigris", Layer { color: Some(Paint::Ramp(dust, vec![h("#2b2f28"), h("#454d42"), h("#5e685b"), h("#778171"), h("#969d89")])), rough: Some(Field::Num(0.9)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.003, 0.7, 0., 23) * 1.6e-4), mask: Some(place.step(cut, cut + 0.07) * 0.92), ..Default::default() }),
    ]
}

/// The kind asked for, of those a material has.
fn kind_of<'a>(o: &'a Of, name: &str) -> Option<&'a str> {
    o.0.kind.as_deref().filter(|k| KINDS.iter().any(|(n, all)| *n == name && all.contains(k)))
}

/// The years alone, for a material of the recipe's own: [`Of::aged`] over whatever `color` is.
pub fn years(l: &Look) -> Vec<Layer> {
    let mut v = Of(l).aged(l.color.unwrap_or_else(|| h("#8b8780")), l.moss.unwrap_or(0.));
    if l.damp > 0. { v.extend(Of(l).wet(0.8)) }
    v
}

/// What a fire that went off in a thing does to it: its paint is gone but for scabs, its metal black, scaled and red with heat's own rust.
pub fn burnt(seed: u32) -> Vec<Layer> {
    let l = Look { seed, ..Look::default() };
    let o = Of(&l);
    let soot = sum(vec![(o.cloud(0.16, 0.6, 0.5, 901), 0.7), (o.cloud(0.018, 0.7, 0.2, 902), 0.4)]);
    vec![
        coat(h("#17120f"), 0.9, 0.2, soot.clone().step(0.30, 0.42)),
        coat(h("#4a2413"), 0.95, 0.1, o.cloud(0.07, 0.65, 0.4, 903).step(0.60, 0.74) * 0.7),
        Layer { height: Some(o.cloud(0.02, 0.7, 0.3, 904) * 6e-4), ..coat(h("#060505"), 0.96, 0., soot.step(0.42, 0.66) * 0.95) },
        coat(h("#8d8780"), 0.98, 0., o.cloud(0.04, 0.7, 0.3, 905).step(0.72, 0.85) * 0.25),
    ]
}

/// The coats of a material by its name.
pub fn made(name: &str, l: &Look) -> Option<Mat> {
    // A tree's name is its wood.
    if ["oak", "pine", "walnut", "ash", "mahogany"].contains(&name) { return made("wood", &Look { kind: Some(name.into()), ..l.clone() }) }
    if let Some(layers) = super::nature::layers(name, l) { return Some(Mat { layers }) }
    let o = Of(l);
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    if let Some(mut layers) = more::made(name, &o) {
        if matches!(name, "glass" | "lava") { layers[0].like = Some(name.into()) }
        if l.damp > 0. && name != "glass" { layers.extend(o.wet(0.8)) }
        return Some(Mat { layers });
    }
    let mut layers = match name {
        "flesh" | "fang" | "horn" | "eyeball" => crate::rig::graft::paint::coats(name, l.color, l.rough, dirt, l.seed)?,
        "steel" => steel(&o, kind_of(&o, "steel").unwrap_or("polished")),
        // Riveted rings, four through each: the fine tile has them one by one, the picture only how they lie.
        "mail" => {
            let c = own("#85837f");
            let r = o.rough(0.34);
            let rows = o.fine(Pattern { stretch: [1., 0.8, 1.], ..Pattern::new(Kind::Knit, 0.0072 * l.scale) });
            vec![
                o.on("mail", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.12, 0.62, 0.3, 2), 0.6), (o.cloud(0.012, 0.7, 0., 8), 0.4)]), vec![shade(c, 0.52, 0.), shade(c, 0.80, 0.), c, shade(c, 1.18, 0.)])), rough: Some(sum(vec![(o.cloud(0.09, 0.6, 0.3, 3), 0.22)]) + Field::Num(r - 0.11)), metal: Some(Field::Num(1.)), height: Some(rows.clone() * 7e-4 + o.cloud(0.06, 0.5, 0.3, 9) * 9e-4), ..Default::default() }),
                stain([0.18, 0.18, 0.18], rows.step(0.5, 0.1) * 0.8),
                // Oil and old rust where nothing rubs them off, bright where it hangs and slides.
                Layer { color: one(h("#4a3222")), rough: Some(Field::Num(r + 0.3)), metal: Some(Field::Num(0.55)), mask: Some((o.cloud(0.05, 0.66, 0.5, 11) + Field::Cavity(0.02) * 0.4).step(0.74 - 0.3 * l.rust.unwrap_or(0.4 * age), 1.02 - 0.3 * l.rust.unwrap_or(0.4 * age)) * 0.6), ..Default::default() },
                Layer { color: one(shade(c, 1.35, 0.)), rough: Some(Field::Num((r - 0.08).max(0.18))), mask: Some(o.worn(0.012, 0.03) * 0.7), ..Default::default() },
                Layer { color: one(h("#1f1a15")), rough: Some(Field::Num(0.8)), metal: Some(Field::Num(0.3)), mask: Some(o.hidden(0.03) * 0.7), ..Default::default() },
                // The rings that hang along its edge are rings already.
                o.on("polished", Layer { color: one(shade(c, 1.05, 0.)), rough: Some(o.cloud(0.012, 0.7, 0., 9) * 0.2 + Field::Num(r - 0.14)), metal: Some(Field::Num(1.)), mask: Some(Field::mark("edge").step(0.4, 0.6)), fill: 1., ..Default::default() }),
            ]
        }
        "brass" => { let mut v = metal(&o, &Kept { tile: "polished", color: own("#dcbf7e"), rough: 0.32, skin: h("#6e5026"), by: 1., beaten: 0., pits: 0.4 }); v.extend(verdigris(&o, l.rust.unwrap_or(0.18 * age))); v }
        "bronze" => { let mut v = metal(&o, &Kept { tile: "cast", color: own("#a37f5a"), rough: 0.38, skin: h("#574230"), by: 1.3, beaten: 0., pits: 0.4 }); v.extend(verdigris(&o, l.rust.unwrap_or(0.7 * age))); v }
        "gold" => {
            let c = own("#ffd68a");
            let mut v = metal(&o, &Kept { tile: "polished", color: c, rough: 0.24, skin: h("#a87c36"), by: 0.4, beaten: 0., pits: 0. });
            // It never tarnishes; the copper in it does, and blooms red in broad soft places.
            v.insert(1, Layer { color: one(to(c, h("#b06a2c"), 0.45)), mask: Some(o.cloud(0.07, 0.62, 0.4, 19).step(0.40, 0.80) * (0.2 + 0.6 * age)), ..Default::default() });
            v
        }
        "copper" => { let mut v = metal(&o, &Kept { tile: "polished", color: own("#e3a688"), rough: 0.32, skin: h("#6a3524"), by: 1.15, beaten: 0., pits: 0.3 }); v.extend(verdigris(&o, l.rust.unwrap_or(0.45 * age))); v }
        "iron" => {
            let c = own("#6c6a68");
            // Under the hammer: shallow flats that run into each other.
            let hammered = Field::Noise(Pattern { warp: 0.3, ..o.pattern(Kind::Cells, 0.017, 40) });
            let scale = o.cloud(0.028, 0.68, 0.5, 41);
            let r = o.rough(0.55);
            let mut v = vec![
                o.on("forged", Layer {
                    color: Some(Paint::Ramp(sum(vec![(scale.clone(), 0.5), (o.cloud(0.004, 0.74, 0., 42), 0.5), (o.cloud(0.18, 0.5, 0.3, 46), 0.4)]), vec![shade(c, 0.55, 0.), shade(c, 0.70, 0.), shade(c, 0.80, 0.), shade(c, 0.92, 0.03), shade(c, 1.08, 0.05)])),
                    rough: Some(sum(vec![(scale.clone(), -0.24), (o.cloud(0.006, 0.72, 0., 43), 0.22)]) + Field::Num(r - 0.5)),
                    metal: Some(Field::Num(1.)),
                    height: Some(hammered.pow(2.) * 5.5e-4 + o.cloud(0.0045, 0.72, 0., 44) * 1.6e-4 + scale.clone().step(0.5, 0.56) * 6e-5),
                    ..Default::default()
                }),
                // Black scale from the fire that has not come off yet.
                Layer { color: one(h("#333235")), rough: Some(Field::Num(r - 0.08)), metal: Some(Field::Num(0.7)), mask: Some(o.cloud(0.06, 0.70, 0.3, 47).step(0.48, 0.80) * 0.55), ..Default::default() },
                // Handled: the high places polished.
                o.on("polished", coat(shade(c, 1.35, 0.), r - 0.17, 1., (Field::Raised { wide: 0.009, by: 1.6e-4 } * o.cloud(0.02, 0.62, 0.2, 45).step(0.3, 0.6)) * (0.75 * wear))),
            ];
            v.extend(rust(&o, l.rust.unwrap_or(0.28 * age + 0.1)));
            v.push(o.on("polished", coat(to(shade(c, 1.5, 0.), h("#9b9894"), 0.35), 0.36, 1., (o.rubbed(0.0018, 51) * 0.9).max(Field::mark("use").step(0.3, 0.9) * (0.7 * wear)))));
            v.push(o.on("dirt", coat(h("#17130f"), 0.88, 0.1, o.hidden(0.025) * 0.85)));
            v
        }
        // Nothing but rust: a thing left in the rain for years.
        "rust" => {
            let mut v = vec![o.on("rust", Layer { color: one(h("#2a1a13")), rough: Some(Field::Num(0.9)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.03, 0.6, 0.2, 48) * 4e-4), ..Default::default() })];
            v.extend(rust(&o, 1.4));
            // It comes off in flakes.
            v.push(o.on("rust", Layer { color: Some(Paint::Ramp(o.cloud(0.006, 0.72, 0., 49), vec![h("#2e1a14"), h("#4a2a1d"), h("#6b3f29")])), rough: Some(Field::Num(0.92)), metal: Some(Field::Num(0.)), height: Some(Field::Num(4.5e-4)), mask: Some(o.patches(0.05, 0.35, 50) * 0.8), ..Default::default() }));
            v.push(stain(h("#c98a55"), o.long(0.03, [1., 1., 7.], 0.6, 0.2, 58).step(0.6, 0.85) * 0.6));
            v.push(o.on("dirt", coat(h("#17100c"), 0.95, 0., o.hidden(0.03) * 0.8)));
            v
        }
        "paint" => {
            let c = own("#5b6b4a");
            let grown = matches!(l.under.as_str(), "wood" | "oak" | "pine" | "walnut" | "ash" | "mahogany" | "weathered" | "planks");
            // Knocked bare not long ago: what is under it shines.
            let mut v = made(if l.under == "paint" { "steel" } else { &l.under }, &if grown {
                // Wood that lost its paint is dry and grey, never varnished.
                Look { kind: None, color: Some(h("#86796a")), wear: 0.1, dirt: 0.35 + 0.3 * dirt, age: 0.38 + 0.3 * age, rough: Some(0.90), ..l.clone() }
            } else { Look { kind: None, color: None, wear: 0.4, dirt: 0.1, age: l.age.min(0.25), rough: Some(0.27), ..l.clone() } })?.layers;
            // Gone at the edges and in chips with torn rims; its primer looks out all round them.
            let cut = 0.92 - 0.55 * wear;
            // Off wood it comes in flakes and splits along the grain, off anything else in chips as broad as long.
            let rag = if grown { (o.laid(0.0075, 9., 0.70, 0.12, 51) + Field::Num(-0.5)) * 1.7 } else { (o.cloud(0.02, 0.68, 0.4, 51) + Field::Num(-0.5)) * 1.3 };
            // In the open a chip is small, one of a swarm where something struck; the broad ones begin at an edge.
            let struck = o.cloud(0.10, 0.55, 0.3, 53).step(0.66 - 0.2 * wear, 0.76 - 0.2 * wear);
            let near = (Field::Edge(0.035) * (o.proud() * 0.6 + Field::Num(0.4)) * (o.lengths(62) * 1.1 + Field::Num(0.5)) + Field::mark("use") * 0.7).most(1.);
            let chips = if grown {
                (o.laid(0.013, 5., 0.62, 0.25, 52).step(0.52, 0.80) + (o.laid(0.0024, 12., 0.7, 0., 69) + Field::Num(-0.5)) * 0.9) * (struck * 0.62 + near * 0.80).most(1.)
            } else {
                // Where it was struck: a few specks and a chip as large as a lentil, however large the thing is.
                let torn = (o.cloud(0.0040, 0.70, 0., 69) + Field::Num(-0.5)) * 0.9;
                (o.holes(0.0048, 0.22, 52) + torn).step(0.35, 0.90) * struck * (o.proud() * 0.4 + Field::Num(0.6))
            };
            // The coat goes first along the very edge, in a broken line a hair wide.
            let line = Field::Rim(0.0012 + 0.0024 * wear) * 0.9 + rag.clone() * 0.8 + Field::Num(0.02);
            let gone = if grown { (Field::Edge(0.005 + 0.008 * wear).max(Field::mark("edge") * 0.9) * (o.proud() * 0.5 + Field::Num(0.5)) * (o.lengths(62) * 0.6 + Field::Num(0.55)) + rag + Field::Num(0.02)).max(line).max(chips * (cut + 0.12)) } else {
                // Off sprayed metal it breaks away from the outer edges in bites a few millimetres deep, along those lengths of them that are knocked;
                // the others lose a line no wider than a hair, where they stand out at all. A rim that lies low on a panel keeps its paint.
                let bitten = (o.cloud(0.0065, 0.66, 0.35, 51) + Field::Num(-0.5)) * 1.5 + (o.cloud(0.0014, 0.7, 0., 61) + Field::Num(-0.5)) * 0.35;
                // A corner that is rounded over has no line of its own: there it is the round itself that is hit.
                let bites = Field::Rim(0.0036).max(Field::Edge(0.010) * 0.95) * o.proud() * o.lengths(62) * 1.05 + bitten.clone() * Field::Rim(0.0036).max(Field::Edge(0.010)).step(0., 0.5);
                let hair = Field::Rim(0.0008 + 0.0010 * wear) * o.proud() * 1.1 + bitten.clone() * 0.45;
                // Under a hand it goes thin first, over a palm's breadth.
                let palm = Field::mark("use") * (0.45 + 0.35 * wear) + bitten * 0.35;
                bites.max(hair).max(palm).max(chips * (cut + 0.12))
            }.max(Field::mark("broken") * 1.2);
            let r = o.rough(0.42);
            // Bare for long, it is dull and brown in its middle, and bright where it went last.
            if matches!(l.under.as_str(), "paint" | "steel" | "iron") {
                v.push(Layer { color: Some(Paint::Ramp(o.cloud(0.004, 0.74, 0., 78), vec![h("#2b1c15"), h("#4a2f21"), h("#6d4830")])), rough: Some(Field::Num(0.82)), metal: Some(Field::Num(0.15)), mask: Some((o.cloud(0.016, 0.70, 0.3, 77) + gone.clone().step(cut + 0.02, cut + 0.35) * 0.22).step(0.70 - 0.30 * age, 0.86 - 0.30 * age) * 0.85), ..Default::default() });
            }
            // Red lead on what rusts.
            let rusts = matches!(l.under.as_str(), "paint" | "steel" | "iron" | "rust");
            v.push(o.on("plaster", Layer { color: one(if rusts { to(shade(c, 0.7, 0.4), h("#6b4236"), 0.82) } else { to(shade(c, 0.9, 0.7), h("#8b7f74"), 0.6) }), rough: Some(Field::Num(0.8)), metal: Some(Field::Num(0.)), height: Some(Field::Num(6e-5)), mask: Some(if grown { (gone.clone() + o.cloud(0.022, 0.62, 0.3, 74).step(0.40, 0.78) * -0.30).step(cut + 0.030, cut + 0.005) } else { (gone.clone() + o.cloud(0.016, 0.62, 0.3, 74).step(0.44, 0.58) * -0.35).step(cut + 0.075 + 0.06 * wear, cut + 0.060 + 0.06 * wear) }), fill: 0.6, ..Default::default() }));
            // Metal and plastic are sprayed; wood and walls get a brush, whose hairs show.
            let sprayed = matches!(l.under.as_str(), "paint" | "steel" | "iron" | "rust" | "brass" | "bronze" | "copper" | "gold" | "plastic");
            v.push(o.on(if sprayed { "sprayed" } else { "paint" }, Layer {
                color: Some(Paint::Ramp(sum(if grown { vec![(o.cloud(0.28, 0.6, 0.15, 54), 0.6), (o.drawn(0.0032, 26., 0.72, 0.05, 59), 0.40)] } else { vec![(o.cloud(0.28, 0.6, 0.15, 54), 0.7), (o.cloud(0.02, 0.68, 0.2, 59), 0.35)] }), if grown { vec![shade(c, 0.60, 0.05), shade(c, 0.88, 0.02), c, shade(c, 1.10, 0.05), shade(c, 1.24, 0.12)] } else { vec![shade(c, 0.86, 0.03), shade(c, 0.95, 0.01), c, shade(c, 1.05, 0.03), shade(c, 1.12, 0.08)] })),
                rough: Some(sum(vec![(o.cloud(0.05, 0.65, 0.4, 55), 0.26), (o.cloud(0.004, 0.6, 0., 60), 0.10)]) + Field::Num(r - 0.5)),
                metal: Some(Field::Num(0.)),
                height: Some(if grown { Field::Num(1.3e-4) + o.drawn(0.0032, 26., 0.72, 0.05, 59) * 7e-5 } else { Field::Num(1.6e-4) } + o.n(Kind::Smooth, 0.0022, 56) * 9e-6 + o.n(Kind::Smooth, 0.03, 65) * 5e-5),
                mask: Some(gone.clone().step(cut, cut - 0.02)),
                fill: 0.9,
                ..Default::default()
            }));
            // Wood moves under it, and it splits along the grain.
            if grown {
                let split = o.drawn(0.0062, 22., 0.55, 0.06, 79).curve(&[[0.478, 0.], [0.496, 1.], [0.504, 1.], [0.522, 0.]]) * o.laid(0.05, 5., 0.5, 0., 80).step(0.60 - 0.22 * age, 0.72 - 0.22 * age);
                v.push(Layer { color: one(to(shade(c, 0.16, 0.4), h("#2a2018"), 0.5)), rough: Some(Field::Num(0.85)), height: Some(Field::Num(-2.0e-4)), mask: Some(split * (0.35 + 0.6 * age)), ..Default::default() });
            }
            // Chalked by the sun on top; cracked where it is old.
            v.push(Layer { color: one(to(shade(c, 1.45, 0.45), [0.6; 3], 0.12)), rough: Some(Field::Num(0.78)), mask: Some(Field::Facing([0., 0., 1.]).step(-0.2, 1.) * o.cloud(0.07, 0.72, 0.1, 66).step(0.4, 0.8) * gone.clone().step(cut, cut - 0.05) * (0.45 * age)), ..Default::default() });
            // What runs out of the bare places.
            if matches!(l.under.as_str(), "steel" | "iron" | "rust") {
                v.push(stain(h("#a56a3c"), gone.clone().step(cut - 0.26, cut) * o.cloud(0.02, 0.68, 0.2, 67).step(0.4, 0.75) * (0.75 * age)));
            }
            v.push(Layer { color: one(shade(c, 1.5, 0.35)), rough: Some(Field::Num(0.7)), mask: Some(o.scratches(0.035, 0.0004, 0.6 * wear, 57) * 0.45), ..Default::default() });
            v.push(stain(h("#7d6f5b"), o.long(0.011, [1., 1., 18.], 0.62, 0.08, 68).step(0.52, 0.84) * o.cloud(0.26, 0.5, 0.3, 70).step(0.42, 0.72) * Field::Facing([0., 0., 1.]).step(0.6, 0.1) * (0.75 * dirt)));
            v.push(o.on("dirt", coat(h("#2c2620"), 0.88, 0., o.hidden(0.035) * 0.85)));
            v
        }
        "wood" => wood::wood(&o),
        "leather" => leather::leather(&o),
        "cloth" => cloth::cloth(&o),
        // Cotton woven narrow and thick, for a strap that has to bear.
        "webbing" => cloth::cloth(&Of(&Look { weave: "canvas".into(), color: Some(own("#7d7350")), scale: l.scale * 0.8, ..l.clone() })),
        // Threads too fine to see: what shows is the shine, a little uneven along the warp, and what lies in the folds.
        "silk" | "satin" => {
            let satin = name == "satin";
            let c = own(if satin { "#e9e4da" } else { "#d9d0bf" });
            let r = o.rough(if satin { 0.30 } else { 0.42 });
            let along = |x: f64, z: f64, size: f64, k| Field::Noise(Pattern { octaves: 3, rough: 0.6, stretch: [x, x, z], ..o.pattern(Kind::Fbm, size, k) });
            let warp = along(1., 16., 0.0016, 192);
            let slub = along(1., 26., 0.004, 195);
            let deep = if satin { 1.2e-5 } else { 3.5e-5 };
            let mut v = vec![
                o.on(name, Layer { color: one(c), rough: Some(between(o.cloud(0.06, 0.6, 0.3, 197), r - 0.04, r + 0.05)), metal: Some(Field::Num(0.)), height: Some(warp.clone() * deep + slub.clone() * (deep * 1.5)), ..Default::default() }),
                stain([0.93, 0.93, 0.94], warp.step(0.6, 0.35) * if satin { 0.35 } else { 0.7 }),
                stain([0.88, 0.87, 0.85], slub.step(0.66, 0.5) * if satin { 0.12 } else { 0.45 }),
                stain([0.80, 0.78, 0.74], o.cloud(0.2, 0.6, 0.6, 193).step(0.45, 0.85) * (0.5 * age)),
                stain(h("#a08a68"), o.cloud(0.14, 0.60, 0.4, 198).step(0.80 - 0.25 * dirt, 1.05 - 0.2 * dirt) * (0.6 * dirt)),
                Layer { rough: Some(Field::Num(r + 0.16)), mask: Some(o.worn(0.012, 0.02) * (0.6 * wear)), ..Default::default() },
                stain(h("#8d8474"), o.hidden(0.03) * 0.6),
                // It creases sharp and keeps it.
                Layer { height: Some(Field::Noise(Pattern { octaves: 2, rough: 0.5, warp: 0.5, stretch: [1.8, 1.8, 1.], ..o.pattern(Kind::Ridge, 0.045, 199) }).step(0.62, 1.0) * (Field::mark("bend") * 0.8 + Field::Num(0.2)) * -2.2e-4), ..Default::default() },
            ];
            v.extend(sewn::coats(&Work { thread: shade(c, 1.10, 0.), thick: 0.0006, long: 0.0017, gap: 0.0007, wide: 0.0004, seams: &[0.0018], second: None, pucker: 0.0006, size: 0.006, pale: (shade(c, 1.3, 0.2), 0.2) }, [0.60, 0.60, 0.62]));
            v
        }
        "skin" => skin::skin(&o),
        "stone" => return kind_of(&o, "stone").or(Some("limestone")).map(|k| Mat { layers: stone(&o, k) }),
        "limestone" | "sandstone" | "granite" | "marble" | "slate" | "concrete" => stone(&o, name),
        "plaster" => {
            let c = own("#d6cdbd");
            let lay = o.cloud(0.16, 0.55, 0.3, 421);
            let trowel = o.long(0.05, [3.5, 1., 1.], 0.55, 0.6, 422);
            let cracks = o.vein(0.38, 0.52, 0.35, 423).step(0.985, 0.997) * o.cloud(0.3, 0.5, 0.2, 424).step(0.52, 0.60);
            let mut v = vec![
                o.on("plaster", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.5, 0.6, 0.6, 425), 0.8), (o.cloud(0.035, 0.72, 0.3, 426), 0.42)]), vec![shade(c, 0.66, 0.), shade(c, 0.86, 0.), c, shade(c, 1.1, 0.), shade(c, 1.18, 0.05)])), rough: Some(between(o.cloud(0.06, 0.68, 0.3, 427), o.rough(0.86) - 0.1, o.rough(0.86) + 0.08)), metal: Some(Field::Num(0.)), height: Some(lay * 2.4e-3 + trowel * 8e-4 + o.cloud(0.003, 0.72, 0., 428) * 2e-4), ..Default::default() }),
                // Come away in places: the brown coat under it.
                o.on("concrete", Layer { color: Some(Paint::Ramp(o.cloud(0.02, 0.74, 0., 429), vec![h("#5d4c39"), h("#86705a"), h("#a8937a")])), rough: Some(Field::Num(0.95)), height: Some(o.cloud(0.009, 0.7, 0., 430) * 1.6e-3 + Field::Num(-3e-3)), mask: Some((o.cloud(0.34, 0.62, 0.4, 431) + Field::mark("broken") * 0.5 + Field::Edge(0.02) * (0.25 * wear)).step(0.97 - 0.22 * wear, 0.985 - 0.22 * wear)), fill: 0.8, ..Default::default() }),
                Layer { color: one(shade(c, 0.25, 0.)), height: Some(Field::Num(-1.2e-3)), mask: Some(cracks * (0.3 + 0.6 * age)), ..Default::default() },
            ];
            v.extend(o.aged(c, l.moss.unwrap_or(0.)));
            v
        }
        "brick" => {
            let c = own("#7a4f3d");
            // A row is 7.5 cm with its joint of 9 mm, and all of it grows by `scale`.
            let k = l.scale;
            let wall = |k| Field::Noise(Pattern { stretch: [2.95, 1., 1.], shift: 0.5, seed: l.seed, ..Pattern::new(k, 0.075 * l.scale) });
            // Laid straight and level; then its edges are not quite so, and a corner is gone here and there.
            let gone = (o.cloud(0.022, 0.52, 0.3, 453) + o.worn(0.02, 0.05) * 0.25).step(0.72 - 0.16 * wear, 0.92 - 0.14 * wear);
            let inside = wall(Kind::Bricks) - (o.cloud(0.012, 0.66, 0., 441) + Field::Num(-0.5)) * (0.0034 * k) - gone * (0.009 * k);
            let own_tone = wall(Kind::Brick);
            // Where its side begins, and not half way up it: mortar on the slope would be a pale rim in any light.
            let on = inside.clone().step(0.0031 * k, 0.0039 * k);
            let mut v = vec![
                // Lime and sand, struck a little back, its grains showing.
                o.on("concrete", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.05, 0.70, 0.2, 442), 0.7), (o.cloud(0.0024, 0.76, 0., 455), 0.5)]), vec![h("#5b554a"), h("#7b7468"), h("#958d80"), h("#aca497")])), rough: Some(Field::Num(0.93)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.007, 0.70, 0., 443) * 9e-4 + o.cloud(0.0022, 0.76, 0., 456) * 3e-4), ..Default::default() }),
                // It stands out of its mortar by its whole side, its edge rubbed round: that is brick as well.
                Layer { height: Some(inside.clone().curve(&[[0.0040 * k, 0.], [0.0056 * k, 1.1e-3], [0.0078 * k, 2.1e-3], [0.0118 * k, 2.7e-3]]) + own_tone.clone() * 1.2e-3 + o.cloud(0.03, 0.62, 0.2, 447) * 1.3e-3 + o.cloud(0.004, 0.72, 0., 448) * 3e-4), mask: Some(on.clone()), fill: 1., ..Default::default() },
                o.on("brick", Layer {
                    color: Some(Paint::Ramp(sum(vec![(own_tone.clone(), 0.80), (o.cloud(0.09, 0.6, 0.4, 444), 0.45), (o.cloud(0.006, 0.76, 0., 445), 0.42)]), vec![shade(c, 0.40, 0.15), shade(c, 0.70, 0.), c, to(shade(c, 1.22, 0.05), h("#96683f"), 0.30), to(shade(c, 1.45, 0.15), h("#a58259"), 0.45)])),
                    rough: Some(between(o.cloud(0.02, 0.7, 0., 446), o.rough(0.82) - 0.1, o.rough(0.82) + 0.12)),
                    mask: Some(on.clone()),
                    ..Default::default()
                }),
                // One in eight stood nearest the fire.
                Layer { color: one(to(shade(c, 0.36, 0.3), h("#372e2d"), 0.4)), rough: Some(Field::Num(o.rough(0.82) - 0.2)), mask: Some(own_tone.step(0.875, 0.88) * on.clone() * o.cloud(0.10, 0.5, 0.3, 457).step(0.05, 0.55) * 0.8), ..Default::default() },
            ];
            // Sand and grog, in the brick alone.
            v.extend(flecks(o.grit(0.006, 0.45, 449), shade(c, 0.25, 0.2), shade(c, 2., 0.3), 0.5).map(|f| Layer { mask: f.mask.map(|m| m * on.clone()), ..f }));
            v.push(Layer { color: one(shade(c, 0.34, 0.)), height: Some(Field::Num(-1.2e-3)), mask: Some(o.holes(0.0075, 0.24, 450).step(0.3, 0.8) * on * 0.55), ..Default::default() });
            // A smear of the mortar left on its face, and salts that came out with the damp.
            v.push(Layer { color: one(h("#9a9184")), rough: Some(Field::Num(0.92)), mask: Some(inside.clone().step(0.016 * k, 0.005 * k) * o.cloud(0.03, 0.70, 0.3, 458).step(0.52, 0.80) * o.cloud(0.004, 0.74, 0., 459).step(0.3, 0.7) * 0.55), ..Default::default() });
            v.push(Layer { color: one(h("#b9afa2")), mask: Some(o.cloud(0.4, 0.62, 0.5, 451).step(0.62, 0.90) * o.cloud(0.012, 0.74, 0., 452).step(0.42, 0.85) * (0.6 * age)), ..Default::default() });
            // Its side lies in its own shade, and soot in the joint.
            v.push(stain(h("#6b5f52"), inside.curve(&[[0.0024 * k, 0.35], [0.0042 * k, 0.95], [0.0060 * k, 0.55], [0.0085 * k, 0.]]) * (0.55 + 0.3 * dirt)));
            v.push(stain(h("#6d6458"), Field::Sunk { wide: 0.03, by: 4e-3 } * (0.15 + 0.4 * dirt)));
            v.extend(o.aged(c, l.moss.unwrap_or(0.08)));
            v
        }
        // What is walked on where nothing was laid.
        "earth" => {
            let c = own("#5c4a35");
            let clods = o.cloud(0.06, 0.72, 0.3, 461);
            let mut v = vec![o.on("earth", Layer { color: Some(Paint::Ramp(sum(vec![(clods.clone(), 0.8), (o.cloud(0.5, 0.55, 0.5, 462), 0.6), (o.cloud(0.006, 0.75, 0., 463), 0.4)]), vec![shade(c, 0.34, 0.), shade(c, 0.62, 0.), c, shade(c, 1.4, 0.08), shade(c, 1.8, 0.2)])), rough: Some(between(clods.clone(), o.rough(0.95) - 0.07, 0.99)), metal: Some(Field::Num(0.)), height: Some(clods * 7e-3 + o.cloud(0.008, 0.75, 0., 464) * 1.6e-3), ..Default::default() })];
            // Stones in it.
            let pebbles = o.grit(0.03, 0.4, 465);
            v.push(o.on("limestone", Layer { color: Some(Paint::Ramp(pebbles.clone(), vec![shade(c, 0.6, 0.6), h("#7b756c"), h("#a39a8b")])), rough: Some(Field::Num(0.8)), height: Some(Field::Num(3e-3)), mask: Some(pebbles.clone().step(0.6, 0.72).max(pebbles.step(0.4, 0.28)) * 0.9), ..Default::default() }));
            v.push(stain(h("#5f5346"), Field::Sunk { wide: 0.04, by: 4e-3 } * 0.8));
            v.extend(Of(&Look { age: 0., wear: 0., ..l.clone() }).aged(c, l.moss.unwrap_or(0.)));
            v
        }
        "clay" => {
            let c = own("#8f5740");
            // Thrown on a wheel: faint rings round it, and a cloud from the fire.
            let rings = o.long(0.006, [14., 14., 1.], 0.55, 0.12, 471);
            let mut v = vec![
                o.on("clay", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.20, 0.6, 0.5, 472), 0.75), (o.cloud(0.018, 0.74, 0.2, 473), 0.55), (rings.clone(), 0.25)]), vec![shade(c, 0.5, 0.05), shade(c, 0.76, 0.), c, shade(c, 1.28, 0.06), shade(c, 1.6, 0.18)])), rough: Some(between(o.cloud(0.03, 0.68, 0., 474), o.rough(0.84) - 0.1, o.rough(0.84) + 0.1)), metal: Some(Field::Num(0.)), height: Some(rings * 3.2e-4 + o.cloud(0.005, 0.74, 0., 475) * 2.6e-4 + o.cloud(0.05, 0.5, 0., 476) * 6e-4), ..Default::default() }),
                Layer { color: one(shade(c, 0.34, 0.3)), mask: Some(o.cloud(0.24, 0.55, 0.6, 477).step(0.66, 0.92) * 0.55), ..Default::default() },
            ];
            v.extend(flecks(o.grit(0.0045, 0.5, 478), shade(c, 0.3, 0.2), shade(c, 2., 0.25), 0.55));
            v.push(Layer { color: one(shade(c, 0.4, 0.)), height: Some(Field::Num(-5e-4)), mask: Some(o.holes(0.0045, 0.24, 479).step(0.3, 0.8) * 0.65), ..Default::default() });
            // Lime from the water it held.
            v.push(Layer { color: one(to(c, h("#d9cdbb"), 0.7)), rough: Some(Field::Num(0.92)), mask: Some(o.cloud(0.10, 0.68, 0.5, 480).step(0.60, 0.98) * o.cloud(0.005, 0.76, 0., 481).step(0.38, 0.74) * (0.7 * age)), ..Default::default() });
            v.extend(Of(&Look { age: age * 0.5, ..l.clone() }).aged(c, l.moss.unwrap_or(0.)));
            v
        }
        "ceramic" => {
            let c = own("#4f7f86");
            let r = o.rough(0.09);
            // Glaze runs off what stands out and lies deep in what does not.
            let pooled = Field::Cavity(0.012).max(Field::Sunk { wide: 0.012, by: 2.5e-4 });
            let craze = Field::Noise(Pattern { warp: 0.3, ..o.pattern(Kind::Cracks, 0.013, 491) }).step(0.03, 0.004);
            vec![
                o.on("glaze", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.07, 0.6, 0.5, 492), 0.8), (o.long(0.03, [1., 1., 5.], 0.55, 0.3, 493), 0.5), (o.cloud(0.004, 0.65, 0., 494), 0.25)]), vec![shade(c, 0.55, 0.), shade(c, 0.8, 0.), c, shade(c, 1.22, 0.03), shade(c, 1.5, 0.12)])), rough: Some(between(o.cloud(0.04, 0.6, 0.3, 495), r - 0.03, r + 0.07)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.03, 0.42, 0., 496) * 2.6e-4), ..Default::default() }),
                Layer { color: one(shade(c, 0.34, 0.)), mask: Some(pooled.step(0.15, 0.9) * 0.75), ..Default::default() },
                // Iron flecks that came up through it.
                Layer { color: one(to(shade(c, 0.4, 0.), h("#4a2f1c"), 0.6)), mask: Some(o.grit(0.007, 0.28, 497).step(0.4, 0.2) * 0.75), ..Default::default() },
                Layer { color: one([0.42, 0.36, 0.30]), rough: Some(Field::Num(r + 0.1)), height: Some(Field::Num(-1.2e-5)), mask: Some(craze * o.cloud(0.08, 0.55, 0.3, 498).step(0.40, 0.62) * (0.25 + 0.6 * age)), multiply: true, ..Default::default() },
                // Thin at the lips and edges, where the clay shows brown through it; chipped where it was knocked.
                Layer { color: one(to(h("#a87a55"), c, 0.35)), rough: Some(Field::Num(r + 0.08)), mask: Some((Field::Edge(0.005).max(Field::mark("edge")) + (o.cloud(0.02, 0.62, 0.3, 499) + Field::Num(-0.5)) * 0.8).step(0.25, 0.8) * 0.75), ..Default::default() },
                o.on("clay", Layer { color: Some(Paint::Ramp(o.cloud(0.004, 0.7, 0., 500), vec![h("#8c6a4c"), h("#c9ac88")])), rough: Some(Field::Num(0.92)), height: Some(Field::Num(-4e-4)), mask: Some((Field::Edge(0.004) * o.cloud(0.03, 0.66, 0.3, 501).step(0.72 - 0.16 * wear, 0.76 - 0.16 * wear)).step(0.4, 0.55).max(Field::mark("broken")) * (wear * 3.).min(1.)), ..Default::default() }),
                Layer { rough: Some(Field::Num(r + 0.25)), mask: Some(o.scratches(0.03, 0.00025, 0.4 * wear, 502) * 0.4), ..Default::default() },
                o.on("dirt", coat(h("#3a3127"), 0.85, 0., o.hidden(0.02) * 0.6)),
            ]
        }
        // Fired smooth and glazed clear, or many coats rubbed down: new and clean it is nearly one tone.
        "porcelain" | "lacquer" => {
            let dark = name == "lacquer";
            let c = own(if dark { "#5e1512" } else { "#efeae0" });
            let r = o.rough(if dark { 0.13 } else { 0.11 });
            let craze = Field::Noise(Pattern { warp: 0.3, ..o.pattern(Kind::Cracks, 0.016, 791) }).step(0.03, 0.004);
            // Only where a hand meets a corner: a thin plate is all near an edge, and gloss that is dull in patches is tin.
            let corner = Field::Proud(0.010).max(Field::mark("edge") * 0.9).max(Field::mark("use") * 0.95);
            let touched = corner * o.cloud(0.02, 0.70, 0.3, 71).step(0.62 - 0.45 * wear, 0.90 - 0.45 * wear) * (wear * 3.).min(1.);
            let shelter = Field::Ao(0.02).turned().max(Field::Cavity(0.007)).step(0.18, 0.55);
            vec![
                o.on("glaze", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.5, 0.4, 792), 0.9), (o.cloud(0.02, 0.5, 0.2, 793), 0.2)]), vec![shade(c, 0.9, 0.), c, shade(c, 1.05, 0.05)])), rough: Some(if dark { between(o.n(Kind::Smooth, 0.05, 794), r - 0.018, r + 0.028) } else { between(o.cloud(0.05, 0.55, 0.3, 794), r - 0.03, r + 0.05) }), metal: Some(Field::Num(0.)), // It ran level before it set: a long soft swell, and over that its orange peel, a hundredth of a millimetre.
                height: Some(o.n(Kind::Smooth, 0.09, 795) * 6e-5 + o.n(Kind::Smooth, 0.0024, 801) * 1.6e-6), ..Default::default() }),
                // Years: hairs in the glaze, with what got into them.
                Layer { color: one([0.45, 0.38, 0.31]), rough: Some(Field::Num(r + 0.1)), height: Some(Field::Num(-1.2e-5)), mask: Some(craze * o.cloud(0.09, 0.55, 0.3, 796).step(0.50, 0.66) * (0.8 * age).min(0.8)), multiply: true, ..Default::default() },
                // Rubbed dull where it is touched, chipped to the clay or the wood on its edges.
                Layer { rough: Some(Field::Num(r + 0.20)), mask: Some((touched.clone() * 0.6).max(o.scratches(0.03, 0.00025, 0.35 * wear, 797) * 0.4)), ..Default::default() },
                // The swirls a cloth leaves, seen only in its shine.
                Layer { rough: Some(Field::Num(r + 0.07)), mask: Some(o.scratches(0.05, 0.00018, 0.8 * wear, 800) * 0.8), ..Default::default() },
                o.on("clay", Layer { color: one(h(if dark { "#2a1c14" } else { "#cbb79c" })), rough: Some(Field::Num(0.88)), height: Some(Field::Num(-3e-4)), mask: Some((Field::Proud(0.006) * o.cloud(0.03, 0.66, 0.3, 798).step(0.84 - 0.2 * wear, 0.88 - 0.2 * wear)).step(0.4, 0.55).max(Field::mark("broken")) * (wear * 2.).min(1.)), ..Default::default() }),
                coat(h("#51463a"), 0.8, 0., (o.hidden(0.02) * shelter * 0.6).max(Field::Cavity(0.01).step(0.3, 1.) * (o.cloud(0.02, 0.65, 0.3, 799) * (0.6 * dirt)))),
            ]
        }
        "wax" => {
            let c = own("#dccba2");
            let r = o.rough(0.37);
            // Light goes in and comes out elsewhere, so its shade is warm and never grey, and what is thin glows.
            let deep = [c[0] * 0.80, c[1] * 0.60, c[2] * 0.34];
            vec![
                o.on("wax", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.035, 0.6, 0.4, 511), 1.0), (o.cloud(0.005, 0.68, 0., 512), 0.3)]), vec![to(c, deep, 0.5), to(c, deep, 0.2), c, to(c, [0.93, 0.88, 0.76], 0.4)])), rough: Some(between(o.cloud(0.018, 0.66, 0.4, 513), r - 0.13, r + 0.17)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.012, 0.55, 0.2, 514) * 2.2e-4 + o.cloud(0.0025, 0.6, 0., 515) * 2.5e-5), ..Default::default() }),
                Layer { color: one(deep), mask: Some((Field::Cavity(0.007).max(Field::Ao(0.018).turned()) + (o.cloud(0.008, 0.6, 0., 516) + Field::Num(-0.5)) * 0.35).step(0.12, 0.9) * 0.8), ..Default::default() },
                Layer { color: one(to(c, [0.97, 0.80, 0.52], 0.55)), mask: Some(Field::Thin(0.006).step(0.25, 0.95) * 0.5), ..Default::default() },
                // Melted and set again: smooth and clearer.
                Layer { color: one(to(c, [0.88, 0.76, 0.52], 0.45)), rough: Some(Field::Num(r - 0.17)), height: Some(Field::Num(0.)), mask: Some(Field::mark("run") * o.cloud(0.02, 0.55, 0.3, 517).step(0.2, 0.6) * 0.75), fill: 0.7, ..Default::default() },
                // White bloom, and the dust that stuck.
                Layer { color: one([0.88, 0.84, 0.74]), rough: Some(Field::Num(0.72)), mask: Some((o.patches(0.03, 0.14, 518) * 0.25).max(o.worn(0.0035, 0.01) * 0.5)), ..Default::default() },
                Layer { color: one(h("#77664a")), rough: Some(Field::Num(0.75)), mask: Some(o.grit(0.0042, 0.45, 520).step(0.42, 0.18) * o.cloud(0.03, 0.62, 0.3, 521).step(0.34, 0.62) * (1.6 * dirt).min(1.)), ..Default::default() },
                Layer { color: one(h("#5c4a2f")), rough: Some(Field::Num(0.7)), mask: Some((Field::Cavity(0.006) + (o.cloud(0.012, 0.68, 0.3, 522) + Field::Num(-0.5)) * 0.8).step(0.4, 1.) * (1.6 * dirt).min(0.9)), ..Default::default() },
            ]
        }
        "plastic" => {
            let c = own("#2f3337");
            let r = o.rough(0.40);
            vec![
                o.on("plastic", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.12, 0.55, 0.4, 121), 0.7), (o.cloud(0.003, 0.65, 0., 126), 0.25)]), vec![shade(c, 0.84, 0.), c, shade(c, 1.16, 0.02)])), rough: Some(sum(vec![(o.cloud(0.04, 0.62, 0.5, 122), 0.34), (o.cloud(0.0016, 0.6, 0., 127), 0.14)]) + Field::Num(r - 0.5)), metal: Some(Field::Num(0.)), height: Some(o.n(Kind::Cells, 0.0011, 123) * 2.2e-5 + o.cloud(0.03, 0.45, 0., 128) * 6e-5), ..Default::default() }),
                // Scuffed pale where it is knocked, shining where it is held.
                Layer { color: one(to(shade(c, 1.7, 0.3), h("#8a8a88"), 0.14)), rough: Some(Field::Num(r + 0.22)), mask: Some(o.worn(0.004, 0.01) * 0.75), ..Default::default() },
                dull_in((r - 0.14).max(0.12), o.patches(0.06, 0.25 * wear, 129) * 0.7),
                Layer { color: one(to(shade(c, 1.4, 0.2), h("#8a8a88"), 0.06)), rough: Some(Field::Num(r + 0.25)), height: Some(Field::Num(-2e-5)), mask: Some(o.scratches(0.022, 0.0003, 0.6 * wear, 124) * 0.55), ..Default::default() },
                Layer { rough: Some(Field::Num(r + 0.16)), mask: Some(o.scratches(0.008, 0.0002, 0.4 * wear, 130) * 0.5), ..Default::default() },
                coat(h("#7b7162"), 0.9, 0., (o.cloud(0.09, 0.70, 0.15, 125).step(0.5, 0.86) * Field::Facing([0., 0., 1.]).step(-0.2, 0.9) * (0.16 * dirt)).max(o.hidden(0.02) * 0.6)),
            ]
        }
        "rubber" => {
            let c = own("#232324");
            let r = o.rough(0.78);
            vec![
                o.on("rubber", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.10, 0.62, 0.5, 141), 0.8), (o.cloud(0.006, 0.72, 0., 142), 0.4)]), vec![shade(c, 0.66, 0.), c, shade(c, 1.5, 0.05)])), rough: Some(between(o.cloud(0.03, 0.66, 0.3, 143), r - 0.12, r + 0.1)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.0022, 0.7, 0., 144) * 6e-5 + o.cloud(0.03, 0.5, 0., 145) * 1e-4), ..Default::default() }),
                // Its own grey bloom, and the small cracks sun makes.
                Layer { color: one(to(shade(c, 2., 0.2), h("#7d7a75"), 0.25)), rough: Some(Field::Num(0.93)), mask: Some(o.cloud(0.10, 0.70, 0.2, 146).step(0.42, 0.85) * (0.15 + 0.6 * age)), ..Default::default() },
                Layer { color: one(shade(c, 0.4, 0.)), height: Some(Field::Num(-1.4e-4)), mask: Some(Field::Noise(Pattern { octaves: 4, rough: 0.6, warp: 0.3, stretch: [3., 1., 1.], ..o.pattern(Kind::Ridge, 0.012, 147) }).step(0.95, 0.99) * o.patches(0.08, 0.35 * age, 148) * 0.8), ..Default::default() },
                Layer { color: one(to(shade(c, 2.4, 0.3), h("#8a8680"), 0.2)), rough: Some(Field::Num(0.9)), mask: Some(o.worn(0.006, 0.012) * 0.6), ..Default::default() },
                Layer { color: one(shade(c, 1.6, 0.2)), rough: Some(Field::Num(0.9)), height: Some(Field::Num(-3e-5)), mask: Some(o.scratches(0.02, 0.0005, 0.6 * wear, 149) * 0.5), ..Default::default() },
                coat(h("#776b58"), 0.94, 0., (o.hidden(0.025) * 0.85).max(o.cloud(0.12, 0.72, 0.15, 150).step(0.55, 0.9) * (0.28 * dirt))),
            ]
        }
        "bone" => {
            let c = own("#d6c6a0");
            let along = o.hair(0.0022, 14., 0.68, 0.2, 132);
            let cracks = Field::Noise(Pattern { octaves: 5, rough: 0.5, warp: 0.25, stretch: [9., 1., 1.], ..o.pattern(Kind::Fibres, 0.012, 133) });
            let r = o.rough(0.48);
            vec![
                o.on("bone", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.06, 0.62, 0.5, 131), 0.85), (along.clone(), 0.45), (o.cloud(0.004, 0.7, 0., 137), 0.25)]), vec![to(shade(c, 0.66, 0.), h("#8a6a40"), 0.25), to(shade(c, 0.84, 0.), h("#b08d5c"), 0.15), c, shade(c, 1.07, 0.03), shade(c, 1.12, 0.08)])), rough: Some(sum(vec![(o.cloud(0.02, 0.66, 0.3, 134), 0.4), (along.clone(), 0.2)]) + Field::Num(r - 0.5)), metal: Some(Field::Num(0.)), height: Some(along * 1.3e-4 + o.cloud(0.02, 0.5, 0., 138) * 2.5e-4), ..Default::default() }),
                Layer { color: one(to(c, [0.80, 0.52, 0.28], 0.4)), mask: Some(Field::Thin(0.008).step(0.2, 0.9) * 0.3), ..Default::default() },
                // The holes the blood went through, thicker toward the ends.
                Layer { color: one(to(c, h("#4b3520"), 0.7)), height: Some(Field::Num(-3e-4)), mask: Some(o.holes(0.0026, 0.5, 135).step(0.25, 0.85) * o.cloud(0.05, 0.6, 0.3, 136).step(0.62, 0.80) * 0.8), ..Default::default() },
                Layer { color: one(h("#3c2917")), height: Some(Field::Num(-2.5e-4)), mask: Some(cracks.curve(&[[0.484, 0.], [0.498, 1.], [0.502, 1.], [0.516, 0.]]) * o.cloud(0.06, 0.55, 0., 139).step(0.52, 0.66) * (0.4 + 0.5 * age)), ..Default::default() },
                stain(h("#a07f4e"), o.cloud(0.09, 0.66, 0.5, 140).step(0.48, 0.84) * (0.85 * age)),
                coat(shade(c, 1.2, 0.1), r - 0.14, 0., o.worn(0.005, 0.015) * 0.6),
                o.on("dirt", coat(h("#44331f"), 0.86, 0., o.hidden(0.022) * 0.82)),
            ]
        }
        "hair" => {
            let c = own("#3a2618");
            let strands = Field::Noise(Pattern { stretch: [1., 40., 1.], octaves: 4, seed: l.seed, ..Pattern::new(Kind::Fbm, 0.0022 * l.scale) });
            vec![
                o.on("hair", Layer { color: Some(Paint::Ramp(strands.clone(), vec![shade(c, 0.35, 0.), c, shade(c, 2.2, 0.)])), rough: Some(Field::Num(o.rough(0.48))), metal: Some(Field::Num(0.)), height: Some(strands * 4e-4), ..Default::default() }),
                stain([0.4, 0.38, 0.36], Field::Cavity(0.02) * 0.8),
            ]
        }
        _ => wild::made(name, l)?,
    };
    if l.damp > 0. {
        layers.extend(o.wet(soaks(name)));
    }
    Some(Mat { layers })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Every ready material as a small tile: what a pixel of it is.
    fn painted(name: &str, l: &Look) -> [Vec<[u8; 3]>; 3] {
        let t = crate::tex::Tile { name: "T".into(), size: 128, metres: 0.25, layers: made(name, l).unwrap().layers, green: crate::tex::Green::Godot, out: crate::tex::Out::Png, span: Default::default() };
        let m = crate::tex::tile(&t);
        [crate::tex::Kind::Color, crate::tex::Kind::Normal, crate::tex::Kind::Orm].map(|k| crate::tex::paint::pixels(m.get(k).unwrap()).unwrap().1)
    }

    fn spread(v: impl Iterator<Item = f64> + Clone) -> (f64, f64) {
        let n = v.clone().count() as f64;
        let m = v.clone().sum::<f64>() / n;
        (m, (v.map(|x| (x - m).powi(2)).sum::<f64>() / n).sqrt())
    }

    #[test]
    fn each_is_a_stuff_that_is_and_none_is_flat() {
        // Glass is none of this: its colour is what it lets through, and what is painted is only what lies on it.
        for n in NAMES.into_iter().filter(|n| *n != "glass") {
            let [color, _, orm] = painted(n, &Look::default());
            let lum = |p: &[u8; 3]| p.iter().zip([0.2126, 0.7152, 0.0722]).map(|(x, w)| light(*x as f64 / 255.) * w).sum::<f64>();
            let (tone, varied) = spread(color.iter().map(lum));
            let (rough, unlike) = spread(orm.iter().map(|p| p[1] as f64 / 255.));
            let (metal, _) = spread(orm.iter().map(|p| p[2] as f64 / 255.));
            // Between charcoal and fresh snow, as everything measured is.
            assert!((0.008..0.86).contains(&tone), "{n}: {tone}");
            assert!((0.06..=0.98).contains(&rough), "{n}: {rough}");
            let is = ["steel", "iron", "brass", "bronze", "copper", "gold", "mail"].contains(&n);
            assert!(if is { metal > 0.7 } else { metal < 0.12 }, "{n}: metal {metal}");
            // Silk is even as snow is: what shows in it is the light.
            if !["hair", "skin", "snow", "snowfield", "silk", "satin"].contains(&n) {
                assert!(varied / tone > 0.035 && unlike > 0.008, "{n}: one flat colour ({varied} round {tone}) or shine ({unlike})");
            }
        }
    }

    #[test]
    fn new_and_clean_is_new_and_clean() {
        let new = Look { wear: 0., dirt: 0., age: 0., moss: Some(0.), rust: Some(0.), ..Look::default() };
        for n in ["steel", "copper", "limestone", "wood", "paint"] {
            let of = |l: &Look| spread(painted(n, l)[0].iter().map(|p| p[1] as f64)).1;
            let (a, b) = (of(&new), of(&Look { wear: 1., dirt: 1., age: 1., ..Look::default() }));
            assert!(a < b, "{n}: {a} new, {b} after a hundred years");
        }
    }

    /// Pale, brown, dark or green: skin is of one hue all over, and only a little redder where the blood is near.
    #[test]
    fn skin_is_of_one_hue_whatever_its_colour() {
        for c in ["#e0b8a0", "#c4947a", "#7a4d36", "#4a2d20", "#6f7a5a"] {
            let l = Look { color: hex(c), ..Look::default() };
            let (hue, varied) = spread(painted("skin", &l)[0].iter().map(|p| light(p[1] as f64 / 255.) / light(p[0] as f64 / 255.)));
            let own = hex(c).map(|c| c[1] / c[0]).unwrap();
            assert!(varied / hue < 0.12 && (0.75..1.3).contains(&(hue / own)), "{c}: green to red is {hue} give or take {varied}, and {own} was asked for");
        }
    }

    #[test]
    fn a_tree_is_its_wood() {
        for t in ["oak", "pine", "walnut", "ash", "mahogany"] {
            assert_eq!(made(t, &Look::default()), made("wood", &Look { kind: Some(t.into()), ..Look::default() }), "{t}");
        }
        for (i, w) in WEAVES.iter().enumerate() {
            let of = |w: &str| made("cloth", &Look { weave: w.into(), ..Look::default() });
            assert!(WEAVES[..i].iter().all(|x| of(x) != of(w)), "{w} is like another");
        }
    }

    #[test]
    fn every_name_is_made() {
        for (n, kinds) in KINDS {
            for k in kinds {
                let l = Look { kind: Some(k.to_string()), ..Look::default() };
                assert_eq!(made(n, &l) == made(n, &Look::default()), *k == kinds[0], "{n} {k}");
            }
        }
        for n in NAMES {
            assert!(!made(n, &Look::default()).unwrap_or_else(|| panic!("{n}")).layers.is_empty());
        }
        assert_eq!(hex("#fff"), Some([1.; 3]));
        assert!(hex("fff").is_none() && hex("#12345").is_none());
    }
}

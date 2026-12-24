//! Materials ready made: what stone, steel, wood, leather or cloth looks like close to and worn,
//! each a few coats an agent can add its own to. Sizes are the real ones, in metres, so a thing
//! twice as large gets more grain and not larger grain. Each has tone, roughness and height at
//! three scales or more (the block, the hand, the grain), and [`Of::aged`] or its like lays use on
//! top by the shape: what is broken, rubbed, hidden, or faces up.

use super::field::{Field, Kind, Pattern};
use super::paint::{between, light};
use super::sewn::Work;
use super::{Layer, Mat, Paint, Rgb};

mod wild;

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
}

impl Default for Look {
    fn default() -> Look {
        Look { kind: None, color: None, wear: 0.4, dirt: 0.4, age: 0.4, moss: None, damp: 0., rough: None, scale: 1., seed: 1, rust: None, heat: 0., weave: "plain".into(), under: "steel".into() }
    }
}

pub const NAMES: [&str; 56] = [
    "stone", "limestone", "sandstone", "granite", "marble", "slate", "concrete", "plaster", "brick", "wood", "steel", "iron", "brass", "bronze", "copper", "gold", "mail", "paint", "leather", "cloth", "silk", "satin",
    "clay", "ceramic", "porcelain", "lacquer", "wax", "bone", "plastic", "rubber", "skin", "hair", "rust", "earth",
    "bark", "leaf", "grass", "moss", "snow", "crystal", "rope", "land",
    "flesh", "fang", "horn", "eyeball",
    "crag", "turf", "scree", "sand", "mud", "snowfield", "masonry", "dripstone", "litter", "cobbles",
];

/// What `kind=` may be, by material.
pub const KINDS: [(&str, &[&str]); 6] = [("steel", &["bright", "blued", "browned", "parkerized"]), ("bark", &["oak", "birch", "pine", "palm", "dead"]), ("leaf", &["summer", "spring", "autumn", "dry", "needle", "willow"]), ("land", &["temperate", "alpine", "desert", "coast", "volcanic"]), ("stone", &["limestone", "sandstone", "granite", "marble", "slate", "concrete"]), ("wood", &["oak", "pine", "walnut", "ash", "mahogany", "weathered"])];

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

    fn fbm(&self, size: f64, k: u32) -> Field {
        self.n(Kind::Fbm, size, k)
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

    fn scratches(&self, size: f64, wide: f64, share: f64, k: u32) -> Field {
        Field::Noise(Pattern { wide, share, ..self.pattern(Kind::Scratches, size, k) })
    }

    /// What gathers in corners, unevenly.
    fn grime(&self, wide: f64) -> Field {
        (Field::Cavity(wide) + Field::Sunk { wide: 0.004, by: 0.0004 } * 0.35 + self.fbm(0.03, 72) * 0.5 + Field::Num(-0.3)).step(0.08, 0.75) * Field::Num(self.0.dirt.clamp(0., 1.))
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

    /// Where it is held, and what is on hands gets into it.
    fn held(&self) -> Field { (Field::mark("use") + (self.cloud(0.03, 0.64, 0.3, 74) + Field::Num(-0.5)) * 0.7).step(0.12, 0.8) }

    /// Where nothing rubs and no rain falls: corners, shade, pits and tool marks, 0 to 1.
    fn hidden(&self, reach: f64) -> Field {
        let shape = (Field::Ao(reach).turned().step(0.1, 0.75) * 0.9).max(Field::Cavity(reach * 0.35) * 0.9).max(Field::mark("low") * 0.85) + Field::Sunk { wide: reach * 0.12, by: reach * 0.012 } * 0.35;
        (shape + (self.cloud(reach * 0.6, 0.66, 0.4, 72) + Field::Num(-0.5)) * 0.9).step(0.12, 0.85) * self.0.dirt.clamp(0., 1.)
    }

    /// Oil and dust that no cloth gets out: a dark line a few millimetres wide round a rivet's head and along a rolled edge.
    fn tight(&self) -> Field {
        let dirt = self.0.dirt.clamp(0., 1.);
        (Field::Cavity(0.005) + (self.cloud(0.012, 0.68, 0.3, 75) + Field::Num(-0.5)) * 0.25).step(0.10, 0.38) * ((0.35 + 0.9 * dirt) * (dirt * 6.).min(1.)).min(0.95)
    }

    /// Where blows bent a sheet of metal: shallow bowls a finger to a thumb wide, few, on what stands open.
    fn dents(&self, wear: f64) -> Field {
        Field::mark(super::paint::SHEET) * Field::Ao(0.05).step(0.45, 0.85) * self.holes(0.045, 0.18 * wear, 76).step(0., 1.)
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

    /// What the years do to any stone, brick, plaster or fired clay whose own colour is `c`: fresh
    /// breaks, stains and rain's streaks, pale rubbed edges, dirt where nothing rubs, moss in the damp.
    fn aged(&self, c: Rgb, moss: f64) -> Vec<Layer> {
        let l = self.0;
        let (age, wear, dirt) = (l.age.clamp(0., 1.), l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.));
        let dark = h(DIRT);
        let up = Field::Facing([0., 0., 1.]);
        let mut v = vec![
            // A fresh break: cleaner, paler, with a grain of its own.
            self.on("limestone", Layer { color: Some(Paint::Ramp(self.cloud(0.02, 0.72, 0., 201), vec![shade(c, 0.95, 0.), shade(c, 1.45, 0.05), shade(c, 1.9, 0.12)])), rough: Some(Field::Num((self.rough(0.9) + 0.06).min(0.96))), height: Some(self.cloud(0.011, 0.72, 0., 202) * 1.1e-3), mask: Some(Field::mark("broken") * self.cloud(0.09, 0.6, 0.3, 203).step(0.2, 0.62) * (0.85 - 0.6 * age)), ..Default::default() }),
        ];
        if age > 0. {
            // Old stains, in patches within patches.
            v.push(stain(h("#5d5342"), self.cloud(0.38, 0.68, 0.4, 204).step(0.40, 0.86) * self.cloud(0.024, 0.76, 0., 205).step(0.18, 0.80) * age));
            v.push(stain(h("#8d7a5c"), self.cloud(0.16, 0.68, 0.4, 206).step(0.48, 0.86) * self.cloud(0.011, 0.72, 0., 207).step(0.3, 0.7) * (0.8 * age)));
            // What rain carried down the sides.
            v.push(stain(h("#544b3d"), up.clone().curve(&[[-0.3, 0.], [0., 1.], [0.45, 0.]]) * self.long(0.035, [1., 1., 9.], 0.6, 0.15, 208).step(0.56, 0.86) * self.cloud(0.3, 0.55, 0.3, 209).step(0.4, 0.7) * (0.75 * age)));
        }
        if wear > 0. {
            v.push(Layer { color: one(to(shade(c, 1.75, 0.12), h("#cfc4ad"), 0.25)), rough: Some(Field::Num(self.rough(0.8) - 0.06)), mask: Some(self.worn(0.012, 0.05) * self.cloud(0.008, 0.7, 0., 210).step(0.2, 0.6) * 0.42), ..Default::default() });
        }
        if dirt > 0. {
            v.push(self.on("dirt", coat(dark, 0.94, 0., self.hidden(0.06) * self.cloud(0.012, 0.7, 0., 211).step(0.05, 0.45) * 0.82)));
        }
        if moss > 0. {
            // Where it stays wet: over, in the shade and in the pits, and only in some of those places.
            let wet = up.step(-0.5, 0.7) * 0.10 + Field::Cavity(0.03) * 0.3 + Field::mark("low") * 0.12 + Field::Ao(0.12).turned() * 0.3;
            let cut = 0.84 - 0.42 * moss;
            let place = (self.cloud(0.30, 0.72, 0.3, 212) + wet + Field::Num(-0.06)).step(cut, cut + 0.2) * self.cloud(0.02, 0.72, 0., 213).step(0.36 - 0.2 * moss, 0.66 - 0.2 * moss);
            v.push(self.on("moss", Layer { color: Some(Paint::Ramp(self.cloud(0.014, 0.7, 0., 214), vec![h("#22261a"), h("#373b25"), h("#54573a"), h("#77745a")])), rough: Some(Field::Num(0.96)), height: Some(self.cloud(0.006, 0.66, 0., 215) * 1.4e-3), mask: Some(place * 0.76), ..Default::default() }));
            // And lichen: pale crusts on the open faces.
            v.push(Layer { color: Some(Paint::Ramp(self.cloud(0.006, 0.7, 0., 216), vec![h("#7e8068"), h("#a7a88d"), h("#c3c2a8")])), rough: Some(Field::Num(0.93)), height: Some(Field::Num(2e-4)), mask: Some(Field::Noise(Pattern { share: 0.16 + 0.3 * moss, warp: 0.5, ..self.pattern(Kind::Spots, 0.034, 217) }).step(0.05, 0.5) * self.cloud(0.007, 0.7, 0., 218).step(0.3, 0.6) * self.cloud(0.4, 0.5, 0.3, 219).step(0.5, 0.72) * (0.7 * age)), ..Default::default() });
        }
        v
    }
}

impl Of<'_> {
    /// Water. What soaks it up is darker and deeper in colour; what stands on it lies level whatever is
    /// under it and shines as one skin, in the hollows and where rain lies first, then down the sides in runs and drops.
    fn wet(&self, soaks: f64) -> Vec<Layer> {
        let d = self.0.damp.clamp(0., 1.);
        let low = up_down() + Field::Cavity(0.05) * 0.25 + Field::Sunk { wide: 0.012, by: 6e-4 } * 0.10;
        let soaked = (self.cloud(0.4, 0.58, 0.5, 220) + low.clone()).step(0.84 - 0.80 * d, 1.0 - 0.78 * d);
        // Between the runs of it the stone is only wet.
        let runs = self.long(0.016, [1., 1., 7.], 0.55, 0.25, 221) * 0.45 + self.cloud(0.10, 0.60, 0.5, 222) * 0.55;
        let cut = 0.80 - 0.33 * d;
        let film = (runs + low * 0.8 + Field::Facing([0., 0., 1.]).step(0.55, 0.95) * 0.10).step(cut, cut + 0.05);
        let drops = Field::Noise(Pattern { share: 0.55 * d, warp: 0.12, ..self.pattern(Kind::Spots, 0.0075, 223) });
        let bead = drops.clone().step(0.02, 0.12);
        vec![
            Layer { color: one(to([1.; 3], [0.40, 0.385, 0.37], soaks)), rough: Some(Field::Num(0.30)), mask: Some(soaked * 0.92), multiply: true, ..Default::default() },
            self.on("none", Layer { rough: Some(Field::Num(0.055)), level: 0.014, mask: Some(film.clone()), ..Default::default() }),
            self.on("none", Layer { rough: Some(Field::Num(0.05)), level: 0.014, mask: Some(bead.clone() * film.clone().turned()), ..Default::default() }),
            // A drop stands up round, and one that stands in the film is a part of it.
            Layer { height: Some(drops.pow(0.5) * 7e-4), mask: Some(bead * film.turned()), ..Default::default() },
        ]
    }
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
        "sandstone" => {
            let c = own("#a08a6c");
            // Laid down in water, a thin bed at a time.
            let beds = o.long(0.028, [16., 16., 1.], 0.62, 0.12, 301);
            let bands = o.long(0.11, [9., 9., 1.], 0.5, 0.3, 302);
            let sand = o.cloud(0.0022, 0.8, 0., 303);
            let mut v = vec![o.on("sandstone", Layer {
                color: Some(Paint::Ramp(sum(vec![(beds.clone(), 0.95), (bands.clone(), 0.7), (o.cloud(0.05, 0.75, 0.3, 304), 0.55)]), vec![shade(c, 0.5, 0.), shade(c, 0.78, 0.), c, shade(c, 1.28, 0.06), shade(c, 1.6, 0.2)])),
                rough: Some(between(o.cloud(0.03, 0.7, 0., 305), o.rough(0.9) - 0.08, o.rough(0.9) + 0.08)),
                metal: Some(Field::Num(0.)),
                height: Some(beds * 1.1e-3 + sand.clone() * 5e-4 + o.cloud(0.02, 0.7, 0.2, 306) * 9e-4),
                ..Default::default()
            })];
            v.push(Layer { color: one(to(c, h("#8a4a26"), if l.color.is_some() { 0.35 } else { 0.65 })), mask: Some(bands.step(0.6, 0.78) * o.cloud(0.02, 0.7, 0., 307).step(0.3, 0.65) * 0.6), ..Default::default() });
            v.extend(flecks(o.grit(0.0042, 0.7, 308), shade(c, 0.28, 0.2), shade(c, 2.1, 0.2), 0.6));
            v.push(Layer { color: one(shade(c, 0.4, 0.)), height: Some(Field::Num(-1.6e-3)), mask: Some(o.holes(0.016, 0.35, 309).step(0.3, 0.9) * o.cloud(0.2, 0.5, 0., 310).step(0.48, 0.66) * 0.75), ..Default::default() });
            v.extend(o.aged(c, l.moss.unwrap_or(0.12)));
            v
        }
        "granite" => {
            let c = own("#8f8a86");
            let grown = |size, k| Field::Noise(Pattern { warp: 0.5, ..o.pattern(Kind::Crystals, size, k) });
            let (big, small) = (grown(0.0078, 321), grown(0.0030, 322));
            let r = o.rough(0.62);
            let mut v = vec![
                // Grey quartz and pale feldspar, grown into each other.
                o.on("granite", Layer {
                    color: Some(Paint::Ramp(sum(vec![(big.clone(), 0.55), (small.clone(), 0.45), (o.cloud(0.25, 0.55, 0.4, 323), 0.4)]), vec![shade(c, 0.42, 0.), shade(c, 0.75, 0.), c, shade(c, 1.45, 0.1), shade(c, 1.75, 0.2)])),
                    rough: Some(sum(vec![(small.clone(), 0.2), (o.cloud(0.05, 0.68, 0.2, 328), 0.35)]) + Field::Num(r - 0.5)),
                    metal: Some(Field::Num(0.)),
                    height: Some(small.clone() * 1.6e-4 + o.cloud(0.012, 0.7, 0., 324) * 7e-4),
                    ..Default::default()
                }),
                // The rosy feldspar, larger.
                Layer { color: one(to(shade(c, 1.3, 0.), h("#b3968a"), 0.55)), mask: Some(big.step(0.72, 0.76) * o.cloud(0.02, 0.6, 0., 325).step(0.3, 0.5) * 0.7), ..Default::default() },
                // Black mica, which shines.
                Layer { color: Some(Paint::Ramp(o.cloud(0.0022, 0.7, 0., 329), vec![h("#1b1a1b"), h("#2d2b2b"), h("#4a4644")])), rough: Some(Field::Num(r - 0.25)), height: Some(Field::Num(-1.2e-4)), mask: Some(small.step(0.17, 0.12) * o.cloud(0.018, 0.6, 0., 326).step(0.40, 0.56) * 0.9), ..Default::default() },
            ];
            v.extend(flecks(o.grit(0.0024, 0.5, 327), h("#262424"), shade(c, 2., 0.3), 0.6));
            v.extend(o.aged(c, l.moss.unwrap_or(0.)));
            v
        }
        "marble" => {
            let c = own("#c9c4b9");
            let r = o.rough(0.24);
            // Sheets of grey that were folded in while the stone was soft: broad ones with a soft edge that lie
            // deep, lines in the middle of them, thinner ones that leave them, and hairs.
            let veins = |size: f64, warp: f64, k| Field::Noise(Pattern { octaves: 0, rough: 0.47, warp, ..o.pattern(Kind::Veins, size, k) });
            let (big, some, hair) = (veins(0.105, 0.50, 342), veins(0.050, 0.60, 344), veins(0.024, 0.65, 346));
            let near = big.clone().step(0.15, 0.75);
            let mut v = vec![
                o.on("marble", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.6, 0.9, 341), 0.95), (o.cloud(0.018, 0.7, 0.2, 348), 0.35)]), vec![shade(c, 0.62, 0.3), shade(c, 0.86, 0.12), c, shade(c, 1.09, 0.), shade(c, 1.16, 0.)])), rough: Some(between(o.cloud(0.06, 0.65, 0., 349), r - 0.06, r + 0.09)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.05, 0.5, 0., 350) * 1e-4), ..Default::default() }),
                // Light comes back out of it warmer where it is thin.
                Layer { color: one(to(shade(c, 1.05, 0.), h("#f0d9bb"), 0.5)), mask: Some(Field::Thin(0.03).step(0.1, 0.9) * 0.4), ..Default::default() },
                Layer { color: one(to(shade(c, 0.46, 0.6), h("#6a7077"), 0.4)), mask: Some(big.clone().step(0.40, 1.10) * 0.55), ..Default::default() },
                Layer { color: one(to(c, h("#a8895c"), 0.55)), mask: Some(big.clone().step(0.45, 0.85) * o.cloud(0.07, 0.6, 0.4, 351).step(0.50, 0.75) * 0.55), ..Default::default() },
                Layer { color: one(to(shade(c, 0.24, 0.6), h("#4b4f55"), 0.5)), mask: Some(big.step(0.91, 0.985) * 0.70), ..Default::default() },
                Layer { color: one(to(shade(c, 0.36, 0.5), h("#5c5e61"), 0.4)), mask: Some(some.step(0.88, 0.985) * (near.clone() * 0.7 + Field::Num(0.22)) * 0.8), ..Default::default() },
                Layer { color: one(h("#76695a")), rough: Some(Field::Num(r + 0.08)), height: Some(Field::Num(-3e-5)), mask: Some(hair.step(0.90, 0.99) * near * 0.65), ..Default::default() },
                Layer { rough: Some(Field::Num(r + 0.22)), height: Some(Field::Num(-1e-5)), mask: Some(o.scratches(0.03, 0.0003, 0.55 * l.wear, 352) * 0.6), ..Default::default() },
                // Feet and hands take the polish off.
                dull_in(r + 0.3, o.patches(0.2, 0.3 * l.wear, 353) * 0.6),
            ];
            let aged = Of(&Look { age: l.age * 0.45, dirt: l.dirt * 0.8, ..l.clone() }).aged(c, l.moss.unwrap_or(0.));
            v.extend(aged);
            v
        }
        "slate" => {
            let c = own("#4d5257");
            // It splits in sheets: flat ground, then a step down to the next.
            let sheet = o.long(0.16, [1.6, 1., 1.], 0.5, 0.35, 361);
            let steps = Field::Op { how: super::field::How::Add, of: [0.36, 0.46, 0.55, 0.66].map(|x| sheet.clone().step(x, x + 0.012)).to_vec() };
            let grain = o.long(0.011, [3., 1., 1.], 0.7, 0.2, 362);
            let mut v = vec![
                o.on("slate", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.22, 0.6, 0.5, 363), 0.7), (grain.clone(), 0.6), (steps.clone() * 0.25, 0.5)]), vec![shade(c, 0.5, 0.), shade(c, 0.78, 0.), c, shade(c, 1.3, 0.1), shade(c, 1.7, 0.3)])), rough: Some(between(grain.clone(), o.rough(0.66) - 0.14, o.rough(0.66) + 0.14)), metal: Some(Field::Num(0.)), height: Some(steps.clone() * 7e-4 + grain * 4.5e-4), ..Default::default() }),
                // Iron in it, coming out as rust.
                o.on("rust", Layer { color: one(h("#6b4a30")), rough: Some(Field::Num(0.85)), mask: Some(o.cloud(0.14, 0.72, 0.2, 364).step(0.60, 0.9) * (0.25 + 0.5 * l.age)), ..Default::default() }),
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
        // Limestone: warm and grey, in beds, with shell grit and iron in it.
        _ => {
            let c = own("#85795f");
            let grain = o.cloud(0.0042, 0.74, 0., 401);
            let mott = o.cloud(0.03, 0.78, 0.25, 402);
            let mut v = vec![
                o.on("limestone", Layer {
                    color: Some(Paint::Ramp(sum(vec![(o.cloud(0.42, 0.66, 0.35, 403), 0.85), (mott.clone(), 0.72), (o.long(0.24, [1., 1., 0.22], 0.6, 0.8, 404), 0.4)]), vec![shade(c, 0.36, 0.05), shade(c, 0.64, 0.), c, shade(c, 1.36, 0.08), shade(c, 1.75, 0.2)])),
                    rough: Some(between(mott.clone(), o.rough(0.82) - 0.1, o.rough(0.82) + 0.12)),
                    metal: Some(Field::Num(0.)),
                    height: Some(grain.clone() * 5e-4 + o.cloud(0.012, 0.7, 0., 405) * 1.1e-3 + mott * 9e-4),
                    ..Default::default()
                }),
                // Iron.
                Layer { color: one(to(c, h("#8c6235"), if l.color.is_some() { 0.35 } else { 0.7 })), mask: Some(o.cloud(0.19, 0.66, 0.5, 406).step(0.58, 0.86) * o.cloud(0.014, 0.7, 0., 407).step(0.25, 0.65) * 0.5), ..Default::default() },
                Layer { color: one(shade(c, 1.7, 0.15)), mask: Some(grain.clone().step(0.6, 0.86) * 0.45), ..Default::default() },
                Layer { color: one(shade(c, 0.3, 0.1)), mask: Some(grain.step(0.4, 0.14) * 0.5), ..Default::default() },
            ];
            v.extend(flecks(o.grit(0.010, 0.5, 408), shade(c, 0.22, 0.1), shade(c, 2.1, 0.2), 0.62));
            // Where shells were: pits, in some of its beds more than others.
            v.push(Layer { color: one(shade(c, 0.26, 0.1)), rough: Some(Field::Num(0.95)), height: Some(Field::Num(-1.5e-3)), mask: Some(o.holes(0.011, 0.55, 409).step(0.25, 0.85) * o.cloud(0.12, 0.6, 0.4, 410).step(0.46, 0.68) * 0.85), ..Default::default() });
            v.extend(o.aged(c, l.moss.unwrap_or(0.18)));
            v
        }
    }
}

fn dull_in(rough: f64, mask: Field) -> Layer {
    Layer { rough: Some(Field::Num(rough)), mask: Some(mask), ..Default::default() }
}

/// A bright metal, one tone but for what its shine does: smears of handling, its own dull skin deepest
/// where nothing rubs, scratches, and clean metal again on the edges.
fn metal(o: &Of, worked: &str, c: Rgb, rough: f64, tarnish: Rgb, by: f64) -> Vec<Layer> {
    let l = o.0;
    let (wear, age) = (l.wear.clamp(0., 1.), l.age.clamp(0., 1.));
    let ground = o.hair(0.0011, 55., 0.72, 0., 1);
    let lines = if worked == "brushed" { 1. } else { 0.3 };
    let r = o.rough(rough);
    let dull = o.cloud(0.24, 0.62, 0.35, 7) * 0.8 + Field::Cavity(0.014) * 0.5 + Field::mark("low") * 0.3 + Field::Ao(0.05).turned() * 0.45 + (o.cloud(0.010, 0.74, 0.2, 13) + Field::Num(-0.5)) * 0.35 + Field::Edge(0.006) * (-0.35 * wear);
    // Drawn over with a brush it is a little lighter and darker from line to line.
    let far = if worked == "brushed" { 1.8 } else { 1. };
    let tone = |by: f64| shade(c, 1. + by * far, 0.);
    let mut v = vec![
        o.on(worked, Layer {
            color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.6, 0.3, 2), 0.7), (ground.clone(), 0.3 * lines), (o.cloud(0.006, 0.7, 0., 8), 0.3)]), vec![tone(-0.14), tone(-0.05), c, tone(0.04), tone(0.08)])),
            rough: Some(sum(vec![(ground.clone(), 0.09 * lines), (o.cloud(0.14, 0.58, 0.3, 3), 0.18), (o.cloud(0.011, 0.7, 0.3, 18), 0.05)]) + Field::Num(r - 0.5)),
            metal: Some(Field::Num(1.)),
            height: Some(ground * (1.6e-5 * lines) + o.cloud(0.05, 0.5, 0., 9) * 8e-5),
            ..Default::default()
        }),
        // Breath, fingers and oil: seen only in the shine.
        dull_in(r + 0.13, o.cloud(0.07, 0.62, 0.3, 4).step(0.48, 0.9) * (0.3 + 0.6 * wear)),
        o.on("tarnish", Layer { color: Some(Paint::Ramp(o.cloud(0.012, 0.7, 0.3, 11), vec![shade(tarnish, 0.72, 0.), tarnish, to(tarnish, c, 0.4)])), rough: Some(between(o.cloud(0.008, 0.7, 0., 12), r + 0.04 + 0.1 * by, r + 0.16 + 0.2 * by)), metal: Some(Field::Num(1. - 0.4 * by)), mask: Some(dull.step(0.62 - 0.36 * by - 0.12 * age, 1.12 - 0.30 * by - 0.12 * age) * (0.05 + 0.24 * age + 0.80 * by + 0.40 * age * by).min(0.92)), ..Default::default() }),
        Layer { color: one(shade(c, 0.62, 0.1)), rough: Some(Field::Num(r + 0.22)), height: Some(Field::Num(-2.5e-5)), mask: Some(o.holes(0.0042, 0.3 * age, 14).step(0.3, 0.8) * o.cloud(0.05, 0.6, 0.3, 15).step(0.5, 0.68) * 0.55), ..Default::default() },
        Layer { color: one(shade(c, 1.06, 0.05)), rough: Some(Field::Num(r + 0.14)), height: Some(Field::Num(-2.5e-5)), mask: Some(o.scratches(0.035, 0.00035, 0.12 + 0.55 * wear, 5) * 0.55), ..Default::default() },
        Layer { rough: Some(Field::Num(r + 0.2)), height: Some(Field::Num(-1.2e-5)), mask: Some(o.scratches(0.011, 0.0002, 0.1 + 0.5 * wear, 6) * 0.6), ..Default::default() },
        o.on("polished", coat(shade(c, 1.05, 0.02), (r - 0.05).max(0.16), 1., o.worn(0.0035, 0.012) * 0.85)),
        o.on("dirt", coat(h("#1f1a15"), 0.82, 0.25, o.hidden(0.02) * 0.8)),
        o.on("dirt", coat(h("#17120d"), 0.74, 0.3, o.tight())),
    ];
    // Under all that was drawn on it: a blow bends the sheet, and what shines on it bends with it.
    if wear > 0. { v.insert(1, Layer { height: Some(Field::Num(-1.4e-4 - 3.6e-4 * wear)), mask: Some(o.dents(wear)), ..Default::default() }) }
    if l.heat > 0. {
        // Straw, bronze, purple, blue, then pale again, as the steel ran hotter.
        let hot = (o.cloud(0.16, 0.5, 0.5, 16) + Field::Num(l.heat - 0.72)).step(-0.05, 0.75);
        v.insert(2, Layer { color: Some(Paint::Ramp(hot.clone(), vec![c, h("#c9a86a"), h("#a8703f"), h("#6d3f5e"), h("#38508c"), h("#7396a8"), h("#8d8f8f")])), rough: Some(Field::Num(r + 0.05)), mask: Some(hot.step(0.06, 0.3) * 0.85), ..Default::default() });
    }
    v
}

/// Copper's own rust: first a brown that is nearly black, and in the middle of that a dry green dust,
/// both lying where water sits, in the corners and under edges, and rubbed off what stands out.
fn verdigris(o: &Of, by: f64) -> Vec<Layer> {
    if by <= 0. {
        return Vec::new();
    }
    let cut = 1.0 - 0.46 * by;
    let wet = (Field::Cavity(0.012) * 0.34 + Field::mark("low") * 0.30 + Field::Ao(0.05).turned() * 0.36).most(0.40) + Field::Facing([0., 0., 1.]).step(0., 1.) * 0.05 + Field::Edge(0.006) * (-0.5 * o.0.wear);
    let place = o.cloud(0.08, 0.68, 0.2, 21) * 1.1 + Field::Num(-0.05) + wet + (o.cloud(0.0045, 0.74, 0., 24) + Field::Num(-0.5)) * 0.6;
    let dust = sum(vec![(o.cloud(0.0035, 0.74, 0., 22), 1.0), (o.cloud(0.03, 0.6, 0.3, 25), 0.5), (place.clone().step(cut, cut + 0.4), 0.35)]);
    vec![
        Layer { color: one(h("#5d4a38")), rough: Some(Field::Num(0.62)), metal: Some(Field::Num(0.6)), mask: Some(place.clone().step(cut - 0.36, cut + 0.02) * 0.8), multiply: true, ..Default::default() },
        o.on("verdigris", Layer { color: Some(Paint::Ramp(dust, vec![h("#2c322b"), h("#465247"), h("#616f63"), h("#7d8b7f"), h("#9fab9d")])), rough: Some(Field::Num(0.9)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.003, 0.7, 0., 23) * 1.6e-4), mask: Some(place.step(cut, cut + 0.24) * 0.85), ..Default::default() }),
    ]
}

/// Rust: a brown film that bleeds out thin, orange powder at the rim of each patch, and inside it a dark
/// crust with a body of its own, pitted. It starts where water stays: corners, joints, low places.
fn rust(o: &Of, by: f64) -> Vec<Layer> {
    if by <= 0. {
        return Vec::new();
    }
    // A little of it is a breath in the corners and round the rivets: it comes out onto the open metal as there is more.
    let few = (1. - by / 0.3).max(0.);
    let cut = 0.92 - 0.50 * by + 0.05 * few;
    let kept = (Field::Cavity(0.012) * 1.3 + Field::mark("low") * 0.6 + Field::Ao(0.05).turned() * 0.5).most(1.);
    let place = o.cloud(0.07, 0.70, 0.35, 31) + Field::Cavity(0.016) * 0.28 + Field::mark("low") * 0.16 + Field::Ao(0.05).turned() * 0.14 + (o.cloud(0.0045, 0.74, 0., 32) + Field::Num(-0.5)) * 0.5 + Field::Edge(0.004) * 0.05
        + if few > 0. { (kept + Field::Num(-1.)) * (0.42 * few) } else { Field::Num(0.) };
    let deep = place.clone().step(cut, cut + 0.24);
    let tone = sum(vec![(deep.clone(), -0.5), (o.cloud(0.0036, 0.76, 0.2, 33), 0.8), (o.cloud(0.035, 0.62, 0.3, 36), 0.55)]);
    vec![
        Layer { color: one(h("#7a5a45")), rough: Some(Field::Num(0.62)), metal: Some(Field::Num(0.6)), mask: Some(place.clone().step(cut - 0.24, cut + 0.02) * (0.75 - 0.3 * few)), multiply: true, ..Default::default() },
        o.on("rust", Layer {
            color: Some(Paint::Ramp(tone, vec![h("#1c120e"), h("#33201a"), h("#4b2b1e"), h("#663b25"), h("#875533")])),
            rough: Some(between(o.cloud(0.007, 0.7, 0., 37), 0.80, 0.97)),
            metal: Some(Field::Num(0.)),
            height: Some(deep * 2.4e-4 + o.cloud(0.0034, 0.74, 0., 34) * 3.0e-4),
            mask: Some(place.clone().step(cut, cut + 0.07)),
            fill: 0.7,
            ..Default::default()
        }),
        Layer { color: one(h("#170e0b")), height: Some(Field::Num(-2.0e-4)), mask: Some(place.step(cut + 0.08, cut + 0.2) * o.holes(0.0036, 0.5, 35).step(0.2, 0.7) * 0.65), ..Default::default() },
    ]
}

/// The kind asked for, of those a material has.
fn kind_of<'a>(o: &'a Of, name: &str) -> Option<&'a str> {
    o.0.kind.as_deref().filter(|k| KINDS.iter().any(|(n, all)| *n == name && all.contains(k)))
}

/// A sawn board of any tree: rings and knots, fibres, pores, the end grain where it was cut
/// across, and what sun and hands did to it since.
fn wood(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.));
    let kind = kind_of(o, "wood").unwrap_or("oak");
    // Its colour, how far apart its years are, how dark their lines, how many knots, how open its pores.
    let (own, ring, line, knots, pore) = match kind {
        "pine" => ("#b98d58", 0.0075, 1.0, 0.45, 0.1),
        "walnut" => ("#5d4230", 0.0060, 0.75, 0.12, 0.7),
        "ash" => ("#c0a077", 0.0062, 0.9, 0.12, 0.8),
        "mahogany" => ("#74402a", 0.0055, 0.45, 0.04, 0.7),
        "weathered" => ("#8a6844", 0.0068, 1., 0.35, 0.5),
        _ => ("#8d6540", 0.0055, 0.85, 0.2, 1.),
    };
    let tree = match kind { "pine" => "pine", "walnut" | "mahogany" => "finewood", "weathered" => "weathered", _ => "oak" };
    let c = l.color.unwrap_or_else(|| h(own));
    // Left out in the open: grey, and its soft wood gone from between its rings.
    let grey = if kind == "weathered" { (0.45 + l.age).min(1.) } else { (l.age - 0.5).max(0.) * 1.8 };
    let log = |k| Field::Noise(Pattern { wide: knots, share: 0.5, seed: l.seed, ..Pattern::new(k, ring * l.scale) });
    let (rings, knot, end) = (log(Kind::Rings), log(Kind::Knots), Field::Noise(Pattern::new(Kind::End, 1.)));
    let fibre = o.hair(0.0030, 40., 0.80, 0.05, 61);
    let broad = o.hair(0.022, 16., 0.62, 0.15, 67);
    let pores = o.hair(0.0012, 14., 0.6, 0., 62).step(0.60, 0.80) * pore;
    let checks = Field::Noise(Pattern { octaves: 5, rough: 0.5, warp: 0.1, stretch: [26., 1., 1.], ..o.pattern(Kind::Fibres, 0.011, 68) });
    // A crack is where that noise crosses its middle.
    let checks = checks.curve(&[[0.478, 0.], [0.497, 1.], [0.503, 1.], [0.522, 0.]]) * o.hair(0.05, 6., 0.5, 0., 69).step(0.56, 0.72);
    let r = o.rough(0.56);
    let mut v = vec![
        o.on(tree, Layer {
            color: Some(Paint::Ramp(sum(vec![(rings.clone(), 0.62 * line), (fibre.clone(), 0.62), (o.hair(0.0011, 26., 0.6, 0., 70), 0.5), (broad.clone(), 0.62), (o.cloud(0.25, 0.5, 0.3, 63), 0.25)]), vec![shade(c, 1.5, 0.05), shade(c, 1.24, 0.), c, shade(c, 0.66, 0.), shade(c, 0.36, 0.)])),
            rough: Some(sum(vec![(rings.clone(), -0.16), (o.cloud(0.06, 0.62, 0.3, 64), 0.3), (fibre.clone(), 0.18)]) + Field::Num(r - 0.5)),
            metal: Some(Field::Num(0.)),
            height: Some(rings.clone() * (1.5e-5 + 7e-4 * grey) + fibre.clone() * (8e-5 + 5e-4 * grey) + broad.clone() * 1.2e-4),
            ..Default::default()
        }),
        // Each board is of another tree, or another side of it.
        stain([0.56, 0.50, 0.46], Field::Part * 0.75),
        Layer { color: one(shade(to(c, h("#7a3f1c"), 0.35), 0.5, 0.)), rough: Some(Field::Num(r - 0.06)), mask: Some(knot * 0.72), ..Default::default() },
        Layer { color: one([0.36, 0.29, 0.25]), height: Some(Field::Num(-1.1e-4)), mask: Some(pores * 0.7), multiply: true, ..Default::default() },
        // Cut across it drinks what falls on it: darker, dull, rough.
        Layer { color: one([0.50, 0.43, 0.37]), rough: Some(Field::Num(0.88)), height: Some(o.cloud(0.0016, 0.7, 0., 60) * 2.6e-4), mask: Some(end * 0.75), multiply: true, ..Default::default() },
    ];
    if grey > 0. {
        let where_ = (o.cloud(0.22, 0.62, 0.4, 66) + (fibre.clone() + Field::Num(-0.5)) * 0.5 + (rings + Field::Num(-0.3)) * -0.25).step(0.62 - 0.75 * grey, 1.12 - 0.75 * grey) * Field::mark("broken").turned();
        v.push(o.on("weathered", Layer { color: Some(Paint::Ramp(sum(vec![(fibre, 1.05), (broad, 0.35), (log(Kind::Rings), -0.35), (o.cloud(0.09, 0.70, 0.1, 58), 0.45)]), vec![h("#2b2723"), h("#524d45"), h("#766f65"), h("#938b7f"), h("#aea698")])), rough: Some(Field::Num(0.9)), mask: Some(where_ * (0.5 + 0.4 * grey).min(0.88)), ..Default::default() }));
    }
    v.push(Layer { color: one(shade(c, 0.12, 0.2)), height: Some(Field::Num(-5e-4)), mask: Some(checks * (0.25 + 0.7 * l.age.max(grey)).min(1.)), ..Default::default() });
    // Where it broke it is as it was inside: pale, dry and all fibres.
    v.push(o.on("weathered", Layer { color: Some(Paint::Ramp(o.hair(0.0024, 30., 0.7, 0.05, 71), vec![shade(c, 0.7, 0.), shade(c, 1.35, 0.05), shade(c, 1.7, 0.1)])), rough: Some(Field::Num(0.88)), mask: Some(Field::mark("broken") * 0.9), ..Default::default() }));
    // Rubbed pale and round at the edges, polished by hands on the flats.
    v.push(Layer { color: one(to(shade(c, 1.28, 0.08), h("#b79c74"), 0.15)), rough: Some(Field::Num(r - 0.12)), mask: Some(o.worn(0.006, 0.018) * 0.6 * (Field::Num(1.) - o.held())), ..Default::default() });
    // Where hands take it, it is dark of them, and smooth.
    v.push(Layer { color: one([0.60, 0.50, 0.42]), rough: Some(Field::Num((r - 0.24).max(0.22))), mask: Some(o.held() * (0.35 + 0.5 * wear).min(0.8)), multiply: true, ..Default::default() });
    v.push(dull_in((r - 0.2).max(0.25), o.patches(0.12, 0.28 * wear, 59) * 0.6));
    v.push(Layer { color: one([0.32, 0.26, 0.21]), height: Some(Field::Num(-1.6e-4)), mask: Some(o.scratches(0.05, 0.0006, 0.35 * wear, 65) * 0.55), multiply: true, ..Default::default() });
    // Spilt, wet and dried again.
    v.push(stain(h("#86694c"), o.hair(0.05, 3.5, 0.72, 0.1, 57).step(0.62 - 0.12 * dirt, 0.92 - 0.12 * dirt) * (0.75 * dirt)));
    v.push(o.on("dirt", coat(h("#1f1812"), 0.88, 0., o.hidden(0.028) * 0.85)));
    if l.moss.unwrap_or(0.) > 0. {
        v.extend(Of(&Look { age: 0., wear: 0., dirt: 0., ..l.clone() }).aged(c, l.moss.unwrap_or(0.)));
    }
    v
}

/// The years alone, for a material of the recipe's own: [`Of::aged`] over whatever `color` is.
pub fn years(l: &Look) -> Vec<Layer> {
    let mut v = Of(l).aged(l.color.unwrap_or_else(|| h("#8b8780")), l.moss.unwrap_or(0.));
    if l.damp > 0. { v.extend(Of(l).wet(0.8)) }
    v
}

/// The coats of a material by its name.
pub fn made(name: &str, l: &Look) -> Option<Mat> {
    if let Some(layers) = super::nature::layers(name, l) { return Some(Mat { layers }) }
    let o = Of(l);
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let mut layers = match name {
        "flesh" | "fang" | "horn" | "eyeball" => crate::rig::graft::paint::coats(name, l.color, l.rough, dirt, l.seed)?,
        "steel" if kind_of(&o, "steel").is_some_and(|k| k != "bright") => {
            // A skin no thicker than a breath, made on the steel to keep it from rust: it goes where it is rubbed and where it is scratched.
            let (skin, rough) = match kind_of(&o, "steel") { Some("browned") => ("#33211a", 0.38), Some("parkerized") => ("#3d403c", 0.62), _ => ("#171a21", 0.24) };
            let c = own(skin);
            let mut v = metal(&o, "brushed", h("#b7b9bb"), 0.3, h("#4a4642"), 0.);
            let r = o.rough(rough);
            let bare = (o.worn(0.0045, 0.016) + o.held() * (0.55 * wear)).most(1.);
            // Thin before it is gone: brown or grey at the rim of what is bare.
            v.insert(if l.heat > 0. { 4 } else { 3 }, Layer {
                color: Some(Paint::Ramp(sum(vec![(o.cloud(0.09, 0.62, 0.3, 75), 0.8), (o.cloud(0.006, 0.7, 0., 76), 0.3)]) + bare.clone() * 0.6, vec![shade(c, 0.75, 0.), c, shade(c, 1.25, 0.), to(shade(c, 1.9, 0.2), h("#8a7f74"), 0.25)])),
                rough: Some(between(o.cloud(0.05, 0.6, 0.3, 77), r - 0.05, r + 0.09)), metal: Some(Field::Num(0.9)), mask: Some(bare.step(0.85, 0.3)), ..Default::default()
            });
            v.extend(rust(&o, l.rust.unwrap_or(0.12 * age)));
            v
        }
        "steel" => { let mut v = metal(&o, "brushed", own("#b7b9bb"), 0.3, h("#4a4642"), 0.); v.extend(rust(&o, l.rust.unwrap_or(0.12 * age))); v }
        // Riveted rings, four through each: the fine tile has them one by one, the picture only how they lie.
        "mail" => {
            let c = own("#8d9095");
            let r = o.rough(0.40);
            let rows = o.fine(Pattern { stretch: [1., 0.8, 1.], ..Pattern::new(Kind::Knit, 0.0072 * l.scale) });
            vec![
                o.on("mail", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.12, 0.62, 0.3, 2), 0.6), (o.cloud(0.012, 0.7, 0., 8), 0.4)]), vec![shade(c, 0.62, 0.), shade(c, 0.85, 0.), c, shade(c, 1.12, 0.)])), rough: Some(sum(vec![(o.cloud(0.09, 0.6, 0.3, 3), 0.22)]) + Field::Num(r - 0.11)), metal: Some(Field::Num(1.)), height: Some(rows.clone() * 7e-4 + o.cloud(0.06, 0.5, 0.3, 9) * 9e-4), ..Default::default() }),
                stain([0.30, 0.30, 0.31], rows.step(0.5, 0.1) * 0.8),
                // Oil and old rust where nothing rubs them off, bright where it hangs and slides.
                Layer { color: one(h("#4a3222")), rough: Some(Field::Num(r + 0.3)), metal: Some(Field::Num(0.55)), mask: Some((o.cloud(0.05, 0.66, 0.5, 11) + Field::Cavity(0.02) * 0.4).step(0.74 - 0.3 * l.rust.unwrap_or(0.4 * age), 1.02 - 0.3 * l.rust.unwrap_or(0.4 * age)) * 0.6), ..Default::default() },
                Layer { color: one(shade(c, 1.35, 0.)), rough: Some(Field::Num((r - 0.08).max(0.18))), mask: Some(o.worn(0.012, 0.03) * 0.7), ..Default::default() },
                Layer { color: one(h("#1f1a15")), rough: Some(Field::Num(0.8)), metal: Some(Field::Num(0.3)), mask: Some(o.hidden(0.03) * 0.7), ..Default::default() },
            ]
        }
        "brass" => { let mut v = metal(&o, "polished", own("#d2a95c"), 0.3, h("#6b4f26"), 0.25 + 0.3 * age); v.extend(verdigris(&o, l.rust.unwrap_or(0.18 * age))); v }
        "bronze" => { let mut v = metal(&o, "cast", own("#a87a4a"), 0.36, h("#3d2c1c"), 0.5 + 0.4 * age); v.extend(verdigris(&o, l.rust.unwrap_or(0.7 * age))); v }
        "gold" => {
            let c = own("#ffd27a");
            let mut v = metal(&o, "polished", c, 0.2, h("#9a6f2c"), 0.05);
            // It never tarnishes; the copper in it does, and blooms red in broad soft places.
            v.insert(1, Layer { color: one(to(c, h("#b06a2c"), 0.45)), mask: Some(o.cloud(0.07, 0.62, 0.4, 19).step(0.40, 0.80) * (0.2 + 0.6 * age)), ..Default::default() });
            v
        }
        "copper" => { let mut v = metal(&o, "polished", own("#dc9a7c"), 0.3, h("#6a3524"), 0.35 + 0.4 * age); v.extend(verdigris(&o, l.rust.unwrap_or(0.45 * age))); v }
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
            v.push(o.on("polished", coat(to(shade(c, 1.5, 0.), h("#9b9894"), 0.35), 0.36, 1., o.worn(0.005, 0.014) * 0.85)));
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
            let mut v = made(if l.under == "paint" { "steel" } else { &l.under }, &Look { kind: None, color: None, wear: 0.4, dirt: 0.2, rough: None, ..l.clone() })?.layers;
            // Gone at the edges and in chips with torn rims; its primer looks out all round them.
            let cut = 0.92 - 0.55 * wear;
            let rag = (o.cloud(0.02, 0.68, 0.4, 51) + Field::Num(-0.5)) * 1.3;
            let chips = (o.holes(0.024, 0.32, 52) + (o.cloud(0.009, 0.72, 0., 69) + Field::Num(-0.5)) * 1.1).step(0.15, 0.95) * o.cloud(0.10, 0.55, 0.3, 53).step(0.62 - 0.3 * wear, 0.72 - 0.3 * wear);
            let gone = (Field::Edge(0.005 + 0.008 * wear).max(Field::mark("edge") * 0.9) + rag + Field::Num(0.02)).max(chips * (cut + 0.12)).max(Field::mark("broken") * 1.2);
            let r = o.rough(0.42);
            v.push(o.on("plaster", Layer { color: one(to(shade(c, 0.9, 0.7), h("#8b7f74"), 0.6)), rough: Some(Field::Num(0.8)), metal: Some(Field::Num(0.)), height: Some(Field::Num(6e-5)), mask: Some(gone.clone().step(cut + 0.055, cut + 0.035)), fill: 0.6, ..Default::default() }));
            v.push(o.on("paint", Layer {
                color: Some(Paint::Ramp(sum(vec![(o.cloud(0.28, 0.6, 0.15, 54), 0.7), (o.cloud(0.02, 0.68, 0.2, 59), 0.35)]), vec![shade(c, 0.86, 0.03), shade(c, 0.95, 0.01), c, shade(c, 1.05, 0.03), shade(c, 1.12, 0.08)])),
                rough: Some(sum(vec![(o.cloud(0.05, 0.65, 0.4, 55), 0.26), (o.cloud(0.004, 0.6, 0., 60), 0.10)]) + Field::Num(r - 0.5)),
                metal: Some(Field::Num(0.)),
                height: Some(Field::Num(1.1e-4) + o.n(Kind::Smooth, 0.0022, 56) * 2.2e-5 + o.cloud(0.02, 0.5, 0., 65) * 7e-5),
                mask: Some(gone.clone().step(cut, cut - 0.02)),
                fill: 0.9,
                ..Default::default()
            }));
            // Chalked by the sun on top; cracked where it is old.
            v.push(Layer { color: one(to(shade(c, 1.45, 0.45), [0.6; 3], 0.12)), rough: Some(Field::Num(0.78)), mask: Some(Field::Facing([0., 0., 1.]).step(-0.2, 1.) * o.cloud(0.07, 0.72, 0.1, 66).step(0.4, 0.8) * gone.clone().step(cut, cut - 0.05) * (0.45 * age)), ..Default::default() });
            // What runs out of the bare places.
            if matches!(l.under.as_str(), "steel" | "iron" | "rust") {
                v.push(stain(h("#a56a3c"), gone.clone().step(cut - 0.26, cut) * o.cloud(0.02, 0.68, 0.2, 67).step(0.4, 0.75) * (0.75 * age)));
            }
            v.push(Layer { color: one(shade(c, 1.5, 0.35)), rough: Some(Field::Num(0.7)), mask: Some(o.scratches(0.035, 0.0004, 0.6 * wear, 57) * 0.45), ..Default::default() });
            v.push(stain(h("#7d6f5b"), o.long(0.025, [1., 1., 7.], 0.6, 0.15, 68).step(0.55, 0.85) * Field::Facing([0., 0., 1.]).step(0.6, 0.1) * (0.8 * dirt)));
            v.push(o.on("dirt", coat(h("#2c2620"), 0.88, 0., o.hidden(0.035) * 0.85)));
            v
        }
        "wood" => wood(&o),
        "leather" => {
            let c = own("#5b3a24");
            let work = Work { thread: to(shade(c, 1.7, 0.1), h("#b79c74"), 0.45), thick: 0.0011, long: 0.0036, gap: 0.0011, wide: 0.0008, seams: &[0.003], second: None, pucker: 0.0005, size: 0.022, pale: (to(shade(c, 2.0, 0.08), h("#b08a5e"), 0.3), 0.7 * wear) };
            let grain = o.fine(Pattern { warp: 0.22, ..o.pattern(Kind::Cracks, 0.0023, 81) }).step(0.0, 0.42);
            let fine = o.fine(Pattern { warp: 0.2, ..o.pattern(Kind::Cracks, 0.001, 82) }).step(0.0, 0.45);
            // Where it bends: soft wrinkles side by side, in patches; and a few long ones it was folded by.
            let bent = o.patches(0.075, 0.30 + 0.25 * age, 84);
            let line = |size: f64, st: [f64; 3], warp: f64, k| Field::Noise(Pattern { octaves: 3, rough: 0.5, warp, stretch: st, ..o.pattern(Kind::Ridge, size, k) });
            let wrinkle = line(0.0062, [5., 5., 0.8], 0.35, 83).step(0.70, 1.0) * bent.clone();
            let crease = line(0.034, [5., 5., 0.7], 0.25, 93).step(0.93, 1.0) * o.cloud(0.09, 0.55, 0.3, 94).step(0.50, 0.72);
            // Where hands and straps lie all day it is worn smooth, and dark with their grease.
            let handled = (o.patches(0.09, 0.10 + 0.35 * wear, 95) * super::sewn::handled()).max(Field::Raised { wide: 0.02, by: 1.2e-3 } * wear);
            let r = o.rough(0.52);
            let mut v = vec![
                o.on("leather", Layer {
                    color: Some(Paint::Ramp(sum(vec![(o.cloud(0.10, 0.62, 0.5, 85), 0.85), (grain.clone(), 0.18), (o.cloud(0.008, 0.72, 0., 90), 0.4)]), vec![shade(c, 0.38, 0.), shade(c, 0.66, 0.), c, shade(c, 1.35, 0.04), shade(c, 1.8, 0.1)])),
                    rough: Some(sum(vec![(grain.clone(), -0.22), (o.cloud(0.045, 0.65, 0.4, 86), 0.42)]) + Field::Num(r - 0.42)),
                    metal: Some(Field::Num(0.)),
                    height: Some(grain.clone() * 1.7e-4 + fine * 6e-5 + wrinkle.clone() * -1.5e-4 + crease.clone() * -3.0e-4 + o.cloud(0.02, 0.5, 0.2, 87) * 4e-4),
                    ..Default::default()
                }),
                stain([0.42, 0.37, 0.34], grain.step(0.55, 0.) * 0.45),
                // No hide is of one grain: belly is finer than back.
                o.on("skin", Layer { mask: Some(o.cloud(0.13, 0.60, 0.4, 96).step(0.48, 0.72) * 0.75), ..Default::default() }),
                stain([0.55, 0.48, 0.44], wrinkle * 0.5),
                stain([0.42, 0.36, 0.33], crease * 0.6),
                o.on("none", Layer { color: one([0.62, 0.56, 0.52]), multiply: true, mask: Some(handled.clone() * 0.55), ..Default::default() }),
                dull_in(r - 0.17, handled * 0.8),
                // Dry and cracked with age, the pale hide showing through.
                Layer { color: one(to(shade(c, 1.9, 0.2), h("#a5805a"), 0.4)), rough: Some(Field::Num(r + 0.25)), height: Some(Field::Num(-1.4e-4)), mask: Some(Field::Noise(Pattern { octaves: 5, rough: 0.6, warp: 0.4, ..o.pattern(Kind::Ridge, 0.012, 91) }).step(0.94, 0.99) * o.patches(0.07, 0.30 * age, 92) * 0.7), ..Default::default() },
                // Rubbed pale where it is bent and handled, and shining there.
                Layer { color: one(to(shade(c, 2.0, 0.08), h("#b08a5e"), 0.3)), rough: Some(Field::Num(r - 0.1)), mask: Some(o.worn(0.010, 0.02) * 0.75 * super::sewn::loose()), ..Default::default() },
                Layer { color: one(shade(c, 1.6, 0.1)), rough: Some(Field::Num(r + 0.12)), mask: Some(o.patches(0.06, 0.22 * wear, 88) * 0.5 * super::sewn::handled()), ..Default::default() },
                Layer { color: one(shade(c, 1.7, 0.15)), rough: Some(Field::Num(r + 0.18)), mask: Some(o.scratches(0.022, 0.0004, 0.55 * wear, 89) * 0.5), ..Default::default() },
                o.on("dirt", coat(shade(to(c, h(DIRT), 0.6), 0.32, 0.1), 0.85, 0., o.hidden(0.022) * 0.85)),
            ];
            v.extend(super::sewn::coats(&work, [0.35, 0.32, 0.3]));
            v
        }
        "cloth" => {
            let c = own("#5d6147");
            let denim = l.weave == "denim";
            let work = Work { thread: if denim { h("#b98544") } else { shade(c, 1.12, 0.) }, thick: if denim { 0.0011 } else { 0.0008 }, long: 0.0024, gap: 0.0008, wide: if denim { 0.0007 } else { 0.0005 }, seams: if denim { &[0.0025, 0.0085] } else { &[0.0025] }, second: denim.then_some(0.006), pucker: 0.0009, size: 0.014, pale: (shade(c, 1.6, 0.3), (0.25 + 0.75 * wear) * if denim { 1. } else { 0.5 }) };
            let kind = |k, size: f64, over: u32| o.fine(Pattern { octaves: over, ..Pattern::new(k, size * l.scale) });
            let (weave, up, deep, second) = match l.weave.as_str() {
                "twill" => (kind(Kind::Weave, 0.0011, 2), kind(Kind::Warp, 0.0011, 2), 1.9e-4, shade(c, 0.82, 0.)),
                "denim" => (kind(Kind::Weave, 0.0011, 3), kind(Kind::Warp, 0.0011, 3), 2.1e-4, to(c, h("#c9cbc8"), 0.32)),
                "knit" => (o.fine(Pattern { stretch: [1., 0.8, 1.], ..Pattern::new(Kind::Knit, 0.0042 * l.scale) }), Field::Num(1.), 9e-4, c),
                _ => (kind(Kind::Weave, 0.0011, 1), kind(Kind::Warp, 0.0011, 1), 1.8e-4, shade(c, 0.88, 0.)),
            };
            // Thicker and thinner yarn, and no two threads dyed alike: what cloth shows from too far to see its threads.
            let slub = |x: f64, y: f64, z: f64, k| Field::Noise(Pattern { octaves: 4, rough: 0.7, stretch: [x, y, z], ..o.pattern(Kind::Fbm, 0.0024, k) });
            let slubs = sum(vec![(slub(1., 1., 14., 92), 0.7), (slub(14., 14., 1., 95), 0.7)]);
            let fuzz = o.cloud(0.0016, 0.75, 0., 96);
            let r = o.rough(0.88);
            let mut v = vec![
                o.on(match l.weave.as_str() { "twill" => "twill", "denim" => "denim", "knit" => "knit", _ => "linen" }, Layer { color: one(second), rough: Some(between(o.cloud(0.05, 0.6, 0.2, 97), r - 0.07, r + 0.07)), metal: Some(Field::Num(0.)), height: Some(weave.clone() * deep + slubs.clone() * 2.2e-4 + o.cloud(0.04, 0.5, 0.3, 91) * 5e-4 + fuzz.clone() * 8e-5), ..Default::default() }),
                Layer { color: one(c), mask: Some(up), ..Default::default() },
                // Between the threads it is dark.
                stain([0.36, 0.36, 0.38], weave.step(0.62, 0.15) * 0.85),
                stain([0.6, 0.6, 0.62], slubs.clone().step(0.42, 0.05) * 0.38),
                Layer { color: one(shade(c, 1.45, 0.1)), mask: Some(slubs.step(0.58, 0.95) * 0.45), ..Default::default() },
                stain([0.72, 0.71, 0.70], fuzz.step(0.5, 0.2) * 0.6),
                // Uneven from use; new cloth is even.
                stain([0.78, 0.765, 0.745], o.cloud(0.16, 0.62, 0.6, 93).step(0.42, 0.9) * (0.2 + 0.6 * age)),
                stain(h("#b09c7e"), (o.cloud(0.14, 0.60, 0.4, 98) + (o.cloud(0.008, 0.7, 0., 99) + Field::Num(-0.5)) * 0.3).step(0.80 - 0.25 * dirt, 1.05 - 0.2 * dirt) * (0.7 * dirt) * super::sewn::handled()),
                // Washed and rubbed pale on what stands out.
                Layer { color: one(to(shade(c, 1.35, 0.25), h("#a9a59c"), 0.15)), rough: Some(Field::Num(r + 0.06)), mask: Some(((o.worn(0.012, 0.02) * 0.6 + o.cloud(0.13, 0.6, 0.4, 94).step(0.56, 0.86) * (0.35 * wear)) * super::sewn::loose()).max(Field::Raised { wide: 0.012, by: 5e-4 } * (0.55 * wear) * super::sewn::handled().step(0.3, 1.))), ..Default::default() },
                stain(h("#6d6353"), o.hidden(0.035) * 0.85),
            ];
            v.extend(super::sewn::coats(&work, [0.42, 0.42, 0.44]));
            v
        }
        // Threads too fine to see: what shows is the shine, a little uneven along the warp, and what lies in the folds.
        "silk" | "satin" => {
            let satin = name == "satin";
            let c = own(if satin { "#e9e4da" } else { "#d9d0bf" });
            let r = o.rough(if satin { 0.30 } else { 0.42 });
            let along = |x: f64, z: f64, size: f64, k| Field::Noise(Pattern { octaves: 3, rough: 0.6, stretch: [x, x, z], ..o.pattern(Kind::Fbm, size, k) });
            let warp = along(1., 16., 0.0016, 192);
            let slub = along(1., 26., 0.004, 195);
            let deep = if satin { 1.2e-5 } else { 3.5e-5 };
            vec![
                o.on("satin", Layer { color: one(c), rough: Some(between(o.cloud(0.06, 0.6, 0.3, 197), r - 0.04, r + 0.05)), metal: Some(Field::Num(0.)), height: Some(warp.clone() * deep + slub.clone() * (deep * 1.5)), ..Default::default() }),
                stain([0.93, 0.93, 0.94], warp.step(0.6, 0.35) * if satin { 0.35 } else { 0.7 }),
                stain([0.88, 0.87, 0.85], slub.step(0.66, 0.5) * if satin { 0.12 } else { 0.45 }),
                stain([0.80, 0.78, 0.74], o.cloud(0.2, 0.6, 0.6, 193).step(0.45, 0.85) * (0.5 * age)),
                stain(h("#a08a68"), o.cloud(0.14, 0.60, 0.4, 198).step(0.80 - 0.25 * dirt, 1.05 - 0.2 * dirt) * (0.6 * dirt)),
                Layer { rough: Some(Field::Num(r + 0.16)), mask: Some(o.worn(0.012, 0.02) * (0.6 * wear)), ..Default::default() },
                stain(h("#8d8474"), o.hidden(0.03) * 0.6),
            ]
        }
        "skin" => {
            let c = own("#c4947a");
            let r = o.rough(0.46);
            let pores = o.fine(o.pattern(Kind::Cracks, 0.0013, 101)).step(0.03, 0.4);
            // The dead skin on top is thin, grey and yellow; the blood under it is red, and nearer in some places.
            let top = shade(c, 1.0, 0.16);
            // What it wanders to was seen on fair skin; on a darker one each is as much darker.
            let as_dark = ((0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]) / 0.34).min(1.);
            let tone = |s: &str| h(s).map(|x| x * as_dark);
            let blood = sum(vec![(o.fbm(0.05, 102), 0.7), (o.cloud(0.011, 0.62, 0.3, 108), 0.45), (o.cloud(0.0024, 0.6, 0., 110), 0.25)]);
            // Oil comes up in patches; between them it is dry.
            let oil = sum(vec![(o.fbm(0.06, 103), 0.8), (o.cloud(0.014, 0.62, 0.2, 111), 0.5)]);
            vec![
                o.on("skin", Layer {
                    color: Some(Paint::Ramp(blood, vec![to(top, tone("#8f3527"), 0.42), to(top, tone("#a34a38"), 0.17), top, to(top, tone("#d9bb8c"), 0.16), to(top, tone("#e6cfae"), 0.32)])),
                    rough: Some(between(oil.clone().step(0.68, 0.34), r - 0.17, r + 0.10) + (o.cloud(0.0034, 0.68, 0., 109) + Field::Num(-0.5)) * 0.22),
                    metal: Some(Field::Num(0.)),
                    height: Some(pores.clone() * 9e-5 + o.fbm(0.012, 104) * 1.6e-4 + o.cloud(0.0036, 0.6, 0.2, 112) * 9e-5),
                    ..Default::default()
                }),
                stain([0.82, 0.66, 0.6], pores.step(0.5, 0.) * 0.4),
                // Blood nearer the skin where it is thin, and in its folds.
                Layer { color: one(to(top, tone("#a03c2e"), 0.45)), mask: Some((Field::Thin(0.02) * 0.45 + Field::Cavity(0.02) * 0.4).step(0., 1.2)), ..Default::default() },
                // Threads of it, and small red places.
                Layer { color: one(to(top, tone("#9c3a33"), 0.5)), mask: Some(o.grit(0.0032, 0.35, 113).step(0.40, 0.20) * o.cloud(0.03, 0.55, 0.3, 105).step(0.46, 0.70) * 0.34), ..Default::default() },
                // Freckles and what the sun left: of every size, most of them faint.
                Layer { color: one(to(c, h("#5a3019"), 0.55)), mask: Some(Field::Noise(Pattern { share: 0.20, warp: 0.35, seed: l.seed + 106, ..Pattern::new(Kind::Spots, 0.006) }).step(0., 0.9) * o.cloud(0.05, 0.6, 0.3, 107).step(0.40, 0.75) * (0.55 * wear)), ..Default::default() },
                stain(h("#8f6a58"), o.grime(0.02) * 0.7),
            ]
        }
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
            let c = own("#865245");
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
                    color: Some(Paint::Ramp(sum(vec![(own_tone.clone(), 0.62), (o.cloud(0.06, 0.7, 0.4, 444), 0.65), (o.cloud(0.006, 0.72, 0., 445), 0.35)]), vec![shade(c, 0.42, 0.1), shade(c, 0.72, 0.), c, shade(c, 1.30, 0.04), shade(c, 1.55, 0.16)])),
                    rough: Some(between(o.cloud(0.02, 0.7, 0., 446), o.rough(0.82) - 0.1, o.rough(0.82) + 0.12)),
                    mask: Some(on.clone()),
                    ..Default::default()
                }),
                // One in eight stood nearest the fire.
                Layer { color: one(to(shade(c, 0.34, 0.25), h("#3a2c30"), 0.4)), rough: Some(Field::Num(o.rough(0.82) - 0.2)), mask: Some(own_tone.step(0.875, 0.88) * on.clone() * o.cloud(0.05, 0.6, 0.3, 457).step(0.25, 0.6) * 0.75), ..Default::default() },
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
            vec![
                o.on("glaze", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.5, 0.4, 792), 0.9), (o.cloud(0.02, 0.5, 0.2, 793), 0.2)]), vec![shade(c, 0.9, 0.), c, shade(c, 1.05, 0.05)])), rough: Some(between(o.cloud(0.05, 0.55, 0.3, 794), r - 0.03, r + 0.05)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.06, 0.4, 0., 795) * 1.2e-4), ..Default::default() }),
                // Years: hairs in the glaze, with what got into them.
                Layer { color: one([0.45, 0.38, 0.31]), rough: Some(Field::Num(r + 0.1)), height: Some(Field::Num(-1.2e-5)), mask: Some(craze * o.cloud(0.09, 0.55, 0.3, 796).step(0.50, 0.66) * (0.8 * age).min(0.8)), multiply: true, ..Default::default() },
                // Rubbed dull where it is touched, chipped to the clay or the wood on its edges.
                Layer { rough: Some(Field::Num(r + 0.22)), mask: Some((o.worn(0.004, 0.02) * 0.6).max(o.scratches(0.03, 0.00025, 0.35 * wear, 797) * 0.4)), ..Default::default() },
                o.on("clay", Layer { color: one(h(if dark { "#2a1c14" } else { "#cbb79c" })), rough: Some(Field::Num(0.88)), height: Some(Field::Num(-3e-4)), mask: Some((Field::Edge(0.004) * o.cloud(0.03, 0.66, 0.3, 798).step(0.84 - 0.2 * wear, 0.88 - 0.2 * wear)).step(0.4, 0.55).max(Field::mark("broken")) * (wear * 2.).min(1.)), ..Default::default() }),
                coat(h("#51463a"), 0.8, 0., (o.hidden(0.02) * 0.6).max(Field::Cavity(0.01).step(0.3, 1.) * (o.cloud(0.02, 0.65, 0.3, 799) * (0.6 * dirt)))),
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
        for n in NAMES {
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

//! Materials ready made: what steel, wood, leather or cloth looks like close to and worn, each a
//! few coats an agent can add its own to. Sizes are the real ones, in metres, so a thing twice as
//! large gets more grain and not larger grain.

use super::field::{Field, Kind, Pattern};
use super::paint::{between, light};
use super::{Layer, Mat, Paint, Rgb};

/// What every ready material may be told. `None` and 1 are its own way.
#[derive(Debug, Clone)]
pub struct Look {
    pub color: Option<Rgb>,
    /// 0 is new, 1 much used.
    pub wear: f64,
    pub dirt: f64,
    pub rough: Option<f64>,
    /// How large its grain is, times the real one.
    pub scale: f64,
    pub seed: u32,
    /// Rust on iron and steel.
    pub rust: f64,
    /// Cloth: plain, twill, denim or knit.
    pub weave: String,
    /// What shows where paint is gone: another material's name.
    pub under: String,
}

impl Default for Look {
    fn default() -> Look {
        Look { color: None, wear: 0.4, dirt: 0.4, rough: None, scale: 1., seed: 1, rust: 0., weave: "plain".into(), under: "steel".into() }
    }
}

pub const NAMES: [&str; 16] = ["steel", "iron", "brass", "gold", "copper", "paint", "wood", "leather", "cloth", "skin", "stone", "clay", "plastic", "rubber", "bone", "hair"];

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

impl Of<'_> {
    fn n(&self, kind: Kind, size: f64, k: u32) -> Field {
        Field::noise(kind, size * self.0.scale, self.0.seed.wrapping_mul(97).wrapping_add(k))
    }

    fn fbm(&self, size: f64, k: u32) -> Field {
        self.n(Kind::Fbm, size, k)
    }

    fn fibres(&self, size: f64, long: f64, k: u32) -> Field {
        Field::Noise(Pattern { stretch: [long, 1., 1.], octaves: 3, seed: self.0.seed.wrapping_mul(97).wrapping_add(k), ..Pattern::new(Kind::Fibres, size * self.0.scale) })
    }

    fn scratches(&self, size: f64, wide: f64, share: f64, k: u32) -> Field {
        Field::Noise(Pattern { wide, share, seed: self.0.seed.wrapping_mul(97).wrapping_add(k), ..Pattern::new(Kind::Scratches, size * self.0.scale) })
    }

    /// Edges rubbed: wide where the noise lets it, gone where it does not; none at wear 0.
    fn rubbed(&self, wide: f64, patch: f64) -> Field {
        let w = self.0.wear.clamp(0., 1.);
        let cut = 0.95 - 0.6 * w;
        (Field::Edge(wide * (0.6 + 0.8 * w)) + self.fbm(patch, 71) * 0.7 + Field::Num(-0.35)).step(cut, cut + 0.22) * Field::Num((w * 3.).min(1.))
    }

    /// What gathers in corners, unevenly.
    fn grime(&self, wide: f64) -> Field {
        (Field::Cavity(wide) + Field::Sunk { wide: 0.004, by: 0.0004 } * 0.35 + self.fbm(0.03, 72) * 0.5 + Field::Num(-0.3)).step(0.08, 0.75) * Field::Num(self.0.dirt.clamp(0., 1.))
    }

    fn rough(&self, own: f64) -> f64 {
        self.0.rough.unwrap_or(own)
    }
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

/// A bright metal: brushed along each part, scratched, bright at its edges and dull in its corners.
fn metal(o: &Of, c: Rgb, rough: f64, dull: Rgb) -> Vec<Layer> {
    let l = o.0;
    let brushed = o.fibres(0.0009, 90., 1);
    let r = o.rough(rough);
    vec![
        Layer {
            color: Some(Paint::Ramp(o.fbm(0.05, 2) * 0.6 + brushed.clone() * 0.4, vec![shade(c, 0.74, 0.), shade(c, 1.06, 0.)])),
            rough: Some(between(o.fbm(0.035, 3), r - 0.09, r + 0.13) + brushed.clone() * 0.1),
            metal: Some(Field::Num(1.)),
            height: Some(brushed * 2.2e-5),
            ..Default::default()
        },
        // Handled: dull patches with soft borders.
        coat(shade(c, 0.6, 0.2), r + 0.24, 1., o.fbm(0.07, 4).step(0.5, 0.78) * (0.25 + 0.5 * l.wear)),
        Layer { color: one(shade(c, 1.25, 0.2)), rough: Some(Field::Num(r + 0.12)), height: Some(Field::Num(-2.5e-5)), mask: Some(o.scratches(0.028, 0.00035, 0.15 + 0.6 * l.wear, 5) * 0.8), ..Default::default() },
        Layer { rough: Some(Field::Num(r + 0.2)), height: Some(Field::Num(-1.2e-5)), mask: Some(o.scratches(0.009, 0.0002, 0.1 + 0.5 * l.wear, 6) * 0.7), ..Default::default() },
        coat(shade(c, 1.35, 0.1), (r - 0.1).max(0.12), 1., o.rubbed(0.0035, 0.012)),
        coat(dull, 0.78, 0.35, o.grime(0.012)),
    ]
}

fn rust(o: &Of, by: f64) -> Vec<Layer> {
    if by <= 0. {
        return Vec::new();
    }
    let cut = 0.86 - 0.5 * by;
    let where_ = (o.fbm(0.045, 31) + Field::Cavity(0.015) * 0.35 + o.fbm(0.006, 32) * 0.25 + Field::Num(-0.12)).step(cut, cut + 0.16);
    vec![Layer {
        color: Some(Paint::Ramp(o.fbm(0.007, 33), vec![h("#2e1510"), h("#6b3216"), h("#a5602a")])),
        rough: Some(Field::Num(0.88)),
        metal: Some(Field::Num(0.05)),
        height: Some(o.fbm(0.002, 34) * 1.6e-4),
        mask: Some(where_),
        fill: 0.6,
        ..Default::default()
    }]
}

/// The coats of a material by its name.
pub fn made(name: &str, l: &Look) -> Option<Mat> {
    let o = Of(l);
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    let (wear, dirt) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.));
    let layers = match name {
        "steel" => { let mut v = metal(&o, own("#b9bbbe"), 0.3, h("#26221e")); v.extend(rust(&o, l.rust)); v }
        "brass" => metal(&o, own("#d0a85a"), 0.3, h("#3a2f1a")),
        "gold" => metal(&o, own("#ffd27a"), 0.22, h("#4a3214")),
        "copper" => metal(&o, own("#dc9a7c"), 0.32, h("#2f4a40")),
        "iron" => {
            let c = own("#6a6a6c");
            let hammered = Field::Noise(Pattern { octaves: 1, seed: l.seed + 40, ..Pattern::new(Kind::Cells, 0.013 * l.scale) });
            let mut v = vec![
                Layer {
                    color: Some(Paint::Ramp(o.fbm(0.03, 41) * 0.7 + o.fbm(0.004, 42) * 0.3, vec![shade(c, 0.45, 0.), shade(c, 1.05, 0.)])),
                    rough: Some(between(o.fbm(0.012, 43), o.rough(0.56) - 0.12, o.rough(0.56) + 0.14)),
                    metal: Some(Field::Num(0.95)),
                    height: Some(hammered * 2.6e-4 + o.fbm(0.0035, 44) * 7e-5),
                    ..Default::default()
                },
                coat(shade(c, 2.1, 0.), 0.36, 1., (Field::Raised { wide: 0.008, by: 1.4e-4 } * o.fbm(0.02, 45)).step(0.2, 0.7) * (0.55 * wear)),
                coat(h("#a9abad"), 0.3, 1., o.rubbed(0.005, 0.014)),
                coat(h("#1c1815"), 0.85, 0.3, o.grime(0.012)),
            ];
            v.extend(rust(&o, l.rust));
            v
        }
        "paint" => {
            let c = own("#5b6b4a");
            let mut v = made(if l.under == "paint" { "steel" } else { &l.under }, &Look { color: None, wear: 0.4, dirt: 0.2, rough: None, ..l.clone() })?.layers;
            // Gone at the edges and in a few chips; what is left is a coat with a rim.
            let cut = 0.92 - 0.55 * wear;
            let gone = (Field::Edge(0.004 + 0.007 * wear) + (o.fbm(0.014, 51) + Field::Num(-0.5)) * 1.1).step(cut, cut + 0.07).max(o.n(Kind::Spots, 0.022, 52).step(0.45, 0.6) * o.fbm(0.05, 53).step(0.62 - 0.2 * wear, 0.7 - 0.2 * wear));
            let r = o.rough(0.46);
            v.push(Layer {
                color: Some(Paint::Ramp(o.fbm(0.08, 54), vec![shade(c, 0.86, 0.04), shade(c, 1.12, 0.06)])),
                rough: Some(between(o.fbm(0.03, 55), r - 0.07, r + 0.12)),
                metal: Some(Field::Num(0.)),
                height: Some(Field::Num(9e-5) + o.fbm(0.0018, 56) * 2e-5),
                mask: Some(gone.turned()),
                fill: 0.85,
                ..Default::default()
            });
            v.push(coat(h("#2c2620"), 0.86, 0., o.grime(0.02) * 0.85));
            v.push(Layer { color: one(shade(c, 1.5, 0.35)), rough: Some(Field::Num(0.7)), mask: Some(o.scratches(0.03, 0.0004, 0.6 * wear, 57) * 0.45), ..Default::default() });
            v
        }
        "wood" => {
            let c = own("#8d6038");
            let rings = Field::Noise(Pattern { share: 0.5, seed: l.seed, ..Pattern::new(Kind::Wood, 0.0065 * l.scale) });
            let grain = o.fibres(0.0016, 28., 61);
            let pores = o.fibres(0.0007, 14., 62).step(0.6, 0.78);
            vec![
                Layer {
                    color: Some(Paint::Ramp(rings.clone() * 0.62 + grain.clone() * 0.3 + o.fbm(0.12, 63) * 0.12, vec![shade(c, 1.4, 0.), c, shade(c, 0.3, 0.)])),
                    rough: Some(between(rings.clone(), o.rough(0.62), o.rough(0.62) - 0.12) + o.fbm(0.04, 64) * 0.1),
                    metal: Some(Field::Num(0.)),
                    height: Some(rings * -1.1e-4 + grain.clone() * 9e-5),
                    ..Default::default()
                },
                // Not a value alone: each part is of another tree.
                stain([0.52, 0.47, 0.44], Field::Part * 0.8),
                // Weathered grey where the sun and rain got to it.
                Layer { color: one(to(shade(c, 1.1, 0.75), h("#9a9388"), 0.4)), rough: Some(Field::Num(0.78)), mask: Some((o.fbm(0.11, 66) + grain * 0.35 + Field::Num(-0.18)).step(0.45, 0.85) * (0.6 * wear)), ..Default::default() },
                Layer { color: one([0.42, 0.36, 0.32]), height: Some(Field::Num(-6e-5)), mask: Some(pores * 0.55), multiply: true, ..Default::default() },
                Layer { color: one(to(shade(c, 1.75, 0.25), h("#c9b28c"), 0.25)), rough: Some(Field::Num(0.72)), mask: Some(o.rubbed(0.007, 0.018) * 0.7), ..Default::default() },
                stain(h("#54402f"), o.grime(0.02)),
                Layer { color: one([0.3, 0.24, 0.2]), height: Some(Field::Num(-1.5e-4)), mask: Some(o.scratches(0.05, 0.0006, 0.35 * wear, 65) * 0.6), multiply: true, ..Default::default() },
            ]
        }
        "leather" => {
            let c = own("#5b3a24");
            let grain = o.n(Kind::Cracks, 0.0021, 81).step(0.02, 0.4);
            let fine = o.n(Kind::Cracks, 0.0009, 82).step(0.02, 0.45);
            // Where it folds: long soft creases, a few together.
            let crease = Field::Noise(Pattern { octaves: 2, stretch: [2.2, 2.2, 0.8], seed: l.seed + 83, ..Pattern::new(Kind::Ridge, 0.014 * l.scale) }).step(0.72, 1.0) * o.fbm(0.06, 84).step(0.45, 0.75);
            let r = o.rough(0.5);
            vec![
                Layer {
                    color: Some(Paint::Ramp(o.fbm(0.07, 85) * 0.7 + grain.clone() * 0.3, vec![shade(c, 0.62, 0.), c, shade(c, 1.28, 0.05)])),
                    rough: Some(between(grain.clone(), r + 0.14, r - 0.05) + (o.fbm(0.05, 86) + Field::Num(-0.5)) * 0.18),
                    metal: Some(Field::Num(0.)),
                    height: Some(grain * 1.3e-4 + fine * 4e-5 + crease.clone() * -2.2e-4 + o.fbm(0.018, 87) * 2.4e-4),
                    ..Default::default()
                },
                stain([0.6, 0.55, 0.52], crease * 0.45),
                // Rubbed pale where it is bent and handled.
                Layer { color: one(to(shade(c, 2.1, 0.12), h("#b08a5e"), 0.3)), rough: Some(Field::Num(r + 0.14)), mask: Some((o.rubbed(0.012, 0.02) + (o.fbm(0.05, 88) * Field::Edge(0.03)).step(0.25, 0.8) * (0.7 * wear)) * 0.75), ..Default::default() },
                Layer { color: one(shade(c, 1.7, 0.15)), rough: Some(Field::Num(r + 0.18)), mask: Some(o.scratches(0.02, 0.0004, 0.5 * wear, 89) * 0.5), ..Default::default() },
                stain(h("#3d3029"), o.grime(0.018)),
            ]
        }
        "cloth" => {
            let c = own("#5d6147");
            let kind = |k, size: f64, over: u32| Field::Noise(Pattern { octaves: over, ..Pattern::new(k, size * l.scale) });
            let (weave, up, deep, second) = match l.weave.as_str() {
                "twill" => (kind(Kind::Weave, 0.0011, 2), kind(Kind::Warp, 0.0011, 2), 1.7e-4, shade(c, 0.82, 0.)),
                "denim" => (kind(Kind::Weave, 0.0011, 3), kind(Kind::Warp, 0.0011, 3), 1.9e-4, to(c, h("#c9cbc8"), 0.45)),
                "knit" => (Field::Noise(Pattern { stretch: [1., 0.8, 1.], ..Pattern::new(Kind::Knit, 0.0042 * l.scale) }), Field::Num(1.), 9e-4, c),
                _ => (kind(Kind::Weave, 0.0011, 1), kind(Kind::Warp, 0.0011, 1), 1.6e-4, shade(c, 0.88, 0.)),
            };
            // Thicker and thinner yarn: what cloth shows from too far to see its threads.
            let slub = |x: f64, y: f64, z: f64, k| Field::Noise(Pattern { octaves: 3, stretch: [x, y, z], seed: l.seed + k, ..Pattern::new(Kind::Fbm, 0.0022 * l.scale) });
            let slubs = (slub(1., 1., 9., 92) + slub(9., 9., 1., 95)) * 0.5;
            let r = o.rough(0.86);
            vec![
                Layer { color: one(second), rough: Some(Field::Num(r)), metal: Some(Field::Num(0.)), height: Some(weave.clone() * deep + slubs.clone() * 1.6e-4 + o.fbm(0.03, 91) * 3e-4), ..Default::default() },
                Layer { color: one(c), mask: Some(up), ..Default::default() },
                // Between the threads it is dark; no two threads are dyed alike.
                stain([0.4, 0.4, 0.42], weave.step(0.62, 0.15) * 0.8),
                stain([0.66, 0.66, 0.68], slubs.step(0.45, 0.72) * 0.4),
                // Uneven from use; new cloth is even.
                stain([0.8, 0.79, 0.77], o.fbm(0.09, 93).step(0.35, 0.8) * (0.15 + 0.6 * dirt)),
                // Washed and rubbed pale on what stands out.
                Layer { color: one(shade(c, 1.65, 0.3)), rough: Some(Field::Num(r + 0.05)), mask: Some((o.rubbed(0.012, 0.02) * 0.6 + o.fbm(0.13, 94).step(0.55, 0.85) * (0.3 * wear)).max(Field::Raised { wide: 0.012, by: 5e-4 } * (0.6 * wear))), ..Default::default() },
                stain(h("#8a8072"), o.grime(0.03) * 0.8),
            ]
        }
        "skin" => {
            let c = own("#c68a6b");
            let pores = o.n(Kind::Cracks, 0.0013, 101).step(0.03, 0.4);
            vec![
                Layer {
                    color: Some(Paint::Ramp(o.fbm(0.045, 102), vec![to(c, h("#8a3f30"), 0.22), c, to(c, h("#e8c9a0"), 0.18)])),
                    rough: Some(between(o.fbm(0.03, 103), o.rough(0.46) - 0.06, o.rough(0.46) + 0.12)),
                    metal: Some(Field::Num(0.)),
                    height: Some(pores.clone() * 6e-5 + o.fbm(0.012, 104) * 1.2e-4),
                    ..Default::default()
                },
                stain([0.82, 0.66, 0.6], pores.step(0.5, 0.) * 0.4),
                // Blood nearer the skin where it is thin, and in its folds.
                Layer { color: one(to(c, h("#a03c2e"), 0.5)), mask: Some((Field::Thin(0.02) * 0.45 + Field::Cavity(0.02) * 0.4 + o.fbm(0.02, 105).step(0.55, 0.8) * 0.25).step(0., 1.2)), ..Default::default() },
                Layer { color: one(to(c, h("#4a2415"), 0.55)), mask: Some(Field::Noise(Pattern { share: 0.14, seed: l.seed + 106, ..Pattern::new(Kind::Spots, 0.007) }) * (0.5 * wear)), ..Default::default() },
                stain(h("#8f6a58"), o.grime(0.02) * 0.7),
            ]
        }
        "stone" | "clay" => {
            let c = own(if name == "stone" { "#8b8780" } else { "#a4583a" });
            let bumps = o.fbm(0.05, 111) * 1.1e-3 + o.fbm(0.006, 112) * 3e-4;
            let holes = Field::Noise(Pattern { share: 0.5, seed: l.seed + 113, ..Pattern::new(Kind::Spots, 0.009 * l.scale) });
            let k = if name == "stone" { 1. } else { 0.35 };
            vec![
                Layer {
                    color: Some(Paint::Ramp(o.fbm(0.06, 114) * 0.65 + o.fbm(0.004, 115) * 0.35, vec![shade(c, 0.6, 0.), c, shade(c, 1.4, 0.1)])),
                    rough: Some(between(o.fbm(0.02, 116), o.rough(0.84) - 0.1, o.rough(0.84) + 0.1)),
                    metal: Some(Field::Num(0.)),
                    height: Some(bumps * k + holes.clone() * (-6e-4 * k)),
                    ..Default::default()
                },
                stain([0.5, 0.48, 0.45], holes * 0.7),
                Layer { color: one(shade(c, 1.65, 0.1)), rough: Some(Field::Num(0.9)), mask: Some(o.rubbed(0.012, 0.02) * 0.7), ..Default::default() },
                stain(h("#5b554a"), o.grime(0.04)),
            ]
        }
        "plastic" | "rubber" => {
            let c = own(if name == "plastic" { "#2f3337" } else { "#1f1f20" });
            let r = o.rough(if name == "plastic" { 0.42 } else { 0.8 });
            vec![
                Layer { color: Some(Paint::Ramp(o.fbm(0.08, 121), vec![shade(c, 0.9, 0.), shade(c, 1.12, 0.)])), rough: Some(between(o.fbm(0.03, 122), r - 0.05, r + 0.1)), metal: Some(Field::Num(0.)), height: Some(o.fbm(0.0012, 123) * 3e-5), ..Default::default() },
                Layer { color: one(to(shade(c, 1.8, 0.3), h("#8a8a88"), 0.12)), rough: Some(Field::Num(r + 0.18)), mask: Some(o.rubbed(0.004, 0.01) * 0.75), ..Default::default() },
                Layer { rough: Some(Field::Num(r + 0.25)), color: one(shade(c, 1.4, 0.2)), height: Some(Field::Num(-2e-5)), mask: Some(o.scratches(0.02, 0.0003, 0.6 * wear, 124) * 0.6), ..Default::default() },
                coat(h("#6b6256"), 0.9, 0., (o.grime(0.015) + o.fbm(0.05, 125).step(0.6, 0.9) * (0.25 * dirt)) * 0.6),
            ]
        }
        "bone" => {
            let c = own("#d9cba8");
            vec![
                Layer { color: Some(Paint::Ramp(o.fbm(0.03, 131) * 0.6 + o.fibres(0.002, 12., 132) * 0.4, vec![shade(c, 0.6, 0.), c, shade(c, 1.12, 0.)])), rough: Some(Field::Num(o.rough(0.55))), metal: Some(Field::Num(0.)), height: Some(o.fibres(0.002, 12., 132) * 9e-5), ..Default::default() },
                stain([0.35, 0.26, 0.18], o.n(Kind::Cracks, 0.02, 133).step(0.05, 0.) * 0.8),
                stain(h("#6b5236"), o.grime(0.02)),
            ]
        }
        "hair" => {
            let c = own("#3a2618");
            let strands = Field::Noise(Pattern { stretch: [1., 40., 1.], octaves: 4, seed: l.seed, ..Pattern::new(Kind::Fbm, 0.0022 * l.scale) });
            vec![
                Layer { color: Some(Paint::Ramp(strands.clone(), vec![shade(c, 0.35, 0.), c, shade(c, 2.2, 0.)])), rough: Some(Field::Num(o.rough(0.48))), metal: Some(Field::Num(0.)), height: Some(strands * 4e-4), ..Default::default() },
                stain([0.4, 0.38, 0.36], Field::Cavity(0.02) * 0.8),
            ]
        }
        _ => return None,
    };
    Some(Mat { layers })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_name_is_made() {
        for n in NAMES {
            assert!(!made(n, &Look::default()).unwrap_or_else(|| panic!("{n}")).layers.is_empty());
        }
        assert_eq!(hex("#fff"), Some([1.; 3]));
        assert!(hex("fff").is_none() && hex("#12345").is_none());
    }
}

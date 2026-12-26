//! What furniture is painted with: each stuff in each style, with the wear its years gave it.

use super::finish::{brushed_paint, enamel, marble, satin, sat_on, varnished, timber, Timber};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::stuff::Stuff;
use crate::tex::{Layer, Mat, Paint, Rgb};

/// What a recipe says of a piece's looks.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Looks {
    pub style: String,
    /// The colours of its wood (or its paint, its shell), its cloth, and of what glows.
    pub color: Option<Rgb>,
    pub cloth: Option<Rgb>,
    pub glow: Option<Rgb>,
    pub age: f64,
    pub seed: u32,
    /// A rug's or a mattress's half size, for what is drawn on it.
    pub half: [f64; 2],
    pub kind: String,
}

pub(super) fn h(c: &str) -> Rgb { hex(c).expect("a colour of this file") }

/// Stuffs light goes through or comes from: not painted.
pub fn stuff(name: &str, l: &Looks) -> Option<Stuff> {
    let of = |s: Stuff| Some(Stuff { name: name.into(), ..s });
    let sci = l.style == "scifi";
    match name {
        "Glass" => of(Stuff { color: Some([0.965, 0.985, 0.975]), rough: Some(0.02), glass: 1., ior: Some(1.5), depth: Some(0.), ..Default::default() }),
        "Liquid" => { let c = l.glow.unwrap_or([0.16, 0.85, 0.55]); of(Stuff { color: Some(c.map(|v| 0.25 + 0.75 * v)), rough: Some(0.02), glass: 1., ior: Some(1.33), depth: Some(if l.kind == "tank" { 0.9 } else { 0.05 }), ..Default::default() }) }
        "Ink" => of(Stuff { color: Some([0.030, 0.028, 0.034]), rough: Some(0.7), metal: Some(0.), ..Default::default() }),
        "Straw" => of(Stuff { color: Some([0.40, 0.29, 0.12]), rough: Some(0.8), metal: Some(0.), ..Default::default() }),
        "Straw2" => of(Stuff { color: Some([0.56, 0.43, 0.20]), rough: Some(0.7), metal: Some(0.), ..Default::default() }),
        "Lip" => of(Stuff { color: Some([0.62, 0.72, 0.70]), rough: Some(0.03), glass: 1., ior: Some(1.5), depth: Some(0.004), ..Default::default() }),
        "Clear" => of(Stuff { color: Some([0.90, 0.96, 0.96]), rough: Some(0.02), glass: 1., ior: Some(1.33), depth: Some(0.30), ..Default::default() }),
        "Bubble" => of(Stuff { color: Some([1.; 3]), rough: Some(0.), glass: 1., ior: Some(1.02), ..Default::default() }),
        "Bottle" => of(Stuff { color: Some([[0.30, 0.42, 0.18], [0.42, 0.25, 0.10], [0.24, 0.36, 0.30]][l.seed as usize % 3]), rough: Some(0.04), glass: 1., ior: Some(1.5), depth: Some(0.0065), ..Default::default() }),
        // Wine seen through its bottle: nearly black, red where light gets in.
        "Wine" => of(Stuff { color: Some([0.085, 0.008, 0.014]), rough: Some(0.08), metal: Some(0.), ..Default::default() }),
        "Amber" => of(Stuff { color: Some([0.46, 0.22, 0.07]), rough: Some(0.05), glass: 1., ior: Some(1.5), depth: Some(0.012), ..Default::default() }),
        "Water" => of(Stuff { color: Some([0.30, 0.34, 0.30]), rough: Some(0.03), metal: Some(0.), ..Default::default() }),
        "Wax" => of(Stuff { color: Some([0.72, 0.62, 0.44]), ..Stuff::like("wax")? }),
        // Wax that is lit from within, step by step.
        "Wax2" | "Wax3" | "Wax4" => of(Stuff { color: Some([0.72, 0.62, 0.44]), glow: Some([1., 0.52, 0.20]), power: Some(match name { "Wax2" => 0.13, "Wax3" => 0.30, _ => 0.62 }), ..Stuff::like("wax")? }),
        // A lamp one can look at.
        "Tube" => of(Stuff { color: Some([0.6; 3]), rough: Some(0.4), glow: Some(l.glow.unwrap_or([0.55, 0.88, 1.])), power: Some(2.0), ..Default::default() }),
        "Flame" => of(Stuff { color: Some([0.; 3]), rough: Some(1.), glow: Some([1., 0.55, 0.20]), power: Some(8.), ..Default::default() }),
        "Bulb" => of(Stuff { color: Some([1.; 3]), rough: Some(0.4), glow: Some([1., 0.72, 0.42]), power: Some(4.5), ..Default::default() }),
        "Frosted" => of(Stuff { color: Some([0.86, 0.88, 0.82]), rough: Some(0.38), glass: 1., ior: Some(1.45), depth: Some(0.), ..Default::default() }),
        "Glow" => of(Stuff { color: Some([0.1; 3]), rough: Some(0.4), glow: Some(l.glow.unwrap_or(if sci { [0.30, 0.82, 1.] } else { [1., 0.78, 0.52] })), power: Some(7.), ..Default::default() }),
        _ => None,
    }
}

/// How light lies on a painted stuff, beyond its colour.
pub fn sheen(name: &str) -> Option<Stuff> {
    let s = Stuff { name: name.into(), ..Default::default() };
    Some(match name {
        "Drape" => Stuff { through: 0.35, two_sided: Some(true), ..s },
        "Shade" => Stuff { through: 0.6, two_sided: Some(true), ..s },
        "Rug" | "Hide" => Stuff { sheen: 0.10, ..s },
        "Banner" => Stuff { sheen: 0.12, ..s },
        "Blanket" | "Accent" => Stuff { sheen: 0.35, ..s },
        "Fire" => Stuff { power: Some(4.), sheer: 0.02, two_sided: Some(true), ..s },
        "Firetorch" => Stuff { power: Some(1.7), two_sided: Some(false), ..s },
        "Ember" => Stuff { power: Some(3.), two_sided: Some(false), ..s },
        "Crystal" => Stuff { power: Some(2.), two_sided: Some(false), ..s },
        "Lacquer" => Stuff { coat: 0.25, coat_rough: Some(0.22), ..s },
        _ => return None,
    })
}

pub(super) fn one(c: Rgb) -> Option<Paint> { Some(Paint::One(c)) }

pub(super) fn pat(kind: Kind, size: f64, seed: u32) -> Pattern { Pattern { seed, octaves: 0, ..Pattern::new(kind, size) } }

pub(super) fn cloud(size: f64, rough: f64, seed: u32) -> Field { Field::Noise(Pattern { rough, warp: 0.3, ..pat(Kind::Fbm, size, seed) }) }

/// The coats of a stuff; none for what is not painted.
pub fn coats(name: &str, l: &Looks) -> Option<Mat> {
    if stuff(name, l).is_some() { return None }
    let (style, a) = (l.style.as_str(), l.age.clamp(0., 1.));
    let look = |wear: f64, dirt: f64, age: f64| Look { wear: (wear + 0.45 * a).min(1.), dirt: (dirt + 0.45 * a).min(1.), age: (age + 0.5 * a).min(1.), seed: l.seed, ..Look::default() };
    let kind = |k: &str| Some(k.to_string());
    let tint = |usual: &str| Some(l.color.unwrap_or_else(|| h(usual)));
    let weave = |usual: &str| Some(l.cloth.unwrap_or_else(|| h(usual)));
    match name {
        "Wood" => {
            let (c, t) = match style {
                "medieval" => ("#5c412b", Timber { figure: 0.95, pores: 0.9, rough: 0.56, wear: 0.65 + 0.35 * a, grime: 0.50 + 0.4 * a, splits: 0.45 + 0.5 * a, wide: 1. }),
                "modern" => ("#5d4232", Timber { figure: 1.0, pores: 0.6, rough: 0.40, wear: 0.15 + 0.5 * a, grime: 0.10 + 0.5 * a, splits: 0.6 * a, wide: 1. }),
                "worn" => ("#4a2c1d", Timber { figure: 0.9, pores: 0.8, rough: 0.50, wear: 0.60 + 0.5 * a, grime: 0.45 + 0.5 * a, splits: 0.35 + 0.5 * a, wide: 1. }),
                _ => ("#9a7850", Timber { figure: 0.8, pores: 0.5, rough: 0.42, wear: 0.2, grime: 0.1, splits: 0., wide: 1. }),
            };
            let big = matches!(l.kind.as_str(), "wall" | "floor" | "ceiling" | "corner");
            let (c, t) = (l.color.unwrap_or_else(|| h(c)), Timber { wide: if big { 2.0 } else { 1. }, ..t });
            let mut m = if style == "worn" && !big { varnished(c, &t, a, l.seed) } else { timber(c, &t, l.seed) };
            if style == "modern" && !big {
                // Oiled veneer: long dark bands with pale ones between, seen from across the room too.
                let band = |size: f64, s: u32| Field::Noise(Pattern { stretch: [30., 1., 1.], warp: 0.15, rough: 0.5, octaves: 3, ..pat(Kind::Fibres, size, s + l.seed) }).curve(&[[0.32, 0.], [0.68, 1.]]);
                m.layers.insert(2, Layer { color: Some(Paint::Ramp(band(0.034, 541) * 0.6 + band(0.011, 542) * 0.4, vec![[0.50, 0.46, 0.43], [0.84, 0.82, 0.80], [1.04, 1.03, 1.01], [1.30, 1.27, 1.22]])), multiply: true, ..Default::default() });
            }
            Some(m)
        }
        "Trim" => Some(timber(h(match style { "medieval" => "#7d5630", "modern" => "#b08d60", "worn" => "#6e4a2b", _ => "#96703f" }), &Timber { figure: 0.7, pores: 0.6, rough: 0.55, wear: 0.4, grime: 0.3 + 0.4 * a, splits: 0.2, wide: 0.8 }, l.seed)),
        "Painted" => Some(brushed_paint(tint("#748a80").unwrap_or([0.2; 3]), a, l.seed)),
        // Sprayed on in a shop: whole, a skin like an orange's in it, until years take chips out of it.
        "Lacquer" if a < 0.3 => {
            let c = tint(if style == "scifi" { "#b0521f" } else { "#2f3d37" }).unwrap_or([0.1; 3]);
            Some(Mat { layers: vec![
                Layer { color: Some(Paint::Ramp(cloud(0.5, 0.5, 95), vec![c.map(|v| v * 0.95), c, c.map(|v| (v * 1.05).min(1.))])), rough: Some(cloud(0.03, 0.6, 96) * 0.08 + cloud(0.25, 0.6, 97 + l.seed) * 0.10 + Field::Num(0.26)), metal: Some(Field::Num(0.)), height: Some(cloud(0.0035, 0.5, 98) * 0.00008), ..Default::default() },
                Layer { color: one([1.35, 1.35, 1.32]), mask: Some(Field::Edge(0.0025).step(0.3, 0.9) * cloud(0.02, 0.6, 99).step(0.45, 0.7) * (0.35 + a)), multiply: true, ..Default::default() },
                Layer { color: one([0.62, 0.60, 0.56]), rough: Some(Field::Num(0.55)), mask: Some(Field::Cavity(0.03).step(0.3, 1.) * (0.25 + a)), multiply: true, ..Default::default() },
            ] })
        }
        "Lacquer" => made("paint", &Look { color: tint(if style == "scifi" { "#b0521f" } else { "#2f3d37" }), under: "wood".into(), rough: Some(0.38), wear: (0.45 * a - 0.10).max(0.), age: (0.5 * a - 0.10).max(0.), ..look(0., 0.03, 0.) }),
        "Panel" => Some(satin(tint("#b4b9bb").unwrap_or([0.5; 3]), 0.30, a, l.seed)),
        // The second tone of a shell: its feet, frames and what a hand takes hold of.
        "Panel2" => Some(satin(h("#444c53"), 0.38, a, l.seed + 5)),
        "Tin" => made("paint", &Look { color: tint("#5c6f62"), under: "steel".into(), rough: Some(0.46), rust: Some(0.35), ..look(0.55, 0.45, 0.45) }),
        "Enameltop" => Some(super::finish::enamel_round(h("#d6cfbd"), a, l.half[0], l.seed)),
        "Enamel" => Some(enamel(h("#d6cfbd"), a, l.seed)),
        "Dark" => made("plastic", &Look { color: Some(h("#1b1d20")), rough: Some(0.48), ..look(0.22, 0.20, 0.05) }),
        "Gloss" => made("plastic", &Look { color: Some(h("#0d0e10")), rough: Some(0.07), ..look(0., 0.05, 0.) }),
        "Rubber" => made("rubber", &look(0.3, 0.3, 0.1)),
        "Iron" => made("iron", &Look { color: Some(h(if style == "medieval" { "#3a3633" } else { "#45423f" })), rust: Some(if style == "worn" { 0.42 } else { 0.10 }), ..look(0.45, 0.45, 0.3) }),
        "Steel" if style == "modern" || style == "scifi" => Some(brushed(h("#a9abad"), 0.30)),
        "Steel" => made("steel", &Look { rough: Some(if style == "worn" { 0.42 } else { 0.30 }), rust: Some(if style == "worn" { 0.25 } else { 0. }), ..look(0.15, 0.15, 0.05) }),
        "Brass" => made("brass", &Look { rust: Some(if style == "modern" { 0. } else { 0.18 }), rough: Some(if style == "modern" { 0.26 } else { 0.36 }), ..look(0.3, if style == "modern" { 0.05 } else { 0.4 }, if style == "modern" { 0. } else { 0.4 }) }),
        "Pewter" => made("steel", &Look { color: Some(h("#8e8f8c")), rough: Some(0.40), ..look(0.4, 0.4, 0.4) }),
        "Cloth" => {
            let (c, w) = match style { "medieval" => ("#5e1d19", "plain"), "modern" => ("#a39a88", "knit"), "worn" => ("#6b6a4e", "twill"), _ => ("#2c3138", "twill") };
            made("cloth", &Look { color: weave(c), weave: w.into(), ..look(0.12, if style == "medieval" || style == "worn" { 0.3 } else { 0.03 }, if style == "worn" { 0.5 } else { 0.05 }) })
        }
        "Drape" => made("cloth", &Look { color: Some(l.cloth.unwrap_or_else(|| h(match style { "medieval" => "#5a2a20", "modern" => "#c9bda6", "worn" => "#7d7355", _ => "#5a646e" }))), scale: 1.3, ..if style == "worn" { look(0.02, 0.45, 0.4) } else { Look { wear: 0., dirt: 0.12 * a, age: 0.10 * a, seed: l.seed, ..Look::default() } } }).map(|mut m| {
            // A curtain is mostly seen along its folds and against the light, where each thread that stands out would throw
            // a shade of its own: its yarn lies flat, and is spun more evenly.
            for l in &mut m.layers { (l.height, l.grain) = (l.height.take().map(|h| h * 0.30), None) }
            for l in &mut m.layers[2..6] { l.mask = l.mask.take().map(|k| k * 0.55) }
            // Turned up at its foot and sewn: a line of stitches, the cloth double and darker under it.
            let z = Field::Axis(2);
            m.layers.push(Layer { color: one([0.86, 0.85, 0.84]), mask: Some(z.clone().step(0.112, 0.108)), multiply: true, ..Default::default() });
            m.layers.push(Layer { color: one([0.52, 0.50, 0.48]), height: Some(Field::Num(-0.0009)), mask: Some(z.curve(&[[0.1065, 0.], [0.109, 1.], [0.1115, 1.], [0.114, 0.]])), multiply: true, ..Default::default() });
            m
        }),
        "Accent" => made("cloth", &Look { color: Some(h("#a4552c")), weave: "twill".into(), ..look(0.05, 0.03, 0.) }),
        "Leather" => {
            let c = match style { "medieval" => "#5a2718", "modern" => "#8a4f2a", "worn" => "#5b3320", _ => "#2a2422" };
            made("leather", &Look { color: weave(c), rough: Some(if style == "modern" { 0.46 } else { 0.50 }), ..look(match style { "worn" => 0.10, "modern" => 0.04, _ => 0.25 }, match style { "worn" => 0.05, "modern" => 0.02, _ => 0.15 }, if style == "modern" { 0.02 } else { 0.1 }) }).map(|m| if style == "worn" { sat_on(m, a, l.seed) } else { m })
        }
        "Linen" => made("cloth", &Look { color: Some(h(if style == "modern" || style == "scifi" { "#d5d0c6" } else { "#b9ab8e" })), ..look(0.05, if style == "worn" { 0.4 } else { 0.05 }, if style == "worn" { 0.4 } else { 0.05 }) }),
        "Sacking" => made("cloth", &Look { color: Some(h("#7d6742")), scale: 2.2, ..look(0.35, 0.55, 0.45) }).map(|mut m| {
            // Damp has crept into it and dried, over and over, each time with a darker rim.
            let n = cloud(0.42, 0.55, 57 + l.seed);
            m.layers.push(Layer { color: one([0.56, 0.46, 0.33]), mask: Some(n.clone().step(0.52, 0.64) * 0.38), multiply: true, ..Default::default() });
            m.layers.push(Layer { color: one([0.50, 0.38, 0.25]), mask: Some(n.curve(&[[0.515, 0.], [0.535, 1.], [0.555, 0.2], [0.60, 0.]]) * 0.42), multiply: true, ..Default::default() });
            m.layers.push(Layer { color: one([0.45, 0.40, 0.34]), mask: Some(cloud(0.13, 0.65, 58 + l.seed).step(0.62, 0.80) * 0.45), multiply: true, ..Default::default() });
            m.layers.push(Layer { color: one([0.42, 0.34, 0.25]), mask: Some(Field::Cavity(0.05).step(0.2, 0.9) * 0.7), multiply: true, ..Default::default() });
            m
        }),
        "Ticking" => made("cloth", &Look { color: Some(h("#b7ab93")), ..look(0.1, 0.35, 0.4) }).map(|mut m| {
            // Its stripes run to the head.
            let w = |p: f64, off: f64, lo: f64| Field::Wave { of: Box::new(Field::Axis(0) + Field::Num(off)), period: p }.step(lo, lo + 0.09);
            // The strip sewn on down its sides has none.
            let side = Field::Facing([1., 0., 0.]).curve(&[[-1., 1.], [-0.92, 1.], [-0.80, 0.], [0.80, 0.], [0.92, 1.], [1., 1.]]);
            let up = Field::Num(1.) - side.clone();
            let w = |p: f64, off: f64, lo: f64| w(p, off, lo) * up.clone();
            m.layers.push(Layer { color: one(h("#46505f")), mask: Some(w(0.078, 0., 0.80) * 0.80), ..Default::default() });
            m
        }),
        "Blanket" => {
            let c = match style { "medieval" => "#4a3a26", "modern" => "#9a5f3c", "worn" => "#5a5f6b", _ => "#5b6a78" };
            let mut m = made("cloth", &Look { color: weave(c), weave: if style == "modern" { "knit" } else { "twill" }.into(), scale: if style == "medieval" { 1.6 } else { 1. }, ..look(0.1, 0.2, 0.2) })?;
            if style != "worn" && !matches!(l.kind.as_str(), "pallet" | "bunk") && l.half[1] > 0.6 {
                // The sheet under it is turned back over its top, its hem stitched.
                let y = l.half[1];
                let from = Field::Axis(1) + Field::Num(-(0.48 * y - 0.03 - 0.20)) + (cloud(0.35, 0.5, 14) + Field::Num(-0.5)) * 0.02;
                m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.01, 0.6, 15), vec![h("#b9b2a4"), h("#d3cdc0")])), rough: Some(Field::Num(0.85)), height: Some(Field::Num(0.0012)), mask: Some(from.clone().step(0., 0.0025)), ..Default::default() });
                m.layers.push(Layer { color: one([0.62, 0.60, 0.57]), mask: Some(from.clone().curve(&[[-0.006, 0.], [0., 1.], [0.0035, 0.]]).max(from.curve(&[[0.021, 0.], [0.0225, 0.8], [0.024, 0.]]))), multiply: true, ..Default::default() });
            }
            if style == "scifi" {
                // Stitched through in squares, its filling full between the lines.
                let line = |k: u8| Field::Wave { of: Box::new(Field::Axis(k)), period: 0.150 };
                let near = |k: u8, lo: f64| line(k).step(lo, 1.);
                m.layers.push(Layer { height: Some((near(0, 0.35).max(near(1, 0.35))) * -0.0034), mask: Some(Field::Num(1.)), ..Default::default() });
                m.layers.push(Layer { color: one([0.60, 0.61, 0.64]), mask: Some(near(0, 0.9925).max(near(1, 0.9925)) * 0.8), multiply: true, ..Default::default() });
            }
            if style == "worn" || style == "medieval" {
                // Bands woven in near its ends.
                let v = Field::Axis(1);
                let band = |at: f64, w: f64| (v.clone() + Field::Num(-at)).curve(&[[-w, 0.], [-w * 0.92, 1.], [w * 0.92, 1.], [w, 0.]]);
                let c = if style == "medieval" { h("#8c6a35") } else { h("#a38f6a") };
                m.layers.push(Layer { color: one(c), mask: Some(band(-0.72, 0.045).max(band(-0.60, 0.012)).max(band(-0.84, 0.012)) * cloud(0.006, 0.6, 9).step(0.15, 0.4) * 0.85), ..Default::default() });
            }
            Some(m)
        }
        "Shade" => made("cloth", &Look { color: Some(l.cloth.unwrap_or_else(|| h(if style == "worn" { "#a8916a" } else { "#cbbfa6" }))), ..look(0.05, if style == "worn" { 0.5 } else { 0.03 }, if style == "worn" { 0.6 } else { 0. }) }),
        "Foam" => made("rubber", &Look { color: Some(h("#a5864c")), rough: Some(0.95), ..look(0.5, 0.6, 0.6) }),
        "Stone" if style == "scifi" => made("slate", &Look { color: Some(h("#cfcac0")), rough: Some(0.22), ..look(0.05, 0.03, 0.) }),
        "Stone" => Some(marble(h("#d3cec5"), l.seed)),
        "Rock" => made("limestone", &Look { color: Some(l.color.unwrap_or_else(|| h("#7d7260"))), moss: Some(0.), ..look(0.45, 0.5, 0.4) }).map(toned).map(|m| if l.kind == "wall" { damp(m, a, l.seed) } else { m }),
        // What tiles were laid in, and the clay they are of: paler than the wall behind.
        "Bed" => made("plaster", &Look { color: Some(h("#a39884")), ..look(0.1, 0.20, 0.2) }),
        "Mortar" => made("plaster", &Look { color: Some(h("#6f6554")), ..look(0.3, 0.7, 0.5) }),
        "Plaster" => match style {
            "medieval" => made("plaster", &Look { color: Some(l.color.unwrap_or_else(|| h("#b8a888"))), ..look(0.25, 0.22, 0.30) }).map(|mut m| {
                // Limewash laid on by hand year after year: no field of it one tone, smoke high up, damp low down.
                let z = Field::Axis(2);
                m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.75, 0.55, 81 + l.seed), vec![[0.72, 0.66, 0.55], [0.93, 0.90, 0.83], [1.08, 1.05, 0.98]])), multiply: true, ..Default::default() });
                m.layers.push(Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { stretch: [2.2, 1., 1.], rough: 0.6, warp: 0.5, ..pat(Kind::Fbm, 0.12, 82 + l.seed) }), vec![[0.88, 0.85, 0.80], [1., 1., 1.], [1.07, 1.06, 1.04]])), multiply: true, ..Default::default() });
                m.layers.push(Layer { color: one([0.50, 0.41, 0.30]), mask: Some((z.clone() + (cloud(0.5, 0.6, 83 + l.seed) + Field::Num(-0.5)) * 1.1).step(2.25, 3.0) * 0.6), multiply: true, ..Default::default() });
                m.layers.push(Layer { color: one([0.56, 0.52, 0.40]), mask: Some((z * -1. + cloud(0.4, 0.6, 84 + l.seed) * 0.8).step(-0.75, -0.10) * 0.7), multiply: true, ..Default::default() });
                // It shrank from the timbers, and dirt sits there.
                m.layers.push(Layer { color: one([0.36, 0.29, 0.21]), mask: Some(Field::Cavity(0.05).step(0.35, 0.95) * 0.75), multiply: true, ..Default::default() });
                m
            }),
            "worn" => {
                let mut m = made("plaster", &Look { color: Some(l.color.unwrap_or_else(|| h("#a9a58c"))), rough: Some(0.80), ..look(0.35, 0.45, 0.35) })?;
                // Its stains and chips fade out before each end of a length, so that none is cut off at a joint.
                let long = 2. * l.half[0];
                let sway = (cloud(0.35, 0.5, 69 + l.seed) + Field::Num(-0.5)) * 0.30;
                let within = Field::Axis(0).step(0.02, 0.05) * (Field::Axis(0) + sway.clone()).step(0.03, 0.22) * Field::Axis(0).step(long - 0.02, long - 0.05) * (Field::Axis(0) + sway).step(long - 0.03, long - 0.22);
                if l.kind == "wall" { for q in m.layers.iter_mut().skip(1) { let was = q.mask.take().unwrap_or(Field::Num(1.)); q.mask = Some(was * within.clone()) } }
                if l.kind == "wall" {
                    // Over each joint lie the same few stains, half on either length, so that it isn't cleaner than the rest.
                    let up = Field::Noise(Pattern { stretch: [600., 600., 1.], rough: 0.6, ..pat(Kind::Fbm, 0.10, 57) }) + Field::Num(-0.5);
                    let mine = (cloud(0.09, 0.6, 58 + l.seed) + Field::Num(-0.5)) * (Field::Axis(0).step(0., 0.10) * Field::Axis(0).step(long, long - 0.10));
                    let spots = [(2.52, 0.34, 0.26), (1.98, 0.20, 0.17), (1.66, 0.30, 0.13), (0.92, 0.16, 0.20), (0.22, 0.36, 0.20)];
                    for x in [0., long] { for (z, w, h) in spots {
                        let blot = Field::Ball { at: [x, 0., z], r: [w, 9., h] } + up.clone() * 0.9 + mine.clone() * 1.3;
                        m.layers.push(Layer { color: one([0.66, 0.60, 0.48]), mask: Some(blot.step(1.05, 0.35) * (cloud(0.035, 0.6, 59) * 0.7 + Field::Num(0.10)) * (0.30 + 0.45 * a)), multiply: true, ..Default::default() });
                    } }
                    // Oil paint up to the hand's height, a line over it, peeling where damp got behind.
                    let low = (Field::Axis(2) + (cloud(0.3, 0.5, 61) + Field::Num(-0.5)) * 0.004).step(1.302, 1.300);
                    // It goes in a few great patches and hardly at all between them.
                    let off = cloud(0.12, 0.62, 62 + l.seed) * 0.44 + cloud(0.024, 0.6, 67 + l.seed) * 0.17 + cloud(0.80, 0.42, 68 + l.seed).step(0.46, 0.74) * 0.23 + Field::Axis(2).step(0.42, 0.10) * 0.06 + Field::Edge(0.03) * 0.12
                        // Whole at both ends of a length, so that one meets the next.
                        + Field::Wave { of: Box::new(Field::Axis(0) + Field::Num(-0.5)), period: 2. }.step(0.06, 0.0) * -0.22;
                    let left = off.clone().step(0.520, 0.505);
                    m.layers.push(Layer { color: one(h("#8f9a83")), rough: Some(Field::Num(0.6)), mask: Some(low.clone() * off.step(0.550, 0.535)), ..Default::default() });
                    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.4, 0.6, 63), vec![h("#3f5247"), h("#4b6053")])), rough: Some(cloud(0.1, 0.6, 64) * 0.2 + Field::Num(0.34)), height: Some(Field::Num(0.0004)), mask: Some(low.clone() * left.clone()), ..Default::default() });
                    let z = Field::Axis(2);
                    m.layers.push(Layer { color: one(h("#2a2f2a")), rough: Some(Field::Num(0.45)), mask: Some(z.curve(&[[1.302, 0.], [1.304, 1.], [1.326, 1.], [1.328, 0.]]) * left), ..Default::default() });
                }
                // Water that ran down it.
                m.layers.push(Layer { color: one([0.52, 0.42, 0.28]), mask: Some(Field::Noise(Pattern { stretch: [1., 1., 9.], rough: 0.6, ..pat(Kind::Fbm, 0.16, 65 + l.seed) }).step(0.52, 0.80) * cloud(0.8, 0.5, 66 + l.seed).step(0.45, 0.65) * (0.5 * a + 0.1) * if l.kind == "wall" { within } else { Field::Num(1.) }), multiply: true, ..Default::default() });
                Some(m)
            }
            // Rolled on in two coats: next to nothing to see but the nap of the roller.
            _ => {
                let c = l.color.unwrap_or_else(|| h("#c4bfb4"));
                let tone = cloud(1.3, 0.5, 71 + l.seed);
                let nap = cloud(0.004, 0.6, 72);
                Some(Mat { layers: vec![
                    Layer { color: Some(Paint::Ramp(tone, vec![c.map(|v| v * 0.94), c, c.map(|v| (v * 1.04).min(1.))])), rough: Some(nap.clone() * 0.10 + Field::Num(0.72)), metal: Some(Field::Num(0.)), height: Some(nap * 0.00022), ..Default::default() },
                    Layer { color: one([0.80, 0.78, 0.75]), mask: Some(Field::Cavity(0.05).step(0.35, 1.) * 0.35), multiply: true, ..Default::default() },
                ] })
            }
        },
        "Flag" => made("slate", &Look { color: Some(h("#6a6358")), rough: Some(0.62), moss: Some(0.), ..look(0.5, 0.55, 0.4) }).map(toned),
        "Brick" => made("clay", &Look { color: Some(h("#7d4632")), rough: Some(0.88), ..look(0.35, 0.45, 0.4) }).map(toned),
        "Cast" => made("iron", &Look { color: Some(h("#1d1d1f")), rust: Some(0.), rough: Some(0.55), ..look(0.12, 0.10, 0.) }),
        "Lead" => made("steel", &Look { color: Some(h("#4c4e50")), rough: Some(0.55), ..look(0.2, 0.5, 0.5) }),
        "Floor" => match style {
            "modern" => made("wood", &Look { kind: kind("oak"), color: Some(l.color.unwrap_or_else(|| h("#a98a66"))), rough: Some(0.42), ..look(0.05, 0.04, 0.) }).map(|m| sawn(m, 0.45, l)),
            "worn" => made("wood", &Look { kind: kind("pine"), color: Some(l.color.unwrap_or_else(|| h("#6a4a2f"))), rough: Some(0.55), wear: 0.12 + 0.16 * a, age: 0.06, ..look(0., 0.40, 0.) }).map(|m| sawn(m, 1.1, l)),
            _ => made("wood", &Look { kind: kind("oak"), color: Some(l.color.unwrap_or_else(|| h("#5f452f"))), rough: Some(0.62), ..look(0.35, 0.40, 0.30) }).map(|m| sawn(m, 1.0, l)),
        },
        "Concrete" => made("concrete", &Look { rough: Some(0.6), ..look(0.3, 0.5, 0.3) }),
        // One tile by itself: glaze over clay, thin and pale at its rim.
        "Glazed" => {
            let c = l.color.unwrap_or_else(|| h("#c3cbc2"));
            let run = Field::Noise(Pattern { stretch: [1., 1., 14.], rough: 0.62, warp: 0.12, ..pat(Kind::Fbm, 0.055, 95 + l.seed) });
            let reach = Field::Noise(Pattern { stretch: [1., 1., 40.], rough: 0.5, ..pat(Kind::Fbm, 0.16, 96 + l.seed) });
            Some(Mat { layers: vec![
                Layer { color: Some(Paint::Ramp(Field::Part, vec![c.map(|v| v * 0.80), c, c.map(|v| v * 0.90), c.map(|v| (v * 1.06).min(1.)), [c[0] * 0.90, c[1] * 0.95, c[2] * 0.88]])), rough: Some(cloud(0.05, 0.6, 89) * 0.06 + Field::Num(0.07 + 0.08 * a)), metal: Some(Field::Num(0.)), height: Some(cloud(0.05, 0.4, 90) * 0.0006), ..Default::default() },
                Layer { color: one([1.10, 1.06, 0.98]), mask: Some(Field::Edge(0.006).step(0.2, 0.7) * 0.6), multiply: true, ..Default::default() },
                Layer { color: one([0.62, 0.56, 0.45]), rough: Some(Field::Num(0.45)), mask: Some((Field::Cavity(0.02).step(0.35, 0.9) * 0.6).max(cloud(0.5, 0.6, 91 + l.seed).step(0.60, 0.90) * (0.10 + 0.5 * a))), multiply: true, ..Default::default() },
                // What the wet brought down from the plaster above it: long runs, thick at the top, and old splashes near the floor.
                Layer { color: one([0.60, 0.50, 0.36]), rough: Some(Field::Num(0.5)), mask: Some((run.clone().step(0.40, 0.66) * (Field::Axis(2) + (reach + Field::Num(-0.5)) * 1.5).step(1.30, 2.05)).max(run.step(0.52, 0.74) * cloud(0.6, 0.5, 93 + l.seed).step(0.46, 0.66) * 0.5) * (0.80 * a)), multiply: true, ..Default::default() },
                Layer { color: one([0.66, 0.60, 0.50]), rough: Some(Field::Num(0.55)), mask: Some(Field::Axis(2).step(0.62, 0.10) * cloud(0.10, 0.65, 94 + l.seed).step(0.36, 0.72) * (0.60 * a)), multiply: true, ..Default::default() },
            ] })
        }
        "Panelfloor" => made("paint", &Look { color: Some(h("#4a4f54")), under: "steel".into(), rough: Some(0.46), ..look(0.45, 0.30, 0.05) }),
        "Skirt" => made("paint", &Look { color: Some(h(if style == "worn" { "#8d8a78" } else { "#dcdad4" })), under: "wood".into(), rough: Some(0.36), ..look(if style == "worn" { 0.5 } else { 0.03 }, if style == "worn" { 0.5 } else { 0.04 }, if style == "worn" { 0.5 } else { 0. }) }),
        "Tile" | "Trimtile" => {
            // Glaze over clay: even, a little deeper where it ran, dull where nobody scrubs.
            let c = l.color.unwrap_or_else(|| h("#c9cdc6"));
            let m = Mat { layers: vec![
                Layer { color: Some(Paint::Ramp(cloud(0.09, 0.5, 88), vec![c.map(|v| v * 0.95), c, c.map(|v| (v * 1.03).min(1.))])), rough: Some(cloud(0.05, 0.6, 89) * 0.10 + Field::Num(0.09 + 0.12 * a)), metal: Some(Field::Num(0.)), height: Some(cloud(0.06, 0.4, 90) * 0.0004), ..Default::default() },
                Layer { color: one([0.70, 0.67, 0.60]), rough: Some(Field::Num(0.5)), mask: Some((Field::Cavity(0.05).step(0.3, 1.) * 0.5).max(cloud(0.5, 0.6, 91 + l.seed).step(0.62, 0.90) * (0.20 + 0.5 * a))), multiply: true, ..Default::default() },
            ] };
            Some(if name == "Tile" { tiled(m, if l.kind == "floor" { 0.25 } else { 0.125 }, l.seed) } else { m })
        }
        "Ceil" => made("plaster", &Look { color: Some(h("#c9c5b8")), rough: Some(0.95), ..look(0.1, 0.35, 0.3) }).map(toned),
        "Soot" => made("limestone", &Look { color: Some(h("#2b2622")), moss: Some(0.), ..look(0.2, 0.7, 0.4) }),
        "Clay" => made("clay", &Look { color: Some(h(match l.seed % 3 { 0 => "#8a5638", 1 => "#6f7568", _ => "#a08a68" })), ..look(0.3, 0.3, 0.3) }),
        "Ceramic" => made("ceramic", &Look { color: tint("#38564e"), rough: Some(0.18), ..look(0.05, 0.05, 0.) }),
        "Paper" => made("cloth", &Look { color: Some(h("#c3b290")), rough: Some(0.92), scale: 0.4, ..look(0.05, 0.2, 0.3) }),
        // Char gives back next to nothing, not even the sheen any other surface has in a strong light.
        "Charred" => made("wood", &Look { kind: kind("oak"), color: Some(h("#0e0a08")), rough: Some(0.95), ..look(0.05, 0., 0.) }).map(|mut m| { m.layers.push(Layer { metal: Some(Field::Num(0.88)), mask: Some(Field::Num(1.)), ..Default::default() }); m.layers.push(Layer { color: one(h("#4c4742")), rough: Some(Field::Num(0.97)), metal: Some(Field::Num(0.)), mask: Some(cloud(0.022, 0.7, 4).step(0.60, 0.80) * Field::Facing([0., 0., 1.]).step(-0.2, 0.8) * 0.55), ..Default::default() }); m }),
        "Ash" => made("earth", &Look { color: Some(h("#77716a")), ..look(0., 0.1, 0.) }),
        "Broth" => made("ceramic", &Look { color: Some(h("#5a3a1a")), rough: Some(0.12), ..look(0., 0., 0.) }),
        // Yarn as it was spun, undyed: soft all over, a twist in it, a little darker at the ends that lie on the floor.
        "Wool" => {
            let c = h("#a19275");
            let out = Field::Axis(0).curve(&[[-9., 9.], [0., 0.], [9., 9.]]) + Field::Num(-l.half[0]);
            Some(Mat { layers: vec![
                Layer { color: Some(Paint::Ramp(cloud(0.020, 0.6, 611 + l.seed), vec![c.map(|v| v * 0.86), c, c.map(|v| v * 1.10)])), rough: Some(Field::Num(0.95)), metal: Some(Field::Num(0.)), height: Some(cloud(0.0014, 0.6, 612) * 0.0005), ..Default::default() },
                Layer { color: one([0.62, 0.57, 0.50]), height: Some(Field::Num(-0.0004)), mask: Some(Field::Wave { of: Box::new((Field::Axis(1) + Field::Axis(2)) * 1.3 + Field::Axis(0) * 0.8 + cloud(0.02, 0.5, 614) * 0.004), period: 0.0042 }.step(0.50, 0.05) * 0.50), multiply: true, ..Default::default() },
                Layer { color: one([0.64, 0.57, 0.46]), mask: Some((out + cloud(0.03, 0.5, 613) * 0.03).step(0.045, 0.110) * (0.45 + 0.35 * a)), multiply: true, ..Default::default() },
            ] })
        }
        "Fringe" => made("rope", &Look { color: Some(h("#b7a685")), scale: 0.5, ..look(0., if style == "worn" { 0.5 } else { 0.2 }, 0.2) }),
        "Screen" => Some(screen(l)),
        "Map" => Some(map(l)),
        // A dark tube that glows a little all over while it is on, more in its middle; and what is written on it in light.
        "Terminal" => Some(Mat { layers: vec![
            Layer { color: one([0.010, 0.016, 0.012]), rough: Some(Field::Num(0.12)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
            Layer { glow: Some(Paint::Ramp(Field::Edge(0.05), vec![[0.004, 0.022, 0.009], [0.001, 0.006, 0.003]])), mask: Some(Field::Num(1.)), ..Default::default() },
        ] }),
        "Phosphor" => Some(Mat { layers: vec![
            Layer { color: one([0.010, 0.016, 0.012]), rough: Some(Field::Num(0.3)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
            Layer { glow: one([0.24, 1.0, 0.42]), mask: Some(Field::Num(1.)), ..Default::default() },
        ] }),
        "Crust" => made("clay", &Look { color: Some(h("#9a6230")), rough: Some(0.8), ..look(0.6, 0.2, 0.4) }).map(|mut m| { m.layers.push(Layer { color: one(h("#d2a566")), mask: Some(cloud(0.05, 0.6, 4).step(0.5, 0.75) * 0.7), ..Default::default() }); m }),
        "Print" => made("cloth", &Look { color: Some(h("#cfc6b0")), rough: Some(0.9), scale: 0.3, ..look(0., 0.1, 0.1) }),
        "Leaf" => made("leaf", &Look { color: Some(h("#3f6b34")), ..look(0., 0.1, 0.1) }).or_else(|| made("plastic", &Look { color: Some(h("#2f5a30")), rough: Some(0.38), ..look(0., 0.1, 0.) })).map(|mut m| {
            m.layers = vec![Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { stretch: [1., 1., 0.26], warp: 0.35, rough: 0.55, ..pat(Kind::Fbm, 0.075, 3) }).curve(&[[0.30, 0.], [0.70, 1.]]), vec![h("#13291a"), h("#1f4227"), h("#2f5731"), h("#5d7f4e"), h("#8b9f72")])), rough: Some(Field::Num(0.38)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() }, Layer { color: one(h("#b3b56a")), mask: Some(Field::Edge(0.004).step(0.45, 0.90) * 0.45), ..Default::default() }];
            m
        }),
        // What burns shows its own colour: yellow at its root, red where it goes out, in streaks.
        "Firetorch" => {
            // Where it starts and how high it goes.
            let (foot, by) = (0.40, 5.0);
            let streak = Field::Noise(Pattern { stretch: [1., 1., 4.], rough: 0.6, warp: 0.4, ..pat(Kind::Fbm, 0.030, 81) });
            let up = (Field::Axis(2) + Field::Num(-foot)) * by + (streak + Field::Num(-0.5)) * 0.95;
            Some(Mat { layers: vec![
                Layer { color: one([0.01, 0.004, 0.002]), rough: Some(Field::Num(1.)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
                Layer { glow: Some(Paint::Ramp(up.curve(&[[0., 0.], [1., 1.]]), vec![[1., 0.66, 0.22], [1., 0.48, 0.09], [1., 0.30, 0.03], [0.85, 0.16, 0.012], [0.66, 0.09, 0.006], [0.30, 0.03, 0.003]])), mask: Some(Field::Num(1.)), ..Default::default() },
            ] })
        }
        // Flames in a sheet: how far inside the fire a place is, torn by tongues that rise. Clear where that runs out.
        "Fire" => {
            let tongue = Field::Noise(Pattern { stretch: [1., 1., 3.4], rough: 0.50, warp: 0.55, ..pat(Kind::Fbm, 0.105, 81) });
            let lick = Field::Noise(Pattern { stretch: [1., 1., 4.2], rough: 0.55, warp: 0.5, ..pat(Kind::Fbm, 0.034, 82) });
            let hot = Field::Mark("fire".into()) + (tongue + Field::Num(-0.5)) * 1.55 + (lick + Field::Num(-0.5)) * 0.45;
            Some(Mat { layers: vec![
                Layer { color: one([0.01, 0.004, 0.002]), rough: Some(Field::Num(1.)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), alpha: Some(hot.clone().step(0.20, 0.95) * Field::Mark("fire".into()).step(0., 0.16) * 0.80), ..Default::default() },
                Layer { glow: Some(Paint::Ramp(hot.curve(&[[0.15, 0.], [1.25, 1.]]), vec![[0.45, 0.045, 0.004], [0.80, 0.13, 0.010], [1., 0.30, 0.018], [1., 0.48, 0.040], [1., 0.67, 0.090], [1., 0.82, 0.24]])), mask: Some(Field::Num(1.)), ..Default::default() },
            ] })
        }
        // Light from within: strongest along its edges and in its veins, so that its faces are told apart.
        "Crystal" => {
            let c = l.glow.unwrap_or([0.16, 0.85, 0.72]);
            let vein = Field::Noise(Pattern { stretch: [1., 1., 3.], rough: 0.6, warp: 0.6, ..pat(Kind::Ridge, 0.09, 85 + l.seed) });
            let face = Field::Facing([0.55, -0.45, 0.70]).step(-0.4, 1.);
            let edge = Field::Edge(0.010).step(0.2, 0.9);
            Some(Mat { layers: vec![
                Layer { color: one(c.map(|v| 0.05 + 0.25 * v)), rough: Some(Field::Num(0.10)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
                Layer { glow: Some(Paint::Ramp((face * 0.55 + vein.step(0.55, 0.95) * 0.40 + cloud(0.10, 0.6, 86) * 0.25).curve(&[[0.1, 0.], [1., 1.]]), vec![c.map(|v| v * 0.05), c.map(|v| v * 0.22), c.map(|v| v * 0.60), c.map(|v| (v * 1.15).min(1.))])), mask: Some(Field::Num(1.)), ..Default::default() },
                Layer { glow: one(c.map(|v| (0.35 + 0.75 * v).min(1.))), mask: Some(edge * 0.85), ..Default::default() },
            ] })
        }
        "Ember" => {
            let hot = cloud(0.020, 0.68, 83);
            Some(Mat { layers: vec![
                Layer { color: Some(Paint::Ramp(hot.clone(), vec![h("#4a4440"), h("#15100e"), h("#120a06")])), rough: Some(Field::Num(0.95)), metal: Some(Field::Num(0.88)), height: Some(Field::Num(0.)), ..Default::default() },
                Layer { glow: Some(Paint::Ramp(hot.curve(&[[0.36, 0.], [0.74, 1.]]), vec![[0., 0., 0.], [0.20, 0.018, 0.002], [0.75, 0.12, 0.008], [1., 0.34, 0.04], [1., 0.62, 0.18]])), mask: Some(Field::Num(1.)), ..Default::default() },
            ] })
        }
        "Soil" => made("earth", &Look { color: Some(h("#3a2c20")), ..look(0., 0.3, 0.) }),
        "Brassleaf" => made("gold", &Look { color: Some(h("#a8843f")), rough: Some(0.42), ..look(0.5, 0.6, 0.5) }),
        "Beige" => made("plastic", &Look { color: Some(h("#b3a88c")), rough: Some(0.5), ..look(0.3, 0.4, 0.4) }),
        "Keys" => made("plastic", &Look { color: Some(h(if style == "worn" { "#8f8874" } else { "#33363a" })), rough: Some(0.5), ..look(0.3, 0.3, 0.1) }),
        "Canvas" => Some(canvas(l)),
        "View" => Some(super::scene::outside(l)),
        "Chalk" => Some(Mat { layers: vec![Layer { color: Some(Paint::Ramp(cloud(0.0035, 0.75, 68), vec![h("#5d625e"), h("#b9b7ae"), h("#e2dfd4"), h("#eeebe0")])), rough: Some(Field::Num(0.97)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() }] }),
        "Slate" => Some(super::scene::chalked(l)),
        // A glaze over clay: it runs thin at rims and lies dark where it gathers.
        "Glaze" => made("ceramic", &Look { color: Some(h("#4a2c17")), rough: Some(0.16), ..look(0.05, 0.1, 0.2) }).map(|mut m| {
            m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.03, 0.6, 71 + l.seed), vec![h("#2c180c"), h("#5a3519"), h("#7d5125")])), mask: Some(Field::Num(0.85)), ..Default::default() });
            m.layers.push(Layer { color: one(h("#a87a45")), rough: Some(Field::Num(0.35)), mask: Some(Field::Edge(0.006).step(0.25, 0.75) * 0.8), ..Default::default() });
            m
        }),
        "Slip" => made("ceramic", &Look { color: Some(h("#b7a27a")), rough: Some(0.30), ..look(0.1, 0.2, 0.3) }).map(|mut m| {
            m.layers.push(Layer { color: one(h("#5b4a30")), mask: Some(cloud(0.004, 0.5, 72 + l.seed).step(0.66, 0.74) * 0.7), ..Default::default() });
            m.layers.push(Layer { color: one(h("#7a5a34")), mask: Some(Field::Edge(0.005).step(0.3, 0.8) * 0.7), ..Default::default() });
            m
        }),
        "Books" => Some(books(l, style)),
        "Banner" => Some(banner(l)),
        "Rug" => Some(super::carpet::rug(l)),
        "Hide" => Some(super::carpet::hide(l)),
        _ => None,
    }
}

/// A painting: hills under a sky for the old, plain shapes for the new.
fn canvas(l: &Looks) -> Mat {
    let mut m = made("cloth", &Look { color: Some(h("#b9ab8c")), rough: Some(0.6), scale: 0.6, seed: l.seed, ..Look::default() }).unwrap_or_default();
    if l.style != "modern" && l.style != "scifi" { return super::scene::landscape(m, l) }
    let (x, z) = (Field::Axis(0), Field::Axis(2));
    let strokes = Field::Noise(Pattern { stretch: [5., 1., 1.], rough: 0.65, warp: 0.4, ..pat(Kind::Fbm, 0.035, 5 + l.seed) });
    m.layers.push(Layer { color: one(h("#ddd4c3")), mask: Some(Field::Num(1.)), ..Default::default() });
    // One in four is another picture: three stones on each other and a pale moon.
    let stones = l.seed % 4 == 3;
    let shapes: [(&str, [f64; 2], [f64; 2]); 4] = if stones { [("#c9b487", [0.075, 0.470], [0.036, 0.036]), ("#2f3f44", [0.005, 0.205], [0.112, 0.056]), ("#a8793f", [-0.018, 0.303], [0.086, 0.046]), ("#8c4a34", [0.010, 0.383], [0.058, 0.037])] }
        else { [("#b5613a", [-0.10, 0.36], [0.155; 2]), ("#2f3f44", [0.13, 0.27], [0.115; 2]), ("#d2a25a", [0.05, 0.44], [0.055; 2]), ("#d2a25a", [0.05, 0.44], [0.055; 2])] };
    for (c, at, r) in &shapes[..if stones { 4 } else { 3 }] { m.layers.push(Layer { color: one(h(c)), rough: Some(Field::Num(0.55)), mask: Some((Field::Ball { at: [at[0], 0., at[1]], r: [r[0], 9., r[1]] } + (strokes.clone() + Field::Num(-0.5)) * 0.05).step(1., 0.985) * 0.95), ..Default::default() }) }
    if stones { return m }
    m.layers.push(Layer { color: one(h("#2a2826")), mask: Some((x * 0.55 + z + Field::Num(-0.24) + (strokes + Field::Num(-0.5)) * 0.02).curve(&[[-0.004, 0.], [-0.002, 1.], [0.002, 1.], [0.004, 0.]]) * 0.9), ..Default::default() });
    m
}

/// Steel rubbed one way with grit, wiped every day.
fn brushed(c: Rgb, rough: f64) -> Mat {
    let hair = Field::Noise(Pattern { stretch: [60., 1., 1.], rough: 0.7, ..pat(Kind::Fbm, 0.0035, 421) });
    let hand = cloud(0.16, 0.6, 422);
    Mat { layers: vec![
        Layer { color: Some(Paint::Ramp(hair.clone(), vec![c.map(|v| v * 0.82), c, c.map(|v| (v * 1.12).min(1.))])), rough: Some(hair.clone() * 0.12 + hand * 0.08 + Field::Num(rough - 0.10)), metal: Some(Field::Num(1.)), height: Some(hair * 0.00003), ..Default::default() },
        Layer { color: one([0.45, 0.43, 0.41]), rough: Some(Field::Num(0.6)), mask: Some(Field::Cavity(0.02).step(0.4, 1.) * 0.45), multiply: true, ..Default::default() },
    ] }
}

/// Stone that water stands behind: dark and green low down, runs of lime from the joints, soot high up.
fn damp(mut m: Mat, a: f64, seed: u32) -> Mat {
    let z = Field::Axis(2);
    let low = (z.clone() * -1. + cloud(0.7, 0.6, 401 + seed) * 1.9).step(0.15, 1.05);
    m.layers.push(Layer { color: one([0.46, 0.45, 0.40]), rough: Some(cloud(0.2, 0.6, 402) * 0.3 + Field::Num(0.42)), mask: Some(low.clone() * (0.55 + 0.35 * a)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.012, 0.75, 403), vec![h("#23291a"), h("#3b4527"), h("#5a6236")])), rough: Some(Field::Num(0.95)), height: Some(cloud(0.006, 0.7, 404) * 0.0012), mask: Some((cloud(0.16, 0.72, 405 + seed) + Field::Cavity(0.05) * 0.55 + low.clone() * 0.20).step(0.86, 1.02) * 0.9), ..Default::default() });
    let run = Field::Noise(Pattern { stretch: [1., 1., 14.], rough: 0.65, warp: 0.2, ..pat(Kind::Fbm, 0.07, 406 + seed) }).step(0.60, 0.80) * cloud(0.9, 0.5, 407 + seed).step(0.48, 0.70);
    m.layers.push(Layer { color: one(h("#a9a596")), rough: Some(Field::Num(0.8)), mask: Some(run * Field::Cavity(0.06).step(0., 0.5) * 0.30), ..Default::default() });
    m.layers.push(Layer { color: one([0.60, 0.57, 0.53]), mask: Some(cloud(1.1, 0.55, 408 + seed).step(0.45, 0.75) * 0.6), multiply: true, ..Default::default() });
    // Small pits and worn high places: no face of a stone is even.
    m.layers.push(Layer { color: one([0.70, 0.67, 0.62]), height: Some(cloud(0.035, 0.75, 411 + seed) * 0.0045 + cloud(0.16, 0.6, 412 + seed) * 0.006), mask: Some(cloud(0.03, 0.75, 413 + seed).step(0.44, 0.24) * 0.6 + Field::Num(0.02)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([1.22, 1.19, 1.12]), mask: Some(Field::Edge(0.02).step(0.35, 0.8) * cloud(0.07, 0.7, 414).step(0.4, 0.6) * 0.5), multiply: true, ..Default::default() });
    m
}

/// What a tree leaves in its boards: dark lines along them, no two boards of one tone, their edges rubbed pale and dirt
/// where nobody wipes.
/// What is as large as a wall is coarser: its picture holds nothing finer.
fn sawn(mut m: Mat, much: f64, l: &Looks) -> Mat {
    let (seed, big) = (l.seed, matches!(l.kind.as_str(), "wall" | "floor" | "ceiling" | "corner"));
    let (wide, much) = if big { (2.1, much * 1.35) } else { (1., much) };
    let along = |size: f64, long: f64, s: u32| Field::Noise(Pattern { stretch: [long, 1., 1.], warp: 0.35, rough: 0.62, ..pat(Kind::Fibres, size * wide, s + seed) });
    let line = along(0.0060, 26., 301).step(0.52, 0.68);
    let pore = along(0.0030, 30., 304).step(0.54, 0.68);
    let broad = along(0.032, 9., 302);
    m.layers.push(Layer { color: Some(Paint::Ramp(Field::Part, vec![[0.70, 0.68, 0.66], [1., 0.98, 0.95], [0.82, 0.76, 0.70], [1.12, 1.06, 0.98], [0.86, 0.86, 0.86]])), mask: Some(Field::Num(0.9)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([0.42, 0.36, 0.32]), height: Some(Field::Num(if big { -0.0007 } else { -0.00025 })), mask: Some(line * broad.clone().step(0.30, 0.60) * (0.70 * much).min(1.)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([0.58, 0.52, 0.47]), mask: Some(pore * (0.60 * much).min(1.)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([0.62, 0.57, 0.53]), mask: Some(broad.step(0.52, 0.78) * (0.55 * much).min(1.)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([1.55, 1.48, 1.38]), mask: Some(Field::Edge(0.007).step(0.25, 0.8) * cloud(0.03, 0.66, 303 + seed).step(0.30, 0.62) * (0.62 * much).min(1.)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([0.34, 0.29, 0.25]), rough: Some(Field::Num(0.85)), mask: Some(Field::Cavity(0.03).step(0.25, 0.9) * (0.75 * much).min(0.9)), multiply: true, ..Default::default() });
    m
}

/// A field of one colour with a border and a device of rings and a cross in the middle.
fn banner(l: &Looks) -> Mat {
    let c = l.cloth.unwrap_or_else(|| h(match l.style.as_str() { "medieval" => "#6a1a18", "modern" => "#2f4a52", "worn" => "#4f4a3a", _ => "#22303c" }));
    let gold = h(if l.style == "scifi" { "#d8dde0" } else { "#b98d3e" });
    let mut m = made("cloth", &Look { color: Some(c), weave: "twill".into(), scale: 1.4, wear: 0.15 + 0.4 * l.age, dirt: 0.2 + 0.4 * l.age, age: 0.4 * l.age, seed: l.seed, ..Look::default() }).unwrap_or_default();
    let abs = |f: Field| f.curve(&[[-9., 9.], [0., 0.], [9., 9.]]);
    let (x, z) = (Field::Axis(0), Field::Axis(2));
    let half = l.half[0];
    let ax = abs(x.clone());
    let thread = cloud(0.004, 0.6, 5).step(0.02, 0.30);
    // Woven thick enough to see: ribs that slant across it, light and dark of the dye along them.
    let rib = Field::Wave { of: Box::new(x.clone() + z.clone() * 0.8), period: 0.0075 };
    m.layers.push(Layer { color: one([0.70, 0.66, 0.64]), height: Some(rib.clone() * 0.0005), mask: Some(rib.step(0.55, 0.05) * 0.55), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.30, 0.55, 6 + l.seed), vec![[0.72, 0.68, 0.66], [1., 1., 1.], [1.18, 1.14, 1.10]])), multiply: true, ..Default::default() });
    let mut put = |f: Field| m.layers.push(Layer { color: one(gold), rough: Some(Field::Num(0.55)), height: Some(Field::Num(0.0004)), mask: Some(f * thread.clone() * 0.92), ..Default::default() });
    put(ax.clone().curve(&[[half * 0.797, 0.], [half * 0.809, 1.], [half * 0.866, 1.], [half * 0.878, 0.]]));
    // The tails' border keeps to their edge.
    let low = z.clone() + ax.clone() * (0.24 / half) + Field::Num(-0.24);
    put(low.curve(&[[0.044, 0.], [0.049, 1.], [0.068, 1.], [0.073, 0.]]) * ax.clone().step(half * 0.81, half * 0.80));
    let mid = 1.02;
    let r = Field::Ball { at: [0., 0., mid], r: [half * 0.52, 9., half * 0.52] };
    put(r.clone().curve(&[[0.893, 0.], [0.917, 1.], [0.993, 1.], [1.017, 0.]]));
    let up = abs(z + Field::Num(-mid));
    let arm = (ax.clone() - up.clone() * 0.32).step(half * 0.061, half * 0.045).max((up - ax * 0.32).step(half * 0.061, half * 0.045));
    put(arm * r.clone().step(0.785, 0.755));
    put(r.step(0.155, 0.125));
    m
}

/// Each piece of it a little lighter, darker, warmer than the next.
fn toned(mut m: Mat) -> Mat {
    m.layers.push(Layer { color: Some(Paint::Ramp(Field::Part, vec![[0.66, 0.64, 0.62], [0.95, 0.90, 0.82], [0.78, 0.80, 0.82], [1., 0.97, 0.92], [0.72, 0.66, 0.58]])), mask: Some(Field::Num(0.85)), multiply: true, ..Default::default() });
    m
}

/// Glazed tiles with their joints, no two quite of one tone.
fn tiled(mut m: Mat, size: f64, seed: u32) -> Mat {
    let lay = |k: Kind| Field::Noise(Pattern { stretch: [1., 1., 1.], shift: 0., seed, ..Pattern::new(k, size) });
    let inside = lay(Kind::Bricks) + (cloud(0.02, 0.6, 5) + Field::Num(-0.5)) * 0.0010;
    m.layers.push(Layer { color: Some(Paint::Ramp(lay(Kind::Brick), vec![[0.88, 0.89, 0.88], [1., 1., 1.], [0.94, 0.93, 0.90]])), mask: Some(Field::Num(1.)), multiply: true, ..Default::default() });
    m.layers.push(Layer { height: Some(inside.clone().curve(&[[0.0012, -0.0014], [0.0030, 0.]])), color: Some(Paint::Ramp(cloud(0.05, 0.7, 6), vec![h("#5e5a50"), h("#8f8a7e")])), rough: Some(Field::Num(0.9)), mask: Some(inside.step(0.0024, 0.0018)), ..Default::default() });
    m
}

/// Leather and cloth backs of all colours, a gilt line and a label on some.
fn books(l: &Looks, style: &str) -> Mat {
    let mut m = made("leather", &Look { color: Some(h("#6a3b24")), wear: 0.5, dirt: 0.3, age: 0.4, seed: l.seed, ..Look::default() }).unwrap_or_default();
    let new = ["#23303f", "#8b2f25", "#cfc6b0", "#3f5a4a", "#c08a2e", "#20201f", "#6f7f8c", "#a9502c", "#e0d9c8", "#4a3658"];
    let old = ["#5a2a1a", "#37402c", "#6d4a24", "#2a2a33", "#7a5c36", "#4a1c18", "#2f3a3c", "#80683f", "#3b2618", "#5c4a30"];
    let ramp: Vec<Rgb> = if style == "modern" { new } else { old }.iter().flat_map(|c| [h(c), h(c)]).collect();
    m.layers.push(Layer { color: Some(Paint::Ramp(Field::Part, ramp)), mask: Some(Field::Num(0.86)), rough: Some(cloud(0.03, 0.6, 8) * 0.25 + Field::Num(0.42)), ..Default::default() });
    // Two gilt lines across its back.
    let back = Field::Facing([0., -1., 0.]).step(0.35, 0.6);
    let line = Field::Wave { of: Box::new(Field::Flat(1)), period: 0.061 }.step(0.992, 0.999);
    m.layers.push(Layer { color: one(h("#b08a45")), metal: Some(Field::Num(0.85)), rough: Some(Field::Num(0.4)), mask: Some(back * line * Field::Part.step(0.35, 0.36) * cloud(0.01, 0.7, 6).step(0.35, 0.5) * 0.8), ..Default::default() });
    m
}


/// Dark glass with fields of writing, graphs and tables in a grid, a line round each.
fn screen(l: &Looks) -> Mat {
    let c = l.glow.unwrap_or([0.30, 0.82, 1.]);
    let (x, y) = (Field::Flat(0), Field::Flat(1));
    // Three or four broad fields a hand high, each with one thing in it.
    let high = 0.150;
    let cell = |k: Kind| Field::Noise(Pattern { stretch: [1.75, 1., 1.], shift: 0.5, seed: 7 + l.seed, ..Pattern::new(k, high) });
    let (inside, id) = (cell(Kind::Bricks), cell(Kind::Brick));
    let is = |a: f64, b: f64| id.clone().step(a - 0.001, a + 0.001) * id.clone().step(b + 0.001, b - 0.001);
    let wave = |f: Field, p: f64, lo: f64, hi: f64| Field::Wave { of: Box::new(f), period: p }.step(lo, hi);
    let within = inside.clone().step(0.0075, 0.0080);
    // Writing: rows of words of many lengths.
    let row = wave(y.clone(), 0.0165, 0.62, 0.68);
    let word = Field::Noise(Pattern { octaves: 2, rough: 0.5, stretch: [2., 0.6, 1.], ..pat(Kind::Fbm, 0.016, 11 + l.seed) }).step(0.44, 0.46);
    let text = row.clone() * word;
    // A graph: a line that wanders, and what is under it.
    let level = Field::Noise(Pattern { octaves: 3, rough: 0.6, stretch: [1., 400., 400.], ..pat(Kind::Fbm, 0.060, 21 + l.seed) });
    let local = Field::Wave { of: Box::new(y.clone()), period: high * 2. };
    let over = local - level * 0.9 + Field::Num(-0.05);
    let graph = over.clone().curve(&[[-0.020, 0.], [-0.008, 1.], [0.008, 1.], [0.020, 0.]]).max(over.step(0., -0.02) * wave(x.clone(), 0.0075, 0.4, 0.6) * 0.22);
    // A table of cells, some lit.
    let small = |k: Kind| Field::Noise(Pattern { stretch: [2.2, 1., 1.], seed: 31 + l.seed, ..Pattern::new(k, 0.0235) });
    let table = small(Kind::Bricks).step(0.0011, 0.0014) * small(Kind::Brick).curve(&[[0., 0.06], [0.60, 0.10], [0.62, 0.45], [0.85, 0.50], [0.87, 1.]]);
    let edge = inside.curve(&[[0.0028, 0.], [0.0032, 1.], [0.0040, 1.], [0.0044, 0.]]);
    let show = (text * is(0., 0.42) * 0.85).max(graph * is(0.42, 0.68)).max(table * is(0.68, 1.) * 0.8) * within;
    Mat { layers: vec![
        Layer { color: one([0.006, 0.010, 0.014]), rough: Some(cloud(0.09, 0.6, 3) * 0.08 + Field::Num(0.10)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
        Layer { glow: one(c.map(|v| v * 0.035)), mask: Some(Field::Num(1.)), ..Default::default() },
        Layer { glow: one(c.map(|v| v * 0.40)), mask: Some(edge), ..Default::default() },
        Layer { glow: one(c.map(|v| (v * 1.1).min(1.))), mask: Some(show.clone()), ..Default::default() },
        // One field in a colour that warns.
        Layer { glow: one([1., 0.46, 0.12]), mask: Some(show * is(0.36, 0.45)), ..Default::default() },
    ] }
}

/// A map on dark glass: lines of height, a grid, rings round the middle, a route and what is marked.
fn map(l: &Looks) -> Mat {
    let c = l.glow.unwrap_or([0.30, 0.82, 1.]);
    let (x, y) = (Field::Axis(0), Field::Axis(1));
    let flat = |size: f64, octaves: u32, seed: u32| Field::Noise(Pattern { stretch: [1., 1., 400.], octaves, rough: 0.55, warp: 0.25, ..pat(Kind::Fbm, size, seed + l.seed) });
    let land = flat(0.80, 3, 401);
    let near = |f: Field, w: f64| f.curve(&[[-w * 1.5, 0.], [-w, 1.], [w, 1.], [w * 1.5, 0.]]);
    let heights = |from: f64, by: f64, n: usize, w: f64| (0..n).map(|k| near(land.clone() + Field::Num(-from - by * k as f64), w)).reduce(|a, b| a.max(b)).unwrap_or(Field::Num(0.));
    let grid = |p: f64, lo: f64| { let g = |f: Field| Field::Wave { of: Box::new(f), period: p }.step(lo, lo + (1. - lo) * 0.5); g(x.clone()).max(g(y.clone())) };
    let ball = |at: [f64; 2], r: f64| Field::Ball { at: [at[0], at[1], 0.], r: [r, r, 99.] };
    let ring = |at: [f64; 2], r: f64, w: f64| near(ball(at, r) + Field::Num(-1.), w / r);
    let [a, b] = l.half;
    let route = near(y.clone() + x.clone() * -0.22 + (Field::Noise(Pattern { stretch: [1., 400., 400.], octaves: 2, ..pat(Kind::Fbm, 0.42, 411) }) + Field::Num(-0.5)) * 0.34, 0.0030) * Field::Wave { of: Box::new(x.clone()), period: 0.030 }.step(0.30, 0.40);
    let seas = land.clone().step(0.44, 0.43);
    let marks = [[-0.46, 0.22], [0.38, -0.30], [0.58, 0.36]].map(|[u, v]| [u * a, v * b]);
    let marked = marks.iter().map(|m| ring(*m, 0.022, 0.0022).max(ball(*m, 0.0075).step(1., 0.9))).reduce(|a, b| a.max(b)).unwrap_or(Field::Num(0.));
    Mat { layers: vec![
        Layer { color: one([0.006, 0.010, 0.014]), rough: Some(cloud(0.09, 0.6, 3) * 0.08 + Field::Num(0.10)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
        Layer { glow: Some(Paint::Ramp(land.clone().curve(&[[0.40, 0.], [0.75, 1.]]), vec![c.map(|v| v * 0.02), c.map(|v| v * 0.05), c.map(|v| v * 0.12), c.map(|v| v * 0.24)])), mask: Some(Field::Num(1.)), ..Default::default() },
        Layer { glow: one(c.map(|v| v * 0.16)), mask: Some(grid(0.20, 0.9985) * (Field::Num(1.) - seas * 0.6)), ..Default::default() },
        Layer { glow: one(c.map(|v| v * 0.42)), mask: Some(heights(0.44, 0.045, 7, 0.0013)), ..Default::default() },
        Layer { glow: one(c.map(|v| (v * 0.95).min(1.))), mask: Some(heights(0.44, 0.135, 2, 0.0026).max(ring([0., 0.], 0.30, 0.0016))), ..Default::default() },
        Layer { glow: one([1., 0.46, 0.12]), mask: Some(route.max(marked)), ..Default::default() },
    ] }
}

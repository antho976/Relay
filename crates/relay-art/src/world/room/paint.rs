//! What furniture is painted with: each stuff in each style, with the wear its years gave it.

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

fn h(c: &str) -> Rgb { hex(c).expect("a colour of this file") }

/// Stuffs light goes through or comes from: not painted.
pub fn stuff(name: &str, l: &Looks) -> Option<Stuff> {
    let of = |s: Stuff| Some(Stuff { name: name.into(), ..s });
    let sci = l.style == "scifi";
    match name {
        "Glass" => of(Stuff { color: Some([0.965, 0.985, 0.975]), rough: Some(0.02), glass: 1., ior: Some(1.5), depth: Some(0.), ..Default::default() }),
        "Liquid" => { let c = l.glow.unwrap_or([0.16, 0.85, 0.55]); of(Stuff { color: Some(c.map(|v| 0.25 + 0.75 * v)), rough: Some(0.02), glass: 1., ior: Some(1.33), depth: Some(if l.kind == "tank" { 0.9 } else { 0.05 }), ..Default::default() }) }
        "Straw" => of(Stuff { color: Some([0.40, 0.29, 0.12]), rough: Some(0.8), metal: Some(0.), ..Default::default() }),
        "Bubble" => of(Stuff { color: Some([1.; 3]), rough: Some(0.), glass: 1., ior: Some(1.02), ..Default::default() }),
        "Bottle" => of(Stuff { color: Some([[0.30, 0.42, 0.18], [0.42, 0.25, 0.10], [0.24, 0.36, 0.30]][l.seed as usize % 3]), rough: Some(0.05), glass: 1., ior: Some(1.5), depth: Some(0.012), ..Default::default() }),
        "Water" => of(Stuff { color: Some([0.30, 0.34, 0.30]), rough: Some(0.03), metal: Some(0.), ..Default::default() }),
        "Wax" => of(Stuff { color: Some([0.72, 0.62, 0.44]), ..Stuff::like("wax")? }),
        "Flame" => of(Stuff { color: Some([0.; 3]), rough: Some(1.), glow: Some([1., 0.50, 0.16]), power: Some(3.5), ..Default::default() }),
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
        "Blanket" | "Rug" | "Hide" | "Accent" | "Banner" => Stuff { sheen: 0.35, ..s },
        "Fire" => Stuff { power: Some(1.7), two_sided: Some(false), ..s },
        "Ember" => Stuff { power: Some(1.6), two_sided: Some(false), ..s },
        "Crystal" => Stuff { power: Some(2.), two_sided: Some(false), ..s },
        "Lacquer" => Stuff { coat: 0.25, coat_rough: Some(0.22), ..s },
        _ => return None,
    })
}

fn one(c: Rgb) -> Option<Paint> { Some(Paint::One(c)) }

fn pat(kind: Kind, size: f64, seed: u32) -> Pattern { Pattern { seed, octaves: 0, ..Pattern::new(kind, size) } }

fn cloud(size: f64, rough: f64, seed: u32) -> Field { Field::Noise(Pattern { rough, warp: 0.3, ..pat(Kind::Fbm, size, seed) }) }

/// The coats of a stuff; none for what is not painted.
pub fn coats(name: &str, l: &Looks) -> Option<Mat> {
    if stuff(name, l).is_some() { return None }
    let (style, a) = (l.style.as_str(), l.age.clamp(0., 1.));
    let look = |wear: f64, dirt: f64, age: f64| Look { wear: (wear + 0.45 * a).min(1.), dirt: (dirt + 0.45 * a).min(1.), age: (age + 0.5 * a).min(1.), seed: l.seed, ..Look::default() };
    let kind = |k: &str| Some(k.to_string());
    let tint = |usual: &str| Some(l.color.unwrap_or_else(|| h(usual)));
    let weave = |usual: &str| Some(l.cloth.unwrap_or_else(|| h(usual)));
    match name {
        "Wood" => match style {
            "medieval" => made("wood", &Look { kind: kind("oak"), color: tint("#5b4028"), rough: Some(0.60), ..look(0.45, 0.40, 0.25) }).map(|m| sawn(m, 0.8 + a * 0.4, l)),
            "modern" => made("wood", &Look { kind: kind("walnut"), color: tint("#6a4a34"), rough: Some(0.42), ..look(0.06, 0.03, 0.) }).map(|m| sawn(m, 0.85, l)),
            "worn" => made("wood", &Look { kind: kind("mahogany"), color: tint("#5a3826"), rough: Some(0.50), wear: 0.14 + 0.16 * a, age: 0.05, ..look(0., 0.10, 0.) }).map(|m| sawn(m, 1., l)),
            _ => made("wood", &Look { kind: kind("ash"), color: tint("#8a7156"), ..look(0.1, 0.1, 0.) }).map(|m| sawn(m, 0.4, l)),
        },
        "Trim" => made("wood", &Look { kind: kind(if style == "modern" { "ash" } else { "pine" }), color: Some(h(if style == "medieval" { "#8a6238" } else { "#a88557" })), ..look(0.3, 0.3, 0.2) }).map(|m| sawn(m, 0.8, l)),
        "Painted" => made("paint", &Look { color: tint("#748a80"), under: "wood".into(), rough: Some(0.52), ..look(0.50, 0., 0.40) }).map(|m| flaked(m, a, l.seed)),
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
        "Panel" => made("paint", &Look { color: tint("#b9bdc0"), under: "steel".into(), rough: Some(0.40), ..look(0.12, 0.08, 0.02) }),
        "Tin" => made("paint", &Look { color: tint("#5c6f62"), under: "steel".into(), rough: Some(0.46), rust: Some(0.35), ..look(0.55, 0.45, 0.45) }),
        "Enamel" => made("paint", &Look { color: Some(h("#d8d2c2")), under: "iron".into(), rough: Some(0.22), rust: Some(0.35), ..look(0.30, 0., 0.10) }),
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
        "Drape" => made("cloth", &Look { color: Some(l.cloth.unwrap_or_else(|| h(match style { "medieval" => "#5a2a20", "modern" => "#c9bda6", "worn" => "#7d7355", _ => "#5a646e" }))), scale: 1.3, ..look(0.02, if style == "worn" { 0.45 } else { 0.02 }, if style == "worn" { 0.4 } else { 0. }) }),
        "Accent" => made("cloth", &Look { color: Some(h("#a4552c")), weave: "twill".into(), ..look(0.05, 0.03, 0.) }),
        "Leather" => {
            let c = match style { "medieval" => "#5a2718", "modern" => "#8a4f2a", "worn" => "#5b3320", _ => "#2a2422" };
            made("leather", &Look { color: weave(c), rough: Some(if style == "modern" { 0.46 } else { 0.50 }), ..look(if style == "worn" { 0.75 } else { 0.25 }, if style == "worn" { 0.55 } else { 0.15 }, if style == "worn" { 0.65 } else { 0.1 }) })
        }
        "Linen" => made("cloth", &Look { color: Some(h(if style == "modern" || style == "scifi" { "#d5d0c6" } else { "#b9ab8e" })), ..look(0.05, if style == "worn" { 0.4 } else { 0.05 }, if style == "worn" { 0.4 } else { 0.05 }) }),
        "Sacking" => made("cloth", &Look { color: Some(h("#8a7248")), scale: 2.2, ..look(0.3, 0.45, 0.4) }),
        "Ticking" => made("cloth", &Look { color: Some(h("#b7ab93")), ..look(0.1, 0.35, 0.4) }).map(|mut m| {
            // Its stripes run to the head.
            let w = |p: f64, off: f64, lo: f64| Field::Wave { of: Box::new(Field::Axis(0) + Field::Num(off)), period: p }.step(lo, lo + 0.02);
            m.layers.push(Layer { color: one(h("#46505f")), mask: Some(w(0.060, 0., 0.90).max(w(0.060, 0.013, 0.988)).max(w(0.060, -0.013, 0.988)) * 0.82), ..Default::default() });
            m
        }),
        "Blanket" => {
            let c = match style { "medieval" => "#4a3a26", "modern" => "#9a5f3c", "worn" => "#5a5f6b", _ => "#5b6a78" };
            let mut m = made("cloth", &Look { color: weave(c), weave: if style == "modern" { "knit" } else { "twill" }.into(), scale: if style == "medieval" { 1.6 } else { 1. }, ..look(0.1, 0.2, 0.2) })?;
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
        "Stone" => made(if style == "scifi" { "slate" } else { "marble" }, &Look { color: Some(h("#cfcac0")), rough: Some(0.22), ..look(0.05, 0.03, 0.) }),
        "Rock" => made("limestone", &Look { color: Some(l.color.unwrap_or_else(|| h("#7d7260"))), moss: Some(0.), ..look(0.45, 0.5, 0.4) }).map(toned).map(|m| if l.kind == "wall" { damp(m, a, l.seed) } else { m }),
        "Mortar" => made("plaster", &Look { color: Some(h("#6f6554")), ..look(0.3, 0.7, 0.5) }),
        "Plaster" => match style {
            "medieval" => made("plaster", &Look { color: Some(l.color.unwrap_or_else(|| h("#b8a888"))), ..look(0.25, 0.22, 0.30) }),
            "worn" => {
                let mut m = made("plaster", &Look { color: Some(l.color.unwrap_or_else(|| h("#a9a58c"))), rough: Some(0.80), ..look(0.35, 0.45, 0.35) })?;
                if l.kind == "wall" {
                    // Oil paint up to the hand's height, a line over it, peeling where damp got behind.
                    let low = (Field::Axis(2) + (cloud(0.3, 0.5, 61) + Field::Num(-0.5)) * 0.004).step(1.302, 1.300);
                    let left = (cloud(0.16, 0.66, 62 + l.seed) + Field::Edge(0.03) * -0.4).step(0.33, 0.36);
                    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.4, 0.6, 63), vec![h("#3f5247"), h("#4b6053")])), rough: Some(cloud(0.1, 0.6, 64) * 0.2 + Field::Num(0.34)), height: Some(Field::Num(0.0004)), mask: Some(low.clone() * left.clone()), ..Default::default() });
                    let z = Field::Axis(2);
                    m.layers.push(Layer { color: one(h("#2a2f2a")), rough: Some(Field::Num(0.45)), mask: Some(z.curve(&[[1.302, 0.], [1.304, 1.], [1.326, 1.], [1.328, 0.]]) * left), ..Default::default() });
                }
                // Water that ran down it.
                m.layers.push(Layer { color: one([0.52, 0.42, 0.28]), mask: Some(Field::Noise(Pattern { stretch: [1., 1., 9.], rough: 0.6, ..pat(Kind::Fbm, 0.16, 65 + l.seed) }).step(0.52, 0.80) * cloud(0.8, 0.5, 66 + l.seed).step(0.45, 0.65) * (0.5 * a + 0.1)), multiply: true, ..Default::default() });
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
        "Lead" => made("steel", &Look { color: Some(h("#4c4e50")), rough: Some(0.55), ..look(0.2, 0.5, 0.5) }),
        "Floor" => match style {
            "modern" => made("wood", &Look { kind: kind("oak"), color: Some(l.color.unwrap_or_else(|| h("#a98a66"))), rough: Some(0.42), ..look(0.05, 0.04, 0.) }).map(|m| sawn(m, 0.45, l)),
            "worn" => made("wood", &Look { kind: kind("pine"), color: Some(l.color.unwrap_or_else(|| h("#6a4a2f"))), rough: Some(0.55), wear: 0.12 + 0.16 * a, age: 0.06, ..look(0., 0.40, 0.) }).map(|m| sawn(m, 1.1, l)),
            _ => made("wood", &Look { kind: kind("oak"), color: Some(l.color.unwrap_or_else(|| h("#5f452f"))), rough: Some(0.62), ..look(0.35, 0.40, 0.30) }).map(|m| sawn(m, 1.0, l)),
        },
        "Concrete" => made("concrete", &Look { rough: Some(0.6), ..look(0.3, 0.5, 0.3) }),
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
        "Charred" => made("wood", &Look { kind: kind("oak"), color: Some(h("#1d1613")), rough: Some(0.9), ..look(0.3, 0.4, 0.6) }).map(|mut m| { m.layers.push(Layer { color: one(h("#6e6862")), rough: Some(Field::Num(0.97)), mask: Some(cloud(0.03, 0.7, 4).step(0.55, 0.75) * Field::Facing([0., 0., 1.]).step(-0.2, 0.8) * 0.8), ..Default::default() }); m }),
        "Ash" => made("earth", &Look { color: Some(h("#77716a")), ..look(0., 0.1, 0.) }),
        "Broth" => made("ceramic", &Look { color: Some(h("#5a3a1a")), rough: Some(0.12), ..look(0., 0., 0.) }),
        "Wick" => made("cloth", &Look { color: Some(h("#120e0c")), ..look(0., 0., 0.) }),
        "Fringe" => made("rope", &Look { color: Some(h("#b7a685")), scale: 0.5, ..look(0., if style == "worn" { 0.5 } else { 0.2 }, 0.2) }),
        "Screen" => Some(if matches!(l.kind.as_str(), "dining" | "round" | "coffee") { map(l) } else { screen(l) }),
        "Crust" => made("clay", &Look { color: Some(h("#9a6230")), rough: Some(0.8), ..look(0.6, 0.2, 0.4) }).map(|mut m| { m.layers.push(Layer { color: one(h("#d2a566")), mask: Some(cloud(0.05, 0.6, 4).step(0.5, 0.75) * 0.7), ..Default::default() }); m }),
        "Print" => made("cloth", &Look { color: Some(h("#d9d2c0")), rough: Some(0.9), scale: 0.3, ..look(0., 0.1, 0.1) }).map(|mut m| {
            // Lines of writing, too small to read, with a margin.
            let (x, y) = (Field::Flat(0), Field::Flat(1));
            let row = Field::Wave { of: Box::new(y), period: 0.0082 }.step(0.62, 0.70);
            let word = Field::Noise(Pattern { octaves: 2, rough: 0.6, stretch: [2.5, 1., 1.], ..pat(Kind::Fbm, 0.006, 17) }).step(0.42, 0.47);
            let _ = x;
            m.layers.push(Layer { color: one(h("#3a3a40")), mask: Some(row * word * Field::Facing([0., 0., 1.]).step(0.5, 0.8) * cloud(0.10, 0.4, 12).step(0.36, 0.38) * 0.75), ..Default::default() });
            m
        }),
        "Leaf" => made("leaf", &Look { color: Some(h("#3f6b34")), ..look(0., 0.1, 0.1) }).or_else(|| made("plastic", &Look { color: Some(h("#2f5a30")), rough: Some(0.38), ..look(0., 0.1, 0.) })).map(|mut m| {
            m.layers = vec![Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { stretch: [0.25, 1., 1.], warp: 0.5, rough: 0.6, ..pat(Kind::Fbm, 0.05, 3) }), vec![h("#1f3d22"), h("#2f5a30"), h("#6d8a55")])), rough: Some(Field::Num(0.38)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() }, Layer { color: one(h("#b3b56a")), mask: Some(Field::Edge(0.006).step(0.35, 0.75) * 0.8), ..Default::default() }];
            m
        }),
        // What burns shows its own colour: yellow at its root, red where it goes out, in streaks.
        "Fire" => {
            let streak = Field::Noise(Pattern { stretch: [1., 1., 4.], rough: 0.6, warp: 0.4, ..pat(Kind::Fbm, 0.030, 81) });
            let up = (Field::Axis(2) + Field::Num(-0.60)) * 2.5 + (streak + Field::Num(-0.5)) * 0.95;
            Some(Mat { layers: vec![
                Layer { color: one([0.01, 0.004, 0.002]), rough: Some(Field::Num(1.)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
                Layer { glow: Some(Paint::Ramp(up.curve(&[[0., 0.], [1., 1.]]), vec![[1., 0.66, 0.22], [1., 0.48, 0.09], [1., 0.30, 0.03], [0.85, 0.16, 0.012], [0.66, 0.09, 0.006], [0.30, 0.03, 0.003]])), mask: Some(Field::Num(1.)), ..Default::default() },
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
                Layer { color: Some(Paint::Ramp(hot.clone(), vec![h("#4a4440"), h("#15100e"), h("#120a06")])), rough: Some(Field::Num(0.95)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
                Layer { glow: Some(Paint::Ramp(hot.curve(&[[0.36, 0.], [0.74, 1.]]), vec![[0., 0., 0.], [0.20, 0.018, 0.002], [0.75, 0.12, 0.008], [1., 0.34, 0.04], [1., 0.62, 0.18]])), mask: Some(Field::Num(1.)), ..Default::default() },
            ] })
        }
        "Soil" => made("earth", &Look { color: Some(h("#3a2c20")), ..look(0., 0.3, 0.) }),
        "Brassleaf" => made("gold", &Look { color: Some(h("#a8843f")), rough: Some(0.42), ..look(0.5, 0.6, 0.5) }),
        "Beige" => made("plastic", &Look { color: Some(h("#b3a88c")), rough: Some(0.5), ..look(0.3, 0.4, 0.4) }),
        "Keys" => made("plastic", &Look { color: Some(h(if style == "worn" { "#8f8874" } else { "#33363a" })), rough: Some(0.5), ..look(0.3, 0.3, 0.1) }),
        "Canvas" => Some(canvas(l)),
        "Books" => Some(books(l, style)),
        "Banner" => Some(banner(l)),
        "Rug" => Some(rug(l)),
        "Hide" => Some(hide(l)),
        _ => None,
    }
}

/// A painting: hills under a sky for the old, plain shapes for the new.
fn canvas(l: &Looks) -> Mat {
    let mut m = made("cloth", &Look { color: Some(h("#b9ab8c")), rough: Some(0.6), scale: 0.6, seed: l.seed, ..Look::default() }).unwrap_or_default();
    let (x, z) = (Field::Axis(0), Field::Axis(2));
    let strokes = Field::Noise(Pattern { stretch: [5., 1., 1.], rough: 0.65, warp: 0.4, ..pat(Kind::Fbm, 0.035, 5 + l.seed) });
    let hill = |at: f64, size: f64, seed: u32| (Field::Noise(Pattern { stretch: [1., 1., 40.], octaves: 3, rough: 0.5, ..pat(Kind::Fbm, size, seed + l.seed) }) * 0.30 + Field::Num(at) - z.clone()).step(-0.004, 0.004);
    if l.style == "modern" || l.style == "scifi" {
        m.layers.push(Layer { color: one(h("#ddd4c3")), mask: Some(Field::Num(1.)), ..Default::default() });
        for (c, at, r) in [("#b5613a", [-0.10, 0.36], 0.155), ("#2f3f44", [0.13, 0.27], 0.115), ("#d2a25a", [0.05, 0.44], 0.055)] { m.layers.push(Layer { color: one(h(c)), rough: Some(Field::Num(0.55)), mask: Some((Field::Ball { at: [at[0], 0., at[1]], r: [r, 9., r] } + (strokes.clone() + Field::Num(-0.5)) * 0.05).step(1., 0.985) * 0.95), ..Default::default() }) }
        m.layers.push(Layer { color: one(h("#2a2826")), mask: Some((x * 0.55 + z + Field::Num(-0.24) + (strokes + Field::Num(-0.5)) * 0.02).curve(&[[-0.004, 0.], [-0.002, 1.], [0.002, 1.], [0.004, 0.]]) * 0.9), ..Default::default() });
        return m;
    }
    m.layers.push(Layer { color: Some(Paint::Ramp(z.clone().curve(&[[0.1, 0.], [0.62, 1.]]) * 0.75 + strokes.clone() * 0.35, vec![h("#c79a5a"), h("#a08a6a"), h("#5b6468"), h("#38444c")])), rough: Some(Field::Num(0.42)), mask: Some(Field::Num(1.)), height: Some(strokes.clone() * 4e-4), ..Default::default() });
    for (at, size, c, seed) in [(0.20, 0.50, "#4d5650", 3), (0.12, 0.35, "#39402c", 9), (0.03, 0.22, "#231f14", 15)] { m.layers.push(Layer { color: Some(Paint::Ramp(strokes.clone(), vec![h(c).map(|v| v * 0.6), h(c), h(c).map(|v| v * 1.7)])), rough: Some(Field::Num(0.40)), mask: Some(hill(at, size, seed)), ..Default::default() }) }
    m.layers.push(Layer { color: one([0.62, 0.50, 0.32]), mask: Some(Field::Num(0.55)), multiply: true, ..Default::default() });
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
    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.012, 0.75, 403), vec![h("#23291a"), h("#3b4527"), h("#5a6236")])), rough: Some(Field::Num(0.95)), height: Some(cloud(0.006, 0.7, 404) * 0.0012), mask: Some((cloud(0.16, 0.72, 405 + seed) + Field::Cavity(0.04) * 0.18 + low * 0.16).step(0.72, 0.84) * 0.85), ..Default::default() });
    let run = Field::Noise(Pattern { stretch: [1., 1., 14.], rough: 0.65, warp: 0.2, ..pat(Kind::Fbm, 0.07, 406 + seed) }).step(0.60, 0.80) * cloud(0.9, 0.5, 407 + seed).step(0.48, 0.70);
    m.layers.push(Layer { color: one(h("#a9a596")), rough: Some(Field::Num(0.8)), mask: Some(run * 0.42), ..Default::default() });
    m.layers.push(Layer { color: one([0.60, 0.57, 0.53]), mask: Some(cloud(1.1, 0.55, 408 + seed).step(0.45, 0.75) * 0.6), multiply: true, ..Default::default() });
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

/// Old paint: off in flakes down to grey wood at its edges and low down, a second coat under the first, grime round what is held.
fn flaked(mut m: Mat, a: f64, seed: u32) -> Mat {
    let chips = cloud(0.055, 0.72, 311 + seed) + cloud(0.010, 0.7, 312) * 0.16;
    let where_ = Field::Edge(0.018).step(0.15, 0.95) * 0.24 + cloud(0.55, 0.5, 313 + seed).step(0.45, 0.75) * 0.11;
    let off = chips.clone() + where_;
    let cut = 0.93 - 0.08 * a;
    let grain = Field::Noise(Pattern { stretch: [22., 1., 1.], warp: 0.3, rough: 0.65, ..pat(Kind::Fibres, 0.006, 314) });
    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.02, 0.7, 315), vec![h("#b9b49c"), h("#cfc9b2")])), rough: Some(Field::Num(0.62)), height: Some(Field::Num(-0.0002)), mask: Some(off.clone().step(cut - 0.050, cut - 0.042)), ..Default::default() });
    m.layers.push(Layer { color: Some(Paint::Ramp(grain.clone(), vec![h("#3b2c20"), h("#6b5139"), h("#8f7456"), h("#a48c6f")])), rough: Some(Field::Num(0.85)), height: Some(grain * 0.0003 + Field::Num(-0.0006)), mask: Some(off.step(cut, cut + 0.008)), ..Default::default() });
    m.layers.push(Layer { color: one([0.55, 0.49, 0.40]), rough: Some(Field::Num(0.75)), mask: Some((Field::Cavity(0.035).step(0.2, 0.9) * 0.8 + cloud(0.35, 0.6, 316 + seed).step(0.55, 0.85) * 0.30) * (0.4 + 0.6 * a)), multiply: true, ..Default::default() });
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
    let thread = cloud(0.004, 0.6, 5).step(0.12, 0.35);
    let mut put = |f: Field| m.layers.push(Layer { color: one(gold), rough: Some(Field::Num(0.55)), height: Some(Field::Num(0.0004)), mask: Some(f * thread.clone() * 0.92), ..Default::default() });
    put(ax.clone().curve(&[[half * 0.80, 0.], [half * 0.805, 1.], [half * 0.87, 1.], [half * 0.875, 0.]]));
    // The tails' border keeps to their edge.
    let low = z.clone() + ax.clone() * (0.24 / half) + Field::Num(-0.24);
    put(low.curve(&[[0.045, 0.], [0.047, 1.], [0.070, 1.], [0.072, 0.]]) * ax.clone().step(half * 0.81, half * 0.80));
    let mid = 1.02;
    let r = Field::Ball { at: [0., 0., mid], r: [half * 0.52, 9., half * 0.52] };
    put(r.clone().curve(&[[0.90, 0.], [0.91, 1.], [1., 1.], [1.01, 0.]]));
    let up = abs(z + Field::Num(-mid));
    let arm = (ax.clone() - up.clone() * 0.32).step(half * 0.055, half * 0.05).max((up - ax * 0.32).step(half * 0.055, half * 0.05));
    put(arm * r.clone().step(0.78, 0.76));
    put(r.step(0.15, 0.13));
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
    let high = 0.085;
    let cell = |k: Kind| Field::Noise(Pattern { stretch: [1.75, 1., 1.], shift: 0.5, seed: 7 + l.seed, ..Pattern::new(k, high) });
    let (inside, id) = (cell(Kind::Bricks), cell(Kind::Brick));
    let is = |a: f64, b: f64| id.clone().step(a - 0.001, a + 0.001) * id.clone().step(b + 0.001, b - 0.001);
    let wave = |f: Field, p: f64, lo: f64, hi: f64| Field::Wave { of: Box::new(f), period: p }.step(lo, hi);
    let within = inside.clone().step(0.0075, 0.0080);
    // Writing: rows of words of many lengths.
    let row = wave(y.clone(), 0.0098, 0.60, 0.68);
    let word = Field::Noise(Pattern { octaves: 2, rough: 0.5, stretch: [2., 0.6, 1.], ..pat(Kind::Fbm, 0.009, 11 + l.seed) }).step(0.455, 0.475);
    let text = row.clone() * word;
    // A graph: a line that wanders, and what is under it.
    let level = Field::Noise(Pattern { octaves: 3, rough: 0.6, stretch: [1., 400., 400.], ..pat(Kind::Fbm, 0.035, 21 + l.seed) });
    let local = Field::Wave { of: Box::new(y.clone()), period: high * 2. };
    let over = local - level * 0.9 + Field::Num(-0.05);
    let graph = over.clone().curve(&[[-0.020, 0.], [-0.008, 1.], [0.008, 1.], [0.020, 0.]]).max(over.step(0., -0.02) * wave(x.clone(), 0.0042, 0.4, 0.6) * 0.22);
    // A table of cells, some lit.
    let small = |k: Kind| Field::Noise(Pattern { stretch: [2.2, 1., 1.], seed: 31 + l.seed, ..Pattern::new(k, 0.0115) });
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
    let land = flat(0.62, 5, 401);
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
        Layer { glow: one(c.map(|v| v * 0.16)), mask: Some(grid(0.10, 0.9985).max(seas * grid(0.02, 0.985) * 0.5)), ..Default::default() },
        Layer { glow: one(c.map(|v| v * 0.42)), mask: Some(heights(0.44, 0.022, 14, 0.0011)), ..Default::default() },
        Layer { glow: one(c.map(|v| (v * 0.95).min(1.))), mask: Some(heights(0.44, 0.088, 4, 0.0022).max(ring([0., 0.], 0.16, 0.0014)).max(ring([0., 0.], 0.30, 0.0014)).max(ring([0., 0.], 0.31, 0.0008))), ..Default::default() },
        Layer { glow: one([1., 0.46, 0.12]), mask: Some(route.max(marked)), ..Default::default() },
    ] }
}

/// A rug knotted in rings of border round a field with a medallion; or a plain one with bands at its ends.
fn rug(l: &Looks) -> Mat {
    let [x, y] = l.half;
    let (red, blue, cream, gold) = match l.style.as_str() {
        "medieval" => (l.cloth.unwrap_or_else(|| h("#5c1f18")), h("#1f2a38"), h("#a5946e"), h("#8d6a32")),
        "modern" => (l.cloth.unwrap_or_else(|| h("#c2b8a4")), h("#7d776b"), h("#ded6c6"), h("#9a8f7c")),
        "worn" => (l.cloth.unwrap_or_else(|| h("#6a332a")), h("#3a4148"), h("#9c8f74"), h("#8a734a")),
        _ => (l.cloth.unwrap_or_else(|| h("#2a2f36")), h("#1c2026"), h("#59626c"), h("#b4622c")),
    };
    let mut m = made("cloth", &Look { color: Some(red), weave: "knit".into(), scale: 1.5, wear: 0.2 + 0.4 * l.age, dirt: if l.style == "worn" { 0.6 } else { 0.25 }, age: if l.style == "worn" { 0.7 } else { 0.2 }, seed: l.seed, ..Look::default() }).unwrap_or_default();
    let round = l.kind == "round";
    let abs = |f: Field| f.curve(&[[-9., 9.], [0., 0.], [9., 9.]]);
    let (ax, ay) = (abs(Field::Axis(0)), abs(Field::Axis(1)));
    // Metres in from its rim.
    let r = |c: f64| Field::Ball { at: [0., 0., 0.], r: [c, c, 1e3] };
    let inn = if round { (Field::Num(1.) - r(x)) * x } else { Field::Op { how: crate::tex::field::How::Min, of: vec![Field::Num(x) - ax.clone(), Field::Num(y) - ay.clone()] } };
    let band = |a: f64, b: f64| inn.clone().step(a - 0.002, a + 0.002) * inn.clone().step(b + 0.002, b - 0.002);
    let frayed = cloud(0.05, 0.7, 40 + l.seed).step(0.12, 0.32);
    let mut put = |c: Rgb, f: Field, by: f64| m.layers.push(Layer { color: one(c), mask: Some(f * frayed.clone() * by), ..Default::default() });
    if l.kind == "plain" {
        let e = Field::Num(x) - ax.clone();
        for (a, b, c) in [(0.10, 0.13, cream), (0.16, 0.26, blue), (0.29, 0.32, cream)] { put(c, e.clone().step(a - 0.002, a + 0.002) * e.clone().step(b + 0.002, b - 0.002), 0.9) }
        return m;
    }
    if l.style == "modern" || l.style == "scifi" {
        // Broad shapes, a few lines.
        let n = Field::Noise(Pattern { octaves: 2, rough: 0.4, warp: 0.6, ..pat(Kind::Smooth, 1.1, 71 + l.seed) });
        put(cream, n.clone().step(0.52, 0.53), 0.85);
        put(blue, n.clone().step(0.62, 0.625), 0.75);
        put(gold, n.curve(&[[0.445, 0.], [0.45, 1.], [0.462, 1.], [0.467, 0.]]), 0.9);
        put(blue, band(0., 0.03), 0.8);
        return m;
    }
    let w = x.min(y);
    let (b0, b1) = (w * 0.09, w * 0.30);
    put(blue, band(0., b0 * 0.6), 0.92);
    put(cream, band(b0 * 0.6, b0 * 0.75), 0.9);
    put(blue, band(b0, b1), 0.92);
    // Flowers along the border: a wave of discs, with smaller ones between.
    let mid = (b0 + b1) / 2.;
    let deep = (b1 - b0) / 2.;
    let hill = inn.clone().curve(&[[b0, 0.], [mid, 1.], [b1, 0.]]);
    let p = deep * 2.2;
    let one_way = |f: Field, o: f64| Field::Wave { of: Box::new(f + Field::Num(o)), period: p };
    let side = (Field::Num(x) - ax.clone()) - (Field::Num(y) - ay.clone());
    let near_x = side.clone().step(0.001, -0.001);
    let run = |o: f64| one_way(ay.clone(), o) * near_x.clone() + one_way(ax.clone(), o) * (Field::Num(1.) - near_x.clone());
    put(cream, (hill.clone() + run(0.) + Field::Num(-1.)).step(0.42, 0.46), 0.9);
    put(red, (hill.clone() + run(0.) + Field::Num(-1.)).step(0.66, 0.70), 0.9);
    put(gold, (hill.clone() + run(p / 2.) + Field::Num(-1.)).step(0.62, 0.66), 0.9);
    put(cream, band(b1, b1 + b0 * 0.18), 0.9);
    put(gold, band(b1 + b0 * 0.35, b1 + b0 * 0.45), 0.8);
    // The field: a medallion in steps, corners that answer it, small figures strewn in rows.
    let f = inn.clone().step(b1 + b0 * 0.6, b1 + b0 * 0.62);
    let diamond = |k: f64| (ax.clone() * (1. / (x * k)) + ay.clone() * (1. / (y * k))) + Field::Wave { of: Box::new(ay.clone()), period: w * 0.12 } * 0.05;
    let small = Field::Wave { of: Box::new(Field::Axis(0) + Field::Num(0.01)), period: w * 0.15 } * Field::Wave { of: Box::new(Field::Axis(1)), period: w * 0.15 };
    put(gold, f.clone() * small.clone().step(0.86, 0.90), 0.75);
    put(blue, f.clone() * diamond(0.80).step(1., 0.99), 0.92);
    put(cream, f.clone() * diamond(0.80).curve(&[[0.88, 0.], [0.89, 1.], [0.915, 1.], [0.925, 0.]]), 0.9);
    put(red, f.clone() * diamond(0.56).step(1., 0.99), 0.92);
    put(gold, f.clone() * diamond(0.56).curve(&[[0.84, 0.], [0.86, 1.], [0.90, 1.], [0.92, 0.]]), 0.85);
    put(cream, f.clone() * diamond(0.30).step(1., 0.98), 0.88);
    put(blue, f.clone() * diamond(0.20).step(1., 0.98), 0.9);
    put(gold, f.clone() * diamond(0.08).step(1., 0.95), 0.9);
    put(blue, f.clone() * diamond(1.28).step(1., 1.01), 0.9);
    put(cream, f * diamond(1.28).curve(&[[0.955, 0.], [0.96, 1.], [0.985, 1.], [0.99, 0.]]), 0.85);
    // Each row of knots took the dye a little otherwise.
    m.layers.push(Layer { color: one([0.62, 0.58, 0.54]), mask: Some(Field::Noise(Pattern { stretch: [14., 1., 1.], rough: 0.6, ..pat(Kind::Fbm, 0.05, 81) }).step(0.45, 0.8) * 0.5), multiply: true, ..Default::default() });
    if l.age > 0.4 || l.style == "worn" { m.layers.push(Layer { color: one(h("#9d8f74")), mask: Some(cloud(0.5, 0.62, 90 + l.seed).step(0.56, 0.74) * cloud(0.02, 0.7, 91).step(0.3, 0.6) * 0.75), ..Default::default() }) }
    m
}

fn hide(l: &Looks) -> Mat {
    let c = l.cloth.unwrap_or_else(|| h("#6b4a30"));
    let mut m = made("hair", &Look { color: Some(c), rough: Some(0.85), seed: l.seed, ..Look::default() }).unwrap_or_default();
    let patch = Field::Noise(Pattern { warp: 0.5, rough: 0.55, ..pat(Kind::Fbm, 0.55, 5 + l.seed) });
    m.layers.push(Layer { color: Some(Paint::Ramp(cloud(0.012, 0.8, 3), vec![h("#b8a68a"), h("#e0d3ba")])), rough: Some(Field::Num(0.85)), mask: Some((patch + (cloud(0.02, 0.8, 7) + Field::Num(-0.5)) * 0.10).step(0.53, 0.55) * 0.95), ..Default::default() });
    m
}

//! How a gun is painted: its steel by its finish, what the hand holds with a grip to it, all worn at the edges.

use super::gun::{Gun, HELD};
use crate::tex::field::{Field, Kind};
use crate::tex::mats::{hex, made, Look, Rgb};
use crate::tex::{Layer, Mat, Paint, Texture};

fn h(c: &str) -> Rgb { hex(c).unwrap_or([0.5; 3]) }

/// Lines both ways over what the hand holds, cut on the slant: 1 on the diamonds, 0 in the grooves.
fn diamonds(step: f64) -> Field {
    let line = |s: f64| Field::Wave { of: Box::new(Field::Axis(1) + Field::Axis(2) * s), period: step };
    // The lower of the two, as far as one can multiply.
    line(0.62).step(0.10, 0.60) * line(-0.62).step(0.10, 0.60)
}

/// The coats of each material the pictures hold. Glass and what is lit have none: they stay materials of their own.
pub fn paint(g: &Gun, has: &[&str]) -> Vec<(String, Mat)> {
    let w = g.wear;
    let look = |c: &str, seed: u32| Look { color: Some(h(c)), wear: w, dirt: 0.12 + 0.55 * w, age: 0.10 + 0.55 * w, seed: g.seed.wrapping_add(seed), rust: Some(0.10 * w), ..Look::default() };
    let coats = |name: &str, l: Look| made(name, &l).unwrap_or_default().layers;
    // What the finish is on steel, on bare parts, and on what is moulded.
    let (steel, bare, poly) = match g.finish.as_str() {
        "blued" => ("steel:#1b222d:0.27", "#a9abad", "#26282b"),
        "steel" => ("steel:#a4a6a8:0.30", "#c2c3c4", "#26282b"),
        "tan" => ("paint:#8a734f:0.58", "#85878a", "#7c6646"),
        "olive" => ("paint:#4c5138:0.60", "#85878a", "#454a33"),
        "white" => ("paint:#34383e:0.42", "#b9bbbd", "#d3d5d4"),
        "gold" => ("gold:#e0ac4c:0.22", "#d9d3c4", "#1d1e20"),
        _ => ("paint:#25272a:0.50", "#8d8f92", "#2a2c2f"),
    };
    let held = Field::mark(HELD);
    let (tone, rest) = steel.split_once(':').unwrap_or(("steel", "#808080:0.3"));
    let (color, rough) = rest.split_once(':').unwrap_or((rest, "0.3"));
    let mut out: Vec<(String, Mat)> = Vec::new();
    for m in has {
        let layers = match *m {
            "Steel" => {
                let mut v = coats(tone, Look { rough: rough.parse().ok(), ..look(color, 1) });
                // Blue goes grey, then bright, where it is carried.
                if tone == "steel" && g.finish == "blued" { v.push(Layer { color: Some(Paint::One(h("#8f9396"))), rough: Some(Field::Num(0.30)), mask: Some((Field::Edge(0.0022) * (0.35 + 0.8 * w) + (Field::noise(Kind::Fbm, 0.014, g.seed + 40) + Field::Num(-0.5)) * 0.9).step(0.34, 0.62) * (0.5 + 0.5 * w).min(1.)), ..Layer::default() }) }
                v
            }
            "Bright" => coats("steel", Look { rough: Some(0.28), wear: 0.3 + 0.4 * w, dirt: 0.2 + 0.3 * w, ..look(bare, 2) }),
            "Polymer" => {
                let mut v = coats("plastic", Look { rough: Some(0.52), ..look(poly, 3) });
                // Stippled where it is held: small points close together.
                v.push(Layer { rough: Some(Field::Num(0.68)), height: Some((Field::Num(1.) - Field::noise(Kind::Cells, 0.0019, g.seed + 5)).step(0.25, 0.85) * 2.6e-4), mask: Some(held.clone()), ..Layer::default() });
                v
            }
            "Rubber" => {
                let mut v = coats("rubber", Look { rough: Some(0.80), ..look("#1c1d1e", 4) });
                v.push(Layer { height: Some(diamonds(0.0030) * 3.4e-4), mask: Some(held.clone()), ..Layer::default() });
                v
            }
            "Wood" => {
                let mut v = coats("wood", Look { kind: Some("walnut".into()), color: None, rough: Some(0.40), scale: 0.62, ..look("#6a4226", 6) });
                v.push(Layer { height: Some(diamonds(0.0021) * 3.0e-4), mask: Some(held.clone()), ..Layer::default() });
                v.push(Layer { color: Some(Paint::One(h("#2a170c"))), rough: Some(Field::Num(0.7)), mask: Some(held.clone() * diamonds(0.0021).step(0.5, 0.05) * 0.75), ..Layer::default() });
                v
            }
            "Ivory" => {
                let mut v = coats("bone", Look { rough: Some(0.32), ..look("#dccfb2", 7) });
                v.push(Layer { height: Some(diamonds(0.0032) * 1.6e-4), mask: Some(held.clone() * 0.5), ..Layer::default() });
                v
            }
            "Brass" => coats("brass", Look { rough: Some(0.28), ..look("#c79a4e", 8) }),
            "Mark" => coats("plastic", Look { rough: Some(0.45), wear: 0.2 * w, dirt: 0.1, ..look("#ecebe4", 9) }),
            "Dark" => coats("iron", Look { rough: Some(0.8), color: Some(h("#0b0b0c")), wear: 0., rust: Some(0.), ..look("#0b0b0c", 10) }),
            "Shell" => coats("plastic", Look { rough: Some(0.42), wear: 0.3 * w, ..look("#a3281e", 11) }),
            "Strap" => coats("cloth", Look { weave: "twill".into(), scale: 1.4, ..look("#5a533a", 12) }),
            _ => continue,
        };
        out.push((m.to_string(), Mat { layers }));
    }
    out
}

/// The pictures of a gun `long` metres from end to end, `size` pixels a side: 0 for what suits it.
pub fn texture(g: &Gun, has: &[&str], size: u32, span: crate::recipe::Span) -> Texture {
    let size = if size > 0 { size } else { 2048 };
    Texture {
        mats: paint(g, has), over: Vec::new(), size, auto: false, quick: None, margin: (size / 256).max(2), light: false, plain: true, high: Vec::new(), cage: None,
        // What is looked at down the sights gets more; what is hidden or plain gets less.
        dense: [("Dark", 0.3), ("Strap", 0.6), ("Shell", 0.6)].iter().filter(|d| has.contains(&d.0)).map(|d| (d.0.to_string(), d.1)).collect(),
        keep: false, grain: 1., green: crate::tex::Green::Unreal, out: crate::tex::Out::Glb, lightmap: false, sets: Vec::new(), span,
    }
}

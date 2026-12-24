//! What a robot is painted with: worn paint on its plates, cast and turned steel under them, rubber, and lights.

use super::Robot;
use crate::recipe::Span;
use crate::tex::mats::{hex, made, Look};
use crate::tex::stuff::Stuff;
use crate::tex::{Green, Out, Set, Texture};

/// Colours by a word: the paint, what goes with it for the trim, and for the marks.
pub const COATS: [(&str, &str, &str, &str); 10] = [
    ("olive", "#5a6040", "#33362b", "#d8d3bf"),
    ("sand", "#a88f66", "#4d4133", "#efe6cf"),
    ("white", "#d3d2cb", "#c4571b", "#2a2c30"),
    ("grey", "#6d7378", "#2f3338", "#e2dfd4"),
    ("navy", "#2c3e57", "#b9bcbc", "#e2dfd4"),
    ("red", "#8e2a20", "#2b2a2b", "#e2dfd4"),
    ("yellow", "#c8921c", "#2c2b2a", "#1f1e1d"),
    ("orange", "#c0551a", "#34363a", "#e8e4d8"),
    ("black", "#26282c", "#8b1f1a", "#c9c5ba"),
    ("teal", "#2f6463", "#c9c4b4", "#e2dfd4"),
];

pub const GLOWS: [(&str, &str); 6] = [("cyan", "#35d0ff"), ("amber", "#ff9a2a"), ("red", "#ff2d1c"), ("green", "#4dff7a"), ("white", "#eaf4ff"), ("violet", "#9a5cff")];

#[derive(Debug, Clone)]
pub struct Coat {
    pub paint: [f64; 3],
    pub trim: [f64; 3],
    pub mark: [f64; 3],
    pub glow: [f64; 3],
    pub wear: f64,
    pub dirt: f64,
    pub seed: u32,
    /// None for as large as its size and triangles ask.
    pub size: Option<u32>,
}

pub fn texture(r: &Robot, c: &Coat, span: Span) -> Texture {
    let k = r.height / super::kind(&r.kind).map_or(1.8, |k| k.height);
    // A chip in the paint of something large is larger, though not by as much.
    let scale = match r.kind.as_str() { "drone" => 0.45, "spider" => 0.65, "humanoid" => 0.6, _ => 2.2 } * k.sqrt();
    // What is thin and small is edge nearly all over; and a flier is kept clean, or does not fly.
    let (worn, rust) = match r.kind.as_str() { "drone" => (0.5, 0.), "humanoid" => (0.9, 0.), _ => (1., 0.03) };
    let look = |color: Option<[f64; 3]>, rough: f64, wear: f64, dirt: f64, n: u32| Look { color, rough: Some(rough), wear: (c.wear * wear * worn).clamp(0., 1.), dirt: (c.dirt * dirt).clamp(0., 1.), age: (0.25 + 0.5 * c.dirt).min(1.), scale, seed: c.seed * 7 + n, rust: Some(rust * c.dirt), ..Look::default() };
    let of = |name: &str, l: Look| made(name, &l).expect("a ready material");
    let shade = |c: [f64; 3], by: f64| c.map(|x| (x * by).clamp(0., 1.));
    let mats = vec![
        ("Armor".to_string(), of("paint", look(Some(c.paint), 0.46, 1., 1., 1))),
        ("Trim".to_string(), of("paint", look(Some(c.trim), 0.42, 0.9, 1., 2))),
        ("Mark".to_string(), of("paint", look(Some(c.mark), 0.55, 0.9, 0.8, 3))),
        ("Frame".to_string(), of("steel", look(hex("#4a4c50"), 0.46, 0.8, 1.2, 4))),
        ("Steel".to_string(), of("steel", look(hex("#b4b6b9"), 0.24, 0.7, 0.8, 5))),
        ("Rubber".to_string(), of("rubber", look(Some(shade([0.02, 0.02, 0.021], 1.)), 0.72, 0.4, 0.8, 6))),
        ("Dark".to_string(), of("paint", look(Some([0.012, 0.012, 0.013]), 0.8, 0.1, 0.4, 7))),
    ];
    let size = c.size.unwrap_or(if r.kind == "drone" { 2048 } else { 4096 });
    Texture {
        mats,
        over: Vec::new(),
        size,
        auto: false,
        quick: None,
        margin: (size / 512).max(2),
        light: false,
        plain: false,
        high: Vec::new(),
        cage: None,
        dense: vec![("Mark".into(), 1.6), ("Dark".into(), 0.4), ("Rubber".into(), 0.7)],
        keep: false,
        grain: 1.,
        green: Green::Unreal,
        out: Out::Glb,
        lightmap: false,
        sets: vec![Set { name: "Works".into(), mats: ["Frame", "Steel", "Rubber", "Dark"].map(String::from).to_vec(), size: (size / 2).max(256), margin: (size / 1024).max(2) }],
        span,
    }
}

/// What its lights are called: by their colour, for two robots of one recipe may have two.
pub fn glow(c: &Coat) -> String { format!("Glow_{}", c.glow.map(|x| format!("{:02x}", (x.clamp(0., 1.) * 255.).round() as u8)).concat()) }

/// What no picture says: glass that is dark, and light.
pub fn stuffs(c: &Coat, span: &Span) -> Vec<Stuff> {
    vec![
        Stuff { name: "Lens".into(), color: Some([0.006, 0.008, 0.012]), rough: Some(0.04), metal: Some(0.), span: span.clone(), ..Default::default() },
        Stuff { name: glow(c), color: Some(c.glow.map(|x| 0.3 + 0.7 * x)), rough: Some(0.4), metal: Some(0.), glow: Some(c.glow), power: Some(9.), span: span.clone(), ..Default::default() },
    ]
}

/// What each part of one is like when nothing paints it.
pub fn plain(name: &str) -> &'static str { match name { "Steel" | "Frame" => "steel", "Rubber" | "Dark" | "Lens" => "bakelite", n if n.starts_with("Glow") => "neon", _ => "enamel" } }

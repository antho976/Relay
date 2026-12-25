//! What a robot is painted with: worn paint on its plates, cast and turned steel under them, rubber, and lights.

use super::Robot;
use crate::recipe::Span;
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::stuff::Stuff;
use crate::tex::{grain, Green, Layer, Mat, Out, Paint, Set, Texture};

/// Colours by a word: the paint, what goes with it for the trim, and for the marks.
pub const COATS: [(&str, &str, &str, &str); 10] = [
    ("olive", "#555b3e", "#a8661b", "#d8d3bf"),
    ("sand", "#a88f66", "#7a3a24", "#efe6cf"),
    ("white", "#c3c2ba", "#c4571b", "#2a2c30"),
    ("grey", "#6d7378", "#b8791a", "#e2dfd4"),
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

/// How large a robot's wear is: that of its patterns against a person's things, how far from an edge its paint goes, how
/// high the mud stands on it (metres), and how much of the wear asked for it shows.
///
/// `crisp` puts small chips with a hard border and thin cuts over what is soft: how many of them, 0 none. `chip`: how
/// far in from an edge those come, times `edge`, and how much thicker they are there.
struct Size { grain: f64, edge: f64, mud: f64, worn: f64, crisp: f64, chip: (f64, f64) }

fn size(r: &Robot) -> Size {
    let k = r.height / super::kind(&r.kind).map_or(1.8, |k| k.height);
    // A chip in the paint of something large is larger, though not by as much.
    let g = k.sqrt();
    match r.kind.as_str() {
        // A flier is kept clean, or does not fly.
        "drone" => Size { grain: 0.45 * g, edge: 0.0016 * g, mud: 0., worn: 0.75, crisp: 0.8, chip: (1.7, 0.27) },
        "spider" => Size { grain: 0.65 * g, edge: 0.0036 * g, mud: 0.10 * k, worn: 1., crisp: 0., chip: (0., 0.) },
        "humanoid" => Size { grain: 0.6 * g, edge: 0.0034 * g, mud: 0.10 * k, worn: 0.85, crisp: 2.5, chip: (4., 0.33) },
        _ => Size { grain: 2.6 * g, edge: 0.034 * g, mud: 1.05 * k, worn: 1., crisp: 1., chip: (1.7, 0.27) },
    }
}

fn shade(c: [f64; 3], by: f64) -> [f64; 3] { c.map(|x| (x * by).clamp(0., 1.)) }

fn mix(a: [f64; 3], b: [f64; 3], t: f64) -> [f64; 3] { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) }

/// Paint on plate: it goes at the edges first, in some places more than in others, over a primer that shows round what is
/// bare; rubbed pale beside them, dark in its corners. `part`: some plates were painted at another time.
fn painted(c: [f64; 3], rough: f64, s: &Size, wear: f64, dirt: f64, seed: u32, part: bool) -> Mat {
    let hue = |h: &str| hex(h).expect("a colour of this file");
    let wear = (wear * s.worn).clamp(0., 1.);
    let of = |kind: Kind, size: f64, k: u32| Pattern { octaves: 0, seed: seed.wrapping_mul(131).wrapping_add(k), ..Pattern::new(kind, size * s.grain) };
    let cloud = |size: f64, gain: f64, k: u32| Field::Noise(Pattern { rough: gain, warp: 0.3, ..of(Kind::Fbm, size, k) });
    let ragged = |size: f64, k: u32| Field::Noise(Pattern { rough: 0.72, warp: 0.4, ..of(Kind::Fbm, size / s.grain, k) }) + Field::Num(-0.5);
    let mut v = made("steel", &Look { color: hex("#8d9094"), rough: Some(0.36), wear: 0.3, dirt: 0.3 * dirt, scale: s.grain, seed: seed + 9, rust: Some(0.), ..Look::default() }).expect("a ready material").layers;
    // Whole plates are knocked about and others hardly touched.
    let where_ = cloud(0.30, 0.5, 11).step(0.34, 0.66);
    let gone = Field::Edge(s.edge) * (Field::Num(0.42) + where_.clone() * 0.75) + ragged(s.edge * 3.2, 12) * 1.15 * Field::Edge(s.edge * 2.4).step(0.02, 0.25);
    let cut = 0.98 - 0.72 * wear;
    let tile = |n: &str| grain::number(n).map(|n| (n, s.grain.clamp(0.25, 4.)));
    let num = |x: f64| Some(Field::Num(x));
    v.push(Layer { color: Some(Paint::One(mix(shade(c, 0.45), hue("#6b625a"), 0.55))), rough: num(0.8), metal: num(0.), height: num(5e-5), mask: Some(gone.clone().step(cut + 0.10, cut + 0.07)), fill: 0.6, grain: tile("plaster"), ..Default::default() });
    let on = gone.clone().step(cut, cut - 0.02);
    // No two plates quite of a tone.
    let tone = Field::Num(0.5) + (Field::Part + Field::Num(-0.5)) * 0.42 + (cloud(0.40, 0.55, 13) + Field::Num(-0.5)) * 0.8 + (cloud(0.03, 0.65, 14) + Field::Num(-0.5)) * 0.25;
    v.push(Layer {
        color: Some(Paint::Ramp(tone, [0.80, 0.91, 1., 1.07, 1.16].map(|k| shade(c, k)).to_vec())),
        rough: Some(Field::Num(rough) + (cloud(0.09, 0.62, 15) + Field::Num(-0.5)) * 0.30 + (cloud(0.008, 0.6, 16) + Field::Num(-0.5)) * 0.10),
        metal: num(0.),
        height: Some(Field::Num(1.1e-4) + Field::Noise(of(Kind::Smooth, 0.0024, 17)) * 2e-5 + cloud(0.03, 0.5, 18) * 5e-5),
        mask: Some(on.clone()),
        fill: 0.9,
        grain: tile("paint"),
        ..Default::default()
    });
    if part { v.push(Layer { color: Some(Paint::One(mix(shade(c, 0.40), hue("#5a4a40"), 0.5))), mask: Some(Field::Part.step(0.900, 0.901) * on.clone()), ..Default::default() }) }
    // Rubbed thin and pale beside what is bare.
    v.push(Layer { color: Some(Paint::One(mix(shade(c, 1.45), [0.62, 0.62, 0.60], 0.18))), rough: num((rough - 0.10).max(0.15)), mask: Some((Field::Edge(s.edge * 2.2) + ragged(s.edge * 6., 19) * 0.5).step(0.30, 0.95) * on.clone() * (0.25 + 0.9 * wear).min(0.8)), ..Default::default() });
    // A few long scrapes where it is worn at all.
    v.push(Layer { color: Some(Paint::One(mix(shade(c, 1.5), [0.55; 3], 0.35))), rough: num(0.6), mask: Some(Field::Noise(Pattern { wide: 0.0005 * s.grain, share: (0.5 * wear).min(0.5), ..of(Kind::Scratches, 0.07, 20) }) * where_ * 0.55), ..Default::default() });
    // Runs of dirt down what stands upright, and dust on what lies flat.
    // Some run long and dark and some hardly show: for what is `crisp`.
    let runs = Field::Noise(Pattern { stretch: [1., 1., 8.], rough: 0.6, warp: 0.12, ..of(Kind::Fbm, 0.026, 21) }).step(0.54, 0.86) * if s.crisp > 0. { cloud(0.075, 0.55, 25).step(0.36, 0.66) * 1.15 } else { Field::Num(1.) };
    v.push(Layer { color: Some(Paint::One(hue("#74695a"))), multiply: true, mask: Some(runs * Field::Facing([0., 0., 1.]).step(0.55, 0.05) * (1.1 * dirt).min(0.8)), ..Default::default() });
    v.push(Layer { color: Some(Paint::One(hue("#a3947a"))), rough: num(0.85), mask: Some(Field::Facing([0., 0., 1.]).step(0.55, 1.) * cloud(0.10, 0.65, 22).step(0.40, 0.75) * (0.55 * dirt)), ..Default::default() });
    if s.crisp > 0. && wear > 0. {
        // Knocks of a hand's breadth and less, thickest at the edges: primer, and bare metal within it. Then thin cuts.
        let n = s.crisp * wear;
        let fleck = |k: u32| Field::Noise(Pattern { rough: 0.55, warp: 0.5, ..of(Kind::Fbm, 0.0095, k) });
        let spot = fleck(26) + Field::Edge(s.edge * s.chip.0) * (s.chip.1 + 0.10 * n) + (cloud(0.12, 0.6, 27) + Field::Num(-0.5)) * 0.22;
        let at = 0.925 - 0.05 * n;
        v.push(Layer { color: Some(Paint::One(mix(shade(c, 0.40), hue("#4a4540"), 0.6))), rough: num(0.75), metal: num(0.), height: num(-4e-5), mask: Some(spot.clone().step(at - 0.034 * s.crisp.clamp(1., 1.5), at - 0.026)), ..Default::default() });
        v.push(Layer { color: Some(Paint::One(hue("#a7aaad"))), rough: num(0.38), metal: num(0.9), mask: Some(spot.step(at, at + 0.008)), ..Default::default() });
        for (long, wide, share, k) in [(0.060, 0.00062, 0.50, 28), (0.026, 0.00044, 0.55, 29)] {
            let cut = Field::Noise(Pattern { wide: wide * s.grain, share: share * n, ..of(Kind::Scratches, long, k) }) * cloud(0.09, 0.6, k + 4).step(0.46, 0.56);
            v.push(Layer { color: Some(Paint::One(mix(shade(c, 1.7), [0.66; 3], 0.55))), rough: num(0.5), mask: Some(cut * 0.9), ..Default::default() });
        }
    }
    v.push(corners(s, dirt, &cloud(0.05, 0.66, 24)));
    Mat { layers: v }
}

/// What gathers where nothing wipes it.
fn corners(s: &Size, dirt: f64, cloud: &Field) -> Layer {
    let reach = 0.045 * s.grain;
    let deep = (Field::Ao(reach).turned().step(0.12, 0.80) * 0.95).max(Field::Cavity(reach * 0.35) * 0.9);
    Layer { color: hex("#231d17").map(Paint::One), rough: Some(Field::Num(0.88)), metal: Some(Field::Num(0.)), mask: Some((deep + (cloud.clone() + Field::Num(-0.5)) * 0.7).step(0.16, 0.90) * (0.35 + 1.3 * dirt).min(0.95)), ..Default::default() }
}

pub fn texture(r: &Robot, c: &Coat, span: Span) -> Texture {
    let s = size(r);
    let look = |color: Option<[f64; 3]>, rough: f64, wear: f64, dirt: f64, n: u32| Look { color, rough: Some(rough), wear: (c.wear * wear * s.worn).clamp(0., 1.), dirt: (c.dirt * dirt).clamp(0., 1.), age: (0.25 + 0.5 * c.dirt).min(1.), scale: s.grain, seed: c.seed * 7 + n, rust: Some(0.), ..Look::default() };
    let of = |name: &str, l: Look| made(name, &l).expect("a ready material");
    let coat = |p: [f64; 3], rough: f64, wear: f64, n: u32| painted(p, rough, &s, c.wear * wear, c.dirt, c.seed * 7 + n, r.kind == "spider" && n == 1);
    let flat = |p: [f64; 3], rough: f64| Mat { layers: vec![Layer { color: Some(Paint::One(p)), rough: Some(Field::Num(rough) + (Field::noise(Kind::Fbm, 0.02 * s.grain, c.seed + 40) + Field::Num(-0.5)) * 0.2), metal: Some(Field::Num(0.)), ..Default::default() }] };
    let mats = vec![
        ("Armor".to_string(), coat(c.paint, 0.46, 1., 1)),
        ("Trim".to_string(), coat(c.trim, 0.42, 0.95, 2)),
        ("Mark".to_string(), coat(c.mark, 0.55, 0.8, 3)),
        ("Frame".to_string(), of("steel", look(hex("#45474b"), 0.48, 0.7, 0.9, 4))),
        ("Steel".to_string(), of("steel", look(hex("#b4b6b9"), 0.26, 0.6, 0.6, 5))),
        ("Rubber".to_string(), of("rubber", look(Some([0.02, 0.02, 0.021]), 0.72, 0.4, 0.8, 6))),
        ("Dark".to_string(), flat([0.013, 0.013, 0.014], 0.62)),
    ];
    // Over all of it: mud as high as it wades, and what its guns and its outlets have blackened.
    let ragged = |size: f64, k: u32| Field::Noise(Pattern { octaves: 0, rough: 0.66, warp: 0.4, seed: c.seed * 53 + k, ..Pattern::new(Kind::Fbm, size) }) + Field::Num(-0.5);
    let mut over = Vec::new();
    if s.mud > 0. && c.dirt > 0. {
        let low = Field::Axis(2).step(s.mud, s.mud * 0.05) + ragged(s.mud * 0.55, 1) * 1.5 + Field::Num((c.dirt - 0.35) * 0.9);
        // It stays in the seams above where it is wiped off what stands out.
        let low = if s.crisp > 0. { low + (Field::Cavity(0.012 * s.grain) + Field::Ao(0.05 * s.grain).turned() * 0.7) * Field::Axis(2).step(s.mud * 1.5, s.mud * 0.6) * 0.75 + ragged(s.mud * 0.12, 7) * 0.8 + Field::Num(-0.22) } else { low };
        over.push(Layer { color: Some(Paint::Ramp(ragged(s.mud * 0.3, 2) + Field::Num(0.5), ["#3f3225", "#5c4a36", "#786449"].iter().filter_map(|h| hex(h)).collect())), rough: Some(Field::Num(0.92)), metal: Some(Field::Num(0.)), mask: Some(low.step(0.62, 0.98) * 0.88), ..Default::default() });
    }
    for (i, (p, far)) in r.built().soot.iter().enumerate() {
        let far = f64::from(*far);
        let near = Field::Near { points: vec![p.map(f64::from)], r: far } + ragged(far * 0.5, 3 + i as u32) * 0.55;
        over.push(Layer { color: hex("#0d0b0a").map(Paint::One), rough: Some(Field::Num(0.9)), metal: Some(Field::Num(0.)), mask: Some(near.step(0.10, 0.85) * (0.45 + c.dirt).min(0.92)), ..Default::default() });
    }
    let size = c.size.unwrap_or(if r.kind == "drone" { 2048 } else { 4096 });
    Texture {
        mats,
        over,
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
        Stuff { name: "Glass".into(), color: Some([0.020, 0.026, 0.024]), rough: Some(0.08), metal: Some(0.), span: span.clone(), ..Default::default() },
        // No light stands on it as a sharp spot.
        Stuff { name: "Visor".into(), color: Some([0.008, 0.011, 0.016]), rough: Some(0.26), metal: Some(0.), span: span.clone(), ..Default::default() },
        Stuff { name: glow(c), color: Some(c.glow.map(|x| 0.3 + 0.7 * x)), rough: Some(0.4), metal: Some(0.), glow: Some(c.glow), power: Some(9.), span: span.clone(), ..Default::default() },
    ]
}

/// What each part of one is like when nothing paints it.
pub fn plain(name: &str) -> &'static str { match name { "Steel" | "Frame" => "steel", "Rubber" | "Dark" | "Lens" | "Glass" | "Visor" => "bakelite", n if n.starts_with("Glow") => "neon", _ => "enamel" } }

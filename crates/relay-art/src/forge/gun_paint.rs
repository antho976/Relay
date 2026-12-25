//! How a gun is painted: its steel by its finish, what the hand holds with a grip to it, all worn at the edges.

use super::gun::Gun;
use super::gun_bench::place;
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::{Layer, Mat, Paint, Rgb, Texture};

fn h(c: &str) -> Rgb { hex(c).unwrap_or([0.5; 3]) }

/// Lines both ways over what the hand holds, cut on the slant: 1 on the diamonds, 0 in the grooves.
fn diamonds(step: f64) -> Field {
    let line = |s: f64| Field::Wave { of: Box::new(Field::Axis(1) + Field::Axis(2) * s), period: step };
    // The lower of the two, as far as one can multiply.
    line(0.62).step(0.10, 0.60) * line(-0.62).step(0.10, 0.60)
}

/// Lighter or darker by so many times.
fn by(c: Rgb, k: f64) -> Rgb { c.map(|x| (x * k).min(1.)) }

/// What all coats of one gun share: how used it is, and noise of its own seed.
#[derive(Clone, Copy)]
struct Hand { wear: f64, seed: u32 }

impl Hand {
    fn cloud(&self, size: f64, k: u32) -> Field { Field::Noise(Pattern { octaves: 4, rough: 0.6, seed: self.seed.wrapping_mul(7919).wrapping_add(k), ..Pattern::new(Kind::Fbm, size) }) }

    /// How much hands, cloth and a holster rub it: outer corners alone, for they reach into no slot and no recess; some lengths of
    /// one all day and others hardly, more on what is worked by hand. Goes over into the flat by degrees.
    fn rubbed(&self, wide: f64) -> Field {
        let touched = self.cloud(0.034, 1).step(0.40, 0.64) * 0.75 + Field::Num(0.25);
        let handled = Field::mark("use") * 0.45 + Field::Num(0.75);
        // Years of it reach the blunter corners too, still those of the whole gun alone.
        let long = ((self.wear - 0.35) * 1.6).clamp(0., 1.);
        let proud = if long > 0. { Field::Proud(0.012).max(Field::Proud(0.032) * long) } else { Field::Proud(0.012) };
        (Field::Edge(wide * (0.65 + 1.2 * self.wear)) * proud * 1.8).most(1.) * touched * handled * (self.cloud(0.005, 2) * 1.5 + Field::Num(0.35))
    }

    /// Where that has taken the coat off: `at` 0 for its first signs, 1 for bare metal.
    fn edges(&self, wide: f64, at: f64) -> Field {
        let from = 0.02 + 0.10 * at + 0.30 * (1. - self.wear);
        self.rubbed(wide).step(from, from + 0.26) * (0.2 + 2.6 * self.wear).min(1.)
    }

    /// Long thin scratches, a few.
    fn scratches(&self, k: u32) -> Field {
        Field::Noise(Pattern { share: 0.10 + 0.30 * self.wear, seed: self.seed.wrapping_add(k), ..Pattern::new(Kind::Scratches, 0.030) }).step(0.35, 0.9) * (0.15 + 0.55 * self.wear)
    }

    /// Old oil and dust where nothing wipes it off.
    fn grime(&self) -> Layer {
        let w = self.wear;
        let mask = (Field::Cavity(0.0035) * 0.9 + Field::Ao(0.02).turned().step(0.35, 1.) * 0.5 + (self.cloud(0.012, 3) + Field::Num(-0.5)) * 0.5).step(0.25, 0.95) * (0.18 + 0.55 * w);
        Layer { color: Some(Paint::One(h("#2b2620"))), rough: Some(Field::Num(0.78)), metal: Some(Field::Num(0.)), mask: Some(mask), ..Layer::default() }
    }

    /// One even coat, its tone and shine moving a little over it.
    fn coat(&self, c: Rgb, rough: f64, metal: f64, k: u32) -> Layer {
        Layer { color: Some(Paint::Ramp(self.cloud(0.055, k), vec![by(c, 0.86), c, by(c, 1.13)])), rough: Some((self.cloud(0.020, k + 1) + Field::Num(-0.5)) * 0.16 + Field::Num(rough)), metal: Some(Field::Num(metal)), ..Layer::default() }
    }

    /// A dyed or painted steel: its coat, gone to bright metal along the edges, scratched.
    fn finish(&self, c: Rgb, rough: f64, metal: f64, bare: Rgb) -> Vec<Layer> {
        let handled = Field::Ao(0.02).step(0.55, 0.95) * self.cloud(0.030, 11).step(0.45, 0.75) * (0.15 + 0.7 * self.wear);
        vec![
            self.coat(c, rough, metal, 10),
            // Hands polish it before they take it off.
            Layer { color: Some(Paint::One(by(c, 1.7))), rough: Some(Field::Num((rough - 0.14).max(0.22))), metal: Some(Field::Num(metal.max(0.4))), mask: Some(handled.max(self.edges(0.0045, 0.) * 0.8)), ..Layer::default() },
            Layer { color: Some(Paint::One(bare)), rough: Some(Field::Num(0.40)), metal: Some(Field::Num(1.)), mask: Some((self.edges(0.0024, 1.) * 0.9).max(self.scratches(12) * 0.6)), ..Layer::default() },
            self.grime(),
        ]
    }

    /// Bare metal: ground along the gun, scuffed where it is used.
    fn bright(&self, c: Rgb, rough: f64) -> Vec<Layer> {
        let ground = Field::Noise(Pattern { stretch: [1., 26., 1.], octaves: 2, seed: self.seed.wrapping_add(20), ..Pattern::new(Kind::Fbm, 0.0012) });
        let mut coat = self.coat(c, rough, 1., 21);
        coat.rough = coat.rough.map(|r| r + (ground + Field::Num(-0.5)) * 0.14);
        vec![
            coat,
            Layer { color: Some(Paint::One(by(c, 0.62))), rough: Some(Field::Num(rough + 0.22)), metal: Some(Field::Num(1.)), mask: Some((self.cloud(0.016, 23).step(0.62 - 0.22 * self.wear, 0.80 - 0.22 * self.wear)).max(self.scratches(24)) * (0.25 + 0.55 * self.wear)), ..Layer::default() },
            self.grime(),
        ]
    }

    /// Moulded: a fine even grain, polished where it is carried.
    fn moulded(&self, c: Rgb, rough: f64) -> Vec<Layer> {
        let mut coat = self.coat(c, rough, 0., 30);
        coat.height = Some(Field::Noise(Pattern { octaves: 2, seed: 31, ..Pattern::new(Kind::Fbm, 0.0013) }) * 3.5e-5);
        vec![
            coat,
            Layer { color: Some(Paint::One(by(c, 1.55))), rough: Some(Field::Num(rough - 0.16)), mask: Some(self.edges(0.0036, 0.3) * 0.6), fill: 0.6, ..Layer::default() },
            self.grime(),
        ]
    }
}

/// A long round panel on each side of a grip, a hand's place round the middle of it.
fn place_of(g: &Gun) -> Option<Field> {
    let (b, from) = g.bench();
    let c = b.points.iter().find(|p| p.name == "grip_main").map(|p| place(p.at, from))?;
    // Down the grip as it leans, on its two sides.
    let points = [-1.2, -0.6, 0., 0.6, 1.2].iter().flat_map(|k| [1., -1.].map(|s| [c[0] + s * 0.0155, c[1] + 0.0052 * k, c[2] - 0.0165 * k])).collect();
    Some(Field::Near { points, r: 0.019 }.step(0.30, 0.34))
}

/// The panels cut into a long wooden stock, on both sides where the hands go: 1 in one, 0 off it.
fn panels(g: &Gun) -> Option<Field> {
    let (b, from) = g.bench();
    let at = |n: &str| b.points.iter().find(|p| p.name == n).map(|p| place(p.at, from));
    let side = Field::Facing([1., 0., 0.]).max(Field::Facing([-1., 0., 0.])).step(0.50, 0.62);
    // How far along it from a hand's place, how low and how high.
    let one = |c: [f64; 3], long: f64, z: [f64; 2]| Field::Room([-0.1, c[1] - long, c[2] + z[0]], [0.1, c[1] + long, c[2] + z[1]]).step(0.0002, -0.0002) * side.clone();
    let fore = at("grip_off").filter(|_| matches!(g.kind.as_str(), "shotgun" | "sniper" | "rifle")).map(|c| one(c, 0.046, if g.kind == "shotgun" { [0.005, 0.0185] } else { [0.006, 0.026] }));
    let wrist = at("grip_main").filter(|_| g.kind == "shotgun" && g.stock == "classic").map(|c| one(c, 0.026, [-0.010, 0.012]));
    match (fore, wrist) { (Some(a), Some(b)) => Some(a.max(b)), (a, b) => a.or(b) }
}

/// The coats of each material the pictures hold. Glass and what is lit have none: they stay materials of their own.
pub fn paint(g: &Gun, has: &[&str]) -> Vec<(String, Mat)> {
    let w = g.wear;
    let o = Hand { wear: w, seed: g.seed };
    let ready = |name: &str, l: Look| made(name, &l).unwrap_or_default().layers;
    let look = |seed: u32| Look { wear: w, dirt: 0.10 + 0.4 * w, age: 0.10 + 0.4 * w, seed: g.seed.wrapping_add(seed), rust: Some(0.), ..Look::default() };
    // What the finish is on steel (its tone, shine and how much of a metal it looks), on bare parts, and on what is moulded.
    let (steel, bare, poly) = match g.finish.as_str() {
        "blued" => (("#2b3039", 0.26, 0.92), "#a4a6a9", "#36393d"),
        "steel" => (("#a2a4a6", 0.30, 1.), "#bcbdbe", "#36393d"),
        "tan" => (("#80745c", 0.60, 0.), "#85878a", "#746852"),
        "olive" => (("#4a4e3c", 0.60, 0.), "#85878a", "#434736"),
        "white" => (("#40454c", 0.42, 0.5), "#b9bbbd", "#cfd1d0"),
        "gold" => (("#e3bb70", 0.22, 1.), "#d6d0c2", "#2a2c2f"),
        _ => (("#3a3d41", 0.42, 0.55), "#a0a2a5", "#383b3f"),
    };
    // Pushed onto a coat where the hand is: `all` over it, or in a panel on each side.
    let grip = place_of(g);
    let polymer = |held: bool| {
        let mut v = o.moulded(h(poly), 0.54);
        // Stippled: small points close together.
        let points = (Field::Num(1.) - Field::noise(Kind::Cells, 0.0016, g.seed + 5)).step(0.15, 0.80);
        if held { v.insert(1, Layer { rough: Some(Field::Num(0.66)), height: Some(points * 2.6e-4), ..Layer::default() }) }
        v
    };
    let rubber = |held: bool| {
        let mut v = o.moulded(h("#292a2c"), 0.72);
        if held { v.insert(1, Layer { height: Some(diamonds(0.0030) * 4.0e-4), ..Layer::default() }) }
        v
    };
    let wood = |on: Option<Field>| {
        let mut v = ready("wood", Look { kind: Some("walnut".into()), rough: Some(0.38), scale: 0.62, wear: 0.6 * w, ..look(6) });
        if let Some(on) = on {
            let cut = diamonds(0.0021);
            v.push(Layer { color: Some(Paint::One(h("#2c190d"))), rough: Some(Field::Num(0.62)), mask: Some(on.clone() * cut.clone().step(0.55, 0.05) * 0.8), ..Layer::default() });
            v.push(Layer { height: Some(cut * 3.2e-4), mask: Some(on), ..Layer::default() });
        }
        v
    };
    let ivory = |on: Option<Field>| {
        let c = h("#dccfb0");
        let mut v = vec![Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { octaves: 3, stretch: [1., 1., 7.], seed: g.seed + 50, ..Pattern::new(Kind::Fbm, 0.006) }), vec![by(c, 0.84), c, by(c, 1.08)])), ..o.coat(c, 0.32, 0., 51) }];
        if let Some(on) = on { v.push(Layer { height: Some(diamonds(0.0032) * 1.6e-4), mask: Some(on), ..Layer::default() }) }
        v.push(Layer { color: Some(Paint::One(h("#7a5a30"))), mask: Some((Field::Cavity(0.003) + Field::Ao(0.02).turned().step(0.3, 1.) * 0.6).step(0.1, 1.) * (0.25 + 0.4 * w)), ..Layer::default() });
        v
    };
    let mut out: Vec<(String, Mat)> = Vec::new();
    for m in has {
        let layers = match *m {
            "Steel" if steel.2 == 1. => o.bright(h(steel.0), steel.1),
            "Steel" => o.finish(h(steel.0), steel.1, steel.2, h("#95979a")),
            // What is painted by the pot has a black barrel; what is hung on a gun is black on any.
            "Barrel" if steel.2 == 1. => o.bright(h(steel.0), steel.1),
            "Barrel" if steel.2 > 0. => o.finish(h(steel.0), steel.1, steel.2, h("#95979a")),
            "Barrel" => o.finish(h("#303338"), 0.44, 0.5, h("#95979a")),
            // It has not been on it as long.
            "Gear" => Hand { wear: w * 0.6, ..o }.finish(h("#303338"), 0.44, 0.5, h("#95979a")),
            "Bright" => o.bright(h(bare), 0.30),
            "Polymer" => polymer(false),
            "Rubber" => rubber(false),
            "Wood" => wood(panels(g)),
            "Ivory" => ivory(None),
            "Grip" => match g.grip.as_str() { "rubber" => rubber(true), "wood" => wood(grip.clone()), "ivory" => ivory(grip.clone()), _ => polymer(true) },
            "Brass" => o.bright(h("#b08f5c"), 0.28),
            "Mark" => vec![o.coat(h("#e9e8e0"), 0.5, 0., 60)],
            "Dark" => vec![Layer { color: Some(Paint::One(h("#08080a"))), rough: Some(Field::Num(0.85)), metal: Some(Field::Num(0.)), ..Layer::default() }],
            "Shell" => vec![o.coat(h("#9c241b"), 0.42, 0., 61), o.grime()],
            "Strap" => ready("cloth", Look { color: Some(h("#5a533a")), weave: "twill".into(), scale: 1.4, ..look(12) }),
            _ => continue,
        };
        out.push((m.to_string(), Mat { layers }));
    }
    out
}

/// The pictures of a gun `long` metres from end to end, `size` pixels a side: 0 for what suits it.
pub fn texture(g: &Gun, has: &[&str], size: u32, span: crate::recipe::Span) -> Texture {
    // About 0.4 mm a pixel on any of them.
    let size = if size > 0 { size } else if matches!(g.kind.as_str(), "pistol" | "revolver" | "flintlock") { 1024 } else { 2048 };
    Texture {
        mats: paint(g, has), over: Vec::new(), size, auto: false, quick: None, rough: false, shown: None, margin: (size / 256).max(2), light: false, plain: true, high: Vec::new(), cage: None,
        // What is looked at down the sights gets more; what is hidden or plain gets less.
        dense: [("Dark", 0.3), ("Strap", 0.6), ("Shell", 0.6)].iter().filter(|d| has.contains(&d.0)).map(|d| (d.0.to_string(), d.1)).collect(),
        keep: false, grain: 1., green: crate::tex::Green::Unreal, out: crate::tex::Out::Glb, lightmap: false, sets: Vec::new(), span,
    }
}

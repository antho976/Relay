//! How a gun is painted: its steel by its finish, what the hand holds with a grip to it, all worn at the edges.

use super::gun::Gun;
use super::gun_bench::place;
use crate::tex::field::{Field, How, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::{grain, Layer, Mat, Paint, Rgb, Texture};

fn h(c: &str) -> Rgb { hex(c).unwrap_or([0.5; 3]) }

/// Lines both ways over what the hand holds, cut on the slant: 1 on the diamonds, 0 in the grooves.
fn diamonds(step: f64) -> Field {
    let line = |s: f64| Field::Wave { of: Box::new(Field::Axis(1) + Field::Axis(2) * s), period: step };
    // The lower of the two: a point on each, straight sides, a sharp groove between.
    Field::Op { how: How::Min, of: vec![line(0.62), line(-0.62)] }.step(0.04, 0.96)
}

/// Lighter or darker by so many times.
fn by(c: Rgb, k: f64) -> Rgb { c.map(|x| (x * k).min(1.)) }

/// What all coats of one gun share: how used it is, and noise of its own seed.
#[derive(Clone, Copy)]
struct Hand { wear: f64, seed: u32 }

/// A coat with the last millimetre of its stuff on it ([`grain`]).
fn on(tile: &str, l: Layer) -> Layer { finer(tile, 1., l) }
/// The same, that so large: what is baked on an alloy is as thin as a breath, and its peel a third of a car's.
fn finer(tile: &str, size: f64, l: Layer) -> Layer { Layer { grain: grain::number(tile).map(|n| (n, size)), ..l } }

impl Hand {
    fn cloud(&self, size: f64, k: u32) -> Field { Field::Noise(Pattern { octaves: 4, rough: 0.6, seed: self.seed.wrapping_mul(7919).wrapping_add(k), ..Pattern::new(Kind::Fbm, size) }) }

    /// A cloud about nothing, so much of it.
    fn stir(&self, size: f64, k: u32, by: f64) -> Field { (self.cloud(size, k) + Field::Num(-0.5)) * by }

    /// How much hands, cloth and a holster are at an edge: outer corners more than those of a slot, some lengths of one all
    /// day and others hardly, and most what is worked by hand.
    fn touched(&self) -> Field {
        (Field::Proud(0.012) * 0.75 + Field::Num(0.25)) * (Field::mark("use") * 0.45 + Field::Num(0.70)) * (self.cloud(0.030, 1).step(0.36, 0.66) * 0.75 + Field::Num(0.30))
    }

    /// Where that has taken the coat off: a line along the very edge, broken, no wider than `wide` when it is much used.
    fn bare(&self, wide: f64) -> Field {
        let w = self.wear;
        let at = 0.66 - 0.44 * w;
        (Field::Rim(wide * (0.55 + 0.9 * w)) * self.touched() * 1.25 + self.stir(0.0150, 2, 0.50) + self.stir(0.0030, 4, 0.16)).step(at, at + 0.20) * (w * 5.).min(1.)
    }

    /// Round that, wider and softer: where the coat is so thin that what is under it greys it. Nothing goes from black to bright
    /// in one step.
    fn thin(&self, wide: f64) -> Field {
        let w = self.wear;
        let at = 0.50 - 0.40 * w;
        (Field::Rim(wide * (0.8 + 1.2 * w)) * self.touched() * 1.25 + self.stir(0.0150, 2, 0.50) + self.stir(0.0040, 7, 0.20)).step(at, at + 0.42) * (w * 4.).min(1.)
    }

    /// Beside that and before it: where a thing is only rubbed smooth.
    fn smooth(&self) -> Field {
        let w = self.wear;
        ((Field::Rim(0.0035) * 0.7 + Field::mark("use") * 0.55) * self.touched() + self.stir(0.012, 5, 0.35)).step(0.34 - 0.20 * w, 0.80 - 0.20 * w)
    }

    /// Thin scratches: a few, and together where it was knocked or set down.
    fn scratches(&self, k: u32) -> Field {
        let lot = |size: f64, wide: f64, k: u32| Field::Noise(Pattern { share: 0.10 + 0.45 * self.wear, wide, seed: self.seed.wrapping_mul(31).wrapping_add(k), ..Pattern::new(Kind::Scratches, size) });
        lot(0.041, 0.00022, k).max(lot(0.017, 0.00016, k + 1) * 0.7) * self.cloud(0.045, k + 2).step(0.52, 0.72) * (0.2 + 0.7 * self.wear)
    }

    /// Old oil and dust where nothing wipes it off: along the foot of every step, in cuts and round what stands on it.
    fn grime(&self, c: &str, by: f64) -> Layer {
        let w = self.wear;
        let low = Field::Crease(0.0022) * 0.75 + Field::Cavity(0.0035) * 0.55 + Field::Ao(0.02).turned().step(0.35, 1.) * 0.3;
        Layer { color: Some(Paint::One(h(c))), rough: Some(Field::Num(0.80)), metal: Some(Field::Num(0.)), mask: Some((low + self.stir(0.012, 3, 0.6) + self.stir(0.0025, 6, 0.3)).step(0.28, 1.05) * ((0.22 + 0.65 * w) * by)), ..Layer::default() }
    }

    /// One even coat: its tone hardly moves over it, its shine a little more.
    fn coat(&self, c: Rgb, rough: f64, metal: f64, k: u32) -> Layer {
        Layer { color: Some(Paint::Ramp(self.cloud(0.060, k), vec![by(c, 0.92), c, by(c, 1.07)])), rough: Some(self.stir(0.035, k + 1, 0.10) + Field::Num(rough)), metal: Some(Field::Num(metal)), ..Layer::default() }
    }

    /// Light alloy, blasted and sprayed: dead matt, even, with the least of a tooth. Bright metal where it is through.
    fn sprayed(&self, c: Rgb, rough: f64, bare: Rgb) -> Vec<Layer> {
        let mut coat = finer("sprayed", 0.35, self.coat(c, rough, 0., 10));
        coat.height = Some(Field::Noise(Pattern { octaves: 2, seed: 13, ..Pattern::new(Kind::Fbm, 0.0011) }) * 1.4e-5);
        vec![
            coat,
            // Hands polish it before they take it off.
            Layer { color: Some(Paint::One(by(c, 1.12))), rough: Some(Field::Num(rough - 0.17)), mask: Some(self.smooth() * 0.8), ..Layer::default() },
            Layer { color: Some(Paint::One(by(c, 1.9))), rough: Some(Field::Num(rough - 0.05)), mask: Some(self.scratches(12) * 0.55), ..Layer::default() },
            self.grime("#4b443a", 0.7),
            // Worn to a grey sheen first, and only on the very edge through.
            Layer { color: Some(Paint::One(mixed(c, bare, 0.34))), rough: Some(Field::Num(rough - 0.08)), metal: Some(Field::Num(0.45)), mask: Some(self.thin(0.0022) * 0.75), ..Layer::default() },
            on("polished", Layer { color: Some(Paint::One(bare)), rough: Some(Field::Num(0.34)), metal: Some(Field::Num(1.)), mask: Some(self.bare(0.0012)), ..Layer::default() }),
        ]
    }

    /// Steel under a skin made on it, blued or blackened: deep, even, the lines it was ground in so fine that only the light on
    /// them tells which way they go (the tile "machined", each solid its own way).
    fn skinned(&self, c: Rgb, rough: f64, bare: Rgb) -> Vec<Layer> {
        vec![
            on("machined", self.coat(c, rough, 0.92, 10)),
            // Gone thin where it is carried: brown first, then grey.
            Layer { color: Some(Paint::One(mixed(by(c, 2.3), h("#6b625a"), 0.45))), rough: Some(Field::Num((rough - 0.05).max(0.2))), mask: Some(self.smooth() * (0.25 + 0.6 * self.wear)), ..Layer::default() },
            Layer { color: Some(Paint::One(by(bare, 0.62))), rough: Some(Field::Num(rough + 0.06)), mask: Some(self.scratches(12) * 0.6), ..Layer::default() },
            self.grime("#1b1713", 0.9),
            Layer { color: Some(Paint::One(mixed(by(bare, 0.5), c, 0.35))), rough: Some(Field::Num(rough)), mask: Some(self.thin(0.0016) * 0.8), ..Layer::default() },
            on("polished", Layer { color: Some(Paint::One(bare)), rough: Some(Field::Num(0.27)), metal: Some(Field::Num(1.)), mask: Some(self.bare(0.0007)), ..Layer::default() }),
        ]
    }

    /// Bare steel that is oiled and slid on: ground along the gun, duller and browner where nothing touches it.
    fn bright(&self, c: Rgb, rough: f64) -> Vec<Layer> {
        vec![
            on("machined", self.coat(c, rough, 1., 21)),
            Layer { color: Some(Paint::One(mixed(by(c, 0.55), h("#5b4a38"), 0.35))), rough: Some(Field::Num(rough + 0.14)), mask: Some((Field::Ao(0.02).turned().step(0.10, 0.75) * 0.7 + Field::Crease(0.004) * 0.4 + self.stir(0.022, 23, 0.8)).step(0.25, 0.9) * (0.35 + 0.45 * self.wear)), ..Layer::default() },
            Layer { color: Some(Paint::One(by(c, 0.8))), rough: Some(Field::Num(rough + 0.16)), mask: Some(self.scratches(24) * 0.8), ..Layer::default() },
            self.grime("#1b1511", 1.1),
            on("polished", Layer { color: Some(Paint::One(by(c, 1.12))), rough: Some(Field::Num((rough - 0.10).max(0.14))), mask: Some((Field::Rim(0.0012) * self.touched() + self.stir(0.012, 5, 0.3)).step(0.30, 0.75) * 0.6), ..Layer::default() }),
        ]
    }

    /// Steel baked in bone and charcoal: blue, straw and brown run into each other in clouds, hard and glossy; grey where it is
    /// carried.
    fn cased(&self) -> Vec<Layer> {
        let run = Field::Noise(Pattern { octaves: 3, rough: 0.5, warp: 0.6, seed: self.seed.wrapping_add(70), ..Pattern::new(Kind::Fbm, 0.022) }).step(0.18, 0.82);
        let mut v = self.skinned(h("#4c5058"), 0.27, h("#a3a09b"));
        v[0].color = Some(Paint::Ramp(run, ["#39424f", "#4b525c", "#625f58", "#5b4e45", "#464a53"].map(h).to_vec()));
        v[1].color = Some(Paint::One(h("#77746e")));
        v
    }

    /// Moulded: a fine even grain over all of it, polished off where it is carried, scuffed grey at its corners.
    fn moulded(&self, tile: &str, c: Rgb, rough: f64) -> Vec<Layer> {
        let mut coat = on(tile, self.coat(c, rough, 0., 30));
        coat.height = Some((Field::Num(1.) - Field::noise(Kind::Cells, 0.0011, 31)) * 4.5e-5);
        vec![
            coat,
            Layer { rough: Some(Field::Num(rough - 0.17)), mask: Some(self.smooth() * 0.6), fill: 0.6, ..Layer::default() },
            Layer { color: Some(Paint::One(mixed(by(c, 2.2), h("#8d8b86"), 0.18))), rough: Some(Field::Num(rough + 0.08)), mask: Some((self.bare(0.0011) * 0.7).max(self.scratches(33) * 0.5)), fill: 0.5, ..Layer::default() },
            self.grime("#6a6152", 0.60),
        ]
    }
}

fn mixed(a: Rgb, b: Rgb, t: f64) -> Rgb { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) }

/// What is cut or moulded into the panel a hand closes on, each kind of gun its own, 0 to 1.
fn hold(g: &Gun, lean: f64) -> Field {
    let (s, c) = lean.to_radians().sin_cos();
    // Down the grip and across it.
    let down = Field::Axis(2) * c + Field::Axis(1) * -s;
    let over = Field::Axis(1) * c + Field::Axis(2) * s;
    let wave = |f: Field, step: f64| Field::Wave { of: Box::new(f), period: step };
    match g.kind.as_str() {
        // Square points in rows.
        "pistol" => wave(down, 0.0017).step(0.15, 0.75) * wave(over, 0.0017).step(0.15, 0.75),
        // Bars across, fine points between.
        "rifle" => wave(down, 0.0062).step(0.30, 0.55) * (Field::noise(Kind::Cells, 0.0016, g.seed + 5).turned().step(0.10, 0.70) * 0.35 + Field::Num(0.65)),
        // Round studs, every other row between those of the last.
        "smg" => { let k = 0.0042; (wave(down.clone() + over.clone(), k) * wave(down + over * -1., k)).step(0.28, 0.62) }
        // Slanted bars.
        "sniper" => wave(down + over * 0.45, 0.0050).step(0.25, 0.6),
        _ => Field::noise(Kind::Cells, 0.0016, g.seed + 5).turned().step(0.15, 0.80),
    }
}

/// What is cut into the sides of a grip: the panel, and the two lines that frame it.
#[derive(Clone)]
struct Panel { on: Field, frame: Field }

impl Panel {
    /// From a number that falls evenly across its edge, where that is `at`, `line` for the breadth of a line in that.
    fn new(v: &Field, at: f64, line: f64) -> Panel {
        let groove = |a: f64| v.clone().step(a - line, a - line * 0.3) * v.clone().step(a + line, a + line * 0.3);
        Panel { on: v.clone().step(at + line * 0.4, at + line), frame: groove(at).max(groove(at - line * 3.6)) }
    }
}

/// A long round panel on each side of a grip, a hand's place round the middle of it.
fn place_of(g: &Gun) -> Option<Panel> {
    let (b, from) = g.bench();
    let c = b.points.iter().find(|p| p.name == "grip_main").map(|p| place(p.at, from))?;
    // Down the grip as it leans, on its two sides.
    let points = (-8..=8).map(|i| i as f64 * 0.15).flat_map(|k| [1., -1.].map(|s| [c[0] + s * 0.0155, c[1] + 0.0052 * k, c[2] - 0.0165 * k])).collect();
    Some(Panel::new(&Field::Near { points, r: 0.019 }, 0.36, 0.022))
}

/// The panels cut into a long wooden stock, on both sides where the hands go: 1 in one, 0 off it.
fn panels(g: &Gun) -> Option<Panel> {
    let (b, from) = g.bench();
    let at = |n: &str| b.points.iter().find(|p| p.name == n).map(|p| place(p.at, from));
    let side = Field::Facing([1., 0., 0.]).max(Field::Facing([-1., 0., 0.])).step(0.50, 0.62);
    // How far along it from a hand's place, how low and how high.
    let one = |c: [f64; 3], long: f64, z: [f64; 2]| Field::Room([-0.1, c[1] - long, c[2] + z[0]], [0.1, c[1] + long, c[2] + z[1]]) * -1. + (side.clone() + Field::Num(-1.)) * 0.1;
    let fore = at("grip_off").filter(|_| matches!(g.kind.as_str(), "shotgun" | "sniper" | "rifle")).map(|c| one(c, 0.046, if g.kind == "shotgun" { [0.005, 0.0185] } else { [0.006, 0.026] }));
    let wrist = at("grip_main").filter(|_| matches!(g.kind.as_str(), "shotgun" | "pump") && g.stock == "classic").map(|c| if g.kind == "pump" { one(c, 0.021, [-0.017, 0.010]) } else { one(c, 0.026, [-0.010, 0.012]) });
    match (fore, wrist) { (Some(a), Some(b)) => Some(a.max(b)), (a, b) => a.or(b) }.map(|v| Panel::new(&v, 0., 0.0005))
}

/// The coats of each material the pictures hold. Glass and what is lit have none: they stay materials of their own.
pub fn paint(g: &Gun, has: &[&str]) -> Vec<(String, Mat)> {
    let w = g.wear;
    let o = Hand { wear: w, seed: g.seed };
    let ready = |name: &str, l: Look| made(name, &l).unwrap_or_default().layers;
    let look = |seed: u32| Look { wear: w, dirt: 0.10 + 0.4 * w, age: 0.10 + 0.4 * w, seed: g.seed.wrapping_add(seed), rust: Some(0.), ..Look::default() };
    // What the finish is: on the alloy of a frame, on the steel of what moves and is worked, on what is moulded. A steel that
    // is bare has no skin.
    let (alloy, skin, poly) = match g.finish.as_str() {
        "blued" => ("#33363b", Some(("#25282f", 0.27)), "#1f1f1e"),
        "steel" => ("#8b8d8e", None, "#232425"),
        "tan" => ("#8d7a5b", Some(("#4c4a48", 0.42)), "#7b6a4e"),
        "olive" => ("#50563c", Some(("#48494a", 0.42)), "#3f4531"),
        "white" => ("#3a4048", Some(("#484c54", 0.40)), "#cfd1d0"),
        "gold" => ("#8b8d8e", None, "#1f2021"),
        _ => ("#404246", Some(("#393a3e", 0.34)), "#1e1e1d"),
    };
    // A frame that is all steel is of the same as its slide.
    let bare = if g.finish == "gold" { "#e3bb70" } else { "#a9a7a3" };
    let steel = || match skin { Some((c, r)) => o.skinned(h(c), r, h("#8d8b87")), None => o.bright(h(bare), 0.33) };
    // Pushed onto a coat where the hand is: `all` over it, or in a panel on each side.
    let grip = place_of(g);
    let lean = match g.kind.as_str() { "pistol" => 17.5, "rifle" => 21., "smg" => 14., "sniper" => 13., _ => 15. };
    let polymer = |held: bool| {
        let mut v = o.moulded("plastic", h(poly), 0.68);
        if held { v.insert(1, Layer { rough: Some(Field::Num(0.74)), height: Some(hold(g, lean) * 3.4e-4), ..Layer::default() }) }
        v
    };
    let rubber = |held: bool| {
        let mut v = o.moulded("rubber", h("#171716"), 0.86);
        if held { v.insert(1, Layer { height: Some(diamonds(0.0030) * 4.0e-4), ..Layer::default() }) }
        v
    };
    let wood = |on: Option<Panel>| {
        let mut v = ready("wood", Look { kind: Some("walnut".into()), rough: Some(0.48), scale: 0.62, wear: 0.6 * w, ..look(6) });
        // Oiled, sanded and handled for years: its pores are felt, no furrow is.
        v.iter_mut().for_each(|l| if let Some(h) = l.height.take() { l.height = Some(h * 0.3) });
        if let Some(on) = on {
            let cut = diamonds(0.0021);
            v.push(Layer { color: Some(Paint::One(h("#2c190d"))), rough: Some(Field::Num(0.62)), mask: Some((on.on.clone() * cut.clone().step(0.45, 0.02)).max(on.frame.clone()) * 0.8), ..Layer::default() });
            v.push(Layer { height: Some(cut * 3.0e-4 + Field::Num(-1.5e-4)), mask: Some(on.on), ..Layer::default() });
            v.push(Layer { height: Some(Field::Num(-2.2e-4)), mask: Some(on.frame), ..Layer::default() });
        }
        v
    };
    let ivory = |on: Option<Panel>| {
        let c = h("#dccfb0");
        let mut v = vec![Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { octaves: 3, stretch: [1., 1., 7.], seed: g.seed + 50, ..Pattern::new(Kind::Fbm, 0.006) }), vec![by(c, 0.84), c, by(c, 1.08)])), ..o.coat(c, 0.32, 0., 51) }];
        if let Some(on) = on { v.push(Layer { height: Some(diamonds(0.0032) * 1.6e-4), mask: Some(on.on), ..Layer::default() }); v.push(Layer { height: Some(Field::Num(-1.6e-4)), mask: Some(on.frame), ..Layer::default() }) }
        v.push(Layer { color: Some(Paint::One(h("#7a5a30"))), mask: Some((Field::Cavity(0.003) + Field::Ao(0.02).turned().step(0.3, 1.) * 0.6).step(0.1, 1.) * (0.25 + 0.4 * w)), ..Layer::default() });
        v
    };
    let mut out: Vec<(String, Mat)> = Vec::new();
    for m in has {
        let layers = match *m {
            "Alloy" if g.kind == "western" => if g.finish == "blued" { o.cased() } else { steel() },
            "Alloy" if g.finish == "gold" => o.bright(h(bare), 0.24),
            "Alloy" => o.sprayed(h(alloy), 0.50, h("#b3b2ad")),
            // What is painted by the pot has a black barrel.
            "Steel" | "Barrel" => steel(),
            // What is hung on a gun is black on any, and has not been on it as long.
            "Gear" => Hand { wear: w * 0.6, ..o }.sprayed(h("#222326"), 0.50, h("#a5a4a0")),
            "Bright" => o.bright(h("#b2b0ab"), 0.33),
            "Polymer" => polymer(false),
            "Rubber" => rubber(false),
            "Wood" => wood(panels(g)),
            "Ivory" => ivory(None),
            "Grip" => match g.grip.as_str() { "rubber" => rubber(true), "wood" => wood(grip.clone()), "ivory" => ivory(grip.clone()), _ => polymer(true) },
            "Brass" => ready("brass", Look { rust: Some(0.06 + 0.2 * w), wear: 0.3 + 0.5 * w, age: 0.25 + 0.5 * w, dirt: 0.2 + 0.5 * w, ..look(8) }),
            "Mark" => vec![o.coat(h("#c6c4bb"), 0.6, 0., 60)],
            "Dark" => vec![Layer { color: Some(Paint::One(h("#08080a"))), rough: Some(Field::Num(0.85)), metal: Some(Field::Num(0.)), ..Layer::default() }],
            "Shell" => vec![o.coat(h("#9c241b"), 0.42, 0., 61), o.grime("#1d1a16", 1.)],
            "Strap" => ready("cloth", Look { color: Some(h("#5a533a")), weave: "twill".into(), scale: 1.4, ..look(12) }),
            _ => continue,
        };
        out.push((m.to_string(), Mat { layers }));
    }
    out
}

/// The pictures of a gun `long` metres from end to end, `size` pixels a side: 0 for what suits it.
pub fn texture(g: &Gun, has: &[&str], size: u32, span: crate::recipe::Span) -> Texture {
    // About 0.4 mm a pixel on any of them: a small one at 2048 is three times as long in painting.
    let size = if size > 0 { size } else if matches!(g.kind.as_str(), "pistol" | "revolver" | "western" | "flintlock") { 1024 } else { 2048 };
    Texture {
        mats: paint(g, has), over: Vec::new(), size, auto: false, quick: None, rough: false, shown: None, margin: (size / 256).max(2), light: false, plain: true, high: Vec::new(), cage: None,
        // What is looked at down the sights gets more; what is hidden or plain gets less.
        dense: [("Dark", 0.3), ("Strap", 0.6), ("Shell", 0.6)].iter().filter(|d| has.contains(&d.0)).map(|d| (d.0.to_string(), d.1)).collect(),
        keep: false, grain: 1., green: crate::tex::Green::Unreal, out: crate::tex::Out::Glb, lightmap: false, sets: Vec::new(), span,
    }
}

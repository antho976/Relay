//! What a vehicle's stuffs look like, painted: clean with the wear of use on its edges, dirty with mud below and dust
//! above, or burnt, rusted and bleached.

use super::rig::{Rig, M};
use super::{Spec, State};
use crate::recipe::{Recipe, Shape, Span};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::stuff::Stuff;
use crate::tex::{Green, Layer, Mat, Out, Paint, Rgb, Set, Texture};

/// (kind, its paint, its second colour, whether the paint shines, how high mud goes).
const LOOKS: [(&str, &str, &str, bool, f64); 9] = [
    ("car", "#8f1418", "#17181a", true, 0.62),
    ("pickup", "#27402f", "#17181a", true, 0.85),
    ("truck", "#1d4374", "#d7d8d6", true, 1.05),
    ("armoured", "#595d40", "#595d40", false, 1.25),
    ("motorbike", "#12386e", "#c9cbcc", true, 0.55),
    ("rowboat", "#e4e1d3", "#1c4560", false, 0.24),
    ("ship", "#b07d24", "#b9b19a", false, 3.3),
    ("hovercraft", "#c9520e", "#e6e5df", true, 1.0),
    ("spaceship", "#c9ccce", "#9c2a18", false, 0.5),
];

pub fn look(kind: &str) -> (Rgb, Rgb, bool, f64) {
    let l = LOOKS.iter().find(|l| l.0 == kind).unwrap_or(&LOOKS[0]);
    (hex(l.1).expect("a colour of this file"), hex(l.2).expect("a colour of this file"), l.3, l.4)
}

fn c(s: &str) -> Rgb { hex(s).expect("a colour of this file") }
fn shade(c: Rgb, by: f64, gray: f64) -> Rgb { let m = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; c.map(|x| ((x + (m - x) * gray) * by).clamp(0., 1.)) }
fn to(a: Rgb, b: Rgb, t: f64) -> Rgb { [0, 1, 2].map(|k| a[k] + (b[k] - a[k]) * t) }
fn num(x: f64) -> Field { Field::Num(x) }
fn cloud(size: f64, gain: f64, warp: f64, seed: u32) -> Field { Field::Noise(Pattern { octaves: 0, rough: gain, warp, seed, ..Pattern::new(Kind::Fbm, size) }) }
/// Streaks that run down.
fn runs(size: f64, seed: u32) -> Field { Field::Noise(Pattern { octaves: 0, rough: 0.6, warp: 0.12, stretch: [1., 1., 11.], seed, ..Pattern::new(Kind::Fbm, size) }) }
fn scratches(size: f64, wide: f64, share: f64, seed: u32) -> Field { Field::Noise(Pattern { wide, share, seed, ..Pattern::new(Kind::Scratches, size) }) }
fn spots(size: f64, share: f64, seed: u32) -> Field { Field::Noise(Pattern { share, warp: 0.35, seed, ..Pattern::new(Kind::Spots, size) }) }
fn upward() -> Field { Field::Facing([0., 0., 1.]) }
/// 1 at a height and under it, 0 from another.
fn under(low: f64, high: f64) -> Field { Field::Axis(2).step(high, low) }
fn one(color: Rgb, rough: f64, metal: f64, mask: Field) -> Layer { Layer { color: Some(Paint::One(color)), rough: Some(num(rough)), metal: Some(num(metal)), mask: Some(mask), ..Layer::default() } }
fn stain(color: Rgb, mask: Field) -> Layer { Layer { color: Some(Paint::One(color)), mask: Some(mask), multiply: true, ..Layer::default() } }

struct Of<'a> { kind: &'a str, state: State, seed: u32, mud: f64 }

impl Of<'_> {
    fn boat(&self) -> bool { matches!(self.kind, "rowboat" | "ship") }
    /// 0 clean, 1 dirty, 2 wrecked.
    fn n(&self) -> usize { self.state as usize }
    fn pick(&self, v: [f64; 3]) -> f64 { v[self.n()] }
    /// Pushes what lies on everything: dust from above, mud from below, soot where it burnt.
    fn weather(&self, v: &mut Vec<Layer>, takes: f64) {
        let s = self.seed;
        let k = if self.kind == "ship" { 5. } else { 1. };
        // What gathers in corners even of a clean one.
        let hid = (Field::Ao(0.04 * k).turned().step(0.25, 0.9) * 0.8).max(Field::Cavity(0.012 * k) * 0.8) + (cloud(0.05 * k, 0.65, 0.3, s + 1) + num(-0.5)) * 0.6;
        v.push(one(c("#221d17"), 0.9, 0., hid.step(0.15, 0.95) * self.pick([0.35, 0.85, 0.9]) * takes));
        if self.state == State::Clean { return }
        let wreck = self.state == State::Wrecked;
        let wet = self.boat();
        // Dust: settled on what faces up, rubbed thin in patches, run down the sides by rain.
        let dust = c(if wet { "#8d8975" } else { "#8f7f64" });
        let lie = upward().step(-0.35, 0.85) * 0.62 + num(0.22);
        let patch = cloud(0.42 * k, 0.62, 0.5, s + 2).step(0.22, 0.72) * 0.55 + num(0.45);
        let fine = cloud(0.018 * k, 0.72, 0.2, s + 3).step(0.18, 0.78) * 0.5 + num(0.5);
        if !(wet && !wreck) { v.push(one(dust, 0.93, 0., lie * patch * fine * takes * if wreck { 0.62 } else { 0.74 })) } else { v.push(one(dust, 0.9, 0., lie * patch * fine * takes * 0.30)) }
        let side = upward().step(0.55, 0.05);
        v.push(stain(to(dust, [0.5; 3], 0.3), runs(0.030 * k, s + 4).step(0.50, 0.82) * side.clone() * 0.75 * takes));
        // Mud thrown up: solid at the foot, then splashes, then drops.
        let (mud, pale) = if wet { (c("#2c3320"), c("#5b6244")) } else { (c("#3a2a1b"), c("#7d6448")) };
        let up = under(self.mud * 0.12, self.mud) * 1.05;
        let field = up.clone() + (cloud(0.17 * k, 0.60, 0.5, s + 5) + num(-0.5)) * 1.5 + (cloud(0.022 * k, 0.70, 0.2, s + 6) + num(-0.5)) * 0.8;
        let cut = if wreck { 0.72 } else { 0.56 };
        let mask = field.step(cut, cut + 0.16) * takes;
        v.push(Layer { color: Some(Paint::Ramp(cloud(0.06 * k, 0.66, 0.3, s + 7), vec![mud, to(mud, pale, 0.45), pale])), rough: Some(num(0.95)), metal: Some(num(0.)), height: Some(cloud(0.011, 0.68, 0.2, s + 8) * 9e-4), mask: Some(mask), ..Layer::default() });
        if !wet { v.push(one(to(mud, pale, 0.6), 0.95, 0., (spots(0.020, 0.42, s + 9).step(0.25, 0.6).max(spots(0.007, 0.5, s + 10).step(0.3, 0.6))) * under(self.mud * 0.5, self.mud * 1.7) * cloud(0.3, 0.55, 0.3, s + 11).step(0.42, 0.62) * 0.9 * takes)) }
        if wreck { v.extend(self.burnt(takes)) }
    }
    /// Soot, and in the middle of it paint burnt off to rust and ash.
    fn burnt(&self, takes: f64) -> Vec<Layer> {
        let s = self.seed;
        let k = if self.kind == "ship" { 3. } else { 1. };
        let all: Vec<Field> = super::wreck::burnt(self.kind).iter().map(|(p, r)| Field::Ball { at: *p, r: [*r; 3] }.step(1.15, 0.25)).collect();
        let Some(near) = all.into_iter().reduce(Field::max) else { return vec![] };
        let near = near + (cloud(0.30 * k, 0.62, 0.5, s + 21) + num(-0.5)) * 0.8 + (cloud(0.03 * k, 0.70, 0., s + 22) + num(-0.5)) * 0.35;
        vec![
            one(c("#14110f"), 0.95, 0., near.clone().step(0.20, 0.72) * 0.93 * takes),
            one(c("#6d655c"), 0.97, 0., near.step(0.78, 1.1) * cloud(0.07 * k, 0.70, 0.3, s + 23).step(0.45, 0.68) * 0.75 * takes),
        ]
    }
    /// Rust that begins at edges and chips and spreads.
    fn rust(&self, much: f64) -> Vec<Layer> {
        let s = self.seed;
        if much <= 0. { return vec![] }
        let place = Field::Edge(0.012) * 0.45 + Field::Cavity(0.03) * 0.30 + cloud(0.34, 0.66, 0.5, s + 31) * 0.95 + (cloud(0.02, 0.74, 0.2, s + 32) + num(-0.5)) * 0.65;
        let cut = 1.02 - 0.55 * much;
        let tone = cloud(0.045, 0.72, 0.3, s + 33);
        vec![
            // It bleeds down the paint under it.
            stain(c("#9a5a31"), (place.clone().step(cut - 0.28, cut + 0.05) * runs(0.022, s + 34).step(0.36, 0.72)) * 0.8),
            Layer { color: Some(Paint::Ramp(tone, vec![c("#23140e"), c("#40241a"), c("#5f3420"), c("#82492a"), c("#9c6039")])), rough: Some(num(0.93)), metal: Some(num(0.)), height: Some(cloud(0.006, 0.74, 0., s + 35) * 3.5e-4), mask: Some(place.step(cut, cut + 0.09)), grain: crate::tex::grain::number("rust").map(|n| (n, 1.)), fill: 0.7, ..Layer::default() },
        ]
    }
    /// Sheet metal, painted: primer and bare metal where its edges were knocked.
    fn paint(&self, color: Rgb, shines: bool) -> Vec<Layer> {
        let s = self.seed;
        let wear = self.pick([0.16, 0.42, 0.9]);
        let on_wood = self.boat();
        let k = if self.kind == "ship" { 4. } else { 1. };
        let color = match self.state { State::Clean => color, State::Dirty => shade(color, 0.94, 0.06), State::Wrecked => shade(color, 0.82, 0.30) };
        let r = if shines { self.pick([0.34, 0.42, 0.66]) } else { self.pick([0.52, 0.62, 0.82]) };
        let uneven = if shines && self.state == State::Clean { vec![shade(color, 0.985, 0.), color, shade(color, 1.015, 0.)] } else { vec![shade(color, 0.84, 0.04), color, shade(color, 1.12, 0.10)] };
        let mut v = vec![Layer {
            color: Some(Paint::Ramp(cloud(0.5 * k, 0.6, 0.4, s + 41) * 0.7 + cloud(0.05 * k, 0.65, 0.2, s + 42) * 0.3, uneven)),
            rough: Some(num(r - 0.04) + cloud(0.09 * k, 0.62, 0.3, s + 43) * if shines { 0.06 } else { 0.14 }),
            metal: Some(num(0.)),
            height: Some(cloud(0.004, 0.5, 0., s + 44) * if on_wood { 1.2e-4 } else { 6e-6 }),
            grain: crate::tex::grain::number(if shines { "none" } else { "paint" }).map(|n| (n, 1.)),
            ..Layer::default()
        }];
        if self.state == State::Wrecked {
            // Bleached by the sun where it faces it.
            v.push(one(to(shade(color, 1.5, 0.5), [0.55; 3], 0.25), 0.88, 0., upward().step(-0.1, 0.9) * cloud(0.25 * k, 0.66, 0.4, s + 45).step(0.36, 0.7) * 0.55));
        }
        // Chips: at every edge that is touched, and in patches of the flats.
        let rag = (cloud(0.016 * k, 0.70, 0.4, s + 46) + num(-0.5)) * 1.25;
        let touched = cloud(0.24 * k, 0.58, 0.4, s + 47).step(0.30, 0.66) * 0.6 + num(0.45);
        let flat = spots(0.030 * k, 0.30, s + 48).step(0.1, 0.9) * cloud(0.30 * k, 0.6, 0.4, s + 49).step(0.66 - 0.26 * wear, 0.80 - 0.26 * wear);
        let gone = (Field::Edge((0.0035 + 0.007 * wear) * k) * touched + rag.clone() * 0.8).max(flat * (0.35 + 0.75 * wear) + rag * 0.5);
        let cut = 1.02 - 0.62 * wear;
        let (primer, base) = if on_wood { (c("#a99a82"), c("#6f5136")) } else { (c("#77716a"), c("#8a8b8c")) };
        v.push(Layer { height: Some(num(-5e-5)), ..one(primer, 0.78, 0., gone.clone().step(cut - 0.03, cut)) });
        v.push(Layer { height: Some(num(-4e-5)), ..one(base, if on_wood { 0.85 } else { 0.42 }, if on_wood { 0. } else { 1. }, gone.step(cut + 0.07, cut + 0.10)) });
        if wear > 0.3 { v.push(one(to(shade(color, 1.7, 0.4), [0.6; 3], 0.2), 0.7, 0., scratches(0.09 * k, 0.0006 * k, 0.5 * wear, s + 50) * 0.6)) }
        if !on_wood && self.kind != "spaceship" { v.extend(self.rust(self.pick([0., 0.16, 0.78]))) }
        if self.kind == "spaceship" {
            // Streaks of heat and oil back along it from every gap.
            let back = Field::Noise(Pattern { octaves: 0, rough: 0.6, warp: 0.1, stretch: [1., 14., 1.], seed: s + 51, ..Pattern::new(Kind::Fbm, 0.05) });
            v.push(stain(c("#6b5f52"), back.step(0.52, 0.86) * self.pick([0.28, 0.75, 0.9])));
        }
        v
    }
    /// What one sits among in a clean one: matt, even, a little darker in its folds.
    fn within(&self, color: &str, rough: f64) -> Vec<Layer> {
        let (color, s) = (c(color), self.seed);
        vec![Layer {
            color: Some(Paint::Ramp(cloud(0.12, 0.6, 0.3, s + 71), vec![shade(color, 0.92, 0.), shade(color, 1.08, 0.)])),
            rough: Some(num(rough) + cloud(0.03, 0.6, 0.2, s + 72) * 0.06),
            metal: Some(num(0.)),
            ..Layer::default()
        }]
    }
    fn ready(&self, name: &str, color: &str, set: impl FnOnce(&mut Look)) -> Vec<Layer> {
        let mut l = Look { color: hex(color), wear: self.pick([0.25, 0.45, 0.75]), dirt: self.pick([0.12, 0.6, 0.8]), age: self.pick([0.1, 0.35, 0.85]), seed: self.seed, ..Look::default() };
        set(&mut l);
        made(name, &l).map(|m| m.layers).unwrap_or_default()
    }

    fn of(&self, m: M, paint: Rgb, second: Rgb, shines: bool) -> Vec<Layer> {
        let big = self.kind == "ship";
        let mut v = match m {
            M::Paint => self.paint(paint, shines),
            M::Second => self.paint(second, false),
            M::Trim => self.ready("plastic", if self.boat() { "#1c1a18" } else { "#1a1b1d" }, |l| { l.rough = Some(if self.boat() { 0.72 } else { 0.55 }); if big { l.scale = 4. } }),
            M::Metal if big => self.ready("brass", "#b98b3a", |l| { l.age = self.pick([0.15, 0.5, 0.9]); l.scale = 3. }),
            M::Metal => { let mut v = self.ready("steel", "#c3c5c8", |l| { l.rough = Some(self.pick([0.24, 0.36, 0.55])); l.rust = Some(0.) }); v.extend(self.rust(self.pick([0., 0.05, 0.62]))); v }
            M::Steel => { let mut v = self.ready("steel", "#56575a", |l| { l.rough = Some(0.5); l.rust = Some(0.) }); v.extend(self.rust(self.pick([0.04, 0.32, 0.85]))); v }
            M::Rubber => self.ready("rubber", "#1c1c1d", |_| {}),
            M::Cabin if self.state == State::Clean => self.within("#212225", 0.72),
            M::Seat if self.state == State::Clean && self.kind != "motorbike" => self.within("#2b2a2c", 0.86),
            M::Cabin => self.ready("plastic", "#26272a", |l| l.rough = Some(0.68)),
            M::Seat => self.ready("leather", if self.kind == "motorbike" { "#1a1817" } else { "#2c2724" }, |l| l.rough = Some(0.6)),
            M::Wood => self.ready("wood", if big { "#5f4229" } else { "#6f4526" }, |l| { l.kind = Some(if self.state == State::Wrecked { "weathered" } else { "mahogany" }.into()); if self.state == State::Wrecked { l.color = hex("#7b6248") }; l.rough = Some(self.pick([0.40, 0.58, 0.85])); l.scale = if big { 3. } else { 1. } }),
            M::Deck => self.ready("wood", if big { "#8d7450" } else { "#a27b4c" }, |l| { l.kind = Some(if self.state == State::Wrecked { "weathered" } else { "pine" }.into()); l.rough = Some(self.pick([0.6, 0.7, 0.88])); l.scale = if big { 2.5 } else { 1. } }),
            M::Sail => self.sail(),
            M::Rope => self.ready("rope", "#8a744f", |_| {}),
            M::Glass => vec![one(c("#b9c6c1"), 0.02, 0., num(1.))],
            M::Lamp => vec![one([0.92, 0.94, 1.], 0.2, 0., num(1.))],
            M::Red => vec![one(c("#8c0a08"), 0.16, 0., num(1.))],
            M::Amber => vec![one(c("#c8620a"), 0.16, 0., num(1.))],
            M::Plate => vec![one(c("#dcdcd4"), 0.42, 0., num(1.))],
            M::Glow => vec![one(c("#0b1a28"), 0.12, 0., num(1.))],
        };
        // Mud does not stay on what a wiper goes over or what is within.
        let takes = match m { M::Cabin | M::Seat => if self.state == State::Clean { 0. } else { 0.35 }, M::Glass => 0.55, M::Glow => 0.3, M::Sail => 0.0, M::Rope => 0.5, _ => 1. };
        if takes > 0. { self.weather(&mut v, takes) }
        v
    }

    /// Canvas in cloths sewn side by side.
    fn sail(&self) -> Vec<Layer> {
        let s = self.seed;
        let base = c(["#d8ccb0", "#c2b28f", "#9f9072"][self.n()]);
        let aft = Field::Facing([0., 1., 0.]).max(Field::Facing([0., -1., 0.])).step(0.55, 0.75);
        let across = |axis: u8, period: f64| Field::Wave { of: Box::new(Field::Axis(axis)), period };
        let mut v = vec![
            Layer { color: Some(Paint::Ramp(cloud(1.6, 0.62, 0.4, s + 61) * 0.6 + cloud(0.12, 0.7, 0.2, s + 62) * 0.4, vec![shade(base, 0.82, 0.05), base, shade(base, 1.10, 0.03)])), rough: Some(num(0.92)), metal: Some(num(0.)), height: Some(cloud(0.02, 0.6, 0., s + 63) * 4e-4), grain: crate::tex::grain::number("linen").map(|n| (n, 2.)), ..Layer::default() },
            // Seams: two cloths thick, so darker, with the stitches' shade beside.
            // Those of a sail set along the ship run the other way about.
            stain(c("#a8977a"), across(0, 0.62).step(0.955, 0.985) * aft.clone() * 0.75),
            stain(c("#a8977a"), across(1, 0.62).step(0.955, 0.985) * (num(1.) + aft * -1.) * 0.75),
            stain(c("#c9bb9e"), across(2, 3.1).step(0.985, 0.995) * 0.6),
        ];
        v.push(stain(c("#8d7c5c"), runs(0.35, s + 64).step(0.52, 0.85) * self.pick([0.25, 0.65, 0.85])));
        if self.state != State::Clean { v.push(stain(c("#5b5442"), cloud(2.6, 0.62, 0.6, s + 65).step(0.40, 0.85) * self.pick([0., 0.55, 0.75]))) }
        if self.state == State::Wrecked { v.extend(self.burnt(0.8)) }
        v
    }
}

/// What a stuff of a vehicle in some state is called: one that is clean shines, and has other names than one that is not.
pub fn name(kind: &str, state: State, m: M) -> String {
    let shines = look(kind).2;
    match (m, state) {
        (M::Paint, State::Clean) if shines => "Paint".into(),
        (M::Paint, _) => "OldPaint".into(),
        (M::Glass, State::Dirty) => "DustyPane".into(),
        (M::Glass, State::Wrecked) => "BrokenPane".into(),
        (M::Lamp | M::Glow, State::Wrecked) => format!("Dead{}", m.name()),
        _ => m.name().into(),
    }
}

/// What a picture cannot say of them: a clear coat, glass, light.
pub fn stuffs(mats: &[String], all: &mut Vec<Stuff>, span: &Span) {
    for n in mats {
        if all.iter().any(|s| s.name == *n) { continue }
        let s = Stuff { name: n.clone(), span: span.clone(), ..Stuff::default() };
        all.push(match n.as_str() {
            "Paint" => Stuff { coat: 1., coat_rough: Some(0.03), ..s },
            "RedLamp" | "AmberLamp" => Stuff { coat: 1., coat_rough: Some(0.02), ..s },
            "Pane" => Stuff { color: Some([0.66, 0.74, 0.72]), rough: Some(0.), metal: Some(0.), glass: 1., ior: Some(1.5), depth: Some(0.), ..s },
            "BrokenPane" => Stuff { color: Some([0.62, 0.70, 0.67]), rough: Some(0.12), metal: Some(0.), glass: 0.9, ior: Some(1.5), depth: Some(0.), ..s },
            "DustyPane" => Stuff { color: Some([0.56, 0.54, 0.47]), rough: Some(0.09), metal: Some(0.), glass: 0.88, ior: Some(1.5), depth: Some(0.), ..s },
            "Lamp" => Stuff { color: Some([0.9, 0.92, 1.]), rough: Some(0.2), metal: Some(0.), glow: Some([1., 0.97, 0.90]), power: Some(1.6), ..s },
            "DeadLamp" => Stuff { color: Some([0.35, 0.34, 0.30]), rough: Some(0.5), metal: Some(0.), ..s },
            "Glow" => Stuff { color: Some([0.01, 0.03, 0.06]), rough: Some(0.12), metal: Some(0.), glow: Some([0.16, 0.55, 1.]), power: Some(1.1), ..s },
            "DeadGlow" => Stuff { color: Some([0.02, 0.022, 0.025]), rough: Some(0.35), metal: Some(0.), ..s },
            _ => continue,
        });
    }
}

/// Which of a rig's stuffs a picture is painted for; the rest is said whole by [`stuffs`].
fn painted(m: M) -> bool { !matches!(m, M::Glass | M::Lamp | M::Glow) }

pub fn texture(rig: &Rig, s: &Spec, span: Span) -> Texture {
    let (kind, state, size, colors) = (s.kind.as_str(), s.look.state, s.look.pixels, &s.look);
    let (paint, second, shines, mud) = look(kind);
    let (paint, second) = (colors.paint.unwrap_or(paint), colors.second.unwrap_or(if kind == "armoured" { colors.paint.unwrap_or(second) } else { second }));
    let of = Of { kind, state, seed: (s.seed as u32).wrapping_mul(131).wrapping_add(7), mud };
    let mut ms: Vec<M> = rig.parts.iter().filter(|p| !p.2.t.is_empty() && painted(p.1)).map(|p| p.1).collect();
    ms.sort();
    ms.dedup();
    let mats: Vec<(String, Mat)> = ms.iter().map(|m| (name(kind, state, *m), Mat { layers: of.of(*m, paint, second, shines) })).collect();
    // What is hidden or black needs fewer pixels.
    let dense = ms.iter().filter_map(|m| { let k = match m { M::Trim | M::Steel => 0.6, M::Cabin | M::Seat => 0.6, M::Rubber => 0.8, M::Red | M::Amber => 0.8, _ => return None }; Some((name(kind, state, *m), k)) }).collect();
    let margin = (size / 256).clamp(2, 64);
    let shell = [M::Paint, M::Second].map(|m| name(kind, state, m)).into_iter().filter(|n| mats.iter().any(|m| m.0 == *n)).collect::<Vec<_>>();
    let sets = if shines && state == State::Clean { vec![Set { name: "Body".into(), mats: vec![shell[0].clone()], size, margin }] } else { vec![Set { name: "Body".into(), mats: shell, size, margin }] };
    Texture { mats, over: vec![], size, auto: false, quick: None, rough: false, shown: None, margin, light: false, plain: false, high: vec![], cage: None, dense, keep: false, grain: 1., green: Green::Unreal, out: Out::Glb, lightmap: false, sets, span }
}


/// Gives every asset and figure that holds a vehicle, and was told no other look, its own.
pub fn settle(r: &mut Recipe, all: &mut Vec<Stuff>) {
    let mut names: Vec<(String, Rgb, f64, f64, Span)> = Vec::new();
    let mut give = |shapes: Vec<(&Shape, &Span)>, texture: &mut Option<Texture>| {
        let Some((of, span)) = shapes.iter().find_map(|(s, at)| super::of(s).map(|p| (p.of.clone(), (*at).clone()))) else { return };
        let rig = super::built(&of);
        let state = of.look.state;
        let (paint, second, ..) = look(&of.kind);
        for m in rig.parts.iter().map(|p| p.1) {
            let (color, rough, metal) = match m { M::Paint => (of.look.paint.unwrap_or(paint), 0.4, 0.), M::Second => (of.look.second.unwrap_or(second), 0.5, 0.), M::Trim | M::Cabin => (c("#1b1c1e"), 0.6, 0.), M::Metal => (c("#c3c5c8"), 0.3, 1.), M::Steel => (c("#56575a"), 0.5, 1.), M::Rubber => (c("#1c1c1d"), 0.85, 0.), M::Seat => (c("#2c2724"), 0.7, 0.), M::Wood => (c("#6f4526"), 0.55, 0.), M::Deck => (c("#a27b4c"), 0.65, 0.), M::Sail => (c("#d8ccb0"), 0.92, 0.), M::Rope => (c("#8a744f"), 0.95, 0.), M::Red => (c("#8c0a08"), 0.16, 0.), M::Amber => (c("#c8620a"), 0.16, 0.), M::Plate => (c("#dcdcd4"), 0.42, 0.), M::Glass | M::Lamp | M::Glow => ([1.; 3], 0.1, 0.) };
            let n = name(&of.kind, state, m);
            if !names.iter().any(|x| x.0 == n) { names.push((n, color, rough, metal, span.clone())) }
        }
        if texture.is_none() && of.look.pixels > 0 { *texture = Some(self::texture(&rig, &of, span)) }
    };
    for a in &mut r.assets { let s = a.parts.iter().map(|p| (&p.shape, &p.span)).collect(); give(s, &mut a.texture) }
    for f in &mut r.figures { let s = f.parts.iter().map(|p| (&p.part.shape, &p.part.span)).collect(); give(s, &mut f.texture) }
    let bare = r.assets.iter().map(|a| &a.texture).chain(r.figures.iter().map(|f| &f.texture)).any(|t| t.is_none());
    for (n, color, rough, metal, span) in names {
        let had = all.len();
        stuffs(std::slice::from_ref(&n), all, &span);
        if bare && !all.iter().any(|s| s.name == n) { all.push(Stuff { name: n, color: Some(color), rough: Some(rough), metal: Some(metal), span, ..Stuff::default() }) }
        else if bare && all.len() > had { let s = &mut all[had]; if s.color.is_none() { s.color = Some(color); s.rough = Some(rough); s.metal = Some(metal) } }
    }
}

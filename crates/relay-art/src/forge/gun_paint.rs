//! How a gun is painted: its steel by its finish, what the hand holds with a grip to it, all worn at the edges.

use super::gun::Gun;
use super::gun_bench::{middle, place};
use super::gun_mark::{marks, How};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::ornament::Design;
use crate::tex::{orn, Layer, Mat, Paint, Rgb, Texture};

fn h(c: &str) -> Rgb { hex(c).unwrap_or([0.5; 3]) }

/// Lines both ways over what the hand holds, cut on the slant: 1 on the diamonds, 0 in the grooves.
fn diamonds(step: f64) -> Field {
    let line = |s: f64| Field::Wave { of: Box::new(Field::Axis(1) + Field::Axis(2) * s), period: step };
    // The lower of the two, as far as one can multiply.
    line(0.62).step(0.10, 0.60) * line(-0.62).step(0.10, 0.60)
}

/// Points to hold by, `high`: what is between them is darker, as no light and no hand gets there.
fn pointed(step: f64, high: f64, rough: f64) -> [Layer; 2] {
    let up = diamonds(step);
    [Layer { height: Some(up.clone() * high), rough: Some(Field::Num(rough)), ..Layer::default() }, Layer { color: Some(Paint::One([0.42; 3])), mask: Some(up.step(0.45, 0.02) * 0.85), multiply: true, ..Layer::default() }]
}

/// Scrolls cut by hand into both sides of a shotgun's body, inside a line: grooves, dark at the bottom.
type Q3 = [f64; 3];

fn engraved(g: &Gun, mat: &str) -> Vec<Layer> {
    if let Some(m) = &g.mix { return panelled(g, m, mat) }
    // Where on each side, how large, what shape of place it fills, and how fine.
    let (at, size, room, r#where): (Q3, [f64; 2], Q3, Q3) = match (g.kind.as_str(), mat) {
        ("shotgun", "Bright") => ([-28., 24., -13.], [0.078, 0.056], [0.046, 0.029, 0.036], [-28., 22., -13.]),
        ("flintlock", "Brass") => ([10., 14.8, -10.], [0.050, 0.013], [0.0275, 0.004, 0.0085], [10., 14.8, -10.]),
        ("flintlock", "Steel") => ([14., 15.4, -11.4], [0.074, 0.016], [0.040, 0.0022, 0.0085], [14., 15.4, -11.4]),
        _ => return Vec::new(),
    };
    let from = g.bench().1;
    let fine: f64 = if g.kind == "shotgun" { 1. } else { 0.55 };
    // The brass is on its left, the lock on its right.
    let sides: &[f64] = match mat { "Brass" => &[1.], "Steel" => &[-1.], _ => &[1., -1.] };
    sides.iter().flat_map(|s| {
        let set = |[x, y, z]: Q3| place([x, y * s, z], from);
        let design = Design { fill: Some("filigree".into()), border: Vec::new(), line: 0.00050 * fine.max(0.7), size: 0.0105 * fine, wide: 0.0016 * fine, gap: 0.0006 * fine, centre: if fine == 1. { Some("rose".into()) } else { None }, round: 0.0060 * fine, seed: 5, ..Design::default() };
        let of = Box::new(orn::Set { design, place: orn::Place::At { at: set(at), up: [0., 0., 1.], dir: Some([-s, 0., 0.]), size, round: false } });
        // Inside a line cut a little in from every edge of what it is on; none on what the barrels carry beside it.
        let ball = Field::Ball { at: set(r#where), r: [room[1], room[0], room[2]] }.step(1.10, 1.02);
        let mut end = Field::Num(0.);
        let ball = if g.kind == "shotgun" {
            let past = Field::Room([-1., place([-1.6, 0., 0.], from)[1], -1.], [1., 1., 1.]);
            end = past.clone().step(-0.0010, -0.0012) * past.clone().step(-0.0019, -0.0017) * Field::Crease(EDGE).step(0.40, 0.34);
            ball * past.step(-0.0001, -0.0003)
        } else { ball };
        let (near, edge) = (Field::Crease(EDGE), if fine == 1. { [0.34, 0.56] } else { [0.52, 0.70] });
        let on = near.clone().step(edge[0] - 0.02, edge[0] - 0.10) * ball.clone() * end.clone().step(0.5, 0.);
        let line = near.clone().step(edge[0], edge[0] + 0.05) * near.step(edge[1], edge[1] - 0.05) * ball;
        let line = line.max(end);
        let is = |is| Field::Ornament { of: of.clone(), is } * on.clone();
        let cut = (is(orn::Is::Mask) * 0.9).max(line.clone() * 0.9);
        [Layer { height: Some(is(orn::Is::Crest) * -1.9e-4 + line * -1.6e-4), ..Layer::default() }, Layer { color: Some(Paint::One([0.12; 3])), rough: Some(Field::Num(0.6)), mask: Some(cut), multiply: true, ..Layer::default() }]
    }).collect()
}

/// What is engraved on a gun in parts: fields inside a line of their own, which every scroll ends at.
fn panelled(g: &Gun, m: &super::gun_mix::Mix, mat: &str) -> Vec<Layer> {
    let (b, from) = g.bench();
    let whole = m.part.is_none();
    let of = |slot: &str| if whole || m.part.as_deref() == Some(slot) { m.kind(slot) } else { "" };
    let low = b.joints.iter().find(|j| j.name == "magazine").map_or([0.; 3], |j| j.at);
    // Its middle, how long and how high it is, how far in from its rim its corners are cut, how fine, and on which sides.
    type Panel = (Q3, [f64; 2], f64, &'static [f64]);
    let all: &[Panel] = match (of("body"), of("magazine"), mat) {
        ("shotgun", _, "Bright") => &[([13., 24., -8.6], [134., 23.], 1., &[1.]), ([-16., 24., -8.6], [76., 23.], 1., &[-1.])],
        ("flintlock", _, "Steel") => &[([14., 15.4, -11.4], [58., 11.], 0.55, &[-1.])],
        _ => &[],
    };
    let mut all: Vec<(Panel, bool)> = all.iter().map(|p| (*p, mat == "Steel")).collect();
    if of("body") == "flintlock" && mat == "Brass" { all.push((([10., 14.8, -10.], [50., 10.], 0.55, &[1.]), true)) }
    if of("magazine") == "flintlock" && mat == "Brass" { all.push((([low[0], 14., low[2] - 66.], [33., 34.], 0.6, &[1., -1.]), true)) }
    all.into_iter().flat_map(|((at, [long, high], fine, sides), round)| sides.iter().map(move |s| (at, long, high, fine, *s, round))).flat_map(|(at, long, high, fine, s, round)| {
        let mid = place([at[0], at[1] * s, at[2]], from);
        let design = Design { fill: Some("filigree".into()), border: Vec::new(), line: 0.00050 * fine.max(0.7), size: 0.0105 * fine, wide: 0.0016 * fine, gap: 0.0006 * fine, centre: (high > 16.).then(|| "rose".into()), round: 0.0060 * fine.max(0.8), seed: 5, ..Design::default() };
        let of = Box::new(orn::Set { design, place: orn::Place::At { at: mid, up: [0., 0., 1.], dir: Some([-s, 0., 0.]), size: [long * 1.02e-3, high * 1.02e-3], round: false } });
        // How far outside its line a place is, metres; and only on the side it is on.
        let (l, h) = (long * 5e-4, high * 5e-4);
        let here = Field::Room([if s > 0. { 0.004 } else { -1. }, -9., -9.], [if s > 0. { 1. } else { -0.004 }, 9., 9.]).step(0.0001, -0.0001);
        let (on, line) = if round {
            // An oval, told by how many of its radii a place is out.
            let k = l.min(h);
            let out = Field::Ball { at: mid, r: [0.02, l, h] };
            (out.clone().step(1. - 0.0011 / k, 1. - 0.0014 / k), out.clone().step(1., 1. - 0.0002 / k) * out.step(1. - 0.0008 / k, 1. - 0.0006 / k))
        } else {
            let out = Field::Room([-1., mid[1] - l, mid[2] - h], [1., mid[1] + l, mid[2] + h]);
            let rim = |a: f64, e: f64| out.clone().step(-a + 0.0001, -a - 0.0001) * out.clone().step(-e - 0.0001, -e + 0.0001);
            (out.clone().step(-0.0021, -0.0023), rim(0., 0.0006).max(rim(0.0012, 0.0015)))
        };
        let is = |is| Field::Ornament { of: of.clone(), is } * on.clone() * here.clone();
        let line = line * here.clone();
        let cut = (is(orn::Is::Mask) * 0.9).max(line.clone() * 0.9);
        [Layer { height: Some(is(orn::Is::Crest) * -1.9e-4 + line * -1.6e-4), ..Layer::default() }, Layer { color: Some(Paint::One([0.12; 3])), rough: Some(Field::Num(0.6)), mask: Some(cut), multiply: true, ..Layer::default() }]
    }).collect()
}

/// Lighter or darker by so many times.
fn by(c: Rgb, k: f64) -> Rgb { c.map(|x| (x * k).min(1.)) }

/// How far in from an edge it is still one, metres: one width for all coats, since each more is looked for on the whole gun.
const EDGE: f64 = 0.0024;

/// A coat of the tool's own as a gun has it: with the shade and the edges that are looked for on it anyway, as each more is
/// looked for on the whole gun, and no finer than what one sees of it at arm's length.
fn suited(mut l: Layer) -> Layer {
    fn one(f: &mut Field) {
        match f {
            Field::Ao(r) => *r = 0.02,
            Field::Cavity(r) => *r = 0.0035,
            Field::Edge(_) => *f = Field::Ridge(EDGE),
            Field::Noise(p) if p.octaves == 0 => { p.octaves = (((p.size / 0.0006).log2().ceil() as i32).clamp(1, 5)) as u32; p.warp = 0. }
            Field::Op { of, .. } => of.iter_mut().for_each(one),
            Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => one(of),
            _ => {}
        }
    }
    [&mut l.rough, &mut l.metal, &mut l.height, &mut l.mask].into_iter().flatten().for_each(one);
    if let Some(Paint::Ramp(f, _)) = &mut l.color { one(f) }
    l
}

/// What all coats of one gun share: how used it is, noise of its own seed, and where it is handled.
#[derive(Clone)]
struct Hand { wear: f64, seed: u32, rub: Field }

impl Hand {
    fn cloud(&self, size: f64, k: u32) -> Field { Field::Noise(Pattern { octaves: 4, rough: 0.6, seed: self.seed.wrapping_mul(7919).wrapping_add(k), ..Pattern::new(Kind::Fbm, size) }) }

    /// Scuffs that run the way it goes into a holster and comes out.
    fn along(&self, size: f64, k: u32) -> Field { Field::Noise(Pattern { octaves: 3, stretch: [1., 7., 1.], seed: self.seed.wrapping_mul(7919).wrapping_add(k), ..Pattern::new(Kind::Fbm, size) }) }

    /// How much of a coat is gone from an edge that stands free, 0 to 1: chips along its very crest, a corner's first, few
    /// where it is only passed by and more where hands and what moves are at it. None round a hole, in a slot or on a face.
    fn bared(&self) -> Field {
        let line = Field::Ridge(EDGE);
        // Half a millimetre at the most, its rim uneven.
        let crest = line.clone().step(0.72, 0.81);
        let much = self.rub.clone() * 0.15 + Field::Num(-0.12 + 0.46 * self.wear);
        let chips = (self.along(0.0065, 2) + Field::Num(-0.5)) * 1.1 + (self.cloud(0.0012, 5) + Field::Num(-0.5)) * 0.45 + line * 0.5 + much;
        crest * chips.step(0.60, 0.65)
    }

    /// Where hands have polished it and it is still there: along what stands free where they are, soft, no line of its own.
    fn polished(&self) -> Field {
        Field::Ridge(EDGE).step(0.15, 1.1) * self.rub.clone().step(0.10, 0.90) * (self.along(0.014, 11) + Field::Num(-0.5)).step(-0.16, 0.16) * (0.30 + 0.55 * self.wear)
    }

    /// Where years have rubbed a coat thin on its open faces, in soft patches: none on one that is not old.
    fn thinned(&self) -> Option<Field> {
        let old = (self.wear - 0.45).max(0.);
        (old > 0.).then(|| (self.along(0.050, 14) + self.cloud(0.022, 15) * 0.5 + self.rub.clone() * 0.45).step(0.74 - 0.20 * old, 1.18 - 0.30 * old) * Field::Ao(0.02).step(0.6, 0.95) * (1.7 * old).min(0.8))
    }

    /// Long thin scratches, a few, where it is handled.
    fn scratches(&self, k: u32) -> Field {
        self.rub.clone().step(0.05, 0.60) * Field::Noise(Pattern { share: 0.06 + 0.22 * self.wear, seed: self.seed.wrapping_add(k), ..Pattern::new(Kind::Scratches, 0.030) }).step(0.40, 0.75) * (0.10 + 0.42 * self.wear)
    }

    /// Old oil and dust where nothing wipes it off.
    fn grime(&self) -> Layer {
        let w = self.wear;
        // Nothing on an open face: a cloud there would dull its shine in patches.
        let kept = (Field::Cavity(0.0035) * 1.1 + Field::Ao(0.02).turned().step(0.35, 1.) * 0.6).step(0.10, 0.85);
        let mask = kept * self.cloud(0.009, 3).step(0.28, 0.62) * (0.18 + 0.55 * w);
        Layer { color: Some(Paint::One(h("#1f1b17"))), rough: Some(Field::Num(0.78)), metal: Some(Field::Num(0.)), mask: Some(mask), ..Layer::default() }
    }

    /// One even coat, its tone and shine moving a little over it.
    fn coat(&self, c: Rgb, rough: f64, metal: f64, k: u32) -> Layer {
        Layer { color: Some(Paint::Ramp(self.cloud(0.070, k), vec![by(c, 0.97), c, by(c, 1.03)])), rough: Some((self.cloud(0.0024, k + 1) + Field::Num(-0.5)) * 0.07 + Field::Num(rough)), metal: Some(Field::Num(metal)), ..Layer::default() }
    }

    /// A dyed or painted steel: its coat, polished by hands and then gone where they, a holster or another part are at it.
    fn finish(&self, c: Rgb, rough: f64, metal: f64, bare: Rgb) -> Vec<Layer> {
        // A dark one shows more of the metal through it, a paint only its own shine.
        let half = if metal > 0. { [0, 1, 2].map(|k| (c[k] * bare[k]).sqrt() * 0.9) } else { by(c, 1.3) };
        vec![
            self.coat(c, rough, metal, 10),
            Layer { color: Some(Paint::One(half)), rough: Some(Field::Num((rough - 0.10).max(0.22))), metal: Some(Field::Num(if metal > 0. { metal.max(0.7) } else { 0.15 })), mask: Some(match self.thinned() { Some(t) => (self.polished() * 0.45).max(t), None => self.polished() * 0.45 }), ..Layer::default() },
            Layer { color: Some(Paint::Ramp(self.along(0.0030, 13), vec![by(bare, 0.60), by(bare, 0.92)])), rough: Some(Field::Num(0.44)), metal: Some(Field::Num(1.)), mask: Some((self.bared() * 0.85).max(self.scratches(12) * 0.6)), ..Layer::default() },
            self.grime(),
        ]
    }

    /// Bare metal, its tone even: ground along the gun when `ground`, else buffed all ways; duller where it is not touched.
    fn bright(&self, c: Rgb, rough: f64, ground: f64) -> Vec<Layer> {
        let mut coat = self.coat(c, rough, 1., 21);
        if ground > 0. {
            let lines = Field::Noise(Pattern { stretch: [1., 40., 1.], octaves: 2, seed: self.seed.wrapping_add(20), ..Pattern::new(Kind::Fbm, 0.0011) });
            coat.rough = coat.rough.map(|r| r + (lines + Field::Num(-0.5)) * ground);
        }
        let old = (self.rub.clone().turned() * 0.5 + self.cloud(0.045, 23) + Field::Num(-0.35)).step(0.2, 1.1) * (0.06 + 0.40 * self.wear);
        vec![
            coat,
            Layer { color: Some(Paint::One(by(c, 0.70))), rough: Some(Field::Num(rough + 0.16)), metal: Some(Field::Num(1.)), mask: Some(old), ..Layer::default() },
            Layer { color: Some(Paint::One(by(c, 1.12))), rough: Some(Field::Num((rough - 0.08).max(0.16))), metal: Some(Field::Num(1.)), mask: Some((self.polished() * 0.7).max(self.scratches(24) * 0.45)), ..Layer::default() },
            self.grime(),
        ]
    }

    /// Moulded: a fine even grain and no shine of a metal, polished where it is carried.
    fn moulded(&self, c: Rgb, rough: f64) -> Vec<Layer> {
        // Under a pale one is a dark primer; a dark one goes pale where it is scuffed.
        let pale = c[1] > 0.45;
        let under = if pale { h("#8a8e92") } else { by(c, 2.3) };
        let mut coat = self.coat(c, rough, 0., 30);
        coat.height = Some(Field::Noise(Pattern { octaves: 1, seed: 31, ..Pattern::new(Kind::Fbm, 0.0009) }) * 5.0e-5);
        vec![
            coat,
            Layer { color: Some(Paint::One(by(c, 1.38))), rough: Some(Field::Num(rough - 0.20)), mask: Some(self.polished() * 0.70), fill: 0.7, ..Layer::default() },
            Layer { color: Some(Paint::One(under)), rough: Some(Field::Num(rough - 0.08)), mask: Some((self.bared() * if pale { 0.5 } else { 0.85 }).max(self.scratches(33) * if pale { 0.30 } else { 0.40 })), ..Layer::default() },
            // Hands and a road leave more on a pale one.
            Layer { color: Some(Paint::One(h("#6b655b"))), rough: Some(Field::Num(0.8)), mask: Some(if pale { ((self.cloud(0.045, 34) + Field::Num(-0.42)) * 1.5 + Field::Cavity(0.0035) * 0.9 + Field::Ao(0.02).turned().step(0.2, 1.) * 0.5).step(0.15, 1.1) * (0.12 + 0.45 * self.wear) } else { Field::Num(0.) }), ..Layer::default() },
            self.grime(),
        ]
    }
}

/// What the shot leaves: soot round the mouth, and where a flint throws its sparks.
fn soot(g: &Gun, wear: f64) -> Option<Layer> {
    let (b, from) = g.bench();
    let at = |n: &str| b.points.iter().find(|p| p.name == n).map(|p| place(p.at, from));
    let near = |p: Option<[f64; 3]>, r: f64| p.map(|p| Field::Near { points: vec![p], r });
    let on = [near(at("muzzle"), 0.026), near(at("eject").filter(|_| g.kind == "flintlock"), 0.034)].into_iter().flatten().reduce(Field::max)?;
    // Blown along the barrel, thinning out in streaks.
    let blown = Field::Noise(Pattern { octaves: 4, rough: 0.62, stretch: [1., 7., 1.], seed: g.seed.wrapping_add(90), ..Pattern::new(Kind::Fbm, 0.0042) });
    Some(Layer { color: Some(Paint::One(h("#16130f"))), rough: Some(Field::Num(0.86)), metal: Some(Field::Num(0.)), mask: Some((on * 1.05 + (blown + Field::Num(-0.5)) * 1.3).step(0.42, 1.10) * (0.22 + 0.55 * wear)), ..Layer::default() })
}

/// Where a gun is handled: 1 at the mouth that goes into a holster, at what a thumb and a finger work, where it throws its
/// cases, where the hands are; falling off softly round each.
fn rub(g: &Gun) -> Field {
    let (b, from) = g.bench();
    let near = |r: f64, of: &[&str]| -> Option<Field> {
        let points: Vec<_> = b.points.iter().map(|p| (p.name, p.at)).chain(b.joints.iter().map(|j| (j.name, j.at))).filter(|(n, _)| of.contains(n)).map(|(_, at)| place(at, from)).collect();
        (!points.is_empty()).then_some(Field::Near { points, r })
    };
    // What stands out of it and is worked by hand is told by how it was put on the bench.
    let worked: Vec<_> = b.pieces.iter().filter(|p| p.used >= 0.7).filter_map(|p| middle(&p.shape)).map(|m| place(m, from)).collect();
    let long = g.mix.is_some() || !matches!(g.kind.as_str(), "pistol" | "revolver" | "flintlock");
    [near(if long { 0.075 } else { 0.050 }, &["muzzle"]), near(0.040, &["eject", "trigger", "lever", "hammer"]), near(if long { 0.075 } else { 0.045 }, &["grip_off", "grip_main"]), (!worked.is_empty()).then_some(Field::Near { points: worked, r: 0.024 })]
        .into_iter().flatten().reduce(Field::max).unwrap_or(Field::Num(0.5))
}

/// A long round panel on each side of a grip, a hand's place round the middle of it; and the line cut round that.
fn place_of(g: &Gun) -> Option<[Field; 2]> {
    let (b, from) = g.bench();
    let c = b.points.iter().find(|p| p.name == "grip_main").map(|p| place(p.at, from))?;
    // Down the grip as it leans, on its two sides.
    // On a gun in parts it ends under the collar its grip goes on by, and its sides are straight.
    let along: Vec<f64> = if g.mix.is_some() { (0..=16).map(|i| -1.55 + i as f64 * 0.116).collect() } else { vec![-1.2, -0.6, 0., 0.6, 1.2] };
    let points = along.iter().flat_map(|k| [1., -1.].map(|s| [c[0] + s * 0.0155, c[1] + 0.0052 * k, c[2] - 0.0165 * k])).collect();
    let near = Field::Near { points, r: 0.019 };
    Some([near.clone().step(0.32, 0.34), near.clone().step(0.25, 0.27) * near.step(0.32, 0.30)])
}

/// The panels cut into a long wooden stock, on both sides where the hands go: 1 in one, 0 off it; and the line cut round each.
fn panels(g: &Gun) -> Option<[Field; 2]> {
    let (b, from) = g.bench();
    let at = |n: &str| b.points.iter().find(|p| p.name == n).map(|p| place(p.at, from));
    let side = Field::Facing([1., 0., 0.]).max(Field::Facing([-1., 0., 0.])).step(0.50, 0.62);
    // How far along it from a hand's place, how low and how high.
    let cut = |out: Field| [out.clone().step(-0.0013, -0.0015) * side.clone(), out.clone().step(0.0001, -0.0001) * out.step(-0.0009, -0.0007) * side.clone()];
    let one = |c: [f64; 3], long: f64, z: [f64; 2]| cut(Field::Room([-0.1, c[1] - long, c[2] + z[0]], [0.1, c[1] + long, c[2] + z[1]]));
    // What the other hand has is of the barrel, whatever that is on.
    let ahead = g.donor("barrel").kind;
    let fore = at("grip_off").filter(|_| matches!(ahead.as_str(), "shotgun" | "sniper" | "rifle")).map(|c| one(c, 0.046, if ahead == "shotgun" { [0.005, 0.0185] } else { [0.006, 0.026] }));
    // A wrist's leans as its grip does.
    let wrist = at("grip_main").filter(|_| g.kind == "shotgun" && g.stock == "classic" && g.mix.is_none()).map(|c| {
        let (s, k) = b.lean.to_radians().sin_cos();
        let mid = [c[1] + s * 0.009, c[2] - k * 0.009];
        let slab = |y: f64, z: f64, half: f64| { let v = Field::Axis(1) * y + Field::Axis(2) * z - Field::Num(mid[0] * y + mid[1] * z); v.clone().max(v * -1.) - Field::Num(half) };
        cut(slab(s, -k, 0.027).max(slab(k, s, 0.0125)))
    });
    match (fore, wrist) { (Some([a, c]), Some([b, d])) => Some([a.max(b), c.max(d)]), (a, b) => a.or(b) }
}

/// The coats of each material the pictures hold. Glass and what is lit have none: they stay materials of their own.
pub fn paint(g: &Gun, has: &[&str]) -> Vec<(String, Mat)> {
    let w = g.wear;
    let o = Hand { wear: w, seed: g.seed, rub: rub(g) };
    let ready = |name: &str, l: Look| -> Vec<Layer> { made(name, &l).unwrap_or_default().layers.into_iter().map(suited).collect() };
    let look = |seed: u32| Look { wear: w, dirt: 0.10 + 0.4 * w, age: 0.10 + 0.4 * w, seed: g.seed.wrapping_add(seed), rust: Some(0.), ..Look::default() };
    // What the finish is on steel (its tone, shine and how much of a metal it looks), on bare parts, and on what is moulded.
    let (steel, bare, poly) = match g.finish.as_str() {
        "blued" => (("#434548", 0.27, 0.95), "#a4a6a9", "#303133"),
        // As old as it is, no shop's shine is left on it.
        "steel" if g.kind == "flintlock" => (("#84837f", 0.37, 1.), "#93928e", "#303133"),
        "steel" => (("#a2a4a6", 0.30, 1.), "#bcbdbe", "#303133"),
        "tan" => (("#80745c", 0.60, 0.), "#85878a", "#6d6049"),
        "olive" => (("#4a4e3c", 0.60, 0.), "#85878a", "#3d4130"),
        "white" => (("#404347", 0.42, 0.5), "#b9bbbd", "#cfd1d0"),
        "gold" => (("#e3bb70", 0.22, 1.), "#d6d0c2", "#2a2c2f"),
        _ => (("#66676a", 0.37, 0.94), "#a6a7a9", "#262627"),
    };
    // Pushed onto a coat where the hand is: `all` over it, or in a panel on each side.
    let grip = place_of(g);
    let polymer = |held: bool| {
        // What the hand has hold of stays black where the rest is of a colour.
        let c = if held && (steel.2 == 0. || g.finish == "black" || (g.mix.is_some() && g.finish == "white")) { "#1d1d1e" } else { poly };
        let mut v = o.moulded(h(c), if held { 0.74 } else { 0.60 });
        // Small blunt points in rows, dark between them.
        if held { v.splice(1..1, pointed(0.0026, 2.8e-4, 0.74)); }
        v
    };
    let rubber = |held: bool| {
        let mut v = o.moulded(h("#161618"), 0.88);
        if held { v.splice(1..1, pointed(0.0032, 4.0e-4, 0.88)); }
        v
    };
    let wood = |on: Option<[Field; 2]>| {
        let mut v = ready("wood", Look { kind: Some("walnut".into()), rough: Some(0.38), scale: 0.62, wear: 0.6 * w, ..look(6) });
        // Its years, its grain and its pores; a stock is of one piece, whole, chosen without a knot and never left out in the rain.
        v.truncate(4);
        v.retain(|l| !l.fields().any(|f| { let mut found = false; f.each(&mut |f| found |= matches!(f, Field::Noise(p) if p.kind == Kind::Knots) || matches!(f, Field::Part)); found }));
        let c = h("#8a6547");
        v.push(Layer { color: Some(Paint::One(c)), rough: Some(Field::Num(0.27)), mask: Some(if g.mix.is_some() { o.polished() * 0.40 } else { (o.polished() * 0.40).max(o.scratches(65) * 0.30) }), ..Layer::default() });
        v.push(o.grime());
        if let Some([on, line]) = on {
            let cut = diamonds(0.0021);
            v.push(Layer { color: Some(Paint::One(h("#22130a"))), rough: Some(Field::Num(0.6)), height: Some(line.clone() * -2.6e-4), mask: Some(line * 0.85), ..Layer::default() });
            v.push(Layer { color: Some(Paint::One(h("#2c190d"))), rough: Some(Field::Num(0.62)), mask: Some(on.clone() * cut.clone().step(0.55, 0.05) * 0.8), ..Layer::default() });
            v.push(Layer { height: Some(cut * 3.2e-4), mask: Some(on), ..Layer::default() });
        }
        v
    };
    let ivory = |on: Option<[Field; 2]>| {
        let c = h("#dccfb0");
        let mut v = vec![Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { octaves: 3, stretch: [1., 1., 7.], seed: g.seed + 50, ..Pattern::new(Kind::Fbm, 0.006) }), vec![by(c, 0.84), c, by(c, 1.08)])), ..o.coat(c, 0.32, 0., 51) }];
        if let Some([on, line]) = on { v.push(Layer { height: Some(diamonds(0.0032) * 1.6e-4), mask: Some(on), ..Layer::default() }); v.push(Layer { height: Some(line * -2.0e-4), ..Layer::default() }) }
        v.push(Layer { color: Some(Paint::One(h("#7a5a30"))), mask: Some((Field::Cavity(0.0035) + Field::Ao(0.02).turned().step(0.3, 1.) * 0.6).step(0.1, 1.) * (0.25 + 0.4 * w)), ..Layer::default() });
        v
    };
    // Steel is ground along the gun; gold lies on it buffed.
    let ground = if g.finish == "gold" { 0. } else { 0.08 };
    let mut out: Vec<(String, Mat)> = Vec::new();
    let (bench, from) = g.bench();
    let written = marks(g, &bench, from);
    let burnt = soot(g, w);
    for m in has {
        let mut layers = match *m {
            "Steel" if steel.2 == 1. => o.bright(h(steel.0), steel.1, ground),
            "Steel" if steel.2 == 0. => Hand { wear: (w + 0.22 * w.min(0.5)).min(1.), ..o.clone() }.finish(h(steel.0), steel.1, steel.2, h("#76787b")),
            "Steel" => o.finish(h(steel.0), steel.1, steel.2, h("#9c9da0")),
            // What is painted by the pot has a black barrel; what is hung on a gun is black on any.
            "Barrel" if steel.2 == 1. => o.bright(h(steel.0), steel.1, ground),
            // Dipped and polished, deeper and slicker than what it is screwed to.
            "Barrel" => o.finish(h("#393a3c"), 0.27, 0.96, h("#9a9b9d")),
            // It has not been on it as long.
            "Gear" => Hand { wear: w * 0.6, ..o.clone() }.finish(h("#252628"), 0.52, 0.25, h("#9c9da0")),
            // What shows through the port of a slide is ground along, and duller than a polished trigger.
            "Bright" if g.kind == "pistol" => o.bright(by(h(bare), 0.33), 0.34, 0.08),
            // A body as broad as this shows every lamp in the room, unless it is ground duller.
            "Bright" if g.mix.as_ref().is_some_and(|m| m.kind("body") == "shotgun") => o.bright(by(h(bare), 0.62), 0.42, 0.04),
            "Bright" => o.bright(by(h(bare), 0.62), 0.31, 0.10),
            // A chassis is milled of metal and painted: it chips to that.
            "Polymer" if g.kind == "sniper" && steel.2 == 0. => Hand { wear: (w + 0.30 * w.min(0.5)).min(1.), ..o.clone() }.finish(h(poly), 0.56, 0., h("#8d8f92")),
            "Polymer" if g.kind == "scifi" => {
                let mut v = polymer(false);
                // Its handle, its cell and what is ahead of the shell are of another grey, and matte.
                let y = place([260., 0., 0.], from)[1];
                let z = place([0., 0., -31.], from)[2];
                let on = Field::Room([-1., -1., -1.], [1., y, 1.]).step(0.0001, -0.0001).max(Field::Room([-1., -1., -1.], [1., 1., z]).step(0.0001, -0.0001));
                // A part alone that is not its body is all of that.
                let on = if g.mix.as_ref().is_some_and(|m| m.part.as_ref().is_some_and(|p| p != "body")) { Field::Num(1.) } else { on };
                let c = h(poly);
                v.insert(1, Layer { color: Some(Paint::One(by(c, if c[1] > 0.45 { 0.52 } else { 1.7 }))), rough: Some(Field::Num(0.70)), mask: Some(on), ..Layer::default() });
                v
            }
            "Polymer" => polymer(false),
            "Rubber" => rubber(false),
            "Wood" => {
                let mut v = wood(panels(g));
                // Two hundred years of hands and oil: dark by the metal and in the grain, dented here and there.
                if g.kind == "flintlock" {
                    let old = (Field::Ao(0.02).turned().step(0.10, 0.75) * 0.9 + (o.cloud(0.028, 70) + Field::Num(-0.42)) * 1.1).step(0.10, 1.05);
                    v.push(Layer { color: Some(Paint::One(h("#21130a"))), mask: Some(old * (0.30 + 0.75 * w)), ..Layer::default() });
                    let dent = o.cloud(0.0075, 71).step(0.80 - 0.05 * w, 0.90);
                    v.push(Layer { color: Some(Paint::One(h("#1b0f08"))), height: Some(dent.clone() * -1.8e-4), mask: Some(dent * 0.4), ..Layer::default() });
                }
                v
            }
            "Ivory" => ivory(None),
            "Grip" => match g.grip.as_str() { "rubber" => rubber(true), "wood" => wood(grip.clone()), "ivory" => ivory(grip.clone()), _ => polymer(true) },
            "Brass" if g.kind == "flintlock" || g.mix.as_ref().is_some_and(|m| m.kind("magazine") == "flintlock") => {
                let mut v = o.bright(h("#97794c"), 0.34, 0.);
                // Gone brown where nothing rubs it.
                v.push(Layer { color: Some(Paint::One(h("#4a3416"))), rough: Some(Field::Num(0.55)), mask: Some((Field::Ao(0.02).turned().step(0.12, 0.8) * 0.8 + (o.cloud(0.016, 72) + Field::Num(-0.40)) * 1.3 + Field::Cavity(0.0035) * 0.7).step(0.05, 0.85) * (0.42 + 0.7 * w)), ..Layer::default() });
                v
            }
            "Brass" => o.bright(h("#b5905a"), 0.27, 0.),
            "Mark" => vec![o.coat(h("#e9e8e0"), 0.5, 0., 60)],
            "Dark" => vec![Layer { color: Some(Paint::One(h("#08080a"))), rough: Some(Field::Num(0.85)), metal: Some(Field::Num(0.)), ..Layer::default() }],
            // Grey stone, pale where it was struck last.
            "Stone" => vec![
                Layer { color: Some(Paint::Ramp(o.cloud(0.0045, 62), vec![h("#57524a"), h("#6b655a"), h("#7d7567")])), rough: Some(Field::Num(0.42)), metal: Some(Field::Num(0.)), height: Some(Field::Noise(Pattern { octaves: 2, seed: 64, ..Pattern::new(Kind::Cells, 0.0032) }) * 2.2e-4), ..Layer::default() },
                Layer { color: Some(Paint::One(h("#a79d8a"))), rough: Some(Field::Num(0.5)), mask: Some(Field::Crease(EDGE).step(0.55, 0.9) * 0.7), ..Layer::default() },
            ],
            // Coated glass one sees into the dark behind: a breath of violet to green toward its rim.
            "Lens" => vec![Layer { color: Some(Paint::Ramp((Field::Facing([0., 1., 0.]).max(Field::Facing([0., -1., 0.]))).step(0.80, 1.), vec![h("#2f7a63"), h("#2b4c8f"), h("#4a2f7d"), h("#1b1636")])), rough: Some(Field::Num(0.04)), metal: Some(Field::Num(0.6)), ..Layer::default() }],
            "Shell" => vec![o.coat(h("#9c241b"), 0.42, 0., 61), o.grime()],
            "Strap" => if g.kind == "flintlock" { ready("leather", Look { color: Some(h("#4a3524")), scale: 0.5, ..look(12) }) } else { ready("cloth", Look { color: Some(h("#5a533a")), weave: "twill".into(), scale: 1.4, ..look(12) }) },
            _ => continue,
        };
        layers.splice(1..1, engraved(g, m));
        for x in written.iter().filter(|x| x.mat == *m) {
            let mask = |k: f64| Some(x.on.clone() * k);
            layers.splice(1..1, match x.how {
                How::Hole => [Layer { height: Some(x.on.clone() * -8e-4), ..Layer::default() }, Layer { color: Some(Paint::One([0.004; 3])), rough: Some(Field::Num(0.9)), metal: Some(Field::Num(0.)), mask: mask(1.), ..Layer::default() }],
                How::Struck => [Layer { height: Some(x.on.clone() * -1.6e-4), ..Layer::default() }, Layer { color: Some(Paint::One([0.07; 3])), rough: Some(Field::Num(0.7)), mask: mask(0.88), multiply: true, ..Layer::default() }],
                How::White | How::Red => [Layer { height: Some(x.on.clone() * -0.8e-4), ..Layer::default() }, Layer { color: Some(Paint::One(h(if x.how == How::Red { "#b5301f" } else { "#cfccc2" }))), rough: Some(Field::Num(0.6)), metal: Some(Field::Num(0.)), mask: mask(0.92), ..Layer::default() }],
            });
        }
        // Where the powder burns, two hundred years have eaten small pits.
        if g.kind == "flintlock" && matches!(*m, "Steel" | "Bright") {
            let (at, r) = (|n: &str| bench.points.iter().find(|p| p.name == n).map(|p| place(p.at, from)), 0.055);
            let near = [at("muzzle"), at("eject")].into_iter().flatten().collect::<Vec<_>>();
            let pit = o.cloud(0.0016, 73).step(0.69, 0.76) * (Field::Near { points: near, r }.step(0., 0.5) * 0.9 + o.cloud(0.024, 74).step(0.62, 0.80) * 0.6).step(0.1, 0.7) * (0.35 + 0.9 * w);
            layers.push(Layer { color: Some(Paint::One(h("#2c231c"))), rough: Some(Field::Num(0.7)), metal: Some(Field::Num(0.3)), height: Some(pit.clone() * -0.9e-4), mask: Some(pit * 0.8), ..Layer::default() });
        }
        if let Some(s) = burnt.clone().filter(|_| matches!(*m, "Steel" | "Barrel" | "Bright" | "Brass" | "Gear" | "Wood")) { layers.push(s) }
        out.push((m.to_string(), Mat { layers }));
    }
    out
}

/// The pictures of a gun `long` metres from end to end, `size` pixels a side: 0 for what suits it.
pub fn texture(g: &Gun, has: &[&str], size: u32, span: crate::recipe::Span) -> Texture {
    // Three pixels a millimetre and more where the eye is near: a worn edge is half a millimetre wide.
    let size = if size > 0 { size } else if g.mix.as_ref().map_or(matches!(g.kind.as_str(), "pistol" | "revolver" | "flintlock"), |m| m.part.is_some()) { 2048 } else { 4096 };
    Texture {
        mats: paint(g, has), over: Vec::new(), size, auto: false, quick: None, margin: (size / 256).max(2), light: false, plain: true, high: Vec::new(), cage: None,
        // What is looked at down the sights gets more; what is hidden or plain gets less.
        dense: [("Grip", 1.35), ("Bright", if g.kind == "shotgun" { 1.3 } else { 1. }), ("Lens", 1.6), ("Dark", 0.3), ("Strap", 0.6), ("Shell", 0.6)].iter().filter(|d| has.contains(&d.0)).map(|d| (d.0.to_string(), d.1)).collect(),
        keep: false, grain: 1., green: crate::tex::Green::Unreal, out: crate::tex::Out::Glb, lightmap: false, sets: Vec::new(), span,
    }
}

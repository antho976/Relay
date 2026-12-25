//! How the bodies of [`super`] are painted. Each point of them was told up to six numbers as it was
//! made (`flesh::Told`): how far along and round the thing it is of, which way up, a number of that
//! thing's own, and what it is. Every coat here goes by those, so a band stays on its joint, a barb
//! on its feather and a scale on its row at any size of picture.

use super::LifeRecipe;
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::hex;
use crate::tex::{shingle, Layer, Mat, Paint, Rgb};

/// What a recipe says of its looks: `tex.body(f, coat=..., eyes=...)`.
#[derive(Debug, Clone, Default)]
pub struct Looks {
    /// A word its kind knows, or a colour the rest is made from.
    pub coat: Option<Result<String, Rgb>>,
    pub eyes: Option<Rgb>,
    pub rough: Option<f64>,
    pub seed: u32,
}

/// The numbers a point was told, by their place.
pub(super) fn told(k: usize) -> Field {
    Field::mark(["face.x", "face.y", "face.z", "face.lip", "face.lid", "face.ear"][k])
}

/// 1 on what is of one of these kinds.
pub(super) fn kind(k: &[f64]) -> Field {
    k.iter().map(|k| {
        let of = told(5) * 16. - Field::Num(*k);
        of.clone().step(-0.45, -0.35) * of.step(0.45, 0.35)
    }).reduce(Field::max).unwrap_or(Field::Num(0.))
}

pub(super) fn h(c: &str) -> Rgb { hex(c).unwrap_or([0.5; 3]) }

pub(super) fn to(c: Rgb, d: Rgb, t: f64) -> Rgb { std::array::from_fn(|k| c[k] + (d[k] - c[k]) * t) }

pub(super) fn dark(c: Rgb, k: f64) -> Rgb { c.map(|x| x * k) }

pub(super) fn num(x: f64) -> Field { Field::Num(x) }

/// A colour laid over what is there where the mask says.
pub(super) fn plate(c: Rgb, mask: Field) -> Layer { Layer { color: Some(Paint::One(c)), mask: Some(mask), ..Default::default() } }

pub(super) fn ramp(f: Field, c: &[Rgb], mask: Field) -> Layer { Layer { color: Some(Paint::Ramp(f, c.to_vec())), mask: Some(mask), ..Default::default() } }

pub(super) fn shade(c: Rgb, mask: Field) -> Layer { Layer { color: Some(Paint::One(c)), multiply: true, mask: Some(mask), ..Default::default() } }

/// Raised or sunk by so many metres.
pub(super) fn high(f: Field) -> Layer { Layer { height: Some(f), ..Default::default() } }

pub(super) fn base(c: Rgb, rough: f64) -> Layer { Layer { color: Some(Paint::One(c)), rough: Some(num(rough)), metal: Some(num(0.)), height: Some(num(0.)), ..Default::default() } }

pub(super) fn wave(f: Field, period: f64) -> Field { Field::Wave { of: Box::new(f), period } }

pub(super) fn scales(u: Field, v: Field, is: shingle::Is) -> Field { Field::Shingle { of: [Box::new(u), Box::new(v)], is } }

/// Noise of a size in metres, its own for each seed.
pub(super) struct Grain(pub u32);

impl Grain {
    pub fn of(&self, kind: Kind, size: f64, s: u32) -> Field { Field::noise(kind, size, self.0.wrapping_mul(131).wrapping_add(s)) }
    pub fn warped(&self, kind: Kind, size: f64, warp: f64, s: u32) -> Field { Field::Noise(Pattern { warp, seed: self.0.wrapping_mul(131).wrapping_add(s), ..Pattern::new(kind, size) }) }
}

/// Every material of such a body, painted.
pub fn body(r: &LifeRecipe, k: &Looks) -> Result<Vec<(String, Mat)>, String> {
    let made = match r.kind.as_str() {
        "spider" => spider(r, k),
        n if super::breed::is(n) => bird(r, k),
        "fish" => fish(r, k),
        _ => skeleton(r, k),
    };
    Ok(made.into_iter().map(|(n, layers)| (n.to_string(), Mat { layers })).collect())
}

type Coats = Vec<(&'static str, Vec<Layer>)>;

/// The same coat by name, or one made of a colour.
fn coat<const N: usize>(k: &Looks, usual: &str, of: impl Fn(&str) -> [Rgb; N], from: impl Fn(Rgb) -> [Rgb; N]) -> [Rgb; N] {
    match &k.coat {
        None => of(usual),
        Some(Ok(n)) => of(n),
        Some(Err(c)) => from(*c),
    }
}

fn spider(r: &LifeRecipe, k: &Looks) -> Coats {
    use super::spider::told::*;
    let size = r.size;
    let n = Grain(k.seed);
    // Shell, its dark, pale bands and down, the hind body's ground, its pattern, bristles, eyes.
    let six = |c: [&str; 8]| c.map(h);
    let [shell, ink, pale, hide, mark, hair, tip, eye] = coat(k, r.kind().coats[0], |w| match w {
        "black" => six(["#15120f", "#070605", "#3a3029", "#12100e", "#2b2520", "#1c1815", "#6b5f55", "#050404"]),
        "tarantula" => six(["#2a1a12", "#0f0a08", "#c0682a", "#1a120f", "#5a2c18", "#3a1d12", "#d08a4a", "#080505"]),
        "widow" => six(["#0b0a0a", "#040404", "#1c1718", "#080808", "#a8120c", "#0c0b0b", "#3a3535", "#050404"]),
        "pale" => six(["#a88f68", "#5c4730", "#d9c9a4", "#b9a680", "#6d553a", "#cbb98f", "#efe4c8", "#0c0806"]),
        _ => six(["#4a2f1c", "#1c110b", "#a07a50", "#5a4029", "#24160e", "#5d4329", "#c2a074", "#070504"]),
    }, |c| [c, dark(c, 0.3), to(c, h("#e6d6b4"), 0.5), dark(c, 0.8), dark(c, 0.25), dark(c, 0.9), to(c, h("#f0e6cc"), 0.6), h("#070504")]);
    let widow = matches!(&k.coat, Some(Ok(w)) if w == "widow");
    let eye = k.eyes.unwrap_or(eye);
    let rough = k.rough.unwrap_or(if widow { 0.24 } else { 0.56 });
    let (along, round, over) = (told(ALONG), told(ROUND), told(OVER) * 2. - num(1.));
    let cloud = |s: f64, i: u32| n.of(Kind::Fbm, s * size, i);
    // ---- the shell and the legs
    let legs = kind(&[2., 3., 4., 5., 6.]);
    let shield = kind(&[0.]);
    let wander = (cloud(0.05, 1) - num(0.5)) * 0.30;
    let banded = |from: f64, till: f64| (along.clone() + wander.clone()).step(from - 0.05, from + 0.04) * (along.clone() + wander.clone()).step(till + 0.05, till - 0.04);
    let far = along.clone() + wander.clone() * 0.5;
    let mut s = vec![
        base(shell, rough),
        // Paler and darker in clouds, and in fine grains all over it.
        ramp(cloud(0.16, 2), &[dark(shell, 0.62), shell, to(shell, pale, 0.30)], num(0.75)),
        plate(ink, cloud(0.010, 3).step(0.52, 0.70) * 0.45),
        // Dark over the shield, a pale band down its middle and one along each edge, and dark rays between.
        plate(ink, shield.clone() * round.clone().step(0.10, 0.34) * round.clone().step(1.05, 0.62) * (cloud(0.03, 4) * 0.5 + num(0.45)) * over.clone().step(0., 0.5)),
        plate(pale, shield.clone() * ((round.clone() + wander.clone() * 0.12).step(0.17, 0.08) * 0.62).max(round.clone().step(0.80, 0.95) * 0.40) * over.clone().step(0.1, 0.6)),
        // Bands on each length of leg, dark at its joints.
        plate(pale, kind(&[2.]) * banded(0.30, 0.52) * 0.50),
        plate(ink, kind(&[2.]) * far.clone().step(0.66, 0.86) * 0.80),
        plate(pale, kind(&[4.]) * banded(0.20, 0.46) * 0.62),
        plate(ink, kind(&[4.]) * far.clone().step(0.58, 0.72) * 0.85),
        plate(pale, kind(&[5.]) * banded(0.14, 0.50) * 0.55),
        plate(ink, kind(&[5.]) * far.clone().step(0.60, 0.80) * 0.85),
        plate(ink, kind(&[3., 6., 9.]) * 0.55),
        plate(ink, told(JOINT).step(0.55, 1.0) * legs.clone() * 0.65),
        shade([0.55, 0.50, 0.46], over.clone().step(0.0, -0.8) * 0.45),
        // Horn that is worn is paler where it stands out, and dark where dirt lies.
        plate(to(pale, shell, 0.35), Field::Edge(0.010 * size) * 0.35),
        shade([0.32, 0.27, 0.24], Field::Ao(0.10 * size).turned() * 0.75),
        // Pores that hairs stood in, and fine wrinkles.
        high((n.of(Kind::Spots, 0.013 * size, 5) * -0.0005 + cloud(0.022, 6) * 0.0022 + cloud(0.006, 7) * 0.0007) * size),
        Layer { rough: Some(num(rough) + (cloud(0.03, 8) - num(0.5)) * 0.35), ..Default::default() },
    ];
    s.push(shade([0.5, 0.45, 0.42], n.of(Kind::Spots, 0.013 * size, 5) * 0.3));
    // ---- the hind body: a dark leaf down its back with pale chevrons in it, spots down its sides
    let on_top = over.clone().step(-0.05, 0.45);
    let leaf_edge = (told(ALONG) + (cloud(0.10, 11) - num(0.5)) * 0.10).curve(&[[0., 0.10], [0.16, 0.34], [0.30, 0.24], [0.44, 0.46], [0.56, 0.32], [0.68, 0.40], [0.80, 0.22], [1., 0.05]]);
    let in_leaf = (leaf_edge - round.clone() + (cloud(0.04, 12) - num(0.5)) * 0.10).step(-0.03, 0.04) * on_top.clone();
    let chevron = wave(along.clone() + round.clone() * 0.32 + (cloud(0.05, 13) - num(0.5)) * 0.04, 0.115).step(0.62, 0.86);
    let mut a = vec![
        base(hide, (rough + 0.22_f64).min(0.9)),
        ramp(cloud(0.12, 14), &[dark(hide, 0.55), hide, to(hide, pale, 0.45)], num(0.85)),
        plate(ink, cloud(0.014, 15).step(0.50, 0.68) * 0.55),
    ];
    if widow {
        // Two red triangles meeting under it, a red line at its end.
        let glass = (Field::Op { how: crate::tex::field::How::Max, of: vec![along.clone() - num(0.52), num(0.52) - along.clone()] } * 1.15 + num(0.03) - round.clone()).step(-0.015, 0.015) * along.clone().step(0.30, 0.33) * along.clone().step(0.74, 0.71);
        a.push(plate(mark, glass.clone() * over.clone().step(-0.35, -0.60)));
        a.push(plate(mark, glass * over.clone().step(0.45, 0.70)));
    } else {
        a.push(plate(mark, in_leaf.clone() * 0.88));
        a.push(plate(pale, in_leaf.clone() * chevron * round.clone().step(0.40, 0.10) * along.clone().step(0.24, 0.36) * 0.72));
        a.push(plate(pale, (round.clone() + wander.clone() * 0.15).step(0.10, 0.05) * along.clone().step(0.42, 0.30) * on_top.clone() * 0.65));
        a.push(plate(pale, n.of(Kind::Spots, 0.075 * size, 16).step(0.15, 0.5) * in_leaf.turned() * 0.45));
    }
    a.push(plate(ink, kind(&[8.]) * 0.6));
    a.push(shade([0.42, 0.37, 0.34], over.step(0.1, -0.7) * 0.45));
    a.push(shade([0.35, 0.30, 0.28], Field::Ao(0.12 * size).turned() * 0.7));
    a.push(high((n.warped(Kind::Cells, 0.017 * size, 0.4, 17) * 0.0016 + cloud(0.03, 18) * 0.002) * size));
    // ---- the rest
    let bristle = vec![base(hair, 0.62), ramp(told(OWN), &[dark(hair, 0.55), hair, to(hair, tip, 0.5)], num(1.)), plate(tip, along.clone().step(0.45, 1.) * told(OWN).step(0.15, 0.8) * 0.75)];
    let claw = vec![base(h("#120c0a"), 0.20), ramp(along.clone(), &[h("#1b100c"), h("#0b0706"), h("#32170f")], num(1.)), high(cloud(0.02, 19) * (0.0006 * size))];
    let look = vec![base(eye, 0.05), plate(to(eye, h("#3a2414"), 0.5), along.step(0.55, -0.3) * 0.6)];
    vec![("Shell", s), ("Hide", a), ("Hair", bristle), ("Claw", claw), ("Eye", look)]
}

/// Along a feather, where it hides under the next, where it ends; its shaft and its barbs.
fn bird(r: &LifeRecipe, k: &Looks) -> Coats {
    use super::bird::kind::*;
    let size = r.size;
    let n = Grain(k.seed);
    let named = |c: [&str; 13]| c.map(h);
    let [back, crown, face, breast, belly, flight, covert, tip, tail, edge, beak, leg, eye] = coat(k, r.kind().coats[0], |w| match w {
        "eagle" => named(["#3b2616", "#f1ece0", "#f4efe4", "#3a2415", "#2c1a0f", "#241710", "#452d1a", "#17100b", "#eee8da", "#7a5c3c", "#e2a21c", "#d99a1e", "#e6c354"]),
        "gull" => named(["#8f989f", "#f4f4f1", "#f6f6f3", "#f5f5f2", "#f3f3f0", "#87919a", "#98a1a8", "#121314", "#f2f2ef", "#dfe3e5", "#e3b021", "#d79a86", "#e8d98a"]),
        "robin" => named(["#5b4a34", "#54442f", "#8f3d17", "#9a4218", "#e6dfcf", "#463826", "#5d4b34", "#33281b", "#4c3c28", "#8d7452", "#2e2620", "#5c3f2c", "#0d0907"]),
        "parrot" => named(["#c0190f", "#cc1f12", "#efe6dc", "#cf2013", "#b9170e", "#123f9c", "#e8b414", "#0d2f7d", "#b8180e", "#1b8a4a", "#d9cdb8", "#3a3734", "#e6dc9a"]),
        _ => named(["#14141b", "#101017", "#121218", "#16161d", "#19191f", "#0f0f16", "#15151d", "#0b0b10", "#0f0f15", "#2c2f42", "#131214", "#17161a", "#1c100a"]),
    }, |c| [c, dark(c, 0.8), to(c, [1.; 3], 0.25), to(c, [1.; 3], 0.20), to(c, [1.; 3], 0.45), dark(c, 0.55), dark(c, 0.85), dark(c, 0.3), dark(c, 0.5), to(c, [1.; 3], 0.3), h("#3a332b"), h("#5a4636"), h("#120a06")]);
    let word = match &k.coat { Some(Ok(w)) => w.as_str(), None => r.kind().coats[0], _ => "" };
    let eye = k.eyes.unwrap_or(eye);
    let rough = k.rough.unwrap_or(match word { "crow" => 0.44, "parrot" => 0.42, _ => 0.56 });
    let cloud = |s: f64, i: u32| n.of(Kind::Fbm, s * size, i);
    // ---- the body: which part of it, by how far along its trunk and which way up a place is; painted feathers in rows, and laid ones
    let many = f64::from(super::breed::of(&r.kind).many);
    let (at, over) = (told(0), told(2) * 2. - num(1.));
    let (laid, small) = (kind(&[LAP as f64]), kind(&[BODY as f64, THIGH as f64]));
    // Which way it faces, as the place it has on the body says: smoother than its slope.
    let over = laid.clone() * over.clone() + kind(&[BODY as f64]) * (num(0.48) - told(1)) * 1.8 - kind(&[THIGH as f64]);
    // Rows that wander a little, and ends that part into strands: soft feathers, not a fish's scales.
    let round = told(1) * many;
    let strand = wave(round.clone() + (cloud(0.022, 1) - num(0.5)) * 0.35, 0.078);
    let tuft = wave(round.clone() + (cloud(0.030, 9) - num(0.5)) * 0.5, 0.29);
    let (u, v) = (round + (cloud(0.045, 2) - num(0.5)) * 0.7, told(3) * f64::from(super::bird::ROWS) + (cloud(0.05, 3) - num(0.5)) * 0.8 + strand.clone() * 0.30 + tuft.clone() * 0.34);
    let tile = |is, laid_as: Field| scales(u.clone(), v.clone(), is) * laid.clone().turned() + laid_as * laid.clone();
    let aside = { let x = told(1) * 2. - num(1.); x.clone().max(x * -1.) };
    let (along, side, own) = (tile(shingle::Is::Along, told(3)), tile(shingle::Is::Side, aside), tile(shingle::Is::Own, told(4)));
    let eye_far = told(4) * laid.clone().turned() + laid.clone();
    let jag = (own.clone() - num(0.5)) * (small.clone() * 0.045 + num(0.025)) + (cloud(0.08, 4) - num(0.5)) * 0.08;
    let y = at.clone() + jag.clone();
    let under = (over.clone() + jag.clone() * 3.).step(0.30, -0.30);
    let front = y.clone().step(0.36, 0.52);
    let head = if word == "eagle" { y.clone().step(0.60, 0.70) } else { y.clone().step(0.80, 0.88) };
    let mut p = vec![
        base(back, (rough + 0.20_f64).min(0.95)),
        plate(belly, under.clone()),
        plate(breast, under.clone() * front.clone()),
        plate(crown, head.clone()),
    ];
    match word {
        // Its red runs from over the beak round the eye and down the breast, with ash beside it.
        "robin" => {
            let red = { let loose = (own.clone() - num(0.5)) * 0.06; ((y.clone() + loose.clone()).step(0.46, 0.56) * (over.clone() + loose.clone() * 1.5).step(0.46, 0.16)).max((at.clone() + loose.clone() * 0.3).step(0.80, 0.84) * (eye_far.clone() + loose * 0.6 + over.clone().step(0.35, 0.8) * 0.45).step(0.80, 0.60)) };
            p.push(plate(to(back, belly, 0.35), red.clone().step(0.02, 0.30) * head.clone().max(y.clone().step(0.62, 0.74)) * 0.8));
            p.push(plate(breast, red.step(0.35, 0.65)));
        }
        // Bare white cheeks, with thin lines of red feathers over them.
        "parrot" => {
            let cheek = head.clone() * (eye_far.clone() + (cloud(0.05, 5) - num(0.5)) * 0.10).step(0.66, 0.58);
            p.push(plate(face, cheek.clone()));
            p.push(plate(crown, cheek * wave(told(1) + (cloud(0.04, 6) - num(0.5)) * 0.03, 0.058).step(0.80, 0.95) * eye_far.clone().step(0.20, 0.28) * 0.8));
        }
        _ => p.push(plate(face, head.clone() * (eye_far.clone() + jag.clone() * 0.6).step(0.62, 0.38) * 0.85)),
    }
    p.push(plate(if word == "parrot" { back } else { covert }, kind(&[ARM as f64])));
    // Each a little its own shade, deeper where it comes out from under the one before, lighter at its loose end.
    let feather = small.clone().max(laid.clone()) * if word == "parrot" { (head.clone() * eye_far.step(0.66, 0.58)).turned() } else { num(1.) };
    p.push(shade([0.74, 0.72, 0.72], own.clone().step(0.6, 0.) * feather.clone() * 0.45));
    p.push(shade([0.50, 0.48, 0.48], feather.clone() * along.clone().step(0.86, 0.40) * match word { "gull" | "eagle" => 0.34, _ => 0.44 }));
    let rim = along.clone().step(0.80, 1.0).max(side.clone().step(0.72, 1.0) * along.clone().step(0.4, 0.7)) * feather.clone();
    p.push(plate(edge, rim.clone() * (head.clone().turned() * 0.7 + num(0.3)) * match word { "gull" => 0.05, "crow" => 0.24, "eagle" => 0.34, "robin" => 0.16, _ => 0.10 }));
    // Barbs that part from its shaft.
    let barbs = wave(along.clone() * 1.6 - side.clone() * 0.55 + (cloud(0.018, 7) - num(0.5)) * 0.10, 0.115) * feather.clone();
    p.push(shade([0.66, 0.64, 0.64], barbs.clone().step(0.35, 0.95) * 0.16));
    p.push(shade([0.60, 0.58, 0.58], strand.clone().step(0.35, 1.) * along.clone().step(0.35, 0.75) * feather.clone() * 0.42));
    p.push(shade([0.72, 0.70, 0.70], tuft.clone().step(0.6, 1.) * feather.clone() * 0.30));
    p.push(shade([0.50, 0.48, 0.48], Field::Ao(0.05 * size).turned() * 0.55));
    p.push(high((along.step(0.35, 1.0) * feather.clone() * 0.0011 - side.step(0.6, 1.) * feather.clone() * 0.0002 - barbs * 0.0001 - strand * feather.clone() * 0.0004 - tuft * feather * 0.0004) * size));
    if word == "crow" { p.push(Layer { rough: Some(num(rough) + own.clone() * 0.10 + (cloud(0.10, 8) - num(0.5)) * 0.18), ..Default::default() }) }
    // ---- the feathers of wing and tail
    let (t, side, up) = (told(0), told(1), told(2));
    let of = |k: &[f32]| kind(&k.iter().map(|k| *k as f64).collect::<Vec<_>>());
    let vane = [PRIMARY, SECONDARY, TERTIAL, TAIL];
    let barb = wave(t.clone() * 1.0 - side.clone() * 0.17 + (cloud(0.02, 6) - num(0.5)) * 0.004, 0.0085);
    let mut f = vec![
        base(flight, rough),
        plate(covert, of(&[GREAT, MIDDLE, LEAST])),
        plate(back, of(&[LEAST, TERTIAL]) * if word == "parrot" { 0. } else { 0.75 }),
        plate(tail, of(&[TAIL])),
    ];
    match word {
        "gull" => {
            f.push(plate(tip, of(&[PRIMARY]) * (t.clone() + told(4) * 0.55 * -1.).step(0.34, 0.40) * told(4).step(0.75, 0.55)));
            f.push(plate(edge, of(&[PRIMARY]) * t.clone().step(0.955, 0.965)));
            f.push(plate([0.95; 3], of(&[SECONDARY, TERTIAL]) * t.clone().step(0.90, 0.92)));
            f.push(plate([0.94; 3], of(&[UNDER])));
        }
        "parrot" => {
            // Red at the shoulder, a yellow bar over blue.
            f.push(plate(back, of(&[LEAST])));
            f.push(plate(edge, of(&[GREAT]) * t.clone().step(0.66, 0.86) * 0.9));
            f.push(plate(back, of(&[UNDER])));
            f.push(plate(flight, of(&[TAIL]) * told(4).step(0.70, 0.80)));
        }
        "robin" => f.push(plate(edge, of(&[GREAT]) * t.clone().step(0.86, 0.95) * 0.8)),
        _ => {}
    }
    f.push(plate(tip, of(&vane) * side.clone().step(0.10, 0.9) * t.clone().step(0.35, 0.95) * if word == "gull" { 0. } else { 0.55 }));
    f.push(plate(edge, side.clone().step(0.84, 0.98) * (of(&[LEAST, MIDDLE]).turned() * 0.8 + num(0.2)) * match word { "gull" | "parrot" => 0.25, "eagle" => 0.50, _ => 0.38 }));
    f.push(plate(edge, (of(&[GREAT]) + of(&[MIDDLE, LEAST]) * 0.45) * t.clone().step(0.80, 0.99) * match word { "gull" | "parrot" => 0.15, _ => 0.36 }));
    f.push(shade([0.74, 0.72, 0.72], own.clone().step(0.5, 0.0) * 0.6));
    f.push(shade([0.40, 0.38, 0.38], t.clone().step(0.40, 0.05) * 0.75));
    f.push(shade([0.72, 0.70, 0.70], barb.clone().step(0.35, 0.9) * 0.34));
    f.push(plate(to(flight, [0.75, 0.74, 0.72], 0.32), of(&vane) * up.clone().step(0.45, 0.30) * 0.75));
    // The shaft, and slits where barbs have come apart.
    let shaft = side.clone().step(0.075, 0.03);
    f.push(plate(if word == "crow" { h("#22212a") } else { to(flight, h("#d8c7a4"), 0.45) }, shaft.clone() * of(&vane) * 0.9));
    f.push(shade([0.35, 0.33, 0.33], of(&vane) * (barb.clone().step(0.90, 0.97) * cloud(0.10, 7).step(0.56, 0.66) * side.clone().step(0.25, 0.5)) * 0.8));
    f.push(high((shaft * of(&vane) * 0.0030 + barb * 0.00025) * size));
    f.push(shade([0.55, 0.53, 0.53], Field::Ao(0.05 * size).turned() * 0.45));
    // ---- the beak: horn with growth lines, paler where it is worn, dark at its tip and in its mouth
    let (x, up) = (told(0), told(1));
    let horn = kind(&[0., 1.]);
    // A slit with round ends.
    let nostril = kind(&[0.]) * { let of = |x: Field| x.clone() * x; (of((told(3) - num(0.5)) * (0.04 / 0.0058)) + of((told(4) - num(0.5) + (told(3) - num(0.5)) * 0.35) * (0.04 / 0.0030))).step(1.3, 0.6) } * up.clone().step(0.05, 0.15);
    let red = h("#7a3130");
    let mut b = vec![
        base(beak, 0.30),
        ramp(cloud(0.05, 8), &[dark(beak, 0.72), beak, to(beak, [1.; 3], 0.14)], num(0.8)),
        plate(if word == "parrot" { h("#1a1614") } else { dark(beak, 0.42) }, horn.clone() * x.clone().step(0.74, 1.0) * if word == "eagle" { 0.25 } else { 0.7 }),
        shade([0.70, 0.66, 0.62], horn.clone() * wave(x.clone() + (cloud(0.03, 9) - num(0.5)) * 0.05, 0.085).step(0.6, 1.) * 0.35),
        plate(dark(red, 0.55), horn.clone() * told(2).step(0.42, 0.30) * x.clone().step(0.95, 0.80) * 0.7),
        plate(red, kind(&[2.])),
        plate(match word { "gull" => h("#c8401c"), "eagle" => h("#d9a326"), "parrot" => h("#e9e1d6"), _ => dark(face, 0.6) }, kind(&[3.])),
        shade([0.05; 3], nostril.clone()),
        high((nostril * -0.004 + cloud(0.02, 10) * 0.0006) * size),
        plate(to(beak, [1.; 3], 0.25), Field::Edge(0.006 * size) * 0.22),
        shade([0.4, 0.36, 0.34], Field::Ao(0.05 * size).turned() * 0.6),
    ];
    if word == "gull" { b.push(plate(h("#c8301a"), kind(&[1.]) * x.clone().step(0.58, 0.64) * x.clone().step(0.86, 0.80) * 0.9)) }
    if word == "parrot" { b.push(plate(h("#1a1614"), kind(&[1.]))) }
    // ---- bare legs: wide plates down the front, small scales behind; pads under the toes
    let (x, round, front) = (told(0), told(1), told(2));
    let plates = wave(x.clone() * 1., 0.072);
    let gaps = plates.clone().step(0.84, 0.99) * front.clone().step(0.45, 0.62);
    let net = n.of(Kind::Cracks, 0.014 * size, 11).step(0.30, 0.05) * front.clone().step(0.62, 0.42);
    let l = vec![
        base(leg, 0.52),
        ramp(cloud(0.04, 12), &[dark(leg, 0.7), leg, to(leg, [1.; 3], 0.16)], num(0.8)),
        shade([0.38, 0.34, 0.32], gaps.clone().max(net.clone()) * 0.85),
        plate(to(leg, [1.; 3], 0.30), Field::Edge(0.004 * size) * 0.25 + plates.clone().step(0.35, 0.05) * front.clone().step(0.5, 0.8) * 0.18),
        high((gaps.max(net) * -0.0022 + n.of(Kind::Spots, 0.010 * size, 13) * 0.0008) * size),
        shade([0.45, 0.42, 0.40], Field::Ao(0.05 * size).turned() * 0.65),
        shade([0.80, 0.78, 0.76], round.step(0.9, 1.0) * 0.1),
    ];
    let claw = vec![base(h("#141112"), 0.24), ramp(told(0), &[h("#2c2522"), h("#120f10"), h("#1d1614")], num(1.)), high(cloud(0.02, 14) * (0.0004 * size))];
    let look = told(0);
    let e = vec![
        base(dark(eye, 0.35), 0.04),
        ramp(look.clone().step(0.55, 0.95), &[dark(eye, 0.45), eye, to(eye, [1.; 3], 0.15)], look.clone().step(0.50, 0.58)),
        shade([0.5; 3], n.of(Kind::Ridge, 0.006 * size, 15) * 0.5),
        plate([0.008; 3], look.step(0.855, 0.885)),
    ];
    vec![("Plumage", p), ("Feather", f), ("Beak", b), ("Leg", l), ("Claw", claw), ("Eye", e)]
}

/// Scales in rows, dark over and pale under so that it is hard to see from both.
fn fish(r: &LifeRecipe, k: &Looks) -> Coats {
    use super::fish::{told::*, ROUND as COLS, ROWS};
    let size = r.size;
    let n = Grain(k.seed);
    let named = |c: [&str; 8]| c.map(h);
    let word = match &k.coat { Some(Ok(w)) => w.as_str(), None => r.kind().coats[0], _ => "" };
    // Back, flank, belly, dark, mark, fin, the fin's rays, eye.
    let [back, flank, belly, ink, mark, fin, ray, eye] = coat(k, r.kind().coats[0], |w| match w {
        "koi" => named(["#efe6da", "#f6efe6", "#fbf6ef", "#15110f", "#d8480f", "#f2e6d8", "#d9c4ae", "#c9b48a"]),
        "trout" => named(["#4a4a2a", "#a08c56", "#e6dcc2", "#17150d", "#b8402c", "#8a7442", "#5e4a28", "#c9a04a"]),
        "reef" => named(["#0e3fa8", "#1557c9", "#1a63d6", "#070a18", "#f2c410", "#f0c20c", "#b98a08", "#0a0a10"]),
        "deep" => named(["#0c0e16", "#1a1d2a", "#23202c", "#050508", "#6fd8e8", "#1d1a24", "#0c0b11", "#9ad8c8"]),
        _ => named(["#3c3517", "#9a7b33", "#d8c08a", "#1d190b", "#b5651f", "#7d5a28", "#4a3414", "#c4953a"]),
    }, |c| [dark(c, 0.42), c, to(c, h("#f2ead6"), 0.7), dark(c, 0.15), dark(c, 0.55), dark(c, 0.8), dark(c, 0.45), h("#c9a04a")]);
    let eye = k.eyes.unwrap_or(eye);
    let rough = k.rough.unwrap_or(0.26);
    let cloud = |s: f64, i: u32| n.of(Kind::Fbm, s * size, i);
    let (along, round, on) = (told(ALONG), told(ROUND), told(SCALED));
    let (u, v) = (round.clone() * COLS as f64, told(ROW) * ROWS as f64);
    let tile = |is| scales(u.clone(), v.clone(), is);
    let (far, side, own) = (tile(shingle::Is::Along), tile(shingle::Is::Side), tile(shingle::Is::Own));
    let soft = (cloud(0.10, 1) - num(0.5)) * 0.14 + (own.clone() - num(0.5)) * 0.05 * 1.;
    let down = round.clone() + soft.clone();
    let mut s = vec![
        Layer { metal: Some(num(0.)), ..base(flank, rough) },
        ramp(down.clone(), &[back, back, to(back, flank, 0.6), flank, to(flank, belly, 0.45), belly, belly], num(1.)),
    ];
    match word {
        "koi" => {
            // Large clear patches over its back, and small black ones.
            let patch = n.warped(Kind::Smooth, 0.34 * size, 0.6, 2).step(0.52, 0.56) * down.clone().step(0.62, 0.52);
            s.push(plate(mark, patch));
            s.push(plate(ink, n.warped(Kind::Smooth, 0.20 * size, 0.8, 3).step(0.66, 0.69) * down.clone().step(0.55, 0.45)));
        }
        "trout" => {
            s.push(plate(to(mark, flank, 0.35), down.clone().step(0.30, 0.42) * down.clone().step(0.62, 0.50) * 0.55));
            let spot = n.of(Kind::Spots, 0.030 * size, 4).step(0.08, 0.26);
            s.push(plate(ink, spot * down.clone().step(0.62, 0.42) * 0.92));
            let red = n.of(Kind::Spots, 0.055 * size, 5).step(0.20, 0.36) * down.clone().step(0.30, 0.38) * down.clone().step(0.66, 0.58);
            s.push(plate(mark, red));
        }
        "reef" => {
            let bow = round.clone() + (along.clone() - num(0.45)).pow(2.) * -1.1 + (cloud(0.2, 6) - num(0.5)) * 0.04;
            s.push(plate(ink, bow.step(0.36, 0.30) * along.clone().step(0.10, 0.20) * along.clone().step(0.84, 0.74)));
            s.push(plate(mark, (along.clone() + (round.clone() - num(0.5)).pow(2.) * -0.25).step(0.775, 0.79)));
        }
        "deep" => s.push(Layer { glow: Some(Paint::One(mark)), mask: Some(n.of(Kind::Spots, 0.075 * size, 7).step(0.30, 0.5) * round.clone().step(0.60, 0.66) * round.clone().step(0.80, 0.74)), ..Default::default() }),
        _ => s.push(plate(ink, cloud(0.10, 8).step(0.58, 0.74) * down.clone().step(0.55, 0.25) * 0.5)),
    }
    // Each scale: dark where it comes from under the last, a bright free edge, its own shade, rings on it.
    let rim = far.clone().step(0.80, 0.93);
    s.push(shade([0.42, 0.40, 0.38], on.clone() * far.clone().step(0.62, 0.38) * match word { "koi" => 0.22, "reef" => 0.45, _ => 0.70 }));
    s.push(shade([0.72; 3], on.clone() * own.clone().step(0.5, 0.) * 0.40));
    s.push(plate(to(flank, [1.; 3], 0.30), on.clone() * rim.clone() * side.clone().step(1., 0.4) * down.clone().step(0.1, 0.4) * match word { "koi" => 0.25, "reef" => 0.14, _ => 0.42 }));
    s.push(shade([0.55; 3], on.clone() * wave(far.clone(), 0.13).step(0.6, 1.) * 0.18));
    // The line along its side that feels the water.
    let feel = on.clone() * ((round.clone() - num(0.455) + (along.clone() - num(0.55)).pow(2.) * 0.18).curve(&[[-0.030, 0.], [0., 1.], [0.030, 0.]]));
    s.push(shade([0.30, 0.28, 0.26], feel * side.clone().step(0.50, 0.15) * far.clone().step(0.45, 0.75) * 0.75));
    // The head has no scales: plates, pores and a mottle.
    let bare = on.clone().turned();
    s.push(shade([0.60, 0.56, 0.52], bare.clone() * cloud(0.045, 9).step(0.45, 0.70) * if word == "koi" { 0.15 } else { 0.7 }));
    s.push(plate(to(belly, flank, 0.35), kind(&[4.]) * 0.55));
    s.push(shade([0.42, 0.37, 0.35], Field::Ao(0.05 * size).turned() * 0.80));
    s.push(high((on.clone() * (far.clone() * 0.0052 - rim * 0.0016 - side.step(0.75, 1.) * 0.0014) + bare.clone() * (cloud(0.02, 10) * 0.0016 - n.of(Kind::Spots, 0.009 * size, 11) * 0.0004)) * size));
    s.push(Layer { rough: Some(num(rough) + (cloud(0.05, 12) - num(0.5)) * 0.22 + on.clone().turned() * 0.08 + far.step(0.5, 0.3) * 0.2), metal: Some(on * down.step(0.15, 0.45) * if matches!(word, "koi" | "reef") { 0.10 } else { 0.38 }), ..Default::default() });
    // ---- fins: rays with joints, a thin web that is lighter toward its edge
    let (out, rays) = (told(ALONG), told(3));
    let rod = wave(rays.clone(), 1. / 32.).step(0.62, 0.86);
    let split = wave(rays, 1. / 64.).step(0.62, 0.86) * out.clone().step(0.42, 0.6);
    let rod = rod.max(split);
    let mut f = vec![
        base(fin, 0.36),
        ramp(out.clone() + (cloud(0.07, 13) - num(0.5)) * 0.2, &[to(flank, fin, 0.5), fin, to(fin, belly, 0.25)], num(0.9)),
        plate(ray, rod.clone() * 0.72),
        shade([0.55; 3], rod.clone() * wave(out.clone(), 0.045).step(0.75, 1.) * out.clone().step(0.2, 0.4) * 0.6),
        plate(ink, out.clone().step(0.86, 1.0) * match word { "koi" => 0., "reef" => 0.2, _ => 0.45 }),
        high((rod * 0.0022 + cloud(0.01, 14) * 0.0005) * size),
        shade([0.5, 0.46, 0.44], Field::Ao(0.05 * size).turned() * 0.5),
    ];
    if word == "trout" { f.push(plate(ink, n.of(Kind::Spots, 0.040 * size, 15).step(0.25, 0.42) * out.step(0.95, 0.7) * 0.85)) }
    if word == "reef" { f.push(plate(back, kind(&[2.]) * 0.9)); f.push(plate(ink, kind(&[2.]) * told(ALONG).step(0.80, 0.95))) }
    if word == "koi" { f.push(plate(mark, kind(&[2.]) * told(ALONG).step(0.40, 0.15) * 0.45)) }
    let mouth = vec![base(h("#8a4a42"), 0.22), ramp(cloud(0.04, 16), &[h("#5e2a28"), h("#94544a"), h("#b57a6c")], num(1.)), shade([0.25, 0.16, 0.15], Field::Ao(0.06 * size).turned() * 0.9)];
    let look = told(0);
    let e = vec![
        base(to(eye, [0.02; 3], 0.55), 0.03),
        ramp(look.clone().step(0.45, 0.80), &[dark(eye, 0.55), eye, to(eye, [1.; 3], 0.35)], look.clone().step(0.30, 0.45)),
        shade([0.45; 3], n.of(Kind::Fbm, 0.008 * size, 17).step(0.4, 0.7) * 0.5),
        plate([0.006; 3], look.step(0.795, 0.83)),
    ];
    vec![("Scales", s), ("Fin", f), ("Mouth", mouth), ("Eye", e)]
}

/// Old bone: pale where hands and weather wore it, brown where earth lay, pitted at the ends, cracked along.
fn skeleton(r: &LifeRecipe, k: &Looks) -> Coats {
    let size = r.size / 1.8;
    let n = Grain(k.seed);
    let named = |c: [&str; 6]| c.map(h);
    let word = match &k.coat { Some(Ok(w)) => w.as_str(), None => r.kind().coats[0], _ => "" };
    let [bone, earth, worn, crack, gristle, tooth] = coat(k, r.kind().coats[0], |w| match w {
        "clean" => named(["#ddd0b4", "#b69a6c", "#f0e8d6", "#6d5434", "#c9bfa6", "#efe6d2"]),
        "mossy" => named(["#a99a76", "#5b4a2c", "#cdc2a0", "#2a2314", "#6a6040", "#b9a878"]),
        "burnt" => named(["#3a322c", "#14110f", "#8d857b", "#0a0807", "#1d1815", "#6b5f52"]),
        _ => named(["#bfa77c", "#6b4e2b", "#ddcda8", "#352414", "#a08860", "#cdb888"]),
    }, |c| [c, dark(c, 0.45), to(c, [1.; 3], 0.4), dark(c, 0.18), dark(c, 0.6), to(c, [1.; 3], 0.3)]);
    let rough = k.rough.unwrap_or(0.58);
    let cloud = |s: f64, i: u32| n.of(Kind::Fbm, s * size, i);
    let (ends, own, deep) = (told(1).turned(), told(3), told(4));
    let teeth = kind(&[3.]);
    let not_tooth = teeth.clone().turned();
    let pits = n.of(Kind::Spots, 0.0052 * size, 1).step(0.35, 0.75) * (ends.clone().step(0.55, 0.95) + cloud(0.05, 2).step(0.58, 0.72) * 0.7).most(1.);
    let cracks = n.warped(Kind::Cracks, 0.055 * size, 0.55, 3).step(0.020, 0.004) * cloud(0.16, 4).step(0.60, 0.68);
    let b = vec![
        base(bone, rough),
        ramp(cloud(0.11, 5), &[to(bone, earth, 0.65), bone, bone, to(bone, worn, 0.7)], num(0.9)),
        ramp(cloud(0.018, 6), &[to(bone, earth, 0.5), bone, worn], num(0.35)),
        shade([0.80, 0.76, 0.70], kind(&[0.]) * own.clone().step(0.6, 0.) * 0.6),
        plate(earth, cloud(0.07, 7).step(0.54, 0.72) * match word { "clean" => 0.18, "mossy" | "burnt" => 0.70, _ => 0.52 }),
        // Ends are browner than shafts, for they are open to what they lie in.
        plate(earth, kind(&[0.]) * ends.clone().step(0.50, 1.0) * match word { "clean" => 0.20, _ => 0.42 }),
        plate(tooth, teeth.clone()),
        plate(earth, teeth.clone() * told(0).step(0.62, 0.95) * 0.65),
        shade([0.75, 0.68, 0.58], teeth.clone() * own.clone() * 0.7),
        plate(worn, not_tooth.clone() * Field::Edge(0.006 * size) * 0.40),
        plate(crack, cracks.clone() * not_tooth.clone() * 0.80),
        shade([0.45, 0.38, 0.30], pits.clone() * not_tooth.clone() * 0.65),
        shade([0.34, 0.27, 0.20], Field::Ao(0.030 * size).turned() * if word == "clean" { 0.62 } else { 0.85 }),
        shade([0.12, 0.09, 0.07], deep * 0.90),
        high((pits * -0.0010 + cracks * -0.0010 + cloud(0.030, 8) * 0.0016 + n.of(Kind::Fbm, 0.004 * size, 9) * 0.0004) * not_tooth * size),
        Layer { rough: Some(num(rough) + (cloud(0.04, 10) - num(0.5)) * 0.30 - teeth * 0.30), ..Default::default() },
    ];
    let mut b = b;
    if word == "mossy" {
        let lie = (told(2) + (cloud(0.05, 11) - num(0.5)) * 1.2).step(0.55, 0.85) + Field::Ao(0.05 * size).turned().step(0.35, 0.8) * 0.6;
        let moss = lie.most(1.) * cloud(0.09, 12).step(0.42, 0.56);
        b.push(ramp(n.of(Kind::Fbm, 0.008 * size, 13), &[h("#26330f"), h("#4c6120"), h("#7d8f3a")], moss.clone()));
        b.push(high((moss * (n.of(Kind::Cells, 0.006 * size, 14) * 0.0016 + num(0.0012))) * size));
    }
    let g = vec![
        base(gristle, 0.70),
        ramp(cloud(0.03, 15), &[to(gristle, earth, 0.7), gristle, to(gristle, bone, 0.45)], num(0.9)),
        shade([0.45, 0.38, 0.30], n.of(Kind::Ridge, 0.010 * size, 16) * 0.45),
        shade([0.36, 0.28, 0.21], Field::Ao(0.03 * size).turned() * 0.85),
        high(n.of(Kind::Ridge, 0.008 * size, 17) * (0.0008 * size)),
    ];
    vec![("Bone", b), ("Gristle", g)]
}

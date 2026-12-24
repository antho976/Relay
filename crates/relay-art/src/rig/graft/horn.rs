//! What grows out of a skin and is hard: a horn, a spike, a claw, a tusk; one, or a row of them
//! from one place to another, or one on each finger or toe. The skin rises to meet it.

use super::soup::Point;
use super::{ease, round, Site};
use crate::hide::marks::chance;
use crate::recipe::BoneRecipe;
use crate::rig::human::head::Face;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Horn {
    /// One of [`KINDS`].
    pub kind: String,
    pub long: f64,
    pub thick: f64,
    /// Degrees it curves from its root to its tip.
    pub bend: f64,
    /// Which way it curves and leans, degrees round the place from up, clockwise.
    pub turn: f64,
    /// How far over it leans at its root, degrees from straight out.
    pub lean: f64,
    /// The end of a row and how many stand in it.
    pub to: Option<String>,
    pub many: u32,
    pub uneven: f64,
    pub mat: String,
}

/// Kinds: long, thick and bend as they are when nobody says, the first two on a man of 1.8 m, and how it leans.
/// What a crust grows has its own: `spur`, wide at its root.
pub const KINDS: [(&str, f64, f64, f64, f64); 5] = [("horn", 0.24, 0.050, 75., 25.), ("spike", 0.07, 0.022, 14., 20.), ("claw", 0.032, 0.0105, 62., 0.), ("tusk", 0.13, 0.030, 55., 40.), ("thorn", 0.028, 0.014, 35., 15.)];

pub fn kind(n: &str) -> Option<&'static (&'static str, f64, f64, f64, f64)> {
    KINDS.iter().find(|k| k.0 == n)
}

/// Where each stands, and its way out.
/// Where on a head horns grow, by a word: centimetres of the head over its eyes, degrees from the front, and how far up they look.
const HEAD: [(&str, f32, f32, f32); 3] = [("brow", 4.6, 30., 0.35), ("temples", 4.4, 66., 0.25), ("crown", 6.0, 64., 0.95)];

/// Whether a word is one of those places.
pub fn on_head(at: &str) -> bool {
    HEAD.iter().any(|w| w.0 == at)
}

pub fn rows(h: &Horn, at: &str, bones: &[BoneRecipe], tree: &Bvh, face: Option<&Face>, put: &mut dyn FnMut(V3, V3)) -> Result<(), String> {
    let point = |s: &str| super::super::mount::point(bones, tree, s);
    if at == "hands" || at == "feet" {
        return tips(at, bones, tree, put);
    }
    if let Some((_, high, round, up)) = HEAD.iter().find(|w| w.0 == at) {
        let f = face.ok_or_else(|| format!("at={at:?}: this body has no head to have that on"))?;
        let from = [0., f.eye[1] + 0.62 * (f.ear[1] - f.eye[1]), f.eye[2] + high * f.cm];
        let (s, c) = round.to_radians().sin_cos();
        let way = unit([s, -c, *up]);
        let hit = tree.ray(from, way, 30. * f.cm).ok_or_else(|| format!("at={at:?}: there is no skin there"))?;
        put(add(from, mul(way, hit.t)), way);
        return Ok(());
    }
    let first = point(at)?;
    let Some(to) = &h.to else { put(first.0, first.1); return Ok(()) };
    let last = point(to)?;
    let n = h.many.max(2);
    // Over the skin between them: what is nearest to the straight line, seen from outside.
    for k in 0..n {
        let t = k as f32 / (n - 1) as f32;
        let way = unit(lerp(first.1, last.1, t));
        let high = len(sub(last.0, first.0));
        let from = add(lerp(first.0, last.0, t), mul(way, 0.5 * high));
        let at = if k == 0 { first.0 } else if k == n - 1 { last.0 } else { tree.ray(from, mul(way, -1.), high * 1.5).map_or(lerp(first.0, last.0, t), |h| add(from, mul(way, -h.t))) };
        put(at, way);
    }
    Ok(())
}

/// The ends of the left side's fingers or toes.
fn tips(at: &str, bones: &[BoneRecipe], tree: &Bvh, put: &mut dyn FnMut(V3, V3)) -> Result<(), String> {
    let spot = |n: &str| bones.iter().find(|b| b.name == n).and_then(|b| match b.at { crate::recipe::Spot::At(p) => Some(p.map(|x| x as f32)), _ => None });
    let mut any = false;
    if at == "hands" {
        for f in ["thumb", "index", "middle", "ring", "pinky"] {
            let (Some(a), Some(b)) = (spot(&format!("{f}_02_l")), spot(&format!("{f}_03_l"))) else { continue };
            let way = unit(sub(b, a));
            if let Some(h) = tree.ray(b, way, 0.2) { put(add(b, mul(way, h.t)), way); any = true }
        }
    } else if let (Some(a), Some(b)) = (spot("foot_l"), spot("ball_l")) {
        // Five across the front of the foot, each at the farthest skin there.
        let ahead = unit([b[0] - a[0], b[1] - a[1], 0.]);
        let side = unit(cross(ahead, [0., 0., 1.]));
        let low = b[2] * 0.75;
        let wide = |s: f32| tree.ray([b[0], b[1], low], mul(side, s), 0.3).map_or(0.03, |h| h.t);
        let (l, r) = (wide(-1.), wide(1.));
        for k in 0..5 {
            let x = -l + (l + r) * (k as f32 + 0.5) / 5.;
            let from = add(add([b[0], b[1], low], mul(side, x * 0.92)), mul(ahead, 0.4));
            if let Some(h) = tree.ray(from, mul(ahead, -1.), 0.6) { put(add(from, mul(ahead, -h.t)), ahead); any = true }
        }
    }
    if any { Ok(()) } else { Err(format!("at={at:?} needs the bones a human() body has there; say each place, \"index_03_l:.9@0\"")) }
}

pub fn grow(site: &mut Site, h: &Horn, mirrored: bool) -> Result<Vec<String>, String> {
    let c = |k: u32| chance(site.seed, 300 + k);
    let un = h.uneven as f32;
    let long = h.long as f32 * (1. - 0.45 * un * c(0));
    let r = h.thick as f32 / 2. * (1. - 0.3 * un * c(1));
    let f = site.frame;
    let turn = (h.turn as f32 * if mirrored { -1. } else { 1. } + 40. * un * (c(2) - 0.5)).to_radians();
    let over = add(mul(f.y, turn.cos()), mul(f.x, turn.sin()));
    let (ls, lc) = (h.lean as f32 + 16. * un * (c(3) - 0.5)).to_radians().sin_cos();
    let first = add(mul(f.z, lc), mul(over, ls));
    let toward = sub(mul(over, lc), mul(f.z, ls));
    let bend = (h.bend as f32).to_radians() * (1. + 0.3 * un * (c(4) - 0.5));
    let side = unit(cross(first, toward));
    // ---- the skin rises to it all round, in a rim, and lies in small folds before that
    let cell = r * if site.fine { 0.16 } else { 0.55 };
    let root = f.at;
    // (A crust has made the skin as fine as that already.)
    if h.kind != "spur" { site.s.finer(&|p| { let d = len(sub(p, root)); if d > r * 9. { f32::MAX } else { cell + 0.45 * (d - r * 2.2).max(0.) } }) }
    let seed = site.seed;
    // How far off it is still felt, in widths of it: a thick one on a head must not swell the face.
    let foot = (2.6f32).min(0.045 * site.size / r).max(0.9);
    for (v, p) in site.s.p.iter_mut().enumerate() {
        let d = sub(p.at, root);
        let far = len(d);
        if far > r * 3.6 || dot(p.up, f.z) < -0.1 { continue }
        let t = dot(d, f.y).atan2(dot(d, f.x)) / TAU;
        let q = far / r;
        let rim = (1. - ((q - 1.15) / 0.75).powi(2)).max(0.) * 0.34 * (1. + 0.45 * round(seed, 5, 6., t));
        let foot = 0.30 * (1. - ease((q - 0.8) / foot));
        if h.kind == "spur" {
            // Bone out of bone: the plate itself runs up into it.
            let up = 1.25 * (1. - q / 3.6).powi(3) * (1. + 0.16 * round(seed, 5, 7., t));
            p.at = add(p.at, mul(unit(lerp(p.up, first, 0.6)), r * up));
            site.s.touched[v] = true;
            continue;
        }
        let fold = 0.07 * round(seed, 6, 11., t) * (1. - ease((q - 1.4) / (foot * 0.77))) * ease((q - 0.9) / 0.5);
        p.at = add(p.at, mul(p.up, r.min(0.022 * site.size) * (rim + foot + fold)));
        site.s.touched[v] = true;
    }
    // ---- its own shape along a bent way
    let claw = matches!(h.kind.as_str(), "claw" | "thorn");
    let (rings, sides) = match (site.fine, h.kind.as_str()) { (true, _) => if h.kind == "horn" { ((long / r * 20.).clamp(40., 420.) as usize, 48) } else { ((long / r * 9.).clamp(30., 160.) as usize, 32) }, (_, "horn" | "tusk") => (((bend / 0.22).max(long / r * 0.7)).clamp(8., 34.) as usize, 12), _ => (6, 8) };
    let steps = 96;
    let whole = long + r * 0.9;
    let mut path = Vec::with_capacity(steps + 1);
    let mut at = sub(root, mul(first, r * 0.9));
    for k in 0..=steps {
        let (sn, cs) = (bend * (k as f32 / steps as f32).powf(1.1)).sin_cos();
        let d = add(mul(first, cs), mul(toward, sn));
        path.push((at, d));
        at = add(at, mul(d, whole / steps as f32));
    }
    let on = |s: f32| { let x = s * steps as f32; let i = (x as usize).min(steps - 1); let k = x - i as f32; (lerp(path[i].0, path[i + 1].0, k), unit(lerp(path[i].1, path[i + 1].1, k))) };
    let hold = site.held(root);
    let waves = (long / (r * 0.62)).clamp(5., 34.);
    let shape: Vec<Vec<Point>> = (0..rings).map(|k| {
        let s = (k as f32 / rings as f32).powf(0.92);
        let (p, d) = on(s);
        let front = unit(cross(side, d));
        let thin = match h.kind.as_str() { "horn" => (1. - s.powf(1.25)).max(0.).powf(0.85), "tusk" => (1. - s.powf(2.)).max(0.).powf(0.7), "spur" => (1. - s).max(0.) * (0.50 + 0.95 * (-s * 8.).exp()), _ => (1. - s.powf(1.3)).max(0.) } * 0.985 + 0.015;
        (0..sides).map(|j| {
            let t = j as f32 / sides as f32;
            let (sn, cs) = (t * TAU).sin_cos();
            let mut r1 = r * thin * (1. + 0.04 * round(seed, 9, 3., t));
            // Growth rings, close together at the root, worn away toward the tip; flutes along it.
            if site.fine && h.kind == "horn" {
                let x = (s.powf(0.85) * waves + 0.16 * round(seed, 10, 1.4, t)).fract();
                let own = 0.7 + 0.6 * c(40 + (s.powf(0.85) * waves) as u32);
                r1 *= 1. + 0.10 * own * ((x * PI).sin().powf(0.45) - 0.75) * (1. - ease((s - 0.45) / 0.4)) + 0.018 * round(seed, 11, 19., t);
            } else if site.fine && h.kind == "spur" {
                // Ridges that run up it, broken, and lumps.
                r1 *= 1. + (0.10 * round(seed, 11, 9., t) + 0.05 * round(seed, 12, 21., t) + 0.07 * round(seed, 13, 3., s * 1.7 + t)) * (1. - 0.7 * s);
            } else if site.fine { r1 *= 1. + 0.02 * round(seed, 11, 15., t) * (1. - s) }
            let (x, y) = if claw { (0.70, if sn > 0. { 0.80 } else { 1.12 }) } else { (1., 0.92) };
            Point { at: add(p, add(mul(side, cs * r1 * x), mul(front, sn * r1 * y))), up: [0.; 3], mark: [s, t], ..hold.clone() }
        }).collect()
    }).collect();
    let mat = (site.mats)(&h.mat);
    let tip = Point { at: on(1.).0, up: [0.; 3], mark: [1., 0.], ..hold.clone() };
    let part = site.part;
    site.tube(shape, mat, part, Some(tip));
    Ok(vec![h.mat.clone()])
}

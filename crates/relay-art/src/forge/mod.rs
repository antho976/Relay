//! Hard things made as they are made: sheet metal, blades, helmets, and what joins one part to another
//! (docs/ART.md, "Hard things").

pub mod arms;
pub mod blade;
pub mod carry;
pub mod charm;
pub mod fasten;
pub mod fit;
pub mod gauge;
pub mod hat;
pub mod gun;
pub mod gun_act;
pub mod gun_bench;
pub mod gun_fit;
pub mod gun_long;
pub mod gun_mark;
pub mod gun_mix;
pub mod gun_mix_told;
pub mod gun_mix_trim;
pub mod gun_paint;
pub mod gun_parts;
pub mod gun_short;
pub mod gun_told;
pub mod helm;
pub mod horned;
pub mod join;
pub mod loft;
pub mod loose;
pub mod sheet;
pub mod told;

use crate::recipe::{Shape, Solid};
use relay_mesh::Mesh;
use serde::Serialize;

/// Something of several stuffs.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Thing {
    Sword(Box<blade::Sword>),
    Scabbard(Box<blade::Scabbard>),
    Fitting(fit::Fitting),
    Gauge(gauge::Gauge),
    Carry(carry::Carry),
    Blade(Box<horned::Blade>),
    Cluster(horned::Cluster),
    Wing(horned::Wing),
    Charm(charm::Charm),
    Gun(Box<gun::Gun>),
    Arm(Box<arms::Arm>),
    Robot(Box<crate::mech::Piece>),
}

/// The part of it that is of one stuff.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Forged {
    pub what: Thing,
    pub part: u8,
}

impl Thing {
    fn skins(&self) -> Vec<(&'static str, loft::Skin)> {
        const SWORD: [&str; 5] = ["Blade", "Steel", "Grip", "Wire", "Brass"];
        match self {
            Thing::Gun(_) => Vec::new(),
            Thing::Fitting(f) => ["Iron", "Brass"].into_iter().zip(f.parts()).collect(),
            Thing::Blade(b) => horned::MATS.iter().copied().zip(b.parts()).collect(),
            Thing::Wing(w) => horned::MATS.iter().copied().zip(w.parts()).collect(),
            Thing::Cluster(c) => horned::MATS.iter().copied().zip(c.parts()).collect(),
            Thing::Carry(c) => c.mats().iter().copied().zip(c.parts()).collect(),
            Thing::Charm(c) => c.mats().iter().copied().zip(c.parts()).collect(),
            Thing::Gauge(g) => g.mats().iter().copied().zip(g.parts()).collect(),
            Thing::Arm(_) => Vec::new(),
            Thing::Robot(_) => Vec::new(),
            Thing::Sword(s) => SWORD.into_iter().zip(s.parts()).collect(),
            Thing::Scabbard(s) => {
                let mut all: Vec<(&'static str, loft::Skin)> = Vec::new();
                for (n, k) in ["Scabbard", "Brass", "Strap", "Thread"].into_iter().chain(SWORD).zip(s.parts()) {
                    // One stuff, one part.
                    match all.iter_mut().find(|a| a.0 == n) { Some(a) => a.1.add(&k, |p| p), None => all.push((n, k)) }
                }
                all
            }
        }
    }

    /// Its stuffs, those there is anything of, each by its number.
    pub fn mats(&self) -> Vec<(u8, &'static str)> {
        if let Thing::Gun(g) = self {
            let of = g.stuffs();
            return gun::MATS.iter().enumerate().filter(|(_, m)| of.iter().any(|o| o.1 == **m)).map(|(i, m)| (i as u8, *m)).collect();
        }
        if let Thing::Arm(a) = self { return a.mats() }
        if let Thing::Robot(p) = self { return vec![(0, p.stuff())] }
        let wire = |s: &blade::Sword| s.wrap == "wire";
        let all: &[&'static str] = match self { Thing::Robot(_) => &[], Thing::Arm(_) => &[], Thing::Gun(_) => &[], Thing::Fitting(_) => &["Iron", "Brass"], Thing::Blade(_) | Thing::Wing(_) => &horned::MATS[..1], Thing::Cluster(c) => c.mats(), Thing::Charm(c) => c.mats(), Thing::Gauge(g) => g.mats(), Thing::Carry(c) => c.mats(), Thing::Sword(_) => &["Blade", "Steel", "Grip", "Wire", "Brass"], Thing::Scabbard(_) => &["Scabbard", "Brass", "Strap", "Thread", "Blade", "Steel", "Grip", "Wire"] };
        let there = |n: &str| match self {
            Thing::Fitting(_) | Thing::Gauge(_) | Thing::Carry(_) | Thing::Blade(_) | Thing::Wing(_) | Thing::Cluster(_) | Thing::Charm(_) | Thing::Gun(_) | Thing::Arm(_) | Thing::Robot(_) => true,
            Thing::Sword(s) => n != "Wire" || wire(s),
            Thing::Scabbard(c) => match n { "Strap" => c.hang != "none", "Thread" => c.hang == "hanger", "Blade" | "Steel" | "Grip" => c.holds, "Wire" => c.holds && wire(&c.sword), _ => true },
        };
        all.iter().enumerate().filter(|(_, n)| there(n)).map(|(i, n)| (i as u8, *n)).collect()
    }

    /// What it is called where it hangs from a belt; none if it does not.
    pub fn hangs(&self) -> Option<&'static str> { match self { Thing::Scabbard(c) if c.hang != "none" => Some("scabbard"), Thing::Carry(c) => Some(c.hangs()), Thing::Charm(c) => charm::KINDS.iter().copied().find(|k| *k == c.kind), _ => None } }
}

pub fn make(f: &Forged) -> Result<Mesh, String> {
    if let Thing::Gun(g) = &f.what { return gun::make(g, gun::MATS.get(f.part as usize).ok_or("no such part")?) }
    if let Thing::Arm(a) = &f.what { return a.mesh(f.part) }
    if let Thing::Robot(p) = &f.what { return crate::mech::make(p) }
    let m = f.what.skins().into_iter().nth(f.part as usize).ok_or("no such part")?.1;
    if m.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    Ok(m.mesh())
}

/// What a shape is a part of, when it is one of these.
pub fn of(s: &Shape) -> Option<&Thing> { forged(s).map(|f| &f.what) }

fn forged(s: &Shape) -> Option<&Forged> {
    let Shape::Solid(s) = s else { return None };
    match &**s {
        Solid::Model(o) => match &**o { crate::model::Op::Forged(f) => Some(f), _ => None },
        Solid::Moved { of, .. } => forged(of),
        _ => None,
    }
}

/// How bright a lamp on it is, where that is not as bright as such a stuff is: one on a gun put together of parts lights what
/// is beside it, and leaves no stain on the metal of the other parts.
pub fn power(s: &Shape, like: &str) -> Option<f64> { (like == "neon" && matches!(forged(s), Some(Forged { what: Thing::Gun(g), .. }) if g.mix.is_some())).then_some(2.4) }

/// What a part of one is like when its recipe says nothing of its stuff.
pub fn like(s: &Shape) -> Option<&'static str> {
    if let Shape::Solid(b) = s { if let Solid::Model(o) = &**b { if let crate::model::Op::Hat(h) = &**o { return match &h.with { Some((w, _)) => like(w), None => (h.part == 3).then_some("gem") } } } }
    let f = forged(s)?;
    if let Thing::Gun(g) = &f.what { return Some(gun::like(g, gun::MATS.get(f.part as usize)?)) }
    if matches!(f.what, Thing::Arm(_)) { return arms::MATS.get(f.part as usize).map(|m| arms::like(m.0)) }
    if let Thing::Robot(p) = &f.what { return Some(crate::mech::paint::plain(p.stuff())) }
    Some(match f.what.mats().iter().find(|m| m.0 == f.part)?.1 { "Blade" | "Steel" => "steel", "Iron" => "iron", "Brass" | "Wire" => "brass", "Thread" => "linen", "Case" | "Knob" => "bakelite", "Face" | "White" => "enamel", "Ink" | "Needle" => "ink", "Glass" => "glass", "Wood" => "wood", "Metal" => "bronze", "Gem" => "gem", "Bead" => "lacquer", "Feather" => "feather", _ => "leather" })
}

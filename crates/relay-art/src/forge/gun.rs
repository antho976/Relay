//! Guns for games: `forge.gun(kind, ..)`. What one sees of them and how that moves; there is nothing inside.

use super::gun_bench::{into_model, Bench, Q};
use crate::shapes::shape_mesh;
use rayon::prelude::*;
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::Arc;

pub const KINDS: &[&str] = &["pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock", "scifi"];
pub const LENGTHS: &[&str] = &["short", "usual", "long"];
pub const BARRELS: &[&str] = &["plain", "heavy", "fluted", "ribbed", "octagon"];
pub const STOCKS: &[&str] = &["none", "fixed", "skeleton", "wire", "classic"];
pub const GRIPS: &[&str] = &["polymer", "rubber", "wood", "ivory"];
pub const FINISHES: &[&str] = &["black", "blued", "steel", "tan", "olive", "white", "gold"];
pub const FITS: &[&str] = &["scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"];
/// What a word for how used it is comes to.
pub const WEARS: &[(&str, f64)] = &[("new", 0.06), ("used", 0.35), ("worn", 0.62), ("old", 0.9)];

/// The barrels, stocks and attachments a kind takes.
pub fn barrels(kind: &str) -> &'static [&'static str] { match kind { "pistol" => &["plain", "ribbed"], "flintlock" => &["plain", "octagon"], _ => BARRELS } }
pub fn stocks(kind: &str) -> &'static [&'static str] { if matches!(kind, "pistol" | "revolver" | "flintlock") { &["none"] } else { STOCKS } }
pub use super::gun_fit::takes as fits;

pub const DETAILS: &[&str] = &["low", "game", "high"];
/// All it can be made of.
pub const MATS: &[&str] = &["Steel", "Bright", "Polymer", "Wood", "Rubber", "Ivory", "Brass", "Glass", "Mark", "Dot", "Glow", "Dark", "Shell", "Strap", "Grip", "Barrel", "Gear"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Gun {
    pub kind: String,
    /// How much longer than usual its barrel is: 1.
    pub length: f64,
    pub barrel: String,
    pub stock: String,
    pub grip: String,
    pub fit: Vec<String>,
    pub detail: String,
    /// The one part of it that goes with this joint; all of it when left out.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub only: Option<String>,
    /// How it is painted, which its shape does not ask.
    #[serde(skip)]
    pub finish: String,
    #[serde(skip)]
    pub wear: f64,
    #[serde(skip)]
    pub seed: u32,
}

impl Gun {
    /// What the hand holds is of.
    pub fn hand(&self) -> &'static str { match self.grip.as_str() { "rubber" => "Rubber", "wood" => "Wood", "ivory" => "Ivory", _ => "Polymer" } }
    pub fn has(&self, what: &str) -> bool { self.fit.iter().any(|f| f == what) }

    /// What it is of, each with the joint it goes with, in the order all its kind have.
    pub fn stuffs(&self) -> Vec<(&'static str, &'static str)> {
        let b = self.bench().0;
        let mut out = Vec::new();
        for j in &b.joints {
            if self.only.as_ref().is_some_and(|o| o != j.name) { continue }
            for m in MATS { if b.pieces.iter().any(|p| p.bone == j.name && p.mat == *m) { out.push((j.name, *m)) } }
        }
        out
    }

    /// All of it on the bench, and what of it stands at the model's origin: where the hand closes on the grip.
    pub fn bench(&self) -> (Bench, Q) {
        let mut b = Bench::new(&self.detail);
        b.joint("gun", "", [0.; 3]);
        let m = match self.kind.as_str() {
            "revolver" => super::gun_short::revolver(self, &mut b),
            "flintlock" => super::gun_short::flintlock(self, &mut b),
            "rifle" => super::gun_long::rifle(self, &mut b),
            "shotgun" => super::gun_long::shotgun(self, &mut b),
            "smg" => super::gun_long::smg(self, &mut b),
            "sniper" => super::gun_long::sniper(self, &mut b),
            "scifi" => super::gun_long::scifi(self, &mut b),
            _ => super::gun_short::pistol(self, &mut b),
        };
        super::gun_fit::points(&m, &mut b);
        super::gun_fit::fit(self, &m, &mut b);
        // Where the hand closes on it is of its own, painted with something to hold by.
        for p in b.pieces.iter_mut().filter(|p| p.used >= 0.8 && p.mat == self.hand()) { p.mat = "Grip" }
        let from = m.hold;
        b.joints[0].at = from;
        (b, from)
    }
}

/// What of a gun is of this stuff, and goes with the joint it says.
pub fn make(g: &Gun, mat: &str) -> Result<Mesh, String> {
    let (b, from) = g.bench();
    let to = into_model(from);
    let mine: Vec<_> = b.pieces.iter().filter(|p| p.mat == mat && g.only.as_ref().is_none_or(|o| p.bone == o)).collect();
    if mine.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    let made = mine.par_iter().map(|p| {
        let mut m = shape_mesh(&p.shape, &Default::default()).map_err(|e| format!("a {} part of a {}: {e}", p.mat, g.kind))?.weld(1e-7).triangulate();
        m.transform(&to);
        // On every piece, since joined ones keep only what all have.
        let n = m.vertices();
        m.set_layer(super::loft::USED, Domain::Point, Data::F32(Arc::new(vec![p.used; n])));
        m.layers.retain(|l| l.name != "inner");
        Ok(m)
    }).collect::<Result<Vec<Mesh>, String>>()?;
    let mut m = crate::build::join(&made.iter().collect::<Vec<_>>());
    crate::shapes::lay_box_uv(&mut m, 1, 1., (0., 0.));
    Ok(m)
}


/// What each of its stuffs is like with no picture of its own.
pub fn like(g: &Gun, mat: &str) -> &'static str {
    match if mat == "Grip" { g.hand() } else { mat } { "Steel" | "Bright" | "Barrel" => "steel", "Wood" => "wood", "Rubber" | "Dark" | "Gear" => "ink", "Ivory" | "Mark" => "enamel", "Brass" => "brass", "Glass" => "glass", "Dot" => "ember", "Glow" => "neon", "Strap" => "linen", "Shell" => "leather", _ => "bakelite" }
}

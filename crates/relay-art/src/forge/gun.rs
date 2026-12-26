//! Guns for games: `forge.gun(kind, ..)`. What one sees of them and how that moves; there is nothing inside.

use super::gun_bench::{into_model, Bench, Q};
use crate::shapes::shape_mesh;
use rayon::prelude::*;
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::Arc;

pub const KINDS: &[&str] = &["pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock", "scifi", "western", "pump"];
/// What else a kind is called.
pub const CALLED: &[(&str, &str)] = &[("cowboy", "western"), ("sixshooter", "western"), ("six-shooter", "western"), ("single action", "western"), ("single-action", "western"), ("handgun", "pistol"), ("machine pistol", "smg"), ("musket pistol", "flintlock"), ("assault rifle", "rifle"), ("carbine", "rifle"), ("double barrel", "shotgun"), ("double-barrel", "shotgun"), ("side by side", "shotgun"), ("pump shotgun", "pump"), ("pump-action", "pump"), ("pump action", "pump"), ("pump-action shotgun", "pump"), ("pump action shotgun", "pump"), ("shotgun pump", "pump"), ("riot gun", "pump"), ("laser", "scifi"), ("blaster", "scifi")];
pub const LENGTHS: &[&str] = &["short", "usual", "long"];
pub const BARRELS: &[&str] = &["plain", "heavy", "fluted", "ribbed", "octagon"];
pub const STOCKS: &[&str] = &["none", "fixed", "skeleton", "wire", "classic"];
/// How a shotgun is loaded.
pub const ACTIONS: &[&str] = &["break", "pump"];
pub const GRIPS: &[&str] = &["polymer", "rubber", "wood", "ivory"];
pub const FINISHES: &[&str] = &["black", "blued", "steel", "tan", "olive", "white", "gold"];
pub const FITS: &[&str] = &["scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"];
/// What a word for how used it is comes to.
pub const WEARS: &[(&str, f64)] = &[("new", 0.06), ("used", 0.35), ("worn", 0.62), ("old", 0.9)];

/// The barrels, stocks and attachments a kind takes.
pub fn barrels(kind: &str) -> &'static [&'static str] { match kind { "pistol" => &["plain", "ribbed"], "flintlock" | "western" => &["plain", "octagon"], _ => BARRELS } }
pub fn stocks(kind: &str) -> &'static [&'static str] { if matches!(kind, "pistol" | "revolver" | "western" | "flintlock") { &["none"] } else { STOCKS } }
pub use super::gun_fit::takes as fits;

pub const DETAILS: &[&str] = &["low", "game", "high"];
/// All it can be made of.
pub const MATS: &[&str] = &["Steel", "Bright", "Polymer", "Wood", "Rubber", "Ivory", "Brass", "Glass", "Mark", "Dot", "Glow", "Dark", "Shell", "Strap", "Grip", "Barrel", "Gear", "Alloy"];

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
            "western" => super::gun_west::western(self, &mut b),
            "flintlock" => super::gun_short::flintlock(self, &mut b),
            "rifle" => super::gun_long::rifle(self, &mut b),
            "shotgun" => super::gun_long::shotgun(self, &mut b),
            "pump" => super::gun_pump::pump(self, &mut b),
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
        flat_out(&mut m);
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


/// Cuts leave a few triangles as thin as a hair, three points on one line. The one beside each
/// is turned with it, so both have an area, and no seam opens: the same points, the same outline.
fn flat_out(m: &mut Mesh) {
    let p = m.positions.clone();
    let of = |t: [u32; 3]| { let [a, b, c] = t.map(|v| p[v as usize].map(f64::from)); let (u, w) = ([0, 1, 2].map(|k| b[k] - a[k]), [0, 1, 2].map(|k| c[k] - a[k])); [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]] };
    let long = |v: [f64; 3]| (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
    let thin = |t: [u32; 3]| long(of(t)) < 2.2e-10;
    let mut t: Vec<[u32; 3]> = m.corner_verts.as_chunks::<3>().0.to_vec();
    if !t.iter().any(|&x| thin(x)) { return }
    for _ in 0..4 {
        let mut turned = false;
        for i in 0..t.len() {
            if !thin(t[i]) { continue }
            // Its longest side, and who else has it, the other way round.
            let side = |k: usize| long([0, 1, 2].map(|n| f64::from(p[t[i][k] as usize][n]) - f64::from(p[t[i][(k + 1) % 3] as usize][n])));
            let k = (0..3).max_by(|&a, &b| side(a).total_cmp(&side(b))).unwrap();
            let (a, b, mid) = (t[i][k], t[i][(k + 1) % 3], t[i][(k + 2) % 3]);
            let Some((j, far)) = t.iter().enumerate().find_map(|(j, x)| (0..3).find(|&n| x[n] == b && x[(n + 1) % 3] == a).map(|n| (j, x[(n + 2) % 3]))) else { continue };
            let (one, two, was) = ([mid, a, far], [b, mid, far], of(t[j]));
            let same = |n: [f64; 3]| n[0] * was[0] + n[1] * was[1] + n[2] * was[2] > 0.;
            // Not where two others share that line already.
            let there = t.iter().any(|x| (0..3).any(|n| { let e = (x[n], x[(n + 1) % 3]); e == (mid, far) || e == (far, mid) }));
            if there || thin(one) || thin(two) || !same(of(one)) || !same(of(two)) { continue }
            (t[i], t[j], turned) = (one, two, true);
        }
        if !turned { break }
    }
    m.corner_verts = Arc::new(t.concat());
}

/// What each of its stuffs is like with no picture of its own.
pub fn like(g: &Gun, mat: &str) -> &'static str {
    match if mat == "Grip" { g.hand() } else { mat } { "Steel" | "Bright" | "Barrel" | "Alloy" => "steel", "Wood" => "wood", "Rubber" | "Dark" | "Gear" => "ink", "Ivory" | "Mark" => "enamel", "Brass" => "brass", "Glass" => "optic", "Dot" => "ember", "Glow" => "neon", "Strap" => "linen", "Shell" => "leather", _ => "bakelite" }
}

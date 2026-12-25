//! Weapons with a haft, a string or a strap (docs/ART.md, "Weapons"): axes, maces, war hammers, spears, halberds, daggers,
//! bows and arrows, crossbows, staffs and shields. Each is a table of what may be said of it, and a maker that draws its
//! moving parts and notes where hands hold it. A weapon stands up +Z and strikes or shoots to +X; the hand is at the origin.

mod axe;
pub mod body;
mod bow;
mod haft;
mod knife;
mod mace;
mod pole;
pub mod shield;
mod staff;
pub mod told;

use body::Body;
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use serde::Serialize;
use std::collections::BTreeMap;

/// Every stuff a weapon may be of, in the order its parts are numbered, and the ready look each has.
pub const MATS: &[(&str, &str)] = &[
    ("Blade", "steel"), ("Edge", "steel"), ("Steel", "steel"), ("Iron", "iron"), ("Wood", "wood"), ("Grip", "leather"), ("Brass", "brass"), ("Wire", "brass"), ("Thread", "linen"), ("String", "linen"),
    ("Feather", "feather"), ("Horn", "bakelite"), ("Gem", "gem"), ("Core", "lamp"), ("Cloth", "linen"), ("Face", "wood"), ("Strap", "leather"), ("Back", "wood"), ("Block", "wood"),
];

pub const DRESS: &[&str] = &["plain", "fine", "ornate"];

/// One kind of a weapon: its name, what else it is called, and its usual numbers and words in the order its table names them.
pub struct Sort { pub name: &'static str, pub also: &'static [&'static str], pub nums: &'static [f64], pub words: &'static [&'static str] }

/// What a weapon may be told: numbers with their limits, words with what they may be.
pub struct Table {
    pub weapon: &'static str,
    pub sorts: &'static [Sort],
    pub nums: &'static [(&'static str, f64, f64)],
    pub words: &'static [(&'static str, &'static [&'static str])],
    make: fn(&Arm, &mut Make),
}

pub const TABLES: &[&Table] = &[&axe::AXE, &mace::MACE, &mace::HAMMER, &pole::SPEAR, &pole::HALBERD, &knife::DAGGER, &bow::BOW, &bow::ARROW, &bow::CROSSBOW, &staff::STAFF, &shield::SHIELD];

pub fn table(weapon: &str) -> &'static Table { TABLES.iter().find(|t| t.weapon == weapon).expect("one of the weapons") }

/// A weapon as it was asked for, all in metres and degrees.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Arm {
    pub weapon: String,
    pub kind: String,
    /// plain, fine or ornate.
    pub dress: String,
    /// How many triangles, times the usual.
    pub detail: f64,
    pub nums: BTreeMap<String, f64>,
    pub words: BTreeMap<String, String>,
    /// Only this moving part of it, brought to its pivot.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub piece: Option<String>,
    /// Only this moving part, where it is.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub alone: Option<String>,
}

/// A moving part: where it turns, and what it hangs on.
#[derive(Debug, Clone, PartialEq)]
pub struct Joint { pub name: &'static str, pub on: &'static str, pub at: V3 }

/// A place on it: where a hand holds, an arrow lies, it strikes. `rot`: a hand's, whose bar is along z.
#[derive(Debug, Clone, PartialEq)]
pub struct Point { pub name: &'static str, pub on: &'static str, pub at: V3, pub rot: V3 }

/// A key of a clip: when, which part, how far it is turned about the model's axes.
pub type Turn = (f64, &'static str, V3);

/// A clip its moving parts have: its name, how long it takes, its keys, and those that move a part along instead of turning it.
#[derive(Debug, Clone, PartialEq)]
pub struct Motion { pub name: &'static str, pub seconds: f64, pub turns: Vec<Turn>, pub slides: Vec<Turn> }

/// How far a place on a stuff that is painted by its place may be from its middle, both ways together: a mark goes from 0 to 1.
pub const LIES: f32 = 8.;

/// The body of it that does not move.
pub const ROOT: &str = "weapon";

/// A weapon being made.
#[derive(Default)]
pub struct Make {
    parts: Vec<(&'static str, &'static str, Body)>,
    pub joints: Vec<Joint>,
    pub points: Vec<Point>,
    pub motions: Vec<Motion>,
    /// Bent by the bones nearest each point: stuffs of the body that does not move as one.
    pub bends: Vec<&'static str>,
    /// Stuffs that are painted by where on them a place is, wherever they are carried: from where and which way each goes.
    pub lies: Vec<(&'static str, V3, V3)>,
}

impl Make {
    /// What it has of a stuff on the part that does not move.
    pub fn of(&mut self, mat: &'static str) -> &mut Body { self.on(ROOT, mat) }

    /// The same on a moving part.
    pub fn on(&mut self, joint: &'static str, mat: &'static str) -> &mut Body {
        debug_assert!(MATS.iter().any(|m| m.0 == mat), "{mat}");
        let k = self.parts.iter().position(|p| p.0 == joint && p.1 == mat).unwrap_or_else(|| { self.parts.push((joint, mat, Body::default())); self.parts.len() - 1 });
        &mut self.parts[k].2
    }

    /// Whether a moving part has anything of its own, or is a bone something bends on.
    pub fn has(&self, joint: &str) -> bool { self.parts.iter().any(|p| p.0 == joint) }

    pub fn joint(&mut self, name: &'static str, on: &'static str, at: V3) { self.joints.push(Joint { name, on, at }) }
    pub fn point(&mut self, name: &'static str, on: &'static str, at: V3, rot: V3) { self.points.push(Point { name, on, at, rot }) }

    /// Every hand's place along a pole: one hand at the origin; if it takes two the other at `z` below, and [`Arm::made`] brings the origin there.
    pub fn hands(&mut self, other: Option<f32>) {
        self.point("grip_r", ROOT, [0.; 3], [0.; 3]);
        if let Some(z) = other { self.point("grip_l", ROOT, [0., 0., z], [0.; 3]) }
    }
}

impl Arm {
    pub fn n(&self, name: &str) -> f32 { self.nums.get(name).copied().unwrap_or_else(|| panic!("{} has no {name}", self.weapon)) as f32 }
    pub fn w(&self, name: &str) -> &str { self.words.get(name).map_or_else(|| panic!("{} has no {name}", self.weapon), String::as_str) }
    /// 0 plain, 1 fine, 2 ornate.
    pub fn fine(&self) -> usize { DRESS.iter().position(|d| *d == self.dress).unwrap_or(0) }
    /// So many of something round or along it, by how fine it is to be.
    pub fn many(&self, n: usize, least: usize) -> usize { ((n as f64 * self.detail.sqrt()).round() as usize).max(least) }
    pub fn d(&self) -> f32 { self.detail.sqrt() as f32 }

    pub fn made(&self) -> Make {
        let mut o = Make::default();
        (table(&self.weapon).make)(self, &mut o);
        let keen: Vec<_> = o.parts.iter_mut().filter_map(|p| p.2.keen.take().map(|mut k| { k.apart(); (p.0, "Edge", *k) })).collect();
        o.parts.extend(keen);
        o.parts.retain(|p| !p.2.is_empty());
        // The hand is the origin. Of two on a pole the strong one is behind and the other goes ahead of it, or the arms would cross.
        if let Some(low) = o.points.iter().find(|p| p.name == "grip_l" && p.at[2] < 0. && p.at[0] == 0.).map(|p| p.at[2]) {
            let up = |p: &mut V3| p[2] -= low;
            o.parts.iter_mut().flat_map(|p| p.2.pts.iter_mut()).for_each(up);
            o.joints.iter_mut().for_each(|j| up(&mut j.at));
            o.lies.iter_mut().for_each(|l| up(&mut l.1));
            let two = o.points.iter().any(|p| p.name == "grip_r");
            if !two { o.points.iter_mut().for_each(|p| up(&mut p.at)); return o }
            for p in &mut o.points { match p.name { "grip_r" => p.at[2] = -low, "grip_l" => p.at[2] = 0., _ => up(&mut p.at) } }
            for p in &mut o.points { p.name = match p.name { "grip_r" => "grip_l", "grip_l" => "grip_r", n => n } }
        }
        o
    }

    /// The same drawn as lightly as may be, to know what it has.
    pub fn light(&self) -> Make { Arm { detail: 0.1, ..self.clone() }.made() }

    fn wants(&self, joint: &str) -> bool { self.piece.as_deref().or(self.alone.as_deref()).is_none_or(|p| p == joint) }

    pub fn mats(&self) -> Vec<(u8, &'static str)> {
        let o = self.light();
        MATS.iter().enumerate().filter(|(_, m)| o.parts.iter().any(|p| p.1 == m.0 && self.wants(p.0))).map(|(i, m)| (i as u8, m.0)).collect()
    }

    pub fn mesh(&self, part: u8) -> Result<Mesh, String> {
        let mat = MATS.get(part as usize).ok_or("no such part")?.0;
        let o = self.made();
        let from = self.piece.as_deref().and_then(|p| o.joints.iter().find(|j| j.name == p)).map_or([0.; 3], |j| j.at);
        let mut all = Body::default();
        for (_, _, b) in o.parts.iter().filter(|p| p.1 == mat && self.wants(p.0)) { all.put(b, false, &|p| relay_mesh::math::sub(p, from)) }
        if all.is_empty() { return Err(format!("there is no {mat} in it")) }
        let mut m = all.mesh();
        if let Some((_, at, way)) = o.lies.iter().find(|l| l.0 == mat) {
            // With no panel to its number these are marks and no more, and a figure keeps them.
            // How far along, and across: a shield's own x, or how far a feather stands out.
            use relay_mesh::math::{dot, len, mul, sub};
            let (at, flat) = (sub(*at, from), self.weapon == "shield");
            let (up, out): (Vec<f32>, Vec<f32>) = m.positions.iter().map(|p| { let d = sub(*p, at); let z = dot(d, *way); (z, if flat { d[0] } else { len(sub(d, mul(*way, z))) }) }).map(|(a, b)| (a / LIES + 0.5, b / LIES + 0.5)).unzip();
            m.set_layer("mark:lay.v", relay_mesh::Domain::Point, relay_mesh::Data::F32(std::sync::Arc::new(up)));
            m.set_layer("mark:lay.u", relay_mesh::Domain::Point, relay_mesh::Data::F32(std::sync::Arc::new(out)));
        }
        Ok(m)
    }
}

/// A weapon of a kind as it usually is; what may be said in place of a wrong name if there is none.
pub fn arm(weapon: &str, kind: &str) -> Option<Arm> {
    let t = table(weapon);
    let s = t.sorts.iter().find(|s| s.name == kind || s.also.contains(&kind))?;
    Some(Arm {
        weapon: weapon.into(), kind: s.name.into(), dress: "plain".into(), detail: 1., piece: None, alone: None,
        nums: t.nums.iter().zip(s.nums).map(|(n, v)| (n.0.to_string(), *v)).collect(),
        words: t.words.iter().zip(s.words).map(|(n, v)| (n.0.to_string(), v.to_string())).collect(),
    })
}

/// What a stuff of a weapon is like when nothing is said of it.
pub fn like(mat: &str) -> &'static str { MATS.iter().find(|m| m.0 == mat).map_or("steel", |m| m.1) }

//! What kinds there are, and one built: its bones and its parts, no more finely than its triangles allow.

use super::kit::{self, On, Stuff, Works};
use super::{android, drone, spider, walker};
use serde::Serialize;
use std::sync::{Arc, Mutex};

/// A kind, what else it is called, how high it stands, about how many triangles it has and what it is.
pub struct Kind {
    pub name: &'static str,
    pub also: &'static [&'static str],
    pub height: f64,
    pub tris: u32,
}

pub const KINDS: [Kind; 4] = [
    Kind { name: "drone", also: &["quad", "flier"], height: 0.36, tris: 49_000 },
    Kind { name: "spider", also: &["crawler"], height: 0.90, tris: 130_000 },
    Kind { name: "humanoid", also: &["android", "soldier"], height: 1.9, tris: 72_000 },
    Kind { name: "mech", also: &["walker"], height: 8., tris: 115_000 },
];

pub fn kind(name: &str) -> Option<&'static Kind> { KINDS.iter().find(|k| k.name == name || k.also.contains(&name)) }

/// What a robot is, but for its paint.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Robot {
    pub kind: String,
    pub height: f64,
    pub tris: u32,
    pub number: String,
    pub legs: u32,
}

/// It built: bones, and each part with the bone that holds it (none for a hose).
pub struct Built {
    pub bones: Vec<kit::Bone>,
    pub parts: Vec<(Option<String>, Stuff, kit::Skin)>,
    /// Where it is black from fire: places and how far round them.
    pub soot: Vec<([f32; 3], f32)>,
}

impl Robot {
    pub fn works(&self, fine: f32) -> Works {
        // Each is drawn at one height, and is as large as asked.
        let own = match self.kind.as_str() { "drone" => 0.36, "spider" => 0.90, "humanoid" => 1.8, _ => 8. };
        let mut m = Works::new(fine, self.height as f32 / own);
        m.tall = own;
        match self.kind.as_str() {
            "drone" => drone::build(&mut m, &self.number),
            "spider" => spider::build(&mut m, &self.number, self.legs),
            "humanoid" => android::build(&mut m, &self.number),
            _ => walker::build(&mut m, &self.number),
        }
        m
    }

    /// Built as finely as its triangles allow; the last few are kept, for each of its parts asks for it.
    pub fn built(&self) -> Arc<Built> {
        type Held = Vec<(Robot, Arc<Built>)>;
        static HELD: Mutex<Held> = Mutex::new(Vec::new());
        let mut held = HELD.lock().unwrap_or_else(|e| e.into_inner());
        if let Some((_, b)) = held.iter().find(|h| h.0 == *self) { return b.clone() }
        const FINE: [f32; 11] = [1.5, 1.25, 1., 0.9, 0.8, 0.7, 0.6, 0.55, 0.44, 0.36, 0.28];
        let w = FINE.iter().map(|f| self.works(*f)).find(|w| w.faces() <= self.tris as usize).unwrap_or_else(|| self.works(0.22));
        let k = w.scale;
        let b = Arc::new(Built {
            bones: w.bones.into_iter().map(|b| kit::Bone { at: b.at.map(|x| x * k), sink: b.sink.map(|x| x * k), ..b }).collect(),
            soot: w.soot,
            parts: w.parts.into_iter().map(|((on, s), skin)| (match on { On::Bone(b) => Some(b), On::Free(_) => None }, s, skin)).collect(),
        });
        if held.len() >= 4 { held.remove(0); }
        held.push((self.clone(), b.clone()));
        b
    }
}


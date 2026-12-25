//! Living things that are neither a person nor go on four legs, each made whole in one call as
//! [`crate::rig::beast`] makes a wolf: `f.beast("bird")`, `"fish"`, `"spider"` on eight legs or
//! six, and `"skeleton"`, a person's bones bare. A file a body, made in sizes of its own and
//! brought to metres at the end; how each goes about is beside it: [`flight`], [`swim`], [`crawl`].

pub mod bird;
pub mod bones;
pub mod breed;
pub mod crawl;
pub mod feather;
pub mod fish;
pub mod flesh;
pub mod flight;
pub mod lie;
pub mod paint;
pub mod skull;
pub mod spec;
pub mod spider;
pub mod swim;

use crate::rig::human::{kept, Human, More};
use relay_mesh::math::V3;
use serde::Serialize;
use std::sync::Arc;

/// What each kind may be told besides its size, `tris` and `seed`: a word, from, to and its usual.
pub type Word = (&'static str, f64, f64, f64);

pub struct Kind {
    pub name: &'static str,
    /// What its size is called and is: metres, and how small and how large it may be.
    pub size: Word,
    pub words: &'static [Word],
    pub tris: u32,
    pub least: u32,
    /// The coats `tex.body()` has for it, its usual one first.
    pub coats: &'static [&'static str],
}

/// Shares of the kind's usual, but `legs` of a spider, which are counted.
pub const KINDS: [Kind; 8] = [
    Kind { name: "bird", size: ("height", 0.03, 20., 0.36), words: &[("bulk", 0.7, 1.4, 1.), ("neck", 0.7, 1.6, 1.), ("head", 0.75, 1.4, 1.), ("beak", 0.4, 1.8, 1.), ("hook", 0., 1., 0.25), ("wings", 0.6, 1.5, 1.), ("tail", 0.4, 1.8, 1.), ("legs", 0.4, 1.6, 1.)], tris: 22_000, least: 7000, coats: &["crow", "eagle", "gull", "robin", "parrot"] },
    Kind { name: "eagle", size: ("height", 0.03, 20., 0.85), words: &[("bulk", 0.7, 1.4, 1.), ("neck", 0.8, 1.5, 1.), ("head", 0.8, 1.3, 1.), ("beak", 0.6, 1.5, 1.), ("hook", 0., 1., 0.95), ("wings", 0.6, 1.5, 1.), ("tail", 0.4, 1.8, 1.), ("legs", 0.4, 1.6, 1.)], tris: 22_000, least: 7000, coats: &["eagle", "crow", "gull", "robin", "parrot"] },
    Kind { name: "gull", size: ("height", 0.03, 20., 0.42), words: &[("bulk", 0.7, 1.4, 1.), ("neck", 0.8, 1.6, 1.), ("head", 0.8, 1.3, 1.), ("beak", 0.5, 1.8, 1.), ("hook", 0., 1., 0.40), ("wings", 0.6, 1.5, 1.), ("tail", 0.4, 1.8, 1.), ("legs", 0.4, 1.6, 1.)], tris: 22_000, least: 7000, coats: &["gull", "crow", "eagle", "robin", "parrot"] },
    Kind { name: "robin", size: ("height", 0.03, 20., 0.14), words: &[("bulk", 0.7, 1.4, 1.), ("neck", 0.9, 1.6, 1.), ("head", 0.8, 1.2, 1.), ("beak", 0.5, 2.0, 1.), ("hook", 0., 1., 0.0), ("wings", 0.6, 1.5, 1.), ("tail", 0.4, 1.8, 1.), ("legs", 0.4, 1.6, 1.)], tris: 22_000, least: 7000, coats: &["robin", "crow", "eagle", "gull", "parrot"] },
    Kind { name: "parrot", size: ("height", 0.03, 20., 0.45), words: &[("bulk", 0.7, 1.4, 1.), ("neck", 0.8, 1.5, 1.), ("head", 0.8, 1.2, 1.), ("beak", 0.6, 1.4, 1.), ("hook", 0., 1., 1.0), ("wings", 0.6, 1.5, 1.), ("tail", 0.4, 1.8, 1.), ("legs", 0.4, 1.6, 1.)], tris: 22_000, least: 7000, coats: &["parrot", "crow", "eagle", "gull", "robin"] },
    Kind { name: "fish", size: ("length", 0.02, 30., 0.5), words: &[("bulk", 0.6, 1.5, 1.), ("head", 0.8, 1.25, 1.), ("fins", 0.5, 2., 1.), ("tail", 0.6, 1.8, 1.), ("feelers", 0., 2., 1.)], tris: 14_000, least: 5000, coats: &["carp", "koi", "trout", "reef", "deep"] },
    Kind { name: "spider", size: ("height", 0.005, 20., 0.6), words: &[("legs", 6., 8., 8.), ("bulk", 0.6, 1.5, 1.), ("spread", 0.75, 1.25, 1.), ("thick", 0.6, 1.6, 1.), ("fangs", 0.5, 1.8, 1.), ("hair", 0., 1.5, 1.)], tris: 32_000, least: 9000, coats: &["brown", "black", "tarantula", "widow", "pale"] },
    Kind { name: "skeleton", size: ("height", 0.3, 12., 1.75), words: &[("legs", 0.8, 1.2, 1.), ("arms", 0.8, 1.3, 1.), ("shoulders", 0.8, 1.3, 1.), ("hips", 0.8, 1.2, 1.), ("thick", 0.8, 1.4, 1.)], tris: 50_000, least: 16_000, coats: &["old", "clean", "mossy", "burnt"] },
];

/// What a recipe says of one.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct LifeRecipe {
    pub kind: String,
    pub size: f64,
    /// Only what was told: the rest is as usual.
    pub told: Vec<(String, f64)>,
    pub tris: u32,
    pub seed: u32,
}

/// A bone: its name, what it hangs on, and where it is.
pub type BoneAt = (String, Option<String>, V3);

impl LifeRecipe {
    pub fn of(kind: &str) -> Option<LifeRecipe> {
        let k = KINDS.iter().find(|k| k.name == kind)?;
        Some(LifeRecipe { kind: kind.into(), size: k.size.3, told: Vec::new(), tris: k.tris, seed: 1 })
    }

    pub fn kind(&self) -> &'static Kind {
        KINDS.iter().find(|k| k.name == self.kind).unwrap_or(&KINDS[0])
    }

    pub fn get(&self, word: &str) -> f32 {
        let usual = self.kind().words.iter().find(|w| w.0 == word).map_or(1., |w| w.3);
        self.told.iter().find(|t| t.0 == word).map_or(usual, |t| t.1) as f32
    }

    /// Its bones, in metres.
    pub fn bones(&self) -> Result<Vec<BoneAt>, String> {
        let k = self.size as f32;
        Ok(match self.kind.as_str() {
            n if breed::is(n) => scaled(bird::Plan::new(self).bones(), k),
            "fish" => scaled(fish::Plan::new(self).bones(), k),
            "spider" => scaled(spider::Plan::new(self).bones(), k),
            _ => bones::person(self).bones()?.into_iter().collect(),
        })
    }
}

fn scaled(b: Vec<BoneAt>, k: f32) -> Vec<BoneAt> {
    b.into_iter().map(|(n, p, at)| (n, p, at.map(|x| x * k))).collect()
}

/// The body, from what was kept or made now. What `cap()` and `egg()` add has no skin to melt into here.
pub fn body(r: &LifeRecipe, more: &[More]) -> Result<Arc<Human>, String> {
    if !more.is_empty() {
        return Err(format!("cap(), egg() and hollow() melt into a body of one skin, and a {} is of many pieces: add() a solid at a bone instead", r.kind));
    }
    kept(format!("life {}", serde_json::to_string(r).map_err(|e| e.to_string())?), || made(r))
}

/// The same, made anew whatever is kept.
pub fn made(r: &LifeRecipe) -> Result<Human, String> {
    let names = r.bones()?.into_iter().map(|b| b.0).collect();
    match r.kind.as_str() {
        k if breed::is(k) => bird::make(r, names),
        "fish" => fish::make(r, names),
        "spider" => spider::make(r, names),
        _ => bones::make(r, names),
    }
}

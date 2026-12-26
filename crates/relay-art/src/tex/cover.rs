//! A material that lies on things by how they face and where they are, not by UVs: rock on what is
//! steep, turf on what faces up, rain's streaks and beds of stone across all of it. It is laid out in
//! the world's own metres, so a cliff of three hundred metres is as sharp near by as a stone, and one
//! laid on the ground beside it goes on where it ends. The pictures are tiles; the rest is arithmetic,
//! the same in this crate's renders (`crate::render::cover`) and in the material the importer builds.

use super::{nature, Layer, Rgb, Tile};
use crate::recipe::{Recipe, Span};
use serde::Serialize;
use serde_json::{json, Value};

/// One stuff of a cover, and where it lies. The first lies everywhere and has no rule.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Coat {
    pub tile: String,
    pub metres: f64,
    /// Straight up is 1, a wall 0, a ceiling -1: none of it at the first, all of it at the second.
    pub up: [f64; 2],
    /// None under the first height, all of it over the second; the other way round where the first is higher.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub height: Option<[f64; 2]>,
    /// How much of what it may lie on it does, in patches of so many metres.
    pub share: f64,
    pub patch: f64,
    /// How ragged its edge is.
    pub ragged: f64,
    /// How much it likes hollows and corners, whichever way they face.
    pub low: f64,
    /// How much of it lies where a land's water runs, and on its paths, whichever way they face.
    #[serde(skip_serializing_if = "nought")]
    pub bed: f64,
    #[serde(skip_serializing_if = "nought")]
    pub path: f64,
    /// How far what grows goes over to straw in some places and to deep green in others, over tens of metres.
    #[serde(skip_serializing_if = "nought")]
    pub dry: f64,
    /// How much of it is said a third time, fifty times as large: what tells the wall of a mountain from a sheet a kilometre off.
    #[serde(skip_serializing_if = "nought")]
    pub far: f64,
    /// Its colour and roughness on the whole.
    pub mean: [f64; 4],
}

fn nought(x: &f64) -> bool { *x == 0. }

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Cover {
    /// The material it is: a part's `mat`.
    pub name: String,
    pub coats: Vec<Coat>,
    /// The first is laid along the mesh's own UVs, as bark goes along a limb; the others lie on it from outside.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub along: bool,
    /// Beds of lighter and darker stone: how much, and how thick one is.
    pub bands: f64,
    pub band: f64,
    /// What water left on steep sides, and its colour.
    pub streaks: f64,
    pub stain: Rgb,
    /// Light and dark over tens of metres.
    pub uneven: f64,
    /// Pale edges, and dirt where nothing rubs.
    pub wear: f64,
    pub dirt: f64,
    /// Wet under this height.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub wet: Option<f64>,
    /// How much it has rained: all of it wet, and at 1 water stands on what is level.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub rain: Option<f64>,
    pub seed: u32,
    /// Its rock is drawn as laid blocks, of this stuff and in this colour: not for what is built of blocks itself ([`unlaid`]).
    #[serde(skip)]
    pub blocks: Option<(&'static str, Option<Rgb>)>,
    #[serde(skip)]
    pub span: Span,
}

/// Stuffs that are a wall with its joints, and what one block of it is, with the colour that has where none is said.
pub const LAID: [(&str, &str, &str); 3] = [("masonry", "hewn", "#9c9280"), ("brick", "clay", "#8a4a35"), ("cobbles", "hewn", "#6f6a63")];

/// The word of [`LAID`] a stuff is, if it is one.
pub fn laid(word: &str) -> Option<&'static str> { LAID.iter().find(|l| l.0 == word).map(|l| l.0) }

/// What is modelled block by block has its joints from that alone: a second pattern of them, drawn over it, fits nowhere, and
/// runs over a column as if that were a wall. Its rock is then that of one block. `made`: a ready stuff by its name and colour. Something flat
/// that wears the same keeps the wall it was given.
pub fn unlaid(r: &mut Recipe, made: impl Fn(&str, Rgb, u32) -> Option<Vec<Layer>>) {
    for i in 0..r.covers.len() {
        let Some((word, own)) = r.covers[i].blocks else { continue };
        let name = r.covers[i].name.clone();
        let wears: Vec<bool> = r.assets.iter().filter(|a| a.texture.is_none()).flat_map(|a| &a.parts).filter(|p| p.mat == name).map(|p| crate::world::in_blocks(&p.shape)).collect();
        if !wears.contains(&true) { continue }
        let (_, one, usual) = LAID.iter().find(|l| l.0 == word).expect("one of them");
        let Some(layers) = made(one, own.unwrap_or_else(|| super::mats::hex(usual).expect("a colour")), r.covers[i].seed) else { continue };
        let mut c = r.covers[i].clone();
        let had = r.tiles.iter().find(|t| t.name == c.coats[0].tile).map_or(1024, |t| t.size);
        let old = c.coats.remove(0);
        let over = std::mem::take(&mut c.coats);
        c.blocks = None;
        let all = wears.iter().all(|w| *w);
        if !all {
            // Both: what is of blocks gets a material of its own.
            c.name = format!("{name}Hewn");
            for p in r.assets.iter_mut().flat_map(|a| &mut a.parts).filter(|p| p.mat == name && crate::world::in_blocks(&p.shape)) { p.mat = c.name.clone() }
        }
        settle(r, c, vec![Stuffed { layers, word: one.to_string(), coat: Coat { metres: old.metres.min(2.2), ..old.clone() } }], had);
        let mut new = r.covers.pop().expect("just laid");
        new.coats.extend(over);
        if all { r.covers[i] = new } else { r.covers.push(new) }
        if !r.covers.iter().any(|c| c.coats.iter().any(|k| k.tile == old.tile)) { r.tiles.retain(|t| t.name != old.tile) }
    }
}

/// The most stuffs one cover has: an Unreal material reads sixteen pictures, three to a stuff.
pub const MOST: usize = 4;

/// A stuff as a recipe says it, before it is a tile.
#[derive(Debug, Clone, PartialEq)]
pub struct Stuffed {
    pub layers: Vec<Layer>,
    /// What it is called in its tile's name.
    pub word: String,
    pub coat: Coat,
}

pub fn coat(metres: f64, up: [f64; 2]) -> Coat {
    Coat { tile: String::new(), metres, up, height: None, share: 1., patch: 6., ragged: 0.5, low: 0., bed: 0., path: 0., dry: 0., far: 0., mean: [0.; 4] }
}

/// How much of that a stuff has by itself.
pub fn dries(word: &str) -> f64 {
    match word { "turf" => 0.6, "moss" => 0.3, _ => 0. }
}

/// A ready one: its stuffs, by the names `tex.like()` has, and its numbers.
pub struct Ready {
    pub base: (&'static str, Option<&'static str>, f64),
    pub over: &'static [Over],
    /// bands, band, streaks, uneven, wear, dirt
    pub by: [f64; 6],
    pub stain: &'static str,
}

pub struct Over {
    pub of: &'static str,
    pub color: Option<&'static str>,
    pub metres: f64,
    pub up: [f64; 2],
    pub share: f64,
    pub patch: f64,
    pub low: f64,
    pub bed: f64,
    pub path: f64,
}

const TURF: Over = Over { of: "turf", color: None, metres: 2., up: [0.62, 0.86], share: 1., patch: 7., low: 0., bed: 0., path: 0. };
const MOSS: Over = Over { of: "moss", color: Some("#4d5a22"), metres: 1.3, up: [0.10, 0.62], share: 0.6, patch: 5., low: 0.6, bed: 0., path: 0. };
const SCREE: Over = Over { of: "scree", color: None, metres: 2.9, up: [0.92, 0.78], share: 1., patch: 9., low: 0., bed: 0., path: 0. };

pub const KINDS: [&str; 31] = ["pine bark", "cobbles", "paving stone", "old plaster", "old brick", "old tiles", "old wood", "old beams", "forest", "travertine", "river rock", "field stone", "old zinc", "cliff", "mossy cliff", "karst", "red cliff", "snowy cliff", "dark cliff", "ruin", "mossy ruin", "carved", "dark carved", "masonry", "dark masonry", "mossy masonry", "valley", "alpine", "bark", "mossy bark", "dark bark"];

pub fn ready(kind: &str) -> Option<Ready> {
    const DARK: &str = "#4a453d";
    Some(match kind {
        // A street of an old town.
        "cobbles" => Ready { base: ("cobbles", None, 1.6), over: &[Over { of: "mud", color: Some("#3d3327"), metres: 2.35, up: [0.90, 0.99], share: 0.26, patch: 2.6, low: 0.5, bed: 0., path: 0. }, Over { color: Some("#3b4322"), up: [0.90, 0.99], share: 0.20, patch: 3.4, low: 1., ..MOSS }], by: [0., 5., 0., 0.55, 0.35, 0.7], stain: DARK },
        // The floor of an old wood: what its trees dropped, moss in cushions over it, stones where it is steep.
        // Slabs and kerbs that many have walked on.
        "paving stone" => Ready { base: ("hewn", Some("#837d73"), 1.8), over: &[Over { of: "mud", color: Some("#3d3327"), metres: 2.35, up: [0.90, 0.99], share: 0.22, patch: 1.7, low: 0.6, bed: 0., path: 0. }], by: [0., 5., 0.1, 0.55, 0.5, 0.8], stain: DARK },
        // A house wall in the rains of a hundred years.
        "old plaster" => Ready { base: ("plaster", Some("#cdc3ae"), 2.6), over: &[], by: [0., 5., 0.55, 0.75, 0.25, 1.], stain: "#6d6353" },
        // Bricks and tiles that are there one by one: what each is of, and the years on it.
        "old brick" => Ready { base: ("limestone", Some("#7f4634"), 0.9), over: &[], by: [0., 5., 0.45, 0.80, 0.5, 0.85], stain: "#3a2f28" },
        "old tiles" => Ready { base: ("limestone", Some("#8a4a32"), 1.1), over: &[Over { up: [0.45, 0.95], share: 0.16, patch: 1.8, low: 0.4, ..MOSS }], by: [0., 5., 0., 0.85, 0.4, 0.85], stain: DARK },
        // Along the boards.
        "old wood" => Ready { base: ("wood", Some("#6e4b30"), 1.2), over: &[], by: [0., 5., 0., 0.75, 0.5, 0.85], stain: DARK },
        "old beams" => Ready { base: ("wood", Some("#46311f"), 1.2), over: &[], by: [0., 5., 0., 0.60, 0.4, 0.85], stain: DARK },
        "forest" => Ready { base: ("litter", None, 1.45), over: &[Over { of: "mud", color: Some("#3f3020"), metres: 2.35, up: [0.94, 0.80], share: 0.9, patch: 5., low: 0., bed: 0., path: 1. }, Over { up: [0.35, 0.95], share: 0.34, patch: 1.7, low: 0.35, color: Some("#4a5024"), ..MOSS }, Over { of: "shingle", color: Some("#5f584c"), metres: 2.16, up: [1.5, 1.6], share: 1., patch: 8., low: 0., bed: 1., path: 0. }], by: [0., 5., 0., 0.55, 0.1, 0.6], stain: DARK },
        // What hot springs leave: pale stone in drips and ripples, ochre where water runs over it.
        "travertine" => Ready { base: ("dripstone", None, 1.8), over: &[Over { of: "limestone", color: Some("#cdbd9d"), metres: 1.4, up: [0.62, 0.80], share: 1., patch: 1.5, low: 0., bed: 0., path: 0. }, Over { up: [0.55, 0.95], share: 0.22, patch: 3., low: 0.10, ..MOSS }], by: [0., 5., 0.8, 0.4, 0.8, 0.6], stain: "#8a6a3c" },
        // Stones that a stream carried and broke: dark where they are wet, moss on the tops that stay dry.
        "river rock" => Ready { base: ("crag", Some("#7a7468"), 2.6), over: &[Over { up: [0.45, 0.85], share: 0.50, patch: 1.6, low: 0.3, ..MOSS }], by: [0., 5., 0.25, 0.65, 0.5, 0.6], stain: DARK },
        // Small stones that lie in the earth: grey and brown as that is, no moss to cap them, dirt up their sides.
        "field stone" => Ready { base: ("crag", Some("#5d564b"), 1.1), over: &[Over { of: "mud", color: Some("#3d3327"), metres: 2.35, up: [0.10, -0.40], share: 0.8, patch: 0.5, low: 0.6, bed: 0., path: 0. }], by: [0., 5., 0.2, 0.75, 0.4, 0.8], stain: DARK },
        // Sheet metal that stood out in the rain for years: dull, and rust from every seam down.
        "old zinc" => Ready { base: ("plaster", Some("#6a6f70"), 0.9), over: &[Over { of: "rust", color: Some("#5b3118"), metres: 0.5, up: [-1., -0.95], share: 0.30, patch: 0.28, low: 0.8, bed: 0., path: 0. }], by: [0., 5., 0.8, 0.5, 0.5, 1.], stain: "#3a2415" },
        "cliff" => Ready { base: ("crag", None, 3.2), over: &[Over { up: [0.80, 0.95], share: 0.75, ..SCREE }], by: [0.30, 5., 0.45, 0.6, 0.5, 0.6], stain: DARK },
        "mossy cliff" => Ready { base: ("crag", Some("#7a7468"), 3.2), over: &[MOSS, Over { up: [0.50, 0.76], ..TURF }], by: [0.25, 6., 0.55, 0.6, 0.45, 0.65], stain: DARK },
        "karst" => Ready { base: ("crag", Some("#99958a"), 3.4), over: &[Over { share: 0.42, up: [0.0, 0.5], ..MOSS }, Over { up: [0.42, 0.70], ..TURF }], by: [0.18, 9., 0.85, 0.65, 0.4, 0.6], stain: "#4b4a45" },
        "red cliff" => Ready { base: ("crag", Some("#a4694a"), 3.2), over: &[Over { of: "sand", color: Some("#b98760"), metres: 2.4, up: [0.72, 0.92], share: 1., patch: 8., low: 0.2, bed: 0., path: 0. }], by: [0.75, 3.5, 0.35, 0.5, 0.45, 0.5], stain: "#4a2e22" },
        "snowy cliff" => Ready { base: ("crag", Some("#5f6165"), 3.2), over: &[Over { of: "snowfield", color: None, metres: 3., up: [0.42, 0.66], share: 1., patch: 6., low: 0.25, bed: 0., path: 0. }], by: [0.25, 6., 0.3, 0.6, 0.45, 0.6], stain: "#33363a" },
        "dark cliff" => Ready { base: ("crag", Some("#4f4d4b"), 3.2), over: &[Over { share: 0.5, ..MOSS }], by: [0.2, 6., 0.5, 0.6, 0.45, 0.6], stain: "#2c2a28" },
        "ruin" => Ready { base: ("hewn", Some("#978d7c"), 1.8), over: &[Over { up: [0.55, 0.9], share: 0.55, patch: 2.5, ..MOSS }], by: [0., 5., 0.7, 0.5, 0.6, 0.85], stain: DARK },
        "mossy ruin" => Ready { base: ("hewn", Some("#8b8272"), 1.8), over: &[Over { patch: 2.2, share: 0.62, low: 0.5, ..MOSS }, Over { up: [0.72, 0.92], share: 0.45, patch: 4., ..TURF }], by: [0., 5., 0.85, 0.55, 0.55, 0.9], stain: DARK },
        "carved" => Ready { base: ("hewn", Some("#9c9280"), 1.8), over: &[Over { up: [0.72, 0.95], share: 0.4, patch: 3., low: 0.15, ..MOSS }], by: [0., 5., 0.75, 0.5, 0.6, 0.9], stain: DARK },
        "dark carved" => Ready { base: ("hewn", Some("#736d64"), 1.8), over: &[Over { up: [0.62, 0.92], share: 0.5, patch: 3., low: 0.3, ..MOSS }], by: [0., 5., 0.75, 0.5, 0.7, 0.95], stain: "#2b2926" },
        "masonry" => Ready { base: ("masonry", None, 4.), over: &[Over { up: [0.72, 0.95], share: 0.4, patch: 4., low: 0.15, ..MOSS }], by: [0., 5., 0.75, 0.5, 0.45, 0.8], stain: DARK },
        "dark masonry" => Ready { base: ("masonry", Some("#736d64"), 4.), over: &[Over { up: [0.62, 0.92], share: 0.5, patch: 4., low: 0.3, ..MOSS }], by: [0., 5., 0.75, 0.5, 0.6, 0.85], stain: "#2b2926" },
        "mossy masonry" => Ready { base: ("masonry", Some("#847b6a"), 4.), over: &[Over { up: [0.35, 0.85], share: 0.62, patch: 3.5, low: 0.4, ..MOSS }, Over { up: [0.80, 0.95], patch: 4., ..TURF }], by: [0., 5., 0.9, 0.55, 0.5, 0.95], stain: DARK },
        "valley" => Ready { base: ("turf", None, 2.), over: &[Over { of: "mud", color: Some("#564730"), metres: 2.35, up: [0.90, 0.80], share: 0.4, patch: 6., low: 0., bed: 0., path: 1. }, Over { of: "shingle", bed: 1., color: Some("#70675a"), metres: 2.16, up: [0.88, 0.74], share: 0.55, ..SCREE }, Over { of: "crag", color: Some("#7a7468"), metres: 3.2, up: [0.80, 0.64], share: 1., patch: 8., low: 0., bed: 0., path: 0. }], by: [0., 6., 0.2, 0.55, 0.1, 0.4], stain: DARK },
        "alpine" => Ready { base: ("turf", Some("#4e6128"), 2.), over: &[Over { of: "shingle", metres: 2.16, up: [0.90, 0.76], share: 0.85, patch: 14., bed: 1., path: 0.9, ..SCREE }, Over { of: "crag", color: Some("#5d5a56"), metres: 3.2, up: [0.78, 0.62], share: 1., patch: 8., low: 0., bed: 0., path: 0. }, Over { of: "snowfield", color: None, metres: 3., up: [0.36, 0.60], share: 0.92, patch: 24., low: 0.5, bed: 0., path: 0. }], by: [0.5, 13., 0.65, 0.85, 0.2, 0.5], stain: DARK },
        "bark" => Ready { base: ("oak bark", None, 2.15), over: &[Over { up: [0.35, 0.85], share: 0.35, patch: 1.2, low: 0.35, ..MOSS }], by: [0., 5., 0., 0.35, 0.35, 0.8], stain: DARK },
        "pine bark" => Ready { base: ("pine bark", None, 2.), over: &[Over { up: [0.35, 0.85], share: 0.25, patch: 1.2, low: 0.35, ..MOSS }], by: [0., 5., 0., 0.35, 0.25, 0.8], stain: DARK },
        "mossy bark" => Ready { base: ("oak bark", None, 2.15), over: &[Over { up: [-0.16, 0.55], share: 0.62, patch: 1.5, low: 0.7, ..MOSS }], by: [0., 5., 0., 0.4, 0.3, 0.85], stain: DARK },
        "dark bark" => Ready { base: ("oak bark", Some("#4a423b"), 2.15), over: &[Over { up: [0.3, 0.9], share: 0.3, patch: 2., low: 0.3, ..MOSS }], by: [0., 5., 0., 0.4, 0.4, 0.8], stain: DARK },
        _ => return None,
    })
}

/// Whether a ready one goes along what it is on.
pub fn along(kind: &str) -> bool {
    kind.ends_with("bark") || matches!(kind, "old wood" | "old beams")
}

/// How a stuff looks on the whole: its colour and how rough it is, from a small one of it.
fn mean(layers: &[Layer], metres: f64) -> [f64; 4] {
    let m = super::tile(&Tile { name: "mean".into(), size: 48, metres, layers: layers.to_vec(), green: super::Green::Unreal, out: super::Out::Png, span: Span::default() });
    let of = |k: super::Kind| m.files.iter().find(|f| f.0 == k).and_then(|f| crate::render::material::Picture::read(&f.1).ok());
    let mean = |p: &crate::render::material::Picture, k: usize, light: bool| { let (w, h, px) = p.whole(); px.as_chunks::<4>().0.iter().map(|c| if light { crate::render::material::to_linear(c[k] as f32 / 255.) as f64 } else { c[k] as f64 / 255. }).sum::<f64>() / (w * h) as f64 };
    let round = |x: f64| (x * 1e4).round() / 1e4;
    let c = of(super::Kind::Color).map_or([0.4; 3], |p| std::array::from_fn(|k| round(mean(&p, k, true))));
    [c[0], c[1], c[2], of(super::Kind::Orm).map_or(0.85, |p| round(mean(&p, 1, false)))]
}

/// Makes a cover's stuffs into tiles of the recipe. One stuff that two covers have is one tile.
pub fn settle(r: &mut Recipe, mut c: Cover, stuffs: Vec<Stuffed>, size: u32) {
    for s in stuffs {
        let metres = s.coat.metres;
        let had = r.tiles.iter().find(|t| t.layers == s.layers && t.metres == metres && t.size == size).map(|t| t.name.clone());
        let name = had.unwrap_or_else(|| {
            let word: String = s.word.split(|c: char| !c.is_alphanumeric()).filter(|w| !w.is_empty()).map(|w| { let mut c = w.chars(); c.next().map_or(String::new(), |f| f.to_uppercase().collect::<String>() + c.as_str()) }).collect();
            let free = |n: &str| !r.tiles.iter().any(|t| t.name == n);
            let base = format!("T_{word}");
            let name = if free(&base) { base } else { (2..).map(|i| format!("{base}{i}")).find(|n| free(n)).expect("a free name") };
            r.tiles.push(Tile { name: name.clone(), size, metres, layers: s.layers.clone(), green: super::Green::Unreal, out: super::Out::Png, span: c.span.clone() });
            name
        });
        let mean = c.coats.iter().chain(r.covers.iter().flat_map(|c| &c.coats)).find(|x| x.tile == name).map(|x| x.mean).unwrap_or_else(|| mean(&s.layers, metres));
        // What stands as walls. A stone's own rock is laid finer, and no larger than the stone.
        let far = if s.word == "crag" && metres >= 3. { 1. } else { 0. };
        c.coats.push(Coat { tile: name, mean, far, ..s.coat });
    }
    r.covers.push(c);
}

impl Cover {
    /// What it is as one plain colour and roughness, for a file or an engine that lays no cover.
    pub fn plain(&self) -> ([f64; 3], f64) {
        let n = self.coats.len() as f64;
        let k = |i: usize| if n == 1. { 1. } else if i == 0 { 0.55 } else { 0.45 / (n - 1.) };
        let sum = |c: usize| self.coats.iter().enumerate().map(|(i, x)| x.mean[c] * k(i)).sum::<f64>();
        ([sum(0), sum(1), sum(2)], sum(3))
    }

    /// As the manifest tells the game's importer.
    pub fn said(&self) -> Value {
        let mut v = serde_json::to_value(self).expect("a cover");
        let (c, rough) = self.plain();
        v["color"] = json!(c);
        v["rough"] = json!(rough);
        v
    }
}

/// Whether a word is a ready stuff here or among the painted ones.
pub fn known(name: &str) -> bool {
    nature::NAMES.contains(&name) || super::mats::NAMES.contains(&name)
}

/// `art_spec("covers")`.
pub const SPEC: &str = r##"A material laid on by how a surface faces and where it is, in the world's own metres: no UVs, no texture(), as sharp on a cliff
of 300 m as on a stone, and the same across everything that has it. For cliffs, land, boulders, ruins: all that is large.
tex.cover("Cliff", "mossy cliff")            # "Cliff" is the mat= of the parts; that line is all
  ready: cliff, mossy cliff, karst, red cliff, snowy cliff, dark cliff, river rock, field stone, ruin, mossy ruin; built of blocks: masonry, dark masonry, mossy masonry, and what is cut out of one: carved, dark carved; land: valley, alpine, forest; streets: cobbles, paving stone, old plaster, old brick, old tiles, old wood, old beams; sheet metal: old zinc; pools: travertine
         bark, mossy bark, dark bark, pine bark: these go along a trunk and its limbs, their moss on what faces up. along=True: any other so, by the mesh's UVs
tex.cover(name, like, over=[..], color=, metres=3.2, bands=, band=6, streaks=, stain=, uneven=, wear=, dirt=, wet=, green=, along=, seed=1, size=1024, or 2048 for a ground)
  like     a ready one, or a stuff of your own: tex.like("crag", color="#8a7f70"), a list of layers. color= colours its rock
  over     what lies on it by a rule, first the lowest; 3 at most; given, it takes the place of the ready one's:
           tex.over("turf", up=(.5, .8), height=(from, to), share=1, patch=7, ragged=.5, low=0, bed=0, path=0, metres=2.2, dry=)
           up: how a surface faces, 1 up, 0 a wall, -1 a ceiling: none at the first, all at the second. (.8, .6) is what is steep.
           bed, path 0..1: also where the land's own streams= and paths= are. low 0..1: hollows and corners too. share: of what it may lie on, in patches of `patch` metres
  bands 0..1 beds of lighter and darker stone, band metres thick   streaks 0..1 what water left on steep sides, in stain=
  uneven 0..1 light and dark over tens of metres    wear pale edges, dirt dark hollows (from the mesh)   wet= height it is wet under
  rain=    0..1 rained on: .4 wet, .7 water in the joints and hollows, 1 wide puddles that mirror. p.rain(.8) says it for a whole place
  green=   0..1: how much of the ready one's moss and turf there is   dry= 0..1: patches of straw and of deep green over tens of metres (turf .8); grass strewn there goes with it
Stuffs for out of doors, in tex.like() too: crag turf scree sand mud snowfield masonry dripstone cobbles litter (fallen leaves).
Renders lay it, and so does ue_model in Unreal; another viewer of the .glb sees its mean colour. Small things in the hand want texture() and pictures of their own.
"##;

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_ready_cover_is_of_stuffs_there_are() {
        for k in KINDS {
            let r = ready(k).unwrap_or_else(|| panic!("{k}"));
            assert!(known(r.base.0), "{k}: {}", r.base.0);
            assert!(r.over.len() < MOST, "{k}");
            r.over.iter().for_each(|o| assert!(known(o.of), "{k}: {}", o.of));
        }
        assert!(ready("cheese").is_none());
    }
}

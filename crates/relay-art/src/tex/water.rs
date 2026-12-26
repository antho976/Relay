//! What water looks like: how far one sees into it and what colour it goes there, its ripples, and the
//! white of it where it breaks. Three pictures that repeat serve all water, moved along its UVs; the tracer
//! ([`crate::render::water`]) and the material the importer builds in Unreal (`unreal_py/art_grown.py`)
//! both read them the same way: a change to one is a change to the other.

use super::field::{Field, Kind, Pattern};
use super::stuff::Stuff;
use super::{Layer, Paint, Rgb, Tile};
use crate::recipe::{Recipe, Span};
use serde::Serialize;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Water {
    /// The material it is: a part's `mat`.
    pub name: String,
    /// Falling water: threads of white with nothing between them.
    pub falls: bool,
    /// What white light is after `clear` metres of it.
    pub color: Rgb,
    pub clear: f64,
    /// How much light it sends back itself, as water with chalk or glacier milk in it does, 0 to 1.
    pub murk: f64,
    /// Times their usual height.
    pub ripple: f64,
    pub foam: f64,
    /// Metres a second it goes where it goes fastest.
    pub speed: f64,
    pub ripples: String,
    pub white: String,
    /// Metres of each picture.
    pub metres: [f64; 2],
    #[serde(skip)]
    pub span: Span,
}

pub const KINDS: [&str; 7] = ["stream", "turquoise", "milky", "sea", "dark", "swamp", "falls"];

/// Color, clear, murk, ripple, foam.
pub fn ready(kind: &str) -> Option<([f64; 3], f64, f64, f64, f64)> {
    Some(match kind {
        "stream" => ([0.56, 0.72, 0.60], 2.4, 0.04, 1., 1.),
        "turquoise" => ([0.16, 0.74, 0.70], 1.5, 0.34, 0.5, 0.7),
        "milky" => ([0.30, 0.66, 0.66], 0.6, 0.75, 0.6, 0.8),
        "sea" => ([0.22, 0.58, 0.66], 3.0, 0.16, 1.7, 1.),
        "dark" => ([0.34, 0.36, 0.28], 1.0, 0.05, 0.6, 0.8),
        "swamp" => ([0.30, 0.34, 0.14], 0.5, 0.35, 0.25, 0.3),
        "falls" => ([0.86, 0.92, 0.94], 1., 0.5, 1., 1.),
        _ => return None,
    })
}

/// `art_spec("water")`.
pub const SPEC: &str = r##"Water: a land holds it, and it is laid so that the two meet.
land = world.terrain(400, 60, "valley", streams=[(x, y)], pools=[(x, y, r)], lake=4, paths=[[(x, y), (x, y)]])
  streams  each a place where one springs (it finds its own way down), or [(x, y), (x, y), ..] down its course, or
           {"at": the same, "width": 5, "depth": .6, "falls": 4, "stones": 1}: cut into the land with its banks, down in
           level stretches and falls between stones (stones= how many, 0 none)
  pools    (x, y, r, depth) still water   lake= a height all lower land is under   paths  trodden level, {"at": [..], "width": 2.5}
  The land's colour holds where it is wet (B) and trodden (A): tex.cover("Land", "valley") lays gravel and earth there
world.water(land)          kit of Water, and for a stream Falls and Stone (river rock, wet and mossy, by itself): the top of all of it. An asset of its own, and p.put(water) lies where the land does
world.falls(height=40, width=6, seed, out=1.2)   kit of Falls: from the origin's height down to 0, thrown to -y
world.falls(on=rock, face=20, top=.85, width=6)  down a rock you made: thrown off its ledges. face degrees round from -y, top how high up it starts,
  low= where it ends. An asset of its own, then p.put(falls, same=tower): where that stands, turned as it is, with its spray in the air
world.falls(on=steps)      down world.stairs(), a sheet from step to step with foam at the foot of each and the stone wet beside it: kit of Water and Wet.
  width= at= (how far along the steps) pool=.25 how deep it stands at their foot. p.put(falls, same=steps)
world.terraces(width=24, drop=6, run=20, n=40, size=4, seed)   kit of Stone, Water, Falls: round pools with a brim, down to the origin from +y;
  Stone is travertine by itself
tex.water("Water", like="turquoise")   how it looks; nothing said, streams are clear and falls white. like: stream turquoise milky sea dark swamp; falls
  color= what light is after clear= metres   murk=0..1 light it sends back itself   ripple= foam= times their own   speed= metres a second
Near water in p.strew(): near={"water": 4}, off={"water": .3, "path": .5}
```
tex.cover("Land", "valley")
vale = world.terrain(300, 40, "valley", seed=4, streams=[{"at": [(-120, 60), (-40, 10), (20, -30), (90, -120)], "width": 7}])
land = Asset("SM_Vale"); land.add(vale, "Land"); land.done(tris=200000)
brook = Asset("SM_Vale_Water"); brook.add(world.water(vale)); brook.done(collide="none")
p = world.place(land, eye=(60, -140), look=(0, 0))
p.put(brook)
```"##;

fn noise(kind: Kind, size: f64, stretch: [f64; 3], rough: f64, warp: f64, seed: u32) -> Field {
    let octaves = if matches!(kind, Kind::Fbm | Kind::Ridge) { 0 } else { Pattern::new(kind, 1.).octaves };
    Field::Noise(Pattern { stretch, octaves, rough, warp, seed, ..Pattern::new(kind, size) })
}

const EVEN: [f64; 3] = [1.; 3];

/// Small waves that cross: read for how they lean, not for a colour.
fn ripples() -> Vec<Layer> {
    let wave = |size: f64, k: u32| noise(Kind::Fbm, size, EVEN, 0.42, 0.7, k);
    let crest = |size: f64, k: u32| noise(Kind::Ridge, size, EVEN, 0.35, 0.5, k);
    vec![Layer { color: Some(Paint::One([0.5; 3])), rough: Some(Field::Num(0.05)), metal: Some(Field::Num(0.)), height: Some(wave(1.6, 3) * 0.085 + crest(0.9, 4) * 0.035 + wave(0.36, 5) * 0.014), ..Default::default() }]
}

/// Foam: a net of white threads round holes, thick in some places.
fn foam() -> Vec<Layer> {
    let net = |size: f64, k: u32| noise(Kind::Cracks, size, EVEN, 0.5, 0.75, k).step(0.34, 0.02);
    let some = noise(Kind::Fbm, 0.9, EVEN, 0.6, 0.6, 9);
    let fine = noise(Kind::Fbm, 0.10, EVEN, 0.7, 0.3, 10);
    let much = (net(0.42, 7).max(net(0.17, 8) * 0.75) * 0.55 + some * 0.5 + fine * 0.35) - Field::Num(0.17);
    vec![Layer { color: Some(Paint::Ramp(much.clone(), vec![[0.; 3], [1.; 3]])), rough: Some(Field::Num(0.8)), metal: Some(Field::Num(0.)), height: Some(much * 0.02), ..Default::default() }]
}

/// Falling water: threads that run down it, in curtains, with clumps that are further on than the rest.
fn threads() -> Vec<Layer> {
    let long = [1., 9., 1.];
    let broad = noise(Kind::Fbm, 0.9, [1., 4.5, 1.], 0.55, 0.35, 21);
    let thin = noise(Kind::Ridge, 0.22, long, 0.55, 0.45, 22);
    let fine = noise(Kind::Ridge, 0.075, [1., 11., 1.], 0.6, 0.3, 23);
    let clump = noise(Kind::Fbm, 0.8, [1., 1.7, 1.], 0.62, 0.9, 24);
    let much = broad * 0.75 + thin * 0.42 + fine * 0.30 + clump * 0.45;
    vec![Layer { color: Some(Paint::Ramp(much.clone(), vec![[0.52, 0.62, 0.66], [0.80, 0.87, 0.90], [0.93, 0.95, 0.96]])), rough: Some(Field::Num(0.55)), metal: Some(Field::Num(0.)), height: Some(much.clone() * 0.05), alpha: Some((much - Field::Num(0.46)) * 1.7), ..Default::default() }]
}

/// Its pictures, made once for all water of a recipe, and its plain stuff for a file that knows no more than that.
pub fn settle(r: &mut Recipe, mut w: Water, stuffs: &mut Vec<Stuff>) {
    let mut tile = |name: &str, metres: f64, layers: fn() -> Vec<Layer>| {
        if !r.tiles.iter().any(|t| t.name == name) {
            r.tiles.push(Tile { name: name.into(), size: 1024, metres, layers: layers(), green: super::Green::Unreal, out: super::Out::Png, span: w.span.clone() });
        }
        name.to_string()
    };
    w.metres = if w.falls { [4., 5.] } else { [4., 2.5] };
    w.ripples = tile("T_WaterRipples", 4., ripples);
    w.white = if w.falls { tile("T_WaterFalls", 5., threads) } else { tile("T_WaterFoam", 2.5, foam) };
    if !stuffs.iter().any(|s| s.name == w.name) {
        let one = if w.falls { Stuff { color: Some([0.86, 0.92, 0.94]), rough: Some(0.6), sheer: 0.35, two_sided: Some(true), ..Default::default() } } else { Stuff { color: Some(w.color), depth: Some(w.clear), ..Stuff::like("water").expect("water is a ready stuff") } };
        stuffs.push(Stuff { name: w.name.clone(), marks: true, span: w.span.clone(), ..one });
    }
    r.waters.push(w);
}

pub fn plain(name: &str, falls: bool, span: Span) -> Water {
    let (color, clear, murk, ripple, foam) = ready(if falls { "falls" } else { "stream" }).expect("a ready one");
    Water { name: name.into(), falls, color, clear, murk, ripple, foam, speed: if falls { 6. } else { 1.6 }, ripples: String::new(), white: String::new(), metres: [4., 2.5], span }
}

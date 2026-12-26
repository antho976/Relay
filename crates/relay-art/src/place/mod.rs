//! A whole place put together from parts: things stood on its ground, by a map or by where they are in
//! the picture, and others strewn over it by rule (how steep, how high, near what, in clumps), each held
//! as a few numbers. The recipe only says it (`star_place`); worked out here once its parts are built.

pub mod near;
pub mod out;
mod sound;

use crate::engine::Built;
use crate::recipe::{Placed, Recipe, RecipeError, Span};
use crate::render::crowd::Twin;
use crate::sculpt::grid::smoothstep;
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use serde::Serialize;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::Arc;

/// `art_spec("places")`.
pub const SPEC: &str = r##"A place: a ground, an eye that looks at it, things put on it and others strewn over it by rule. It is the recipe's level.
p = world.place(land, eye=(0, -90), look=(20, 300), up=2, lens=28)   land: an asset (world.terrain in it), left where it lies
  eye look: (x, y) on the ground, up metres over it; or (x, y, z). lens mm. No eye: only a map
  by itself: short grass, stones and fallen leaves before the eye on a land with turf, blocks and moss at a ruin's foot, the bark of trees and the
  stone, mortar and plaster of what is built where you painted none. wild=0 no grass, stones or street things, 2 twice as many
  a ledge with a view: raise the land there with plan= and lay it level, world.terrain(.., pads=[(x, y, 20)]), the eye on it; what the ground hides is said
p.put(tower, at=(30, 320))         stands on the ground there, on its lowest side; sink= metres into it, yaw= or rot=
p.put(slab, x=.8, far=14)          where it is in the picture: x 0 left to 1 right, far metres from the eye
  z= an exact height   on=asset: stands on that   lean=0..1 with the ground's slope   more names (as put()): kind=, props
  same=tower: exactly where that stands, turned as it is (falls down it)
  into=tower: in the room cut into it by world.rock(200, "tower", hollow=door), looking out ((tower, 1): its second)      p.put(water): a land's own water lies where the land does
p.row([a, b, c], [(0, 0), (4, 40), (0, 80)], wide=7)   side by side along a line, fronts to it from both sides, `wide` apart: a street
  rows of world.house() have a kerb, gutters, a pavement, ropes, goods by the walls and houses across the far end by themselves (wild=0: none)
  one of 60 metres or more bends on its way and has a gate at its end to walk to: bend=22 degrees to the left, -22, or 0 for a straight one
  gap= between two, or every= metres from one to the next   side="left"|"right"|"both"   wide=0: on the line itself: a fence, a wall, lamps
p.rain(.8)                         it has rained: all covers wet (.4), water in joints and hollows (.7), puddles that mirror (1); drops in the air: art_spec("effects") rain
p.mist((x, y), r=12, much=.6)      mist that hangs there; falls have their own spray
p.strew({pine: 3, bush: 1}, n=900) over the ground: an asset, a list, or shares. n= how many, or per_m2=
  slope=(0, 35) degrees   height=(5, 60) metres   near={tower: 20} or ("water", 3) within so many metres   off= the same, kept out of
  clump=0..1 in groups, patch= how wide in metres   keep= metres between two   scale=(.8, 1.2)   tilt=0..1 with the ground   sink=
  far=(0, 60) only what the eye sees, so far off   thin=20 past so many metres fewer and larger; from the eye of the picture   on=[asset] grows on those
  on=, near=, off= name what was put or strewn before: moss on strewn boulders, leaves near={oak: 5}   sight=tower: none hides it from the eye
  tint=.15 how much one differs from the next   tumble=True lies any way up   seed=
p.sky("cumulus", sun=(40, 25), air="valley")   its sky, light and air: art_spec("sky")
render("valley", size=(1920, 1080))   sees the place by its eye under its sky, unless it says of=, camera= or light=
render("oak", camera={"on": "SM_Oak", "near": 9, "tilt": 4, "lens": 32})   {"from": (x, y), "to": (x, y), "up": 1.7} stands on the ground; never under it
Strewn things are copies: a hundred thousand cost a picture and an engine little more than one. Grass by per_m2 with far= and thin=.
The answer of a build says how many came of each. art_export writes it all (copies, sky, sun, fog); ue_model {art, place: "/Game/Maps/Vale"} makes a level of it.
Whole places to start from, in crates/relay-art/recipes: valley dusk dawn street brook wood (.star)."##;

/// Where a place is looked at from.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Eye {
    pub at: [f64; 2],
    /// Over the ground there, unless `z` says how high it is.
    pub up: f64,
    pub z: Option<f64>,
    pub look: [f64; 2],
    pub look_z: Option<f64>,
    pub lens: f64,
}

impl Eye {
    /// Degrees it looks to the right of +Y: what a sky's sun is told from.
    pub fn ahead(&self) -> f64 {
        (self.look[0] - self.at[0]).atan2(self.look[1] - self.at[1]).to_degrees()
    }

    /// The way it looks over the map, and the way to its right.
    fn ways(&self) -> ([f64; 2], [f64; 2]) {
        let d = [self.look[0] - self.at[0], self.look[1] - self.at[1]];
        let l = d[0].hypot(d[1]).max(1e-9);
        let f = [d[0] / l, d[1] / l];
        (f, [f[1], -f[0]])
    }

    /// Half of what it sees across, a metre off.
    fn half(&self) -> f64 {
        18. / self.lens
    }

    /// The place on the map that is `x` of the way across the picture, `far` metres off.
    pub fn place(&self, x: f64, far: f64) -> [f64; 2] {
        let (f, r) = self.ways();
        let s = (x * 2. - 1.) * self.half();
        let k = far / 1f64.hypot(s);
        [self.at[0] + (f[0] + r[0] * s) * k, self.at[1] + (f[1] + r[1] * s) * k]
    }

    /// How far off a place is, when it is seen or nearly.
    fn sees(&self, p: [f64; 2]) -> Option<f64> {
        let (f, r) = self.ways();
        let d = [p[0] - self.at[0], p[1] - self.at[1]];
        let (ahead, side) = (d[0] * f[0] + d[1] * f[1], (d[0] * r[0] + d[1] * r[1]).abs());
        // A little past the picture's sides, for what leans in and throws its shadow there.
        (ahead > -1. && side <= ahead.max(0.) * self.half() * 1.12 + 1.5).then(|| d[0].hypot(d[1]))
    }
}

/// How high something stands.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum High {
    /// On what is there, and so far into it.
    On { sink: f64, on: Vec<String> },
    At(f64),
    /// Under the lowest place of a land's rim.
    Under(String),
    /// Where another thing was put, turned as it is.
    Same(String),
    /// In a hollow that was cut into a rock, its back to the hollow's.
    Into { of: String, nth: usize, sink: f64 },
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Put {
    pub mesh: String,
    pub at: [f64; 2],
    pub high: High,
    pub rot: [f64; 3],
    pub lean: f64,
    pub kind: String,
    pub props: serde_json::Map<String, Value>,
    #[serde(skip)]
    pub span: Span,
}

/// Strewn over a ground by rule.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Strew {
    pub things: Vec<(String, f64)>,
    /// How many, or how many a square metre.
    pub n: Option<u32>,
    pub per: f64,
    pub on: Vec<String>,
    /// Round the foot of each copy of these, against it: `per` to a metre of the way round, or with `n` one about each, as wide as it is.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub round: Vec<String>,
    /// Degrees from level.
    pub slope: [f64; 2],
    pub height: Option<[f64; 2]>,
    /// Only so near something, and never so near something.
    pub near: Vec<(String, f64)>,
    pub off: Vec<(String, f64)>,
    /// Things the eye must go on seeing: none stands before them.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub sight: Vec<String>,
    pub clump: f64,
    pub patch: Option<f64>,
    pub keep: Option<f64>,
    pub scale: [f64; 2],
    pub tilt: f64,
    pub sink: f64,
    pub tumble: bool,
    pub tint: f64,
    pub far: Option<[f64; 2]>,
    pub thin: Option<f64>,
    pub seed: u32,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Item {
    Put(Put),
    Row(Row),
    Strew(Strew),
    Mist(Mist),
}

/// Things side by side along a line on the map, their fronts to it.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Row {
    pub things: Vec<String>,
    pub line: Vec<[f64; 2]>,
    /// From the middle of one to the next; without it each stands `gap` from the last.
    pub every: Option<f64>,
    pub gap: f64,
    /// How far their fronts are from each other over the line; 0: they stand on it and look along with it.
    pub wide: f64,
    /// To the left of the way it goes, to its right.
    pub sides: [bool; 2],
    pub sink: f64,
    pub seed: u32,
    pub kind: String,
    /// By how many degrees a long street turns to its left on its way; by itself a little.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub bend: Option<f64>,
    #[serde(skip)]
    pub span: Span,
}

impl Row {
    fn long(&self) -> f64 {
        self.line.windows(2).map(|w| (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])).sum()
    }

    /// Where the line is after `s` metres, and which way it goes there.
    fn at(&self, s: f64) -> ([f64; 2], [f64; 2]) {
        let mut left = s;
        let mut last = (self.line[0], [1., 0.]);
        for w in self.line.windows(2) {
            let d = [w[1][0] - w[0][0], w[1][1] - w[0][1]];
            let l = d[0].hypot(d[1]);
            let way = [d[0] / l, d[1] / l];
            last = ([w[0][0] + way[0] * left, w[0][1] + way[1] * left], way);
            if left <= l { break }
            left -= l;
        }
        last
    }

    /// The line its fronts stand on, half its width to one side.
    fn beside(&self, sign: f64) -> Vec<[f64; 2]> {
        let n = self.line.len();
        (0..n).map(|i| {
            let (a, b) = (self.line[i.saturating_sub(1)], self.line[(i + 1).min(n - 1)]);
            let l = (b[0] - a[0]).hypot(b[1] - a[1]).max(1e-9);
            let p = self.line[i];
            [p[0] - (b[1] - a[1]) / l * sign * self.wide / 2., p[1] + (b[0] - a[0]) / l * sign * self.wide / 2.]
        }).collect()
    }

    /// Each as it is put. `size`: from where to where an asset goes along x at its foot, and how far its front is before its middle.
    fn puts(&self, size: &dyn Fn(&str) -> Result<[f64; 3], RecipeError>) -> Result<Vec<Put>, RecipeError> {
        let mut out = Vec::new();
        let long = self.long();
        for side in 0..2usize {
            if !self.sides[side] { continue }
            // Side by side along a line that bends: front corner to front corner along that side of it, so that no wall gapes there.
            let curb = if self.every.is_none() && self.wide > 0. && self.line.len() > 2 { self.beside(if side == 0 { 1. } else { -1. }) } else { Vec::new() };
            let long = if curb.is_empty() { long } else { Row { line: curb.clone(), ..self.clone() }.long() };
            let (mut s, mut last, mut i) = (0., usize::MAX, 0usize);
            loop {
                // Never the same beside itself, where there are others.
                let n = self.things.len();
                let mut k = (luck(i, 20 + side as i32, self.seed) * n as f32) as usize % n;
                if k == last { k = (k + 1 + (luck(i, 22, self.seed) * (n - 1) as f32) as usize) % n }
                let [lo, hi, front] = size(&self.things[k])?;
                let w = hi - lo;
                let mid = if self.every.is_some() { s } else { s + w / 2. };
                if mid > long + 1e-6 || self.every.is_none() && s + w > long + w * 0.25 || out.len() >= 4000 { break }
                let (p, way) = self.at(mid);
                // Its front looks to -y: over the line from either side, or along beside it where it stands on that.
                let (turn, off) = if self.wide <= 0. { (0., 0.) } else if side == 0 { (0., self.wide / 2. + front) } else { (180., self.wide / 2. + front) };
                let left = [-way[1], way[0]];
                let sign = if side == 0 { 1. } else { -1. };
                let yaw = way[1].atan2(way[0]).to_degrees() + turn;
                let (sn, cs) = yaw.to_radians().sin_cos();
                let shift = -(lo + hi) / 2.;
                if !curb.is_empty() {
                    let on = Row { line: curb.clone(), ..self.clone() };
                    let a = on.at(s).0;
                    let mut t = w;
                    for _ in 0..8 { let b = on.at(s + t).0; t += w - (b[0] - a[0]).hypot(b[1] - a[1]) }
                    let b = on.at(s + t).0;
                    let way = [(b[0] - a[0]) / w, (b[1] - a[1]) / w];
                    let yaw = way[1].atan2(way[0]).to_degrees() + turn;
                    let (sn, cs) = yaw.to_radians().sin_cos();
                    let at = [(a[0] + b[0]) / 2. - way[1] * sign * front + cs * shift, (a[1] + b[1]) / 2. + way[0] * sign * front + sn * shift];
                    out.push(Put { mesh: self.things[k].clone(), at, high: High::On { sink: self.sink, on: Vec::new() }, rot: [0., 0., yaw], lean: 0., kind: self.kind.clone(), props: Default::default(), span: self.span.clone() });
                    s += t + self.gap;
                    (last, i) = (k, i + 1);
                    continue;
                }
                let at = [p[0] + left[0] * sign * off + cs * shift, p[1] + left[1] * sign * off + sn * shift];
                out.push(Put { mesh: self.things[k].clone(), at, high: High::On { sink: self.sink, on: Vec::new() }, rot: [0., 0., yaw], lean: 0., kind: self.kind.clone(), props: Default::default(), span: self.span.clone() });
                s += self.every.unwrap_or(w + self.gap).max(0.05);
                (last, i) = (k, i + 1);
            }
        }
        Ok(out)
    }
}

/// Mist that hangs at a place: over the ground there, or at a height of its own.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Mist {
    pub at: [f64; 2],
    pub z: Option<f64>,
    pub r: f64,
    pub much: f64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Place {
    pub land: String,
    pub eye: Option<Eye>,
    /// Other eyes that pictures of it have: what is strewn by distance is counted from the nearest of these.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub seen: Vec<Eye>,
    /// Its sky, as a picture is asked for it.
    #[serde(skip)]
    pub sky: Option<Value>,
    /// How much grows and lies before the eye by itself.
    #[serde(skip)]
    pub wild: f64,
    /// How much it has rained there.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub rain: Option<f64>,
    pub items: Vec<Item>,
    #[serde(skip)]
    pub span: Span,
}

impl Place {
    /// Where it is looked at from: by its own eye, or by those its pictures have.
    pub fn eyes(&self) -> &[Eye] {
        if self.seen.is_empty() { self.eye.as_slice() } else { &self.seen }
    }
}

/// One asset in many places.
#[derive(Debug, Clone)]
pub struct Strewn {
    pub mesh: String,
    pub twins: Arc<Vec<Twin>>,
}

/// A place worked out.
#[derive(Debug, Clone, Default)]
pub struct Laid {
    pub placed: Vec<Placed>,
    pub strewn: Vec<Strewn>,
    /// Where the eye is and what it looks at, and its lens.
    pub eye: Option<([f64; 3], [f64; 3], f64)>,
    /// What came of each strewing.
    pub said: Vec<Value>,
    /// Where water throws up spray, and mist that was put: the middle, how far round, how much.
    pub spray: Vec<(V3, f32, f32)>,
    /// Where the sky's sun went so that it reaches the land before the eye, when a hill stood before it.
    pub sun: Option<[f32; 2]>,
    /// What part of the air before the eye the sun reaches: on the whole, and towards the sun.
    pub open: Option<[f32; 2]>,
}

/// How much of the low air the eye looks through the sun reaches: an engine's fog has one colour for all of it, and
/// under a hill or between houses it is not a lit one.
fn open(place: &Place, there: &[Stood], sun: Option<[f32; 2]>) -> Option<[f32; 2]> {
    let ask = crate::render::sky::SkyAsk::read(place.sky.as_ref()?).ok()?;
    let air = ask.air.clone()?;
    let e = place.eye.as_ref()?;
    let way = crate::render::sky::SkyAsk { sun: sun.unwrap_or(ask.sun), ..ask }.way();
    if way[2] <= 0. { return None }
    let flat = way[0].hypot(way[1]).max(1e-6);
    let to_sun = [(way[0] / flat) as f64, (way[1] / flat) as f64];
    let (f, side) = e.ways();
    let share = |f: [f64; 2], side: [f64; 2], wide: f64| -> Option<f32> {
        let points: Vec<V3> = (0..240).filter_map(|i| {
            let (u, v, w) = ((i as f64 + 0.5) / 240., (i as f64 * 0.618_034).fract() * 2. - 1., (i as f64 * 0.754_878).fract());
            let d = 8. * (air.far as f64 * 0.5 / 8.).max(2.).powf(u);
            let q = [e.at[0] + (f[0] + side[0] * v * wide) * d, e.at[1] + (f[1] + side[1] * v * wide) * d];
            there[0].top(q[0], q[1]).map(|t| [q[0] as f32, q[1] as f32, t.0 + 1.5 + w as f32 * (air.mist * 1.5).max(d as f32 * 0.1)])
        }).collect();
        if points.len() < 24 { return None }
        Some(points.par_iter().filter(|p| !there.iter().any(|h| h.first(**p, way, 2e4).is_some())).count() as f32 / points.len() as f32)
    };
    Some([share(f, side, 0.6)?, share(to_sun, [-to_sun[1], to_sun[0]], 0.25).unwrap_or(1.)])
}

/// A low sun that a hill hides from all the eye looks at lights nothing: it goes to the nearest place from which it reaches some of that,
/// for the picture, its mist and the engine alike. `hold=True` leaves it. Trees are not asked: they let some by.
fn risen(place: &Place, recipe: &Recipe, there: &[Stood]) -> Option<[f32; 2]> {
    let ask = crate::render::sky::SkyAsk::read(place.sky.as_ref()?).ok()?;
    let e = place.eye.as_ref()?;
    if ask.hold || !(0.5..=20.).contains(&ask.sun[1]) || ask.kind == "night" { return None }
    let hills: Vec<&Stood> = there.iter().filter(|s| grown(recipe, &s.mesh).iter().any(|(_, k)| matches!(k, crate::world::Kind::Land(l) if l.high > 20.) || matches!(k, crate::world::Kind::Massif(_)))).collect();
    if hills.is_empty() { return None }
    let (f, side) = e.ways();
    let points: Vec<V3> = [12f64, 25., 45., 75., 120., 190.].iter().flat_map(|d| [-0.45f64, -0.2, 0., 0.2, 0.45].map(|a| (*d, a))).filter_map(|(d, a)| {
        let q = [e.at[0] + (f[0] + side[0] * a) * d, e.at[1] + (f[1] + side[1] * a) * d];
        there[0].top(q[0], q[1]).map(|t| [q[0] as f32, q[1] as f32, t.0 + 1.5])
    }).collect();
    if points.len() < 6 { return None }
    let lit = |sun: [f32; 2]| {
        let way = crate::render::sky::SkyAsk { sun, ..ask.clone() }.way();
        points.par_iter().filter(|p| !hills.iter().any(|h| h.first(**p, way, 2e4).is_some())).count() as f32 / points.len() as f32
    };
    if lit(ask.sun) >= 0.25 { return None }
    let mut all: Vec<(f32, [f32; 2])> = (0..=5).flat_map(|h| (-18..=18).map(move |a| (h as f32 * 2., a as f32 * 5.))).map(|(h, a)| (a.abs() / 12. + h * 0.5, [ask.sun[0] + a, ask.sun[1] + h])).collect();
    all.sort_by(|a, b| a.0.total_cmp(&b.0));
    all.into_iter().map(|c| c.1).find(|s| lit(*s) >= 0.4)
}

/// The most copies one place holds.
pub const MOST: usize = 3_000_000;

/// The assets a place is made of.
pub fn asks(p: &Place) -> impl Iterator<Item = &String> {
    std::iter::once(&p.land).chain(p.items.iter().flat_map(|i| -> Box<dyn Iterator<Item = &String>> {
        match i {
            Item::Put(p) => Box::new(std::iter::once(&p.mesh)),
            Item::Row(r) => Box::new(r.things.iter()),
            Item::Strew(s) => Box::new(s.things.iter().map(|t| &t.0)),
            Item::Mist(_) => Box::new(std::iter::empty()),
        }
    }))
}

/// An asset that is there: its triangles as they were made, and where it stands. Many of one share theirs.
struct Stood {
    mesh: String,
    own: Arc<Own>,
    xf: Xf,
}

struct Own {
    tris: Vec<[V3; 3]>,
    tree: Wide,
    /// A ball round it.
    ball: (V3, f32),
}

impl Own {
    fn new(b: &Built, wet: &[String]) -> Own {
        let m = &b.finished.mesh;
        let p = &m.positions;
        // Nothing stands on water or in a fall.
        let slots = m.u32s("mat").filter(|_| wet.iter().any(|w| b.finished.mats.contains(w)));
        let dry = |t: usize| slots.is_none_or(|s| b.finished.mats.get(s[t] as usize).is_none_or(|n| !wet.contains(n)));
        let tris: Vec<[V3; 3]> = m.corner_verts.par_chunks_exact(3).enumerate().filter(|(i, _)| dry(*i)).map(|(_, t)| [p[t[0] as usize], p[t[1] as usize], p[t[2] as usize]]).collect();
        let (lo, hi) = p.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), q| (std::array::from_fn(|k| a[k].min(q[k])), std::array::from_fn(|k| b[k].max(q[k]))));
        let mid = mul(add(lo, hi), 0.5);
        Own { tree: Bvh::new(tris.clone()).wide(), tris, ball: (mid, p.iter().map(|q| len(sub(*q, mid))).fold(0., f32::max)) }
    }

    /// How much surface there is of it up to each of its triangles.
    fn sums(&self) -> Vec<f64> {
        self.tris.iter().scan(0f64, |all, t| { *all += len(cross(sub(t[1], t[0]), sub(t[2], t[0]))) as f64 / 2.; Some(*all) }).collect()
    }
}

/// Copies that were strewn, to be looked for by place.
struct Many {
    own: Arc<Own>,
    xfs: Vec<Xf>,
    /// The balls round them, by the squares of the map their middles are in.
    balls: Vec<(V3, f32)>,
    net: HashMap<[i32; 2], Vec<u32>>,
    cell: f32,
}

fn scale(xf: &Xf) -> f64 {
    (0..3).map(|r| xf.0[r][0] * xf.0[r][0]).sum::<f64>().sqrt()
}

impl Many {
    /// `reach`: how far from one is asked after.
    fn new(own: Arc<Own>, twins: &[Twin], reach: f32) -> Many {
        let xfs: Vec<Xf> = twins.iter().map(|t| Xf(t.xf.map(|r| r.map(f64::from)))).collect();
        let balls: Vec<(V3, f32)> = xfs.iter().map(|x| (x.point(own.ball.0), own.ball.1 * scale(x) as f32)).collect();
        let cell = (balls.iter().map(|b| b.1).fold(0f32, f32::max) + reach).max(0.05);
        let mut net: HashMap<[i32; 2], Vec<u32>> = HashMap::new();
        for (i, (c, _)) in balls.iter().enumerate() { net.entry([(c[0] / cell).floor() as i32, (c[1] / cell).floor() as i32]).or_default().push(i as u32) }
        Many { own, xfs, balls, net, cell }
    }

    fn one(&self, i: usize) -> Stood {
        Stood { mesh: String::new(), own: self.own.clone(), xf: self.xfs[i] }
    }

    fn within(&self, p: V3, d: f32) -> bool {
        let at = [(p[0] / self.cell).floor() as i32, (p[1] / self.cell).floor() as i32];
        (0..9).any(|k| self.net.get(&[at[0] + k % 3 - 1, at[1] + k / 3 - 1]).is_some_and(|l| l.iter().any(|&i| { let (c, r) = self.balls[i as usize]; len(sub(p, c)) < r + d && within(&self.one(i as usize), p, d) })))
    }
}

/// What it was turned and scaled by, taken back.
fn back(xf: &Xf, d: V3) -> V3 {
    let k2 = scale(xf).powi(2);
    std::array::from_fn(|k| ((0..3).map(|r| xf.0[r][k] * d[r] as f64).sum::<f64>() / k2) as f32)
}

impl Stood {
    fn tri(&self, i: usize) -> [V3; 3] {
        self.own.tris[i].map(|p| self.xf.point(p))
    }

    /// What a ray of the world meets first: how far off, which of its triangles, and where on that.
    fn first(&self, o: V3, d: V3, most: f32) -> Option<(f32, usize, [f32; 2])> {
        let at: V3 = std::array::from_fn(|k| (o[k] as f64 - self.xf.0[k][3]) as f32);
        self.own.tree.first(back(&self.xf, at), back(&self.xf, d), most, |_| true).map(|m| (m.t, m.tri as usize, [m.u, m.v]))
    }

    /// The highest of it at a place on the map.
    fn top(&self, x: f64, y: f64) -> Option<(f32, V3)> {
        const SKY: f32 = 20_000.;
        let (_, i, [u, v]) = self.first([x as f32, y as f32, SKY], [0., 0., -1.], SKY * 2.)?;
        let [a, b, c] = self.tri(i);
        let p = add(a, add(mul(sub(b, a), u), mul(sub(c, a), v)));
        Some((p[2], upward(unit(cross(sub(b, a), sub(c, a))))))
    }
}

fn upward(n: V3) -> V3 {
    if n[2] < 0. { mul(n, -1.) } else { n }
}

/// The turn that takes straight up to a part `t` of the way to `n`, as rows.
fn leaned(n: V3, t: f32) -> [V3; 3] {
    let to = unit(add(mul([0., 0., 1.], 1. - t), mul(n, t)));
    let axis = cross([0., 0., 1.], to);
    let (s, c) = (len(axis), to[2]);
    if s < 1e-6 {
        return [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
    }
    let [x, y, z] = mul(axis, 1. / s);
    let k = 1. - c;
    [[c + x * x * k, x * y * k - z * s, x * z * k + y * s], [y * x * k + z * s, c + y * y * k, y * z * k - x * s], [z * x * k - y * s, z * y * k + x * s, c + z * z * k]]
}

fn rows(r: [V3; 3], at: V3, scale: f32) -> [[f32; 4]; 3] {
    std::array::from_fn(|i| [r[i][0] * scale, r[i][1] * scale, r[i][2] * scale, at[i]])
}

fn times(a: [V3; 3], b: [V3; 3]) -> [V3; 3] {
    std::array::from_fn(|r| std::array::from_fn(|c| (0..3).map(|k| a[r][k] * b[k][c]).sum()))
}

/// Numbers from 0 to 1 for the `i`th of something, the same for ever.
fn luck(i: usize, k: i32, seed: u32) -> f32 {
    noise::unit(noise::hash(i as i32, k, (i >> 31) as i32, seed ^ 0x57e3))
}

/// Works a place out. `built` gives its assets as they were made.
pub fn lay(place: &Place, recipe: &Recipe, built: &dyn Fn(&str) -> Option<Arc<Built>>) -> Result<Laid, RecipeError> {
    let bad = |at: &Span, message: String, fix: &str| RecipeError { at: at.clone(), message, fix: Some(fix.into()) };
    let need = |n: &str, at: &Span| built(n).ok_or_else(|| bad(at, format!("the place has {n:?}, which the recipe does not finish"), "end it with .done()"));
    let mut out = Laid::default();
    let wet: Vec<String> = recipe.waters.iter().map(|w| w.name.clone()).collect();
    let mut owns: HashMap<String, Arc<Own>> = HashMap::new();
    let mut stood = |mesh: &str, b: &Built, xf: Xf| Stood { mesh: mesh.into(), own: owns.entry(mesh.into()).or_insert_with(|| Arc::new(Own::new(b, &wet))).clone(), xf };
    let mut there = vec![stood(&place.land, &*need(&place.land, &place.span)?, Xf::IDENTITY)];
    out.placed.push(Placed { mesh: place.land.clone(), at: [0.; 3], rot: [0.; 3], kind: "Static".into(), props: Default::default(), span: place.span.clone() });
    let round = |x: f64| (x * 1e4).round() / 1e4;
    let waters = waters(recipe, &place.land);
    if let Some(e) = &place.eye {
        let z = |p: [f64; 2]| there[0].top(p[0], p[1]).map_or(0., |t| t.0 as f64);
        let from = [e.at[0], e.at[1], e.z.unwrap_or_else(|| z(e.at) + e.up)];
        out.eye = Some((from, [e.look[0], e.look[1], e.look_z.unwrap_or(from[2])], e.lens));
    }
    let mut all = 0;
    // Along x at its foot, as high as a man; and its front there.
    let foot = |mesh: &str, at: &Span| -> Result<[f64; 3], RecipeError> {
        let b = need(mesh, at)?;
        let p = &b.finished.mesh.positions;
        let of = |lo: f32, hi: f32| p.par_iter().filter(|p| (lo..=hi).contains(&p[2])).map(|p| [p[0], p[0], p[1]]).reduce(|| [f32::MAX, f32::MIN, f32::MAX], |a, b| [a[0].min(b[0]), a[1].max(b[1]), a[2].min(b[2])]);
        let some = of(0.25, 2.2);
        let [lo, hi, front] = if some[1] > some[0] { some } else { of(f32::MIN, f32::MAX) };
        Ok([lo as f64, hi as f64, -front as f64])
    };
    let mut named: Vec<(usize, Arc<Built>)> = Vec::new();
    let mut items: Vec<std::borrow::Cow<Item>> = Vec::new();
    for item in &place.items {
        match item {
            Item::Row(r) => items.extend(r.puts(&|m| foot(m, &r.span))?.into_iter().map(|p| std::borrow::Cow::Owned(Item::Put(p)))),
            i => items.push(std::borrow::Cow::Borrowed(i)),
        }
    }
    for item in &items {
        match &**item {
            Item::Row(_) => {}
            Item::Put(p) => {
                let b = need(&p.mesh, &p.span)?;
                let mut rot = p.rot;
                let mut p = p.clone();
                let z = match &p.high {
                    High::At(z) => *z,
                    High::Under(of) => {
                        // Its own middle is a level place: that lies there.
                        let Some(o) = there.iter().find(|s| s.mesh == *of) else { return Err(bad(&p.span, format!("{of} is not there"), "put() it first")) };
                        let (lo, hi) = o.own.tris.iter().flatten().fold(([f32::MAX; 2], [f32::MIN; 2]), |(a, b), q| (std::array::from_fn(|k| a[k].min(q[k])), std::array::from_fn(|k| b[k].max(q[k]))));
                        let near = (hi[0] - lo[0]) * 0.02;
                        let mut rim: Vec<f32> = o.own.tris.iter().flatten().filter(|q| q[0] < lo[0] + near || q[0] > hi[0] - near || q[1] < lo[1] + near || q[1] > hi[1] - near).map(|q| q[2]).collect();
                        rim.sort_unstable_by(f32::total_cmp);
                        // Where its water leaves it the rim is far lower: that is not what is seen of it.
                        let low = rim.get(rim.len() / 12).copied().unwrap_or(0.);
                        let mid = b.finished.mesh.positions.iter().min_by(|a, b| a[0].hypot(a[1]).total_cmp(&b[0].hypot(b[1]))).map_or(0., |q| q[2]);
                        // In a land far deeper than its rim it would lie over the floor like a lid: there it goes under all of it.
                        let least = o.own.tris.iter().flatten().fold(f32::MAX, |a, q| a.min(q[2]));
                        let low = if least < low - 8. { least - 1. } else { low };
                        round((low - mid) as f64 - 0.25)
                    }
                    High::Same(of) => {
                        let Some(o) = out.placed.iter().rfind(|o| o.mesh == *of) else { return Err(bad(&p.span, format!("put() of {} same={of}, which is not there yet", p.mesh), "put() that first")) };
                        // What was moved from there is moved so far.
                        (p.at, rot) = ([p.at[0] + o.at[0], p.at[1] + o.at[1]], std::array::from_fn(|k| rot[k] + o.rot[k]));
                        o.at[2]
                    }
                    High::Into { of, nth, sink } => {
                        let Some(o) = out.placed.iter().rfind(|o| o.mesh == *of) else { return Err(bad(&p.span, format!("put() of {} into={of}, which is not there yet", p.mesh), "put() that first")) };
                        let rooms: Vec<(Xf, [f64; 5])> = grown(recipe, of).into_iter().flat_map(|(own, k)| match k { crate::world::Kind::Massif(m) => m.hollows.iter().map(|h| (own, *h)).collect(), _ => Vec::new() }).collect();
                        let Some((own, [face, floor, _, high, deep])) = rooms.get(*nth) else { return Err(bad(&p.span, format!("{of} has {} hollows, so nothing goes into its {}", rooms.len(), nth + 1), "cut it one: world.rock(200, \"tower\", hollow=the door), or {\"width\": 12, \"height\": 20, \"depth\": 10}")) };
                        let xf = Xf::at_rot(o.at, o.rot).then_after(own);
                        let a = (face - 90.).to_radians();
                        let mid = xf.point([0., 0., (floor + high * 0.4) as f32]);
                        let way = unit(sub(xf.point([a.cos() as f32, a.sin() as f32, (floor + high * 0.4) as f32]), mid));
                        // Its back is where a way in from outside ends.
                        const OUT: f32 = 6000.;
                        let rock = there.iter().rfind(|s| s.mesh == *of).ok_or_else(|| bad(&p.span, format!("{of} is not there"), "put() it first"))?;
                        let back = rock.first(add(mid, mul(way, OUT)), mul(way, -1.), OUT).map_or(0., |h| OUT - h.0) as f64;
                        // Its deepest place stands a step before that, clear of what the rock does there, and it looks out.
                        let out_by = back + (b.report.bbox_max[1] as f64).min(*deep) + deep * 0.12;
                        p.at = [mid[0] as f64 + way[0] as f64 * out_by + p.at[0], mid[1] as f64 + way[1] as f64 * out_by + p.at[1]];
                        rot[2] += o.rot[2] + face;
                        o.at[2] + floor - sink
                    }
                    High::On { sink, on } => {
                        let floor: Vec<&Stood> = there.iter().filter(|s| if on.is_empty() { s.mesh == place.land } else { on.contains(&s.mesh) }).collect();
                        if floor.is_empty() {
                            return Err(bad(&p.span, format!("put() of {} on {}, which is not there yet", p.mesh, on.join(", ")), "put() that first: on= is an asset put before this one"));
                        }
                        let top = |x: f64, y: f64| floor.iter().filter_map(|s| s.top(x, y)).max_by(|a, b| a.0.total_cmp(&b.0));
                        let Some(mid) = top(p.at[0], p.at[1]) else {
                            return Err(bad(&p.span, format!("there is no ground at ({:.1}, {:.1}) for {}", p.at[0], p.at[1], p.mesh), "say a place on the land (size metres about its middle), a smaller far=, or z= an exact height"));
                        };
                        if p.lean > 0. {
                            // How the ground lies over all it stands on, not at one place.
                            let r = (b.report.bbox_max[0] - b.report.bbox_min[0]).max(b.report.bbox_max[1] - b.report.bbox_min[1]) as f64 / 2.;
                            let h = |x: f64, y: f64| top(p.at[0] + x, p.at[1] + y).map_or(mid.0, |t| t.0);
                            let n = unit([h(-r, 0.) - h(r, 0.), h(0., -r) - h(0., r), 2. * r as f32]);
                            let own = Xf::at_rot([0.; 3], rot);
                            let turned = times(leaned(n, p.lean as f32), std::array::from_fn(|i| std::array::from_fn(|k| own.0[i][k] as f32)));
                            rot = angles(turned);
                        }
                        // On the lowest of what is under its foot, so that no side of it hangs in the air. What is made to
                        // reach under its own ground (roots, a foundation) does, unless it was tipped over.
                        let xf = Xf::at_rot([p.at[0], p.at[1], 0.], rot);
                        let points: Vec<V3> = b.finished.mesh.positions.par_iter().map(|q| xf.point(*q)).collect();
                        let (lo, hi) = points.iter().fold((f32::MAX, f32::MIN), |a, q| (a.0.min(q[2]), a.1.max(q[2])));
                        let own = rot[0] == 0. && rot[1] == 0.;
                        let from = if own { lo.max(0.) } else { lo };
                        let foot: Vec<&V3> = points.iter().filter(|q| q[2] <= from + (hi - from) * 0.06).collect();
                        let step = foot.len().div_ceil(400).max(1);
                        let least = foot.par_iter().step_by(step).filter_map(|q| top(q[0] as f64, q[1] as f64).map(|t| t.0 - if own { 0. } else { q[2] })).reduce(|| f32::MAX, f32::min);
                        // One wider than the slope it stands on would go under: half its height at most.
                        let least = if least == f32::MAX { mid.0 } else { least.max(mid.0 - from - (hi - lo) * 0.5) };
                        // A stone on the land lies in it, unless it was said how deep or stood on its edge.
                        let bed = near::stone(recipe, &p.mesh).filter(|_| *sink == 0. && on.is_empty() && own).map_or(0., |h| h * BEDDED as f64);
                        let sink = sink + bed;
                        round(least as f64 - sink)
                    }
                };
                let at = [round(p.at[0]), round(p.at[1]), z];
                if matches!(item, std::borrow::Cow::Borrowed(_)) { named.push((out.placed.len(), b.clone())) }
                there.push(stood(&p.mesh, &b, Xf::at_rot(at, rot)));
                out.spray.extend(thrown(recipe, &p.mesh, &Xf::at_rot(at, rot)).map_err(|m| bad(&p.span, m, "see art_spec(\"water\")"))?);
                out.placed.push(Placed { mesh: p.mesh.clone(), at, rot: rot.map(round), kind: p.kind.clone(), props: p.props.clone(), span: p.span.clone() });
            }
            Item::Mist(m) => {
                let z = m.z.unwrap_or_else(|| there.iter().filter_map(|s| s.top(m.at[0], m.at[1])).map(|t| t.0 as f64).fold(f64::MIN, f64::max));
                if z > f64::MIN { out.spray.push(([m.at[0] as f32, m.at[1] as f32, z as f32 + m.r as f32 * 0.25], m.r as f32, m.much as f32)) }
            }
            Item::Strew(s) => {
                let sizes = s.things.iter().map(|(n, _)| need(n, &s.span).map(|b| { let (a, z) = (b.report.bbox_min, b.report.bbox_max); ((z[0] - a[0]).max(z[1] - a[1]), z[2] - a[2]) })).collect::<Result<Vec<_>, _>>()?;
                let left = MOST - all;
                let turf = turf(recipe, place).filter(|_| s.on.is_empty());
                let lawn: Vec<bool> = s.things.iter().map(|(n, _)| recipe.assets.iter().find(|a| a.name == *n).is_some_and(|a| a.parts.iter().any(|p| matches!(crate::world::grown(&p.shape), Some(crate::world::Grown { what: crate::world::Kind::Plant(k), .. }) if matches!(k.kind.as_str(), "grass" | "reed" | "moss" | "fern"))))).collect();
                // What was strewn before and is named here.
                let mut copies: HashMap<&str, Many> = HashMap::new();
                for (n, reach) in s.on.iter().map(|n| (n, 0.)).chain(s.near.iter().chain(&s.off).map(|(n, d)| (n, *d as f32))) {
                    let Some(x) = out.strewn.iter().find(|x| x.mesh == *n) else { continue };
                    if copies.get(n.as_str()).is_some_and(|m| m.cell >= reach + 0.05) { continue }
                    let own = stood(n, &*need(n, &s.span)?, Xf::IDENTITY).own;
                    let most = s.near.iter().chain(&s.off).filter(|x| x.0 == *n).fold(reach, |a, x| a.max(x.1 as f32));
                    copies.insert(n, Many::new(own, &x.twins, most));
                }
                let skins: Vec<bool> = s.things.iter().map(|(n, _)| recipe.assets.iter().find(|a| a.name == *n).is_some_and(|a| a.parts.iter().any(|p| matches!(crate::world::grown(&p.shape), Some(crate::world::Grown { what: crate::world::Kind::Plant(k), .. }) if k.kind == "moss")))).collect();
                let beds: Vec<Option<f32>> = s.things.iter().map(|(n, _)| near::stone(recipe, n).map(|h| h as f32)).collect();
                // Trees end where it is too high for them, unless it was said how high they go: two fifths up a mountain, give or take.
                let line = s.height.is_none().then(|| grown(recipe, &place.land).into_iter().find_map(|(_, k)| match k { crate::world::Kind::Land(l) if l.high > 120. && l.kind != "canyon" => Some(l.high as f32), _ => None })).flatten()
                    .map(|high| there[0].own.tris.iter().map(|t| t[0][2]).fold(f32::MAX, f32::min) + there[0].xf.0[2][3] as f32 + 0.42 * high);
                let trees: Vec<bool> = s.things.iter().map(|(n, _)| grown(recipe, n).iter().any(|(_, k)| matches!(k, crate::world::Kind::Tree(t) if t.high > 4.))).collect();
                let lines: Vec<Option<f32>> = trees.iter().map(|t| line.filter(|_| *t && s.on.is_empty())).collect();
                let mut got = if s.round.is_empty() {
                    strew(s, place, &there, &copies, waters.as_ref(), &sizes, (turf, &lawn, &beds, &skins, &lines, &trees), left).map_err(|(message, fix)| bad(&s.span, message, &fix))?
                } else {
                    let mut feet: Vec<Stood> = there.iter().filter(|t| s.round.contains(&t.mesh)).map(|t| Stood { mesh: String::new(), own: t.own.clone(), xf: t.xf }).collect();
                    for x in out.strewn.iter().filter(|x| s.round.contains(&x.mesh)) {
                        let own = stood(&x.mesh, &*need(&x.mesh, &s.span)?, Xf::IDENTITY).own;
                        feet.extend(x.twins.iter().map(|t| Stood { mesh: String::new(), own: own.clone(), xf: Xf(t.xf.map(|r| r.map(f64::from))) }));
                    }
                    about(s, place, &there[0], &feet, waters.as_ref(), (turf, &lawn))
                };
                // The eye stands in none of them, nor with its nose to one.
                for e in place.eyes() {
                    let z = e.z.map(|z| z as f32).or_else(|| there[0].top(e.at[0], e.at[1]).map(|t| t.0 + e.up as f32));
                    let eye = [e.at[0] as f32, e.at[1] as f32, z.unwrap_or(0.)];
                    for ((name, _), twins) in s.things.iter().zip(&mut got) {
                        let b = need(name, &s.span)?;
                        let (lo, hi) = (b.report.bbox_min, b.report.bbox_max);
                        let (mid, r) = (mul(add(lo, hi), 0.5), len(sub(hi, lo)) * 0.5);
                        let xf = |t: &Twin| Xf(t.xf.map(|r| r.map(f64::from)));
                        let by = |t: &Twin| { let x = xf(t); len(sub(x.point(mid), eye)) < r * scale(&x) as f32 + CLEAR };
                        if !twins.iter().any(by) { continue }
                        let own = stood(name, &b, Xf::IDENTITY).own;
                        twins.retain(|t| !by(t) || { let one = Stood { mesh: String::new(), own: own.clone(), xf: xf(t) }; !within(&one, eye, CLEAR) && !inside(&one, eye) });
                    }
                }
                let n: usize = got.iter().map(Vec::len).sum();
                all += n;
                let mut said = json!({"strew": s.things.iter().map(|t| t.0.as_str()).collect::<Vec<_>>().join(", "), "n": n});
                if s.n.is_some_and(|w| (n as f64) < w as f64 * 0.98) || n == 0 {
                    said["note"] = json!(format!("{}:{}: {n} of {} found room: a wider slope=, height= or near=, less keep=, or clump= nearer 0", s.span.file, s.span.line, s.n.map_or("any".into(), |n| n.to_string())));
                }
                // What came by itself is no fault of any line.
                if !s.things[0].0.starts_with(near::NAME) { out.said.push(said) }
                for ((name, _), twins) in s.things.iter().zip(got) {
                    if twins.is_empty() { continue }
                    match out.strewn.iter_mut().find(|x| x.mesh == *name) {
                        Some(x) => Arc::make_mut(&mut x.twins).extend(twins),
                        None => out.strewn.push(Strewn { mesh: name.clone(), twins: Arc::new(twins) }),
                    }
                }
            }
        }
    }
    if let (Some(e), Some((from, ..))) = (&place.eye, out.eye) {
        let (mut hid, mut all) = (false, Vec::new());
        for (i, b) in named {
            let p = &out.placed[i];
            let some = upper(e, p, &b);
            if let Some(note) = behind(e, from, &there[0], p, &some) { out.said.push(json!({"put": p.mesh, "note": note})); hid = true }
            if some.len() >= 12 { all.push(some) }
        }
        // Up is one way to see them; a few steps aside is most often the better one.
        if let Some([x, y]) = hid.then(|| aside(e, from, &there[0], &all)).flatten() {
            out.said.push(json!({"put": place.land, "note": format!("{}:{}: eye=({x}, {y}) sees all that was put, from as high over the ground there", place.span.file, place.span.line)}));
        }
    }
    out.sun = risen(place, recipe, &there);
    out.open = open(place, &there, out.sun);
    out.said.extend(sound::told(place, recipe, &there[0], &out, built));
    Ok(out)
}

/// Points of a thing's upper half that are in the picture: a foot in a dip is nothing to speak of.
fn upper(e: &Eye, p: &Placed, b: &Built) -> Vec<V3> {
    let points = &b.finished.mesh.positions;
    let xf = Xf::at_rot(p.at, p.rot);
    let half = (b.report.bbox_min[2] + b.report.bbox_max[2]) / 2.;
    let some: Vec<V3> = points.iter().step_by(points.len().div_ceil(600).max(1)).filter(|q| q[2] >= half).map(|q| xf.point(*q)).filter(|q| e.sees([q[0] as f64, q[1] as f64]).is_some()).take(160).collect();
    some
}

/// What share of some points is seen from a place over the land.
fn shows(land: &Stood, o: [f64; 3], some: &[V3]) -> f64 {
    let o = o.map(|x| x as f32);
    some.iter().filter(|q| { let d = sub(**q, o); let l = len(d); land.first(o, mul(d, 1. / l), l * 0.995).is_none() }).count() as f64 / some.len().max(1) as f64
}

/// The nearest place to stand from which all that was put is seen over the ground, looking the same way.
fn aside(e: &Eye, from: [f64; 3], land: &Stood, all: &[Vec<V3>]) -> Option<[f64; 2]> {
    let far = (e.look[0] - e.at[0]).hypot(e.look[1] - e.at[1]);
    let up = from[2] - land.top(e.at[0], e.at[1])?.0 as f64;
    let (f, s) = e.ways();
    for r in [0.02, 0.04, 0.07, 0.11, 0.16, 0.22].map(|k| k * far) {
        // To the sides first, then back, then on.
        for a in [90f64, -90., 45., -45., 135., -135., 180., 0.] {
            let (sn, cs) = a.to_radians().sin_cos();
            let at = [0, 1].map(|k| (e.at[k] + r * (cs * f[k] + sn * s[k])).round());
            let Some(z) = land.top(at[0], at[1]).map(|t| t.0 as f64 + up) else { continue };
            // Not with its nose to a slope either.
            let ahead = [at[0] + f[0], at[1] + f[1]].map(|x| x as f32);
            let level = unit([ahead[0] - at[0] as f32, ahead[1] - at[1] as f32, 0.05]);
            if land.first([at[0] as f32, at[1] as f32, z as f32], level, (far * 0.12) as f32).is_some() { continue }
            if all.iter().all(|q| shows(land, [at[0], at[1], z], q) > 0.5) { return Some(at) }
        }
    }
    None
}

/// Says when the ground hides a thing that was put into the picture, and from how high it would be seen.
fn behind(e: &Eye, from: [f64; 3], land: &Stood, p: &Placed, some: &[V3]) -> Option<String> {
    if some.len() < 12 { return None }
    let shows = |up: f64| shows(land, [from[0], from[1], from[2] + up], some);
    let now = shows(0.);
    if now > 0.12 { return None }
    let more = [2., 4., 7., 11., 16., 24., 35., 50., 80., 120.].into_iter().find(|u| shows(*u) > 0.6);
    let fix = more.map_or("an eye somewhere else sees it".into(), |u| format!("up={} sees it", round_up(e.up + u)));
    Some(format!("{}:{}: the ground hides {} from the eye ({:.0}% of its upper half shows): {fix}, or lay the land lower there (world.terrain plan=, pads=)", p.span.file, p.span.line, p.mesh, now * 100.))
}

fn round_up(x: f64) -> f64 {
    if x < 10. { (x * 2.).ceil() / 2. } else { x.ceil() }
}

/// Degrees round X, Y and Z of a turn, as [`Xf::at_rot`] takes them.
fn angles(r: [V3; 3]) -> [f64; 3] {
    let y = (-r[2][0]).clamp(-1., 1.).asin();
    let (x, z) = if y.cos() > 1e-5 { (r[2][1].atan2(r[2][2]), r[1][0].atan2(r[0][0])) } else { ((-r[1][2]).atan2(r[1][1]), 0.) };
    [x, y, z].map(|a| (a as f64).to_degrees())
}

/// The land's own water and ways, when it has any: how far off they are at a place.
struct Waters {
    n: usize,
    step: f32,
    /// Where the land's middle is.
    at: [f32; 2],
    water: Vec<f32>,
    path: Vec<f32>,
}

fn grown(recipe: &Recipe, asset: &str) -> Vec<(Xf, crate::world::Kind)> {
    recipe.assets.iter().find(|a| a.name == asset).map(|a| a.parts.iter().filter_map(|p| crate::world::grown(&p.shape).map(|g| (p.xf, g.what.clone()))).collect()).unwrap_or_default()
}

/// The cover the land of a place has, where it is of what goes dry.
pub fn turf<'a>(recipe: &'a Recipe, place: &Place) -> Option<&'a crate::tex::cover::Cover> {
    let land = recipe.assets.iter().find(|a| a.name == place.land)?;
    recipe.covers.iter().find(|c| land.parts.iter().any(|p| p.mat == c.name)).filter(|c| c.coats[0].dry > 0.)
}

fn waters(recipe: &Recipe, land: &str) -> Option<Waters> {
    grown(recipe, land).into_iter().find_map(|(xf, k)| {
        let crate::world::Kind::Land(l) = k else { return None };
        if l.marks.none() { return None }
        let m = crate::world::land::map(&l).ok()?;
        let off = |v: &[f32]| crate::world::course::off(v, m.n, m.step);
        let at = xf.point([0.; 3]);
        Some(Waters { n: m.n, step: m.step, at: [at[0], at[1]], water: off(&m.wet), path: off(&m.way) })
    })
}

impl Waters {
    fn off(&self, what: &str, p: V3) -> Option<f64> {
        let half = self.step * (self.n - 1) as f32 / 2.;
        let cell = |k: usize| { let x = (p[k] - self.at[k] + half) / self.step; (x > -1. && x < self.n as f32).then(|| (x.round().max(0.) as usize).min(self.n - 1)) };
        let d = if what == "water" { &self.water } else { &self.path }[cell(1)? * self.n + cell(0)?];
        (d < 1e8).then_some(d as f64)
    }
}

/// Where an asset's own water throws up spray, put there.
fn thrown(recipe: &Recipe, asset: &str, put: &Xf) -> Result<Vec<(V3, f32, f32)>, String> {
    use crate::world::water::Water;
    let mut out = Vec::new();
    for (own, k) in grown(recipe, asset) {
        let crate::world::Kind::Water(w) = k else { continue };
        let feet: Vec<(V3, f32, f32)> = match &*w {
            Water::Falls(f) => crate::world::water::feet(f)?,
            Water::Of(l) => crate::world::land::map(l)?.laid.feet.iter().map(|(p, high, half)| (*p, half * 1.1 + high * 0.55, (high * high * 0.06).min(0.8))).collect(),
            Water::Down(d) => { let z = d.pool.unwrap_or(-d.low) as f32; vec![([d.at as f32, -0.25, z + 0.12], d.wide as f32 * 0.42, (d.size[2] / d.n.max(1) as f64 * 0.55 + d.low * 0.1).min(0.35) as f32)] }
            Water::Terraces(_) => Vec::new(),
        };
        out.extend(feet.into_iter().map(|(p, r, much)| (put.point(own.point(p)), r, much)));
    }
    Ok(out)
}

type Wrong = (String, String);
/// What is kept off or near to: things that stand, or "water" and "path", and how far.
type Near<'a> = (Vec<&'a Stood>, Option<&'a Many>, Option<String>, f64);

/// The turf under a strewing, and of each of its things: whether it is of that turf, how high a stone it is, whether it is a skin of moss.
type Lies<'a> = (Option<&'a crate::tex::cover::Cover>, &'a [bool], &'a [Option<f32>], &'a [bool], &'a [Option<f32>], &'a [bool]);

#[allow(clippy::too_many_arguments)]
fn strew(s: &Strew, place: &Place, there: &[Stood], copies: &HashMap<&str, Many>, waters: Option<&Waters>, sizes: &[(f32, f32)], (turf, lawn, beds, skins, lines, trees): Lies, left: usize) -> Result<Vec<Vec<Twin>>, Wrong> {
    let mut on: Vec<&Stood> = there.iter().filter(|t| t.mesh == place.land && s.on.is_empty() || s.on.contains(&t.mesh)).collect();
    if let Some(n) = s.on.iter().find(|n| !copies.contains_key(n.as_str()) && !there.iter().any(|t| t.mesh == **n)) {
        return Err((format!("strew() on {n}, which is not there yet"), "put() or strew() it first: on= is an asset that is there before this".into()));
    }
    let named = |list: &[(String, f64)], word: &str| -> Result<Vec<Near>, Wrong> {
        list.iter().map(|(n, d)| {
            if matches!(n.as_str(), "water" | "path") {
                if waters.is_none() {
                    return Err((format!("strew() {word} {n:?}, and the land has none"), if n == "water" { "world.terrain(streams=[(x, y)], pools=[(x, y, r)]) makes some; or name an asset that was put".into() } else { "world.terrain(paths=[[(x, y), (x, y)]]) makes one; or name an asset that was put".into() }));
                }
                return Ok((Vec::new(), None, Some(n.clone()), *d));
            }
            let some: Vec<&Stood> = there.iter().filter(|t| t.mesh == *n).collect();
            let many = copies.get(n.as_str());
            if some.is_empty() && many.is_none() { Err((format!("strew() {word} {n}, which is not there yet"), "put() or strew() it first, or say \"water\" or \"path\"".into())) } else { Ok((some, many, None, *d)) }
        }).collect()
    };
    let (near, off) = (named(&s.near, "near")?, named(&s.off, "off")?);
    if s.far.is_some() && place.eye.is_none() {
        return Err(("strew() far= is how far from the eye, and the place has none".into(), "world.place(land, eye=(x, y), look=(x, y))".into()));
    }
    let eyes = place.eyes();
    let eye = eyes.first();
    // What the eye must go on seeing: which way it is, how far, how wide to each side of that, and from how high a view of it begins.
    let kept: Vec<[f64; 4]> = match eye {
        None if !s.sight.is_empty() => return Err(("strew() sight= is what the eye goes on seeing, and the place has no eye".into(), "world.place(land, eye=(x, y), look=(x, y))".into())),
        None => Vec::new(),
        Some(e) => {
            let ground = |x: f64, y: f64| there[0].top(x, y).map_or(0., |t| t.0 as f64);
            let from = e.z.unwrap_or_else(|| ground(e.at[0], e.at[1]) + e.up);
            let mut kept = Vec::new();
            for n in &s.sight {
                let some: Vec<&Stood> = there.iter().filter(|t| t.mesh == *n).collect();
                if some.is_empty() { return Err((format!("strew() sight={n}, which was not put there"), "put() it first: sight= is what is put and must be seen".into())) }
                for t in some {
                    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
                    for q in (0..t.own.tris.len()).step_by(t.own.tris.len().div_ceil(4000)).map(|i| t.tri(i)[0]) { (0..3).for_each(|k| (lo[k], hi[k]) = (lo[k].min(q[k]), hi[k].max(q[k]))) }
                    let (x, y) = ((lo[0] + hi[0]) as f64 / 2. - e.at[0], (lo[1] + hi[1]) as f64 / 2. - e.at[1]);
                    let (d, r) = (x.hypot(y), (hi[0] - lo[0]).max(hi[1] - lo[1]) as f64 / 2.);
                    if d > r { kept.push([x.atan2(y), d, (r * 0.7 / d).atan(), (lo[2] as f64 + (hi[2] - lo[2]) as f64 * 0.06 - from) / d]) }
                }
            }
            kept
        }
    };
    let stands = eye.map_or(0., |e| e.z.unwrap_or_else(|| there[0].top(e.at[0], e.at[1]).map_or(0., |t| t.0 as f64) + e.up));
    // Triangles that may bear any, and how much ground they are.
    let (flat, steep) = (s.slope[0].to_radians().cos() as f32, s.slope[1].to_radians().cos() as f32);
    // Near things that were put: only the ground round those counts, so that a few square metres of a wide land are found.
    let round: Vec<Vec<(V3, f32)>> = near.iter().filter(|x| x.1.is_none() && x.2.is_none()).map(|(some, _, _, d)| some.iter().map(|t| (t.xf.point(t.own.ball.0), t.own.ball.1 * scale(&t.xf) as f32 + *d as f32)).collect()).collect();
    let mut tris: Vec<(usize, u32)> = Vec::new();
    let mut sums: Vec<f64> = Vec::new();
    let mut sum = 0f64;
    for (k, g) in on.iter().enumerate() {
        let some: Vec<(u32, f64)> = (0..g.own.tris.len()).into_par_iter().filter_map(|i| {
            let t = g.tri(i);
            let n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
            let a = len(n);
            if a <= 0. { return None }
            let up = n[2] / a;
            if up > flat + 1e-5 || up < steep - 1e-5 { return None }
            if let Some([lo, hi]) = s.height {
                if t.iter().all(|p| (p[2] as f64) < lo) || t.iter().all(|p| p[2] as f64 > hi) { return None }
            }
            if !round.is_empty() {
                let mid = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
                let r = t.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max);
                if !round.iter().all(|some| some.iter().any(|(c, reach)| len(sub(mid, *c)) < reach + r)) { return None }
            }
            if let Some([_, far]) = s.far {
                let mid = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
                let r = t.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max) as f64;
                // Too far from every eye, or behind it by more than its own size.
                if !eyes.iter().any(|e| {
                    let (d, (f, _)) = ([mid[0] as f64 - e.at[0], mid[1] as f64 - e.at[1]], e.ways());
                    d[0].hypot(d[1]) - r <= far && d[0] * f[0] + d[1] * f[1] >= -r - 2.
                }) { return None }
            }
            Some((i as u32, a as f64 / 2.))
        }).collect();
        for (i, a) in some { sum += a; tris.push((k, i)); sums.push(sum); }
    }
    // Of copies each is drawn as one, and then a place on it: thousands of them are not laid out triangle by triangle.
    let whole: Vec<(Vec<f64>, Vec<Stood>)> = s.on.iter().filter_map(|n| copies.get(n.as_str())).map(|m| {
        let near = |i: &usize| s.far.is_none_or(|[_, far]| { let (c, r) = m.balls[*i]; eyes.iter().any(|e| (c[0] as f64 - e.at[0]).hypot(c[1] as f64 - e.at[1]) < far + r as f64) });
        (m.own.sums(), (0..m.xfs.len()).filter(near).map(|i| m.one(i)).collect())
    }).collect();
    let mut own: Vec<usize> = vec![usize::MAX; on.len()];
    for (w, (sum_of, some)) in whole.iter().enumerate() {
        for t in some {
            sum += sum_of.last().copied().unwrap_or(0.) * scale(&t.xf).powi(2);
            tris.push((on.len(), u32::MAX));
            sums.push(sum);
            on.push(t);
            own.push(w);
        }
    }
    let mut out: Vec<Vec<Twin>> = vec![Vec::new(); s.things.len()];
    if tris.is_empty() { return Ok(out) }
    let most = left.min(MOST);
    let want = s.n.map_or(most, |n| n as usize);
    let tries = if s.n.is_some() { want.saturating_mul(40).max(4000) } else {
        let t = s.per * sum;
        // Fewer grow far off: that is allowed for before it is said to be too much.
        if t > MOST as f64 * if s.thin.is_some() || s.far.is_some() { 12. } else { 1. } {
            return Err((format!("strew() of {} a square metre on {:.0} square metres would be {:.1} million; {} million are the most a place holds", s.per, sum, t / 1e6, MOST / 1_000_000), "a smaller per_m2, far=(0, 60) for only what is seen near by, thin=20 for fewer far off, or n=".into()));
        }
        t.ceil() as usize
    };
    let wide = |k: usize| sizes[k].0;
    let keep = s.keep.map(|k| k as f32);
    let shares: f64 = s.things.iter().map(|t| t.1).sum();
    let patch = s.patch.unwrap_or_else(|| (sizes.iter().map(|z| z.0).fold(0f32, f32::max) as f64 * 5.).clamp(1.5, 80.)) as f32;
    let clump = s.clump as f32;
    // Trees: a wood is thick in itself, and between two there is open ground.
    let wood = s.on.is_empty() && !trees.is_empty() && trees.iter().all(|t| *t);
    let field = |p: V3, k: u32| { let q = [p[0] / patch, p[1] / patch, p[2] / patch]; noise::smooth(q, s.seed ^ k, [0; 3]) + 0.45 * noise::smooth(mul(q, 2.7), s.seed ^ k ^ 77, [0; 3]) };
    let solid: Vec<&Stood> = there.iter().filter(|t| t.mesh != place.land).collect();
    let skins: Vec<bool> = skins.iter().map(|m| *m && !s.tumble).collect();
    // Out of the clumps they stand far apart: as near as within one they would in the end fill the clearings too.
    let loose = |there_is: f32| 1. + if wood { 9. } else { 5. } * clump * (1. - there_is);
    let find = |i: usize| -> Option<(usize, Twin, f32, f32)> {
        // Even over the ground: each next one is a golden step on.
        let u0 = ((i as f64 + 0.5) * 0.618_033_988_749_895 + luck(0, 9, s.seed) as f64).fract();
        let t = sums.partition_point(|x| *x <= u0 * sum).min(sums.len() - 1);
        let (g, tri) = tris[t];
        let tri = if tri == u32::MAX { let l = &whole[own[g]].0; l.partition_point(|x| *x <= luck(i, 13, s.seed) as f64 * l.last().copied().unwrap_or(0.)).min(l.len() - 1) } else { tri as usize };
        let [a, b, c] = on[g].tri(tri);
        let (r, q) = (luck(i, 1, s.seed).sqrt(), luck(i, 2, s.seed));
        let p = add(mul(a, 1. - r), add(mul(b, r * (1. - q)), mul(c, r * q)));
        let n = unit(cross(sub(b, a), sub(c, a)));
        if own[g] != usize::MAX && !(steep - 1e-5..=flat + 1e-5).contains(&n[2]) { return None }
        if let Some([lo, hi]) = s.height {
            // Its edge is no line.
            let z = p[2] as f64 + (hi - lo).min(40.) * 0.08 * field(p, 31) as f64;
            if z < lo || z > hi { return None }
        }
        let mut grow = 1f32;
        if let Some([from, to]) = s.far {
            let d = eyes.iter().filter_map(|e| e.sees([p[0] as f64, p[1] as f64])).min_by(f64::total_cmp)?;
            if d < from || d > to { return None }
            // It ends by thinning out.
            if to > from && luck(i, 12, s.seed) as f64 > (to - d) / ((to - from) * 0.25) { return None }
        }
        if let (Some(t), Some(d)) = (s.thin, eyes.iter().map(|e| (p[0] as f64 - e.at[0]).hypot(p[1] as f64 - e.at[1])).min_by(f64::total_cmp)) {
            let k = (t / d.max(t)).powi(2).max(0.02) as f32;
            if luck(i, 3, s.seed) > k { return None }
            grow = k.powf(-0.35).min(3.);
        }
        // In clumps, and those thick in one part of the land and thin in another.
        let [from, to] = if wood { [-0.17 + 0.20 * clump, -0.02 + 0.20 * clump] } else { [-0.15 + 0.35 * clump, 0.15 + 0.35 * clump] };
        let there_is = if clump > 0. { smoothstep(from, to, field(p, 5) + if wood { 1.05 } else { 0.75 } * noise::smooth(mul(p, 1. / (patch * 7.)), s.seed ^ 6, [0; 3])) } else { 1. };
        if luck(i, 4, s.seed) > (1. - clump) * if wood { 1. - (1.4 * clump).min(0.97) * (1. - there_is) } else { 1. } + clump * there_is { return None }
        for (some, many, word, d) in &near {
            let ok = match word { Some(w) => waters.and_then(|x| x.off(w, p)).is_some_and(|o| o <= *d), None => some.iter().any(|t| within(t, p, *d as f32)) || many.is_some_and(|m| m.within(p, *d as f32)) };
            if !ok { return None }
        }
        for (some, many, word, d) in &off {
            let is = match word { Some(w) => waters.and_then(|x| x.off(w, p)).is_some_and(|o| o < *d), None => some.iter().any(|t| within(t, p, *d as f32)) || many.is_some_and(|m| m.within(p, *d as f32)) };
            if is { return None }
        }
        // Inside something that was put there: the first of it straight up is met from within.
        let o = add(p, add(mul(n, 0.02), [0., 0., 0.01]));
        if solid.iter().any(|t| t.first(o, [0., 0., 1.], 2000.).is_some_and(|m| { let [a, b, c] = t.tri(m.1); cross(sub(b, a), sub(c, a))[2] > 0. })) { return None }
        // Which of them: each kind has ground of its own where they stand in clumps.
        let mut pick = luck(i, 5, s.seed);
        let mut kind = 0;
        if s.things.len() > 1 {
            let w: Vec<f32> = s.things.iter().enumerate().map(|(k, t)| (t.1 / shares) as f32 * if clump > 0. { (1. + 2.5 * clump * field(p, 100 + k as u32)).max(0.02) } else { 1. }).collect();
            pick *= w.iter().sum::<f32>();
            kind = w.iter().position(|w| { pick -= w; pick < 0. }).unwrap_or(w.len() - 1);
        }
        let [lo, hi] = s.scale.map(|x| x as f32);
        let mut size = lo + (hi - lo) * luck(i, 6, s.seed);
        // A colony of moss: few large ones, many small about them.
        if skins[kind] { size *= 0.35 + 0.85 * luck(i, 14, s.seed).powi(2) }
        // In a clump they came up together: here a stand of old ones, there one of young.
        if clump > 0. && !skins[kind] { size += (lo + (hi - lo) * (0.5 + 1.1 * field(p, 47)).clamp(0., 1.) - size) * 0.55 * clump }
        // Smaller at the edge of a clump.
        size *= grow * (1. - 0.3 * clump * (1. - there_is));
        // And low ones, fewer and fewer, up to where none grow.
        if let Some(z) = lines[kind] {
            let over = (p[2] - z) / (0.24 * (z.abs() + 100.)) + 0.9 * field(p, 48);
            if luck(i, 15, s.seed) < smoothstep(-0.7, 0.25, over) { return None }
            size *= 1. - 0.5 * smoothstep(-1., 0.2, over);
        }
        if let Some(e) = eye.filter(|_| !kept.is_empty()) {
            let (x, y) = (p[0] as f64 - e.at[0], p[1] as f64 - e.at[1]);
            let (d, r) = (x.hypot(y).max(0.01), (sizes[kind].0 * size) as f64 / 2.);
            let high = (p[2] as f64 + (sizes[kind].1 * size) as f64 - stands) / d;
            let turn = |a: f64| (x.atan2(y) - a + std::f64::consts::PI).rem_euclid(std::f64::consts::TAU) - std::f64::consts::PI;
            if kept.iter().any(|k| d < k[1] && high > k[3] && turn(k[0]).abs() < k[2] + (r / d).atan()) { return None }
        }
        let turn = luck(i, 7, s.seed) * std::f32::consts::TAU;
        let (sn, cs) = turn.sin_cos();
        let mut r = [[cs, -sn, 0.], [sn, cs, 0.], [0., 0., 1.]];
        let mut down = 0f32;
        if s.tumble {
            // Any way up, each as likely.
            let (z, a) = (luck(i, 10, s.seed) * 2. - 1., luck(i, 11, s.seed) * std::f32::consts::TAU);
            let w = (1. - z * z).max(0.).sqrt();
            r = times(leaned([w * a.cos(), w * a.sin(), z.max(-0.999)], 1.), r);
        } else {
            // None stands quite straight.
            let (a, b) = (luck(i, 10, s.seed) - 0.5, luck(i, 11, s.seed) - 0.5);
            let (wide, high) = (sizes[kind].0 * size, sizes[kind].1 * size);
            let (mut n, mut loose) = (n, 0.12);
            // A slab lies as the ground does under all of it, not as the one triangle at its middle; and not where that is so uneven that it would rock.
            if s.tilt >= 0.5 && s.on.is_empty() && wide > 0.4 && wide > high * 4. {
                let reach = wide * 0.6;
                let round: Vec<([f32; 2], f32)> = (0..8).filter_map(|k| { let (sn, cs) = (k as f32 * std::f32::consts::TAU / 8.).sin_cos(); there[0].top((p[0] + cs * reach) as f64, (p[1] + sn * reach) as f64).map(|t| ([cs, sn], t.0)) }).collect();
                if round.len() == 8 {
                    let [a, b] = [0, 1].map(|i| round.iter().map(|(w, z)| z * w[i]).sum::<f32>() / 4.);
                    down = (p[2] - round.iter().map(|x| x.1).sum::<f32>() / 8.).max(0.);
                    if round.iter().any(|(w, z)| p[2] - down + a * w[0] + b * w[1] - z > 0.04 + high * 0.5) { return None }
                    (n, loose) = (unit([-a / reach, -b / reach, 1.]), 0.48 * high / wide);
                }
            }
            let way = unit([n[0] * s.tilt as f32 + a * loose, n[1] * s.tilt as f32 + b * loose, 1. - s.tilt as f32 + n[2] * s.tilt as f32]);
            r = times(leaned(way, 1.), r);
        }
        let v = s.tint as f32;
        let (mut light, mut warm) = (1. - v * luck(i, 8, s.seed), v * 0.6 * (luck(i, 9, s.seed) - 0.5));
        // Grass is straw where the turf under it is.
        if let Some(c) = turf.filter(|_| lawn[kind]) {
            let [dry, lush] = crate::render::cover::dry_at(c, p);
            light *= 1. - 0.26 * dry - 0.34 * lush;
            warm += 0.34 * dry - 0.22 * lush;
        }
        let tint = [light * (1. + warm), light, light * (1. - warm)].map(|x| (x.clamp(0., 1.) * 255.).round() as u8);
        let mut at = if s.sink != 0. { add(p, mul([0., 0., -1.], s.sink as f32 * size)) } else { p };
        at[2] -= down;
        // A stone lies in the ground and not on it: a part of it under the lowest place it stands over.
        if let Some(high) = beds[kind].filter(|_| s.on.is_empty() && !s.tumble) {
            let (high, reach) = (high * size, sizes[kind].0 * size * 0.36);
            let low = (0..6).filter_map(|k| { let (sn, cs) = (k as f32 * std::f32::consts::TAU / 6.).sin_cos(); there[0].top((p[0] + cs * reach) as f64, (p[1] + sn * reach) as f64) }).map(|t| t.0).fold(p[2], f32::min);
            at[2] = at[2].min(low.max(p[2] - high * 0.45) - high * BEDDED);
        }
        // Moss lies on a stone as a skin: as wide as the stone goes on under it, turned as that is, and let in as far as that is round.
        if skins[kind] {
            let high = sizes[kind].1 * size / 2.;
            let mut wide = sizes[kind].0 * size * 0.40;
            let (e1, e2) = { let a = unit(cross(n, if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] })); (a, cross(n, a)) };
            let mut fits = None;
            for _ in 0..6 {
                let lift = wide * 0.8 + 0.01;
                let round: Vec<Option<f32>> = (0..10).map(|k| {
                    let (sn, cs) = (k as f32 * std::f32::consts::TAU / 10.).sin_cos();
                    let from = add(p, add(mul(n, lift), add(mul(e1, cs * wide), mul(e2, sn * wide))));
                    on[g].first(from, mul(n, -1.), lift * 2.).map(|h| lift - h.0)
                }).collect();
                if let Some(z) = round.into_iter().collect::<Option<Vec<f32>>>() {
                    let (mut a, mut b, mut m) = (0., 0., 0.);
                    for (k, z) in z.iter().enumerate() { let (sn, cs) = (k as f32 * std::f32::consts::TAU / 10.).sin_cos(); a += z * cs; b += z * sn; m += z }
                    let (a, b, m) = (a / 5. / wide, b / 5. / wide, m / 10.);
                    let low = z.iter().enumerate().map(|(k, z)| { let (sn, cs) = (k as f32 * std::f32::consts::TAU / 10.).sin_cos(); z - (a * cs + b * sn) * wide }).fold(m, f32::min);
                    let k = wide / (sizes[kind].0 * size * 0.40);
                    // Its skirt goes down by most of its height, and its middle must still stand out of the stone.
                    if low > -high * k * 0.60 { fits = Some((k, unit(add(n, add(mul(e1, -a), mul(e2, -b)))), low.min(0.) * 0.6)); break }
                }
                wide *= 0.72;
            }
            let (k, way, low) = fits?;
            size *= k;
            r = times(leaned(way, 1.), [[cs, -sn, 0.], [sn, cs, 0.], [0., 0., 1.]]);
            at = add(p, mul(way, low));
        }
        Some((kind, Twin { xf: rows(r, at, size), tint: [tint[0], tint[1], tint[2], 255] }, size, loose(there_is)))
    };
    // Those too near one that stands already are left out, in the order they were tried.
    let gap = |k: usize, size: f32| keep.unwrap_or(if wide(k) > 0.5 { wide(k) * 0.3 } else { 0. }) * size;
    let most_gap = (0..s.things.len()).map(|k| gap(k, s.scale[1] as f32 * if s.thin.is_some() { 3. } else { 1. })).fold(0f32, f32::max) * loose(0.);
    let mut net: HashMap<[i32; 3], Vec<(V3, f32)>> = HashMap::new();
    let cell = most_gap.max(1e-3);
    let mut n = 0;
    'all: for from in (0..tries).step_by(1 << 16) {
        let some: Vec<_> = (from..(from + (1 << 16)).min(tries)).into_par_iter().map(find).collect();
        for (kind, twin, size, loose) in some.into_iter().flatten() {
            let g = gap(kind, size) * loose;
            if most_gap > 0. {
                let p: V3 = std::array::from_fn(|k| twin.xf[k][3]);
                let at = p.map(|x| (x / cell).floor() as i32);
                let taken = (0..27).any(|c| net.get(&[at[0] + c % 3 - 1, at[1] + c / 3 % 3 - 1, at[2] + c / 9 - 1]).is_some_and(|l| l.iter().any(|(q, r)| len(sub(*q, p)) < (g + r) * 0.5)));
                if taken { continue }
                net.entry(at).or_default().push((p, g));
            }
            out[kind].push(twin);
            n += 1;
            if n >= want { break 'all }
        }
        if s.n.is_none() && n >= most {
            return Err((format!("strew() comes to more than the {} million copies a place holds", MOST / 1_000_000), "a smaller per_m2, or far= and thin=".into()));
        }
    }
    Ok(out)
}

/// How much of a stone's height is in the ground it lies on.
pub const BEDDED: f32 = 0.33;

/// Of the earth heaped about a stone (near.rs, `FEET`) how far out the stone's side comes through it, and how high it is there.
const HEAP: [f32; 2] = [0.62, 0.10];

/// What lies and grows against the foot of things that stand on the land: found from outside, where the ground meets them.
fn about(s: &Strew, place: &Place, land: &Stood, feet: &[Stood], waters: Option<&Waters>, (turf, lawn): (Option<&crate::tex::cover::Cover>, &[bool])) -> Vec<Vec<Twin>> {
    let far = s.far.map_or(100., |f| f[1]);
    let shares: f64 = s.things.iter().map(|t| t.1).sum();
    let up = |x: f32, y: f32, r: f32| -> Option<(f32, V3)> {
        // How the ground lies there at large, not one of its triangles.
        let h = |a: f32, b: f32| land.top((x + a) as f64, (y + b) as f64).map(|t| t.0);
        let mid = h(0., 0.)?;
        let z = |a, b| h(a, b).unwrap_or(mid);
        Some((mid, unit([z(-r, 0.) - z(r, 0.), z(0., -r) - z(0., r), 2. * r])))
    };
    let wet = |p: V3| s.off.iter().any(|(w, d)| waters.and_then(|x| x.off(w, p)).is_some_and(|o| o < *d));
    let steep = s.slope[1].to_radians().cos() as f32;
    let all: Vec<(usize, Twin)> = feet.par_iter().flat_map_iter(|f| {
        let mut out = Vec::new();
        let (c, r) = (f.xf.point(f.own.ball.0), f.own.ball.1 * scale(&f.xf) as f32);
        let Some(d) = place.eyes().iter().map(|e| (c[0] as f64 - e.at[0]).hypot(c[1] as f64 - e.at[1])).min_by(f64::total_cmp) else { return out };
        if d > far + r as f64 { return out }
        let seed = s.seed ^ noise::hash((c[0] * 8.) as i32, (c[1] * 8.) as i32, 7, 0x5e);
        // Where its side goes into the ground, on that way round.
        let meets = |a: f32| -> Option<(V3, f32)> {
            let (sn, cs) = a.sin_cos();
            let mut z = land.top(c[0] as f64, c[1] as f64)?.0;
            let mut at = None;
            for _ in 0..2 {
                let o = [c[0] + cs * r * 1.2, c[1] + sn * r * 1.2, z + 0.04 * r];
                let hit = f.first(o, [-cs, -sn, 0.], r * 2.4)?;
                at = Some(r * 1.2 - hit.0);
                z = land.top((c[0] + cs * at?) as f64, (c[1] + sn * at?) as f64)?.0;
            }
            Some(([c[0] + cs * at?, c[1] + sn * at?, z], at?))
        };
        // The heap about it, if the ground there is even enough for one: where, how it leans, how wide, and how far it is let down so that
        // no part of its rim stands over the ground. About a stone of metres on a bank it hung there like a tent.
        let mound = || -> Option<(f32, V3, f32, f32)> {
            let some: Vec<f32> = (0..12).filter_map(|k| meets(k as f32 * std::f32::consts::TAU / 12.)).map(|m| m.1).collect();
            if some.len() < 6 { return None }
            let wide = some.iter().sum::<f32>() / some.len() as f32;
            let (z, n) = up(c[0], c[1], wide)?;
            if n[2] < 60f32.to_radians().cos() || wet([c[0], c[1], z]) { return None }
            let size = wide / HEAP[0] * 1.05;
            let xf = rows(leaned(n, 1.), [c[0], c[1], z], size);
            let rim = -0.04 * (0.28 / (HEAP[1] * size)).min(1.);
            let mut over = 0f32;
            for k in 0..16 {
                let (sn, cs) = (k as f32 * std::f32::consts::TAU / 16.).sin_cos();
                let q: V3 = std::array::from_fn(|i| xf[i][0] * cs + xf[i][1] * sn + xf[i][2] * rim + xf[i][3]);
                over = over.max(q[2] - land.top(q[0] as f64, q[1] as f64)?.0);
            }
            (over < 0.6 * (HEAP[1] * size).min(0.28)).then_some((z, n, wide, over))
        };
        let mound = mound();
        if s.n.is_some() {
            let Some((z, n, wide, over)) = mound else { return out };
            if n[2] < steep { return out }
            let (sn, cs) = (luck(0, 1, seed) * std::f32::consts::TAU).sin_cos();
            let turned = times(leaned(n, 1.), [[cs, -sn, 0.], [sn, cs, 0.], [0., 0., 1.]]);
            // About a large one no higher than about a small one: earth and leaves, not a hill.
            let size = wide / HEAP[0] * (0.95 + 0.2 * luck(0, 2, seed));
            let low = (0.28 / (HEAP[1] * size)).min(1.);
            let mut xf = rows(turned, [c[0], c[1], z - over], size);
            xf.iter_mut().for_each(|r| r[2] *= low);
            out.push((0, Twin { xf, tint: [255; 4] }));
            return out;
        }
        // Fewer and larger far off, as all that is strewn is.
        let less = s.thin.map_or(1., |t| (t / d.max(t)).powi(2).max(0.05));
        let many = ((std::f32::consts::TAU * r * 0.8) as f64 * s.per * less).min(400.);
        for k in 0..many.floor() as usize + (luck(1, 0, seed) < many.fract() as f32) as usize {
            let a = (k as f32 * 0.618_034 + luck(k, 3, seed) * 0.2).fract() * std::f32::consts::TAU;
            // It stands thick on one side and hardly on another.
            if noise::smooth([a.cos() * 1.3, a.sin() * 1.3, (seed & 255) as f32], 3, [0; 3]) < -0.42 + luck(k, 4, seed) * s.clump as f32 { continue }
            let Some((q, by)) = meets(a) else { continue };
            let out_by = r * 0.02 + luck(k, 5, seed).powi(2) * (0.12 + 0.35 * by).min(0.9);
            let (x, y) = (q[0] + a.cos() * out_by, q[1] + a.sin() * out_by);
            let Some((z, n)) = up(x, y, 0.25) else { continue };
            if n[2] < steep || wet([x, y, z]) { continue }
            let mut pick = luck(k, 6, seed) * shares as f32;
            let kind = s.things.iter().position(|t| { pick -= t.1 as f32; pick < 0. }).unwrap_or(s.things.len() - 1);
            let size = (s.scale[0] + (s.scale[1] - s.scale[0]) * luck(k, 7, seed) as f64) as f32 * (less as f32).powf(-0.35).min(2.);
            let (sn, cs) = (luck(k, 8, seed) * std::f32::consts::TAU).sin_cos();
            let turned = times(leaned(n, s.tilt as f32), [[cs, -sn, 0.], [sn, cs, 0.], [0., 0., 1.]]);
            let v = s.tint as f32;
            // On the heap that lies there.
            let heap = mound.map_or(0., |m| ((HEAP[1] * by / HEAP[0]).min(0.28) * 0.8 * (1. - out_by / (by * (1. / HEAP[0] - 1.))).max(0.) - m.3).max(0.));
            let p = [x, y, z + heap - s.sink as f32 * size];
            let (mut light, mut warm) = (1. - v * luck(k, 9, seed), v * 0.6 * (luck(k, 10, seed) - 0.5));
            if let Some(c) = turf.filter(|_| lawn[kind]) { let [dry, lush] = crate::render::cover::dry_at(c, p); light *= 1. - 0.26 * dry - 0.34 * lush; warm += 0.34 * dry - 0.22 * lush }
            let tint = [light * (1. + warm), light, light * (1. - warm)].map(|x| (x.clamp(0., 1.) * 255.).round() as u8);
            out.push((kind, Twin { xf: rows(turned, p, size), tint: [tint[0], tint[1], tint[2], 255] }));
        }
        out
    }).collect();
    let mut out = vec![Vec::new(); s.things.len()];
    for (k, t) in all { out[k].push(t) }
    out
}

/// How far from the eye what is strewn is kept, in metres.
const CLEAR: f32 = 0.7;

/// So many ways all round.
fn all_round() -> impl Iterator<Item = V3> {
    const WAYS: usize = 14;
    (0..WAYS).map(|i| {
        let z = 1. - (i as f32 + 0.5) / WAYS as f32 * 2.;
        let (s, c) = (i as f32 * 2.399_963).sin_cos();
        let r = (1. - z * z).sqrt();
        [r * c, r * s, z]
    })
}

/// Whether a place is inside of it: whichever way one looks, nearly, what is met first is seen from its back.
fn inside(t: &Stood, p: V3) -> bool {
    all_round().filter(|d| t.first(p, *d, 2000.).is_some_and(|m| { let [a, b, c] = t.tri(m.1); dot(cross(sub(b, a), sub(c, a)), *d) > 0. })).count() >= 12
}

/// Whether anything of it is within `d` of a place.
fn within(t: &Stood, p: V3, d: f32) -> bool {
    // Looked for with rays all round: near enough for where a bush may stand.
    all_round().any(|w| t.first(add(p, [0., 0., 0.05]), w, d).is_some())
}

//! A whole place put together from parts: things stood on its ground, by a map or by where they are in
//! the picture, and others strewn over it by rule (how steep, how high, near what, in clumps), each held
//! as a few numbers. The recipe only says it (`star_place`); worked out here once its parts are built.

pub mod out;

use crate::engine::Built;
use crate::recipe::{Placed, Recipe, RecipeError, Span};
use crate::render::crowd::Twin;
use crate::sculpt::grid::smoothstep;
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::{add, cross, len, mul, sub, unit, Xf, V3};
use serde::Serialize;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::Arc;

/// `art_spec("places")`.
pub const SPEC: &str = r##"A place: a ground, an eye that looks at it, things put on it and others strewn over it by rule. It is the recipe's level.
p = world.place(land, eye=(0, -90), look=(20, 300), up=2, lens=28)   land: an asset (world.terrain in it), left where it lies
  eye look: (x, y) on the ground, up metres over it; or (x, y, z). lens mm. No eye: only a map
p.put(tower, at=(30, 320))         stands on the ground there, on its lowest side; sink= metres into it, yaw= or rot=
p.put(slab, x=.8, far=14)          where it is in the picture: x 0 left to 1 right, far metres from the eye
  z= an exact height   on=asset: stands on that   lean=0..1 with the ground's slope   more names (as put()): kind=, props
  same=tower: exactly where that stands, turned as it is (falls down it)
  into=tower: in the room cut into it by world.rock(200, "tower", hollow=door), looking out ((tower, 1): its second)      p.put(water): a land's own water lies where the land does
p.mist((x, y), r=12, much=.6)      mist that hangs there; falls have their own spray
p.strew({pine: 3, bush: 1}, n=900) over the ground: an asset, a list, or shares. n= how many, or per_m2=
  slope=(0, 35) degrees   height=(5, 60) metres   near={tower: 20} or ("water", 3) within so many metres   off= the same, kept out of
  clump=0..1 in groups, patch= how wide in metres   keep= metres between two   scale=(.8, 1.2)   tilt=0..1 with the ground   sink=
  far=(0, 60) only what the eye sees, so far off   thin=20 past so many metres fewer and larger; from the eye of the picture   on=[asset] grows on those too
  tint=.15 how much one differs from the next   tumble=True lies any way up   seed=
p.sky("cumulus", sun=(40, 25), air="valley")   its sky, light and air: art_spec("sky")
render("valley", size=(1920, 1080))   sees the place by its eye under its sky, unless it says of=, camera= or light=
render("oak", camera={"on": "SM_Oak", "near": 9, "tilt": 4, "lens": 32})   {"from": (x, y), "to": (x, y), "up": 1.7} stands on the ground; never under it
Strewn things are copies: a hundred thousand cost a picture and an engine little more than one. Grass by per_m2 with far= and thin=.
The answer of a build says how many came of each. art_export writes it all (copies, sky, sun, fog); ue_model {art, place: "/Game/Maps/Vale"} makes a level of it."##;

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
    /// Degrees from level.
    pub slope: [f64; 2],
    pub height: Option<[f64; 2]>,
    /// Only so near something, and never so near something.
    pub near: Vec<(String, f64)>,
    pub off: Vec<(String, f64)>,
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
    Strew(Strew),
    Mist(Mist),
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
    /// Another eye that a picture of it has: what is strewn by distance is counted from there.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub seen: Option<Eye>,
    /// Its sky, as a picture is asked for it.
    #[serde(skip)]
    pub sky: Option<Value>,
    pub items: Vec<Item>,
    #[serde(skip)]
    pub span: Span,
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
}

/// The most copies one place holds.
pub const MOST: usize = 3_000_000;

/// The assets a place is made of.
pub fn asks(p: &Place) -> impl Iterator<Item = &String> {
    std::iter::once(&p.land).chain(p.items.iter().flat_map(|i| -> Box<dyn Iterator<Item = &String>> {
        match i {
            Item::Put(p) => Box::new(std::iter::once(&p.mesh)),
            Item::Strew(s) => Box::new(s.things.iter().map(|t| &t.0)),
            Item::Mist(_) => Box::new(std::iter::empty()),
        }
    }))
}

/// An asset that is there: its triangles in the world.
struct Stood {
    mesh: String,
    tris: Vec<[V3; 3]>,
    tree: Wide,
}

impl Stood {
    fn new(mesh: &str, b: &Built, xf: &Xf, wet: &[String]) -> Stood {
        let m = &b.finished.mesh;
        let p: Vec<V3> = m.positions.par_iter().map(|p| xf.point(*p)).collect();
        // Nothing stands on water or in a fall.
        let slots = m.u32s("mat").filter(|_| wet.iter().any(|w| b.finished.mats.contains(w)));
        let dry = |t: usize| slots.is_none_or(|s| b.finished.mats.get(s[t] as usize).is_none_or(|n| !wet.contains(n)));
        let tris: Vec<[V3; 3]> = m.corner_verts.par_chunks_exact(3).enumerate().filter(|(i, _)| dry(*i)).map(|(_, t)| [p[t[0] as usize], p[t[1] as usize], p[t[2] as usize]]).collect();
        Stood { mesh: mesh.into(), tree: Bvh::new(tris.clone()).wide(), tris }
    }

    /// The highest of it at a place on the map.
    fn top(&self, x: f64, y: f64) -> Option<(f32, V3)> {
        const SKY: f32 = 20_000.;
        let m = self.tree.first([x as f32, y as f32, SKY], [0., 0., -1.], SKY * 2., |_| true)?;
        let [a, b, c] = self.tris[m.tri as usize];
        let p = add(a, add(mul(sub(b, a), m.u), mul(sub(c, a), m.v)));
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
    let mut there = vec![Stood::new(&place.land, &*need(&place.land, &place.span)?, &Xf::IDENTITY, &wet)];
    out.placed.push(Placed { mesh: place.land.clone(), at: [0.; 3], rot: [0.; 3], kind: "Static".into(), props: Default::default(), span: place.span.clone() });
    let round = |x: f64| (x * 1e4).round() / 1e4;
    let waters = waters(recipe, &place.land);
    if let Some(e) = &place.eye {
        let z = |p: [f64; 2]| there[0].top(p[0], p[1]).map_or(0., |t| t.0 as f64);
        let from = [e.at[0], e.at[1], e.z.unwrap_or_else(|| z(e.at) + e.up)];
        out.eye = Some((from, [e.look[0], e.look[1], e.look_z.unwrap_or(from[2])], e.lens));
    }
    let mut all = 0;
    for item in &place.items {
        match item {
            Item::Put(p) => {
                let b = need(&p.mesh, &p.span)?;
                let mut rot = p.rot;
                let mut p = p.clone();
                let z = match &p.high {
                    High::At(z) => *z,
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
                        let back = rock.tree.ray(add(mid, mul(way, OUT)), mul(way, -1.), OUT).map_or(0., |h| OUT - h.t) as f64;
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
                        round(least as f64 - sink)
                    }
                };
                let at = [round(p.at[0]), round(p.at[1]), z];
                there.push(Stood::new(&p.mesh, &b, &Xf::at_rot(at, rot), &wet));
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
                let got = strew(s, place, &there, waters.as_ref(), &sizes, (turf, &lawn), left).map_err(|(message, fix)| bad(&s.span, message, &fix))?;
                let n: usize = got.iter().map(Vec::len).sum();
                all += n;
                let mut said = json!({"strew": s.things.iter().map(|t| t.0.as_str()).collect::<Vec<_>>().join(", "), "n": n});
                if s.n.is_some_and(|w| (n as f64) < w as f64 * 0.98) || n == 0 {
                    said["note"] = json!(format!("{}:{}: {n} of {} found room: a wider slope=, height= or near=, less keep=, or clump= nearer 0", s.span.file, s.span.line, s.n.map_or("any".into(), |n| n.to_string())));
                }
                out.said.push(said);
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
    Ok(out)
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
            Water::Of(l) => crate::world::land::map(l)?.laid.feet.iter().map(|(p, high, half)| (*p, half * 1.1 + high * 0.55, (high * 0.22).min(0.8))).collect(),
            Water::Terraces(_) => Vec::new(),
        };
        out.extend(feet.into_iter().map(|(p, r, much)| (put.point(own.point(p)), r, much)));
    }
    Ok(out)
}

type Wrong = (String, String);
/// What is kept off or near to: things that stand, or "water" and "path", and how far.
type Near<'a> = (Vec<&'a Stood>, Option<String>, f64);

#[allow(clippy::too_many_arguments)]
fn strew(s: &Strew, place: &Place, there: &[Stood], waters: Option<&Waters>, sizes: &[(f32, f32)], (turf, lawn): (Option<&crate::tex::cover::Cover>, &[bool]), left: usize) -> Result<Vec<Vec<Twin>>, Wrong> {
    let on: Vec<&Stood> = there.iter().filter(|t| t.mesh == place.land && s.on.is_empty() || s.on.contains(&t.mesh)).collect();
    if let Some(n) = s.on.iter().find(|n| !there.iter().any(|t| t.mesh == **n)) {
        return Err((format!("strew() on {n}, which is not there yet"), "put() it first: on= is an asset put before this".into()));
    }
    let named = |list: &[(String, f64)], word: &str| -> Result<Vec<Near>, Wrong> {
        list.iter().map(|(n, d)| {
            if matches!(n.as_str(), "water" | "path") {
                if waters.is_none() {
                    return Err((format!("strew() {word} {n:?}, and the land has none"), if n == "water" { "world.terrain(streams=[(x, y)], pools=[(x, y, r)]) makes some; or name an asset that was put".into() } else { "world.terrain(paths=[[(x, y), (x, y)]]) makes one; or name an asset that was put".into() }));
                }
                return Ok((Vec::new(), Some(n.clone()), *d));
            }
            let some: Vec<&Stood> = there.iter().filter(|t| t.mesh == *n).collect();
            if some.is_empty() { Err((format!("strew() {word} {n}, which is not there yet"), "put() it first, or say \"water\" or \"path\"".into())) } else { Ok((some, None, *d)) }
        }).collect()
    };
    let (near, off) = (named(&s.near, "near")?, named(&s.off, "off")?);
    if s.far.is_some() && place.eye.is_none() {
        return Err(("strew() far= is how far from the eye, and the place has none".into(), "world.place(land, eye=(x, y), look=(x, y))".into()));
    }
    let eye = place.seen.as_ref().or(place.eye.as_ref());
    // Triangles that may bear any, and how much ground they are.
    let (flat, steep) = (s.slope[0].to_radians().cos() as f32, s.slope[1].to_radians().cos() as f32);
    let mut tris: Vec<(usize, u32)> = Vec::new();
    let mut sums: Vec<f64> = Vec::new();
    let mut sum = 0f64;
    for (k, g) in on.iter().enumerate() {
        let some: Vec<(u32, f64)> = g.tris.par_iter().enumerate().filter_map(|(i, t)| {
            let n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
            let a = len(n);
            if a <= 0. { return None }
            let up = n[2] / a;
            if up > flat + 1e-5 || up < steep - 1e-5 { return None }
            if let Some([lo, hi]) = s.height {
                if t.iter().all(|p| (p[2] as f64) < lo) || t.iter().all(|p| p[2] as f64 > hi) { return None }
            }
            if let (Some([_, far]), Some(e)) = (s.far, eye) {
                let mid = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
                let r = t.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max) as f64;
                let d = (mid[0] as f64 - e.at[0]).hypot(mid[1] as f64 - e.at[1]);
                if d - r > far { return None }
                // Behind the eye by more than its own size.
                let (f, _) = e.ways();
                if (mid[0] as f64 - e.at[0]) * f[0] + (mid[1] as f64 - e.at[1]) * f[1] < -r - 2. { return None }
            }
            Some((i as u32, a as f64 / 2.))
        }).collect();
        for (i, a) in some { sum += a; tris.push((k, i)); sums.push(sum); }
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
    let field = |p: V3, k: u32| { let q = [p[0] / patch, p[1] / patch, p[2] / patch]; noise::smooth(q, s.seed ^ k, [0; 3]) + 0.45 * noise::smooth(mul(q, 2.7), s.seed ^ k ^ 77, [0; 3]) };
    let solid: Vec<&Stood> = there.iter().filter(|t| t.mesh != place.land).collect();
    let find = |i: usize| -> Option<(usize, Twin, f32)> {
        // Even over the ground: each next one is a golden step on.
        let u0 = ((i as f64 + 0.5) * 0.618_033_988_749_895 + luck(0, 9, s.seed) as f64).fract();
        let t = sums.partition_point(|x| *x <= u0 * sum).min(sums.len() - 1);
        let (g, tri) = tris[t];
        let [a, b, c] = on[g].tris[tri as usize];
        let (r, q) = (luck(i, 1, s.seed).sqrt(), luck(i, 2, s.seed));
        let p = add(mul(a, 1. - r), add(mul(b, r * (1. - q)), mul(c, r * q)));
        let n = unit(cross(sub(b, a), sub(c, a)));
        if let Some([lo, hi]) = s.height {
            // Its edge is no line.
            let z = p[2] as f64 + (hi - lo).min(40.) * 0.08 * field(p, 31) as f64;
            if z < lo || z > hi { return None }
        }
        let mut grow = 1f32;
        if let Some([from, to]) = s.far {
            let d = eye?.sees([p[0] as f64, p[1] as f64])?;
            if d < from || d > to { return None }
            // It ends by thinning out.
            if to > from && luck(i, 12, s.seed) as f64 > (to - d) / ((to - from) * 0.25) { return None }
        }
        if let (Some(t), Some(e)) = (s.thin, eye) {
            let d = (p[0] as f64 - e.at[0]).hypot(p[1] as f64 - e.at[1]);
            let k = (t / d.max(t)).powi(2).max(0.02) as f32;
            if luck(i, 3, s.seed) > k { return None }
            grow = k.powf(-0.35).min(3.);
        }
        // In clumps, and those thick in one part of the land and thin in another.
        let there_is = if clump > 0. { smoothstep(-0.15 + 0.35 * clump, 0.15 + 0.35 * clump, field(p, 5) + 0.75 * noise::smooth(mul(p, 1. / (patch * 7.)), s.seed ^ 6, [0; 3])) } else { 1. };
        if luck(i, 4, s.seed) > 1. - clump + clump * there_is { return None }
        for (some, word, d) in &near {
            let ok = match word { Some(w) => waters.and_then(|x| x.off(w, p)).is_some_and(|o| o <= *d), None => some.iter().any(|t| within(t, p, *d as f32)) };
            if !ok { return None }
        }
        for (some, word, d) in &off {
            let is = match word { Some(w) => waters.and_then(|x| x.off(w, p)).is_some_and(|o| o < *d), None => some.iter().any(|t| within(t, p, *d as f32)) };
            if is { return None }
        }
        // Inside something that was put there: the first of it straight up is met from within.
        let o = add(p, add(mul(n, 0.02), [0., 0., 0.01]));
        if solid.iter().any(|t| t.tree.first(o, [0., 0., 1.], 2000., |_| true).is_some_and(|m| { let [a, b, c] = t.tris[m.tri as usize]; cross(sub(b, a), sub(c, a))[2] > 0. })) { return None }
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
        // Smaller at the edge of a clump.
        size *= grow * (1. - 0.3 * clump * (1. - there_is));
        let turn = luck(i, 7, s.seed) * std::f32::consts::TAU;
        let (sn, cs) = turn.sin_cos();
        let mut r = [[cs, -sn, 0.], [sn, cs, 0.], [0., 0., 1.]];
        if s.tumble {
            // Any way up, each as likely.
            let (z, a) = (luck(i, 10, s.seed) * 2. - 1., luck(i, 11, s.seed) * std::f32::consts::TAU);
            let w = (1. - z * z).max(0.).sqrt();
            r = times(leaned([w * a.cos(), w * a.sin(), z.max(-0.999)], 1.), r);
        } else {
            // None stands quite straight.
            let (a, b) = (luck(i, 10, s.seed) - 0.5, luck(i, 11, s.seed) - 0.5);
            let way = unit([n[0] * s.tilt as f32 + a * 0.12, n[1] * s.tilt as f32 + b * 0.12, 1. - s.tilt as f32 + n[2] * s.tilt as f32]);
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
        let at = if s.sink != 0. { add(p, mul([0., 0., -1.], s.sink as f32 * size)) } else { p };
        Some((kind, Twin { xf: rows(r, at, size), tint: [tint[0], tint[1], tint[2], 255] }, size))
    };
    // Those too near one that stands already are left out, in the order they were tried.
    let gap = |k: usize, size: f32| keep.unwrap_or(if wide(k) > 0.5 { wide(k) * 0.3 } else { 0. }) * size;
    let most_gap = (0..s.things.len()).map(|k| gap(k, s.scale[1] as f32 * if s.thin.is_some() { 3. } else { 1. })).fold(0f32, f32::max);
    let mut net: HashMap<[i32; 3], Vec<(V3, f32)>> = HashMap::new();
    let cell = most_gap.max(1e-3);
    let mut n = 0;
    'all: for from in (0..tries).step_by(1 << 16) {
        let some: Vec<_> = (from..(from + (1 << 16)).min(tries)).into_par_iter().map(find).collect();
        for (kind, twin, size) in some.into_iter().flatten() {
            let g = gap(kind, size);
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

/// Whether anything of it is within `d` of a place.
fn within(t: &Stood, p: V3, d: f32) -> bool {
    // Looked for with rays all round, and straight down: near enough for where a bush may stand.
    const WAYS: usize = 14;
    (0..WAYS).any(|i| {
        let z = 1. - (i as f32 + 0.5) / WAYS as f32 * 2.;
        let (s, c) = (i as f32 * 2.399_963).sin_cos();
        let r = (1. - z * z).sqrt();
        t.tree.first(add(p, [0., 0., 0.05]), [r * c, r * s, z], d, |_| true).is_some()
    })
}

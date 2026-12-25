//! What a picture is asked for with: the options of `render(..)` in a recipe and of the `render`
//! call, one object both. A name that is not one is an error that says the nearest that is.

use super::eye::View;
use super::light::{Gobo, Light, Sky, Window, World};
use super::material::{hex, Holes, Laid, Material, Picture};
use super::shoot::Tone;
use relay_mesh::math::{add, mul, unit, V3};
use serde_json::{json, Map, Value};
use std::sync::Arc;

type Res<T> = Result<T, String>;

/// The options of one object, each asked for by name.
pub(crate) struct Opts<'a> {
    what: String,
    map: Option<&'a Map<String, Value>>,
}

impl<'a> Opts<'a> {
    pub(crate) fn of(v: &'a Value, what: &str, names: &[&str]) -> Res<Opts<'a>> {
        let Some(map) = v.as_object() else {
            return if v.is_null() { Ok(Opts { what: what.into(), map: None }) } else { Err(format!("{what} should be a dict of {}, not {v}", names.join(", "))) };
        };
        if let Some(k) = map.keys().find(|k| !names.contains(&k.as_str())) {
            return Err(match crate::starlib::nearest(k, names) {
                Some(n) => format!("{what} has no option `{k}`; did you mean `{n}`?"),
                None => format!("{what} has no option `{k}`; it takes {}", names.join(", ")),
            });
        }
        Ok(Opts { what: what.into(), map: Some(map) })
    }

    pub(crate) fn get(&self, k: &str) -> Option<&'a Value> {
        self.map.and_then(|m| m.get(k)).filter(|v| !v.is_null())
    }

    pub(crate) fn num(&self, k: &str, or: f32) -> Res<f32> {
        self.get(k).map_or(Ok(or), |v| v.as_f64().map(|x| x as f32).filter(|x| x.is_finite()).ok_or_else(|| format!("{} `{k}` should be a number, not {v}", self.what)))
    }

    /// A number from `low` to `high`.
    pub(crate) fn part(&self, k: &str, or: f32, low: f32, high: f32) -> Res<f32> {
        let x = self.num(k, or)?;
        if self.get(k).is_some() && !(low..=high).contains(&x) { Err(format!("{} `{k}` goes from {low} to {high}, is {x}", self.what)) } else { Ok(x) }
    }

    pub(crate) fn flag(&self, k: &str, or: bool) -> Res<bool> {
        self.get(k).map_or(Ok(or), |v| v.as_bool().ok_or_else(|| format!("{} `{k}` should be true or false, not {v}", self.what)))
    }

    pub(crate) fn text(&self, k: &str) -> Res<Option<&'a str>> {
        self.get(k).map(|v| v.as_str().ok_or_else(|| format!("{} `{k}` should be text, not {v}", self.what))).transpose()
    }

    pub(crate) fn color(&self, k: &str) -> Res<Option<V3>> {
        self.get(k).map(|v| color(v, &format!("{} `{k}`", self.what))).transpose()
    }

    pub(crate) fn v3(&self, k: &str) -> Res<Option<V3>> {
        self.get(k).map(|v| nums::<3>(v).ok_or_else(|| format!("{} `{k}` should be three numbers, not {v}", self.what))).transpose()
    }
}

pub(crate) fn nums<const N: usize>(v: &Value) -> Option<[f32; N]> {
    let a = v.as_array().filter(|a| a.len() == N)?;
    let mut o = [0.; N];
    for (o, v) in o.iter_mut().zip(a) {
        *o = v.as_f64()? as f32;
    }
    Some(o)
}

/// `"#ff8800"` as a screen has it, or three numbers of linear light.
pub(crate) fn color(v: &Value, what: &str) -> Res<V3> {
    v.as_str().and_then(hex).or_else(|| nums::<3>(v).filter(|c| c.iter().all(|x| *x >= 0.))).ok_or_else(|| format!("{what} is a colour, \"#rrggbb\" or three numbers of linear light, not {v}"))
}

// ------------------------------------------------------------------ the parts of an ask

#[derive(Debug, Clone, PartialEq)]
pub struct ThingAsk {
    /// An asset or a figure of the recipe, or a file.
    pub of: String,
    pub at: V3,
    pub rot: V3,
    pub scale: f32,
    pub clip: Option<String>,
    pub time: f32,
    pub mats: Vec<(String, MatAsk)>,
    pub seen: bool,
    /// Put down where it is, on the side it lies still on.
    pub rest: bool,
    /// Its hair as a game has it, strips with pictures on them, or never so; unsaid, so where a picture is too far off to show a strand.
    pub cards: Option<bool>,
    pub figure: Option<String>,
    /// Metres a second, and degrees a second about its own X, Y and Z: gone about through a film, and blurred
    /// by a shutter that is open.
    pub speed: V3,
    pub spin: V3,
    /// What `scene()` has round it in its clip is drawn too.
    pub scene: bool,
}

impl ThingAsk {
    /// It alone, as it is.
    pub fn plain(of: &str) -> ThingAsk {
        ThingAsk { of: of.into(), at: [0.; 3], rot: [0.; 3], scale: 1., clip: None, time: 0., mats: Vec::new(), seen: true, rest: false, cards: None, figure: None, speed: [0.; 3], spin: [0.; 3], scene: true }
    }
}

/// What an ask says of a material, laid over what it is.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct MatAsk {
    pub like: Option<String>,
    pub color: Option<V3>,
    pub rough: Option<f32>,
    pub metal: Option<f32>,
    pub coat: Option<f32>,
    pub coat_rough: Option<f32>,
    pub glass: Option<f32>,
    pub ior: Option<f32>,
    pub depth: Option<f32>,
    pub thin: Option<bool>,
    pub emit: Option<V3>,
    pub power: Option<f32>,
    pub soft: Option<f32>,
    /// How much is seen through it: cloth.
    pub sheer: Option<f32>,
    pub sheen: Option<f32>,
    pub shine: Option<f32>,
    pub alpha: Option<f32>,
    pub wear: Option<V3>,
    pub dirt: Option<V3>,
    /// Pictures of the worktree: colour, normal, roughness-and-metal, light; and how often a metre.
    pub maps: [Option<String>; 4],
    /// A picture that repeats of the recipe's own, a `tex.tile`: colour, bumps, roughness and light at once.
    pub tile: Option<String>,
    pub uvscale: Option<f32>,
}

const MAT: &[&str] = &["like", "color", "rough", "metal", "coat", "coat_rough", "glass", "ior", "depth", "thin", "emit", "power", "glow", "soft", "sheer", "sheen", "shine", "alpha", "wear", "dirt", "color_map", "normal_map", "orm_map", "emit_map", "tile", "uvscale"];

/// Where a material's pictures come from.
pub struct Sources<'a> {
    /// One of the worktree, by its path.
    pub picture: &'a dyn Fn(&str) -> Res<Arc<Picture>>,
    /// A tile of the recipe, by its name: its pictures in the order of [`MatAsk::maps`], its side in metres,
    /// and the fine tiles over it.
    pub tile: &'a dyn Fn(&str) -> Res<Tiled>,
}

pub type Tiled = ([Option<Arc<Picture>>; 4], f32, Option<Arc<crate::tex::grain::Laid>>);

impl MatAsk {
    fn read(v: &Value, what: &str) -> Res<MatAsk> {
        // A colour alone, or the name of a stuff there is.
        if let Some(s) = v.as_str() {
            return Ok(match hex(s) { Some(c) => MatAsk { color: Some(c), ..Default::default() }, None => MatAsk { like: Some(s.into()), ..Default::default() } });
        }
        let o = Opts::of(v, what, MAT)?;
        let part = |k: &str| -> Res<Option<f32>> { o.get(k).map(|_| o.part(k, 0., 0., 1.)).transpose() };
        let any = |k: &str| -> Res<Option<f32>> { o.get(k).map(|_| o.part(k, 0., 0., f32::MAX)).transpose() };
        let text = |k: &str| -> Res<Option<String>> { Ok(o.text(k)?.map(str::to_string)) };
        Ok(MatAsk {
            like: text("like")?, color: o.color("color")?, rough: part("rough")?, metal: part("metal")?, coat: part("coat")?, coat_rough: part("coat_rough")?,
            glass: match o.get("glass") { Some(Value::Bool(b)) => Some(*b as u32 as f32), _ => part("glass")? },
            ior: o.get("ior").map(|_| o.part("ior", 1.5, 1., 4.)).transpose()?, depth: any("depth")?, thin: o.get("thin").map(|_| o.flag("thin", false)).transpose()?,
            emit: o.color("emit")?.or(o.color("glow")?), sheer: part("sheer")?, sheen: part("sheen")?, power: any("power")?, soft: any("soft")?, shine: any("shine")?, alpha: part("alpha")?, wear: o.color("wear")?, dirt: o.color("dirt")?,
            maps: [text("color_map")?, text("normal_map")?, text("orm_map")?, text("emit_map")?], tile: text("tile")?, uvscale: any("uvscale")?,
        })
    }

    pub fn onto(&self, m: &Material, from: &Sources) -> Res<Material> {
        let mut o = m.clone();
        if let Some(l) = &self.like {
            o = Material { name: m.name.clone(), ..super::material::by_name(l) };
        }
        let new_look = self.color.is_some() || self.like.is_some();
        if new_look && self.maps[0].is_none() {
            o.color_map = None;
        }
        if new_look || self.tile.is_some() || self.maps[0].is_some() { o.cover = None }
        o.guessed = o.guessed && !(new_look || self.glass.is_some() || self.emit.is_some() || self.maps[0].is_some() || self.tile.is_some());
        let set = |t: &mut f32, v: Option<f32>| if let Some(v) = v { *t = v };
        if let Some(c) = self.color {
            o.color = c;
        }
        // Said anew, a surface is what is said: a picture of roughness no longer has its say.
        if self.rough.is_some() || self.metal.is_some() {
            o.orm_map = None;
        }
        if self.glass.is_some_and(|g| g > 0.) && self.like.is_none() {
            if m.glass <= 0. {
                (o.metal, o.rough) = (0., 0.);
            }
            if self.color.is_none() && m.glass <= 0. {
                o.color = [1.; 3];
            }
        }
        set(&mut o.rough, self.rough);
        set(&mut o.metal, self.metal);
        set(&mut o.coat, self.coat);
        set(&mut o.coat_rough, self.coat_rough);
        set(&mut o.glass, self.glass);
        set(&mut o.ior, self.ior);
        set(&mut o.soft, self.soft);
        set(&mut o.shine, self.shine);
        o.thin = self.thin.unwrap_or(o.thin);
        if let Some(d) = self.depth.filter(|d| *d > 0.) {
            // The colour is then what is left past that much of it, and the surface itself is clear.
            let c = self.color.unwrap_or(o.color);
            o.tint_over(c, d);
            o.color = [1.; 3];
            o.thin = false;
        }
        if let Some(e) = self.emit {
            o.emit = e;
        }
        if let Some(p) = self.power {
            o.emit = mul(if self.emit.is_some() || most(o.emit) > 0. { o.emit } else { o.color }, p);
        }
        if let Some(a) = self.alpha {
            o.alpha = a;
            if a < 1. && o.holes == Holes::None {
                o.holes = Holes::Blend;
            }
        }
        if let Some(s) = self.sheer {
            (o.alpha, o.over, o.holes) = if s > 0. { (1. - s, crate::tex::stuff::THROUGH as f32, Holes::Blend) } else { (1., 0., Holes::None) };
        }
        if let Some(s) = self.sheen {
            o.sheen = o.color.map(|c| crate::tex::stuff::nap(c as f64) as f32 * s);
        }
        o.wear = self.wear.or(o.wear);
        o.dirt = self.dirt.or(o.dirt);
        let scale = self.uvscale.unwrap_or(1.);
        if let Some(t) = &self.tile {
            // What is said goes over it: a colour or a roughness of one's own, on its bumps.
            let ([color, normal, orm, emit], metres, grain) = (from.tile)(t)?;
            let lay = |p: Option<Arc<Picture>>| p.map(|p| Laid::plain(p, scale / metres.max(1e-6)));
            if !new_look {
                (o.color_map, o.color) = (lay(color), [1.; 3]);
            }
            o.normal_map = lay(normal).map(|l| (l, 1.));
            o.grain = grain.map(|g| (g, scale / metres.max(1e-6)));
            if self.rough.is_none() && self.metal.is_none() && self.like.is_none() {
                (o.orm_map, o.rough, o.metal) = (lay(orm), 1., 1.);
            }
            if let Some(l) = lay(emit) {
                o.emit_map = Some(l);
                if self.emit.is_none() {
                    o.emit = [self.power.unwrap_or(1.); 3];
                }
            }
        }
        let lay = |p: &Option<String>| -> Res<Option<Laid>> { p.as_ref().map(|p| Ok(Laid::plain((from.picture)(p)?, scale))).transpose() };
        if let Some(l) = lay(&self.maps[0])? {
            o.color_map = Some(l);
            if self.color.is_none() {
                o.color = [1.; 3];
            }
        }
        if let Some(l) = lay(&self.maps[1])? {
            o.normal_map = Some((l, 1.));
        }
        if let Some(l) = lay(&self.maps[2])? {
            o.orm_map = Some(l);
            (o.rough, o.metal) = (self.rough.unwrap_or(1.), self.metal.unwrap_or(1.));
        }
        if let Some(l) = lay(&self.maps[3])? {
            o.emit_map = Some(l);
            if self.emit.is_none() {
                o.emit = [self.power.unwrap_or(1.); 3];
            }
        }
        Ok(o)
    }
}

fn most(c: V3) -> f32 {
    c[0].max(c[1]).max(c[2])
}

#[derive(Debug, Clone, PartialEq)]
pub enum LightAsk {
    Area { at: V3, to: Option<V3>, size: [f32; 2], round: bool, watts: V3, seen: bool },
    Ball { at: V3, r: f32, watts: V3, seen: bool },
    Spot { at: V3, to: Option<V3>, r: f32, angle: f32, soft: f32, gobo: Gobo, watts: V3, seen: bool },
    Sun { way: V3, angle: f32, watts: V3, seen: bool },
}

pub(crate) fn gobo(o: &Opts, or: Gobo) -> Res<Gobo> {
    o.text("gobo")?.map_or(Ok(or), |s| Gobo::named(s).ok_or_else(|| format!("gobo is what the light shines through, {}, not {s:?}", Gobo::NAMES.join(", "))))
}

const KINDS: &[&str] = &["area", "ball", "spot", "sun"];

impl LightAsk {
    fn read(v: &Value, i: usize) -> Res<LightAsk> {
        let what = format!("lights[{i}]");
        let kind = KINDS.iter().find(|k| v.get(**k).is_some()).ok_or_else(|| format!("{what} is one of {{\"area\": at}}, {{\"ball\": at}}, {{\"spot\": at}}, {{\"sun\": way}}, with its options, not {v}"))?;
        let names: &[&str] = match *kind {
            "area" => &["area", "to", "size", "round", "power", "color", "seen"],
            "ball" => &["ball", "r", "power", "color", "seen"],
            "spot" => &["spot", "to", "r", "angle", "soft", "gobo", "power", "color", "seen"],
            _ => &["sun", "angle", "power", "color", "seen"],
        };
        let o = Opts::of(v, &what, names)?;
        let at = o.v3(kind)?.ok_or_else(|| format!("{what} `{kind}` should be three numbers"))?;
        let tint = o.color("color")?.unwrap_or([1.; 3]);
        let watts = |or: f32| -> Res<V3> { Ok(mul(tint, o.part("power", or, 0., f32::MAX)?)) };
        let seen = o.flag("seen", false)?;
        Ok(match *kind {
            "area" => {
                let size = match o.get("size") {
                    None => [1.; 2],
                    Some(v) => v.as_f64().map(|x| [x as f32; 2]).or_else(|| nums::<2>(v)).filter(|s| s.iter().all(|x| *x > 0.)).ok_or_else(|| format!("{what} `size` is a width, or [width, height], not {v}"))?,
                };
                LightAsk::Area { at, to: o.v3("to")?, size, round: o.flag("round", false)?, watts: watts(100.)?, seen }
            }
            "ball" => LightAsk::Ball { at, r: o.part("r", 0.1, 1e-5, f32::MAX)?, watts: watts(100.)?, seen },
            "spot" => LightAsk::Spot { at, to: o.v3("to")?, r: o.part("r", 0.05, 1e-5, f32::MAX)?, angle: o.part("angle", 45., 1., 179.)?, soft: o.part("soft", 0.3, 0., 1.)?, gobo: gobo(&o, Gobo::None)?, watts: watts(100.)?, seen },
            _ => LightAsk::Sun { way: at, angle: o.part("angle", 0.53, 0.1, 90.)?, watts: watts(3.)?, seen },
        })
    }

    /// `mid` is looked at where nothing else is said.
    pub fn light(&self, mid: V3) -> Light {
        let mut l = match self {
            LightAsk::Area { at, to, size, round, watts, .. } => Light::area(*at, to.unwrap_or(mid), *size, *round, *watts),
            LightAsk::Ball { at, r, watts, .. } => Light::ball(*at, *r, *watts),
            LightAsk::Spot { at, to, r, angle, soft, gobo, watts, .. } => Light::spot(*at, to.unwrap_or(mid), *r, *angle, *soft, *watts).through(*gobo),
            LightAsk::Sun { way, angle, watts, .. } => Light::sun(*way, *angle, *watts),
        };
        l.seen = match self { LightAsk::Area { seen, .. } | LightAsk::Ball { seen, .. } | LightAsk::Spot { seen, .. } | LightAsk::Sun { seen, .. } => *seen };
        l
    }
}

pub const PRESETS: &[&str] = &["studio", "product", "icon", "day", "sunset", "night", "soft", "hero", "forge", "moon", "crypt", "even", "none"];

#[derive(Debug, Clone, PartialEq)]
pub struct Rig {
    pub preset: String,
    pub power: f32,
    pub turn: f32,
}

#[derive(Debug, Clone, PartialEq)]
pub enum WorldAsk {
    Even(V3),
    Sky(SkyAsk),
    File { path: String, turn: f32, power: f32 },
}

#[derive(Debug, Clone, PartialEq)]
pub struct SkyAsk {
    pub top: V3,
    pub horizon: V3,
    pub ground: V3,
    pub fall: f32,
    pub turn: f32,
    pub power: f32,
    pub windows: Vec<(V3, f32, f32, V3)>,
}

impl SkyAsk {
    pub fn world(&self) -> World {
        let windows = self.windows.iter().map(|(way, full, end, glow)| Window { way: unit(*way), full: *full, end: *end, glow: *glow }).collect();
        World::sky(&Sky { top: self.top, horizon: self.horizon, ground: self.ground, fall: self.fall, windows }).turned(self.turn, self.power)
    }
}

#[derive(Debug, Clone, PartialEq)]
pub enum Floor {
    None,
    /// Takes shadows and is otherwise not there, and how dark they are.
    Shadow(f32),
    /// Flat to the end, or curving up behind as a studio's paper does.
    Solid { mat: Box<MatAsk>, curve: bool },
}

#[derive(Debug, Clone, PartialEq)]
pub enum Back {
    Clear,
    Color(V3),
    World,
}

#[derive(Debug, Clone, PartialEq)]
pub struct SheetAsk {
    /// How many ways round, or which (degrees).
    pub turns: Vec<f32>,
    pub frames: u32,
    pub times: Times,
    pub clip: Option<String>,
    pub cols: Option<u32>,
    pub gap: u32,
}

/// Which moments of its clip a sheet shows: evenly apart, or those of note (as many as `frames` at most), or these.
#[derive(Debug, Clone, PartialEq)]
pub enum Times { Even, Moments, These(Vec<f32>) }

/// A film of it: turned round, moving, or both.
#[derive(Debug, Clone, PartialEq)]
pub struct VideoAsk {
    pub seconds: Option<f32>,
    pub fps: f32,
    /// How far the subject turns in all of it, in degrees; once round when nothing in it moves.
    pub turn: Option<f32>,
    pub clip: Option<String>,
    pub webm: bool,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Ask {
    pub of: Vec<ThingAsk>,
    pub mats: Vec<(String, MatAsk)>,
    pub light: Rig,
    pub lights: Vec<LightAsk>,
    pub env: Option<WorldAsk>,
    /// A sky with weather, in place of all three.
    pub sky: Option<super::sky::SkyAsk>,
    /// Spray and mist that hang in the place looked at: where, how far round, how much.
    pub spray: Vec<([f32; 3], f32, f32)>,
    pub camera: View,
    /// Several of one scene, each with its name: a picture of each.
    pub cameras: Vec<(String, View)>,
    pub size: [u32; 2],
    /// The picture that is asked for a part of, in pixels, and where the part is in it; all of it when not said.
    pub whole: [f32; 2],
    pub part: [f32; 4],
    /// A picture shown beside it, the same part of each.
    pub beside: Option<String>,
    pub sizes: Vec<u32>,
    pub floor: Floor,
    /// How high the floor is; at the lowest of what stands on it when not said.
    pub floor_z: Option<f32>,
    pub back: Back,
    pub exposure: f32,
    /// How far the eye goes with how light a place is, 0 to 1 ([`super::meter`]).
    pub meter: f32,
    pub tone: Tone,
    /// No tone was said.
    pub own_tone: bool,
    pub bloom: f32,
    pub samples: u32,
    pub noise: f32,
    pub seconds: Option<f32>,
    pub seed: u32,
    pub denoise: bool,
    pub caustics: bool,
    pub depth: u32,
    /// Every path followed to its end, none of its light read from what others found: slower, and
    /// what the rest is measured against.
    pub exact: bool,
    /// The graphics card may draw it, where there is one that can.
    pub gpu: bool,
    pub glow: bool,
    /// The way it faces and how near it is as two pictures more, for a 2D game's lights.
    pub relief: Option<crate::tex::Green>,
    pub deep: bool,
    pub sheet: Option<SheetAsk>,
    pub video: Option<VideoAsk>,
    pub out: Option<String>,
    /// Haze, smoke, embers and the rest of a place.
    pub mood: super::mood::Mood,
    /// What glows with a shape of its own: an orb, a beam (docs/ART.md, "Effects").
    pub effects: Vec<crate::fx::Said>,
    /// A quick look: small, few samples, the air found coarsely.
    pub draft: bool,
    /// How much of a picture's time the lens is open: what moves meanwhile is blurred. 0: a moment.
    pub shutter: f32,
}

const TOP: &[&str] = &[
    "of", "mats", "light", "lights", "sky", "env", "camera", "size", "sizes", "crop", "zoom", "beside", "floor", "background", "exposure", "meter", "tone", "bloom", "samples", "noise", "seconds", "seed", "denoise", "caustics", "depth", "exact", "gpu", "glow", "relief", "bits", "sheet", "video", "out",
    "mood", "haze", "fog", "smoke", "motes", "halo", "rays", "vignette", "grade", "draft", "shutter", "effects",
];

fn mats(v: Option<&Value>, what: &str) -> Res<Vec<(String, MatAsk)>> {
    let Some(v) = v else { return Ok(Vec::new()) };
    let m = v.as_object().ok_or_else(|| format!("{what} is a dict of material names (or \"*\" for all) and what they are, not {v}"))?;
    m.iter().map(|(k, v)| Ok((k.clone(), MatAsk::read(v, &format!("{what}[{k:?}]"))?))).collect()
}

fn thing(v: &Value, i: usize) -> Res<ThingAsk> {
    if let Some(s) = v.as_str() {
        return Ok(ThingAsk::plain(s));
    }
    let what = format!("of[{i}]");
    let o = Opts::of(v, &what, &["of", "at", "rot", "yaw", "scale", "clip", "time", "mats", "seen", "cards", "figure", "speed", "spin", "rest", "scene"])?;
    if o.get("yaw").is_some() && o.get("rot").is_some() { return Err(format!("{what} has both `yaw` and `rot`: yaw=30 is rot=[0, 0, 30]")) }
    let of = o.text("of")?.ok_or_else(|| format!("{what} needs `of`: the name of an asset or a figure of the recipe, or a file's path{}", if o.get("figure").is_some() { " (`figure` only says which one of a file that holds several)" } else { "" }))?;
    Ok(ThingAsk {
        at: o.v3("at")?.unwrap_or([0.; 3]), rot: o.v3("rot")?.unwrap_or([0., 0., o.num("yaw", 0.)?]), scale: o.part("scale", 1., 1e-6, 1e6)?, clip: o.text("clip")?.map(str::to_string), time: o.num("time", 0.)?,
        mats: mats(o.get("mats"), &format!("{what} `mats`"))?, seen: o.flag("seen", true)?, rest: o.flag("rest", false)?, scene: o.flag("scene", true)?, cards: o.get("cards").map(|_| o.flag("cards", false)).transpose()?, figure: o.text("figure")?.map(str::to_string), speed: o.v3("speed")?.unwrap_or([0.; 3]), spin: o.v3("spin")?.unwrap_or([0.; 3]), ..ThingAsk::plain(of)
    })
}

/// Several cameras: each a word or a dict as one alone is, with a `name` its picture bears.
fn cameras(v: Option<&Value>) -> Res<Vec<(String, View)>> {
    let Some(Value::Array(all)) = v else { return Ok(Vec::new()) };
    if all.is_empty() || all.len() > 12 { return Err(format!("camera is a list of {}; 1 to 12 pictures are taken of one scene", all.len())) }
    let mut out: Vec<(String, View)> = Vec::new();
    for (i, v) in all.iter().enumerate() {
        let mut v = v.clone();
        let name = match v.as_object_mut().and_then(|o| o.remove("name")) {
            Some(n) => n.as_str().filter(|n| !n.is_empty() && n.chars().all(|c| c.is_alphanumeric() || matches!(c, '_' | '-'))).ok_or_else(|| format!("camera[{i}] `name` is a word its picture bears, such as \"face\", not {n}"))?.to_string(),
            None => v.as_str().map_or_else(|| (i + 1).to_string(), str::to_string),
        };
        if out.iter().any(|o| o.0 == name) { return Err(format!("two cameras are named {name:?}")) }
        out.push((name, view(&v).map_err(|e| e.replacen("camera", &format!("camera[{i}]"), 1))?));
    }
    Ok(out)
}

pub(crate) fn view(v: &Value) -> Res<View> {
    let or = View::default();
    if let Some(s) = v.as_str() {
        let (turn, tilt) = match s {
            "front" => (0., 0.),
            "side" => (90., 0.),
            "back" => (180., 0.),
            "top" => (0., 90.),
            _ => return Err(format!("camera is front, side, back, top, or a dict, not {s:?}")),
        };
        return Ok(View { turn, tilt, flat: true, ..or });
    }
    let o = Opts::of(v, "camera", &["turn", "tilt", "roll", "from", "to", "on", "near", "lens", "flat", "across", "fill", "fstop", "focus", "spin", "pan", "speed"])?;
    if let Some(k) = ["from", "to"].into_iter().find(|k| o.get(k).and_then(Value::as_array).is_some_and(|a| a.len() == 2)) {
        return Err(format!("camera `{k}` is (x, y), which stands on the ground of a place(); this picture has none under it: say (x, y, z)"));
    }
    let from = o.v3("from")?;
    // A place, or a name that is looked up once the picture's things stand.
    let place = |n: &str| match o.get(n).map(|v| super::mood::spot(v, &format!("camera `{n}`"))).transpose()? {
        Some(super::mood::Spot::At(p)) => Ok((Some(p), None)),
        named => Ok::<_, String>((None, named)),
    };
    let ((to, to_named), (focus, focus_named)) = (place("to")?, place("focus")?);
    let on = o.get("on").map(|v| super::mood::spot(v, "camera `on`")).transpose()?;
    if on.is_none() && o.get("near").is_some() {
        return Err("camera `near` is how many metres round `on` are shown: say camera={\"on\": \"head\", \"near\": .25}".into());
    }
    if on.is_some() && (o.get("to").is_some() || o.get("across").is_some()) {
        return Err("camera has `on` and `to` or `across`: `on` says what is looked at and fits it already".into());
    }
    if from.is_some() && (o.get("turn").is_some() || o.get("tilt").is_some()) {
        return Err("camera has `from` and `turn` or `tilt`: a place says where it looks from already".into());
    }
    let across = o.get("across").map(|_| o.part("across", 1., 1e-6, 1e6)).transpose()?;
    let tilt = o.part("tilt", or.tilt, -90., 90.)?;
    Ok(View {
        // Straight down is a map: its top is away from the front, unless it is said to be turned.
        turn: o.num("turn", if tilt.abs() == 90. { 0. } else { or.turn })?, tilt, roll: o.num("roll", 0.)?, from, to, lens: o.part("lens", or.lens, 8., 2000.)?,
        flat: o.flag("flat", across.is_some())?, across, fill: o.part("fill", or.fill, 0.05, 1.)?, fstop: o.get("fstop").map(|_| o.part("fstop", 8., 0.1, 100.)).transpose()?, focus, on, near: o.get("near").map(|_| o.part("near", 1., 1e-5, 1e5)).transpose()?, named: [to_named, focus_named],
        spin: o.num("spin", 0.)?, pan: o.get("pan").map(|v| nums::<2>(v).ok_or_else(|| format!("camera `pan` is [right, up] in degrees a second, not {v}"))).transpose()?.unwrap_or([0.; 2]), speed: o.v3("speed")?.unwrap_or([0.; 3]),
    })
}

fn world(v: &Value) -> Res<WorldAsk> {
    if let Some(s) = v.as_str() {
        return match hex(s) {
            Some(c) => Ok(WorldAsk::Even(c)),
            None if [".hdr", ".exr"].iter().any(|e| s.to_lowercase().ends_with(e)) => Ok(WorldAsk::File { path: s.into(), turn: 0., power: 1. }),
            None => Err(format!("env is a colour, a .hdr or .exr file, or a dict of top, horizon, ground, not {s:?}")),
        };
    }
    if v.is_array() {
        return Ok(WorldAsk::Even(color(v, "env")?));
    }
    let o = Opts::of(v, "env", &["file", "top", "horizon", "ground", "fall", "windows", "turn", "power"])?;
    let (turn, power) = (o.num("turn", 0.)?, o.part("power", 1., 0., f32::MAX)?);
    if let Some(p) = o.text("file")? {
        let WorldAsk::File { path, .. } = world(&Value::from(p))? else { return Err("env `file` is a .hdr or an .exr".into()) };
        return Ok(WorldAsk::File { path, turn, power });
    }
    let top = o.color("top")?.or(o.color("horizon")?).unwrap_or([0.; 3]);
    let horizon = o.color("horizon")?.unwrap_or(top);
    let mut windows = Vec::new();
    for (i, w) in o.get("windows").and_then(Value::as_array).into_iter().flatten().enumerate() {
        let what = format!("env `windows`[{i}]");
        let w = Opts::of(w, &what, &["way", "full", "end", "color", "power"])?;
        let way = w.v3("way")?.ok_or_else(|| format!("{what} needs `way`: the way it is from the subject"))?;
        let full = w.part("full", 10., 0., 180.)?;
        windows.push((way, full, w.part("end", full + 15., 0.1, 180.)?, mul(w.color("color")?.unwrap_or([1.; 3]), w.part("power", 1., 0., f32::MAX)?)));
    }
    Ok(WorldAsk::Sky(SkyAsk { top, horizon, ground: o.color("ground")?.unwrap_or(mul(horizon, 0.5)), fall: o.part("fall", 0.5, 0.05, 4.)?, turn, power, windows }))
}

fn pixels(v: &Value) -> Res<[u32; 2]> {
    let n = v.as_f64().map(|x| [x as f32; 2]).or_else(|| nums::<2>(v)).ok_or_else(|| format!("size is pixels, or [wide, high], not {v}"))?;
    if n.iter().any(|x| !(8. ..=8192.).contains(x)) || n[0] * n[1] > 40e6 {
        return Err(format!("size goes from 8 to 8192 a side and 40 million pixels in all, is {} by {}", n[0], n[1]));
    }
    Ok(n.map(|x| x as u32))
}

/// All of a picture.
pub const ALL: [f32; 4] = [0., 0., 1., 1.];

/// The part that `crop` says, `zoom` times as fine: the whole picture's pixels, the part in shares of it, and the part's pixels.
fn cropped(o: &Opts, size: [u32; 2]) -> Res<([f32; 2], [f32; 4], [u32; 2])> {
    let full = size.map(|s| s as f32);
    let Some(v) = o.get("crop") else {
        return if o.get("zoom").is_some() { Err("zoom is how many times finer `crop` is drawn: say crop=[left, top, wide, high] too".into()) } else { Ok((full, ALL, size)) };
    };
    let c = nums::<4>(v).ok_or_else(|| format!("crop is [left, top, wide, high] in pixels of size, or in shares of it, not {v}"))?;
    let k = if c.iter().all(|x| x.abs() <= 1.) { [1.; 2] } else { full };
    let part = [c[0] / k[0], c[1] / k[1], (c[0] + c[2]) / k[0], (c[1] + c[3]) / k[1]].map(|x| (x * 1e5).round() / 1e5);
    if c[2] <= 0. || c[3] <= 0. || part.iter().any(|x| !(0. ..=1.).contains(x)) {
        return Err(format!("crop {v} is not inside the picture, which is {} by {}: [left, top, wide, high]", size[0], size[1]));
    }
    let zoom = o.part("zoom", 1., 0.1, 32.)?;
    let whole = full.map(|s| s * zoom);
    let to = pixels(&json!([(whole[0] * (part[2] - part[0])).round().max(1.), (whole[1] * (part[3] - part[1])).round().max(1.)])).map_err(|e| format!("crop at this zoom: {e}"))?;
    Ok((whole, part, to))
}

impl Ask {
    pub fn read(v: &Value) -> Res<Ask> {
        let whole;
        let v = match v.get("mood").filter(|m| !m.is_null()) {
            None => v,
            Some(m) => {
                // All that a mood is made of, and over it what is said besides.
                let mut all = super::mood::bundle(m.as_str().ok_or_else(|| format!("mood is one of {}, not {m}", super::mood::MOODS.join(", ")))?)?;
                all.extend(v.as_object().cloned().unwrap_or_default());
                whole = Value::Object(all);
                &whole
            }
        };
        let o = Opts::of(v, "render()", TOP)?;
        let draft = o.flag("draft", false)?;
        let mut mood = super::mood::Mood::read(&o)?;
        let of = match o.get("of") {
            None => Vec::new(),
            Some(Value::Array(a)) => a.iter().enumerate().map(|(i, v)| thing(v, i)).collect::<Res<_>>()?,
            Some(v) => vec![thing(v, 0)?],
        };
        let sky = o.get("sky").filter(|v| **v != Value::Bool(false)).map(super::sky::SkyAsk::read).transpose()?;
        if sky.is_some() && (o.get("env").is_some() || o.get("light").is_some()) {
            return Err("sky is all the light there is outside: leave out light and env (lights= may stand in it)".into());
        }
        // Out of doors most of the light comes straight from the sky.
        let wide = sky.is_some();
        // At night it comes from lamps, and a few paths find few of them.
        let lamps = sky.as_ref().is_some_and(|s| s.kind == "night");
        let mut light = Rig { preset: if o.get("lights").is_some() || o.get("env").is_some() || sky.is_some() { "none" } else { "studio" }.into(), power: 1., turn: 0. };
        match o.get("light") {
            None => {}
            Some(Value::String(s)) => light.preset = s.clone(),
            Some(v) => {
                let l = Opts::of(v, "light", &["preset", "power", "turn"])?;
                light = Rig { preset: l.text("preset")?.unwrap_or("studio").into(), power: l.part("power", 1., 0., 1000.)?, turn: l.num("turn", 0.)? };
            }
        }
        if !PRESETS.contains(&light.preset.as_str()) {
            return Err(match crate::starlib::nearest(&light.preset, PRESETS) {
                Some(n) => format!("no light named {:?}; did you mean `{n}`?", light.preset),
                None => format!("no light named {:?}; there are {}", light.preset, PRESETS.join(", ")),
            });
        }
        let lights = match o.get("lights") {
            None => Vec::new(),
            Some(Value::Array(a)) if a.len() <= 16 => a.iter().enumerate().map(|(i, v)| LightAsk::read(v, i)).collect::<Res<_>>()?,
            Some(v) => return Err(format!("lights is a list of up to 16, not {v}")),
        };
        let solid = |v: &Value, curve: bool| -> Res<Floor> { Ok(Floor::Solid { mat: Box::new(MatAsk::read(v, "floor `mat`")?), curve }) };
        let floor_z = o.get("floor").and_then(|f| f.get("z")).and_then(Value::as_f64).map(|z| z as f32);
        let floor = match o.get("floor") {
            None => Floor::None,
            Some(Value::String(s)) if s == "shadow" => Floor::Shadow(1.),
            Some(v @ Value::String(_)) => solid(v, true)?,
            Some(v) => {
                let f = Opts::of(v, "floor", &["shadow", "mat", "color", "curve", "z"])?;
                if f.get("mat").is_some() && f.get("color").is_some() { return Err("floor has `mat` and `color`: a colour alone is color, one with more to it mat={\"color\": .., \"rough\": ..}".into()) }
                match f.get("mat").or(f.get("color")) {
                    Some(m) => solid(m, f.flag("curve", true)?)?,
                    None => Floor::Shadow(f.part("shadow", 1., 0., 1.)?),
                }
            }
        };
        let back = match o.get("background") {
            None if sky.is_some() => Back::World,
            None => Back::Clear,
            Some(Value::String(s)) if s == "clear" => Back::Clear,
            Some(Value::String(s)) if s == "env" => Back::World,
            Some(_) if mood.behind.is_some() => Back::Clear,
            Some(v) => Back::Color(color(v, "background (or \"clear\", \"env\", \"glow\", \"clouds\", \"cavern\", \"hall\")")?),
        };
        let tone = match o.text("tone")? {
            // A sky holds more than a screen does.
            None if sky.is_some() => Tone::Aces,
            None | Some("neutral") => Tone::Neutral,
            Some("agx") => Tone::Agx,
            Some("aces") => Tone::Aces,
            Some("plain") => Tone::Plain,
            Some(t) => return Err(format!("tone is neutral (colours as given), agx (film), aces (more contrast) or plain, not {t:?}")),
        };
        // Out of doors shade is light too: a film's hard shadows are opened a little, unless a look was asked for.
        if sky.is_some() && o.get("tone").is_none() && mood.grade.is_none() { mood.grade = Some(super::mood::Grade::OPEN) }
        // Whatever the colours: ground against a sky is seen as an eye that gets used to it sees it.
        if let (true, Some(g)) = (sky.is_some() && o.get("grade").is_none_or(|g| g.get("local").is_none()), &mut mood.grade) { g.local = super::mood::Grade::OPEN.local }
        let sizes = match o.get("sizes") {
            None => Vec::new(),
            Some(v) => v.as_array().and_then(|a| a.iter().map(|x| x.as_u64().filter(|x| (8..=8192).contains(x)).map(|x| x as u32)).collect::<Option<Vec<_>>>()).ok_or_else(|| format!("sizes is a list of pixels across, not {v}"))?,
        };
        let out = o.text("out")?.map(str::to_string);
        let film = out.as_deref().is_some_and(crate::video::is_film);
        let video = match o.get("video") {
            None if !film => None,
            Some(Value::Bool(false)) => None,
            v => {
                let own = json!({});
                let v = Opts::of(v.filter(|v| !v.is_boolean()).unwrap_or(&own), "video", &["seconds", "fps", "turn", "clip"])?;
                let some = |k: &str, lo: f32, hi: f32| v.get(k).map(|_| v.part(k, 1., lo, hi)).transpose();
                Some(VideoAsk { seconds: some("seconds", 0.1, 60.)?, fps: v.part("fps", 24., 1., 60.)?, turn: some("turn", -3600., 3600.)?, clip: v.text("clip")?.map(str::to_string), webm: out.as_deref().is_some_and(|o| o.ends_with(".webm")) })
            }
        };
        // So many pictures are each quicker; what is left of the noise is hidden by their moving.
        let quick = draft || video.is_some();
        let size = o.get("size").map_or(Ok([sizes.iter().copied().max().unwrap_or(if video.is_some() { 640 } else if draft { 512 } else { 1024 }); 2]), pixels)?;
        let sheet = match o.get("sheet") {
            None => None,
            Some(v) => {
                let s = Opts::of(v, "sheet", &["turns", "frames", "times", "clip", "cols", "gap"])?;
                let turns = match s.get("turns") {
                    None => vec![0.],
                    Some(Value::Array(a)) => a.iter().map(|x| x.as_f64().map(|x| x as f32)).collect::<Option<Vec<_>>>().ok_or("sheet `turns` is how many ways round, or a list of degrees")?,
                    Some(v) => {
                        let n = v.as_u64().filter(|n| (1..=360).contains(n)).ok_or_else(|| format!("sheet `turns` is how many ways round (1 to 360), or a list of degrees, not {v}"))?;
                        (0..n).map(|i| i as f32 * 360. / n as f32).collect()
                    }
                };
                let clip = s.text("clip")?.map(str::to_string);
                let times = match s.get("times") {
                    None => Times::Even,
                    Some(Value::String(w)) if w == "moments" => Times::Moments,
                    Some(Value::Array(a)) if !a.is_empty() && a.iter().all(|t| t.as_f64().is_some_and(|t| t >= 0.)) => Times::These(a.iter().filter_map(Value::as_f64).map(|t| t as f32).collect()),
                    Some(v) => return Err(format!("sheet `times` is seconds, [0, .4, .75], or \"moments\": where the clip starts, strikes, lands, turns and ends, not {v}")),
                };
                let frames = match &times {
                    Times::These(t) if s.get("frames").is_none() => t.len() as u32,
                    Times::These(_) => return Err("sheet has `frames` and `times`: times says which already".into()),
                    _ => s.part("frames", if clip.is_some() || times == Times::Moments { 8. } else { 1. }, 1., 256.)? as u32,
                };
                if turns.is_empty() || turns.len() * frames as usize > 1024 {
                    return Err(format!("sheet is {} pictures; 1 to 1024 are drawn", turns.len() * frames as usize));
                }
                Some(SheetAsk { turns, frames, times, clip, cols: s.get("cols").map(|_| s.part("cols", 1., 1., 1024.)).transpose()?.map(|c| c as u32), gap: s.part("gap", 0., 0., 256.)? as u32 })
            }
        };
        let cameras = cameras(o.get("camera"))?;
        if !cameras.is_empty() && (sheet.is_some() || video.is_some() || o.get("beside").is_some()) {
            return Err("several cameras each take one picture: leave out sheet, video and beside, or ask with one camera".into());
        }
        let (whole, part, size) = cropped(&o, size)?;
        if part != ALL && (sheet.is_some() || o.get("relief").is_some()) {
            return Err("crop is a part of one picture or film: leave out sheet and relief".into());
        }
        let denoise = o.flag("denoise", true)?;
        if out.as_ref().is_some_and(|o| !o.ends_with(".png")) && !film {
            return Err("out is a .png inside the worktree, or a .mp4 or .webm for a film".into());
        }
        if video.is_some() && (sheet.is_some() || o.get("relief").is_some() || o.get("glow").is_some()) {
            return Err("video is a film alone: leave out sheet, relief and glow".into());
        }
        if video.is_some() && out.is_some() && !film {
            return Err("a film's out ends in .mp4 or .webm".into());
        }
        // By day an eye opens nearly all the way under trees; at a low sun and by night it leaves some of the dark.
        // By a fire it is the fire one sees by, and the dark round it stays dark.
        let fires = o.get("effects").is_some_and(|e| { let e = e.to_string(); ["flame", "torch", "campfire", "brazier"].iter().any(|k| e.contains(k)) });
        let eye = sky.as_ref().map_or(0., |s| if s.kind == "night" { if fires { 0.12 } else { 0.30 } } else { 0.42 + 0.36 * ((s.way()[2] - 0.08) / 0.30).clamp(0., 1.) });
        Ok(Ask {
            of, mats: mats(o.get("mats"), "mats")?, light, lights, sky, spray: Vec::new(), env: o.get("env").map(world).transpose()?, camera: cameras.first().map_or_else(|| view(o.get("camera").unwrap_or(&Value::Null)), |c| Ok(c.1.clone()))?, cameras, size, whole, part, beside: o.text("beside")?.map(str::to_string), sizes, floor, floor_z, back,
            exposure: o.part("exposure", 0., -20., 20.)?, meter: o.part("meter", eye, 0., 1.)?, tone, own_tone: o.get("tone").is_none(), bloom: o.part("bloom", 0., 0., 4.)?, samples: o.part("samples", if draft && wide { 8. } else if draft { 24. } else if wide && !lamps { 96. } else if video.is_some() { 64. } else { 256. }, 1., super::sample::MOST as f32)? as u32, noise: o.part("noise", if draft { 0.12 } else if lamps { 0.028 } else if wide { 0.05 } else if quick { 0.07 } else if denoise { 0.04 } else { 0.01 }, 0., 1.)?,
            seconds: o.get("seconds").map(|_| o.part("seconds", 1., 0.05, 3600.)).transpose()?, seed: o.part("seed", 0., 0., 1e6)? as u32, denoise, caustics: o.flag("caustics", false)?,
            depth: o.part("depth", if draft && wide { 3. } else if wide { 6. } else { 32. }, 1., 64.)? as u32, exact: o.flag("exact", false)?, gpu: o.flag("gpu", true)?, glow: o.flag("glow", false)?,
            relief: match o.get("relief") {
                None | Some(Value::Bool(false)) => None,
                Some(Value::Bool(true)) => Some(crate::tex::Green::Godot),
                Some(v) => match v.as_str() {
                    Some("godot") => Some(crate::tex::Green::Godot),
                    Some("unreal") => Some(crate::tex::Green::Unreal),
                    _ => return Err(format!("relief is True (green up, as Godot and Unity have it) or \"unreal\" (green down), not {v}")),
                },
            },
            deep: match o.num("bits", 8.)? { 8. => false, 16. => true, b => return Err(format!("bits is 8 or 16, not {b}")) }, sheet, video, out, mood, draft, effects: crate::fx::FxAsk::all(o.get("effects"))?,
            shutter: match o.get("shutter") { Some(Value::Bool(b)) => *b as u32 as f32 * 0.5, _ => o.part("shutter", 0., 0., 4.)? },
        })
    }
}

// ------------------------------------------------------------------ lights that come as a set

impl Rig {
    /// The lamps and the world of a set, for a subject `r` from its middle to its corners. They stand
    /// round the camera, which looks along `-back`: a set lights what is seen, from wherever.
    pub fn lights(&self, mid: V3, r: f32, back: V3) -> (Vec<Light>, World) {
        let turn = (back[0]).atan2(-back[1]) + self.turn.to_radians();
        let turn = if back[0].hypot(back[1]) < 1e-3 { self.turn.to_radians() } else { turn };
        let (s, c) = turn.sin_cos();
        // Across the picture, away from the camera, up.
        let way = |p: V3| -> V3 { [c * p[0] - s * p[1], s * p[0] + c * p[1], p[2]] };
        let k = self.power;
        // Watts go up with the square of the size, so a ring and a house look the same.
        let lamp = |at: V3, size: [f32; 2], round: bool, watts: f32, tint: V3| Light::area(add(mid, mul(way(at), r)), mid, size.map(|s| s * r), round, mul(tint, watts * r * r * k));
        let sky = |top: V3, horizon: V3, ground: V3, fall: f32, windows: Vec<(V3, f32, f32, V3)>| SkyAsk { top, horizon, ground, fall, turn: 0., power: k, windows: windows.into_iter().map(|w| (way(w.0), w.1, w.2, w.3)).collect() }.world();
        let sun = |at: V3, angle: f32, watts: f32, tint: V3| Light::sun(way(at), angle, mul(tint, watts * k));
        const W: V3 = [1.; 3];
        match self.preset.as_str() {
            "none" => (Vec::new(), World::even([0.; 3])),
            // Dark round it, one big soft box from the left, two behind for the edges, a strip on top for
            // a long clean shine: what chrome, lacquer and glass look best in.
            "studio" => (
                vec![
                    lamp([-2.9, -3.2, 3.0], [2.3, 2.3], true, 300., [1., 0.98, 0.95]),
                    lamp([3.4, -2.6, 1.1], [2.1, 2.1], true, 68., [0.82, 0.88, 1.]),
                    lamp([0.4, 0.4, 3.9], [2.8, 2.8], true, 92., W),
                    lamp([-2.6, 2.7, 3.2], [1.1, 2.9], false, 192., [0.9, 0.9, 1.]),
                    lamp([3., 2.4, 2.9], [1.1, 2.9], false, 224., [1., 0.93, 0.95]),
                    lamp([-0.7, -3.6, 2.6], [4.2, 0.45], false, 52., W),
                ],
                sky([0.085, 0.085, 0.1], [0.045, 0.045, 0.055], [0.02, 0.02, 0.024], 1., vec![([-0.55, -0.75, 0.45], 14., 42., [0.5, 0.48, 0.46]), ([0.75, -0.55, 0.25], 8., 30., [0.25, 0.27, 0.3]), ([0.1, 0.8, 0.75], 6., 22., [0.2, 0.19, 0.2])]),
            ),
            // Light all round and a big box overhead: soft shadows on white, as a shop shows its goods.
            "product" => (
                vec![
                    lamp([-0.6, -0.9, 4.2], [5., 5.], false, 378., W),
                    lamp([-4.2, -1.6, 1.2], [2.6, 3.4], false, 176., W),
                    lamp([4.2, -1.2, 1.2], [2.6, 3.4], false, 109., W),
                ],
                World::even(mul([0.3; 3], k)),
            ),
            // A key, a strip and two edges of colour over an even blue: reads small, on light and dark.
            "icon" => (
                vec![
                    lamp([-2.3, -4.2, 3.2], [3.5, 3.5], false, 330., [1., 0.94, 0.85]),
                    lamp([0.7, -3.2, 4.2], [4.9, 0.65], false, 190., W),
                    lamp([1.8, -5.6, -1.7], [4.9, 4.9], false, 80., [0.8, 0.85, 1.]),
                    lamp([0., -7.8, 1.], [8.4, 8.4], false, 80., [1., 0.95, 0.88]),
                    lamp([-3.2, 1.2, -0.4], [2.1, 2.1], false, 225., [0.62, 0.86, 1.]),
                    lamp([3.2, 1.2, 1.3], [2.1, 2.1], false, 225., [1., 0.72, 0.6]),
                ],
                World::even(mul([0.15, 0.15, 0.22], k)),
            ),
            "day" => (vec![sun([-0.55, -0.6, 0.85], 1.5, 3.4, [1., 0.95, 0.86])], sky([0.16, 0.32, 0.72], [0.62, 0.74, 0.9], [0.22, 0.2, 0.17], 0.45, vec![([-0.55, -0.6, 0.85], 4., 28., [0.6, 0.55, 0.45])])),
            "sunset" => (
                vec![sun([-0.85, 0.35, 0.26], 3., 4.2, [1., 0.52, 0.2]), lamp([2.6, -3.4, 1.8], [3., 3.], true, 120., [0.62, 0.6, 1.])],
                sky([0.1, 0.12, 0.36], [0.95, 0.4, 0.2], [0.1, 0.07, 0.09], 0.4, vec![([-0.85, 0.35, 0.2], 6., 40., [1.3, 0.55, 0.16])]),
            ),
            "night" => (
                vec![sun([-0.5, -0.35, 0.8], 4., 0.9, [0.62, 0.76, 1.]), lamp([2.8, 2.6, 2.2], [1.2, 2.6], false, 170., [0.42, 0.62, 1.])],
                sky([0.008, 0.012, 0.035], [0.028, 0.04, 0.085], [0.006, 0.007, 0.012], 0.6, vec![]),
            ),
            // Warm light from behind that cuts the shape out, an edge on each side, and just enough in front
            // to see a face by: a hero as a poster has one.
            "hero" => (
                vec![
                    Light::spot(add(mid, mul(way([0.5, 4.2, 2.1]), r)), add(mid, mul(way([0., 0., 0.25]), r)), 0.35 * r, 46., 0.9, mul([1., 0.66, 0.35], 1500. * r * r * k)),
                    lamp([-2.7, 2.0, 1.7], [0.7, 3.2], false, 210., [1., 0.78, 0.52]),
                    lamp([2.8, 1.7, 1.3], [0.7, 3.2], false, 170., [1., 0.70, 0.42]),
                    lamp([-2.2, -3.3, 2.4], [2.2, 2.2], true, 135., [1., 0.90, 0.78]),
                    lamp([3.2, -2.8, 0.4], [3.2, 3.2], true, 16., [0.62, 0.72, 1.]),
                ],
                sky([0.035, 0.028, 0.024], [0.05, 0.036, 0.026], [0.012, 0.009, 0.008], 0.8, vec![([-0.5, -0.8, 0.4], 12., 40., [0.22, 0.19, 0.16])]),
            ),
            // Fire from below on one side, a cold edge on the other.
            "forge" => (
                vec![
                    lamp([1.9, -2.0, -0.5], [1.7, 1.2], false, 240., [1., 0.42, 0.13]),
                    lamp([0.6, 3.2, 0.2], [2.6, 1.4], false, 420., [1., 0.46, 0.16]),
                    lamp([-2.8, 1.5, 2.3], [0.8, 2.8], false, 190., [0.50, 0.68, 1.]),
                    lamp([-2.4, -3.0, 1.8], [2.6, 2.6], true, 36., [0.78, 0.82, 1.]),
                ],
                sky([0.012, 0.014, 0.022], [0.05, 0.022, 0.012], [0.05, 0.018, 0.006], 0.7, vec![([0.6, -0.5, -0.2], 10., 40., [0.4, 0.14, 0.04])]),
            ),
            // The moon behind one shoulder, and a sky's worth of blue.
            "moon" => (
                vec![
                    lamp([-1.9, 3.3, 2.9], [1.3, 1.3], true, 460., [0.66, 0.80, 1.]),
                    lamp([2.9, 1.5, 0.9], [0.7, 2.8], false, 120., [0.48, 0.64, 1.]),
                    lamp([-2.6, -2.9, 2.2], [2.8, 2.8], true, 64., [0.72, 0.82, 1.]),
                ],
                sky([0.022, 0.034, 0.075], [0.045, 0.06, 0.11], [0.008, 0.010, 0.018], 0.6, vec![([0.4, -0.8, 0.5], 14., 44., [0.12, 0.15, 0.24])]),
            ),
            // One beam from high up, and little else.
            "crypt" => (
                vec![
                    Light::spot(add(mid, mul(way([-1.7, 2.1, 4.2]), r)), add(mid, mul(way([0.1, 0., -0.1]), r)), 0.14 * r, 34., 0.35, mul([0.94, 1., 0.92], 2600. * r * r * k)),
                    lamp([2.7, 2.1, 0.6], [0.8, 2.6], false, 90., [0.70, 0.88, 0.86]),
                    lamp([-2.6, -2.9, 1.0], [2.6, 2.6], true, 34., [0.86, 0.95, 0.92]),
                ],
                sky([0.012, 0.016, 0.015], [0.022, 0.028, 0.026], [0.006, 0.008, 0.007], 0.7, vec![([-0.5, -0.8, 0.3], 14., 40., [0.10, 0.12, 0.11])]),
            ),
            // From above and a little from below, from no side: shape and nothing else, for what another light will be laid on.
            "even" => (Vec::new(), sky([1.05; 3], [0.85; 3], [0.35; 3], 1., vec![])),
            // An overcast sky by a tall window: soft shadows, one side of a thing fuller lit than the other, and a glint in an eye.
            _ => (Vec::new(), sky([0.66; 3], [0.50; 3], [0.24; 3], 1., vec![([-0.62, -0.66, 0.52], 14., 34., [1.95, 1.91, 1.85]), ([-0.56, -0.74, 0.40], 7., 10., [15., 14.8, 14.4]), ([0.80, 0.45, 0.45], 8., 30., [0.55, 0.57, 0.60])])),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn an_ask_that_is_wrong_says_what_is_right() {
        for (v, want) in [
            (json!({"lights": [{"area": [0, 0, 1], "watts": 3}]}), "`watts`"),
            (json!({"camera": {"trun": 3}}), "`turn`"),
            (json!({"light": "studo"}), "`studio`"),
            (json!({"mats": {"A": {"colour": "#fff"}}}), "`color`"),
            (json!({"mats": {"A": {"rough": 7}}}), "0 to 1"),
            (json!({"camera": {"from": [0, 0, 1], "turn": 3}}), "`from`"),
            (json!({"env": "x.jpg"}), ".exr"),
            (json!({"size": 4}), "8 to 8192"),
            (json!({"background": "blue"}), "colour"),
            (json!({"sheet": {"turns": 100, "frames": 20}}), "1024"),
            (json!({"lights": [{"lamp": [0, 0, 1]}]}), "\"area\""),
        ] {
            let e = Ask::read(&v).unwrap_err();
            assert!(e.contains(want), "{v}: {e}");
        }
        let a = Ask::read(&json!({"of": "SM_A", "size": [640, 360], "floor": "shadow", "mats": {"G": "#ff0000"}, "sizes": [64], "camera": "top"})).unwrap();
        assert!(a.size == [640, 360] && a.floor == Floor::Shadow(1.) && a.camera.flat && a.mats[0].1.color == Some([1., 0., 0.]));
        assert_eq!(Ask::read(&json!({"env": "#222222"})).unwrap().light.preset, "none");
    }
}

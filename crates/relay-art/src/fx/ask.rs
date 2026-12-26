//! What an effect is asked for with, in a recipe (`effect("Orb", "orb", ..)`) and in a render's `effects`.

use super::flame::{climbs, Like, LIKES, TORN};
use super::{blast, flying, water};
use crate::render::ask::{color, Opts};
use crate::render::mood::{spot, Spot};
use relay_mesh::math::{add, len, V3};
use serde_json::Value;

type Res<T> = Result<T, String>;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Orb,
    Beam,
    Lightning,
    Stream,
    Ring,
    Trail,
    Aura,
    Shield,
    Flame,
    Leaves,
    Petals,
    Feathers,
    Ash,
    Snow,
    Rain,
    Dust,
    Splash,
    Water,
    Explosion,
}

impl Kind {
    /// What the wind carries, all through the picture.
    pub fn flies(self) -> bool {
        matches!(self, Kind::Leaves | Kind::Petals | Kind::Feathers | Kind::Ash | Kind::Snow | Kind::Rain | Kind::Dust)
    }

    /// It is made of faces that are lit, and no light itself.
    pub fn solid(self) -> bool {
        matches!(self, Kind::Splash | Kind::Water) || self.flies() && !flying::small(self)
    }
}

pub const KINDS: &[(&str, Kind)] = &[("orb", Kind::Orb), ("beam", Kind::Beam), ("lightning", Kind::Lightning), ("stream", Kind::Stream), ("ring", Kind::Ring), ("trail", Kind::Trail), ("aura", Kind::Aura), ("shield", Kind::Shield), ("flame", Kind::Flame),
    ("leaves", Kind::Leaves), ("petals", Kind::Petals), ("feathers", Kind::Feathers), ("ash", Kind::Ash), ("snow", Kind::Snow), ("rain", Kind::Rain), ("dust", Kind::Dust), ("splash", Kind::Splash), ("water", Kind::Water), ("explosion", Kind::Explosion)];

/// Colours by what they are of: of the core, of most of it, and of its edge and what is faint.
pub const COLORS: &[(&str, [V3; 3])] = &[
    ("fire", [[1., 0.82, 0.46], [1., 0.33, 0.05], [0.85, 0.05, 0.008]]),
    ("blood", [[1., 0.8, 0.76], [1., 0.05, 0.045], [0.5, 0.004, 0.014]]),
    ("holy", [[1., 0.95, 0.8], [1., 0.66, 0.2], [0.85, 0.26, 0.03]]),
    ("frost", [[0.88, 0.97, 1.], [0.3, 0.7, 1.], [0.05, 0.2, 0.85]]),
    ("water", [[0.82, 1., 1.], [0.08, 0.5, 0.95], [0.008, 0.13, 0.55]]),
    ("storm", [[0.9, 0.94, 1.], [0.38, 0.5, 1.], [0.11, 0.1, 0.9]]),
    ("arcane", [[1., 0.84, 1.], [0.58, 0.16, 1.], [0.18, 0.02, 0.8]]),
    ("poison", [[0.93, 1., 0.68], [0.4, 1., 0.08], [0.05, 0.45, 0.02]]),
    ("nature", [[1., 1., 0.75], [0.48, 0.93, 0.22], [0.05, 0.45, 0.1]]),
    ("spirit", [[0.86, 1., 0.97], [0.12, 0.92, 0.78], [0.015, 0.32, 0.46]]),
    ("void", [[1., 0.56, 0.84], [0.5, 0.03, 0.46], [0.09, 0.004, 0.24]]),
    ("moon", [[1., 1., 1.], [0.72, 0.84, 1.], [0.28, 0.4, 0.78]]),
];

/// How it carries itself: how wild, how fast, and how much comes off it, each times the usual.
pub const MOODS: &[(&str, [f32; 3])] = &[("calm", [0.5, 0.6, 0.4]), ("alive", [1., 1., 1.]), ("wild", [1.7, 1.5, 1.8])];

/// Which way a flat one faces.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Facing {
    Way(V3),
    Eye,
}

/// Everything an effect can be told; what a kind does not take is refused when it is read.
#[derive(Debug, Clone, PartialEq)]
pub struct FxAsk {
    pub name: String,
    pub kind: Kind,
    pub at: Option<Spot>,
    pub to: Option<Spot>,
    /// Places it goes by, from the first to the last.
    pub path: Vec<Spot>,
    /// What it is on, of an aura.
    pub on: Option<String>,
    pub size: f32,
    pub ramp: [V3; 3],
    pub wild: f32,
    pub off: f32,
    pub glow: f32,
    pub light: f32,
    pub speed: f32,
    /// Seconds until it is as it was.
    pub round: f32,
    pub seed: u32,
    pub time: f32,
    pub many: f32,
    pub sparks: f32,
    pub wisps: f32,
    pub rings: u32,
    pub twist: f32,
    pub bend: f32,
    pub strike: bool,
    pub source: bool,
    pub rate: f32,
    pub facing: Facing,
    pub runes: f32,
    pub points: u32,
    pub seconds: f32,
    pub rise: f32,
    pub cells: f32,
    /// Which make of flame it is, how wide it is times the usual, and the smoke off it.
    pub like: Like,
    pub wide: f32,
    pub smoke: f32,
    /// Whether a fire of wood lies on coals and chars what stands in it: not at 0.
    pub coals: f32,
    /// How much it blows off the ground, of an explosion.
    pub dust: f32,
    /// Where an orb draws something up to itself from: the bowl under it.
    pub draws: Option<Spot>,
    /// The asset that goes off, of an explosion: what is left of that flies and lies about.
    pub bursts: Option<String>,
    /// The air it is in, metres a second; `told` when it was said and is not the usual.
    pub wind: V3,
    pub told: bool,
    /// Its colours are those of fire, whose foot is blue.
    pub fiery: bool,
}

const ALL: &[&str] = &["kind", "size", "color", "core", "edge", "mood", "glow", "light", "speed", "loop", "seed", "time", "sparks"];

/// What else each takes.
fn own(kind: Kind) -> &'static [&'static str] {
    match kind {
        Kind::Orb => &["at", "off", "wisps", "rings", "draws"],
        Kind::Beam => &["at", "off", "to", "path", "many", "twist", "bend", "strike", "source"],
        Kind::Lightning => &["at", "off", "to", "path", "many", "bend", "strike", "source", "rate"],
        Kind::Stream => &["at", "off", "to", "path", "many", "twist", "bend", "strike", "source"],
        Kind::Ring => &["at", "off", "facing", "rings", "runes", "points"],
        Kind::Trail => &["on", "at", "off", "to", "many", "seconds"],
        Kind::Aura => &["on", "wisps", "rise"],
        Kind::Shield => &["at", "off", "cells", "rings"],
        Kind::Flame => &["at", "off", "like", "wide", "wind", "smoke", "coals"],
        Kind::Leaves | Kind::Petals | Kind::Feathers | Kind::Ash | Kind::Snow | Kind::Rain | Kind::Dust => &["at", "off", "many", "wide", "wind"],
        Kind::Splash => &["at", "off", "rings"],
        Kind::Water => &["at", "off", "to", "path", "twist", "bend"],
        Kind::Explosion => &["at", "off", "many", "wind", "smoke", "dust", "bursts"],
    }
}

fn picked<T: Copy>(what: &str, said: &str, there: &[(&str, T)]) -> Res<T> {
    there.iter().find(|n| n.0 == said).map(|n| n.1).ok_or_else(|| {
        let names: Vec<&str> = there.iter().map(|n| n.0).collect();
        match crate::starlib::nearest(said, &names) {
            Some(n) => format!("no {what} named {said:?}; did you mean {n:?}?"),
            None => format!("no {what} named {said:?}; there are {}", names.join(", ")),
        }
    })
}

/// The colours of one that is said by a number: whiter in the core, deeper at the edge.
fn of_one(c: V3) -> [V3; 3] {
    let top = c[0].max(c[1]).max(c[2]).max(1e-6);
    let mid = c.map(|x| x / top);
    [mid.map(|x| x + (1. - x) * 0.78), mid, mid.map(|x| x * x * 0.8)]
}

impl FxAsk {
    pub fn read(v: &Value, name: &str) -> Res<FxAsk> {
        let what = if name.is_empty() { "effect".to_string() } else { format!("effect {name:?}") };
        let kinds: Vec<&str> = KINDS.iter().map(|k| k.0).collect();
        let said = v.get("kind").and_then(Value::as_str).ok_or_else(|| format!("{what} needs its `kind`: {}", kinds.join(", ")))?;
        let kind = picked("effect", said, KINDS)?;
        let takes: Vec<&str> = ALL.iter().chain(own(kind)).copied().collect();
        let o = Opts::of(v, &format!("{what} ({said})"), &takes)?;
        let makes: Vec<(&str, Like)> = LIKES.iter().map(|l| (l.name, *l)).collect();
        let like = picked("flame", o.text("like")?.unwrap_or("candle"), &makes).map_err(|e| format!("{what} `like`: {e}"))?;
        let fiery = matches!(kind, Kind::Flame | Kind::Explosion) && o.get("color").is_none_or(|c| c == "fire");
        let ramp = match o.get("color") {
            // What is a thing and no light has the colours of things.
            None if kind.flies() => picked("colour", flying::shade(kind), flying::SHADES)?,
            Some(Value::String(s)) if kind.flies() && !s.starts_with('#') => picked("colour", s, flying::SHADES).map_err(|e| format!("{what} `color`: {e}; or \"#rrggbb\""))?,
            Some(c) if kind.flies() => { let c = color(c, &format!("{what} `color`"))?; [c, c.map(|x| x * 0.6), c.map(|x| x + (1. - x) * 0.25)] }
            None if kind.solid() => [[1.; 3], [0.72, 0.92, 0.95], [1.; 3]],
            _ if fiery && kind == Kind::Flame && like.churn > 0. => TORN,
            None => COLORS[match kind { Kind::Orb => 1, Kind::Beam | Kind::Ring => 6, Kind::Lightning => 5, Kind::Stream => 3, Kind::Trail => 11, Kind::Aura => 2, Kind::Shield => 3, _ => 0 }].1,
            Some(Value::String(s)) if !s.starts_with('#') => picked("colour", s, COLORS).map_err(|e| format!("{what} `color`: {e}; or \"#rrggbb\""))?,
            Some(c) => of_one(color(c, &format!("{what} `color`"))?),
        };
        let ramp = [o.color("core")?.unwrap_or(ramp[0]), ramp[1], o.color("edge")?.unwrap_or(ramp[2])];
        let [wild, fast, off] = picked("mood", o.text("mood")?.unwrap_or("alive"), MOODS).map_err(|e| format!("{what}: {e}"))?;
        let away = o.v3("off")?.unwrap_or([0.; 3]);
        let place = |k: &str| -> Res<Option<Spot>> { o.get(k).map(|v| spot(v, &format!("{what} `{k}`"))).transpose() };
        let moved = |s: Spot| match s { Spot::At(p) => Spot::At(add(p, away)), Spot::Of(n, p) => Spot::Of(n, add(p, away)) };
        let path: Vec<Spot> = match o.get("path") {
            None => Vec::new(),
            Some(Value::Array(a)) if (2..=64).contains(&a.len()) => a.iter().enumerate().map(|(i, v)| spot(v, &format!("{what} `path`[{i}]")).map(moved)).collect::<Res<_>>()?,
            Some(v) => return Err(format!("{what} `path` is a list of 2 to 64 places, each [x, y, z] or a name, not {v}")),
        };
        if !path.is_empty() && (o.get("at").is_some() || o.get("to").is_some()) {
            return Err(format!("{what} has a `path`, which says where it begins and ends: leave out `at` and `to`"));
        }
        let (at, to) = (place("at")?.map(moved), place("to")?);
        if at.is_some() && to.is_none() && matches!(kind, Kind::Beam | Kind::Lightning | Kind::Stream | Kind::Trail | Kind::Water) {
            return Err(format!("{what} goes from `at` to `to`: say `to` too, a place or a name"));
        }
        if o.get("on").is_some() && at.is_some() {
            return Err(format!("{what} is told `on` and `at`: one of them says where it is"));
        }
        let facing = match o.get("facing") {
            None => Facing::Way([0., 0., 1.]),
            Some(Value::String(s)) => picked("way", s, &[("up", Facing::Way([0., 0., 1.])), ("front", Facing::Way([0., -1., 0.])), ("side", Facing::Way([1., 0., 0.])), ("eye", Facing::Eye)]).map_err(|e| format!("{what} `facing`: {e}; or [x, y, z]"))?,
            Some(_) => match o.v3("facing")? { Some(w) if w.iter().any(|x| *x != 0.) => Facing::Way(relay_mesh::math::unit(w)), w => return Err(format!("{what} `facing` is a way, [x, y, z], up, front, side or eye, not {w:?}")) },
        };
        let times = |k: &str, most: f32| o.part(k, 1., 0., most);
        let wind = o.v3("wind")?.unwrap_or([0.; 3]);
        if len(wind) > 60. {
            return Err(format!("{what} `wind` is metres a second, [x, y, z]: 1 is a breeze, 10 a storm, 60 the most, not {}", len(wind).round()));
        }
        let size = o.part("size", match kind { Kind::Orb => 0.24, Kind::Beam => 0.16, Kind::Lightning => 0.04, Kind::Stream => 0.3, Kind::Ring => 1.6, Kind::Trail => 1., Kind::Aura => 0.12, Kind::Shield => 2.4, Kind::Flame => like.size, Kind::Splash => 0.5, Kind::Explosion => 3., Kind::Water => 0.07, k => flying::usual(k) }, if flying::small(kind) { 1e-4 } else { 1e-3 }, 1e3)?;
        Ok(FxAsk {
            name: name.into(), kind, at, to, path, on: o.text("on")?.map(str::to_string),
            size,
            ramp, wild, off, glow: o.part("glow", 1., 0., 50.)?, light: o.part("light", 1., 0., 50.)?, speed: o.part("speed", 1., 0., 10.)? * fast,
            round: o.part("loop", if kind.flies() { 8. } else if kind == Kind::Splash { water::lasts(size) } else if kind == Kind::Explosion { blast::lasts(size) } else { 4. }, 0.5, 30.)?, seed: o.part("seed", 1., 0., 1e6)? as u32, time: o.part("time", 0., 0., 600.)?,
            many: times("many", 10.)?, sparks: times("sparks", 10.)? * off, wisps: times("wisps", 10.)? * off, rings: o.part("rings", 3., 0., 12.)? as u32,
            twist: o.part("twist", 1., -20., 20.)?, bend: o.part("bend", 0., -10., 10.)?, strike: o.flag("strike", true)?, source: o.flag("source", true)?, rate: o.part("rate", 2., 0.1, 20.)?,
            facing, runes: times("runes", 4.)?, points: o.part("points", 6., 0., 12.)? as u32, seconds: if kind == Kind::Flame { climbs(size) * 1.7 } else { o.part("seconds", 0.25, 0.02, 3.)? }, rise: times("rise", 5.)?, cells: times("cells", 5.)?,
            like, wide: if kind.flies() { o.part("wide", 2.5, 0.05, 200.)? } else { o.part("wide", 1., 0.2, 4.)? }, coals: o.part("coals", 1., 0., 1.)?, smoke: o.part("smoke", (kind == Kind::Explosion) as u32 as f32, 0., 4.)?, dust: times("dust", 4.)?, draws: place("draws")?, bursts: o.text("bursts")?.map(str::to_string), wind, told: o.get("wind").is_some(), fiery,
        })
    }

    /// What `effects` of a render holds: each by its name in the recipe (`known`), or said on the spot.
    pub fn all(v: Option<&Value>) -> Res<Vec<Said>> {
        let one = |v: &Value| -> Res<Said> {
            match v {
                Value::String(s) => Ok(Said::Named(s.clone())),
                Value::Object(_) => FxAsk::read(v, "").map(|a| Said::Here(Box::new(a))),
                v => Err(format!("effects are names of what effect(..) made, or dicts such as {{\"kind\": \"orb\", \"at\": \"hand_r\"}}, not {v}")),
            }
        };
        let some = match v {
            None | Some(Value::Bool(false)) => Vec::new(),
            Some(Value::Array(a)) => a.iter().map(one).collect::<Res<_>>()?,
            Some(v) => vec![one(v)?],
        };
        if some.len() > MOST { Err(format!("a picture has {MOST} effects at most, not {}", some.len())) } else { Ok(some) }
    }

    /// The names of all things it is put on.
    pub fn names(&self) -> impl Iterator<Item = &str> {
        self.at.iter().chain(&self.to).chain(&self.path).filter_map(|s| match s { Spot::Of(n, _) => Some(n.as_str()), Spot::At(_) => None }).chain(self.on.as_deref())
    }
}

/// Most effects in one picture.
pub const MOST: usize = 24;

/// An effect as a render has it.
#[derive(Debug, Clone, PartialEq)]
pub enum Said {
    Named(String),
    Here(Box<FxAsk>),
}

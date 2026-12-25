//! What makes a picture of a thing a picture of a place: haze and smoke, embers, a halo, what is far
//! behind, and the last touch of colour (docs/ART.md, "Atmosphere"). Here is what is asked for and what
//! is laid on a picture after it is drawn; the air itself is [`super::volume`].

use super::ask::{color, gobo, nums, Opts};
use super::eye::Eye;
use super::light::{Gobo, Light};
use super::material::Material;
use super::sample::hash;
use super::scene::Scene;
use super::shoot::{Film, Print};
use super::volume::{Haze, Layer, Puff};
use crate::fluid::flow::Stir;
use crate::fluid::plume::Plume;
use crate::fluid::Cloud;
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde_json::{json, Map, Value};
use std::f32::consts::TAU;
use std::sync::Arc;

type Res<T> = Result<T, String>;

/// `art_spec("atmosphere")`.
pub const SPEC: &str = r##"Air and mood: options of render()/art_render that go with every other one. Orbs, beams, lightning, auras, trails: art_spec("effects").
mood      a whole look in one word, and anything said besides goes over it: saint (warm backlight, gold halo, embers, cavern)
          hero (warm rim) forge moonlit crypt battle. Each sets light, haze, motes, background, bloom, vignette, tone, grade.
haze      .3: hides so much of what is far behind; lamps make shafts in it. {much, color, ahead 0..0.9 (glows towards a
          lamp behind it), uneven, billows m, reach m, low m, far: True (blue) | colour it turns to far behind what is sharp}.
          fog: the same lying low; {low: metres till half as thick}
smoke     "SM_Censer" | "MaterialName" | "bone" | [x, y, z] | {from, off, kind, size, much, color, fire, glow, wind -1..1 or [x, y],
          time s, seed, solid}, or a list of up to 8. From a name it leaves the top of that thing. size: metres it rises.
          It goes round the picture's things and figures and spreads under a ceiling; solid=False: through them, a little sooner made.
          kind: incense (a thread that sways, then folds) smoke steam chimney dust fire torch explosion magic. The last
          five move by time; fire, torch, explosion and magic give light.
rays      True | "window" "slats" "leaves" | {from, to, angle, gobo, color, power}: a beam from high behind, cut into shafts.
          Any {"spot": ...} light takes gobo="window"|"slats"|"leaves"|"rays" too.
motes     embers sparks dust ash snow | {kind, many, size, glow, blur: each times the usual, 1; color} | a list. Near ones are large and soft; embers and sparks fly up out of a fire in effects=
halo      True | "double" "rays" | {at: place or bone, r: metres, width: times the usual, color, power, style}: a thin ring of light behind the head.
background "glow" "clouds" "cavern" "hall" | {mood, color, dark, power, at:[across, down]}: what is far behind, drawn, not modelled.
light     also hero forge moon crypt: strong light from behind, little from before.
vignette  0..1.   grade: warm cold gold noir teal | {warm, contrast, colour, shadows, lights, local}  local 0..1: a dark foreground opened, a bright sky held, as an engine's local exposure (.42 under a sky)
draft     True: 512 px in a second or so, painted at 1024 px where it is not painted yet: to place and colour things by. Then without it.
A place is kept: smoke from a figure's hand follows it through a clip or a sheet.

Effects for the game, one call, no recipe: art_effect(kind="fire")   # kinds as above
  A flipbook: T_Fire.png (colour, straight alpha) and beside it _6P _6N (light from right top back; left bottom front:
  Unreal's six way lighting), _MV (motion vectors), .json (cols, rows, fps, frame size, loop, what to set in Unreal and Godot).
  frames=64 (always fills its grid) size=2048 (longer side) fps=30 loop speed color fire=[hot, cool] glow thick wind seed
  sixway=False vectors=False normal=True video=True (a film to look at) out="fx/T_Fire.png".

```
f = Figure("SK_Saint")
f.human(masc=.3)
f.wear("GoldPlate", ["head", "hand"], out=.01)
c = Asset("SM_Censer")
c.lathe([(0, 0), (.05, 0), (.1, .09), (.11, .15), (0, .12)], "Gold")
c.done()
render("Saint", of=["SK_Saint", {"of": "SM_Censer", "at": [.5, -.3, .8]}], mood="saint", smoke="SM_Censer", size=[720, 1024])
```
"##;

/// A place: three numbers, or the name of a thing, a material or a bone in the picture.
#[derive(Debug, Clone, PartialEq)]
pub enum Spot {
    At(V3),
    Of(String, V3),
}

#[derive(Debug, Clone, PartialEq)]
pub struct HazeAsk {
    pub much: f32,
    pub color: V3,
    /// Its colour far behind the subject, when that is another.
    pub far: Option<V3>,
    pub ahead: f32,
    /// How high it lies, in metres; everywhere when none.
    pub low: Option<f32>,
    pub uneven: f32,
    pub billows: Option<f32>,
    pub reach: Option<f32>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct SmokeAsk {
    pub from: Spot,
    pub kind: String,
    pub size: Option<f32>,
    pub much: f32,
    pub color: Option<V3>,
    pub fire: Option<[V3; 2]>,
    pub glow: f32,
    pub wind: [f32; 2],
    pub time: Option<f32>,
    pub seed: u32,
    /// It goes round what stands in its way.
    pub solid: bool,
    /// Seconds after which it begins again, of one that goes off once; and how fast its time goes, times the usual.
    pub round: Option<f32>,
    pub pace: f32,
    /// How high up it comes in, a share of its height: what leaves a flame is seen only as that goes out.
    pub comes: f32,
}

#[derive(Debug, Clone, PartialEq)]
pub struct MotesAsk {
    pub kind: String,
    pub many: u32,
    pub size: f32,
    pub color: Option<V3>,
    pub glow: f32,
    pub blur: f32,
    pub seed: u32,
    /// The fires in the picture they fly up from, each where its foot is and how high it burns: embers have one where there is any.
    pub fires: Vec<(V3, f32)>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct HaloAsk {
    pub at: Option<Spot>,
    pub r: Option<f32>,
    pub width: f32,
    pub color: V3,
    pub power: f32,
    pub style: String,
}

/// A beam from high up behind, cut into rays by what it comes through.
#[derive(Debug, Clone, PartialEq)]
pub struct RaysAsk {
    pub from: Option<V3>,
    pub to: Option<V3>,
    pub angle: f32,
    pub gobo: Gobo,
    pub color: V3,
    pub power: f32,
}

impl RaysAsk {
    /// `back` is from the subject to the eye: the beam stands behind, to the left.
    pub fn light(&self, mid: V3, r: f32, back: V3) -> Light {
        let flat = back[0].hypot(back[1]);
        let to = if flat < 1e-3 { [0., -1.] } else { [back[0] / flat, back[1] / flat] };
        let way = |p: V3| -> V3 { [-to[1] * p[0] - to[0] * p[1], to[0] * p[0] - to[1] * p[1], p[2]] };
        let at = self.from.unwrap_or_else(|| add(mid, mul(way([-1.9, 2.3, 3.1]), r)));
        let to = self.to.unwrap_or_else(|| add(mid, [0., 0., -0.15 * r]));
        let far = len(sub(to, at)) / r.max(1e-6);
        // As bright on the subject from any distance.
        Light::spot(at, to, 0.05 * r, self.angle, 0.35, mul(self.color, 900. * self.power * far * far * r * r)).through(self.gobo)
    }
}

/// What is far behind, drawn and not modelled.
#[derive(Debug, Clone, PartialEq)]
pub struct Behind {
    pub mood: String,
    pub color: V3,
    pub dark: V3,
    pub power: f32,
    /// Where it is brightest, 0 to 1 across and down; behind the subject when not said.
    pub at: Option<[f32; 2]>,
    pub seed: u32,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Grade {
    pub warm: f32,
    pub contrast: f32,
    pub colour: f32,
    pub shadows: V3,
    pub lights: V3,
    /// How far dark and bright parts are brought together, as an engine's local exposure does.
    pub local: f32,
}

impl Grade {
    /// Under a sky, when nothing is said.
    pub const OPEN: Grade = Grade { warm: 0.14, contrast: -0.36, colour: 1.14, shadows: [1.; 3], lights: [1.; 3], local: 0.42 };
}

#[derive(Debug, Clone, Default, PartialEq)]
pub struct Mood {
    pub haze: Option<HazeAsk>,
    pub fog: Option<HazeAsk>,
    pub smoke: Vec<SmokeAsk>,
    pub motes: Vec<MotesAsk>,
    pub halo: Option<HaloAsk>,
    pub rays: Option<RaysAsk>,
    pub behind: Option<Behind>,
    pub vignette: f32,
    pub grade: Option<Grade>,
}

pub const MOODS: &[&str] = &["saint", "hero", "forge", "moonlit", "crypt", "battle"];
pub const BEHINDS: &[&str] = &["glow", "clouds", "cavern", "hall"];
const MOTES: &[&str] = &["embers", "sparks", "dust", "ash", "snow"];
const HALOS: &[&str] = &["ring", "double", "rays"];
const GRADES: &[&str] = &["warm", "cold", "gold", "noir", "teal"];

fn one_of(what: &str, said: &str, there: &[&str]) -> Res<()> {
    if there.contains(&said) {
        return Ok(());
    }
    Err(match crate::starlib::nearest(said, there) {
        Some(n) => format!("no {what} named {said:?}; did you mean {n:?}?"),
        None => format!("no {what} named {said:?}; there are {}", there.join(", ")),
    })
}

/// All that a mood is made of: options of `render()` like any other, and what is said of them goes over it.
pub fn bundle(name: &str) -> Res<Map<String, Value>> {
    one_of("mood", name, MOODS)?;
    let v = match name {
        // White and gold against a warm glow, a thin ring of light, embers, and dark at the sides.
        "saint" => json!({"light": "hero", "haze": {"much": 0.16, "color": "#ffdcb4", "uneven": 1}, "exposure": -0.35, "motes": "embers", "halo": true, "background": "cavern", "bloom": 0.55, "vignette": 0.45, "tone": "agx", "grade": "gold", "camera": {"turn": 0, "tilt": 2, "lens": 70, "fill": 0.8}}),
        "hero" => json!({"light": "hero", "haze": {"much": 0.12, "uneven": 0.8}, "exposure": -0.35, "motes": "dust", "background": "clouds", "bloom": 0.35, "vignette": 0.35, "tone": "agx", "grade": "warm", "camera": {"turn": 24, "tilt": 0, "lens": 60, "fill": 0.84}}),
        "forge" => json!({"light": "forge", "haze": {"much": 0.14, "color": "#ffc8a0", "uneven": 0.8}, "exposure": -0.4, "motes": "sparks", "background": {"mood": "cavern", "color": "#ff7a2c", "power": 0.7}, "bloom": 0.5, "vignette": 0.45, "tone": "agx", "grade": "warm"}),
        "moonlit" => json!({"light": "moon", "haze": {"much": 0.14, "color": "#cfe0ff", "uneven": 0.8}, "fog": {"much": 0.35, "color": "#cfe0ff"}, "exposure": -0.5, "motes": "dust", "background": {"mood": "clouds", "color": "#6f8fce", "dark": "#05070d", "power": 0.35}, "bloom": 0.3, "vignette": 0.4, "tone": "agx", "grade": "cold"}),
        "crypt" => json!({"light": "crypt", "haze": {"much": 0.16, "color": "#dfe8d8", "uneven": 0.9}, "fog": 0.3, "exposure": -0.4, "motes": "dust", "background": {"mood": "hall", "color": "#8fa694", "dark": "#050706", "power": 0.35}, "bloom": 0.25, "vignette": 0.5, "tone": "agx", "grade": "teal"}),
        _ => json!({"light": "hero", "haze": {"much": 0.22, "color": "#e8d2bc", "uneven": 1.1}, "exposure": -0.4, "motes": ["embers", "ash"], "background": {"mood": "clouds", "color": "#e07a3c", "power": 0.8}, "bloom": 0.35, "vignette": 0.45, "tone": "agx", "grade": "teal"}),
    };
    let Value::Object(m) = v else { unreachable!("written as an object above") };
    Ok(m)
}

/// A place in the picture: `[x, y, z]`, or a name as `draw::find` knows them.
pub fn spot(v: &Value, what: &str) -> Res<Spot> {
    if let Some((n, off)) = v.as_str().and_then(|s| s.split_once('^')) {
        return crate::rig::upright(off).map(|off| Spot::Of(n.into(), off)).ok_or_else(|| format!("{what} is {v}: after ^ go three numbers, metres in the world's axes, such as \"hand_r^0,0,.15\""));
    }
    v.as_str().map(|s| Spot::Of(s.into(), [0.; 3])).or_else(|| nums::<3>(v).filter(|p| p.iter().all(|x| x.is_finite())).map(Spot::At)).ok_or_else(|| format!("{what} is a place [x, y, z], or the name of a thing, a material or a bone in the picture, not {v}"))
}

/// The colour of air by day: what a long way through it throws on.
const BLUE: V3 = [0.28, 0.48, 0.92];

fn haze(v: &Value, what: &str, low: bool) -> Res<Option<HazeAsk>> {
    let or = HazeAsk { much: if low { 0.6 } else { 0.3 }, color: [0.97, 0.97, 0.98], far: None, ahead: if low { 0.35 } else { 0.55 }, low: None, uneven: if low { 0.9 } else { 0.35 }, billows: None, reach: None };
    if v.is_boolean() || v.is_number() {
        let much = v.as_f64().map_or(if v == &json!(true) { or.much } else { 0. }, |x| x as f32);
        if !(0. ..=1.).contains(&much) {
            return Err(format!("{what} goes from 0 to 1, how much of what is behind it hides, is {much}"));
        }
        return Ok((much > 0.).then_some(HazeAsk { much, ..or }));
    }
    let o = Opts::of(v, what, &["much", "color", "far", "ahead", "low", "uneven", "billows", "reach"])?;
    let far = match o.get("far") {
        Some(Value::Bool(b)) => b.then_some(BLUE),
        _ => o.color("far")?.map(|c| c.map(|x| x.min(1.))),
    };
    Ok(Some(HazeAsk {
        much: o.part("much", or.much, 0., 1.)?, color: o.color("color")?.map_or(or.color, |c| c.map(|x| x.min(1.))), far, ahead: o.part("ahead", or.ahead, 0., 0.9)?, low: o.get("low").map(|_| o.part("low", 1., 1e-4, 1e5)).transpose()?,
        uneven: o.part("uneven", or.uneven, 0., 1.5)?, billows: o.get("billows").map(|_| o.part("billows", 1., 1e-4, 1e5)).transpose()?, reach: o.get("reach").map(|_| o.part("reach", 1., 1e-4, 1e6)).transpose()?,
    }).filter(|h| h.much > 0.))
}

fn smoke(v: &Value, i: usize) -> Res<SmokeAsk> {
    let what = format!("smoke[{i}]");
    let plain = |from: Spot| SmokeAsk { from, kind: "incense".into(), size: None, much: 1., color: None, fire: None, glow: 1., wind: [0.; 2], time: None, seed: 1 + i as u32, solid: true, round: None, pace: 1., comes: 0. };
    if v.is_string() || v.is_array() {
        return Ok(plain(spot(v, &what)?));
    }
    let o = Opts::of(v, &what, &["from", "off", "kind", "size", "much", "color", "fire", "glow", "wind", "time", "seed", "solid"])?;
    let from = o.get("from").ok_or_else(|| format!("{what} needs `from`: a place, or the name of a thing, a material or a bone"))?;
    let mut from = spot(from, &format!("{what} `from`"))?;
    if let Some(off) = o.v3("off")? {
        from = match from { Spot::At(p) => Spot::At(add(p, off)), Spot::Of(n, _) => Spot::Of(n, off) };
    }
    let kind = o.text("kind")?.unwrap_or("incense").to_string();
    one_of("smoke", &kind, crate::fluid::plume::KINDS)?;
    let fire = match o.get("fire") {
        None => None,
        Some(Value::Array(a)) if a.len() == 2 && !a[0].is_number() => Some([color(&a[0], "smoke `fire`")?, color(&a[1], "smoke `fire`")?]),
        Some(c) => { let c = color(c, "smoke `fire` (one colour, or [hot, cool])")?; Some([c, c.map(|x| x * x * 0.6)]) }
    };
    let wind = match o.get("wind") {
        None => [0.; 2],
        Some(w) => w.as_f64().map(|x| [x as f32, 0.]).or_else(|| nums::<2>(w)).filter(|w| w.iter().all(|x| x.abs() <= 1.)).ok_or_else(|| format!("{what} `wind` is how hard it blows along X, or [x, y], each from -1 to 1, not {w}"))?,
    };
    Ok(SmokeAsk {
        kind, size: o.get("size").map(|_| o.part("size", 1., 1e-4, 1e5)).transpose()?, much: o.part("much", 1., 0.01, 50.)?, color: o.color("color")?.map(|c| c.map(|x| x.min(1.))), fire, glow: o.part("glow", 1., 0., 100.)?, wind,
        time: o.get("time").map(|_| o.part("time", 0., 0., 60.)).transpose()?, seed: o.part("seed", 1. + i as f32, 0., 1e6)? as u32, solid: o.flag("solid", true)?, ..plain(from)
    })
}

fn motes(v: &Value, i: usize) -> Res<MotesAsk> {
    let own;
    let v = match v { Value::String(s) => { own = json!({"kind": s}); &own } Value::Bool(true) => { own = json!({}); &own } v => v };
    let o = Opts::of(v, "motes", &["kind", "many", "size", "color", "glow", "blur", "seed"])?;
    let kind = o.text("kind")?.unwrap_or("embers").to_string();
    one_of("motes", &kind, MOTES)?;
    let many = match kind.as_str() { "embers" => 110., "sparks" => 90., "dust" => 150., "ash" => 120., _ => 420. };
    Ok(MotesAsk { many: o.part("many", many, 0., 20000.)? as u32, size: o.part("size", 1., 0.01, 100.)?, color: o.color("color")?, glow: o.part("glow", 1., 0., 100.)?, blur: o.part("blur", 1., 0., 20.)?, seed: o.part("seed", 1. + i as f32, 0., 1e6)? as u32, kind, fires: Vec::new() })
}

fn all<T>(v: Option<&Value>, each: impl Fn(&Value, usize) -> Res<T>) -> Res<Vec<T>> {
    match v {
        None | Some(Value::Bool(false)) => Ok(Vec::new()),
        // A list of three numbers is a place and not three of them.
        Some(Value::Array(a)) if a.is_empty() || a.iter().any(|x| !x.is_number()) => a.iter().enumerate().map(|(i, v)| each(v, i)).collect(),
        Some(v) => Ok(vec![each(v, 0)?]),
    }
}

pub fn behind(v: &Value) -> Res<Option<Behind>> {
    let named;
    let v = match v.as_str() {
        Some(s) if BEHINDS.contains(&s) => { named = json!({"mood": s}); &named }
        _ if v.is_object() => v,
        _ => return Ok(None),
    };
    let o = Opts::of(v, "background", &["mood", "color", "dark", "power", "at", "seed"])?;
    let mood = o.text("mood")?.unwrap_or("glow").to_string();
    one_of("background", &mood, BEHINDS)?;
    Ok(Some(Behind {
        mood, color: o.color("color")?.unwrap_or([1., 0.62, 0.33]), dark: o.color("dark")?.unwrap_or([0.012, 0.009, 0.008]), power: o.part("power", 1., 0., 100.)?, seed: o.part("seed", 1., 0., 1e6)? as u32,
        at: o.get("at").map(|v| nums::<2>(v).ok_or_else(|| format!("background `at` is where it is brightest, [across, down] from 0 to 1, not {v}"))).transpose()?,
    }))
}

fn grade(v: &Value) -> Res<Grade> {
    let plain = Grade { warm: 0., contrast: 0., colour: 1., shadows: [1.; 3], lights: [1.; 3], local: 0. };
    if let Some(s) = v.as_str() {
        one_of("grade", s, GRADES)?;
        return Ok(match s {
            "warm" => Grade { warm: 0.25, contrast: 0.12, colour: 1.05, ..plain },
            "cold" => Grade { warm: -0.3, contrast: 0.12, colour: 0.92, ..plain },
            // Lights go to gold, shadows to a brown black.
            "gold" => Grade { warm: 0.18, contrast: 0.2, colour: 1.06, shadows: [1.06, 0.98, 0.9], lights: [1.04, 1., 0.9], ..plain },
            "noir" => Grade { contrast: 0.35, colour: 0.08, ..plain },
            _ => Grade { warm: 0.05, contrast: 0.18, colour: 1., shadows: [0.88, 1.03, 1.12], lights: [1.06, 1., 0.92], ..plain },
        });
    }
    let o = Opts::of(v, "grade", &["warm", "contrast", "colour", "color", "shadows", "lights", "local"])?;
    Ok(Grade { warm: o.part("warm", 0., -1., 1.)?, contrast: o.part("contrast", 0., -1., 1.)?, colour: o.part("colour", o.part("color", 1., 0., 3.)?, 0., 3.)?, shadows: o.color("shadows")?.unwrap_or(plain.shadows), lights: o.color("lights")?.unwrap_or(plain.lights), local: o.part("local", 0., 0., 1.)? })
}

impl Mood {
    pub(crate) fn read(o: &Opts) -> Res<Mood> {
        let halo = match o.get("halo") {
            None | Some(Value::Bool(false)) => None,
            Some(v) => {
                let own;
                let v = match v { Value::Bool(_) => { own = json!({}); &own } Value::String(s) => { own = json!({"style": s}); &own } v => v };
                let h = Opts::of(v, "halo", &["at", "r", "width", "color", "power", "style"])?;
                let style = h.text("style")?.unwrap_or("ring").to_string();
                one_of("halo", &style, HALOS)?;
                Some(HaloAsk { at: h.get("at").map(|v| spot(v, "halo `at`")).transpose()?, r: h.get("r").map(|_| h.part("r", 1., 1e-5, 1e5)).transpose()?, width: h.part("width", 1., 0.05, 20.).map_err(|e| e + ": it is times the usual, 1, not metres")?, color: h.color("color")?.unwrap_or([1., 0.78, 0.42]), power: h.part("power", 1., 0., 1000.)?, style })
            }
        };
        let rays = match o.get("rays") {
            None | Some(Value::Bool(false)) => None,
            Some(v) => {
                let own;
                let v = match v { Value::Bool(_) => { own = json!({}); &own } Value::String(s) => { own = json!({"gobo": s}); &own } v => v };
                let h = Opts::of(v, "rays", &["from", "to", "angle", "gobo", "color", "power"])?;
                Some(RaysAsk { from: h.v3("from")?, to: h.v3("to")?, angle: h.part("angle", 32., 1., 170.)?, gobo: gobo(&h, Gobo::Rays)?, color: h.color("color")?.unwrap_or([1., 0.84, 0.62]), power: h.part("power", 1., 0., 1000.)? })
            }
        };
        let smoke = all(o.get("smoke"), smoke)?;
        if smoke.len() > 8 {
            return Err(format!("smoke is a list of up to 8, not {}", smoke.len()));
        }
        // Beams are seen by what hangs in them.
        let some = json!(0.18);
        Ok(Mood {
            haze: o.get("haze").or(rays.as_ref().map(|_| &some)).map(|v| haze(v, "haze", false)).transpose()?.flatten(), fog: o.get("fog").map(|v| haze(v, "fog", true)).transpose()?.flatten(), smoke, motes: all(o.get("motes"), motes)?, halo, rays,
            behind: o.get("background").map(behind).transpose()?.flatten(), vignette: o.part("vignette", 0., 0., 1.)?, grade: o.get("grade").map(grade).transpose()?,
        })
    }
}

// ------------------------------------------------------------------ the air

/// The haze and the fog of a picture whose subject reaches `r` about `mid` and stands at `ground`.
pub fn thin(m: &Mood, mid: V3, r: f32, ground: f32, eye: &Eye) -> Option<Haze> {
    let back = eye.back;
    let first = m.haze.as_ref().or(m.fog.as_ref())?;
    let reach = m.haze.iter().chain(&m.fog).filter_map(|h| h.reach).fold(f32::NAN, f32::max);
    let reach = if reach.is_finite() { reach } else { r * 4.5 };
    // Most of it is behind the subject, which stands out from it: haze before it only makes it dull.
    let mid = sub(mid, mul(back, reach * 0.36));
    // What is sharp has the haze's own colour; from there on it turns, and has done well before the haze ends.
    let sharp = sub(eye.at, mul(back, eye.focus));
    let turns = (sharp, mul(back, -1.), ((dot(sub(sharp, mid), back) + reach) * 0.6).max(reach * 0.2));
    // As much as is said of what is behind is hidden, right through the middle of it.
    let across = |much: f32| -(1. - much.clamp(0., 0.995)).ln() / (reach * 16. / 15.);
    let layer = |h: &HazeAsk, low: Option<f32>, seed: u32| Layer { thick: across(h.much), color: h.color, far: h.far, low: low.map(|l| [ground, l]), uneven: h.uneven, billows: h.billows.unwrap_or(r * if low.is_some() { 1.1 } else { 1.7 }), seed };
    let mut layers = Vec::new();
    if let Some(h) = &m.haze {
        layers.push(layer(h, h.low, 3));
    }
    if let Some(h) = &m.fog {
        layers.push(layer(h, Some(h.low.unwrap_or(r * 0.22)), 5));
    }
    Some(Haze { mid, reach, ahead: first.ahead, layers, turns })
}

/// How a kind of smoke is in a picture: how high it goes when the subject reaches 1.
fn high(kind: &str) -> f32 {
    match kind { "incense" => 1.15, "smoke" => 1.5, "steam" => 0.6, "chimney" => 2.2, "dust" => 1.2, "fire" => 0.9, "torch" => 0.55, "explosion" | "blast" => 2.2, _ => 1.3 }
}

impl SmokeAsk {
    pub fn plume(&self, fine: f32) -> Plume {
        let p = Plume::named(&self.kind).expect("looked up when it was read");
        let grid = ((p.fine as f32 * fine).round() as usize).clamp(1, p.fine);
        // Fewer places want fewer points.
        let points = (p.points as f32 * if grid < p.fine { (grid as f32 / p.fine as f32).powi(2).max(0.2) } else { 1. }) as usize;
        Plume { wind: [self.wind[0] * 0.35, self.wind[1] * 0.35, 0.], seed: self.seed, fine: grid, points, ..p }
    }

    /// The step of the air this is at, `on` seconds into the picture's clip.
    pub fn step(&self, on: f32) -> usize {
        let (p, u) = (Plume::named(&self.kind).expect("looked up when it was read"), crate::effect::usual(&self.kind));
        // What goes off once is seen a little after; what goes on is seen when it has settled.
        if let Some(round) = self.round {
            return ((on + self.time.unwrap_or(0.)).rem_euclid(round) * 30. * u.pace * self.pace).round().clamp(1., 2400.) as usize;
        }
        let start = if u.looped { p.full as f32 + self.time.unwrap_or(0.) * 30. * u.pace } else { self.time.unwrap_or(0.7) * 30. * u.pace };
        (start + on * 30. * u.pace).round().clamp(1., 2400.) as usize
    }

    /// Which time round it is in, `on` seconds into the clip: each is a smoke of its own.
    pub fn lap(&self, on: f32) -> i32 {
        self.round.map_or(0, |r| ((on + self.time.unwrap_or(0.)) / r).floor() as i32)
    }

    /// How high it goes in metres, from something that reaches `r` from its middle.
    pub fn high(&self, r: f32) -> f32 {
        self.size.unwrap_or(high(&self.kind) * r)
    }

    pub fn puff(&self, cloud: Arc<Cloud>, at: V3, r: f32) -> Puff {
        let u = crate::effect::usual(&self.kind);
        let size = self.high(r);
        let ahead = if matches!(self.kind.as_str(), "incense" | "steam") { 0.5 } else { 0.35 };
        Puff { cloud, at, size, thick: 26. * u.thick * self.much / size, color: self.color.unwrap_or_else(|| u.color.map(|c| c.powf(0.25))), ahead, fire: self.fire.unwrap_or(u.fire), glow: u.glow * 0.8 * self.glow }
    }
}

// ------------------------------------------------------------------ a halo

/// A thin ring of light about `at`, facing `-Y`: its triangles and what they are made of.
pub fn halo(h: &HaloAsk, at: V3, r: f32) -> (Mesh, Material) {
    let (mut points, mut tris): (Vec<V3>, Vec<[u32; 3]>) = (Vec::new(), Vec::new());
    let mut ring = |r: f32, tube: f32| {
        const N: u32 = 128;
        const M: u32 = 8;
        let first = points.len() as u32;
        for i in 0..N {
            let (s, c) = (i as f32 / N as f32 * TAU).sin_cos();
            for j in 0..M {
                let (t, u) = (j as f32 / M as f32 * TAU).sin_cos();
                points.push(add(at, [c * (r + u * tube), t * tube * 0.7, s * (r + u * tube)]));
            }
        }
        for i in 0..N {
            for j in 0..M {
                let q = |i: u32, j: u32| first + (i % N) * M + j % M;
                let (a, b, c, d) = (q(i, j), q(i + 1, j), q(i + 1, j + 1), q(i, j + 1));
                tris.extend([[a, c, b], [a, d, c]]);
            }
        }
    };
    let tube = r * 0.011 * h.width;
    ring(r, tube);
    if h.style != "ring" {
        ring(r * if h.style == "double" { 1.12 } else { 0.9 }, tube * 0.45);
    }
    if h.style == "rays" {
        for i in 0..36 {
            let (s, c) = ((i as f32 + 0.5) / 36. * TAU).sin_cos();
            let long = r * [1.5, 1.22, 1.32][i % 3];
            let (o, x) = ([c, 0., s], [-s, 0., c]);
            let first = points.len() as u32;
            for (q, w) in [(1.05 * r, 0.8), (long, 0.05)] {
                for (a, b) in [(1., 0.), (0., 1.), (-1., 0.), (0., -1.)] {
                    points.push(add(at, add(mul(o, q), add(mul(x, a * tube * w), [0., b * tube * w, 0.]))));
                }
            }
            for j in 0..4u32 {
                let (a, b, c, d) = (first + j, first + (j + 1) % 4, first + 4 + (j + 1) % 4, first + 4 + j);
                tris.extend([[a, b, c], [a, c, d]]);
            }
        }
    }
    let mut mat = Material { name: "Halo".into(), color: [0.; 3], ..Default::default() };
    mat.emit = mul(h.color, 9. * h.power);
    (Mesh::from_triangles(points, &tris), mat)
}

// ------------------------------------------------------------------ what is far behind

/// Noise in the plane that is smooth, from -1 to 1 or so: broad shapes and finer ones on them.
fn rough(s: &Stir, x: f32, y: f32, z: f32) -> f32 {
    let a = s.at([x, y, z]);
    let b = s.at([x * 2.1 + a[1] * 0.4, y * 2.1 + a[2] * 0.4, z + 3.7]);
    let c = s.at([x * 4.6 + b[1] * 0.3, y * 4.6 + b[2] * 0.3, z + 9.1]);
    a[0] * 0.55 + b[0] * 0.3 + c[0] * 0.15
}

fn ease(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

impl Behind {
    /// Its light at a place of the picture; `x` goes from -1 to 1 by the longer side, `y` up.
    fn at(&self, s: &Stir, q: [f32; 2], mid: [f32; 2]) -> V3 {
        let (dx, dy) = (q[0] - mid[0], q[1] - mid[1]);
        let far = dx.hypot(dy * 0.85);
        let glow = (-far * far * 3.2).exp() * 0.75 + (-far * 2.2).exp() * 0.35;
        let mix = |t: f32| -> V3 { std::array::from_fn(|k| self.dark[k] + self.color[k] * self.power * t) };
        let k = self.seed as f32 * 1.7;
        match self.mood.as_str() {
            "glow" => mix(glow),
            "clouds" => {
                let n = rough(s, q[0] * 2.2 + k, q[1] * 2.8, 0.5) + 0.35 * rough(s, q[0] * 6. + k, q[1] * 7., 4.5);
                mix(glow * (0.55 + 0.75 * n).clamp(0.05, 2.2) + 0.03 * (0.5 + n).max(0.))
            }
            "hall" => {
                // Arches one behind another, each paler with what hangs in the air between.
                let mut c = mix(glow * 1.1);
                for (i, wide) in [0.34f32, 0.55, 0.9].iter().enumerate() {
                    let (y0, w) = (mid[1] - 0.1 + wide * 0.55, wide * 0.5);
                    let x = dx.abs();
                    let open = if q[1] < y0 { ease(w * 1.03, w, x) } else { ease(w * 1.03, w, x.hypot((q[1] - y0) * 0.72)) };
                    let t = [0.34, 0.16, 0.05][i] * (0.35 + 0.65 * (-far * 1.4).exp());
                    // The edge of each pillar catches a little.
                    let rim = ease(w * 1.12, w * 1.03, x) * 0.35 * [0.8, 0.6, 0.4][i];
                    let stone = 1. + 0.35 * rough(s, q[0] * 9. + k, q[1] * 9., 2. + i as f32);
                    let wall = mix(glow * t * stone + rim * glow * stone);
                    c = std::array::from_fn(|k| c[k] * open + wall[k] * (1. - open));
                }
                c
            }
            _ => {
                // Rock on both sides, layer before layer, and light in the gap between.
                let n = rough(s, q[0] * 2. + k, q[1] * 2.4, 0.5);
                let mut c = mix(glow * (0.8 + 0.5 * n).max(0.1));
                for i in 0..3 {
                    let z = 5. + i as f32 * 3.1;
                    let edge = [0.42, 0.62, 0.86][i] + 0.30 * rough(s, k + z, q[1] * 1.3 + z, z) + 0.07 * rough(s, q[0].signum() * 3. + k, q[1] * 6., z + 1.);
                    let roof = [0.62, 0.8, 1.02][i] + 0.22 * rough(s, q[0] * 1.6 + k, z, z + 2.);
                    let soft = [0.10, 0.06, 0.04][i];
                    let in_ = (1. - ease(edge - soft, edge + soft, dx.abs())) * (1. - ease(roof - soft, roof + soft, q[1] - mid[1] + 0.12 * dx.abs()));
                    let face = (0.6 + 0.9 * rough(s, q[0] * 5. + k, q[1] * 3.2, z)).clamp(0.1, 1.6);
                    let t = [0.15, 0.055, 0.014][i] * face * (0.25 + (-far * 1.1).exp());
                    let wall = mix(t);
                    c = std::array::from_fn(|k| c[k] * in_ + wall[k] * (1. - in_));
                }
                c
            }
        }
    }

    /// Laid under all that is clear. `on` is where the subject's head is in the picture, 0 to 1 across and down.
    /// `part` of a picture of `whole` pixels is what is drawn.
    pub fn under(&self, f: &mut Film, on: [f32; 2], whole: [f32; 2], part: [f32; 4]) {
        let w = f.size[0];
        let long = whole[0].max(whole[1]) / 2.;
        let s = Stir::new(self.seed ^ 0x6265_6869);
        let from = [part[0] * whole[0], part[1] * whole[1]];
        let put = |x: f32, y: f32| [(x - whole[0] / 2.) / long, (whole[1] / 2. - y) / long];
        let at = self.at.unwrap_or(on);
        let mid = put(at[0] * whole[0], at[1] * whole[1]);
        let Film { light, clear, .. } = f;
        light.par_iter_mut().zip(clear.par_iter_mut()).enumerate().for_each(|(i, (l, c))| {
            let much = c.clamp(0., 1.);
            if much > 0. {
                let b = self.at(&s, put((i % w) as f32 + 0.5 + from[0], (i / w) as f32 + 0.5 + from[1]), mid);
                (0..3).for_each(|k| l[k] += b[k].max(0.) * much);
            }
            *c = 0.;
        });
    }
}

// ------------------------------------------------------------------ motes

/// A mote as it is asked about: where it is and how far off, from where and which way it is looked for, which one of them
/// it is, the way on to the eye, and whether light falls on it.
#[derive(Debug, Clone, Copy)]
pub struct Hangs {
    pub at: V3,
    pub far: f32,
    pub from: V3,
    pub way: V3,
    pub to: V3,
    pub which: u32,
    pub seed: u32,
    pub lit: bool,
}

/// One that the eye sees: how much the air lets through of its light, and what light falls on it.
#[derive(Debug, Clone, Copy)]
pub struct Mote {
    pub lets: f32,
    pub light: V3,
}

impl Scene {
    pub fn mote(&self, m: &Hangs) -> Option<Mote> {
        let mut s = super::sample::Sampler::new(m.which, 77, m.seed, 0);
        if self.front_of_all(m.from, m.way, &mut s).is_some_and(|t| t < m.far) {
            return None;
        }
        let lets = self.air.as_ref().map_or(1., |a| a.lets(m.from, m.way, m.far));
        Some(Mote { lets, light: if m.lit { self.floating(m.at, Some((m.to, 0.72)), hash(m.which ^ m.seed), 6) } else { [0.; 3] } })
    }
}

impl MotesAsk {
    /// What [`MotesAsk::over`] will ask, one after another.
    pub fn asks(&self, size: [usize; 2], eye: &Eye, part: [f32; 4], r: f32, t: f32, open: f32) -> Vec<Hangs> {
        let all = std::sync::Mutex::new(Vec::new());
        let mut none = Film::default();
        none.size = size;
        self.over(&mut none, &|m| { all.lock().unwrap_or_else(|e| e.into_inner()).push(*m); None }, eye, part, r, t, open);
        let mut all = all.into_inner().unwrap_or_else(|e| e.into_inner());
        all.sort_unstable_by_key(|m| m.which);
        all
    }

    /// Drawn over the finished light: each where it is in the air, hidden by what is before it, soft
    /// where the lens would have it so. `t` is seconds into the clip.
    /// `eye` sees all of the picture, `part` of which is drawn; `sees` tells of each what light it hangs in;
    /// `open` is how many seconds the lens is.
    #[allow(clippy::too_many_arguments)]
    pub fn over(&self, f: &mut Film, sees: &(dyn Fn(&Hangs) -> Option<Mote> + Sync), eye: &Eye, part: [f32; 4], r: f32, t: f32, open: f32) {
        // Where the eye is as the lens opens and as it shuts.
        let ends = eye.goes.as_ref().filter(|_| open > 0.).map(|g| [eye.gone(g, -0.5), eye.gone(g, 0.5)]);
        let [w, h] = f.size;
        let whole = [w as f32 / (part[2] - part[0]), h as f32 / (part[3] - part[1])];
        let corner = [part[0] * whole[0], part[1] * whole[1]];
        let kind = self.kind.as_str();
        let stir = Stir::new(self.seed ^ 0x6d6f_7465);
        let gives = matches!(kind, "embers" | "sparks");
        // They are as large as suits what is looked at, not the cliffs behind her.
        let depth = eye.focus;
        let mid = sub(eye.at, mul(eye.back, depth));
        let r = r.min(eye.half[0].max(eye.half[1]) * if eye.flat { 1. } else { depth });
        // How wide a pixel is at the subject.
        let pixel = 2. * eye.half[0] * if eye.flat { 1. } else { depth } / whole[0];
        struct Dot { at: [f32; 2], way: [f32; 2], long: f32, r: f32, light: V3 }
        let fires: &[(V3, f32)] = if gives { &self.fires } else { &[] };
        // From a fire come few of them, and each goes out on its way.
        let many = if fires.is_empty() { self.many } else { (self.many as f32 * 0.36).ceil() as u32 };
        let dots: Vec<Dot> = (0..many).into_par_iter().filter_map(|i| {
            let u = |k: u32| hash(i ^ hash(self.seed ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32;
            // Evenly over the picture and through the air round the subject, not evenly in the world: near ones are few.
            let z = depth + r * (u(3) * 3.2 - if eye.flat { 1.6 } else { 1.9 });
            if z <= r * 0.08 {
                return None;
            }
            let k = if eye.flat { 1. } else { z };
            let mut p = add(add(eye.at, mul(eye.back, -z)), add(mul(eye.right, (u(1) * 2.2 - 1.1) * eye.half[0] * k), mul(eye.up, (u(2) * 2.2 - 1.1) * eye.half[1] * k)));
            let life = u(9);
            let (up, sway) = match kind { "embers" => (0.22, 0.16), "sparks" => (0.9, 0.35), "snow" => (-0.35, 0.10), "ash" => (-0.10, 0.12), _ => (0.02, 0.05) };
            let q = mul(sub(p, mid), 1.6 / r);
            let g = stir.at([q[0] + 40., q[1] + 40., q[2] + 40. - t * 0.3]);
            let v = [g[0] * sway * r, g[1] * sway * r, (up * (0.6 + 0.8 * u(4)) + g[2] * sway * 0.6) * r];
            if t > 0. {
                // It goes round: past the top it comes in again below.
                let far = 2.2 * eye.half[1] * k;
                let gone = dot(mul(v, t), eye.up);
                p = add(p, mul(v, t));
                let y = dot(sub(p, eye.at), eye.up) + far / 2.;
                p = add(p, mul(eye.up, -(y / far).floor() * far * (gone != 0.) as u32 as f32));
            }
            let (mut p, mut v, mut life, mut z) = (p, v, life, z);
            if !fires.is_empty() {
                let (foot, tall) = fires[i as usize % fires.len()];
                // Born in the flame, carried up fast by what is hot and slower as that spreads, drawn hither and thither as it goes.
                let lasts = 1.3 + 2.2 * u(11);
                let round = t / lasts + u(9);
                let own = |k: u32| hash(i ^ hash(self.seed ^ k.wrapping_mul(0x9e37_79b9) ^ (round.floor() as i32 as u32).wrapping_mul(0x85eb_ca6b))) as f32 / u32::MAX as f32;
                life = round - round.floor();
                let turn = own(12) * TAU;
                let most = tall * (0.9 + 2.1 * own(13) * own(13));
                let on = |x: f32| {
                    let up = most * (1. - (1. - x).powf(1.7));
                    let wide = tall * (0.06 + 0.10 * own(14) + 0.42 * own(15) * x.powf(1.3));
                    let curl = tall * 0.15 * x;
                    add(foot, [wide * turn.cos() + curl * (x * 9. + own(16) * TAU).sin(), wide * turn.sin() + curl * (x * 7.4 + own(17) * TAU).cos(), tall * 0.25 + up])
                };
                (p, v) = (on(life), mul(sub(on((life + 0.01).min(1.)), on((life - 0.01).max(0.))), 50. / lasts));
                z = -dot(sub(p, eye.at), eye.back);
                if z <= r * 0.05 { return None }
                if !eye.flat { life = life.powf(1.4) }
            }
            let to = sub(p, eye.at);
            let (o, d, far) = if eye.flat { (add(p, mul(eye.back, z)), mul(eye.back, -1.), z) } else { (eye.at, unit(to), len(to)) };
            let Mote { lets, light: l } = sees(&Hangs { at: p, far, from: o, way: d, to: unit(sub(eye.at, p)), which: i, seed: self.seed, lit: !gives })?;
            let grow = u(5) * u(5);
            let size = self.size * r * match kind { "embers" => 0.0016 + 0.0050 * grow, "sparks" => 0.0014 + 0.0022 * grow, "dust" => 0.0010 + 0.0020 * grow, "ash" => 0.0022 + 0.0060 * grow, _ => 0.0030 + 0.0050 * grow };
            let size = if fires.is_empty() { size } else { fires[i as usize % fires.len()].1 * (0.0022 + 0.0034 * grow) * self.size * (1. - 0.6 * life) };
            let near = depth / z.max(1e-6);
            let near = if eye.flat { 1. } else { near };
            let own = (size / pixel * near).max(0.35);
            // As a lens open wide has it: soft by how far it is from where the picture is sharp.
            let blur = self.blur * (z - depth).abs() / z * 0.0085 * whole[0].max(whole[1]) * if eye.flat { 0.4 } else { 1. };
            let wide = own.hypot(blur);
            let light = if gives {
                let hot = 0.35 + 0.65 * (1. - life) * (0.7 + 0.3 * (t * 9. * (1. + u(6)) + u(7) * TAU).sin());
                let c = self.color.unwrap_or(if kind == "sparks" { [1., 0.66, 0.3] } else { [1., 0.30 + 0.16 * hot, 0.05 + 0.07 * hot] });
                mul(c, hot * self.glow * if kind == "sparks" { 14. } else { 7. })
            } else {
                // Lit as it hangs: brightest against the light.
                let c = self.color.unwrap_or(match kind { "ash" => [0.42, 0.40, 0.38], _ => [1., 0.98, 0.95] });
                std::array::from_fn(|k| (l[k] * 9. + if kind == "snow" { 0.16 } else { 0.02 }) * c[k] * self.glow)
            };
            // As much light over more pixels; what is very soft is let shine a little more than it would.
            let part = (own * own / (wide * wide)).powf(0.8);
            let way = [dot(v, eye.right), -dot(v, eye.up)];
            let speed = way[0].hypot(way[1]).max(1e-9);
            let long = match kind { "sparks" => speed / pixel * near * 0.045, "embers" => speed / pixel * near * 0.010, _ => 0. };
            // Out of focus it is a disc, however it moves.
            let long = if blur > own { 0. } else { long };
            let q = eye.see(p);
            let (mut way, mut long, mut light): ([f32; 2], f32, V3) = (way.map(|x| x / speed), long, mul(light, part * lets));
            if open > 0. {
                // While the lens is open it goes on, and what looks at it does: a streak with as much light in it.
                let half = mul(v, open / 2.);
                let [a, b] = match &ends { Some([a, b]) => [a.see(sub(p, half)), b.see(add(p, half))], None => [eye.see(sub(p, half)), eye.see(add(p, half))] };
                let gone = [(b[0] - a[0]) * whole[0] / 2., (b[1] - a[1]) * whole[1] / 2.];
                let far = gone[0].hypot(gone[1]);
                if far > 0.1 && far.is_finite() {
                    light = mul(light, (wide + long) / (wide + long + far * 1.13));
                    let on = if way[0] * gone[0] + way[1] * gone[1] >= 0. { 1. } else { -1. };
                    let both = [way[0] * long + gone[0] * on, way[1] * long + gone[1] * on];
                    long = both[0].hypot(both[1]).max(1e-6);
                    way = both.map(|x| x / long);
                }
            }
            Some(Dot { at: [q[0] * whole[0] - corner[0], q[1] * whole[1] - corner[1]], way, long, r: wide, light })
        }).collect();
        for m in &dots {
            // Its tail grows faint by as much as it is one: a disc that hardly moves has no line across it.
            let tail = 0.75 * (m.long / (m.long + m.r)).powi(2);
            let reach = m.r * 2.2 + m.long + 1.;
            let [x0, x1] = [m.at[0] - reach, m.at[0] + reach].map(|x| x.clamp(0., w as f32) as usize);
            let [y0, y1] = [m.at[1] - reach, m.at[1] + reach].map(|y| y.clamp(0., h as f32) as usize);
            for y in y0..y1 {
                for x in x0..x1 {
                    let d = [x as f32 + 0.5 - m.at[0], y as f32 + 0.5 - m.at[1]];
                    let along = d[0] * m.way[0] + d[1] * m.way[1];
                    let on = along.clamp(-m.long, m.long);
                    let q = (d[0] - m.way[0] * on).hypot(d[1] - m.way[1] * on) / m.r;
                    // A disc with a soft edge, as an open lens draws it; a point is a bell.
                    let k = if m.r > 3. { ease(1.15, 0.85, q) * (0.75 + 0.35 * q * q) } else { (-q * q * 1.3).exp() };
                    let k = k * if m.long > 0. { 1. - tail * (on / m.long.max(1e-6)).abs() } else { 1. };
                    if k > 1e-3 {
                        let l = &mut f.light[y * w + x];
                        (0..3).for_each(|c| l[c] += m.light[c] * k);
                    }
                }
            }
        }
    }
}

// ------------------------------------------------------------------ the last touch

/// Colour turned and the corners darkened, on the picture as a screen shows it.
pub fn finish(p: &mut Print, grade: Option<&Grade>, vignette: f32, whole: [f32; 2], part: [f32; 4]) {
    let w = p.size[0];
    let half = whole[0].hypot(whole[1]) / 2.;
    let mid = [(0.5 - part[0]) * whole[0], (0.5 - part[1]) * whole[1]];
    p.px.par_iter_mut().enumerate().for_each(|(i, q)| {
        let a = q[3];
        if a <= 0. {
            return;
        }
        let mut c: V3 = std::array::from_fn(|k| (q[k] / a).max(0.));
        if let Some(g) = grade {
            let warm: V3 = [1. + 0.22 * g.warm, 1. + 0.02 * g.warm, 1. - 0.28 * g.warm];
            let l = c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722;
            let t = ease(0.02, 0.5, l);
            c = std::array::from_fn(|k| (l + (c[k] - l) * g.colour).max(0.) * warm[k] * (g.shadows[k] + (g.lights[k] - g.shadows[k]) * t));
            // More of it about the grey in the middle: a curve that keeps black and white where they are.
            if g.contrast != 0. {
                let l = (c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722).max(1e-6);
                let s = super::material::to_srgb(l.min(1.));
                let new = s + g.contrast * (s * s * (3. - 2. * s) - s);
                let k = super::material::to_linear(new.clamp(0., 1.)) / super::material::to_linear(s).max(1e-6);
                c = c.map(|x| x * k);
            }
        }
        if vignette > 0. {
            let d = ((i % w) as f32 + 0.5 - mid[0]).hypot((i / w) as f32 + 0.5 - mid[1]) / half;
            c = mul(c, 1. - vignette * ease(0.35, 1.05, d) * 0.92);
        }
        *q = [c[0].min(1.) * a, c[1].min(1.) * a, c[2].min(1.) * a, a];
    });
}

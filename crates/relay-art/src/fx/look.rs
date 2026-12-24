//! An effect by itself, quickly: `art_view` and `art_film` of its name (docs/ART.md, "Effects"), and what it will cost
//! a game to draw. The pictures are a render's, small: what is judged here is what a render shows.

use super::ask::{FxAsk, Kind};
use super::flying;
use crate::service::{fail, Service};
use serde_json::{json, Map, Value};
use std::path::Path;

/// More layers over each other than this, where it is thickest, is slow when it fills the screen.
const LAYERS: f32 = 6.;
/// More particles at once than this are slow whatever their size.
const MANY: f32 = 5000.;
/// As many flakes as the import makes of one effect (`art_fx.py`).
const FLAKES: f32 = 5000.;

/// What a game draws of it: how many particles there are at once, and how many times over a pixel of it is drawn on
/// the whole. By how many of each sort the import makes (`art_fx.py`), and how large.
pub fn cost(a: &FxAsk) -> (f32, f32) {
    let slow = a.speed.max(0.05);
    let (many, layers) = match a.kind {
        // Its ball is on a card 4.4 of its half width a side, whose tongues a pixel looks for in 14 steps: as dear as two
        // cards more. Wisps lie over that.
        Kind::Orb => (1. + 7.8 * a.wisps / slow + 190. * a.sparks / slow, 3. + 1.1 * a.wisps / slow),
        Kind::Beam => (20. + (90. * a.sparks) / slow + 48. * a.strike as u32 as f32, 1.2),
        Kind::Stream => (35. + (170. * a.sparks) / slow + 20. * a.strike as u32 as f32, 1.2),
        Kind::Lightning => (4. + 0.45 * a.rate * slow + 40. * a.strike as u32 as f32, 1. + 0.45 * a.rate * slow),
        Kind::Ring => (50. + 100. * a.sparks, 1.6),
        Kind::Shield => (2. + 62. * a.sparks, 1.),
        Kind::Trail => (120. * a.seconds, 1.),
        // Over a body and as far round it as they rise: 1.6 square metres or so.
        Kind::Aura => (36. * a.wisps / slow + 130. * a.sparks / slow, 1. + 36. * a.wisps / slow * 10.9 * a.size * a.size / 1.6),
        Kind::Flame => {
            let torn = a.like.churn > 0.;
            let puffs = if a.smoke > 0. { if torn { 13.5 } else { 24. } } else { 0. };
            (2. + puffs + 56. * a.like.embers * a.sparks / slow, if a.smoke > 0. { if torn { 5.4 } else { 4. } } else { 1. })
        }
        Kind::Splash => (4. + 77. * a.sparks, 1.8),
        // Its cloud on one card; the arms of its pieces and its dust lie over that.
        Kind::Explosion => (2. + 190. * a.sparks + 195. * a.many + 130. * a.dust, 1.4 + 1.2 * a.many + 1.5 * a.dust),
        Kind::Water => (66. + 35. * a.sparks / slow, 1.1),
        k if k.flies() => (flying::told(a)["many"].as_f64().unwrap_or(0.) as f32 * 4., 1.),
        _ => (1., 1.),
    };
    (many.round(), layers)
}

/// What is to be said of it before it goes to a game.
pub fn findings(a: &FxAsk) -> Vec<Value> {
    let (many, layers) = cost(a);
    let mut out = Vec::new();
    let mut say = |check: &str, message: String, fix: &str| out.push(json!({"check": check, "severity": "warning", "message": message, "fix": fix}));
    if a.kind.flies() && many > FLAKES {
        say("fx_many", format!("{many} of them round the camera in a game; the import makes {FLAKES}"), "a smaller many, or two effects with other sizes");
    } else if many > MANY {
        say("fx_many", format!("{many} particles at once in a game"), "a smaller sparks");
    }
    if layers > LAYERS {
        say("fx_overdraw", format!("a pixel of it is drawn {layers:.0} times over in a game: slow where it fills the screen"), if a.kind == Kind::Lightning { "a smaller rate" } else { "a smaller wisps, or a higher speed, which has each gone sooner" });
    }
    out
}

/// What is said of an effect in short: what it costs, and what is wrong.
pub fn said(a: &FxAsk) -> Value {
    let (many, layers) = cost(a);
    let mut v = json!({"loop_s": a.round, "in_a_game": {"particles": many, "times_over": (layers * 10.).round() / 10.}});
    let found = findings(a);
    if !found.is_empty() { v["findings"] = json!(found) }
    v
}

impl Service {
    /// The effect of a recipe that a call names, if it is one.
    pub(crate) fn effect_named(&self, root: &Path, rel: &str, name: Option<&str>) -> Result<Option<FxAsk>, Value> {
        if !rel.ends_with(".star") { return Ok(None) }
        let (_, text) = Self::read_recipe(root, rel)?;
        // What is wrong with the recipe is said by the call itself.
        let Ok(r) = self.engine.recipe(rel, &text) else { return Ok(None) };
        let e = match name {
            Some(n) => r.effects.iter().find(|e| e.name == n),
            None if r.figures.is_empty() && r.effects.len() == 1 => r.effects.first(),
            None => None,
        };
        e.map(|e| FxAsk::read(&Value::Object(e.ask.clone()), &e.name).map_err(fail)).transpose()
    }

    /// Moments of its loop, or a film of one.
    pub(crate) fn effect_look(&self, root: &Path, rel: &str, a: &FxAsk, req: &Value, film: bool) -> Result<Value, Value> {
        let mut v = Map::new();
        let size = req.get("size").and_then(Value::as_u64);
        v.insert("path".into(), json!(rel));
        v.insert("name".into(), json!(format!("{}.look", a.name)));
        v.insert("of".into(), json!([a.name]));
        // What is light is seen in the dark; what is a thing, in light.
        let lit = a.kind.flies() || a.kind.solid();
        v.insert("light".into(), json!(if lit { "studio" } else { "none" }));
        v.insert("background".into(), json!(if lit { "#242a33" } else { "#0a0a0d" }));
        let camera: Map<String, Value> = ["turn", "tilt"].iter().filter_map(|k| Some((k.to_string(), req.get(*k).filter(|x| x.is_number())?.clone()))).collect();
        if !camera.is_empty() { v.insert("camera".into(), Value::Object(camera)); }
        if film && req.get("video") == Some(&json!(true)) {
            v.insert("video".into(), json!(true));
            v.insert("size".into(), json!(size.unwrap_or(384).clamp(64, 1024)));
            v.insert("samples".into(), json!(if lit { 24 } else { 6 }));
        } else {
            let n = if film { req.get("frames").and_then(Value::as_u64).unwrap_or(8).clamp(2, 32) } else { 4 };
            let cell = if film { size.unwrap_or(260).clamp(64, 1024) } else { size.unwrap_or(768).clamp(128, 2048) / 2 };
            v.insert("sheet".into(), json!({"frames": n, "cols": if film { n.min(4) } else { 2 }}));
            v.insert("size".into(), json!(cell));
            v.insert("samples".into(), json!(if lit { 32 } else { 6 }));
        }
        if let Some(o) = req.get("out").filter(|_| film) { v.insert("out".into(), o.clone()); }
        if let Some(f) = req.get("fresh") { v.insert("fresh".into(), f.clone()); }
        let mut out = self.op_render(root, &Value::Object(v))?;
        for (k, x) in said(a).as_object().into_iter().flatten() {
            match (k.as_str(), out["findings"].as_array_mut()) {
                ("findings", Some(had)) => had.extend(x.as_array().into_iter().flatten().cloned()),
                _ => out[k] = x.clone(),
            }
        }
        Ok(out)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_too_much_for_a_game_is_said() {
        let of = |v: Value| findings(&FxAsk::read(&v, "E").unwrap()).iter().map(|f| f["check"].as_str().unwrap_or("").to_string()).collect::<Vec<_>>();
        // As they are, none is; and each has something to draw.
        for (kind, _) in super::super::ask::KINDS {
            let v = match *kind { "beam" | "lightning" | "stream" | "trail" | "water" => json!({"kind": kind, "at": [0, 0, 2], "to": [0, 0, 0]}), _ => json!({"kind": kind}) };
            assert!(of(v.clone()).is_empty(), "{kind}: {:?}", of(v));
        }
        assert_eq!(of(json!({"kind": "orb", "wisps": 4})), ["fx_overdraw"]);
        // As many as may be asked for is too much of all that fly but the two that are few.
        for kind in ["petals", "ash", "snow", "rain", "dust", "leaves", "feathers"] {
            let few = ["leaves", "feathers"].contains(&kind);
            assert_eq!(of(json!({"kind": kind, "many": 10})), if few { vec![] } else { vec!["fx_many"] }, "{kind}");
        }
        assert_eq!(of(json!({"kind": "stream", "at": [0, 0, 2], "to": [0, 0, 0], "sparks": 10, "speed": 0.2})), ["fx_many"]);
    }
}

//! `art_review`: the look before a thing is called done. Every check there is and those of
//! `model.rs`, over all a recipe makes; at most ten findings, the worst first, each with the part,
//! what a player sees of it and the call that mends it; and one sheet to look at.

use super::body::Body;
use super::model::{self, Found, Platform};
use super::s;
use super::see::{self, eye, Light, Paper, Photo};
use crate::accept;
use crate::check::check;
use crate::service::{fail, inside, names, write_atomic, Service};
use rayon::prelude::*;
use relay_mesh::Mesh;
use serde_json::{json, Value};
use std::path::Path;
use std::sync::{Arc, Mutex};

type Answer = Result<Value, Value>;

/// The most findings an answer has.
const MOST: usize = 10;

/// What was found of a body, by its key and platform.
type Kept = (String, Arc<(Vec<Found>, Value)>);
static KEPT: Mutex<Vec<Kept>> = Mutex::new(Vec::new());

/// One thing of the recipe, and all that is said of it.
pub struct Seen {
    pub body: Arc<Body>,
    pub found: Vec<Found>,
    pub cost: Value,
}

/// How much of a finding of `check` a player sees.
fn worth(check: &str, error: bool) -> f32 {
    let w = match check {
        "torn" | "shows" | "plate" | "inside_out" | "flipped" | "poke" | "clip" | "held" | "hinge" | "facing" => 85.,
        "loose" | "cloth" | "jump" | "slide" | "ground" | "floats" | "open" | "loop" | "expect" | "stretch" => 65.,
        "balance" | "coarse" | "untouched" | "unfastened" | "buried" | "loose_end" | "off_centre" => 35.,
        "uv_overlap" | "uv_stretch" | "black" | "white" | "weights" | "weight" | "lifeless" | "bake_miss" | "size" => 30.,
        "unbaked" | "texel" | "materials" | "pivot" => 14.,
        "name" | "collision" | "hull" | "budget" => 12.,
        _ => 10.,
    };
    if error { w + 20. } else { w * 0.6 }
}

/// Findings as `check` and `measured` have them, as these.
fn known(found: &Value, clip: Option<&str>) -> Vec<Found> {
    found.as_array().into_iter().flatten().map(|f| {
        let error = f["severity"] == "error";
        let c = f["check"].as_str().unwrap_or("");
        let t = |k: &str| f[k].as_str().unwrap_or("").to_string();
        let part = f["of"][0].as_str().unwrap_or("").to_string();
        let time = f["time"].as_f64().map(|x| x as f32);
        Found { check: c.into(), worth: worth(c, error), stops: error, part, text: clip.map_or(t("message"), |c| format!("{c}: {}", t("message"))), fix: t("fix"), at: None, near: 0., time: clip.zip(time).map(|(c, t)| (c.to_string(), t)), way: None }
    }).collect()
}

impl Service {
    /// Everything of a recipe or a file, looked at.
    pub(crate) fn looked(&self, root: &Path, rel: &str, only: &[String], platform: Option<&'static Platform>) -> Result<Vec<Seen>, Value> {
        let look = |b: &Arc<Body>, lods: &dyn Fn() -> Vec<Mesh>| -> Result<Arc<(Vec<Found>, Value)>, String> {
            let key = format!("{}{}{}", crate::cache::hex(&b.key), b.name, platform.map_or("", |p| p.name));
            if let Some(k) = KEPT.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|k| k.0 == key) { return Ok(k.1.clone()) }
            let made = Arc::new(model::look(b, &lods(), platform)?);
            let mut all = KEPT.lock().unwrap_or_else(|e| e.into_inner());
            all.insert(0, (key, made.clone()));
            all.truncate(256);
            Ok(made)
        };
        if crate::rig::calls::is_figure_file(rel) {
            let b = self.thing(root, rel, None)?;
            let l = look(&b, &Vec::new).map_err(fail)?;
            let said = b.figure.as_ref().map(|f| self.said(f, false)).unwrap_or_default();
            let mut found = l.0.clone();
            found.extend(known(&said["findings"], None));
            for c in said["clips"].as_array().into_iter().flatten() { found.extend(known(&c["findings"], c["clip"].as_str())) }
            return Ok(vec![Seen { body: b, found, cost: l.1.clone() }]);
        }
        let cfg = Self::config(root)?;
        let (_, text) = Self::read_recipe(root, rel)?;
        let (recipe, out, _) = self.build(root, rel, only)?;
        let mut all: Vec<Seen> = out.par_iter().map(|o| {
            let r = recipe.assets.iter().find(|a| a.name == o.name);
            let b = Body::asset(&o.built, r, &text);
            let l = look(&b, &|| o.built.lods.iter().filter_map(|(_, g)| crate::gltf::import(g, &o.name).ok().map(|f| f.mesh)).collect())?;
            let mut found = l.0.clone();
            let c = check(&o.built, r, cfg.rules_for(&o.name));
            found.extend(known(&serde_json::to_value(&c.findings).unwrap_or_default(), None));
            Ok(Seen { body: b, found, cost: l.1.clone() })
        }).collect::<Result<_, String>>().map_err(fail)?;
        for m in self.bodies(root, &recipe, only)? {
            let r = recipe.figures.iter().find(|f| f.name == m.figure.name);
            let b = Body::figure(&m, r, &text);
            let l = look(&b, &|| m.lods.iter().map(|f| f.mesh.clone()).collect()).map_err(fail)?;
            let said = self.measured(&m);
            let mut found = l.0.clone();
            found.extend(known(&said["findings"], None));
            for c in said["clips"].as_array().into_iter().flatten() { found.extend(known(&c["findings"], c["clip"].as_str())) }
            all.push(Seen { body: b, found, cost: l.1.clone() });
        }
        if all.is_empty() {
            return Err(fail(format!("{rel} makes nothing to review: no asset has done()")));
        }
        Ok(all)
    }

    pub(crate) fn op_review(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "path").or(s(req, "recipe")).ok_or_else(|| fail("review needs path: a recipe, or a .glb"))?;
        let platform = s(req, "platform").map(Platform::by).transpose().map_err(fail)?;
        let mut only = names(req, "assets");
        only.extend(s(req, "asset").or(s(req, "figure")).map(str::to_string));
        let accepted = accept::read(req)?;
        let all = self.looked(root, rel, &only, platform)?;
        // The brief's own demands, of what is reviewed whole.
        let brief = if crate::rig::calls::is_figure_file(rel) { None } else { self.brief_of(root, rel, &all.iter().map(|x| x.body.clone()).collect::<Vec<_>>())? };
        let mut rows: Vec<(usize, Found)> = all.iter().enumerate().flat_map(|(i, x)| x.found.iter().map(move |f| (i, f.clone()))).collect();
        let waived = rows.iter().filter(|(i, f)| f.stops && accept::stands(&accepted, &all[*i].body.name, &f.check, &f.part, &f.text)).count();
        rows.iter_mut().filter(|(i, f)| f.stops && accept::stands(&accepted, &all[*i].body.name, &f.check, &f.part, &f.text)).for_each(|(_, f)| { f.stops = false; f.worth = 0. });
        rows.retain(|r| r.1.worth > 0.);
        rows.sort_by(|a, b| b.1.stops.cmp(&a.1.stops).then(b.1.worth.total_cmp(&a.1.worth)).then(a.0.cmp(&b.0)));
        // The same fault of many things and parts is one finding: the worst, and where else.
        let mut said: Vec<Row> = Vec::new();
        for (i, f) in rows {
            match said.iter_mut().find(|r| r.found.check == f.check && r.found.stops == f.stops) {
                Some(r) => r.also.push((i, f.part, f.time.map(|t| t.0))),
                None => said.push(Row { of: i, found: f, also: Vec::new() }),
            }
        }
        let (n, stops) = (said.len(), said.iter().filter(|x| x.found.stops).count());
        let unmet = brief.as_ref().map_or(0, |b| b.unmet());
        said.truncate(MOST);
        let sheet = sheet(&all, &said);
        let out = format!(".relay-art/review/{}.png", Path::new(rel).file_stem().and_then(|x| x.to_str()).unwrap_or("review"));
        let png = sheet.png();
        write_atomic(&inside(root, &out)?, &png).map_err(|e| fail(format!("{out}: {e}")))?;
        let many = all.len() > 1;
        let findings: Vec<Value> = said.iter().enumerate().map(|(k, r)| {
            let f = &r.found;
            let mut v = json!({"n": k + 1, "check": f.check});
            if many { v["of"] = json!(all[r.of].body.name) }
            if !f.part.is_empty() { v["part"] = json!(f.part) }
            v["sees"] = json!(f.text);
            if !f.fix.is_empty() { v["fix"] = json!(f.fix) }
            if f.stops { v["stops"] = json!(true) }
            let mut also: Vec<String> = Vec::new();
            for (i, part, clip) in &r.also {
                let of = [if *i != r.of { all[*i].body.name.as_str() } else { "" }, part.as_str(), clip.as_deref().unwrap_or("")].into_iter().filter(|x| !x.is_empty()).collect::<Vec<_>>().join(" ");
                if !of.is_empty() && !also.contains(&of) { also.push(of) }
            }
            if also.len() > 5 { let n = also.len() - 4; also.truncate(4); also.push(format!("{n} more")) }
            if !also.is_empty() { v["also"] = json!(also.join(", ")) }
            v
        }).collect();
        let better = n - stops;
        let verdict = match (stops + unmet, better) {
            (0, 0) => "nothing found: look at the sheet, and it is done".to_string(),
            (0, b) => format!("fit to use; {b} thing{} would make it better", if b == 1 { "" } else { "s" }),
            (x, _) => format!("not done: {} to put right first", if x == 1 { "1 thing".into() } else { format!("{x} things") }),
        };
        let mut v = json!({"verdict": verdict, "done": stops + unmet == 0, "findings": findings});
        if n > MOST { v["more"] = json!(n - MOST) }
        if waived > 0 { v["accepted"] = json!(waived) }
        if let Some(b) = brief { v["brief"] = b.said() } else if !crate::rig::calls::is_figure_file(rel) { v["brief"] = json!("none: art_brief says what this must be, and holds art_export to it") }
        v["cost"] = if many {
            let sum = |k: &str| all.iter().map(|x| x.cost[k].as_f64().unwrap_or(0.)).sum::<f64>();
            json!({"things": all.len(), "tris": sum("tris"), "draw_calls": sum("draw_calls"), "texture_mb": (sum("texture_mb") * 10.).round() / 10.})
        } else { all[0].cost.clone() };
        v["path"] = json!(out);
        v["tokens"] = json!(sheet.tokens());
        if req.get("inline") == Some(&json!(true)) { v["png_base64"] = json!(crate::service::base64_lite::encode(&png)) }
        Ok(v)
    }
}

/// A finding of the answer: whose, the worst of its kind, and the others of that kind.
struct Row {
    of: usize,
    found: Found,
    also: Vec<(usize, String, Option<String>)>,
}

/// A cell of the sheet: its name, its picture, and the place in it that is meant.
type Shot = (String, Photo, Option<[f32; 2]>);

const GROUND: [u8; 4] = [58, 60, 66, 255];
const CELL: usize = 210;

/// One sheet: a thing from four sides, close where it is worst, and as small as in the game; or
/// many things, each once, and close where the worst is.
fn sheet(all: &[Seen], said: &[Row]) -> Paper {
    let light = Light::default();
    let top: Vec<Shot>;
    let mut low: Vec<Shot> = Vec::new();
    let mut high = CELL;
    if all.len() == 1 {
        let b = &all[0].body;
        let Ok(st) = b.stand(None) else { return Paper::new(CELL, CELL) };
        let (lo, hi) = st.mesh.bounds().unwrap_or_default();
        let wide = (hi[0] - lo[0]).hypot(hi[1] - lo[1]).max(1e-6);
        high = ((CELL as f32 * ((hi[2] - lo[2]) / wide * 1.05).clamp(0.7, 1.75)) as usize).max(120);
        top = [("FRONT", 0.), ("3/4", 40.), ("SIDE", 90.), ("BACK", 180.)].par_iter().map(|(n, turn)| {
            let c = eye(&st, *turn, 8., [CELL, high], 0.92);
            (n.to_string(), see::photo(b, &st, &c, [CELL, high], 2, light), None)
        }).collect();
        // As it is met in the game: a figure as high as a tenth of the screen, on a middle ground.
        let small = eye(&st, 40., 8., [96, 96], 0.9);
        low.push(("IN THE GAME".into(), see::photo(b, &st, &small, [96, 96], 3, light), None));
    } else {
        // The worst first, then the rest in the recipe's order.
        let mut order: Vec<usize> = said.iter().flat_map(|r| std::iter::once(r.of).chain(r.also.iter().map(|a| a.0))).collect();
        order.extend(0..all.len());
        let mut seen = std::collections::BTreeSet::new();
        order.retain(|i| seen.insert(*i));
        order.truncate(12);
        top = order.par_iter().filter_map(|i| {
            let b = &all[*i].body;
            let st = b.stand(None).ok()?;
            let c = eye(&st, 35., 18., [CELL, CELL], 0.9);
            Some((b.name.clone(), see::photo(b, &st, &c, [CELL, CELL], 2, light), None))
        }).collect();
    }
    let close: Vec<Shot> = said.iter().enumerate().filter(|(_, r)| r.found.at.is_some()).take(if all.len() == 1 { 3 } else { 4 }).collect::<Vec<_>>().par_iter().filter_map(|(k, r)| {
        let f = &r.found;
        let (p, on) = model::close_up(&all[r.of].body, f, CELL)?;
        Some((format!("{} {}", k + 1, if f.part.is_empty() { f.check.clone() } else { f.part.clone() }), p, Some(on)))
    }).collect();
    let mut rows: Vec<(Vec<Shot>, usize)> = Vec::new();
    let mut left = top;
    while !left.is_empty() { let rest = left.split_off(left.len().min(4)); rows.push((left, high)); left = rest }
    let mut last = close;
    last.extend(low);
    if !last.is_empty() { rows.push((last, CELL)) }
    let cols = rows.iter().map(|r| r.0.len()).max().unwrap_or(1);
    let bar = 9;
    let mut p = Paper::new(cols * (CELL + 3) - 3, rows.iter().map(|r| r.1 + bar + 3).sum::<usize>() - 3);
    let mut y = 0;
    for (cells, h) in &rows {
        for (i, (name, shot, mark)) in cells.iter().enumerate() {
            let x = i * (CELL + 3);
            p.fill(x, y + bar, CELL, *h, GROUND);
            p.put(shot, x + (CELL - shot.w.min(CELL)) / 2, y + bar + (h - shot.h.min(*h)) / 2);
            p.say(&name.to_uppercase().chars().take(CELL / 4 - 1).collect::<String>(), x as isize + 1, y as isize + 1, 1, [232, 234, 238, 255]);
            if let Some(m) = mark {
                let (cx, cy) = (x as isize + (m[0] * CELL as f32) as isize, (y + bar) as isize + (m[1] * *h as f32) as isize);
                p.frame(cx - 14, cy - 14, 29, 29, [255, 90, 70, 255]);
            }
        }
        y += h + bar + 3;
    }
    p
}

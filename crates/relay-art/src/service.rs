//! The calls the daemon answers (and the CLI makes in-process with `--local`): one JSON object
//! in, one out. Every request names a worktree `root`; every path in it is resolved inside that
//! root, and one that leads out is refused. Nothing is written outside the root and the cache.

use crate::accept;
use crate::check::{check, AssetCheck, Config, Severity};
use crate::engine::{Built, Engine, Made, Outcome};
use crate::gltf::Overlay;
use crate::query::{self, Item};
use crate::recipe::Recipe;
use crate::tex::shot::{Eye, Show};
use crate::view::{self, Views};
use crate::want::{Left, Want};
use rayon::prelude::*;
use serde_json::{json, Value};
use std::cell::RefCell;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::time::Instant;

/// A placed scene by the key of what it is made of.
type Scene = ([u8; 32], Arc<Vec<Item>>);
/// A recipe with its placed items and the key of the scene they came from.
type KeyedScene = (Arc<Recipe>, Arc<Vec<Item>>, [u8; 32]);

pub struct Service {
    pub engine: Engine,
    pub started: Instant,
    /// The last few placed scenes, by what they are made of: a second question about the same
    /// layout skips moving every asset and building its trees again.
    scenes: std::sync::Mutex<Vec<Scene>>,
    /// The last layout answer, by its scene and rules: the same question twice is answered once.
    layout: std::sync::Mutex<Option<(String, Value)>>,
    /// The last few figures read from files, by path, size and time.
    pub(crate) figures: std::sync::Mutex<Vec<KeptFigure>>,
    /// What was measured of a recipe's figures, by their keys.
    measured: std::sync::Mutex<Vec<([u8; 32], Value)>>,
    /// The recipes whose agent was told of the skill for bodies: once each.
    told: std::sync::Mutex<std::collections::HashSet<PathBuf>>,
}

type KeptFigure = ((PathBuf, u64, Option<std::time::SystemTime>), Arc<crate::rig::Figure>);

/// What a call answers when it fails: a message, and where in the recipe when it knows.
pub fn fail(message: impl Into<String>) -> Value {
    json!({"ok": false, "error": {"message": message.into()}})
}

type Answer = Result<Value, Value>;

/// `rel` inside `root`, refusing anything that leads out of it (through `..` or a link).
pub fn inside(root: &Path, rel: &str) -> Result<PathBuf, Value> {
    let root = root.canonicalize().map_err(|e| fail(format!("root {}: {e}", root.display())))?;
    let joined = if Path::new(rel).is_absolute() { PathBuf::from(rel) } else { root.join(rel) };
    // The nearest part that exists decides where it really is.
    let mut probe = joined.clone();
    let mut tail = Vec::new();
    while !probe.exists() {
        match (probe.file_name().map(|n| n.to_owned()), probe.parent()) {
            (Some(n), Some(p)) => {
                tail.push(n);
                probe = p.to_path_buf();
            }
            _ => return Err(fail(format!("{rel} is not inside the worktree"))),
        }
    }
    let mut real = probe.canonicalize().map_err(|e| fail(format!("{rel}: {e}")))?;
    for n in tail.into_iter().rev() {
        if n == ".." {
            return Err(fail(format!("{rel} leads out of the worktree")));
        }
        real.push(n);
    }
    if !real.starts_with(&root) {
        return Err(fail(format!("{rel} is outside the worktree {}: use a folder inside it, or --root a folder that holds both", root.display())));
    }
    Ok(real)
}

fn s<'a>(req: &'a Value, k: &str) -> Option<&'a str> {
    req.get(k).and_then(Value::as_str)
}

pub(crate) fn names(req: &Value, k: &str) -> Vec<String> {
    req.get(k).and_then(Value::as_array).map(|a| a.iter().filter_map(|v| v.as_str().map(str::to_string)).collect()).unwrap_or_default()
}

fn v3(v: &Value) -> Option<[f32; 3]> {
    let a = v.as_array()?;
    (a.len() == 3).then(|| std::array::from_fn(|k| a[k].as_f64().unwrap_or(0.) as f32))
}

fn round2(x: f64) -> f64 {
    (x * 100.).round() / 100.
}

/// Whether nothing is wrong with a figure or its clips, by what was said of it.
fn sound(v: &Value) -> bool {
    v["rig_ok"] == true && !v["clips"].as_array().is_some_and(|c| c.iter().any(|c| c["ok"] == false))
}

/// A recipe's checks, one line per asset that passes.
fn line(o: &Outcome, c: &AssetCheck) -> Value {
    let mut v = json!({"asset": o.name, "ok": c.ok, "tris": c.triangles, "cached": o.cached, "ms": round2(o.ms)});
    if !o.built.lods.is_empty() {
        v["lods"] = json!(o.built.lods.iter().map(|l| l.0).collect::<Vec<_>>());
    }
    if !o.built.cloth.is_empty() {
        v["cloth"] = json!(o.built.cloth.iter().map(|(_, s)| s.brief()).collect::<Vec<_>>());
    }
    if let Some(m) = &o.built.finished.maps {
        v["texture"] = told(m);
    }
    if !c.ok || c.findings.iter().any(|f| f.severity == Severity::Error) || !c.findings.is_empty() {
        v["findings"] = serde_json::to_value(&c.findings).unwrap_or_default();
    }
    v
}

/// What is said of a model's pictures; of its other sets each by its material. What an agent acts on:
/// the rest is looked at by the checks, which speak up themselves.
fn told(m: &crate::tex::Maps) -> Value {
    let brief = |m: &crate::tex::Maps| {
        let mut v = serde_json::to_value(&m.said).unwrap_or_default();
        if let Some(o) = v.as_object_mut() { o.retain(|k, _| !matches!(k.as_str(), "pieces" | "stretch" | "cage" | "mean" | "dark" | "light" | "uv_ms" | "bake_ms" | "paint_ms")) }
        v
    };
    let mut v = brief(m);
    if !m.others.is_empty() {
        v["material"] = json!(m.material);
        v["sets"] = m.others.iter().map(|x| (x.material.clone(), brief(x))).collect::<serde_json::Map<_, _>>().into();
        v["memory_mb_all"] = json!(round2(m.all().map(|x| x.said.memory_mb as f64).sum()));
    }
    v
}

/// What the project's rules say of a figure and of its pictures, beside what is said of the figure itself.
fn painted(v: &mut Value, m: &Made, recipe: &Recipe, rules: &crate::check::Rules) {
    if let (Some(f), Some(all)) = (crate::rig::pieces::budget(&m.figure, rules), v["findings"].as_array_mut()) { all.push(json!(f)) }
    if let Some(x) = &m.figure.painted() {
        v["texture"] = told(x);
        let text = recipe.figures.iter().find(|f| f.name == m.figure.name).and_then(|f| serde_json::to_string(f).ok()).unwrap_or_default();
        let found = crate::tex::check::check(x, rules, false, &|n| m.stuffs.iter().any(|t| t.name == n) || !text.contains(&format!("\"{n}\"")));
        if !found.is_empty() {
            v["texture_findings"] = json!(found);
        }
    }
}

/// The write roots a Relay session gives relay-art (`RELAY_ART_WRITE_ROOTS`, set by `relay art`
/// and `relay art-mcp`), for each request to carry.
pub fn write_roots_from_env() -> Vec<String> {
    std::env::var_os("RELAY_ART_WRITE_ROOTS").map(|v| std::env::split_paths(&v).filter(|p| p.is_absolute()).map(|p| p.to_string_lossy().to_string()).collect()).unwrap_or_default()
}

/// Whether a request may use `root`: always when it names no write roots, else only a root
/// inside one of them. Every file a call writes is inside its root, so this keeps them all there.
fn within_write_roots(root: &Path, req: &Value) -> bool {
    let roots: Vec<PathBuf> = req.get("write_roots").and_then(Value::as_array).into_iter().flatten().filter_map(Value::as_str).map(PathBuf::from).collect();
    if roots.is_empty() {
        return true;
    }
    let Ok(root) = root.canonicalize() else { return false };
    roots.iter().any(|w| w.canonicalize().is_ok_and(|w| root.starts_with(w)))
}

/// Temporary files of an export, removed when it ends: those moved into place are gone already.
struct Staged(Vec<(PathBuf, PathBuf)>);

impl Drop for Staged {
    fn drop(&mut self) {
        for (tmp, _) in &self.0 {
            let _ = std::fs::remove_file(tmp);
        }
    }
}

/// The lists of a manifest, and what names an entry of each; what is put somewhere has no name.
const LISTS: [(&str, &str); 8] = [("assets", "asset"), ("figures", "figure"), ("landscapes", "landscape"), ("effects", "effect"), ("placed", ""), ("covers", "name"), ("waters", "name"), ("scenes", "scene")];

/// Every file a manifest says its export made.
fn made_files(m: &Value) -> Vec<String> {
    let mut out = Vec::new();
    for list in ["assets", "figures", "landscapes"] {
        for e in m[list].as_array().into_iter().flatten() {
            out.extend(e["file"].as_str().map(str::to_string));
            out.extend(e["lods"].as_array().into_iter().flatten().chain([&e["strands"], &e["strands"]["guides"]]).filter_map(|l| l["file"].as_str().map(str::to_string)));
        }
    }
    for l in m["landscapes"].as_array().into_iter().flatten() {
        out.extend(l["masks"].as_object().into_iter().flat_map(|o| o.values()).filter_map(|f| f.as_str().map(str::to_string)));
    }
    for e in m["scenes"].as_array().into_iter().flatten() {
        out.extend(e["copies"].as_array().into_iter().flatten().chain([&e["sky"]]).filter_map(|f| f["file"].as_str().map(str::to_string)));
    }
    for t in m["textures"].as_object().into_iter().flat_map(|o| o.values()) {
        out.extend(t["files"].as_array().into_iter().flatten().filter_map(|f| f.as_str().map(str::to_string)));
    }
    for e in m["effects"].as_array().into_iter().flatten() {
        out.extend(e["pictures"].as_object().into_iter().flat_map(|o| o.values()).filter_map(|f| f.as_str().map(str::to_string)));
    }
    out
}

/// A name with no folder in it: only such files are removed from an export folder.
fn plain_file(name: &str) -> bool {
    !name.is_empty() && !name.starts_with('.') && !name.contains(['/', '\\']) && name != "manifest.json"
}

/// Names asked for that the recipe has no asset, broken piece, figure or tile of: an error that
/// lists what it has, for a name that builds nothing must not answer ok.
fn unknown(recipe: &Recipe, only: &[String]) -> Result<(), Value> {
    let piece = |n: &str, of: &str| n.strip_prefix(of).and_then(|r| r.strip_prefix("_S")).is_some_and(|d| d.len() >= 2 && d.bytes().all(|b| b.is_ascii_digit()));
    let known = |n: &str| recipe.assets.iter().any(|a| a.name == n || piece(n, &a.name)) || recipe.figures.iter().any(|f| f.name == n) || recipe.tiles.iter().any(|t| t.name == n) || recipe.effects.iter().any(|e| e.name == n);
    let missing: Vec<&String> = only.iter().filter(|n| !known(n)).collect();
    if missing.is_empty() {
        if let Some(a) = recipe.assets.iter().find(|a| a.done.is_none() && only.contains(&a.name)) {
            return Err(fail(format!("{} has no done(), so it is never built: end it with .done()", a.name)));
        }
        return Ok(());
    }
    let have: Vec<&str> = recipe.assets.iter().map(|a| a.name.as_str()).chain(recipe.figures.iter().map(|f| f.name.as_str())).chain(recipe.tiles.iter().map(|t| t.name.as_str())).chain(recipe.effects.iter().map(|e| e.name.as_str())).collect();
    let near = missing.iter().find_map(|n| crate::nearest(n, &have).map(|m| format!("; did you mean {m:?}?")));
    Err(fail(format!("the recipe has nothing named {}{}; it has {}", missing.iter().map(|n| format!("{n:?}")).collect::<Vec<_>>().join(", "), near.unwrap_or_default(), if have.is_empty() { "nothing".to_string() } else { have.join(", ") })))
}

/// Whether an Unreal project lies in the worktree, at its root or one folder down.
fn unreal_project(root: &Path) -> bool {
    let has = |d: &Path| std::fs::read_dir(d).into_iter().flatten().flatten().any(|e| e.path().extension().is_some_and(|x| x == "uproject"));
    has(root) || std::fs::read_dir(root).into_iter().flatten().flatten().filter(|e| e.file_type().is_ok_and(|t| t.is_dir()) && !e.file_name().to_string_lossy().starts_with('.')).any(|e| has(&e.path()))
}

/// A figure as it stands, to be looked at as an asset is.
fn standing(f: &crate::rig::Figure) -> crate::finish::Finished {
    crate::finish::Finished { name: f.name.clone(), mesh: f.mesh.clone(), mats: f.mats.clone(), collision: Vec::new(), timings: Default::default(), notes: Vec::new(), maps: f.maps.clone(), worn: Vec::new() }
}

/// What each material that `material()` spoke of needs in the engine, beside what the model's file says.
fn needed(v: &mut Value, stuffs: &[crate::tex::stuff::Stuff], mats: &[String]) {
    let all: serde_json::Map<String, Value> = stuffs.iter().filter(|s| mats.contains(&s.name)).map(|s| (s.name.clone(), s.needs())).collect();
    if !all.is_empty() {
        v["materials"] = Value::Object(all);
    }
}

impl Service {
    pub fn new(engine: Engine) -> Service {
        crate::jobs::heed_faults();
        Service { engine, started: Instant::now(), scenes: Default::default(), layout: Default::default(), figures: Default::default(), measured: Default::default(), told: Default::default() }
    }

    pub(crate) fn config(root: &Path) -> Result<Config, Value> {
        let p = root.join("art.toml");
        match std::fs::read_to_string(&p) {
            Ok(t) => Config::parse(&t).map_err(fail),
            Err(_) => Ok(Config::default()),
        }
    }

    pub(crate) fn read_recipe(root: &Path, rel: &str) -> Result<(PathBuf, String), Value> {
        let p = inside(root, rel)?;
        let text = std::fs::read_to_string(&p).map_err(|e| fail(format!("{rel}: {e}")))?;
        Ok((p, text))
    }

    /// Runs and builds a recipe, answering a recipe error with its place and fix.
    pub(crate) fn build(&self, root: &Path, rel: &str, only: &[String]) -> Result<(Arc<Recipe>, Vec<Outcome>, f64), Value> {
        let (_, text) = Self::read_recipe(root, rel)?;
        let built = self.engine.build_in(Some(root), rel, &text, only).map_err(|e| json!({"ok": false, "error": e}))?;
        unknown(&built.0, only)?;
        Ok(built)
    }

    /// The same for a draft: what is not painted yet is painted on small pictures.
    pub(crate) fn build_small(&self, root: &Path, rel: &str, only: &[String]) -> Result<(Arc<Recipe>, Vec<Outcome>), Value> {
        let (_, text) = Self::read_recipe(root, rel)?;
        let wrong = |e| json!({"ok": false, "error": e});
        let mut r = Recipe::clone(&*self.engine.recipe(rel, &text).map_err(wrong)?);
        r.assets.iter_mut().filter_map(|a| a.texture.as_mut()).chain(r.figures.iter_mut().filter_map(|f| f.texture.as_mut())).for_each(|t| t.quick = Some(1024));
        r.figures.iter_mut().for_each(|f| f.draft = crate::recipe::Draft::May);
        let out = self.engine.make(Some(root), &r, only).map_err(wrong)?;
        unknown(&r, only)?;
        Ok((Arc::new(r), out))
    }

    /// Answers one request, on as many threads as [`crate::threads::allowed`] gives it now.
    /// A fault inside a call (a panic) is answered as an error that says so, instead of closing
    /// the connection: the agent learns what broke, and the daemon goes on serving.
    pub fn handle(&self, req: &Value) -> Value {
        let _job = crate::jobs::is_work(req).then(|| crate::jobs::begin(req));
        // Nothing to spread over threads: answered here, without the hop onto a pool.
        let run = || if crate::jobs::is_work(req) { let _room = crate::mem::room(); crate::threads::run(|| self.answer(req)) } else { self.answer(req) };
        std::panic::catch_unwind(std::panic::AssertUnwindSafe(run)).unwrap_or_else(|p| {
            // Whatever became of the word on its way here: a call that was to end did not fail.
            if let Some(v) = crate::jobs::ended() { return v }
            let why = crate::jobs::fault().or_else(|| p.downcast_ref::<&str>().map(|s| s.to_string())).or_else(|| p.downcast_ref::<String>().cloned()).unwrap_or_else(|| "no message".into());
            let mut v = fail(format!("relay-art failed inside this call ({why}). This is a fault in relay-art, not in the recipe. Ask once more: if it fails again, change what that part of the recipe asks for and report this line"));
            v["panic"] = json!(true);
            if let Some(id) = req.get("id") {
                v["id"] = id.clone();
            }
            v
        })
    }

    fn answer(&self, req: &Value) -> Value {
        let t = Instant::now();
        let op = s(req, "op").unwrap_or("");
        let answer = match op {
            "spec" => Ok(json!({"text": crate::spec::topic(s(req, "topic").unwrap_or("")).map_or_else(|| format!("no such topic; ask for {}", crate::spec::TOPICS), str::to_string)})),
            "stats" => Ok(self.stats()),
            "now" => Ok(json!({"gb": (crate::daemon::resident() as f64 / 1e8).round() / 10., "now": match s(req, "recipe") { Some(f) => crate::jobs::now(f), None => crate::now::said(None) }})),
            #[cfg(test)]
            "panic" => panic!("asked to"),
            "ping" => Ok(json!({"pong": true, "pid": std::process::id(), "version": env!("CARGO_PKG_VERSION"), "engine": crate::cache::ENGINE_VERSION, "stale": crate::daemon::stale()})),
            _ => match s(req, "root") {
                None => Err(fail("every call names its worktree: root")),
                Some(r) if !Path::new(r).is_absolute() => Err(fail("root must be an absolute path")),
                Some(r) if !within_write_roots(Path::new(r), req) => Err(fail(format!("{r} is outside the write roots this session may change; relay-art reads and writes only inside them"))),
                Some(r) => {
                    let root = PathBuf::from(r);
                    if let Some(e) = crate::asked::wrong(op, req) { Err(e) } else { match op {
                        "build" => self.op_build(&root, req),
                        "check" => self.op_check(&root, req),
                        "query" => self.op_query(&root, req),
                        "where" => self.op_where(&root, req),
                        "view" => self.op_view(&root, req),
                        "export" => self.op_export(&root, req),
                        "diff" => self.op_diff(&root, req),
                        "rig" => self.op_rig(&root, req),
                        "film" => self.op_film(&root, req),
                        "convert" => self.op_convert(&root, req),
                        "render" => self.op_render(&root, req),
                        "effect" => self.op_effect(&root, req),
                        "grain" => Self::op_grain(&root, req),
                        "match" => self.op_match(&root, req),
                        "trace" => self.op_trace(&root, req),
                        "review" => self.op_review(&root, req),
                        "brief" => self.op_brief(&root, req),
                        "snap" => self.op_snap(&root, req),
                        "show" => self.op_show(&root, req),
                        other => Err(fail(format!("no call named {other:?}; calls are spec, build, check, query, where, view, diff, export, rig, film, convert, render, effect, match, trace, review, brief, snap, show, grain, stats"))),
                    } }
                }
            },
        };
        let mut out = match answer {
            Ok(mut v) => {
                if let ("build" | "export" | "convert", Some(root)) = (op, s(req, "root")) {
                    self.shown_again(Path::new(root), req, &mut v);
                }
                if v.get("ok").is_none() {
                    v["ok"] = json!(true);
                }
                v
            }
            Err(e) => e,
        };
        out["ms"] = json!(round2(t.elapsed().as_secs_f64() * 1e3));
        if let Some(id) = req.get("id") {
            out["id"] = id.clone();
        }
        out
    }

    fn stats(&self) -> Value {
        let p = self.engine.cache.parts.lock().unwrap_or_else(|e| e.into_inner());
        let a = self.engine.cache.assets.lock().unwrap_or_else(|e| e.into_inner());
        json!({
            "uptime_s": self.started.elapsed().as_secs(),
            "memory_mb": crate::daemon::resident() >> 20,
            // Of all that is kept, and what calls are at work with: the rest of the memory goes back in some seconds of quiet.
            "kept": {"things": crate::keep::many(), "in_use_mb": crate::keep::live().map(|n| n >> 20)},
            "calls": crate::jobs::all(),
            "parts": {"entries": p.len(), "bytes": p.held(), "hits": p.hits, "misses": p.misses},
            "assets": {"entries": a.len(), "bytes": a.held(), "hits": a.hits, "misses": a.misses},
            "threads": crate::threads::allowed(),
        })
    }

    fn op_build(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "recipe").ok_or_else(|| fail("build needs recipe"))?;
        let cfg = Self::config(root)?;
        let (recipe, out, eval_ms) = self.build(root, rel, &names(req, "assets"))?;
        let lines: Vec<Value> = out.iter().map(|o| line(o, &check(&o.built, recipe.assets.iter().find(|a| a.name == o.name), cfg.rules_for(&o.name)))).collect();
        let made = self.bodies(root, &recipe, &names(req, "assets"))?;
        let bodies: Vec<Value> = made.iter().map(|m| {
            let mut v = self.measured(m);
            // The tree is for `rig`: here it would be said again at each build.
            v.as_object_mut().map(|o| o.remove("tree"));
            (v["cached"], v["ms"]) = (json!(m.cached), json!(round2(m.ms)));
            painted(&mut v, m, &recipe, cfg.rules_for(&m.figure.name));
            v
        }).collect();
        let failed = lines.iter().filter(|l| l["ok"] == false).count() + bodies.iter().filter(|b| !sound(b)).count();
        let mut faults: Vec<accept::Fault> = lines.iter().flat_map(|l| accept::faults(l["asset"].as_str().unwrap_or(""), None, &l["findings"])).chain(bodies.iter().flat_map(accept::figure_faults)).collect();
        accept::worst_first(&mut faults);
        let mut v = json!({"recipe": rel, "eval_ms": round2(eval_ms), "failed": failed});
        if !faults.is_empty() {
            // Before the lesser findings of each model, among which one that ruins the scene was once overlooked.
            v["fails"] = json!(faults.iter().map(|f| f.line()).collect::<Vec<_>>());
        }
        if let Some(hint) = self.body_hint(root, rel, &made) {
            v["skill"] = json!(hint);
        }
        // Once a build, not once a model: which are props a player may walk up to, only the agent knows.
        let bare: Vec<&str> = out.iter().filter(|o| {
            let (f, r) = (&o.built.finished, &o.built.report);
            let size = (0..3).map(|k| r.bbox_max[k] - r.bbox_min[k]).fold(0f32, f32::max);
            o.at.is_none() && f.maps.is_none() && f.worn.is_empty() && !crate::sculpt::net::marked(&f.mesh) && (0.05..4.).contains(&size) && cfg.rules_for(&o.name).close != Some(false)
                // Nobody sculpts grass, or water, or what came by itself.
                && !o.name.starts_with(crate::place::near::NAME) && !recipe.assets.iter().any(|a| a.name == o.name && a.parts.iter().all(|p| crate::world::grown(&p.shape).is_some()))
        }).map(|o| o.name.as_str()).collect();
        if !bare.is_empty() {
            let more = if bare.len() > 3 { format!(" and {} more", bare.len() - 3) } else { String::new() };
            v["unfinished"] = json!(format!("{}{more}: cut shapes with repeating tiles only. One that is seen close wants sculpting and its own pictures: art_spec(\"sculpt\"); art.toml close = false says a class is not", bare[..bare.len().min(3)].join(", ")));
        }
        v["assets"] = json!(lines);
        if !bodies.is_empty() {
            v["figures"] = json!(bodies);
        }
        let only = names(req, "assets");
        let tiles: Vec<Value> = recipe.tiles.par_iter().filter(|t| only.is_empty() || only.contains(&t.name)).map(|t| {
            let (m, cached) = self.engine.tile(t);
            let mut v = json!({"tile": t.name, "metres": t.metres, "cached": cached, "size": m.size, "px_per_m": m.said.px_per_m, "mean": m.said.mean, "memory_mb": m.said.memory_mb, "paint_ms": m.said.paint_ms});
            let found = crate::tex::check::check(&m, cfg.rules_for(&t.name), true, &|_| false);
            if !found.is_empty() { v["findings"] = json!(found); }
            if !m.said.notes.is_empty() { v["notes"] = json!(m.said.notes); }
            v
        }).collect();
        if !tiles.is_empty() {
            v["tiles"] = json!(tiles);
        }
        let effects: Vec<Value> = recipe.effects.iter().filter(|e| only.is_empty() || only.contains(&e.name)).filter_map(|e| {
            let ask = crate::fx::FxAsk::read(&Value::Object(e.ask.clone()), &e.name).ok()?;
            Some(crate::fx::look::findings(&ask)).filter(|f| !f.is_empty()).map(|f| json!({"effect": e.name, "findings": f}))
        }).collect();
        if !effects.is_empty() {
            v["effects"] = json!(effects);
        }
        if (!recipe.falls.is_empty() || recipe.place.is_some()) && only.is_empty() {
            let (place, physics): (Vec<Value>, Vec<Value>) = self.level(root, &recipe)?.said.iter().cloned().partition(|s| s.get("strew").is_some() || s.get("put").is_some());
            if !recipe.falls.is_empty() { v["physics"] = json!(physics) }
            if !place.is_empty() { v["place"] = json!(place) }
        }
        if !recipe.warnings.is_empty() {
            v["warnings"] = serde_json::to_value(&recipe.warnings).unwrap_or_default();
        }
        if !recipe.printed.is_empty() {
            v["printed"] = json!(recipe.printed);
        }
        Ok(v)
    }

    /// A recipe's level with all that was let go of at rest.
    pub(crate) fn level(&self, root: &Path, recipe: &Recipe) -> Result<Arc<crate::physics::place::Level>, Value> {
        self.engine.level(Some(root), recipe).map_err(|e| json!({"ok": false, "error": e}))
    }

    /// A recipe's figures, an error answered as a build's is.
    pub(crate) fn bodies(&self, root: &Path, recipe: &Recipe, only: &[String]) -> Result<Vec<Made>, Value> {
        self.engine.figures(Some(root), recipe, only).map_err(|e| json!({"ok": false, "error": e}))
    }

    /// One of them, as much of it as `want` says; what is left out of it is put in `left`.
    pub(crate) fn body(&self, root: &Path, recipe: &Recipe, name: &str, want: &Want, left: &RefCell<Left>) -> Result<Made, Value> {
        let m = self.engine.figures_for(Some(root), recipe, &[name.to_string()], want).map_err(|e| json!({"ok": false, "error": e}))?.remove(0);
        left.borrow_mut().add(&m);
        Ok(m)
    }

    /// Once a recipe: where an Unreal project's agent reads how a body moves and a hand holds,
    /// when the recipe has a clip or something in a hand.
    fn body_hint(&self, root: &Path, rel: &str, made: &[Made]) -> Option<String> {
        let key = root.join(rel);
        let mut told = self.told.lock().unwrap_or_else(|e| e.into_inner());
        if made.is_empty() || told.contains(&key) || !unreal_project(root) {
            return None;
        }
        let held = made.iter().any(|m| !crate::rig::sense::in_hand(&m.figure).is_empty());
        if !held && made.iter().all(|m| m.figure.clips.is_empty()) {
            return None;
        }
        told.insert(key);
        Some(format!("{}: load the unreal-animation skill first, if this project has it. Its scripts/grasp.py closes a hand on the real mesh; finger angles typed by hand miss it.", if held { "Something is in a hand here" } else { "This moves a body" }))
    }

    /// What is said of a figure, measured once.
    pub(crate) fn measured(&self, m: &Made) -> Value {
        if let Some((_, v)) = self.measured.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|(k, _)| *k == m.key) {
            return v.clone();
        }
        if let Some(v) = crate::tex::shelf::said(&m.key) {
            return self.keep_measured(m.key, v);
        }
        let _now = crate::now::doing("", format!("{}: its checks and its clips measured", m.figure.name));
        let mut v = self.said(&m.figure, false);
        if !m.lods.is_empty() {
            v["lods"] = json!(m.lods.iter().map(|l| l.mesh.faces()).collect::<Vec<_>>());
        }
        if !m.figure.cloth.is_empty() {
            v["cloth"] = json!(m.figure.cloth.iter().map(|c| c.brief()).collect::<Vec<_>>());
        }
        if !m.figure.swung.is_empty() {
            v["swing"] = json!(m.figure.swung.iter().map(|s| crate::rig::swing::Said { line: None, ..s.clone() }).collect::<Vec<_>>());
        }
        if let Some(h) = m.figure.hair_said() {
            v["hair"] = h;
        }
        if !m.figure.notes.is_empty() {
            v["notes"] = json!(m.figure.notes);
        }
        crate::tex::shelf::keep_said(&m.key, &v);
        self.keep_measured(m.key, v)
    }

    fn keep_measured(&self, key: crate::cache::Key, v: Value) -> Value {
        let mut kept = self.measured.lock().unwrap_or_else(|e| e.into_inner());
        kept.insert(0, (key, v.clone()));
        kept.truncate(32);
        v
    }

    fn op_check(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "path").or_else(|| s(req, "recipe")).ok_or_else(|| fail("check needs path"))?;
        if crate::rig::calls::is_figure_file(rel) {
            let f = self.figure(root, rel, None)?;
            if f.joints.len() > 1 || !f.clips.is_empty() || rel.to_lowercase().ends_with(".fbx") {
                return Ok(self.said(&f, false));
            }
            let p = inside(root, rel)?;
            let bytes = std::fs::read(&p).map_err(|e| fail(format!("{rel}: {e}")))?;
            let stem = p.file_stem().and_then(|s| s.to_str()).unwrap_or("asset").to_string();
            let f = crate::gltf::import(&bytes, &stem).map_err(fail)?;
            let report = f.mesh.weld(1e-6).report();
            let built = Arc::new(Built { key: [0; 32], glb: Vec::new(), report, finished: f, lods: Vec::new(), pieces: Vec::new(), cloth: Vec::new(), stuffs: Vec::new(), looks: Vec::new() });
            let cfg = Self::config(root)?;
            let rules = cfg.rules_for(&built.finished.name);
            let mut c = check(&built, None, rules);
            c.findings.extend(crate::tex::check::check_file(&bytes, rules));
            c.ok = !c.findings.iter().any(|f| f.severity == Severity::Error);
            return Ok(json!({"path": rel, "assets": [c]}));
        }
        let mut r = req.clone();
        r["recipe"] = json!(rel);
        self.op_build(root, &r)
    }

    /// The placed items of a recipe, or every asset at the origin when it places none.
    fn scene(&self, root: &Path, rel: &str) -> Result<(Arc<Recipe>, Arc<Vec<Item>>), Value> {
        self.scene_keyed(root, rel).map(|(r, i, _)| (r, i))
    }

    /// The scene and the key of what it is made of.
    fn scene_keyed(&self, root: &Path, rel: &str) -> Result<KeyedScene, Value> {
        let (recipe, out, _) = self.build(root, rel, &[])?;
        let level = self.level(root, &recipe)?;
        let mut h = blake3::Hasher::new();
        for o in &out {
            h.update(&o.built.key);
        }
        h.update(serde_json::to_string(&level.placed).unwrap_or_default().as_bytes());
        let key = *h.finalize().as_bytes();
        if let Some((_, items)) = self.scenes.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|(k, _)| *k == key) {
            return Ok((recipe, items.clone(), key));
        }
        let get = |n: &str| out.iter().find(|o| o.name == n).map(|o| o.built.clone());
        let ra = |n: &str| recipe.assets.iter().find(|a| a.name == n);
        let items: Vec<Item> = if level.placed.is_empty() {
            out.iter().map(|o| Item::new(&o.name, &o.built, ra(&o.name), &relay_mesh::math::Xf::IDENTITY, None)).collect()
        } else {
            level.placed.iter().filter_map(|p| get(&p.mesh).map(|b| Item::placed(p, &b, ra(&p.mesh)))).collect()
        };
        let items = Arc::new(items);
        let mut scenes = self.scenes.lock().unwrap_or_else(|e| e.into_inner());
        scenes.insert(0, (key, items.clone()));
        scenes.truncate(4);
        Ok((recipe, items, key))
    }

    /// One asset at the origin, for questions about the asset itself.
    fn one(&self, root: &Path, rel: &str, name: &str) -> Result<Item, Value> {
        let (recipe, out, _) = self.build(root, rel, &[name.to_string()])?;
        let o = out.first().ok_or_else(|| fail(format!("{name} is not an asset of {rel} (or has no done())")))?;
        Ok(Item::new(name, &o.built, recipe.assets.iter().find(|a| a.name == name), &relay_mesh::math::Xf::IDENTITY, None))
    }

    fn op_query(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "recipe").ok_or_else(|| fail("query needs recipe"))?;
        let q = req.get("q").ok_or_else(|| fail("query needs q, such as {\"bbox\": \"SM_X\"}"))?;
        if let Some(n) = q.get("bbox").and_then(Value::as_str) {
            // From the built report: no tree to build for a size.
            let (_, out, _) = self.build(root, rel, &[n.to_string()])?;
            let o = out.first().ok_or_else(|| fail(format!("{n} is not an asset of {rel} (or has no done())")))?;
            let r = &o.built.report;
            let r4 = |v: [f32; 3]| v.map(|x| (x * 1e4).round() / 1e4);
            let size: [f32; 3] = std::array::from_fn(|k| r.bbox_max[k] - r.bbox_min[k]);
            let center: [f32; 3] = std::array::from_fn(|k| (r.bbox_max[k] + r.bbox_min[k]) / 2.);
            return Ok(json!({"bbox": {"min": r4(r.bbox_min), "max": r4(r.bbox_max), "size": r4(size), "center": r4(center)}}));
        }
        if let Some([a, b]) = q.get("clearance").and_then(Value::as_array).map(|v| v.as_slice()).and_then(|v| <&[Value; 2]>::try_from(v).ok()) {
            let near = q.get("near").and_then(Value::as_f64).unwrap_or(0.01) as f32;
            let (_, items) = self.scene(root, rel)?;
            let find = |n: &Value| items.iter().find(|i| Some(i.asset.as_str()) == n.as_str() || Some(i.label.as_str()) == n.as_str());
            let (ia, ib) = (find(a).ok_or_else(|| fail(format!("{a} is not in the scene")))?, find(b).ok_or_else(|| fail(format!("{b} is not in the scene")))?);
            return Ok(json!({"clearance": query::clearance(ia, ib, near)}));
        }
        if let Some(v) = q.get("section").and_then(Value::as_array) {
            let (n, z) = (v.first().and_then(Value::as_str).ok_or_else(|| fail("section is [asset, z]"))?, v.get(1).and_then(Value::as_f64).ok_or_else(|| fail("section is [asset, z]"))?);
            return Ok(json!({"section": query::section(&self.one(root, rel, n)?, z as f32)}));
        }
        if let Some(r) = q.get("ray") {
            let (from, dir) = (r.get("from").and_then(v3).ok_or_else(|| fail("ray needs from [x,y,z]"))?, r.get("dir").and_then(v3).ok_or_else(|| fail("ray needs dir [x,y,z]"))?);
            let (recipe, items) = self.scene(root, rel)?;
            let max = r.get("max").and_then(Value::as_f64).map(|m| m as f32);
            return Ok(match query::ray(&items, from, dir, max.unwrap_or_else(|| query::across(&items, from))) {
                Some(hit) => json!({"ray": hit}),
                None => json!({"ray": null, "why": query::missed(&items, &recipe, max)}),
            });
        }
        if let Some(v) = q.get("height") {
            let Some([x, y]) = v.as_array().and_then(|a| Some([a.first()?.as_f64()? as f32, a.get(1)?.as_f64()? as f32])) else { return Err(fail("height is [x, y]: how high the topmost thing there is")) };
            let (recipe, items) = self.scene(root, rel)?;
            let top = items.iter().map(|i| i.bounds().1[2]).fold(f32::MIN, f32::max);
            return Ok(match query::ray(&items, [x, y, top + 1.], [0., 0., -1.], query::across(&items, [x, y, top + 1.])) {
                Some(hit) => json!({"height": hit.point[2], "on": hit}),
                None => json!({"height": null, "why": query::missed(&items, &recipe, None)}),
            });
        }
        if let Some(p) = q.get("at").and_then(v3) {
            let (recipe, items) = self.scene(root, rel)?;
            return Ok(query::nearest(&items, &recipe, "at", p, q.get("max").and_then(Value::as_f64).map(|m| m as f32)));
        }
        if q.get("layout").is_some() {
            let cfg = Self::config(root)?;
            let (recipe, items, key) = self.scene_keyed(root, rel)?;
            let gap = q.get("gap").and_then(Value::as_f64).map(|g| g as f32).or(cfg.layout.gap).unwrap_or(0.002);
            let memo = format!("{}|{gap}|{}", crate::cache::hex(&key), serde_json::to_string(&(&cfg.room, &cfg.layout)).unwrap_or_default());
            if let Some((k, v)) = self.layout.lock().unwrap_or_else(|e| e.into_inner()).as_ref() {
                if *k == memo {
                    return Ok(v.clone());
                }
            }
            let found = query::layout(&items, cfg.room.as_ref().map(|r| (r.min, r.max)), gap, &|n| cfg.layout.embeds(n));
            let v = json!({"placed": if recipe.placed.is_empty() && recipe.falls.is_empty() && recipe.place.is_none() { 0 } else { items.len() }, "ok": found.is_empty(), "findings": found});
            *self.layout.lock().unwrap_or_else(|e| e.into_inner()) = Some((memo, v.clone()));
            return Ok(v);
        }
        if let Some(p) = q.get("physics") {
            use crate::physics::{ask, place, thing::Made};
            if let Some(n) = p.as_str() {
                let made = Made { mass: q.get("mass").and_then(Value::as_f64), of: q.get("made_of").and_then(Value::as_str).map(str::to_string) };
                let (recipe, out, _) = self.build(root, rel, &[n.to_string()])?;
                if recipe.figures.iter().any(|f| f.name == n) {
                    return Err(fail(format!("{n} has bones: rig says what its bodies weigh once a clip has c.ragdoll()")));
                }
                let o = out.first().ok_or_else(|| fail(format!("{n} is not an asset of {rel} (or has no done())")))?;
                return Ok(json!({"physics": ask::thing(&o.built, &made)}));
            }
            // The level: where all came to rest, and whether it stays so.
            let (recipe, out, _) = self.build(root, rel, &[])?;
            let level = self.level(root, &recipe)?;
            if level.placed.is_empty() {
                return Err(fail("the recipe places nothing: {\"physics\": \"SM_X\"} asks of one asset, put() or physics.pile() make a level"));
            }
            let get = |n: &str| out.iter().find(|o| o.name == n).map(|o| o.built.clone());
            let mut v = json!({"physics": place::holds(&level.placed, &recipe, &get, q.get("seconds").and_then(Value::as_f64).unwrap_or(3.).clamp(0.1, 30.))});
            if q.get("places") == Some(&json!(true)) {
                v["places"] = json!(level.placed.iter().map(|p| json!([p.mesh, p.at, p.rot])).collect::<Vec<_>>());
            }
            return Ok(v);
        }
        if let Some(a) = self.measure(root, rel, q) {
            return a;
        }
        Err(fail(format!("q is one of bbox, clearance, section, ray, at, layout, physics, and of parts: {}", crate::review::measure::QUESTIONS)))
    }

    fn op_where(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "recipe").ok_or_else(|| fail("where needs recipe"))?;
        let p = req.get("point").and_then(v3).ok_or_else(|| fail("where needs point [x,y,z]"))?;
        let (recipe, items) = self.scene(root, rel)?;
        Ok(query::nearest(&items, &recipe, "where", p, req.get("max").and_then(Value::as_f64).map(|m| m as f32)))
    }

    fn op_view(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "recipe").ok_or_else(|| fail("view needs recipe"))?;
        let name = s(req, "asset").ok_or_else(|| fail("view needs asset"))?;
        if let Some(fx) = self.effect_named(root, rel, Some(name))? {
            return self.effect_look(root, rel, &fx, req, false);
        }
        let said = req.get("overlay").cloned().unwrap_or(Value::Null);
        let show: Option<Show> = serde_json::from_value(said.clone()).ok();
        let overlay: Overlay = if show.is_some() || said.is_null() { Overlay::Materials } else { serde_json::from_value(said.clone()).map_err(|_| fail(format!("overlay is materials, wear, dirt or parts; of what texture() paints also {}", crate::tex::shot::SHOWS)))? };
        let views: Views = serde_json::from_value(req.get("views").cloned().unwrap_or(json!("sheet"))).map_err(|_| fail("views is sheet, front, side, top or solid"))?;
        let size = req.get("size").and_then(Value::as_u64).unwrap_or(768).clamp(64, 2048) as u32;
        let cam = req.get("turn").and_then(Value::as_f64).map(|t| (t as f32, req.get("tilt").and_then(Value::as_f64).unwrap_or(25.) as f32));
        let (recipe, out, _) = self.build(root, rel, &[name.to_string()])?;
        let mut eye = Eye { zoom: req.get("zoom").and_then(Value::as_f64).unwrap_or(1.).clamp(0.1, 200.) as f32, at: req.get("at").and_then(v3), ..Eye::default() };
        if let Some((turn, tilt)) = cam {
            (eye.turn, eye.tilt) = (turn, tilt);
        }
        if let Some(t) = recipe.tiles.iter().find(|t| t.name == name) {
            let (m, _) = self.engine.tile(t);
            let slab = crate::tex::shot::slab(&m, t.metres as f32);
            return self.textured(root, req, &slab, &[], show.unwrap_or(Show::Textured), if req.get("views").is_some() { views } else if cam.is_some() { Views::Solid } else { Views::Top }, size, eye);
        }
        if recipe.figures.iter().any(|f| f.name == name) {
            let left = RefCell::default();
            let made = self.body(root, &recipe, name, &Want::Still, &left)?;
            let f = made.figure;
            if f.maps.is_none() || !(said.is_null() || show.is_some()) {
                return Err(fail(format!("{name} has bones: film shows it (path={rel:?}, figure={name:?})")));
            }
            let mut v = self.textured(root, req, &standing(&f), &made.stuffs, show.unwrap_or(Show::Textured), views, size, eye)?;
            left.borrow().say(&mut v);
            return Ok(v);
        }
        let o = out.first().ok_or_else(|| fail(format!("{name} is not an asset of {rel}")))?;
        if let Some(show) = show.or((said.is_null() && (o.built.finished.maps.is_some() || !o.built.stuffs.is_empty())).then_some(Show::Textured)) {
            if o.built.finished.maps.is_none() && (o.built.stuffs.is_empty() || show != Show::Textured) {
                return Err(fail(format!("{name} has no pictures: a.texture(mats={{...}}) before done() makes them")));
            }
            return self.textured(root, req, &o.built.finished, &o.built.stuffs, show, views, size, eye);
        }
        let t = Instant::now();
        let sheet = view::picture(&o.built.finished, overlay, views, size, cam);
        let draw_ms = t.elapsed().as_secs_f64() * 1e3;
        let t = Instant::now();
        let png = view::png(&sheet);
        let encode_ms = t.elapsed().as_secs_f64() * 1e3;
        let rel_out = format!(".relay-art/views/{name}.{}.png", serde_json::to_value(overlay).ok().and_then(|v| v.as_str().map(str::to_string)).unwrap_or_default());
        let path = inside(root, &rel_out)?;
        write_atomic(&path, &png).map_err(|e| fail(format!("{rel_out}: {e}")))?;
        let mut v = json!({"asset": name, "path": rel_out, "width": sheet.width, "height": sheet.height, "tokens": view::tokens(&sheet), "tris": o.built.report.triangles, "panes": sheet.panes, "draw_ms": round2(draw_ms), "encode_ms": round2(encode_ms)});
        if req.get("inline") == Some(&json!(true)) {
            use base64_lite::encode;
            v["png_base64"] = json!(encode(&png));
        }
        Ok(v)
    }

    /// A picture of a painted model, or of its pictures.
    #[allow(clippy::too_many_arguments)]
    fn textured(&self, root: &Path, req: &Value, f: &crate::finish::Finished, stuffs: &[crate::tex::stuff::Stuff], show: Show, views: Views, size: u32, eye: Eye) -> Answer {
        use crate::tex::shot;
        let t = Instant::now();
        let sheet = match show {
            Show::Textured | Show::Clay | Show::Checker => shot::lit(f, stuffs, show, if eye.at.is_some() && req.get("views").is_none() { Views::Solid } else { views }, size, eye),
            Show::Uv => shot::layout(f, size),
            _ => shot::maps(f.maps.as_ref().ok_or_else(|| fail("it has no pictures"))?, show, size).map_err(fail)?,
        };
        let draw_ms = t.elapsed().as_secs_f64() * 1e3;
        let png = view::png(&sheet);
        let kind = serde_json::to_value(show).ok().and_then(|v| v.as_str().map(str::to_string)).unwrap_or_default();
        let rel_out = format!(".relay-art/views/{}.{kind}.png", f.name);
        write_atomic(&inside(root, &rel_out)?, &png).map_err(|e| fail(format!("{rel_out}: {e}")))?;
        let mut v = json!({"asset": f.name, "path": rel_out, "width": sheet.width, "height": sheet.height, "tokens": view::tokens(&sheet), "panes": sheet.panes, "draw_ms": round2(draw_ms)});
        if req.get("inline") == Some(&json!(true)) {
            v["png_base64"] = json!(base64_lite::encode(&png));
        }
        Ok(v)
    }

    fn op_export(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "recipe").ok_or_else(|| fail("export needs recipe"))?;
        let dir = s(req, "dir").ok_or_else(|| fail("export needs dir, inside the worktree"))?;
        // What it was: every failing check waived at once, in silence.
        let force = req.get("force") == Some(&json!(true));
        let accepted = accept::read(req)?;
        let godot = match s(req, "engine").unwrap_or("unreal") {
            "unreal" => false,
            "godot" => true,
            o => return Err(fail(format!("engine is \"unreal\" or \"godot\", not {o:?}"))),
        };
        let cfg = Self::config(root)?;
        // Where it goes is known before anything is built: a wrong folder costs no build.
        inside(root, dir)?;
        let (recipe, out, _) = self.build(root, rel, &names(req, "assets"))?;
        let mut faults: Vec<accept::Fault> = out.iter().flat_map(|o| {
            let c = check(&o.built, recipe.assets.iter().find(|a| a.name == o.name), cfg.rules_for(&o.name));
            accept::faults(&o.name, None, &serde_json::to_value(&c.findings).unwrap_or_default())
        }).collect();
        let bodies = self.bodies(root, &recipe, &names(req, "assets"))?;
        faults.extend(bodies.iter().flat_map(|m| accept::figure_faults(&self.measured(m))));
        faults.extend(self.brief_faults(root, rel, &names(req, "assets"))?);
        let sifted = accept::sift(faults, &accepted);
        if !sifted.left.is_empty() {
            return Err(sifted.refusal(force));
        }
        let target = inside(root, dir)?;
        std::fs::create_dir_all(&target).map_err(|e| fail(format!("{dir}: {e}")))?;
        // Every file written under a temporary name first, then all moved in at once.
        // Files that failed to be moved in are removed again, however the export ends.
        let mut staged = Staged(Vec::new());
        let mut stage = |name: &str, bytes: &[u8]| {
            // What lies there already, to the byte, stays: nobody has to look at it again.
            if std::fs::metadata(target.join(name)).is_ok_and(|m| m.len() == bytes.len() as u64) && std::fs::read(target.join(name)).is_ok_and(|b| b == bytes) { return Ok(()) }
            let tmp = target.join(format!(".{name}.{}.tmp", crate::cache::unlike()));
            std::fs::write(&tmp, bytes).map_err(|e| fail(format!("{}: {e}", tmp.display())))?;
            staged.0.push((tmp, target.join(name)));
            Ok::<_, Value>(())
        };
        let only = names(req, "assets");
        let tiles: Vec<(&crate::tex::Tile, Arc<crate::tex::Maps>)> = recipe.tiles.par_iter().filter(|t| only.is_empty() || only.contains(&t.name)).map(|t| (t, self.engine.tile(t).0)).collect();
        // For Godot, what its importer does not read goes beside the models (`crate::godot`).
        let mut kit = godot.then(|| crate::godot::Kit::new(&target, rel));
        if let Some(kit) = &mut kit {
            tiles.iter().for_each(|(t, m)| kit.tile(&t.name, m, t.metres));
        }
        let mut wears: std::collections::HashMap<String, Value> = Default::default();
        let lod = |name: &str, i: usize| format!("{name}_LOD{}.glb", i + 1);
        for o in &out {
            let lods = || o.built.lods.iter().enumerate().map(|(i, (_, b))| (lod(&o.name, i), b.clone())).collect::<Vec<_>>();
            match &mut kit {
                None => {
                    stage(&format!("{}.glb", o.name), &o.built.glb)?;
                    for (name, bytes) in lods() { stage(&name, &bytes)? }
                }
                Some(kit) => {
                    let whole = o.at.and_then(|_| o.name.rsplit_once("_S")).map(|w| w.0);
                    let (files, w) = kit.model(&crate::godot::Model { name: &o.name, glb: o.built.glb.clone(), lods: lods(), maps: o.built.finished.maps.as_deref(), whole, figure: None });
                    for (name, bytes) in files { stage(&name, &bytes)? }
                    wears.insert(o.name.clone(), w);
                }
            }
        }
        let mut strands: std::collections::HashMap<String, Value> = Default::default();
        for m in &bodies {
            let n = &m.figure.name;
            let lods = m.lods.iter().enumerate().map(|(i, l)| (lod(n, i), crate::rig::glb::write(l))).collect::<Vec<_>>();
            let glb = crate::rig::glb::write(&m.figure);
            match &mut kit {
                None => {
                    stage(&format!("{n}.glb"), &glb)?;
                    for (name, bytes) in lods { stage(&name, &bytes)? }
                    if let Some((bytes, said)) = crate::groom::abc::written(&m.figure) {
                        let file = format!("{n}_Groom.abc");
                        stage(&file, &bytes)?;
                        let mut said = said;
                        said["file"] = json!(file);
                        if let Some(bytes) = crate::groom::abc::guides(&m.figure) {
                            let file = format!("{n}_Guides.glb");
                            stage(&file, &bytes)?;
                            said["guides"] = json!({"file": file});
                        }
                        strands.insert(n.clone(), said);
                    }
                }
                Some(kit) => {
                    let sockets = recipe.figures.iter().filter(|f| f.name == *n).flat_map(|f| &f.bones).filter(|b| b.socket).map(|b| b.name.as_str()).filter(|b| m.figure.joint(b).is_some()).collect();
                    let (files, w) = kit.model(&crate::godot::Model { name: n, glb, lods, maps: m.figure.maps.as_deref(), whole: None, figure: Some((&m.figure, sockets)) });
                    for (name, bytes) in files { stage(&name, &bytes)? }
                    wears.insert(n.clone(), w);
                }
            }
        }
        // Pictures that go beside their models, and those that repeat. In Godot a model's sparser versions and its
        // pieces wear them too, so there they are all files.
        let mut pictures: Vec<(String, &crate::tex::Maps)> = Vec::new();
        let painted = out.iter().map(|o| &o.built.finished.maps).chain(bodies.iter().map(|m| &m.figure.maps));
        pictures.extend(painted.flatten().flat_map(|m| m.all()).filter(|m| godot || m.out != crate::tex::Out::Glb).map(|m| (format!("T_{}", crate::tex::bare(&m.material)), m)));
        pictures.extend(tiles.iter().map(|(t, m)| (t.name.clone(), &**m)));
        let mut pictured = serde_json::Map::new();
        for (i, (stem, m)) in pictures.iter().enumerate() {
            // A lamp hung on a body has the pictures of the lamp by itself.
            if let Some((_, o)) = pictures[..i].iter().find(|(s, _)| s == stem) {
                let same = o.files.len() == m.files.len() && o.files.iter().zip(&m.files).all(|(a, b)| a.0 == b.0 && (Arc::ptr_eq(&a.1, &b.1) || a.1 == b.1));
                if same { continue }
                return Err(fail(format!("two models would both write {stem}_*.png with other pictures in them: give one another name, SM_X and SK_X are both X to a picture")));
            }
            let mut all = Vec::new();
            for (end, bytes) in m.beside(godot) {
                let name = format!("{stem}_{end}");
                stage(&name, &bytes)?;
                if let Some(kit) = &mut kit { kit.picture(&name) }
                all.push(name);
            }
            pictured.insert(stem.clone(), json!({"files": all, "size": m.size, "material": m.material, "green": if godot { crate::tex::Green::Godot } else { m.green }}));
        }
        let mut lands = Vec::new();
        for (name, land) in recipe.lands.iter().filter(|l| only.is_empty() || only.contains(&l.0)) {
            let (files, said) = crate::world::land::written(name, land).map_err(|e| fail(format!("{name}: {e}")))?;
            for (file, bytes) in files { stage(&file, &bytes)? }
            lands.push(said);
        }
        // Effects: the pictures they are made of, and in numbers what the game's particles are to be.
        let mut effects = Vec::new();
        if !godot {
            let mut had = std::collections::HashSet::new();
            for e in recipe.effects.iter().filter(|e| only.is_empty() || only.contains(&e.name)) {
                let ask = crate::fx::FxAsk::read(&Value::Object(e.ask.clone()), &e.name).map_err(fail)?;
                let (mut v, pictures) = crate::fx::maps::written(&ask);
                let cm = |x: f32| (x as f64 * 1e4).round() / 1e4;
                let seats = crate::fx::seats::seats(&ask, out.iter().map(|o| {
                    let (mesh, asset) = (&o.built.finished.mesh, recipe.assets.iter().find(|a| a.name == o.name));
                    // Painted, it has one material; what each part of it was made of is in the recipe.
                    let (mats, of) = match (asset, mesh.u32s("part")) {
                        (Some(a), Some(part)) => { let mats = crate::build::slots(a); let of = part.iter().map(|p| a.parts.get(*p as usize).map_or(u32::MAX, |p| crate::build::slot_of(&mats, p)[0])).collect(); (mats, of) }
                        _ => (o.built.finished.mats.clone(), mesh.u32s("mat").unwrap_or_default().to_vec()),
                    };
                    (o.name.as_str(), mesh, mats, of)
                }));
                if !seats.is_empty() { v["seats"] = json!(seats.iter().map(|s| s.map(|p| p.map(cm))).collect::<Vec<_>>()) }
                for (file, bytes) in pictures { if had.insert(file.clone()) { stage(&file, &bytes)? } }
                effects.push(v);
            }
        }
        let source_hash = blake3::hash(Self::read_recipe(root, rel)?.1.as_bytes()).to_hex().to_string();
        let mut manifest = json!({
            "recipe": rel,
            "recipe_hash": source_hash,
            "engine": crate::cache::ENGINE_VERSION,
            "for": if godot { "godot" } else { "unreal" },
            "assets": out.iter().map(|o| {
                let mut v = json!({"asset": o.name, "file": format!("{}.glb", o.name), "key": crate::cache::hex(&o.built.key), "tris": o.built.report.triangles, "ucx": o.built.finished.collision.len()});
                if !o.built.lods.is_empty() {
                    v["lods"] = json!(o.built.lods.iter().enumerate().map(|(i, (n, _))| json!({"file": format!("{}_LOD{}.glb", o.name, i + 1), "tris": n})).collect::<Vec<_>>());
                }
                needed(&mut v, &o.built.stuffs, &o.built.finished.mats);
                if let Some(w) = wears.get(&o.name) { v["wears"] = w.clone() }
                // Where a broken piece stood in the whole, to put it back there.
                if let Some(at) = o.at {
                    v["at"] = json!(at.map(|x| (x * 1e5).round() / 1e5));
                }
                if let Some(a) = sifted.of(&o.name) {
                    v["accepted"] = a;
                }
                v
            }).collect::<Vec<_>>(),
        });
        if !bodies.is_empty() {
            manifest["figures"] = json!(bodies.iter().map(|m| {
                let f = &m.figure;
                let own = f.unhaired();
                let mut v = json!({"figure": f.name, "file": format!("{}.glb", f.name), "key": crate::cache::hex(&m.key), "bones": f.joints.len(), "tris": f.mesh.faces(), "clips": f.clips.iter().map(|c| {
                    let mut v = json!({"name": c.name, "seconds": c.length(), "loop": c.looped});
                    let m = crate::rig::motion::measure(&own, c);
                    if let Some(g) = m.ground_speed { v["ground_speed"] = json!(g); }
                    if let Some(g) = m.goes { v["goes"] = json!(g); }
                    if let Some(g) = m.turn_rate { v["turn_rate"] = json!(g); }
                    // For the game's sounds and sparks: what struck what, when, where and how hard.
                    if !c.physics.hits.is_empty() { v["hits"] = json!(c.physics.hits); }
                    if !c.physics.broke.is_empty() { v["broke"] = json!(c.physics.broke.iter().map(|b| json!({"what": b.0, "t": b.1, "into": b.2})).collect::<Vec<_>>()); }
                    let told = crate::rig::watch::events(f, c);
                    if !told.is_empty() { v["events"] = json!(told); }
                    v
                }).collect::<Vec<_>>()});
                // Whom its movement is owed to: their licence wants them named where the game names anybody.
                let owed = crate::rig::taken::owed(f);
                if !owed.is_empty() { v["credits"] = json!(owed) }
                if !m.lods.is_empty() {
                    v["lods"] = json!(m.lods.iter().enumerate().map(|(i, l)| json!({"file": format!("{}_LOD{}.glb", f.name, i + 1), "tris": l.mesh.faces()})).collect::<Vec<_>>());
                }
                if let Some(c) = crate::mech::collision(f) { v["collision"] = c }
                needed(&mut v, &m.stuffs, &f.mats);
                // Its hair by the strand, for the engine's own groom; the strips in its .glb are for where that is off.
                if let Some(s) = strands.get(&f.name) { v["strands"] = s.clone() }
                if let Some(w) = wears.get(&f.name) { v["wears"] = w.clone() }
                if !f.blend.is_empty() {
                    v["blend_spaces"] = json!(f.blend.iter().map(|(name, all)| json!({"name": format!("{name}Locomotion"), "axes": {"direction": [-180, 180], "speed": [0, all.iter().map(|s| s.speed).fold(0., f64::max)]}, "units": "degrees to its right, metres a second", "sync": "all in step: a left foot lands at the start of each", "samples": all})).collect::<Vec<_>>());
                }
                // The clips move them already; this is for a game that would rather move them itself.
                if !f.chains.is_empty() {
                    v["swing"] = json!({"chains": f.chains, "body": crate::rig::swing::limbs(f)});
                }
                // Its body as bodies and joints with weights and limits, for the engine's own ragdoll.
                if !f.clips.iter().any(|c| c.physics.whole()) {
                    if let Some(s) = crate::physics::flesh::said(f) { v["ragdoll"] = json!(s); }
                }
                if let Some(a) = sifted.of(&f.name) {
                    v["accepted"] = a;
                }
                v
            }).collect::<Vec<_>>());
        }
        if !pictured.is_empty() {
            manifest["textures"] = json!(pictured);
        }
        if !lands.is_empty() {
            manifest["landscapes"] = json!(lands);
        }
        if !effects.is_empty() {
            manifest["effects"] = json!(effects);
        }
        let level = self.level(root, &recipe)?;
        if !level.placed.is_empty() {
            manifest["placed"] = json!(level.placed.iter().map(|p| json!({"asset": p.mesh, "at": p.at, "rot": p.rot, "kind": p.kind, "props": p.props, "unreal": crate::place::out::there(p.at, p.rot)})).collect::<Vec<_>>());
        }
        // Materials that are laid on by rule, and water: a file has only their plain colour, the engine's own material is made from this.
        let worn: std::collections::BTreeSet<&String> = out.iter().flat_map(|o| &o.built.finished.mats).chain(bodies.iter().flat_map(|m| &m.figure.mats)).collect();
        for (list, all) in [("covers", recipe.covers.iter().filter(|c| worn.contains(&c.name)).map(crate::tex::cover::Cover::said).collect::<Vec<_>>()), ("waters", recipe.waters.iter().filter(|w| worn.contains(&w.name)).map(|w| json!(w)).collect())] {
            if !all.is_empty() { manifest[list] = json!(all) }
        }
        if let Some(place) = recipe.place.as_ref().filter(|_| only.is_empty() && !godot) {
            let name: String = Path::new(rel).file_stem().unwrap_or_default().to_string_lossy().split(|c: char| !c.is_ascii_alphanumeric()).filter(|w| !w.is_empty()).map(|w| w[..1].to_uppercase() + &w[1..]).collect();
            let low = out.iter().find(|o| o.name == place.land).map_or(0., |o| o.built.finished.mesh.positions.iter().map(|p| p[2]).fold(f32::MAX, f32::min));
            let before: Value = std::fs::read(target.join("manifest.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
            let had = before["scenes"].as_array().into_iter().flatten().find(|e| e["scene"] == *name && e["sky"]["file"].as_str().is_some_and(|f| target.join(f).is_file()));
            let (files, said) = crate::place::out::written(&name, place, &level, low, &out.iter().map(|o| (o.name.clone(), crate::place::out::lamps(&o.built.finished.mesh, &crate::gltf::glows(&o.built.glb)))).collect(), had).map_err(fail)?;
            for (file, bytes) in files { stage(&file, &bytes)? }
            manifest["scenes"] = json!([said]);
        }
        // What this folder held: what other recipes put there stays, each saying whose it is; of this one a
        // partial export keeps the entries it did not make, and a whole one removes the files it made last
        // time and not now.
        let mut removed = Vec::new();
        if let Some(mut before) = std::fs::read(target.join("manifest.json")).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).filter(|m| m["for"] == manifest["for"] || m["recipe"] == rel) {
            let whose = before["recipe"].as_str().unwrap_or("").to_string();
            let own = |e: &Value| e["recipe"].as_str().unwrap_or(&whose) == rel;
            let shared = whose != rel || LISTS.iter().any(|l| before[l.0].as_array().into_iter().flatten().any(|e| !own(e)));
            let mine = |e: &mut Value| if shared && e["recipe"].is_null() { e["recipe"] = json!(rel) };
            for (list, key) in LISTS {
                let mut fresh: Vec<Value> = manifest[list].as_array().cloned().unwrap_or_default();
                fresh.iter_mut().for_each(mine);
                let mut kept: Vec<Value> = before[list].as_array().into_iter().flatten().filter(|e| if own(e) { !key.is_empty() && !only.is_empty() } else { true }).filter(|e| key.is_empty() || !fresh.iter().any(|n| n[key] == e[key])).cloned().collect();
                kept.iter_mut().filter(|e| e["recipe"].is_null() && whose != rel).for_each(|e| e["recipe"] = json!(whose));
                kept.extend(fresh);
                if !kept.is_empty() { manifest[list] = json!(kept) }
            }
            let mut fresh = manifest["textures"].as_object().cloned().unwrap_or_default();
            fresh.values_mut().for_each(mine);
            for (name, t) in before["textures"].as_object().into_iter().flatten().filter(|(_, t)| !own(t) || !only.is_empty()) {
                if !fresh.contains_key(name) {
                    let mut t = t.clone();
                    if t["recipe"].is_null() && whose != rel { t["recipe"] = json!(whose) }
                    fresh.insert(name.clone(), t);
                }
            }
            if !fresh.is_empty() { manifest["textures"] = Value::Object(fresh) }
            if only.is_empty() {
                for (list, _) in LISTS {
                    if let Some(l) = before[list].as_array_mut() { l.retain(own) }
                }
                if let Some(t) = before["textures"].as_object_mut() { t.retain(|_, t| own(t)) }
                let now = made_files(&manifest);
                for f in made_files(&before) {
                    if !now.contains(&f) && plain_file(&f) && std::fs::remove_file(target.join(&f)).is_ok() {
                        removed.push(f);
                    }
                }
            }
        }
        if let Some(kit) = &mut kit {
            let (write, gone, list) = kit.done(only.is_empty());
            for (name, bytes) in write { stage(&name, &bytes)? }
            // What Godot was told of a file goes with it.
            for f in removed.clone() { let _ = std::fs::remove_file(target.join(format!("{f}.import"))); }
            for f in gone {
                if plain_file(&f) && std::fs::remove_file(target.join(&f)).is_ok() { removed.push(f) }
            }
            manifest["beside"] = list;
        }
        for (tmp, fin) in &staged.0 {
            std::fs::rename(tmp, fin).map_err(|e| fail(format!("{}: {e}", fin.display())))?;
        }
        write_atomic(&target.join("manifest.json"), serde_json::to_string_pretty(&manifest).unwrap_or_default().as_bytes()).map_err(|e| fail(e.to_string()))?;
        let pictures = (!pictured.is_empty()).then(|| pictured.values().flat_map(|p| p["files"].as_array().cloned().unwrap_or_default()).collect::<Vec<_>>());
        let mut v = json!({"dir": dir, "written": out.len() + bodies.len(), "pictures": pictures, "assets": out.iter().map(|o| &o.name).chain(bodies.iter().map(|m| &m.figure.name)).collect::<Vec<_>>()});
        if !lands.is_empty() {
            v["landscapes"] = json!(lands);
        }
        if let Some(scene) = manifest["scenes"].as_array().and_then(|s| s.iter().find(|s| s["recipe"].is_null() || s["recipe"] == rel)) {
            v["scene"] = json!({"name": scene["scene"], "puts": level.placed.len(), "copies": scene["copies"].as_array().into_iter().flatten().map(|c| (c["asset"].as_str().unwrap_or("").to_string(), c["n"].clone())).collect::<serde_json::Map<_, _>>(), "sky": scene["sky"]["file"]});
        }
        if !effects.is_empty() {
            v["effects"] = json!(effects.iter().map(|e| &e["effect"]).collect::<Vec<_>>());
            let slow: Vec<Value> = effects.iter().filter(|e| e["findings"].is_array()).map(|e| json!({"effect": e["effect"], "findings": e["findings"]})).collect();
            if !slow.is_empty() { v["effects_findings"] = json!(slow) }
        } else if godot && !recipe.effects.is_empty() {
            v["effects"] = json!("made in the game for Unreal alone; for Godot, art_effect writes a flipbook of fire, smoke or water");
        }
        if !removed.is_empty() {
            v["removed"] = json!(removed);
        }
        if let Some(kit) = &kit {
            v["godot"] = json!(match crate::godot::project(root, &target) {
                Some(p) => format!("nothing to set by hand: the project's next import (the editor, or godot --headless --path {} --import) gives each model its materials, collision, clips with their events, and body", p.strip_prefix(root).ok().filter(|p| !p.as_os_str().is_empty()).unwrap_or(Path::new(".")).display()),
                None => "copy the whole folder into the project, its .import files too; there is nothing to set by hand there. Exported straight into a project, what is changed there is kept".into(),
            });
            if !kit.kept.is_empty() {
                v["kept"] = json!(kit.kept);
                v["kept_why"] = json!("changed since they were exported, so left as they are; delete one to have the recipe's again");
            }
            // Said rather than left out in silence.
            let mut notes = kit.notes.clone();
            if recipe.place.is_some() { notes.push("the place itself (its copies, sky, fog and where things stand) goes to Unreal only; Godot gets its models".into()) }
            if !recipe.covers.is_empty() || !recipe.waters.is_empty() { notes.push("covers and water are Unreal materials; in Godot they are their plain colour".into()) }
            if !notes.is_empty() { v["notes"] = json!(notes) }
        }
        if !sifted.taken.is_empty() {
            v["accepted"] = json!(sifted.lines());
        }
        let made: Vec<&str> = out.iter().map(|o| o.name.as_str()).chain(bodies.iter().map(|m| m.figure.name.as_str())).collect();
        match accept::record(root, rel, &made, only.is_empty(), &sifted) {
            Ok(passes) if passes.is_empty() => {}
            Ok(passes) => v["accepted_before_passes_now"] = json!(passes),
            Err(e) => v["note"] = json!(format!("the files are written, but what was accepted is not recorded for ue_film: {}", e["error"]["message"].as_str().unwrap_or(""))),
        }
        if !sifted.unused.is_empty() {
            v["accept_met_nothing"] = json!(sifted.unused);
        }
        if force {
            v["force"] = json!("does nothing any more: no check failed that accept did not name");
        }
        if let Some(hint) = (!godot).then(|| self.body_hint(root, rel, &bodies)).flatten() {
            v["skill"] = json!(hint);
        }
        Ok(v)
    }

    /// A recipe's figure, by name or the only one.
    pub(crate) fn made(&self, root: &Path, rel: &str, name: Option<&str>, want: &Want, left: &RefCell<Left>) -> Result<Arc<crate::rig::Figure>, Value> {
        let (_, text) = Self::read_recipe(root, rel)?;
        let recipe = self.engine.recipe(rel, &text).map_err(|e| json!({"ok": false, "error": e}))?;
        let all: Vec<&str> = recipe.figures.iter().map(|f| f.name.as_str()).collect();
        let name = match name {
            Some(n) if all.contains(&n) => n,
            None if all.len() == 1 => all[0],
            _ if all.is_empty() => return Err(fail(format!("{rel} makes no Figure to convert; export writes its assets as .glb files, and render takes them by name"))),
            _ => return Err(fail(format!("name one with figure: {}", all.join(", ")))),
        };
        Ok(self.body(root, &recipe, name, want, left)?.figure)
    }

    fn op_diff(&self, root: &Path, req: &Value) -> Answer {
        let (a, b) = (s(req, "a").ok_or_else(|| fail("diff needs a and b"))?, s(req, "b").ok_or_else(|| fail("diff needs a and b"))?);
        // One recipe against its last snapshot, or as git has it.
        if a == "HEAD" || a == "snap" || b == "HEAD" || b == "snap" {
            let (rel, with) = if a == "HEAD" || a == "snap" { (b, a) } else { (a, b) };
            return self.since(root, rel, if with == "snap" { "last" } else { with }, &[]);
        }
        let (_, oa, _) = self.build(root, a, &[])?;
        let (_, ob, _) = self.build(root, b, &[])?;
        let mut rows = Vec::new();
        let mut names: Vec<&str> = oa.iter().chain(&ob).map(|o| o.name.as_str()).collect();
        names.sort_unstable();
        names.dedup();
        for n in names {
            let (x, y) = (oa.iter().find(|o| o.name == n), ob.iter().find(|o| o.name == n));
            let row = match (x, y) {
                (Some(x), Some(y)) if x.built.key == y.built.key => continue,
                (Some(x), Some(y)) => {
                    let (rx, ry) = (&x.built.report, &y.built.report);
                    json!({"asset": n, "change": "changed", "tris": [rx.triangles, ry.triangles], "bbox_min": [rx.bbox_min, ry.bbox_min], "bbox_max": [rx.bbox_max, ry.bbox_max], "volume": [round2(rx.volume * 1e6) / 1e6, round2(ry.volume * 1e6) / 1e6]})
                }
                (Some(_), None) => json!({"asset": n, "change": "removed"}),
                (None, Some(_)) => json!({"asset": n, "change": "added"}),
                (None, None) => continue,
            };
            rows.push(row);
        }
        let mut v = json!({"a": a, "b": b, "changed": rows});
        if req.get("picture") == Some(&json!(true)) {
            if let Some((x, y)) = rows.iter().find(|r| r["change"] == "changed").and_then(|r| r["asset"].as_str()).and_then(|n| Some((oa.iter().find(|o| o.name == n)?, ob.iter().find(|o| o.name == n)?))) {
                let size = req.get("size").and_then(Value::as_u64).unwrap_or(512) as u32;
                let (sa, sb) = (view::picture(&x.built.finished, Overlay::Materials, Views::Sheet, size, None), view::picture(&y.built.finished, Overlay::Materials, Views::Sheet, size, None));
                let (sheet, share) = view::compare(&sa, &sb);
                let rel_out = format!(".relay-art/views/{}.diff.png", x.name);
                write_atomic(&inside(root, &rel_out)?, &view::png(&sheet)).map_err(|e| fail(e.to_string()))?;
                v["picture"] = json!({"path": rel_out, "changed_pixels": round2(share as f64 * 100.) / 100., "tokens": view::tokens(&sheet)});
            }
        }
        Ok(v)
    }
}

/// Writes a file whole, then moves it into place, making its folder first.
pub fn write_atomic(path: &Path, bytes: &[u8]) -> std::io::Result<()> {
    if let Some(d) = path.parent() {
        std::fs::create_dir_all(d)?;
    }
    let tmp = path.with_extension(format!("tmp{}", crate::cache::unlike()));
    std::fs::write(&tmp, bytes)?;
    std::fs::rename(&tmp, path)
}

/// Base64 for inline pictures, without a dependency.
pub mod base64_lite {
    const T: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    pub fn encode(b: &[u8]) -> String {
        let mut s = String::with_capacity(b.len().div_ceil(3) * 4);
        for c in b.chunks(3) {
            let n = (c[0] as u32) << 16 | (*c.get(1).unwrap_or(&0) as u32) << 8 | *c.get(2).unwrap_or(&0) as u32;
            for k in 0..4 {
                if k <= c.len() {
                    s.push(T[(n >> (18 - 6 * k) & 63) as usize] as char);
                } else {
                    s.push('=');
                }
            }
        }
        s
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_fault_inside_a_call_is_answered_and_the_service_goes_on() {
        let s = Service::new(Engine::default());
        let a = s.handle(&json!({"op": "panic", "root": "/", "id": 7}));
        assert_eq!((a["ok"].as_bool(), a["panic"].as_bool(), a["id"].as_u64()), (Some(false), Some(true), Some(7)), "{a}");
        assert!(a["error"]["message"].as_str().unwrap().contains("asked to"), "{a}");
        assert_eq!(s.handle(&json!({"op": "ping"}))["pong"], true);
    }
}

//! `show`: what an agent puts before the person, in the Viewport tab of Relay's window. The tab
//! reads `.relay-art/viewport/state.json` in the chat's folder and draws the `.glb` files beside
//! it, each named by what it was made of. Nothing here draws or waits: a call writes a file or
//! two and says so in a line, one that shows what is shown already writes only what is said of it,
//! and what is shown follows its recipe by itself as that is built again.

use crate::gltf::{pack, y_up, Buf};
use crate::recipe::{Part, Recipe};
use crate::render::calls::within;
use crate::service::{fail, inside, write_atomic, Service};
use relay_mesh::math::{Xf, V3};
use relay_mesh::Mesh;
use serde::{Deserialize, Serialize};
use serde_json::{json, Map, Value};
use std::borrow::Cow;
use std::collections::HashMap;
use std::path::Path;
use std::sync::{Arc, Mutex, MutexGuard};

const FOLDER: &str = ".relay-art/viewport";
/// How many shown things stay within reach, and the most their files may hold together.
const STEPS: usize = 8;
const ROOM: u64 = 400 << 20;
/// Said to the name of a file, so that one another version wrote is written again.
const WRITTEN_BY: &str = "show 1";
const TAKES: &[&str] = &["path", "of", "title", "note", "clip", "time", "overlay", "turn", "tilt", "zoom", "at", "pins", "reference", "before"];
const OVERLAYS: &[&str] = &["lit", "clay", "wire", "normals", "checker", "parts", "colour", "rough", "metal", "bones"];

/// The topic `show` of art_spec.
pub const SHOW: &str = r#"art_show puts a model in the Viewport tab of the person's window: they turn it, play its clips, isolate and point at
parts, hold it against a reference or against what it was, and answer from there ("this part, line 14"). It returns no
picture to you: art_view, art_film and art_render do. Call it when there is something to see and at each real step.
After it, art_build, art_export and art_convert put the newest version there by themselves; do not call it again for that.
  path       a recipe, a .glb or an .fbx     of   an asset, figure or tile of the recipe, or a list of them
             left out: the scene as the recipe places it, or everything it makes side by side
  title, note   what it is, and one line on what to look at or what changed
  clip, time    the clip that plays; with time it stands still there
  overlay    lit (default), clay, wire, normals, checker, parts, colour, rough, metal or bones: they can change it
  turn, tilt, zoom, at   the camera, as art_view takes them; left out, all of it from three-quarter front
  pins       up to 24 of {"on": a part, or a bone for what it carries, "text": ...} or {"at": [x, y, z], "text": ...}: they stay on it as it moves
  reference  a PNG, JPEG or WebP in the worktree, shown beside it or laid over it
  before     true opens it held against the version before, with a slider; a .glb or another recipe is held against instead
{"path": "art/saint.star", "of": "Saint", "clip": "Walk", "note": "Pauldrons sit 1 cm lower", "reference": "art/ref/saint.png",
 "pins": [{"on": "hand_r", "text": "Grip closed on the hilt"}], "before": true}
The last eight stay there as steps. A part is named for its material and shape ("Oak box", its line beside it), a
figure's for its material; a name that is not there answers with the ones that are."#;

type Answer = Result<Value, Value>;

/// Everything shown, the newest last.
#[derive(Debug, Default, Serialize, Deserialize)]
struct State {
    v: u32,
    steps: Vec<Step>,
}

#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
#[serde(default)]
struct Step {
    id: u64,
    title: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    note: Option<String>,
    file: String,
    /// When its file last changed, in seconds since 1970.
    at: u64,
    from: From,
    #[serde(skip_serializing_if = "Option::is_none")]
    clip: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    time: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    overlay: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    camera: Option<Camera>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pins: Vec<Pin>,
    #[serde(skip_serializing_if = "Option::is_none")]
    reference: Option<String>,
    /// The file it was before this one.
    #[serde(skip_serializing_if = "Option::is_none")]
    before: Option<String>,
    /// Opens held against what it was before.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    compare: bool,
}

/// What a step is of, to be made again when it changes.
#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
#[serde(default)]
struct From {
    path: String,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    of: Vec<String>,
}

/// As `view` takes it; `at` as the file has it, Y up.
#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
#[serde(default)]
struct Camera {
    #[serde(skip_serializing_if = "Option::is_none")]
    turn: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    tilt: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    zoom: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    at: Option<V3>,
}

#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
#[serde(default)]
struct Pin {
    text: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    part: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    at: Option<V3>,
}

/// What can be named of a file that is shown.
struct Facts {
    parts: Vec<String>,
    clips: Vec<String>,
    /// Each bone with where it is.
    bones: Vec<String>,
    triangles: usize,
}

/// The last few files' facts: showing the same thing again, from elsewhere, reads nothing.
static KNOWN: Mutex<Vec<(String, Arc<Facts>)>> = Mutex::new(Vec::new());
/// The state is read, changed and written by one call at a time.
static WRITES: Mutex<()> = Mutex::new(());

fn hold<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|e| e.into_inner())
}

fn s<'a>(req: &'a Value, k: &str) -> Option<&'a str> {
    req.get(k).and_then(Value::as_str).map(str::trim).filter(|s| !s.is_empty())
}

/// A name that is not there, and the one that was probably meant.
fn no(what: &str, name: &str, have: &[&str]) -> Value {
    fail(match (crate::nearest(name, have), have.len()) {
        (Some(n), _) => format!("it has no {what} {name:?}; did you mean {n:?}?"),
        (None, 0) => format!("it has no {what}s, so none named {name:?}"),
        (None, 1..=40) => format!("it has no {what} {name:?}; it has {}", have.join(", ")),
        (None, n) => format!("it has no {what} {name:?}; it has {n}, the first {}", have[..40].join(", ")),
    })
}

fn point(v: &Value, what: &str) -> Result<V3, Value> {
    let read = v.as_array().filter(|a| a.len() == 3).and_then(|a| a.iter().map(|x| x.as_f64().filter(|x| x.abs() < 1e6)).collect::<Option<Vec<_>>>());
    read.map(|a| [a[0] as f32, a[1] as f32, a[2] as f32]).ok_or_else(|| fail(format!("{what} is a point in metres, Z up: [x, y, z]")))
}

fn cut(text: &str, most: usize) -> String {
    let text = text.split_whitespace().collect::<Vec<_>>().join(" ");
    if text.chars().count() <= most { text } else { text.chars().take(most - 1).chain(['…']).collect() }
}

impl Service {
    pub(crate) fn op_show(&self, root: &Path, req: &Value) -> Answer {
        let odd = |k: &&String| !matches!(k.as_str(), "op" | "root" | "write_roots" | "id") && !TAKES.contains(&k.as_str());
        if let Some(k) = req.as_object().and_then(|o| o.keys().find(odd)) {
            return Err(fail(match crate::nearest(k, TAKES) {
                Some(n) => format!("show has no {k:?}; did you mean {n:?}?"),
                None => format!("show has no {k:?}; it takes {}", TAKES.join(", ")),
            }));
        }
        let rel = s(req, "path").ok_or_else(|| fail("show needs path: a recipe, a .glb or an .fbx"))?;
        let from = From { path: plain(rel), of: names(req) };
        let mut step = Step { title: cut(s(req, "title").unwrap_or(&from.name()), 80), note: s(req, "note").map(|n| cut(n, 280)), from, ..Default::default() };
        if let Some(o) = s(req, "overlay") {
            step.overlay = Some(OVERLAYS.iter().find(|x| **x == o).ok_or_else(|| no("overlay", o, OVERLAYS))?.to_string()).filter(|o| o != "lit");
        }
        let n = |k: &str| req.get(k).and_then(Value::as_f64).filter(|x| x.is_finite());
        let camera = Camera { turn: n("turn"), tilt: n("tilt").map(|t| t.clamp(-89., 89.)), zoom: n("zoom").map(|z| z.clamp(0.1, 200.)), at: req.get("at").filter(|a| !a.is_null()).map(|a| point(a, "at").map(y_up)).transpose()? };
        step.camera = Some(camera).filter(|c| *c != Camera::default());
        if let Some(r) = s(req, "reference") {
            step.reference = Some(picture(root, r)?);
        }
        let made = self.shown_file(root, &step.from)?;
        let facts = made.facts(root)?;
        if let Some(c) = s(req, "clip") {
            let all: Vec<&str> = facts.clips.iter().map(String::as_str).collect();
            step.clip = Some(all.iter().find(|x| **x == c).or_else(|| all.iter().find(|x| x.eq_ignore_ascii_case(c))).ok_or_else(|| no("clip", c, &all))?.to_string());
        }
        step.time = n("time").map(|t| t.max(0.));
        step.pins = pins(req, &facts)?;
        let against = match req.get("before") {
            Some(Value::String(p)) if !p.trim().is_empty() => Some(self.shown_file(root, &From { path: plain(p), of: if crate::rig::calls::is_figure_file(p) { Vec::new() } else { step.from.of.clone() } })?),
            _ => None,
        };
        let asked = against.is_some() || req.get("before") == Some(&json!(true));
        made.write(root)?;
        if let Some(b) = &against {
            b.write(root)?;
        }

        let _one = hold(&WRITES);
        let mut state = State::read(root);
        step.file = made.file();
        let last = state.steps.last();
        let same = last.is_some_and(|l| l.from == step.from && l.file == step.file);
        step.id = last.map_or(1, |l| l.id + u64::from(!same));
        step.at = last.filter(|_| same).map_or_else(now, |l| l.at);
        let earlier = state.steps.iter().rev().find(|l| l.from == step.from);
        step.before = against.map(|b| b.file()).or_else(|| earlier.and_then(|l| if l.file == step.file { l.before.clone() } else { Some(l.file.clone()) })).filter(|b| *b != step.file);
        step.compare = asked && step.before.is_some();
        let mut v = json!({"shown": step.title, "step": step.id, "tris": facts.triangles});
        if !facts.clips.is_empty() && step.clip.is_none() {
            v["clips"] = json!(facts.clips);
        }
        if asked && step.before.is_none() {
            v["note"] = json!("nothing else of it was shown before, so there is no before to hold it against");
        }
        if last == Some(&step) {
            v["unchanged"] = json!(true);
            return Ok(v);
        }
        if same {
            state.steps.pop();
        }
        state.steps.push(step);
        state.write(root)?;
        Ok(v)
    }

    /// After a call that may have changed what is shown: the newest step is made again, and says
    /// what it was before. Costs a file that is not there when nothing is shown, and never fails
    /// the call it follows.
    pub(crate) fn shown_again(&self, root: &Path, req: &Value, answer: &mut Value) {
        let Some(last) = State::read(root).steps.pop() else { return };
        let of_this = [s(req, "recipe"), s(req, "path")].into_iter().flatten().any(|p| plain(p) == last.from.path);
        if !of_this && !crate::rig::calls::is_figure_file(&last.from.path) {
            return;
        }
        let Ok(made) = self.shown_file(root, &last.from) else { return };
        if made.file() == last.file || made.write(root).is_err() {
            return;
        }
        let _one = hold(&WRITES);
        let mut state = State::read(root);
        // Another call may have shown something else while this one was made.
        let Some(step) = state.steps.last_mut().filter(|l| l.id == last.id && l.file == last.file) else { return };
        (step.before, step.file, step.at) = (Some(std::mem::replace(&mut step.file, made.file())), made.file(), now());
        if state.write(root).is_ok() {
            answer["viewport"] = json!("updated");
        }
    }

    /// What `from` names, as the one file the window draws; its key without making the file.
    fn shown_file(&self, root: &Path, from: &From) -> Result<Shown, Value> {
        let rel = from.path.as_str();
        let mut h = blake3::Hasher::new();
        h.update(WRITTEN_BY.as_bytes()).update(crate::cache::ENGINE_VERSION.to_string().as_bytes());
        if crate::rig::calls::is_figure_file(rel) {
            if let Some(n) = from.of.first() {
                return Err(fail(format!("{rel} is one file: leave out of={n:?}, or show the recipe it came from")));
            }
            let p = inside(root, rel)?;
            let bytes = std::fs::read(&p).map_err(|e| fail(format!("{rel}: {e}")))?;
            h.update(&bytes);
            let make = if rel.to_lowercase().ends_with(".fbx") { Make::Figure(self.figure(root, rel, None)?) } else { Make::File(bytes, p) };
            return Ok(Shown { key: h.finalize().to_hex()[..32].to_string(), things: vec![Thing { name: from.name(), put: [0.; 3], make }] });
        }
        if !rel.ends_with(".star") {
            return Err(fail(format!("{rel}: show takes a recipe (.star), a .glb or an .fbx")));
        }
        let (recipe, out, _) = self.build(root, rel, &from.of)?;
        let wanted = |n: &str| from.of.is_empty() || from.of.iter().any(|o| o == n);
        let mut things: Vec<Thing> = Vec::new();
        // A recipe that places things is shown as it places them.
        let scene = from.of.is_empty() && !(recipe.placed.is_empty() && recipe.falls.is_empty() && recipe.place.is_none());
        if scene {
            let level = self.level(root, &recipe)?;
            for o in &out {
                h.update(&o.built.key);
            }
            h.update(serde_json::to_string(&level.placed).unwrap_or_default().as_bytes());
            things.push(Thing { name: from.name(), put: [0.; 3], make: Make::Scene(level, out.iter().map(|o| (o.name.clone(), o.built.clone())).collect()) });
        } else {
            for o in out.iter().filter(|o| o.at.is_none() && wanted(&o.name)) {
                h.update(&o.built.key);
                things.push(Thing { name: o.name.clone(), put: [0.; 3], make: Make::Asset(recipe.clone(), o.built.clone()) });
            }
        }
        let some: Vec<String> = recipe.figures.iter().map(|f| f.name.clone()).filter(|n| wanted(n)).collect();
        if !some.is_empty() {
            for m in self.bodies(root, &recipe, &some)? {
                h.update(&m.key);
                things.push(Thing { name: m.figure.name.clone(), put: [0.; 3], make: Make::Body(recipe.clone(), m.figure) });
            }
        }
        // Tiles are for painting with: one is shown when it is asked for, or there is nothing else.
        for t in recipe.tiles.iter().filter(|t| from.of.contains(&t.name) || (from.of.is_empty() && out.is_empty() && some.is_empty())) {
            h.update(serde_json::to_string(t).unwrap_or_default().as_bytes());
            let (m, _) = self.engine.tile(t);
            things.push(Thing { name: t.name.clone(), put: [0.; 3], make: Make::Tile(Box::new(crate::tex::shot::slab(&m, t.metres as f32))) });
        }
        // In the order they were asked for.
        things.sort_by_key(|t| from.of.iter().position(|o| *o == t.name).unwrap_or(usize::MAX));
        if things.is_empty() {
            return Err(fail(format!("{rel} makes nothing to show: end an asset with .done()")));
        }
        side_by_side(&mut things);
        for t in &things {
            // Which lines made it is said in the file, and an edit above moves them.
            h.update(t.name.as_bytes()).update(serde_json::to_string(&t.said()).unwrap_or_default().as_bytes());
        }
        Ok(Shown { key: h.finalize().to_hex()[..32].to_string(), things })
    }
}

fn now() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs())
}

/// A path as it is kept, so that `./art/x.star` is `art/x.star`.
fn plain(rel: &str) -> String {
    let rel = rel.trim();
    let mut p = rel;
    while let Some(r) = p.strip_prefix("./") {
        p = r;
    }
    p.to_string()
}

fn names(req: &Value) -> Vec<String> {
    match req.get("of") {
        Some(Value::String(n)) if !n.trim().is_empty() => vec![n.trim().to_string()],
        Some(Value::Array(a)) => a.iter().filter_map(|n| n.as_str().map(str::to_string)).collect(),
        _ => Vec::new(),
    }
}

impl From {
    fn name(&self) -> String {
        if self.of.is_empty() { Path::new(&self.path).file_stem().map_or_else(|| self.path.clone(), |n| n.to_string_lossy().into_owned()) } else { self.of.join(", ") }
    }
}

/// A picture beside the model, by what its bytes are and not by its name.
fn picture(root: &Path, rel: &str) -> Result<String, Value> {
    let p = inside(root, rel)?;
    let mut head = [0u8; 12];
    std::fs::File::open(&p).and_then(|mut f| std::io::Read::read(&mut f, &mut head)).map_err(|e| fail(format!("reference {rel}: {e}")))?;
    let known = head.starts_with(b"\x89PNG") || head.starts_with(&[0xFF, 0xD8, 0xFF]) || (head.starts_with(b"RIFF") && &head[8..12] == b"WEBP");
    let root = root.canonicalize().map_err(|e| fail(e.to_string()))?;
    if !known {
        return Err(fail(format!("reference {rel} is not a PNG, a JPEG or a WebP picture")));
    }
    Ok(p.strip_prefix(&root).unwrap_or(&p).to_string_lossy().into_owned())
}

fn pins(req: &Value, facts: &Facts) -> Result<Vec<Pin>, Value> {
    let Some(asked) = req.get("pins").filter(|p| !p.is_null()) else { return Ok(Vec::new()) };
    let how = "pins is a list of {\"on\": a part or a bone, \"text\": ...} or {\"at\": [x, y, z], \"text\": ...}";
    let asked = asked.as_array().ok_or_else(|| fail(how))?;
    if asked.len() > 24 {
        return Err(fail(format!("{} pins; a picture holds 24", asked.len())));
    }
    asked.iter().map(|p| {
        let mut pin = Pin { text: cut(p["text"].as_str().ok_or_else(|| fail(how))?, 120), ..Default::default() };
        match (p["on"].as_str().or(p["part"].as_str()).or(p["at"].as_str()), &p["at"]) {
            (Some(name), _) => {
                // The window finds where that is, on the model as it is by then.
                if facts.parts.iter().chain(&facts.bones).any(|x| x == name) {
                    pin.part = Some(name.into());
                } else {
                    return Err(no("part or bone", name, &facts.parts.iter().chain(&facts.bones).map(String::as_str).collect::<Vec<_>>()));
                }
            }
            (None, Value::Null) => return Err(fail(how)),
            (None, at) => pin.at = Some(y_up(point(at, "a pin's at")?)),
        }
        Ok(pin)
    }).collect()
}

impl State {
    /// What is shown in `root`; nothing when the file is missing or is not one of ours.
    fn read(root: &Path) -> State {
        std::fs::read(root.join(FOLDER).join("state.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default()
    }

    /// Writes it whole, then takes away the files nothing in it names.
    fn write(&mut self, root: &Path) -> Result<(), Value> {
        let folder = inside(root, FOLDER)?;
        self.v = 1;
        let size = |f: &str| std::fs::metadata(folder.join(f)).map_or(0, |m| m.len());
        let (mut room, mut keep) = (0u64, 0);
        for (i, step) in self.steps.iter().rev().enumerate().take(STEPS) {
            room += size(&step.file);
            if i > 0 && room > ROOM {
                break;
            }
            keep = i + 1;
        }
        self.steps.drain(..self.steps.len() - keep);
        let text = serde_json::to_vec(self).map_err(|e| fail(e.to_string()))?;
        write_atomic(&folder.join("state.json"), &text).map_err(|e| fail(format!("{FOLDER}/state.json: {e}")))?;
        let named = |f: &str| self.steps.iter().any(|s| s.file == f || s.before.as_deref() == Some(f));
        for e in std::fs::read_dir(&folder).into_iter().flatten().flatten() {
            let name = e.file_name().to_string_lossy().into_owned();
            let old = || e.metadata().and_then(|m| m.modified()).is_ok_and(|t| t.elapsed().is_ok_and(|t| t.as_secs() > 60));
            let ours = name.len() > 32 && name.as_bytes()[..32].iter().all(u8::is_ascii_hexdigit);
            // One just written may be of a call that has yet to name it.
            if ours && !named(&name) && (name.ends_with(".glb") || name.contains(".tmp")) && old() {
                let _ = std::fs::remove_file(e.path());
            }
        }
        Ok(())
    }
}

/// What one thing that is shown is made from.
enum Make {
    Asset(Arc<Recipe>, Arc<crate::engine::Built>),
    /// Everything a recipe places, where it places it or where it fell to.
    Scene(Arc<crate::physics::place::Level>, HashMap<String, Arc<crate::engine::Built>>),
    Body(Arc<Recipe>, Arc<crate::rig::Figure>),
    Figure(Arc<crate::rig::Figure>),
    Tile(Box<crate::finish::Finished>),
    /// A `.glb` as it is, and where it lies.
    File(Vec<u8>, std::path::PathBuf),
}

struct Thing {
    name: String,
    /// Where it stands beside the others, Z up.
    put: V3,
    make: Make,
}

struct Shown {
    key: String,
    things: Vec<Thing>,
}

/// A part as the window names it, with the line that made it.
#[derive(Serialize, Clone, PartialEq)]
struct Said {
    name: String,
    #[serde(skip_serializing_if = "String::is_empty")]
    from: String,
}

/// Rows of things that nothing places, a step between them, on one floor.
fn side_by_side(things: &mut [Thing]) {
    if things.len() < 2 {
        return;
    }
    let rooms: Vec<(V3, V3)> = things.iter().map(|t| t.room()).collect();
    let size = |i: usize, k: usize| rooms[i].1[k] - rooms[i].0[k];
    let n = things.len();
    let mean = (0..n).map(|i| size(i, 0).max(size(i, 1)) as f64).sum::<f64>() as f32 / n as f32;
    let (gap, all) = ((mean * 0.25).max(0.02), (0..n).map(|i| size(i, 0) as f64).sum::<f64>() as f32);
    let deep = (0..n).map(|i| size(i, 1)).fold(0f32, f32::max);
    // About twice as wide as it is deep; a handful stays one row.
    let wide = if n <= 5 { f32::MAX } else { ((all + gap * n as f32) * (deep + gap) * 2.).sqrt().max((0..n).map(|i| size(i, 0)).fold(0., f32::max)) };
    let (mut x, mut y, mut row, mut first) = (0f32, 0f32, 0f32, 0);
    let centre = |things: &mut [Thing], from: usize, until: usize, x: f32| things[from..until].iter_mut().for_each(|t| t.put[0] -= (x - gap) / 2.);
    for i in 0..n {
        if x > 0. && x + size(i, 0) > wide {
            centre(things, first, i, x);
            (x, y, row, first) = (0., y + row + gap, 0., i);
        }
        let low = rooms[i].0;
        things[i].put = [x - low[0], y - low[1], -low[2]];
        x += size(i, 0) + gap;
        row = row.max(size(i, 1));
    }
    centre(things, first, n, x);
}

impl Thing {
    fn room(&self) -> (V3, V3) {
        let of = |m: &Mesh| m.bounds();
        match &self.make {
            Make::Asset(_, b) => of(&b.finished.mesh),
            Make::Body(_, f) | Make::Figure(f) => of(&f.mesh),
            Make::Tile(f) => of(&f.mesh),
            Make::File(..) => None,
            Make::Scene(r, built) => r.placed.iter().filter_map(|p| {
                let (lo, hi) = built.get(&p.mesh)?.finished.mesh.bounds()?;
                let xf = Xf::at_rot(p.at, p.rot);
                Some((0..8).map(|i| xf.point(std::array::from_fn(|k| if i >> k & 1 == 0 { lo[k] } else { hi[k] }))).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k])))))
            }).reduce(|(a, b), (c, d)| (std::array::from_fn(|k| a[k].min(c[k])), std::array::from_fn(|k| b[k].max(d[k])))),
        }.unwrap_or(([0.; 3], [0.; 3]))
    }

    /// Its parts as a person points at them, and which of these each number of the mesh's `part`
    /// layer is: what one line of a recipe made of one material is one part.
    fn said(&self) -> (Vec<Said>, Vec<u32>) {
        let line = |r: &Recipe, at: &crate::Span| {
            let own = r.assets.iter().map(|a| &a.span).chain(r.figures.iter().map(|f| &f.span)).next().is_none_or(|s| s.file == at.file);
            if own { format!("line {}", at.line) } else { format!("{}:{}", at.file, at.line) }
        };
        let mut said: Vec<Said> = Vec::new();
        let mut put = |one: Said| said.iter().position(|x| *x == one).unwrap_or_else(|| { said.push(one); said.len() - 1 }) as u32;
        let of: Vec<u32> = match &self.make {
            Make::Asset(r, b) => {
                let parts: &[Part] = r.assets.iter().find(|a| a.name == b.finished.name).map_or(&[], |a| &a.parts);
                parts.iter().map(|p| put(Said { name: format!("{} {}", p.mat, p.shape.name()), from: line(r, &p.span) })).collect()
            }
            Make::Body(r, f) => {
                let worn = r.figures.iter().find(|x| x.name == f.name).map_or(&[][..], |x| &x.parts);
                // The strips of its hair come after what the recipe put on.
                let own = f.parts.len().saturating_sub(worn.len() + f.hairy.len());
                (0..f.parts.len()).map(|k| match worn.get(k.wrapping_sub(own)) {
                    Some(w) => put(Said { name: f.parts[k].clone(), from: line(r, &w.part.span) }),
                    None => put(Said { name: if f.parts[k].is_empty() { material_of(f, k as u32) } else { f.parts[k].clone() }, from: String::new() }),
                }).collect()
            }
            _ => Vec::new(),
        };
        // Two of a name are told apart by a number.
        let mut seen: HashMap<String, usize> = HashMap::new();
        for one in &mut said {
            let n = seen.entry(one.name.clone()).or_default();
            *n += 1;
            if *n > 1 { one.name = format!("{} {n}", one.name); }
        }
        (said, of)
    }

    /// Its files: usually one; a scene's assets each once, however often they stand in it.
    fn pieces(&self, root: &Path, many: bool, table: &mut Vec<Value>) -> Result<Vec<Piece<'_>>, Value> {
        let at = y_up(self.put);
        let off = |mut v: Value| { if at != [0.; 3] { v["at"] = json!(at); } v };
        // With others beside it a thing is one part: what is pointed at is the thing.
        let whole = |table: &mut Vec<Value>, name: &str, from: String| { table.push(off(if from.is_empty() { json!({"name": name}) } else { json!({"name": name, "from": from}) })); table.len() as u32 - 1 };
        let own = |table: &mut Vec<Value>, mesh: &Mesh, slots: usize| {
            if many {
                let n = whole(table, &self.name, String::new());
                return Runs::All(n);
            }
            let (said, of) = self.said();
            let first = table.len() as u32;
            table.extend(said.iter().map(|x| serde_json::to_value(x).unwrap_or_default()));
            if of.is_empty() { Runs::None } else { Runs::Each(runs(mesh, slots, &of, first)) }
        };
        Ok(match &self.make {
            Make::Asset(_, b) => vec![Piece { glb: asset_file(b), runs: own(table, &b.finished.mesh, b.finished.mats.len()), stands: vec![(self.put, None)], name: &self.name }],
            Make::Body(_, f) | Make::Figure(f) => {
                let glb = Cow::Owned(match &f.maps {
                    Some(m) => crate::rig::glb::write(&crate::rig::Figure { maps: Some(within(m)), ..(**f).clone() }),
                    None => crate::rig::glb::write(f),
                });
                vec![Piece { glb, runs: own(table, &f.mesh, f.mats.len()), stands: vec![(self.put, None)], name: &self.name }]
            }
            Make::Tile(f) => vec![Piece { glb: Cow::Owned(crate::gltf::write_glb(&crate::finish::Finished { maps: f.maps.as_ref().map(|m| within(m)), ..(**f).clone() })), runs: Runs::None, stands: vec![(self.put, None)], name: &self.name }],
            Make::File(b, p) => vec![Piece { glb: Cow::Owned(gathered(root, b, p)?), runs: Runs::None, stands: vec![([0.; 3], None)], name: &self.name }],
            Make::Scene(r, built) => {
                let mut count: HashMap<&str, usize> = HashMap::new();
                let mut by: Vec<Piece> = Vec::new();
                for p in &r.placed {
                    let Some(b) = built.get(&p.mesh) else { continue };
                    let n = count.entry(&p.mesh).or_default();
                    *n += 1;
                    let name = if *n > 1 { format!("{} {n}", p.mesh) } else { p.mesh.clone() };
                    let part = whole(table, &name, format!("line {}", p.span.line));
                    let xf = Xf::translate(self.put.map(f64::from)).then_after(&Xf::at_rot(p.at, p.rot));
                    match by.iter_mut().find(|x| x.name == p.mesh) {
                        Some(x) => x.stands.push(([0.; 3], Some((xf, part)))),
                        None => by.push(Piece { glb: asset_file(b), runs: Runs::None, stands: vec![([0.; 3], Some((xf, part)))], name: &p.mesh }),
                    }
                }
                by
            }
        })
    }
}

/// What most of a figure's part `k` is of.
fn material_of(f: &crate::rig::Figure, k: u32) -> String {
    let (Some(part), Some(mat)) = (f.mesh.u32s("part"), f.mesh.u32s("named").filter(|_| !f.named.is_empty()).or(f.mesh.u32s("mat"))) else { return format!("part {k}") };
    let names = if f.mesh.u32s("named").is_some() && !f.named.is_empty() { &f.named } else { &f.mats };
    let mut count = vec![0usize; names.len()];
    part.iter().zip(mat).filter(|(p, _)| **p == k).for_each(|(_, m)| if let Some(c) = count.get_mut(*m as usize) { *c += 1 });
    count.iter().enumerate().max_by_key(|(i, c)| (**c, usize::MAX - i)).filter(|(_, c)| **c > 0).map_or_else(|| format!("part {k}"), |(i, _)| names[i].clone())
}

/// An asset's file with its pictures in it, wherever the recipe puts them for the game.
fn asset_file(b: &crate::engine::Built) -> Cow<'_, [u8]> {
    match b.finished.maps.as_ref().filter(|m| !m.out.within()) {
        Some(m) => Cow::Owned(crate::tex::stuff::dressed(crate::gltf::write_glb(&crate::finish::Finished { maps: Some(within(m)), ..b.finished.clone() }), &b.stuffs)),
        None => Cow::Borrowed(&b.glb),
    }
}

/// A file with the pictures that lie beside it put inside.
fn gathered(root: &Path, bytes: &[u8], path: &Path) -> Result<Vec<u8>, Value> {
    let (mut doc, bin) = opened(bytes)?;
    let first = doc["bufferViews"].as_array().map_or(0, Vec::len);
    let Some(images) = doc["images"].as_array_mut().filter(|a| a.iter().any(|i| i["uri"].is_string())) else { return Ok(bytes.to_vec()) };
    let mut buf = Buf { bin: bin.to_vec(), views: Vec::new(), accessors: Vec::new() };
    for image in images {
        let Some(uri) = image["uri"].as_str().filter(|u| !u.starts_with("data:")) else { continue };
        let beside = path.parent().unwrap_or(root).join(uri.replace("%20", " "));
        // One that is missing, or lies outside, is left out: the model is still shown.
        if let Some(b) = inside(root, &beside.to_string_lossy()).ok().and_then(|p| std::fs::read(p).ok()) {
            *image = json!({"bufferView": first + buf.push(&b, None)});
        }
    }
    buf.views.splice(0..0, doc["bufferViews"].as_array().cloned().unwrap_or_default());
    buf.accessors = doc["accessors"].as_array().cloned().unwrap_or_default();
    Ok(pack(doc, buf))
}

/// Of each surface, how many triangles in a row are of which part.
fn runs(mesh: &Mesh, slots: usize, of: &[u32], first: u32) -> Vec<Vec<[u32; 2]>> {
    let mut out = vec![Vec::<[u32; 2]>::new(); slots.max(1)];
    let (part, mat) = (mesh.u32s("part"), mesh.u32s("mat"));
    for t in 0..mesh.faces() {
        let p = first + part.and_then(|p| of.get(p[t] as usize)).copied().unwrap_or(0);
        let Some(row) = out.get_mut(mat.map_or(0, |m| m[t] as usize)) else { continue };
        match row.last_mut() {
            Some(r) if r[0] == p => r[1] += 1,
            _ => row.push([p, 1]),
        }
    }
    out
}

enum Runs {
    None,
    /// All of it is one part.
    All(u32),
    /// By surface.
    Each(Vec<Vec<[u32; 2]>>),
}

/// A `.glb` that goes into the one that is shown, and everywhere it stands.
struct Piece<'a> {
    glb: Cow<'a, [u8]>,
    runs: Runs,
    stands: Vec<(V3, Option<(Xf, u32)>)>,
    name: &'a str,
}

/// A `.glb`'s text and its numbers.
fn opened(bytes: &[u8]) -> Result<(Value, &[u8]), Value> {
    let bad = |why: &str| fail(format!("not a .glb that can be shown: {why}"));
    if bytes.len() < 20 || &bytes[..4] != b"glTF" {
        return Err(bad("it does not begin as one"));
    }
    let long = u32::from_le_bytes([bytes[12], bytes[13], bytes[14], bytes[15]]) as usize;
    let doc: Value = serde_json::from_slice(bytes.get(20..20usize.saturating_add(long)).ok_or_else(|| bad("cut short"))?).map_err(|e| bad(&e.to_string()))?;
    let size = bytes.get(20 + long..24 + long).map_or(0, |b| u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize);
    let bin = bytes.get(28 + long..(28 + long).saturating_add(size)).or(bytes.get(28 + long..)).unwrap_or(&[]);
    Ok((doc, bin))
}

fn shift(v: &mut Value, key: &str, by: u64) {
    if let Some(i) = v.get(key).and_then(Value::as_u64) {
        v[key] = json!(i + by);
    }
}

/// Every place inside a material that names a picture.
fn shift_pictures(v: &mut Value, by: u64) {
    let Some(o) = v.as_object_mut() else { return };
    for (k, v) in o.iter_mut() {
        if k.ends_with("Texture") { shift(v, "index", by) }
        shift_pictures(v, by);
    }
}

/// A material that says only its name looks as that name says, as `render` has it.
fn dressed(mat: &mut Value) {
    if mat.as_object().is_none_or(|o| !o.keys().all(|k| matches!(k.as_str(), "name" | "extras" | "doubleSided"))) {
        return;
    }
    let m = crate::render::material::by_name(mat["name"].as_str().unwrap_or(""));
    let r = |x: f32| (x as f64 * 1e4).round() / 1e4;
    mat["pbrMetallicRoughness"] = json!({"baseColorFactor": [r(m.color[0]), r(m.color[1]), r(m.color[2]), 1], "metallicFactor": m.metal, "roughnessFactor": r(m.rough)});
    if m.glass > 0. {
        mat["extensions"] = json!({"KHR_materials_transmission": {"transmissionFactor": m.glass}});
    }
}

impl Shown {
    fn file(&self) -> String {
        format!("{}.glb", self.key)
    }

    /// Writes its file, unless one of the same things is there already.
    fn write(&self, root: &Path) -> Result<(), Value> {
        let folder = inside(root, FOLDER)?;
        let path = folder.join(self.file());
        if path.exists() {
            // Used again: the next call to tidy up is not to take it for one left behind.
            let _ = std::fs::File::options().append(true).open(&path).and_then(|f| f.set_modified(std::time::SystemTime::now()));
            return Ok(());
        }
        let bad = |e: std::io::Error| fail(format!("{FOLDER}/{}: {e}", self.file()));
        write_atomic(&path, &self.whole(root)?).map_err(bad)?;
        // Nothing here is for the project's history, whatever its own .gitignore says.
        let own = folder.join(".gitignore");
        if !own.exists() {
            std::fs::write(own, "*\n").map_err(bad)?;
        }
        Ok(())
    }

    /// What can be named of it, read from the very file the window will draw.
    fn facts(&self, root: &Path) -> Result<Arc<Facts>, Value> {
        if let Some((_, f)) = hold(&KNOWN).iter().find(|(k, _)| *k == self.key) {
            return Ok(f.clone());
        }
        self.write(root)?;
        let bytes = std::fs::read(inside(root, FOLDER)?.join(self.file())).map_err(|e| fail(e.to_string()))?;
        let m = relay_solid::studio::Model::read(&bytes, &|_| None).map_err(|e| fail(format!("the window cannot draw it: {e}{}", if e.contains("many") { "; show fewer things of it with `of`" } else { "" })))?;
        let bones = m.bones().map(str::to_string).collect();
        let facts = Arc::new(Facts { parts: m.parts().iter().map(|p| p.name.clone()).collect(), clips: m.clips().iter().map(|c| c.name.clone()).collect(), bones, triangles: m.numbers().triangles });
        let mut known = hold(&KNOWN);
        known.insert(0, (self.key.clone(), facts.clone()));
        known.truncate(8);
        Ok(facts)
    }

    /// All of it as one `.glb`.
    fn whole(&self, root: &Path) -> Result<Vec<u8>, Value> {
        let many = self.things.len() > 1;
        let mut table = Vec::new();
        let mut buf = Buf { bin: Vec::new(), views: Vec::new(), accessors: Vec::new() };
        let mut all: HashMap<&str, Vec<Value>> = HashMap::new();
        let mut roots: Vec<usize> = Vec::new();
        for thing in &self.things {
            for piece in thing.pieces(root, many, &mut table)? {
                let (mut doc, bin) = opened(&piece.glb)?;
                let ours = doc["asset"]["generator"] == "relay-art";
                let list = |doc: &mut Value, k: &str| match doc[k].take() { Value::Array(a) => a, _ => Vec::new() };
                let count = |all: &HashMap<&str, Vec<Value>>, k: &str| all.get(k).map_or(0, Vec::len) as u64;
                while !buf.bin.len().is_multiple_of(16) { buf.bin.push(0); }
                let (bytes, views, numbers) = (buf.bin.len() as u64, buf.views.len() as u64, buf.accessors.len() as u64);
                buf.bin.extend_from_slice(bin);
                buf.views.extend(list(&mut doc, "bufferViews").into_iter().map(|mut v| { v["byteOffset"] = json!(v["byteOffset"].as_u64().unwrap_or(0) + bytes); v }));
                buf.accessors.extend(list(&mut doc, "accessors").into_iter().map(|mut a| {
                    shift(&mut a, "bufferView", views);
                    if a["sparse"].is_object() { shift(&mut a["sparse"]["indices"], "bufferView", views); shift(&mut a["sparse"]["values"], "bufferView", views); }
                    a
                }));
                let first: HashMap<&str, u64> = ["images", "samplers", "textures", "materials", "meshes", "skins", "nodes", "animations"].into_iter().map(|k| (k, count(&all, k))).collect();
                for mut image in list(&mut doc, "images") {
                    shift(&mut image, "bufferView", views);
                    all.entry("images").or_default().push(image);
                }
                all.entry("samplers").or_default().extend(list(&mut doc, "samplers"));
                for mut t in list(&mut doc, "textures") {
                    shift(&mut t, "source", first["images"]);
                    shift(&mut t, "sampler", first["samplers"]);
                    if let Some(x) = t["extensions"].as_object_mut() { x.values_mut().for_each(|x| shift(x, "source", first["images"])); }
                    if t["extensions"].is_null() { t.as_object_mut().map(|o| o.remove("extensions")); }
                    all.entry("textures").or_default().push(t);
                }
                for mut m in list(&mut doc, "materials") {
                    dressed(&mut m);
                    shift_pictures(&mut m, first["textures"]);
                    all.entry("materials").or_default().push(m);
                }
                let mut meshes = list(&mut doc, "meshes");
                for m in &mut meshes {
                    let solid = m["name"].as_str().is_some_and(|n| n.starts_with("UCX_"));
                    for p in m["primitives"].as_array_mut().into_iter().flatten() {
                        let slot = p["material"].as_u64().unwrap_or(0) as usize;
                        shift(p, "material", first["materials"]);
                        shift(p, "indices", numbers);
                        // Ours holds wear and dirt for the game's own shader, not a colour.
                        if ours { p["attributes"].as_object_mut().map(|a| a.remove("COLOR_0")); }
                        let later = |a: &mut Value| a.as_object_mut().into_iter().flat_map(|o| o.values_mut()).for_each(|v| *v = json!(v.as_u64().unwrap_or(0) + numbers));
                        later(&mut p["attributes"]);
                        if let Some(Value::Array(t)) = p.get_mut("targets") { t.iter_mut().for_each(later); }
                        let said = match &piece.runs {
                            Runs::None => continue,
                            Runs::All(n) => json!([[n, u32::MAX]]),
                            Runs::Each(by) => json!(by.get(slot)),
                        };
                        if !solid { p["extras"] = json!({"parts": said}); }
                    }
                }
                let nodes = list(&mut doc, "nodes");
                let tops: Vec<u64> = doc["scenes"][doc["scene"].as_u64().unwrap_or(0) as usize]["nodes"].as_array().into_iter().flatten().filter_map(Value::as_u64).collect();
                // One that stands in several places is there once a place, its numbers once.
                for (put, placed) in &piece.stands {
                    let (mesh0, node0, skin0) = (count(&all, "meshes"), count(&all, "nodes"), count(&all, "skins"));
                    let mut own = meshes.clone();
                    if let Some((_, part)) = placed {
                        own.iter_mut().flat_map(|m| m["primitives"].as_array_mut().into_iter().flatten()).for_each(|p| p["extras"] = json!({"parts": [[part, u32::MAX]]}));
                    }
                    all.entry("meshes").or_default().extend(own);
                    let held = all.entry("nodes").or_default();
                    held.extend(nodes.iter().cloned().map(|mut n| {
                        shift(&mut n, "mesh", mesh0);
                        shift(&mut n, "skin", skin0);
                        if let Some(c) = n["children"].as_array_mut() { c.iter_mut().for_each(|c| *c = json!(c.as_u64().unwrap_or(0) + node0)); } else { n.as_object_mut().map(|o| o.remove("children")); }
                        n
                    }));
                    let tops: Vec<u64> = tops.iter().map(|t| t + node0).collect();
                    if *put == [0.; 3] && placed.is_none() {
                        roots.extend(tops.iter().map(|t| *t as usize));
                    } else {
                        let (t, r) = placed.as_ref().map_or((*put, [0., 0., 0., 1.]), |(xf, _)| { let at = crate::rig::math::Trs::of(xf); (at.t, at.r) });
                        held.push(json!({"name": piece.name, "translation": y_up(t), "rotation": [r[0], r[2], -r[1], r[3]], "children": tops}));
                        roots.push(held.len() - 1);
                    }
                }
                for mut k in list(&mut doc, "skins") {
                    shift(&mut k, "inverseBindMatrices", numbers);
                    shift(&mut k, "skeleton", first["nodes"]);
                    if let Some(j) = k["joints"].as_array_mut() { j.iter_mut().for_each(|j| *j = json!(j.as_u64().unwrap_or(0) + first["nodes"])); }
                    all.entry("skins").or_default().push(k);
                }
                for mut a in list(&mut doc, "animations") {
                    a["samplers"].as_array_mut().into_iter().flatten().for_each(|x| { shift(x, "input", numbers); shift(x, "output", numbers); });
                    a["channels"].as_array_mut().into_iter().flatten().for_each(|x| shift(&mut x["target"], "node", first["nodes"]));
                    if many { a["name"] = json!(format!("{} {}", piece.name, a["name"].as_str().unwrap_or("clip"))); }
                    all.entry("animations").or_default().push(a);
                }
            }
        }
        let mut doc: Map<String, Value> = Map::new();
        doc.insert("asset".into(), json!({"version": "2.0", "generator": "relay-art", "extras": {"parts": table}}));
        doc.insert("scene".into(), json!(0));
        doc.insert("scenes".into(), json!([{"nodes": roots}]));
        for k in ["nodes", "meshes", "materials", "textures", "images", "samplers", "skins", "animations"] {
            if let Some(a) = all.remove(k).filter(|a| !a.is_empty()) { doc.insert(k.into(), Value::Array(a)); }
        }
        Ok(pack(Value::Object(doc), buf))
    }
}

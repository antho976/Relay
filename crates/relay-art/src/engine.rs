//! Builds a recipe's assets through the cache: parts that did not change, and whole assets that
//! did not change, are not built again. What the daemon, the CLI and the benches call.

use crate::build::{join, slot_of, slots, Assembled};
use crate::cache::{asset_key, hex, part_key, Cache, Key};
use crate::finish::{finish, Finished};
use crate::recipe::{Draft, Act, AssetRecipe, ClipRecipe, Collide, Done, FigureRecipe, Recipe, RecipeError};
use crate::rig::{mend::laid, Clip, Figure};
use crate::shapes::part_mesh;
use crate::solid::Files;
use crate::tex::stuff::{dressed, Stuff};
use crate::want::{needs, Want};
use rayon::prelude::*;
use relay_mesh::{Mesh, Report};
use std::cell::RefCell;
use std::rc::Rc;
use std::collections::HashMap;
use std::path::Path;
use std::sync::{Arc, Mutex};
use std::time::Instant;

/// A finished asset with its file and its report, as the cache keeps it.
pub struct Built {
    pub key: Key,
    pub finished: Finished,
    pub glb: Vec<u8>,
    pub report: Report,
    /// The sparser versions' files, the nearest first, with their triangles.
    pub lods: Vec<(usize, Vec<u8>)>,
    /// What it breaks in, each with where it stood.
    pub pieces: Vec<(Arc<Built>, [f32; 3])>,
    /// How each cloth in it fell, with the part it is.
    pub cloth: Vec<(usize, crate::cloth::Said)>,
    /// What its shape says that a picture would show (`check::looks`).
    pub looks: Vec<crate::check::Look>,
    /// What its materials are beyond their pictures, by their names in the file.
    pub stuffs: Vec<Stuff>,
}

impl Built {
    pub fn bytes(&self) -> usize {
        self.finished.mesh.bytes() + self.finished.maps.as_ref().map_or(0, |m| m.bytes()) + self.glb.len() + self.finished.collision.iter().map(Mesh::bytes).sum::<usize>() + self.lods.iter().map(|l| l.1.len()).sum::<usize>() + self.pieces.iter().map(|p| p.0.bytes()).sum::<usize>()
    }
}

/// What building one asset did.
#[derive(Clone)]
pub struct Outcome {
    pub name: String,
    pub built: Arc<Built>,
    /// The whole asset came from the cache.
    pub cached: bool,
    pub parts_built: usize,
    pub parts_cached: usize,
    pub ms: f64,
    /// Where a broken piece stood in what it was broken from.
    pub at: Option<[f32; 3]>,
}

/// How many evaluated recipes an engine keeps, newest first.
const RECIPES_KEPT: usize = 8;
/// How many files recipes read an engine keeps.
const FILES_KEPT: usize = 16;
/// The triangles of a person whose muscles are baked.
pub(crate) const FINE: u32 = 260_000;
/// Brows, lashes and hair of some heads, each twice: as it grew and as it is coloured.
const GROOMS_KEPT: usize = 24;
const BODIES_KEPT: usize = 12;
const CLIPS_KEPT: usize = 256;
const LEVELS_KEPT: usize = 8;
const TILES_KEPT: usize = 32;
/// Standing, in the clip that is worked on, and whole.
const WHOLE_KEPT: usize = 3;
/// Pixels of painted assets built at once: three 2048 px pictures (textures.star: 0.9 GB one by
/// one, 1.15 GB together).
const PAINTED_AT_ONCE: u64 = 3 * 2048 * 2048;

pub struct Engine {
    pub cache: Cache,
    /// Recipes already evaluated, by their file name and text. A recipe reads nothing else (no
    /// `load`, no clock, no files), so the same text always gives the same recipe.
    recipes: Mutex<Vec<(Key, Arc<Recipe>)>>,
    /// Files recipes read, by path, size and time, so one that did not change is not hashed again.
    read: Kept<Read>,
    /// Figures' bodies and clips. A clip changed leaves its body and the other clips.
    bodies: Kept<Body>,
    clips: Kept<Clip>,
    swung: Kept<crate::rig::swing::Swung>,
    /// Each clip of what swings, by all it was worked out from.
    pub swings: crate::rig::swing::Kept,
    /// The last figures as they were put together: of a large one that takes longer than its picture.
    whole: Mutex<Vec<Whole>>,
    /// The shapes clothes need in deep poses.
    mended: Kept<crate::rig::mend::Mended>,
    /// Layouts and bakes, so a change of colour alone paints again and does nothing else.
    baked: crate::tex::Kept,
    /// What skins have on them, by body and what was said of it.
    hides: Kept<crate::hide::marks::Marks>,
    tiles: Kept<crate::tex::Maps>,
    /// The same unpacked, as covers read them in a picture; held by their bytes.
    laid: Kept<crate::render::cover::Tile>,
    levels: Kept<crate::physics::place::Level>,
    hanged: Kept<crate::physics::hang::Hanged>,
    grooms: Kept<crate::groom::Groom>,
    /// Those of a person's head, as they grew.
    grown: Kept<crate::groom::near::Grown>,
    cards: Kept<Vec<crate::groom::cards::Cards>>,
    swayed: Kept<crate::groom::sway::Swayed>,
    pends: Kept<crate::rig::pend::Swung>,
    laps: Kept<crate::rig::lap::Laid>,
    /// What took long to make lately: when it was there, its name and its seconds.
    slow: Mutex<Vec<(Instant, String, f64)>>,
}

/// A detailed mesh, its materials' names, and what its points hang on when it is a body's own.
type Detailed = (Mesh, Vec<String>, Option<Vec<crate::rig::Hang>>);

/// A figure with no clips of the recipe's, and its sparser versions.
#[derive(serde::Serialize, serde::Deserialize)]
pub(crate) struct Body {
    pub figure: Figure,
    pub lods: Vec<Figure>,
}

impl Body {
    fn whole_on_disk(&self) -> bool { std::iter::once(&self.figure).chain(&self.lods).all(Figure::whole_on_disk) }
}

/// A recipe's figure, made.
#[derive(Clone)]
pub struct Made {
    pub key: Key,
    pub figure: Arc<Figure>,
    pub lods: Vec<Arc<Figure>>,
    /// What its materials are beyond their pictures, by their names in the file.
    pub stuffs: Vec<Stuff>,
    /// Its clips that were not made, for nothing in the answer needs them ([`Want`]).
    pub unmade: Vec<String>,
    /// Some of its cloth is coarser than it will be: it was asked for as a draft.
    pub draft: bool,
    /// Nothing of it was made anew.
    pub cached: bool,
    pub ms: f64,
}

/// A figure put together, with all it was made from. It is known again by being the same and not by a text of it: what
/// is written of a recipe leaves out its clips and what hangs on it.
struct Whole {
    recipe: FigureRecipe,
    hung: Vec<AssetRecipe>,
    files: Vec<(String, Key)>,
    made: Made,
    /// What it was made for.
    want: Want,
}

impl Whole {
    fn is_of(&self, recipe: &Recipe, r: &FigureRecipe, files: &Files) -> bool {
        self.files.len() == files.len() && self.files.iter().zip(files).all(|(a, (n, (k, _)))| a.0 == *n && a.1 == *k) && self.recipe == *r && self.hung.iter().eq(hung_of(recipe, r))
    }
}

/// The assets that hang on a figure.
fn hung_of<'a>(recipe: &'a Recipe, r: &FigureRecipe) -> impl Iterator<Item = &'a AssetRecipe> {
    let names: Vec<String> = crate::physics::hang::asks(&r.hung).into_iter().cloned().collect();
    recipe.assets.iter().filter(move |a| names.contains(&a.name))
}

struct Read {
    key: Key,
    figure: Arc<crate::rig::Figure>,
}

impl Default for Engine {
    fn default() -> Engine {
        Engine::new(Cache::new(1 << 30, None))
    }
}

impl Engine {
    pub fn new(cache: Cache) -> Engine {
        let disk = cache.disk.clone();
        Engine { cache, recipes: Mutex::new(Vec::new()), read: Kept::new(FILES_KEPT), bodies: Kept::new(BODIES_KEPT), clips: Kept::new(CLIPS_KEPT), swung: Kept::new(BODIES_KEPT), swings: crate::rig::swing::Kept::on(disk), whole: Mutex::new(Vec::new()), mended: Kept::new(BODIES_KEPT), baked: Default::default(), hides: Kept::new(BODIES_KEPT), tiles: Kept::new(TILES_KEPT), laid: Kept::new(crate::shelf::room(256 << 20, 24)), levels: Kept::new(LEVELS_KEPT), hanged: Kept::new(BODIES_KEPT), grooms: Kept::new(GROOMS_KEPT), cards: Kept::new(BODIES_KEPT), swayed: Kept::new(BODIES_KEPT), pends: Kept::new(BODIES_KEPT), laps: Kept::new(BODIES_KEPT), grown: Kept::new(GROOMS_KEPT / 2), slow: Mutex::new(Vec::new()) }
    }

    /// A recipe's text evaluated, or the recipe kept from the last time the same text was asked.
    pub fn recipe(&self, file: &str, source: &str) -> Result<Arc<Recipe>, RecipeError> {
        let key = recipe_key(file, source);
        {
            let mut kept = self.recipes.lock().unwrap_or_else(|e| e.into_inner());
            if let Some(i) = kept.iter().position(|(k, _)| *k == key) {
                let hit = kept.remove(i);
                let recipe = hit.1.clone();
                kept.insert(0, hit);
                return Ok(recipe);
            }
        }
        let recipe = Arc::new(crate::eval(file, source)?);
        let mut kept = self.recipes.lock().unwrap_or_else(|e| e.into_inner());
        kept.retain(|(k, _)| *k != key);
        kept.insert(0, (key, recipe.clone()));
        kept.truncate(RECIPES_KEPT);
        Ok(recipe)
    }

    /// Runs a recipe that reads no files and builds the assets named in `only` (all when empty).
    pub fn build(&self, file: &str, source: &str, only: &[String]) -> Result<(Arc<Recipe>, Vec<Outcome>, f64), RecipeError> {
        self.build_in(None, file, source, only)
    }

    /// The same for a recipe whose files are in `root`, each asset on its own thread. A broken
    /// asset's pieces come after it.
    pub fn build_in(&self, root: Option<&Path>, file: &str, source: &str, only: &[String]) -> Result<(Arc<Recipe>, Vec<Outcome>, f64), RecipeError> {
        let t = Instant::now();
        let recipe = self.recipe(file, source)?;
        let eval_ms = t.elapsed().as_secs_f64() * 1e3;
        let out = self.make(root, &recipe, only)?;
        Ok((recipe, out, eval_ms))
    }

    /// The assets of a recipe that was read already.
    pub fn make(&self, root: Option<&Path>, recipe: &Recipe, only: &[String]) -> Result<Vec<Outcome>, RecipeError> {
        let wanted: Vec<&AssetRecipe> = recipe.assets.iter().filter(|a| a.done.is_some() && (only.is_empty() || only.iter().any(|o| *o == a.name || is_piece(o, &a.name)))).collect();
        let files = self.files(root, recipe)?;
        // A painted one takes a lot of memory: as many go at once as fit in about three 2048 px
        // pictures, so the cores one leaves idle (its layout, its writing) are some other's.
        let (painted, plain): (Vec<_>, Vec<_>) = wanted.iter().enumerate().partition(|(_, a)| a.texture.is_some());
        let mut made: Vec<(usize, Outcome)> = plain.into_par_iter().map(|(i, a)| self.asset(a, &files).map(|o| (i, o))).collect::<Result<_, _>>()?;
        let px = |a: &AssetRecipe| a.texture.as_ref().map_or(0, |t| if t.auto && a.parts.iter().any(|p| crate::sculpt::fine(&p.shape).is_some()) { 4096 * 4096 } else { (t.size as u64).pow(2) });
        let mut left = &painted[..];
        while !left.is_empty() {
            let mut n = 1;
            let mut sum = px(left[0].1);
            while n < left.len() && sum + px(left[n].1) <= PAINTED_AT_ONCE {
                sum += px(left[n].1);
                n += 1;
            }
            let some: Vec<(usize, Outcome)> = left[..n].par_iter().map(|(i, a)| self.asset(a, &files).map(|o| (*i, o))).collect::<Result<_, _>>()?;
            made.extend(some);
            left = &left[n..];
        }
        made.sort_by_key(|m| m.0);
        let made: Vec<Outcome> = made.into_iter().map(|m| m.1).collect();
        let mut out = Vec::with_capacity(made.len());
        for o in made {
            let pieces: Vec<Outcome> = o.built.pieces.iter().map(|(b, at)| Outcome { name: b.finished.name.clone(), built: b.clone(), cached: o.cached, parts_built: 0, parts_cached: 0, ms: 0., at: Some(*at) }).collect();
            out.push(o);
            out.extend(pieces);
        }
        if !only.is_empty() {
            out.retain(|o| only.iter().any(|n| *n == o.name || is_piece(&o.name, n)));
        }
        Ok(out)
    }

    /// What a recipe's files hold, from what is kept when they did not change.
    pub fn files(&self, root: Option<&Path>, recipe: &Recipe) -> Result<Files, RecipeError> {
        let mut out = Files::new();
        for (path, span) in &recipe.files {
            let bad = |message: String| RecipeError { at: span.clone(), message, fix: None };
            let root = root.ok_or_else(|| bad(format!("{path} cannot be read here: this build has no worktree")))?;
            let p = crate::service::inside(root, path).map_err(|e| bad(e["error"]["message"].as_str().unwrap_or("not in the worktree").to_string()))?;
            let meta = std::fs::metadata(&p).map_err(|e| bad(format!("{path}: {e}")))?;
            let stamp = (p.clone(), meta.len(), meta.modified().ok());
            let known = *blake3::hash(format!("{stamp:?}").as_bytes()).as_bytes();
            if let Some(r) = self.read.get(&known) {
                out.insert(path.clone(), (r.key, r.figure.clone()));
                continue;
            }
            let bytes = std::fs::read(&p).map_err(|e| bad(format!("{path}: {e}")))?;
            let name = p.file_stem().and_then(|s| s.to_str()).unwrap_or("file").to_string();
            let figure = Arc::new(crate::rig::Figure::read(&bytes, &name).map_err(|e| bad(format!("{path}: {e}")))?);
            let key = *blake3::hash(&bytes).as_bytes();
            out.insert(path.clone(), (key, figure.clone()));
            self.read.put(known, Arc::new(Read { key, figure }));
        }
        Ok(out)
    }

    /// The figures of a recipe named in `only` (all when empty).
    pub fn figures(&self, root: Option<&Path>, recipe: &Recipe, only: &[String]) -> Result<Vec<Made>, RecipeError> {
        self.figures_for(root, recipe, only, &Want::All)
    }

    /// The same, as much of each as an answer needs.
    pub fn figures_for(&self, root: Option<&Path>, recipe: &Recipe, only: &[String], want: &Want) -> Result<Vec<Made>, RecipeError> {
        let wanted: Vec<&FigureRecipe> = recipe.figures.iter().filter(|f| only.is_empty() || only.contains(&f.name)).collect();
        if wanted.is_empty() {
            return Ok(Vec::new());
        }
        let files = self.files(root, recipe)?;
        wanted.par_iter().map(|f| if f.sim.is_some() { self.simulated(recipe, f, &files) } else { self.figure(recipe, f, &files, want) }).collect()
    }

    /// The assets named, built, for bodies to be made of.
    fn assets_of(&self, recipe: &Recipe, names: &[&String], files: &Files) -> Result<HashMap<String, Arc<Built>>, RecipeError> {
        let mut own: Vec<&AssetRecipe> = recipe.assets.iter().filter(|a| a.done.is_some() && names.contains(&&a.name)).collect();
        own.dedup_by(|a, b| a.name == b.name);
        own.par_iter().map(|a| Ok((a.name.clone(), self.asset(a, files)?.built))).collect()
    }

    /// Some of a recipe's assets, built.
    pub fn some(&self, root: Option<&Path>, recipe: &Recipe, names: &[&String]) -> Result<HashMap<String, Arc<Built>>, RecipeError> {
        self.assets_of(recipe, names, &self.files(root, recipe)?)
    }

    /// Assets let go and made a clip (`physics.sim`).
    fn simulated(&self, recipe: &Recipe, r: &FigureRecipe, files: &Files) -> Result<Made, RecipeError> {
        let t = Instant::now();
        let s = r.sim.as_deref().expect("a sim");
        let built = self.assets_of(recipe, &crate::physics::bake::asks(s).collect::<Vec<_>>(), files)?;
        let mut h = blake3::Hasher::new();
        h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(r.name.as_bytes()).update(serde_json::to_string(s).expect("sim").as_bytes());
        crate::physics::bake::asks(s).for_each(|a| { h.update(&built.get(a).map_or([0; 32], |b| b.key)); });
        let key = *h.finalize().as_bytes();
        let kept = self.bodies.get(&key);
        let cached = kept.is_some();
        let body = match kept {
            Some(b) => b,
            None => {
                let b = Arc::new(Body { figure: crate::physics::bake::figure(r, s, &|a| Ok(self.asset(a, files)?.built), &|n| built.get(n).cloned())?, lods: Vec::new() });
                self.bodies.put(key, b.clone());
                b
            }
        };
        let mut figure = body.figure.clone();
        looked(&mut figure, &r.stuffs);
        // What it is made of is not in how it fell.
        let key = *blake3::Hasher::new().update(&key).update(serde_json::to_string(&r.stuffs).expect("stuffs").as_bytes()).finalize().as_bytes();
        self.was_slow(&r.name, t);
        Ok(Made { key, figure: Arc::new(figure), lods: Vec::new(), stuffs: r.stuffs.clone(), unmade: Vec::new(), draft: false, cached, ms: ms(t) })
    }

    /// Where everything of a recipe's level is once all that was let go of lies still.
    pub fn level(&self, root: Option<&Path>, recipe: &Recipe) -> Result<Arc<crate::physics::place::Level>, RecipeError> {
        if recipe.falls.is_empty() && recipe.place.is_none() {
            return Ok(Arc::new(crate::physics::place::Level { placed: recipe.placed.clone(), ..Default::default() }));
        }
        let files = self.files(root, recipe)?;
        let names: Vec<&String> = recipe.placed.iter().map(|p| &p.mesh).chain(recipe.falls.iter().flat_map(crate::physics::place::asks)).chain(recipe.place.iter().flat_map(|p| crate::place::asks(p))).collect();
        let built = self.assets_of(recipe, &names, &files)?;
        let mut h = blake3::Hasher::new();
        h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(serde_json::to_string(&(&recipe.placed, &recipe.falls, &recipe.place)).expect("falls").as_bytes());
        names.iter().for_each(|n| { h.update(&built.get(*n).map_or([0; 32], |b| b.key)); });
        // A low sun is moved by what stands before it; the rest of a sky changes nothing here.
        if let Some(s) = recipe.place.as_ref().and_then(|p| p.sky.as_ref()) { h.update(format!("{:?}", ["kind", "sun", "hold", "ahead"].map(|k| s.get(k))).as_bytes()); }
        // Grass is as dry as the turf it stands on.
        if let Some(c) = recipe.place.as_ref().and_then(|p| crate::place::turf(recipe, p)) { h.update(format!("{} {} {}", c.seed, c.coats[0].metres, c.coats[0].dry).as_bytes()); }
        let key = *h.finalize().as_bytes();
        if let Some(l) = self.levels.get(&key) {
            return Ok(l);
        }
        let get = |n: &str| built.get(n).cloned();
        let l = Arc::new(match &recipe.place {
            None => crate::physics::place::level(recipe, &get)?,
            Some(p) => {
                // What is let go of falls on the place as it stands.
                let from = Instant::now();
                let laid = crate::place::lay(p, recipe, &get)?;
                self.was_slow("what is strewn", from);
                let whole = Recipe { placed: laid.placed.into_iter().chain(recipe.placed.iter().cloned()).collect(), ..recipe.clone() };
                let l = if whole.falls.is_empty() { crate::physics::place::Level { placed: whole.placed, ..Default::default() } } else { crate::physics::place::level(&whole, &get)? };
                crate::physics::place::Level { said: laid.said.into_iter().chain(l.said).collect(), strewn: laid.strewn, eye: laid.eye, spray: laid.spray, sun: laid.sun, open: laid.open, ..l }
            }
        });
        self.levels.put(key, l.clone());
        Ok(l)
    }

    fn figure(&self, recipe: &Recipe, r: &FigureRecipe, files: &Files, want: &Want) -> Result<Made, RecipeError> {
        let t = Instant::now();
        // Whole, it is not taken for one that stands: what is asked for looks the same whatever was asked before.
        if let Some(made) = self.whole.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|w| (w.want == *want || *want == Want::All && w.made.unmade.is_empty()) && w.is_of(recipe, r, files)).map(|w| w.made.clone()) {
            return Ok(Made { cached: true, ms: ms(t), ..made });
        }
        // What it is made of is put in last, when that can be done. What is wrong is said with the names it has, so it is
        // then made with them.
        let beside: Vec<String> = hung_of(recipe, r).flat_map(slots).collect();
        let (shape, names) = crate::rig::names::without(r, files, &beside);
        let made = if names.none() { None } else { self.figure_of(recipe, &shape, &names, &r.stuffs, files, want).ok().flatten() };
        let made = match made { Some(m) => Some(m), None => self.figure_of(recipe, r, &Default::default(), &r.stuffs, files, want)? };
        let made = Made { ms: ms(t), ..made.expect("nothing to put in") };
        self.was_slow(&r.name, t);
        let mut kept = self.whole.lock().unwrap_or_else(|e| e.into_inner());
        kept.retain(|w| w.made.key != made.key);
        kept.insert(0, Whole { recipe: r.clone(), hung: hung_of(recipe, r).cloned().collect(), files: files.iter().map(|(n, (k, _))| (n.clone(), *k)).collect(), made: made.clone(), want: want.clone() });
        kept.truncate(WHOLE_KEPT);
        Ok(made)
    }

    /// The same, `names` put in when it is done; none when they do not go in.
    pub(crate) fn figure_of(&self, recipe: &Recipe, r: &FigureRecipe, names: &crate::rig::names::Names, stuffs: &[Stuff], files: &Files, want: &Want) -> Result<Option<Made>, RecipeError> {
        let draft = r.draft == Draft::Is;
        let hash = |what: &serde_json::Value, reads: &[&str], more: &[Key]| -> Key {
            let mut h = blake3::Hasher::new();
            h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(if draft { b"draft" } else { b"" }).update(what.to_string().as_bytes());
            reads.iter().for_each(|f| { h.update(&files.get(*f).map_or([0; 32], |(k, _)| *k)); });
            more.iter().for_each(|k| { h.update(k); });
            *h.finalize().as_bytes()
        };
        let mut said = serde_json::to_value(r).expect("figure");
        said["parts"].as_array_mut().into_iter().flatten().filter_map(|p| p["part"].as_object_mut()).for_each(|p| { p.remove("span"); });
        let mut reads: Vec<&str> = r.base.iter().map(|b| b.path.as_str()).chain(r.weights.as_deref()).collect();
        r.parts.iter().for_each(|p| crate::solid::files_of(&p.part.shape, &mut reads));
        let mut clock = crate::now::clock("figure");
        // A body is made once however it is painted.
        let texture = said.as_object_mut().and_then(|o| o.remove("texture"));
        // Nor for what it is made of: that is said of its materials at the end.
        said.as_object_mut().map(|o| o.remove("stuffs"));
        // But for how much of its armour is in them.
        said["few"] = serde_json::json!(crate::forge::light::wanted(r));
        let body_key = hash(&said, &reads, &[]);
        let kept = self.had(&self.bodies, "bodies", &body_key);
        if let (Draft::May, None) = (r.draft, &kept) {
            if let Some(mut d) = crate::cloth::drafted_on(r, files) {
                // Nor is it thinned for a game.
                if let Some(d) = &mut d.done { d.lods.clear(); d.tris = None }
                return self.figure_of(recipe, &FigureRecipe { draft: Draft::Is, ..d }, names, stuffs, files, want);
            }
        }
        let mut cached = kept.is_some();
        let body = match kept {
            Some(b) => b,
            None => {
                let _now = crate::now::doing(&r.span.file, format!("{}: its body and what it wears", r.name));
                let from = Instant::now();
                crate::rig::act::soon(r, files)?;
                let figure = crate::rig::make::body(r, files)?;
                let lods = r.done.iter().flat_map(|d| &d.lods).map(|share| {
                    figure.fewer(((figure.mesh.faces() as f64 * share) as usize).max(4)).map(|f| Figure { clips: Vec::new(), ..f }).map_err(|message| RecipeError { at: r.span.clone(), message, fix: None })
                }).collect::<Result<_, _>>()?;
                let b = Arc::new(Body { figure, lods });
                self.keep_if(&self.bodies, "bodies", body_key, &b, from, Body::whole_on_disk);
                b
            }
        };
        clock.at("body");
        // Things of one name are of one material from here on. Where its points lie is as it was.
        let shape = body_key;
        let (body, body_key) = match if names.none() { None } else { names.one(&body.figure) } {
            None => (body, body_key),
            Some(which) => {
                let key = hash(&serde_json::json!(["of one", which]), &[], &[body_key]);
                let kept = self.bodies.get(&key);
                (kept.unwrap_or_else(|| { let b = Arc::new(crate::rig::names::Names::merge(&body, &which)); self.bodies.put(key, b.clone()); b }), key)
            }
        };
        let mut painted_key = Vec::new();
        // For a draft what swings is worked out while it is painted: paint moves no point of it, and what comes of this is kept for when it is asked for.
        let bare = body.clone();
        let ahead = || {
            let mut f = bare.figure.clone();
            if f.lift != 0. { f.raised() }
            let some: Vec<&ClipRecipe> = r.clips.iter().zip(want.clips(&r.clips)).filter(|c| c.1).map(|c| c.0).collect();
            if some.is_empty() || !f.clips.is_empty() || some.iter().any(|c| c.acts.iter().any(|(a, _)| !needs(a).is_empty())) { return }
            let Ok(clips) = some.par_iter().map(|c| crate::rig::act::clip(&f, c, &[], files).map(|mut c| { crate::mech::rams(&f, &mut c); c })).collect::<Result<Vec<Clip>, _>>() else { return };
            let own = Figure { mesh: f.mesh.clone(), skin: f.skin.clone(), joints: f.joints.clone(), ..Default::default() };
            crate::rig::swing::swung(&own, &f.sways, &clips, &self.swings, true);
        };
        let body = std::thread::scope(|by| -> Result<Arc<Body>, RecipeError> {
            if draft && r.texture.is_some() && !bare.figure.sways.is_empty() { by.spawn(ahead); }
            Ok(match (&r.texture, texture) {
            (Some(t), Some(_)) => {
                let mut reads = Vec::new();
                t.high.iter().for_each(|p| crate::solid::files_of(&p.shape, &mut reads));
                let skins = if r.hides.is_empty() && r.stains.is_empty() && r.inks.is_empty() { None } else { Some((&r.hides, &r.stains, &r.inks)) };
                let of = |t: &crate::tex::Texture| hash(&match skins { Some(h) => serde_json::json!([crate::cache::texture_text(t), h]), None => serde_json::json!(crate::cache::texture_text(t)) }, &reads, &[body_key, names.key()]);
                let whole = t;
                let mut key = of(t);
                let mut kept = self.bodies.get(&key);
                // For a quick look the pictures it was painted with last are there to be painted over, however large.
                let named = |t: &crate::tex::Texture| { let bare = crate::tex::Texture { mats: Vec::new(), over: Vec::new(), sets: t.sets.iter().map(|s| crate::tex::Set { size: 0, ..s.clone() }).collect(), ..t.clone() }; hash(&serde_json::json!(["size", crate::cache::texture_text(&bare)]), &reads, &[body_key, names.key()]) };
                let had = if r.draft == Draft::May { self.cache.disk.as_deref().and_then(|d| crate::shelf::thing::<u32>(d, "size", &named(t))) } else { None };
                let small = if let Some(px) = had { Some(crate::tex::Texture { quick: Some(px), shown: None, ..t.clone() }.small().unwrap_or_else(|| crate::tex::Texture { quick: None, shown: None, ..t.clone() })) } else { t.small() }.or_else(|| t.enough(&body.figure.mesh, &body.figure.mats)).filter(|_| kept.is_none());
                let small = if draft {
                    let s = small.unwrap_or_else(|| t.clone());
                    // Seen whole on a small picture half of a draft's usual pixels are as many as can be told apart.
                    let px = if t.shown.is_some_and(|s| s <= 640) { s.size.min(512) } else { s.size };
                    Some(crate::tex::Texture { rough: true, size: px, sets: s.sets.iter().map(|s| crate::tex::Set { size: s.size.min(px), ..s.clone() }).collect(), ..s })
                } else { small };
                let t = small.as_ref().unwrap_or(t);
                if small.is_some() { key = of(t); kept = self.bodies.get(&key) }
                painted_key.push(key);
                cached &= kept.is_some();
                match kept {
                    Some(b) => b,
                    None => {
                        let _now = crate::now::doing(&r.span.file, { let px = t.sets.iter().map(|s| s.size).fold(t.size, u32::max); format!("{}: its paint, {px} px{}", r.name, if px >= 4096 { ", which takes about 1.5 GB" } else { "" }) });
                        // What it is baked from, whatever it is painted with.
                        let bare = crate::tex::Texture { mats: Vec::new(), over: Vec::new(), sets: Vec::new(), ..t.clone() };
                        let from = hash(&serde_json::json!(["high", crate::cache::texture_text(&bare)]), &reads, &[body_key, names.key()]);
                        let b = Arc::new(self.painted(r, names, t, &names.told(&body), [body_key, from], files)?);
                        if let (Draft::No, Some(d)) = (r.draft, self.cache.disk.clone()) {
                            let (key, px) = (named(whole), t.size);
                            crate::shelf::later(move || if crate::shelf::thing::<u32>(&d, "size", &key) != Some(px) { crate::shelf::put_thing(&d, "size", &key, &px) });
                        }
                        self.bodies.put(key, b.clone());
                        b
                    }
                }
            }
            // What lies on a skin is painted: with no paint nothing of it is there, and nothing else would say so.
            (None, _) if !(r.hides.is_empty() && r.stains.is_empty() && r.inks.is_empty()) => {
                let mut b = Body { figure: body.figure.clone(), lods: body.lods.clone() };
                b.figure.notes.push(crate::hide::UNPAINTED.into());
                Arc::new(b)
            }
            _ => body,
        })})?;
        clock.at("paint");
        // In its shoes it stands higher: only now, for all that was fitted and painted was so barefoot.
        let body = if body.figure.lift == 0. { body } else {
            let key = hash(&serde_json::json!("raised"), &[], &[&[body_key], &painted_key[..]].concat());
            let kept = self.bodies.get(&key);
            kept.unwrap_or_else(|| {
                let mut b = Body { figure: body.figure.clone(), lods: body.lods.clone() };
                std::iter::once(&mut b.figure).chain(&mut b.lods).for_each(Figure::raised);
                // Paint moves no point: they lie where those of the last one do, which the graphics card has.
                let stood = hash(&serde_json::json!("stood"), &[], &[shape]);
                match self.bodies.get(&stood) {
                    Some(o) => std::iter::once(&mut b.figure).chain(&mut b.lods).zip(std::iter::once(&o.figure).chain(&o.lods)).for_each(|(f, o)| f.lies_as(o)),
                    None => self.bodies.put(stood, Arc::new(Body { figure: b.figure.clone(), lods: b.lods.clone() })),
                }
                let b = Arc::new(b);
                self.bodies.put(key, b.clone());
                b
            })
        };
        clock.at("raised");
        // Which clips are made. Where cloth swings, how it does in one is worked out with all the others.
        let on = match want { Want::In(_) if !draft && !body.figure.sways.is_empty() || !body.figure.clips.is_empty() => vec![true; r.clips.len()], w => w.clips(&r.clips) };
        // Clips that need no other of the recipe's at once, then the rest in the order written.
        let mut keys: Vec<Key> = Vec::with_capacity(r.clips.len());
        for (i, c) in r.clips.iter().enumerate() {
            let mut reads = Vec::new();
            let mut more = vec![body_key];
            for (a, _) in &c.acts {
                if let Act::Use { path: Some(p), .. } = a {
                    reads.push(p.as_str());
                }
                if let Act::Scene { things, .. } = a { things.iter().for_each(|t| crate::solid::files_of(&t.1, &mut reads)) }
                more.extend(needs(a).into_iter().filter_map(|n| r.clips[..i].iter().position(|c| c.name == n)).map(|k| keys[k]));
            }
            keys.push(hash(&serde_json::to_value(c).expect("clip"), &reads, &more));
        }
        let make = |i: usize, done: &[Clip]| -> Result<(Arc<Clip>, bool), RecipeError> {
            if let Some(c) = self.had(&self.clips, "clips", &keys[i]) {
                return Ok((c, true));
            }
            let _now = crate::now::doing(&r.span.file, format!("{}: clip {}", r.name, r.clips[i].name));
            let from = Instant::now();
            let mut c = crate::rig::act::clip(&body.figure, &r.clips[i], done, files)?;
            crate::mech::rams(&body.figure, &mut c);
            let c = Arc::new(c);
            self.keep(&self.clips, "clips", keys[i], &c, from);
            Ok((c, false))
        };
        let alone = |c: &ClipRecipe| !c.acts.iter().any(|(a, _)| !needs(a).is_empty());
        let mut all: Vec<Option<(Arc<Clip>, bool)>> = (0..r.clips.len()).into_par_iter().map(|i| if on[i] && alone(&r.clips[i]) { make(i, &[]).map(Some) } else { Ok(None) }).collect::<Result<_, _>>()?;
        // Those that start from others once those are there, as many at once as can be.
        while all.iter().zip(&on).any(|(c, on)| *on && c.is_none()) {
            let done: Vec<Clip> = all.iter().flatten().map(|c| (*c.0).clone()).collect();
            let there = |i: usize| r.clips[i].acts.iter().flat_map(|(a, _)| needs(a)).all(|n| r.clips[..i].iter().position(|c| c.name == n).is_none_or(|k| all[k].is_some()));
            let next: Vec<usize> = (0..all.len()).filter(|i| on[*i] && all[*i].is_none() && there(*i)).collect();
            let made: Vec<_> = next.par_iter().map(|i| make(*i, &done[..all[..*i].iter().flatten().count()])).collect::<Result<_, _>>()?;
            for (i, c) in next.into_iter().zip(made) { all[i] = Some(c) }
        }
        cached &= all.iter().flatten().all(|c| c.1);
        let done: Vec<Clip> = all.into_iter().flatten().map(|c| (*c.0).clone()).collect();
        let mut figure = body.figure.clone();
        figure.blend = r.blend.clone();
        for c in done {
            // One named as the body's own takes its place.
            figure.clips.retain(|o| o.name != c.name);
            figure.clips.push(c);
        }
        // Of one that stands, not the body's own either.
        let mut unmade: Vec<String> = if *want == Want::Still { std::mem::take(&mut figure.clips).into_iter().map(|c| c.name).collect() } else { Vec::new() };
        unmade.extend(r.clips.iter().zip(&on).filter(|(c, on)| !**on && !unmade.contains(&c.name)).map(|(c, _)| c.name.clone()).collect::<Vec<_>>());
        let mut keys: Vec<Key> = keys.into_iter().zip(&on).filter(|(_, on)| **on).map(|(k, _)| k).collect();
        clock.at("clips");
        let still = *want == Want::Still && !unmade.is_empty();
        let mut lods = body.lods.clone();
        let mut sims: Option<Arc<crate::rig::swing::Swung>> = None;
        if !figure.sways.is_empty() && !still {
            // What swings depends on every clip, and on no colour.
            let key = hash(&serde_json::json!("swing"), &[], &[&[body_key], &keys[..]].concat());
            let through = |s: &crate::rig::swing::Swung, f: &Figure| {
                let with: Vec<Clip> = figure.clips.iter().zip(&s.clips).map(|(c, own)| Clip { frames: c.frames.iter().zip(own).map(|(f, o)| f.iter().chain(o).copied().collect()).collect(), ..c.clone() }).collect();
                let mut f = Figure { clips: Vec::new(), ..f.clone() };
                s.onto(&mut f);
                crate::rig::poke::buried(&f, &with)
            };
            let kept = self.had(&self.swung, "swung", &key);
            cached &= kept.is_some();
            let swung = kept.unwrap_or_else(|| {
                let from = Instant::now();
                let _now = crate::now::doing(&r.span.file, format!("{}: what swings on it in its clips", r.name));
                let bare = Figure { mesh: figure.mesh.clone(), skin: figure.skin.clone(), joints: figure.joints.clone(), ..Default::default() };
                let mut s = crate::rig::swing::swung(&bare, &figure.sways, &figure.clips, &self.swings, draft);
                (s.gone, s.laid) = (std::iter::once(&figure).chain(&lods).map(|f| through(&s, f)).collect(), laid(&lods));
                let s = Arc::new(s);
                self.keep_if(&self.swung, "swung", key, &s, from, crate::rig::swing::Swung::whole_on_disk);
                s
            });
            // Sparser versions are made of the figure as it is laid out for its paint: with pictures of another size they are others.
            let swung = if swung.laid == laid(&lods) { swung } else {
                let gone = swung.gone.iter().take(1).cloned().chain(lods.par_iter().map(|f| through(&swung, f)).collect::<Vec<_>>()).collect();
                let mut s = (*swung).clone();
                (s.gone, s.laid) = (gone, laid(&lods));
                let s = Arc::new(s);
                self.swung.put(key, s.clone());
                s
            };
            for (f, gone) in std::iter::once(&mut figure).chain(&mut lods).zip(&swung.gone) {
                swung.onto(f);
                if !gone.is_empty() { *f = f.with_faces(|t| gone.binary_search(&t).is_err()); }
            }
            sims = Some(swung);
        }
        // Hands on a lap lie on the coat as it fell, not as it would hang.
        if !still && crate::rig::lap::lies(&figure) {
            let key = hash(&serde_json::json!("lap"), &[], &[&[body_key], &keys[..]].concat());
            let kept = self.laps.get(&key);
            cached &= kept.is_some();
            let laid = kept.unwrap_or_else(|| { let l = Arc::new(crate::rig::lap::swung(&figure)); self.laps.put(key, l.clone()); l });
            laid.onto(&mut figure);
        }
        // What hangs from its belt swings outside of all that, however the cloth flies.
        if !figure.clips.is_empty() && figure.hung.iter().any(|h| h.swings()) {
            let key = hash(&serde_json::json!("pend"), &[], &[&[body_key], &keys[..]].concat());
            let kept = self.pends.get(&key);
            cached &= kept.is_some();
            let pend = kept.unwrap_or_else(|| {
                let _now = crate::now::doing(&r.span.file, format!("{}: what hangs from its belt in its clips", r.name));
                let p = Arc::new(crate::rig::pend::swung(&figure));
                self.pends.put(key, p.clone());
                p
            });
            pend.onto(&mut figure);
        }
        if !r.hung.is_empty() {
            let built = self.assets_of(recipe, &crate::physics::hang::asks(&r.hung), files)?;
            let mut of: Vec<Key> = crate::physics::hang::asks(&r.hung).iter().map(|n| built.get(*n).map_or([0; 32], |b| b.key)).collect();
            of.extend([body_key].iter().chain(&painted_key).chain(&keys));
            let key = hash(&serde_json::json!(["hung", r.hung]), &[], &of);
            let kept = self.hanged.get(&key);
            cached &= kept.is_some();
            let hung = match kept {
                Some(h) => h,
                None => {
                    let h = Arc::new(crate::physics::hang::hanged(&figure, &r.hung, &|a| Ok(self.asset(a, files)?.built), &|n| built.get(n).cloned())?);
                    self.hanged.put(key, h.clone());
                    h
                }
            };
            std::iter::once(&mut figure).chain(&mut lods).for_each(|f| hung.onto(f));
            keys.push(key);
        }
        clock.at("swing, hung");
        // Clothes in deep poses, by all that the clips and what swings made of them. Paint divides a body otherwise and
        // may leave its bevels out, whatever its colours are.
        let key = hash(&serde_json::json!(["mend", r.texture.as_ref().map(|t| t.light)]), &[], &[&[body_key], &keys[..]].concat());
        // What the last whole one of this body needed serves a quick look, by whatever clips that was found.
        let any = hash(&serde_json::json!(["mend for a look", r.texture.as_ref().map(|t| t.light)]), &[], &[body_key]);
        let quick = r.draft == Draft::May;
        let kept = self.had(&self.mended, "mended", &key).or_else(|| self.had(&self.mended, "mended", &any).filter(|_| quick));
        // What comes through in some pose is not mended for a quick look: it takes as long as all else of it.
        let mended = kept.or_else(|| (draft || quick).then(Default::default)).unwrap_or_else(|| {
            let from = Instant::now();
            let _now = crate::now::doing(&r.span.file, format!("{}: its clothes in the deepest poses", r.name));
            let m = Arc::new(crate::rig::mend::mend(&figure, sims.as_ref().map_or(&[], |s| &s.sims), &lods));
            self.keep(&self.mended, "mended", key, &m, from);
            self.keep(&self.mended, "mended", any, &m, from);
            m
        });
        let mended = if mended.laid == laid(&lods) { mended } else {
            let m = Arc::new(mended.of(&figure, &lods));
            self.mended.put(key, m.clone());
            m
        };
        mended.onto(&mut figure, &mut lods);
        // What was hung on it and not put on: whether an arm comes through it, by all its clips.
        let first = figure.parts.len().saturating_sub(r.parts.len());
        let hangs: Vec<(usize, &crate::recipe::Hang)> = r.parts.iter().enumerate().filter_map(|(i, p)| Some((first + i, crate::cloth::hung(&p.part.shape)?))).collect();
        if !hangs.is_empty() && !still && figure.mesh.faces() > 0 { figure.cloth.extend(crate::rig::cross::hung(&figure, &hangs)) }
        if mended.takes() {
            // What is never seen went, and with it points: those left lie where they did the last time, whatever it is made of.
            let lain = hash(&serde_json::json!(["lain", r.texture.as_ref().map(|t| t.light), r.clips, unmade]), &[], &[shape]);
            match self.bodies.get(&lain) {
                Some(o) => std::iter::once(&mut figure).chain(&mut lods).zip(std::iter::once(&o.figure).chain(&o.lods)).for_each(|(f, o)| f.lies_as(o)),
                None => self.bodies.put(lain, Arc::new(Body { figure: Figure { clips: Vec::new(), ..figure.clone() }, lods: lods.clone() })),
            }
        }
        clock.at("mend");
        // Hair last of all: it grows on what is there, and nothing there asks after it.
        let grown: Vec<(Key, Arc<crate::groom::Groom>, bool)> = crate::groom::all_of(r).par_iter().map(|g| self.hair(r, g, &figure, body_key)).collect::<Vec<_>>().into_iter().collect::<Result<_, _>>()?;
        cached &= grown.iter().all(|g| g.2);
        let mut hair: Vec<Key> = grown.iter().map(|g| g.0).collect();
        keys.extend(&hair);
        figure.grooms.extend(grown.into_iter().map(|g| g.1));
        if !draft && !figure.clips.is_empty() && figure.grooms.iter().any(|g| g.swings()) {
            // So is hair, and whether it swings is known now that it has grown.
            if !unmade.is_empty() && !draft { return self.figure_of(recipe, r, names, stuffs, files, &Want::All) }
            // What hangs of it goes by bones of its own in every clip.
            let key = hash(&serde_json::json!("hair swings"), &[], &[&[body_key], &keys[..]].concat());
            let kept = self.had(&self.swayed, "swayed", &key);
            cached &= kept.is_some();
            let swayed = kept.unwrap_or_else(|| {
                let from = Instant::now();
                let _now = crate::now::doing(&r.span.file, format!("{}: its hair swings in its clips", r.name));
                let s = Arc::new(crate::groom::sway::swayed(&figure, &self.swings, draft));
                self.keep(&self.swayed, "swayed", key, &s, from);
                s
            });
            std::iter::once(&mut figure).chain(&mut lods).for_each(|f| swayed.onto(f));
            hair.insert(0, key);
        }
        clock.at("hair");
        let mut strips: Option<Arc<Vec<crate::groom::cards::Cards>>> = None;
        if !figure.grooms.is_empty() && !draft {
            // For a game: strips of it, on every version of the model.
            let shares = r.done.as_ref().map(|d| d.lods.clone()).unwrap_or_default();
            let most = r.done.as_ref().and_then(|d| d.tris);
            let key = hash(&serde_json::json!(["cards", r.name, shares, most]), &[], &hair);
            let kept = self.had(&self.cards, "cards", &key);
            cached &= kept.is_some();
            let cards = kept.unwrap_or_else(|| {
                let from = Instant::now();
                let _now = crate::now::doing(&r.span.file, format!("{}: strips of its hair for a game", r.name));
                let c = Arc::new(crate::groom::cards::all(&r.name, &figure, &figure.grooms, &shares, most));
                self.keep(&self.cards, "cards", key, &c, from);
                c
            });
            strips = Some(cards);
        }
        clock.at("strips");
        // No more triangles than were asked for, its hair's strips counted: last of all, as its pictures are baked from all of
        // it and what swings and folds was worked out on all of it.
        let hairs = strips.iter().flat_map(|c| c.iter()).filter_map(|c| c.lods.first()).map(|p| p.tris.len()).sum::<usize>();
        if let Some(most) = r.done.as_ref().and_then(|d| d.tris).map(|n| (n as usize).saturating_sub(hairs).max(100)).filter(|n| figure.mesh.faces() > *n) {
            let _now = crate::now::doing(&r.span.file, format!("{}: thinned to {} triangles", r.name, most + hairs));
            let clips = figure.clips.clone();
            let fewer = |f: &Figure, n: usize| f.fewer_in(&clips, n.max(4)).map_err(|message| RecipeError { at: r.span.clone(), message, fix: None });
            figure = fewer(&figure, most)?;
            for (l, s) in lods.iter_mut().zip(r.done.iter().flat_map(|d| &d.lods)) { *l = fewer(l, (most as f64 * s) as usize)? }
        }
        clock.at("thinned");
        if let Some(c) = strips {
            let bald = figure.mesh.clone();
            c.iter().for_each(|c| c.onto(&mut figure, &mut lods));
            figure.bald = Some(Arc::new(crate::groom::cards::Bald::new(bald, &figure.mesh)));
        }
        if !names.fit(&figure) { return Ok(None) }
        std::iter::once(&mut figure).chain(&mut lods).for_each(|f| names.onto(f));
        let mut worn = crate::tex::stuff::worn(&r.name, r.texture.as_ref(), stuffs);
        // Cloth with a lining shows that from inside, and its one side from outside.
        worn.iter_mut().filter(|s| s.two_sided == Some(true) && crate::rig::lining::lined(&figure, &s.name)).for_each(|s| s.two_sided = Some(false));
        std::iter::once(&mut figure).chain(&mut lods).for_each(|f| looked(f, &worn));
        let key = hash(&serde_json::json!([stuffs, unmade]), &[], &[&[body_key, names.key()], &painted_key[..], &keys[..]].concat());
        Ok(Some(Made { key, figure: Arc::new(figure), lods: lods.into_iter().map(Arc::new).collect(), stuffs: worn, unmade, draft, cached, ms: 0. }))
    }

    /// What is kept by a key, in memory or on the disk.
    fn had<T: serde::de::DeserializeOwned + Send + Sync + 'static>(&self, of: &Kept<T>, kind: &str, key: &Key) -> Option<Arc<T>> {
        if let Some(v) = of.get(key) { return Some(v) }
        let v: Arc<T> = Arc::new(crate::shelf::thing(self.cache.disk.as_deref()?, kind, key)?);
        of.put(*key, v.clone());
        Some(v)
    }

    /// Keeps what was made since `from`: on the disk too if it took long.
    fn keep<T: serde::Serialize + Send + Sync + 'static>(&self, of: &Kept<T>, kind: &'static str, key: Key, v: &Arc<T>, from: Instant) { self.keep_if(of, kind, key, v, from, |_| true) }

    /// The same, on the disk only if what is written of it is all of it.
    fn keep_if<T: serde::Serialize + Send + Sync + 'static>(&self, of: &Kept<T>, kind: &'static str, key: Key, v: &Arc<T>, from: Instant, whole: impl Fn(&T) -> bool) {
        of.put(key, v.clone());
        if whole(v) { self.shelve(kind, key, v, from) }
    }

    fn shelve<T: serde::Serialize + Send + Sync + 'static>(&self, kind: &'static str, key: Key, v: &Arc<T>, from: Instant) {
        let Some(d) = self.cache.disk.clone().filter(|_| crate::shelf::long(from)) else { return };
        let v = v.clone();
        crate::shelf::later(move || crate::shelf::put_thing(&d, kind, &key, &*v));
    }

    /// One groom of a figure, something to know it by, and whether it was there.
    fn hair(&self, r: &FigureRecipe, g: &crate::groom::GroomRecipe, figure: &Figure, body_key: Key) -> Result<(Key, Arc<crate::groom::Groom>, bool), RecipeError> {
        use crate::groom::near;
        let hash = |what: &serde_json::Value, more: &Key| -> Key { *blake3::Hasher::new().update(crate::cache::ENGINE_VERSION.as_bytes()).update(what.to_string().as_bytes()).update(more).finalize().as_bytes() };
        // On a beast it is of the colour its paint has where it grows, unless the call says another.
        let paint = r.beast.as_deref().filter(|_| !g.look.said && g.on.is_none()).and_then(|b| {
            let name = if g.kind == "mane" { "Hair" } else { "Head" };
            let own = r.texture.as_ref().and_then(|t| t.mats.iter().find(|m| m.0 == name).map(|m| m.1.clone()));
            own.or_else(|| crate::tex::hide::body(b, &Default::default()).ok()?.into_iter().find(|m| m.0 == name).map(|m| m.1))
        });
        // How it is coloured changes nothing of how it grows, nor does what is worn where it is not.
        let bare = figure.bare.as_ref();
        let of = bare.and_then(|b| near::key(g, figure, b, r.human.as_deref()));
        let plain = hash(&serde_json::json!(["grown", crate::groom::GroomRecipe { look: Default::default(), ..g.clone() }]), &body_key);
        let had = of.and_then(|of| {
            let kept = self.grown.those(|k| k.is(of));
            near::again(&kept, figure).inspect(|g| { self.grown.get(&g.0); }).or_else(|| {
                let g = near::read(self.cache.disk.as_deref()?, of, figure)?;
                self.grown.put(g.name(), Arc::new(near::Grown::new(of, g.groom.clone(), figure)?));
                Some((g.name(), g.groom))
            })
        });
        let had = had.or_else(|| self.grooms.get(&plain).map(|g| (plain, g)));
        let mut there = had.is_some();
        let (plain, shape) = match had {
            Some(x) => x,
            None => {
                let bare = bare.ok_or_else(|| RecipeError { at: g.span.clone(), message: "groom() needs a body to grow on: human(), grown muscles or a base()".into(), fix: None })?;
                let _now = crate::now::doing(&g.span.file, format!("{}: its {} grows", r.name, g.kind));
                // On the disk it lies by what was in its room, else by all of the figure: it keeps off what is there.
                let on = near::on(&plain, figure);
                let mut long = false;
                let made = match self.cache.disk.as_deref().and_then(|d| crate::shelf::thing::<crate::groom::Groom>(d, "hair", &on)) {
                    Some(g) => { there = true; Arc::new(g) }
                    None => {
                        let from = Instant::now();
                        let made = Arc::new(crate::groom::make::grow(g, figure, bare, r.human.as_deref(), r.beast.as_deref()).map_err(|message| RecipeError { at: g.span.clone(), message: format!("groom(): {message}"), fix: None })?);
                        if of.is_none() || made.room.is_none() { self.shelve("hair", on, &made, from) } else { long = crate::shelf::long(from) }
                        made
                    }
                };
                match of.and_then(|of| near::Grown::new(of, made.clone(), figure)) {
                    Some(grown) => {
                        let (name, grown) = (grown.name(), Arc::new(grown));
                        self.grown.put(name, grown.clone());
                        if let Some(d) = self.cache.disk.clone().filter(|_| long) { crate::shelf::later(move || grown.write(&d)) }
                        (name, made)
                    }
                    None => { self.grooms.put(plain, made.clone()); (plain, made) }
                }
            }
        };
        let key = hash(&serde_json::json!(["groom", g, paint]), &plain);
        if let Some(g) = self.grooms.get(&key) { return Ok((key, g, there)) }
        let made = Arc::new(crate::groom::Groom { look: crate::groom::Look { banded: if paint.is_some() && g.kind == "fur" { r.beast.as_ref().map_or(0., |b| crate::groom::coat::banded(&b.kind)) } else { 0. }, ..g.look.clone() }, ..(*shape).clone() }.painted(paint.as_ref(), figure));
        self.grooms.put(key, made.clone());
        Ok((key, made, false))
    }

    /// A figure's body with its pictures. `light`: the skin as it was grown is baked onto the one
    /// `grow(tris=...)` left, and what is worn onto itself without its bevels. What is sculpted is
    /// baked onto its light copy without asking.
    /// `body` has the names of `names` on it already; `r` and the keys do not, but for the one of what is baked, `from`.
    fn painted(&self, r: &FigureRecipe, names: &crate::rig::names::Names, t: &crate::tex::Texture, body: &Body, [body_key, from]: [Key; 2], files: &Files) -> Result<Body, RecipeError> {
        let wrong = |message: String| RecipeError { at: t.span.clone(), message, fix: None };
        let of = |f: &Figure| Finished { name: f.name.clone(), mesh: f.mesh.clone(), mats: f.mats.clone(), collision: Vec::new(), timings: Default::default(), notes: Vec::new(), maps: None, worn: Vec::new() };
        let mut clock = crate::now::clock("painted");
        let own = body.figure.mesh.u32s("part").and_then(|p| p.iter().max()).map_or(1, |x| x + 1);
        let sharp = r.done.as_ref().map_or(60., |d| d.sharp);
        let mut figure = body.figure.clone();
        // A person's muscles are finer than its triangles: seen as close as large pictures are for, they are baked.
        let person = !t.light && !t.plain && r.human.is_some() && t.quick.unwrap_or(t.size).min(t.size) >= 2048;
        if t.light {
            let mut less = r.clone();
            less.parts.iter_mut().for_each(|w| w.part.shape = crate::tex::plainer(&w.part.shape));
            figure = names.told(&Body { figure: crate::rig::make::body(&less, files)?, lods: Vec::new() }).figure;
        }
        let sculpted = r.parts.iter().any(|w| crate::sculpt::fine(&w.part.shape).is_some());
        let light = figure.clone();
        let detail = || -> Result<Detailed, RecipeError> {
            let (mut high, mut hangs) = (None, None);
            if person {
                let (mesh, held) = self.muscled(r, &light, &body_key, files)?;
                (high, hangs) = (Some((mesh, light.mats.clone())), Some(held));
            } else if t.light || sculpted {
                let mut whole = r.clone();
                whole.texture = None;
                whole.parts.iter_mut().for_each(|w| if let Some((s, _)) = crate::sculpt::fine(&w.part.shape) { w.part.shape = s });
                if let Some(g) = whole.grow.as_mut().filter(|_| t.light) { g.tris = 0 }
                if let Some(h) = whole.human.as_mut().filter(|_| t.light) { h.tris = h.tris.max(FINE) }
                if r.human.is_some() {
                    // Fine and plain triangles under a garment's edge do not end at the same place: what is left of the
                    // plain skin there would find none of the fine. So of the fine one nothing is taken away.
                    whole.clothes.iter_mut().for_each(|c| c.hide = false);
                    whole.plates.iter_mut().for_each(|p| p.hide = false);
                    whole.parts.iter_mut().for_each(|p| p.hide = false);
                    whole.shoes.iter_mut().for_each(|s| s.hide = false);
                    whole.gloves.iter_mut().for_each(|g| g.hide = false);
                }
                // The fine one is kept too: its paint is changed more often than it is.
                let key = *blake3::Hasher::new().update(b"fine").update(&[u8::from(t.light)]).update(&body_key).finalize().as_bytes();
                let kept = self.had(&self.bodies, "bodies", &key);
                let f = match kept {
                    Some(b) => b,
                    None => { let from = Instant::now(); let b = Arc::new(Body { figure: crate::rig::make::body(&whole, files)?, lods: Vec::new() }); self.keep_if(&self.bodies, "bodies", key, &b, from, Body::whole_on_disk); b }
                };
                let f = names.told(&f).figure;
                high = Some((f.mesh, f.mats));
                hangs = Some(f.skin);
            }
            if !light.fine.is_empty() {
                // The fine make of each part in place of the light one; its slots are of the light figure, which are the first of the other's.
                let (mut mesh, mats) = high.unwrap_or_else(|| (light.mesh.clone(), light.mats.clone()));
                let part = mesh.u32s("part").map(<[u32]>::to_vec).unwrap_or_default();
                // A body read from a file has no part of its own, which is not the first of what is worn.
                let slot = mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
                let finer: std::collections::HashSet<(u32, u32)> = light.fine.iter().map(|x| (x.0, x.1)).collect();
                let stays = |f: usize| !part.get(f).zip(slot.get(f)).is_some_and(|(p, s)| finer.contains(&(*p, *s)));
                // What is left has its points in the order they are first met: so has what they hang on.
                let mut met = vec![false; mesh.vertices()];
                let on: &[crate::rig::Hang] = hangs.as_deref().unwrap_or(&light.skin);
                let kept = (0..mesh.faces()).filter(|f| stays(*f)).flat_map(|f| mesh.face_verts(f).to_vec()).filter(|v| !std::mem::replace(&mut met[*v as usize], true)).filter_map(|v| on.get(v as usize).cloned()).collect();
                mesh = mesh.select_faces(stays);
                hangs = Some(kept);
                // What was laid on a part, and is in its pictures alone, says itself which that is.
                light.fine.iter().for_each(|x| mesh.append(&x.2));
                high = Some((mesh, mats));
            }
            if !t.high.is_empty() {
                let (mesh, mats) = high.unwrap_or_else(|| (light.mesh.clone(), light.mats.clone()));
                let (mut more, all) = detailed(&light.name, &[], &mats, t, sharp, files)?;
                let part = more.u32s("part").map(|p| p.iter().map(|x| x + own).collect::<Vec<_>>()).unwrap_or_default();
                more.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(part)));
                let mut mesh = mesh;
                mesh.append(&more);
                high = Some((mesh, all));
            }
            let (mesh, mats) = high.expect("asked for only where there is one");
            Ok((mesh, mats, hangs))
        };
        let has = t.light || person || sculpted || !figure.fine.is_empty() || !t.high.is_empty();
        // What a camera can look at by its name once all of it is one picture.
        if let Some(m) = figure.mesh.u32s("mat").filter(|_| figure.named.is_empty()).map(<[u32]>::to_vec) {
            figure.mesh.set_layer("named", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(m)));
            figure.named = figure.mats.clone();
        }
        // The detailed mesh, and what lies on it, which is found on that mesh, are made only for a picture that is not
        // kept: until then they are known by what they are made from. What is wrong with them is said where it is.
        let fault = RefCell::new(None);
        let blame = |e: RecipeError| { let m = e.message.clone(); *fault.borrow_mut() = Some(e); m };
        let once = RefCell::new(None::<Rc<Detailed>>);
        let whole = || -> Result<Rc<Detailed>, String> {
            if let Some(d) = &*once.borrow() { return Ok(d.clone()) }
            let d = Rc::new(detail().map_err(blame)?);
            *once.borrow_mut() = Some(d.clone());
            Ok(d)
        };
        let skins = crate::hide::skins(r, &figure);
        type Found = Result<crate::hide::marks::Marks, (crate::recipe::Span, String)>;
        type On<'a> = &'a dyn Fn(&relay_mesh::Mesh, &[crate::rig::Hang], &[String], Key) -> Found;
        // The paint with all that lies on the body, in its order; not `real`: the marks by their keys alone.
        let with = |real: bool| -> Result<crate::tex::Texture, String> {
            let marks = |what: serde_json::Value, find: On| -> Result<Arc<crate::hide::marks::Marks>, String> {
                let key = *blake3::Hasher::new().update(what.to_string().as_bytes()).update(&body_key).finalize().as_bytes();
                if !real { return Ok(Arc::new(crate::hide::marks::Marks::named(key))) }
                if let Some(m) = self.hides.get(&key) { return Ok(m) }
                let made = if has { Some(whole()?) } else { None };
                let (mesh, mats) = made.as_ref().map_or((&figure.mesh, &figure.mats), |h| (&h.0, &h.1));
                let m = Arc::new(find(mesh, made.as_ref().and_then(|h| h.2.as_deref()).unwrap_or(&figure.skin), mats, key).map_err(|(at, message)| blame(RecipeError { at, message, fix: None }))?);
                self.hides.put(key, m.clone());
                Ok(m)
            };
            // Known by which of its materials it lies on, not by what they are called.
            let on = |is: &dyn Fn(&str) -> bool| figure.mats.iter().map(|m| is(m)).collect::<Vec<bool>>();
            fn slot(mesh: &relay_mesh::Mesh) -> &[u32] { mesh.u32s("mat").unwrap_or_default() }
            let mut t = t.clone();
            if !skins.is_empty() {
                let m = marks(serde_json::json!(["hide", r.hides, skins, t.light || person, on(&|m| skins.iter().any(|s| s == m))]), &|mesh, hangs, mats, key| {
                    let (slot, part) = (slot(mesh), mesh.u32s("part").unwrap_or_default());
                    let is = |i: usize| part.get(i).is_none_or(|p| *p == 0) && slot.get(i).and_then(|s| mats.get(*s as usize)).is_some_and(|m| skins.contains(m));
                    crate::hide::made(&figure, mesh, hangs, r.human.as_deref(), &r.hides, key, is)
                })?;
                t = crate::hide::coats::filled(&t, m, &skins, 1);
            }
            // What is drawn on that.
            for h in &r.inks {
                let wrong = |message: String| Err(blame(RecipeError { at: h.span.clone(), message, fix: None }));
                if let Some(m) = h.on.iter().find(|m| !figure.mats.contains(m)) {
                    let mats = if has { whole()?.1.clone() } else { figure.mats.clone() };
                    if !mats.contains(m) { return wrong(format!("ink(on={m:?}): nothing of the figure is made of that; it has {}", mats.join(", "))) }
                }
                if skins.is_empty() && h.on.is_empty() { return wrong(format!("ink() does not know which of this body is skin: say on=\"...\", one of {}", figure.mats.join(", "))) }
                let m = marks(serde_json::json!(["ink", h, skins, t.light || person, on(&|m| crate::hide::ink::on_it(h, m, &skins))]), &|mesh, hangs, mats, key| {
                    let slot = slot(mesh);
                    crate::hide::ink::made(&figure, mesh, hangs, r.human.as_deref(), h, key, |i| slot.get(i).and_then(|s| mats.get(*s as usize)).is_some_and(|m| crate::hide::ink::on_it(h, m, &skins)))
                })?;
                t = crate::hide::ink::filled(&t, h, m, &skins);
            }
            // What grew on it or was cut into it has paint of its own, if the recipe gives it none.
            if let Some(more) = crate::rig::graft::painted(r, &t) { t = more }
            if let Some(more) = crate::rig::graft::boned(r, &figure, &skins, &t) { t = more }
            // Then what lies on all of it, in the recipe's order.
            for h in &r.stains {
                let m = marks(serde_json::json!(["stain", h, skins, t.light || person, on(&|m| crate::hide::stain::on_it(h, m, &skins))]), &|mesh, hangs, mats, key| {
                    let slot = slot(mesh);
                    crate::hide::stain::made(&figure, mesh, hangs, r.human.as_deref(), h, key, |i| slot.get(i).and_then(|s| mats.get(*s as usize)).is_some_and(|m| crate::hide::stain::on_it(h, m, &skins)))
                })?;
                t = crate::hide::stain::filled(&t, h, m, &skins);
            }
            Ok(t)
        };
        let done = with(false).and_then(|named| {
            let mut real = || with(true);
            let mut later = || whole().map(|d| (d.0.clone(), d.1.clone()));
            let marked = !skins.is_empty() || !r.inks.is_empty() || !r.stains.is_empty();
            let paint = crate::tex::Paints { t: &named, real: if marked { Some(&mut real) } else { None } };
            let mut f = of(&figure);
            let coat = r.beast.as_ref().filter(|b| b.strands && b.furred()).and_then(|b| crate::rig::beast::coat::Hide::new(b).ok());
            crate::rig::close(&figure, &mut f.mesh, coat.as_ref());
            crate::rig::seen(&figure, &mut f.mesh);
            crate::tex::applied(&mut f, has.then_some(crate::tex::High::Later(from, &mut later)), own, paint, r.done.as_ref().map_or(0.1, |d| if d.ao > 0. { d.ao } else { 0.1 }), &self.baked)?;
            f.mesh.layers.retain(|l| l.name != crate::tex::uv::CLOSE && l.name != crate::tex::uv::SEEN);
            Ok(f)
        });
        clock.at("applied");
        let f = match done { Ok(f) => f, Err(m) => return Err(fault.take().unwrap_or_else(|| wrong(m))) };
        let was = std::mem::take(&mut figure.look.materials);
        let plain = |m: &String| figure.mats.iter().position(|x| x == m).and_then(|i| was.get(i).cloned()).unwrap_or_else(|| crate::gltf::plain_material(m));
        let materials: Vec<serde_json::Value> = f.mats.iter().map(plain).collect();
        (figure.mesh, figure.mats, figure.maps) = (f.mesh, f.mats, f.maps);
        figure.look.materials = materials;
        // Sparser versions are made again from the laid out mesh, so that their UVs fit the pictures.
        let lods = r.done.iter().flat_map(|d| &d.lods).map(|s| figure.fewer(((figure.mesh.faces() as f64 * s) as usize).max(4)).map(|f| Figure { maps: None, clips: Vec::new(), mesh: untinted(f.mesh), ..f }).map_err(wrong)).collect::<Result<_, _>>()?;
        Ok(Body { figure, lods })
    }

    /// A figure with the skin of its `human()` made again with very many triangles, and what each point of
    /// that hangs on. The rest of it is as it was: what is worn asks nothing of it, and it nothing of that.
    fn muscled(&self, r: &FigureRecipe, figure: &Figure, body_key: &Key, files: &Files) -> Result<(relay_mesh::Mesh, Vec<crate::rig::Hang>), RecipeError> {
        let mut bare = FigureRecipe { done: None, texture: None, stuffs: Vec::new(), parts: Vec::new(), clothes: Vec::new(), panels: Vec::new(), plates: Vec::new(), gloves: Vec::new(), faces: Vec::new(), holds: Vec::new(), sim: None, ..r.clone() };
        // On high heels its feet are as its shoes stand them.
        if figure.pitch == 0. { bare.shoes.clear() }
        if let Some(h) = &mut bare.human { h.tris = h.tris.max(FINE) }
        let said = serde_json::to_vec(&bare).unwrap_or_default();
        let key = *blake3::Hasher::new().update(b"muscled").update(if figure.pitch == 0. { &[] } else { body_key }).update(&said).finalize().as_bytes();
        let kept = self.had(&self.bodies, "bodies", &key);
        let fine = match kept {
            Some(b) => b,
            None => { let from = Instant::now(); let b = Arc::new(Body { figure: crate::rig::make::body(&bare, files)?, lods: Vec::new() }); self.keep_if(&self.bodies, "bodies", key, &b, from, Body::whole_on_disk); b }
        };
        // The skin is the first part of either; what grew on it comes in the same order in both, after what else is there.
        let grown = crate::rig::graft::mats(&bare);
        let parts = |f: &Figure| -> Vec<(u32, String)> {
            let all: std::collections::BTreeMap<u32, u32> = f.mesh.u32s("part").unwrap_or_default().iter().copied().zip(f.mesh.u32s("mat").unwrap_or_default().iter().copied()).collect();
            all.into_iter().filter(|(p, _)| *p > 0).map(|(p, m)| (p, f.mats[m as usize].clone())).filter(|(_, m)| grown.contains(m)).collect()
        };
        let (from, to) = (parts(&fine.figure), parts(figure));
        let same = from.iter().map(|p| &p.1).eq(to.iter().map(|p| &p.1));
        let pairs: std::collections::BTreeMap<u32, u32> = std::iter::once((0, 0)).chain(from.iter().zip(&to).filter(|_| same).map(|(a, b)| (a.0, b.0))).collect();
        let of = |f: &Figure, own: &dyn Fn(u32) -> Option<u32>| {
            let mut m = f.mesh.clone();
            m.set_layer("was", relay_mesh::Domain::Point, relay_mesh::Data::U32(Arc::new((0..m.vertices() as u32).collect())));
            let part = m.u32s("part").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; m.faces()]);
            m.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(part.iter().map(|p| own(*p).unwrap_or(*p)).collect())));
            let mut m = m.select_faces(|t| own(part[t]).is_some());
            let held: Vec<crate::rig::Hang> = m.u32s("was").unwrap_or_default().iter().map(|v| f.skin[*v as usize]).collect();
            m.layers.retain(|l| l.name != "was");
            let slot: Vec<u32> = f.mats.iter().map(|n| figure.mats.iter().position(|x| x == n).unwrap_or(0) as u32).collect();
            if let Some(s) = m.u32s("mat").map(|s| s.iter().map(|s| slot[*s as usize]).collect::<Vec<_>>()) { m.set_layer("mat", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(s))) }
            (m, held)
        };
        let (mut mesh, mut held) = of(&fine.figure, &|p| pairs.get(&p).copied());
        let (rest, more) = of(figure, &|p| (!pairs.values().any(|x| *x == p)).then_some(p));
        mesh.append(&rest);
        held.extend(more);
        Ok((mesh, held))
    }

    /// The pictures that repeat, by name.
    pub fn tile(&self, t: &crate::tex::Tile) -> (Arc<crate::tex::Maps>, bool) {
        let mut h = blake3::Hasher::new();
        h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(serde_json::to_string(t).expect("tile").as_bytes());
        let key = *h.finalize().as_bytes();
        if let Some(m) = self.tiles.get(&key) {
            return (m, true);
        }
        let had = self.cache.disk.as_deref().and_then(|d| crate::shelf::maps(d, &key, t));
        let m = Arc::new(had.unwrap_or_else(|| {
            let from = Instant::now();
            let m = crate::tex::tile(t);
            if let Some(d) = self.cache.disk.as_deref().filter(|_| crate::shelf::long(from)) { crate::shelf::put_maps(d, &key, &m) }
            self.was_slow(&t.name, from);
            m
        }));
        self.tiles.put(key, m.clone());
        (m, false)
    }

    /// A repeating picture as covers and water read it; `holes`: its alpha is how much of it there is.
    pub fn laid(&self, t: &crate::tex::Tile, holes: bool) -> Result<Arc<crate::render::cover::Tile>, String> {
        use crate::{render::material::Picture, tex::Kind};
        let key = *blake3::Hasher::new().update(serde_json::to_string(t).expect("tile").as_bytes()).update(&[holes as u8]).finalize().as_bytes();
        if let Some(had) = self.laid.get(&key) { return Ok(had) }
        let maps = self.tile(t).0;
        let read = |k: Kind| maps.get(k).map(|b| Picture::read(b)).transpose();
        let of = Arc::new(crate::render::cover::Tile::with(&read(Kind::Color)?.ok_or("a tile without colour")?, read(Kind::Normal)?.as_ref(), read(Kind::Orm)?.as_ref(), holes));
        self.laid.put_of(key, of.clone(), of.bytes());
        Ok(of)
    }

    /// Keeps in mind what took long to make since `from`, for an answer that is to say where its time went.
    fn was_slow(&self, name: &str, from: Instant) {
        let long = from.elapsed();
        if long < crate::shelf::LONG { return }
        let mut all = self.slow.lock().unwrap_or_else(|e| e.into_inner());
        if all.len() >= 256 { all.remove(0); }
        all.push((Instant::now(), name.to_string(), long.as_secs_f64()));
    }

    /// What of a recipe took long to make since then, each with its seconds.
    pub fn slow_since(&self, from: Instant, recipe: &Recipe) -> Vec<(String, f64)> {
        let all = self.slow.lock().unwrap_or_else(|e| e.into_inner());
        let mine = |n: &str| recipe.assets.iter().any(|a| a.name == n) || recipe.tiles.iter().any(|t| t.name == n) || recipe.figures.iter().any(|f| f.name == n);
        let mut out: Vec<(String, f64)> = Vec::new();
        for (_, n, s) in all.iter().filter(|x| x.0 >= from && mine(&x.1)) {
            match out.iter_mut().find(|o| o.0 == *n) { Some(o) => o.1 = o.1.max(*s), None => out.push((n.clone(), *s)) }
        }
        out
    }

    /// One asset, through the cache.
    pub fn asset(&self, asset: &AssetRecipe, files: &Files) -> Result<Outcome, RecipeError> {
        let t = Instant::now();
        let mut mats = slots(asset);
        let keys: Vec<Key> = asset.parts.iter().enumerate().map(|(i, p)| part_key(&asset.name, i as u32, slot_of(&mats, p), p, files)).collect();
        let mut key = asset_key(asset, &keys);
        if let Some(t) = asset.texture.as_ref().filter(|t| !t.high.is_empty()) {
            let mut h = blake3::Hasher::new();
            h.update(&key);
            t.high.iter().enumerate().for_each(|(i, p)| { h.update(&part_key(&asset.name, i as u32, [0; 2], p, files)); });
            key = *h.finalize().as_bytes();
        }
        if let Some(b) = self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).get(&key) {
            return Ok(Outcome { name: asset.name.clone(), built: b, cached: true, parts_built: 0, parts_cached: asset.parts.len(), ms: ms(t), at: None });
        }
        let _now = crate::now::doing(&asset.span.file, asset.name.clone());
        // Which pictures its shape was laid out for, whatever is painted in them.
        let laid = asset.texture.as_ref().map(|t| {
            let bare = crate::tex::Texture { mats: Vec::new(), over: Vec::new(), quick: None, shown: None, ..t.clone() };
            *blake3::Hasher::new().update(b"laid").update(&asset_key(&AssetRecipe { texture: Some(bare), stuffs: Vec::new(), ..asset.clone() }, &keys)).finalize().as_bytes()
        });
        if let Some(small) = asset.texture.as_ref().and_then(|t| t.small()) {
            // A quick look after the whole was made paints over the pictures there are, however large: laid out again on small ones it took
            // ten times as long as another colour does.
            let there = laid.and_then(|k| crate::shelf::thing::<u32>(self.cache.disk.as_deref()?, "size", &k)).is_some();
            let small = if there { crate::tex::Texture { quick: None, shown: None, ..asset.texture.clone().expect("it has one") } } else { small };
            return self.asset(&AssetRecipe { texture: Some(small), ..asset.clone() }, files);
        }
        let worn = crate::tex::stuff::worn(&asset.name, asset.texture.as_ref(), &asset.stuffs);
        // What took long to finish the last time lies on disk, all of it.
        let kept = self.cache.disk.as_deref().filter(|_| asset.texture.is_none() && asset.done.as_ref().is_none_or(|d| d.shatter.is_none()));
        if let Some(b) = kept.and_then(|d| crate::shelf::built(d, &key, &asset.name, &worn)).map(Arc::new) {
            self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).put(key, b.clone(), b.bytes());
            return Ok(Outcome { name: asset.name.clone(), built: b, cached: true, parts_built: 0, parts_cached: asset.parts.len(), ms: ms(t), at: None });
        }
        let fine: Vec<Option<(crate::recipe::Shape, Option<u32>)>> = asset.parts.iter().map(|p| {
            let (of, tris) = crate::sculpt::fine(&p.shape)?;
            // What a stone has by itself gives way to what done() says.
            Some((of, tris.filter(|_| asset.done.as_ref().is_none_or(|d| d.tris.is_none()) || crate::sculpt::said(&p.shape))))
        }).collect();
        let mut parts: Vec<Option<Arc<Mesh>>> = {
            let mut lru = self.cache.parts.lock().unwrap_or_else(|e| e.into_inner());
            keys.iter().map(|k| lru.get(k)).collect()
        };
        let missing: Vec<usize> = (0..parts.len()).filter(|&i| parts[i].is_none()).collect();
        let made: Vec<(usize, Arc<Mesh>)> = missing.par_iter().map(|&i| {
            let _now = crate::jobs::doing(|| format!("makes part {} of {}", i + 1, asset.name));
            let p = &asset.parts[i];
            let [s, n] = slot_of(&mats, p);
            // What took long the last time lies on disk.
            if let Some(m) = self.cache.disk.as_deref().and_then(|d| crate::shelf::mesh(d, &keys[i])) { return Ok((i, Arc::new(m))) }
            let from = Instant::now();
            let keep = |m: Mesh| {
                if let Some(d) = self.cache.disk.as_deref().filter(|_| crate::shelf::long(from)) { crate::shelf::put_mesh(d, &keys[i], &m) }
                m
            };
            if let Some((shape, _)) = &fine[i] {
                // A sculpted one is made whole here; what the game gets of it is thinned below.
                let own = crate::shapes::shape_mesh(shape, files).map_err(|message| RecipeError { at: p.span.clone(), message, fix: None })?;
                return Ok((i, Arc::new(keep(own))));
            }
            // A solid that cannot be made is the recipe line's fault, said there.
            part_mesh(p, &asset.name, i as u32, s, n, files).map(|m| (i, Arc::new(keep(m)))).map_err(|message| RecipeError { at: p.span.clone(), message, fix: None })
        }).collect::<Result<_, _>>()?;
        {
            let mut lru = self.cache.parts.lock().unwrap_or_else(|e| e.into_inner());
            for (i, m) in &made {
                // A sculpted one is soon made again beside what is baked of it: it goes sooner.
                lru.put(keys[*i], m.clone(), m.bytes() * if fine[*i].is_some() { 3 } else { 1 });
            }
        }
        for (i, m) in made {
            parts[i] = Some(m);
        }
        let mut parts: Vec<Arc<Mesh>> = parts.into_iter().map(|p| p.expect("built")).collect();
        // Sculpted parts as they were made, and thinned: the one is painted from, the other the game gets.
        let mut whole_parts: Vec<Option<Arc<Mesh>>> = vec![None; parts.len()];
        if fine.iter().any(Option::is_some) {
            let most = asset.done.as_ref().and_then(|d| d.tris);
            let counts = shares(&parts, &fine, most);
            let made: Vec<Option<(Mesh, Mesh)>> = parts.par_iter().enumerate().map(|(i, own)| {
                let (_, asked) = fine[i].as_ref()?;
                let p = &asset.parts[i];
                let [s, n] = slot_of(&mats, p);
                // Which faces a cut made matters only where they are of another stuff.
                let mut own = Mesh::clone(own);
                if p.inside.is_none() {
                    own.layers.retain(|l| l.name != "inner");
                }
                let low = crate::sculpt::net::thin(&own, counts[i] as usize, asked.is_some() || most.is_some());
                let place = |m: Mesh| crate::shapes::placed(m, p, &asset.name, i as u32, s, n);
                let mut own = place(own);
                own.layers.retain(|l| !matches!(l.name.as_str(), "uv" | "wear" | "rand"));
                Some((place(low), own))
            }).collect();
            for (i, m) in made.into_iter().enumerate() {
                if let Some((low, own)) = m {
                    parts[i] = Arc::new(low);
                    whole_parts[i] = Some(Arc::new(own));
                }
            }
        }
        let sculpted = whole_parts.iter().any(Option::is_some);
        let done = asset.done.clone().unwrap_or(Done { collide: Collide::Hull, ao: 0.10, sharp: 50., lods: Vec::new(), shatter: None, tris: None, full: false });
        let wrong = |message: String| RecipeError { at: asset.span.clone(), message, fix: None };
        // What is forged comes out light where there are pictures to hold its fine shape.
        let mut forged = Vec::new();
        if asset.texture.is_some() && !done.full {
            let is: Vec<bool> = asset.parts.iter().zip(&whole_parts).map(|(p, w)| w.is_none() && crate::forge::light::thins(&p.shape)).collect();
            let lies: Vec<bool> = asset.parts.iter().zip(&is).map(|(p, is)| *is && crate::forge::light::lies(&p.shape)).collect();
            if is.contains(&true) {
                let few: Vec<Arc<Mesh>> = parts.par_iter().zip(&is).zip(&asset.parts).map(|((p, is), of)| if *is { Arc::new(crate::forge::light::fewer(p, crate::forge::light::hair(&of.shape))) } else { p.clone() }).collect();
                let of = |l: &[Arc<Mesh>]| -> Vec<Mesh> { l.iter().map(|m| Mesh::clone(m)).collect() };
                let (all, less) = (of(&parts), of(&few));
                let shown: Vec<bool> = asset.parts.iter().map(|p| asset.texture.as_ref().is_some_and(|t| t.mats.iter().any(|m| m.0 == p.mat))).collect();
                let told = crate::forge::light::laid_on(&all.iter().collect::<Vec<_>>(), &less.iter().collect::<Vec<_>>(), &lies, &shown);
                for (i, [on, gone]) in told.into_iter().enumerate().filter(|x| is[x.0]) {
                    let whole = std::mem::replace(&mut parts[i], few[i].clone());
                    if !gone.contains(&true) { whole_parts[i] = Some(whole); continue }
                    parts[i] = Arc::new(few[i].select_faces(|t| !gone[t]));
                    whole_parts[i] = Some(Arc::new(whole.select_faces(|t| !on[t])));
                    let mut lies = whole.select_faces(|t| on[t]);
                    let n = lies.faces();
                    lies.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(vec![asset.parts.len() as u32; n])));
                    forged.push(Arc::new(lies));
                }
            }
        }
        let baked = whole_parts.iter().any(Option::is_some);
        let finished = match &asset.texture {
            None => finish(&asset.name, Assembled { mesh: join(&parts), mats: mats.clone() }, &done, &asset.hulls),
            Some(t) => {
                // What the game gets, and what its pictures are baked from when that is more.
                let mut f = if t.light {
                    let mut light = crate::tex::lighter(asset);
                    light.parts.iter_mut().zip(&whole_parts).filter(|(_, f)| f.is_some()).for_each(|(p, _)| p.shape = crate::recipe::Shape::Box { size: [1.; 3], bev: 0., seg: 1 });
                    let mut low = crate::build::part_meshes(&light, files).map_err(wrong)?;
                    low.iter_mut().zip(&parts).zip(&whole_parts).filter(|(_, f)| f.is_some()).for_each(|((l, p), _)| *l = Mesh::clone(p));
                    finish(&asset.name, Assembled { mesh: join(&low.iter().collect::<Vec<_>>()), mats: mats.clone() }, &done, &asset.hulls)
                } else {
                    finish(&asset.name, Assembled { mesh: join(&parts), mats: mats.clone() }, &done, &asset.hulls)
                };
                let whole: Vec<Arc<Mesh>> = whole_parts.iter().zip(&parts).map(|(w, p)| w.as_ref().unwrap_or(p).clone()).chain((!forged.is_empty()).then(|| Arc::new(join(&forged)))).collect();
                let high = if t.light || !t.high.is_empty() || baked { Some(detailed(&asset.name, &whole, &mats, t, done.sharp, files)?) } else { None };
                let t = &match t.auto && sculpted { true => crate::tex::sized(t, &f.mesh), false => t.clone() };
                crate::tex::apply(&mut f, high, parts.len() as u32, t, if done.ao > 0. { done.ao } else { 0.1 }, &self.baked).map_err(|message| RecipeError { at: t.span.clone(), message, fix: None })?;
                f
            }
        };
        let mut lods = Vec::new();
        let faces = finished.mesh.faces();
        let auto = done.lods == [0.];
        // What grows is grown again with less on it; the rest has triangles taken away.
        let grown: Vec<bool> = asset.parts.iter().map(|p| finished.maps.is_none() && crate::model::at_level(&p.shape, 1).is_some()).collect();
        let levels = if !auto { done.lods.clone() } else if grown.contains(&true) { [0.4, 0.15, 0.045].iter().copied().filter(|s| s * faces as f64 >= 40.).collect() } else { crate::model::order::chain(faces) };
        for (i, share) in levels.iter().enumerate() {
            let mesh = if grown.contains(&true) {
                let level = if auto { i as u8 + 1 } else { [0.4, 0.15, 0.045].iter().position(|s| *share >= s * 0.7).unwrap_or(2) as u8 + 1 };
                let made: Vec<Mesh> = asset.parts.par_iter().enumerate().map(|(i, p)| {
                    let [s, n] = slot_of(&mats, p);
                    let one = |shape: &crate::recipe::Shape| part_mesh(&crate::recipe::Part { shape: shape.clone(), ..p.clone() }, &asset.name, i as u32, s, n, files);
                    match crate::model::at_level(&p.shape, level).filter(|_| grown[i]) {
                        Some(far) => one(&far),
                        None => crate::solid::fewer(&parts[i], ((parts[i].faces() as f64 * share) as usize).max(4), 0.),
                    }
                }).collect::<Result<_, _>>().map_err(wrong)?;
                finish(&asset.name, Assembled { mesh: join(&made.iter().collect::<Vec<_>>()), mats: mats.clone() }, &Done { collide: Collide::No, ..done.clone() }, &[]).mesh
            } else {
                crate::solid::fewer(&finished.mesh, ((faces as f64 * share) as usize).max(4), 0.).map_err(wrong)?
            };
            let mesh = if finished.maps.is_some() { untinted(mesh) } else { mesh };
            // One that saves next to nothing is one more file to load.
            if auto && lods.last().map_or(faces, |l: &(usize, Vec<u8>)| l.0) * 4 < mesh.faces() * 5 { continue }
            // The nearest one's pictures serve them all: only their material's name is here.
            let far = Finished { mesh, collision: Vec::new(), maps: None, ..finished.clone() };
            let plain: Vec<_> = worn.iter().map(|s| crate::tex::stuff::Stuff { leaf: None, ..s.clone() }).collect();
            lods.push((far.mesh.faces(), dressed(crate::gltf::write_glb(&far), &plain)));
        }
        let mut pieces = Vec::new();
        if let Some(s) = &done.shatter {
            // A painted asset is broken as it was laid out, so its pieces wear the same pictures.
            let mut parts = parts;
            if finished.maps.is_some() {
                let of = finished.mesh.u32s("part").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; finished.mesh.faces()]);
                parts = (0..=of.iter().copied().max().unwrap_or(0)).map(|p| Arc::new(finished.mesh.select_faces(|f| of[f] == p))).filter(|m| m.faces() > 0).collect();
                mats = finished.mats.clone();
            }
            if !mats.contains(&s.mat) {
                mats.push(s.mat.clone());
            }
            let slot = mats.iter().position(|m| *m == s.mat).unwrap_or(0) as u32;
            let plain = Done { collide: Collide::Hull, lods: Vec::new(), shatter: None, ..done.clone() };
            let broken = crate::solid::shatter(&parts, s.n as usize, s.seed, s.along, slot).map_err(wrong)?;
            pieces = broken.into_par_iter().enumerate().map(|(i, (mesh, at))| {
                let name = format!("{}_S{i:02}", asset.name);
                let mut h = blake3::Hasher::new();
                h.update(&key).update(name.as_bytes());
                let mut f = finish(&name, Assembled { mesh, mats: mats.clone() }, &plain, &[]);
                if let Some(maps) = &finished.maps {
                    f.worn = maps.all().map(|m| m.material.clone()).collect();
                    f.mesh = untinted(f.mesh);
                }
                (Arc::new(whole(*h.finalize().as_bytes(), f, &worn)), at)
            }).collect();
        }
        let mut cloth = Vec::new();
        for (i, p) in asset.parts.iter().enumerate() {
            let mut said = Vec::new();
            crate::cloth::said(&p.shape, files, &mut said);
            cloth.extend(said.into_iter().map(|s| (i, s)));
        }
        let built = Arc::new(Built { lods, pieces, cloth, ..whole(key, finished, &worn) });
        self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).put(key, built.clone(), built.bytes());
        if let Some(d) = kept.filter(|_| crate::shelf::long(t)) { crate::shelf::put_built(d, &built) }
        if let (Some(d), Some(k), Some(x)) = (self.cache.disk.clone(), laid, asset.texture.as_ref().filter(|_| crate::shelf::long(t))) {
            let px = x.size;
            crate::shelf::later(move || if crate::shelf::thing::<u32>(&d, "size", &k) != Some(px) { crate::shelf::put_thing(&d, "size", &k, &px) });
        }
        self.was_slow(&asset.name, t);
        Ok(Outcome { name: asset.name.clone(), built, cached: false, parts_built: missing.len(), parts_cached: asset.parts.len() - missing.len(), ms: ms(t), at: None })
    }

    /// Short text for logs: the asset key.
    pub fn key_text(o: &Outcome) -> String {
        hex(&o.built.key)[..16].to_string()
    }
}

/// The mesh a texture is baked from: the parts as they are written, then what `high` lays on them;
/// and its materials.
fn detailed(name: &str, parts: &[Arc<Mesh>], mats: &[String], t: &crate::tex::Texture, sharp: f64, files: &Files) -> Result<(Mesh, Vec<String>), RecipeError> {
    let mut mats = mats.to_vec();
    let mut all = parts.to_vec();
    for p in &t.high {
        if !mats.contains(&p.mat) {
            mats.push(p.mat.clone());
        }
        let s = slot_of(&mats, p)[0];
        all.push(Arc::new(part_mesh(p, name, all.len() as u32, s, s, files).map_err(|message| RecipeError { at: p.span.clone(), message, fix: None })?));
    }
    let done = Done { collide: Collide::No, ao: 0., sharp, lods: Vec::new(), shatter: None, tris: None, full: false };
    // What is sculpted is one smooth skin, and too many points to look for anything else on.
    let (smooth, rest): (Vec<_>, Vec<_>) = all.iter().partition(|m| crate::sculpt::net::marked(m) && m.faces() > 60_000);
    let mut out = if rest.is_empty() { Mesh::new() } else { finish(name, Assembled { mesh: join(&rest.into_iter().cloned().collect::<Vec<_>>()), mats: mats.clone() }, &done, &[]).mesh };
    for m in smooth {
        let net = crate::sculpt::net::Net::bare(m);
        let ways = net.normals(&net.round());
        let mut m = Mesh::clone(m);
        m.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(Arc::new(m.corner_verts.par_iter().map(|v| ways[*v as usize]).collect())));
        out.append(&m);
    }
    Ok((out, mats))
}

/// How many triangles each sculpted part is thinned to: more for a larger skin, more for one that needs
/// them to keep its shape (a keyhole in a plate, a ring), and never all for one.
fn shares(parts: &[Arc<Mesh>], fine: &[Option<(crate::recipe::Shape, Option<u32>)>], most: Option<u32>) -> Vec<u32> {
    let areas: Vec<f64> = parts.par_iter().zip(fine).map(|(p, f)| if f.is_some() { crate::sculpt::net::Net::bare(p).area() as f64 } else { 0. }).collect();
    let all: f64 = areas.iter().sum();
    let sum: f64 = areas.iter().map(|a| a.powf(0.6)).sum::<f64>().max(1e-12);
    // Forty thousand hold a prop's outline close up; what is larger than a man gets more.
    let most = most.map_or(40_000. * (all / 2.2).powf(0.4).clamp(1., 3.), f64::from);
    // What each takes to keep within a hair, a wider one, and so on: a hair of the whole's size and of its
    // own, as a small thing is looked at from nearer.
    let size = |p: &Mesh| p.bounds().map_or(0., |(lo, hi)| relay_mesh::math::len(relay_mesh::math::sub(hi, lo)));
    let whole = parts.iter().map(|p| size(p)).fold(0., f32::max);
    let needs: Vec<[usize; 6]> = parts.par_iter().zip(fine).map(|(p, f)| if f.is_some() && fine.len() > 1 { crate::sculpt::net::needs(p, (whole * size(p)).sqrt() * 1.5e-4) } else { [0; 6] }).collect();
    // As wide a hair for all as two thirds of the triangles reach for; the last third goes by size.
    let at = |n: &[usize; 6], wide: f64| { let k = (wide as usize).min(4); n[k] as f64 + (n[k + 1] as f64 - n[k] as f64) * (wide - k as f64) };
    let (mut lo, mut hi) = (0., 5.);
    for _ in 0..12 {
        let mid = (lo + hi) / 2.;
        if needs.iter().map(|n| at(n, mid)).sum::<f64>() > most * 0.65 { lo = mid } else { hi = mid }
    }
    let need = needs.iter().map(|n| at(n, hi)).sum::<f64>();
    let share = |a: f64, n: &[usize; 6]| if need > 0. { 0.35 * a.powf(0.6) / sum + 0.65 * at(n, hi) / need } else { a.powf(0.6) / sum };
    areas.iter().zip(&needs).zip(fine).map(|((a, n), f)| f.as_ref().and_then(|f| f.1).unwrap_or(((most * share(*a, n)) as u32).max((most / 200.).clamp(60., 400.) as u32))).collect()
}

/// So many of a kind, those used last; fewer where all that is kept is over its limit ([`crate::keep`]).
struct Kept<T>(Mutex<crate::cache::Lru<T>>);

impl<T: Send + Sync + 'static> Kept<T> {
    fn new(most: usize) -> Kept<T> { Kept(Mutex::new(crate::cache::Lru::new(most))) }
    fn open(&self) -> std::sync::MutexGuard<'_, crate::cache::Lru<T>> { self.0.lock().unwrap_or_else(|e| e.into_inner()) }
    fn get(&self, key: &Key) -> Option<Arc<T>> { self.open().get(key) }
    /// All that are so, the one used last first.
    fn those(&self, is: impl Fn(&T) -> bool) -> Vec<Arc<T>> { self.open().those(is) }
    fn put(&self, key: Key, v: Arc<T>) { self.put_of(key, v, 1) }
    /// One that counts for so much of the most there may be.
    fn put_of(&self, key: Key, v: Arc<T>, much: usize) { self.open().put(key, v, much) }
}

/// A finished asset with its file and what is said of it.
/// A figure's materials are what was said of them.
fn looked(f: &mut Figure, worn: &[Stuff]) {
    if worn.is_empty() { return }
    if f.look.materials.len() != f.mats.len() {
        f.look.materials = f.mats.iter().map(|m| crate::gltf::plain_material(m)).collect();
    }
    let Figure { look, mats, .. } = f;
    look.materials.iter_mut().zip(mats.iter()).filter_map(|(m, n)| Some((m, worn.iter().find(|s| s.name == *n)?))).for_each(|(m, s)| s.onto(m));
}

fn whole(key: Key, finished: Finished, stuffs: &[Stuff]) -> Built {
    let glb = dressed(crate::gltf::write_glb(&finished), stuffs);
    let report = finished.mesh.weld(1e-6).report();
    let looks = crate::check::looks(&finished.mesh);
    Built { key, finished, glb, report, lods: Vec::new(), pieces: Vec::new(), cloth: Vec::new(), looks, stuffs: stuffs.to_vec() }
}

/// Whether `name` is a piece of `of`: `SM_Jug_S03` of `SM_Jug`.
fn is_piece(name: &str, of: &str) -> bool {
    name.strip_prefix(of).and_then(|r| r.strip_prefix("_S")).is_some_and(|n| n.len() >= 2 && n.bytes().all(|b| b.is_ascii_digit()))
}

fn recipe_key(file: &str, source: &str) -> Key {
    let mut h = blake3::Hasher::new();
    h.update(crate::cache::ENGINE_VERSION.as_bytes());
    h.update(&(file.len() as u64).to_le_bytes());
    h.update(file.as_bytes());
    h.update(source.as_bytes());
    *h.finalize().as_bytes()
}

fn ms(t: Instant) -> f64 {
    t.elapsed().as_secs_f64() * 1e3
}

/// What wears the pictures of another file: its corners white, or its shade would be on it twice.
fn untinted(mut m: Mesh) -> Mesh {
    let n = m.corners();
    m.set_layer("color", relay_mesh::Domain::Corner, relay_mesh::Data::Rgba8(Arc::new(vec![[255; 4]; n])));
    m
}

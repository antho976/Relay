//! Builds a recipe's assets through the cache: parts that did not change, and whole assets that
//! did not change, are not built again. What the daemon, the CLI and the benches call.

use crate::build::{join, slot_of, slots, Assembled};
use crate::cache::{asset_key, hex, part_key, Cache, Key};
use crate::finish::{finish, Finished};
use crate::recipe::{AssetRecipe, Collide, Done, Recipe, RecipeError};
use crate::shapes::part_mesh;
use crate::solid::Files;
use rayon::prelude::*;
use relay_mesh::{Mesh, Report};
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
}

impl Built {
    pub fn bytes(&self) -> usize {
        self.finished.mesh.bytes() + self.glb.len() + self.finished.collision.iter().map(Mesh::bytes).sum::<usize>() + self.lods.iter().map(|l| l.1.len()).sum::<usize>() + self.pieces.iter().map(|p| p.0.bytes()).sum::<usize>()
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

pub struct Engine {
    pub cache: Cache,
    /// Recipes already evaluated, by their file name and text. A recipe reads nothing else (no
    /// `load`, no clock, no files), so the same text always gives the same recipe.
    recipes: Mutex<Vec<(Key, Arc<Recipe>)>>,
    /// Files recipes read, by path, size and time, so one that did not change is not hashed again.
    read: Mutex<Vec<Read>>,
}

struct Read {
    stamp: (std::path::PathBuf, u64, Option<std::time::SystemTime>),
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
        Engine { cache, recipes: Mutex::new(Vec::new()), read: Mutex::new(Vec::new()) }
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
        let wanted: Vec<&AssetRecipe> = recipe.assets.iter().filter(|a| a.done.is_some() && (only.is_empty() || only.iter().any(|o| *o == a.name || is_piece(o, &a.name)))).collect();
        let files = self.files(root, &recipe)?;
        let made: Vec<Outcome> = wanted.par_iter().map(|a| self.asset(a, &files)).collect::<Result<_, _>>()?;
        let mut out = Vec::with_capacity(made.len());
        for o in made {
            let pieces: Vec<Outcome> = o.built.pieces.iter().map(|(b, at)| Outcome { name: b.finished.name.clone(), built: b.clone(), cached: o.cached, parts_built: 0, parts_cached: 0, ms: 0., at: Some(*at) }).collect();
            out.push(o);
            out.extend(pieces);
        }
        if !only.is_empty() {
            out.retain(|o| only.iter().any(|n| *n == o.name || is_piece(&o.name, n)));
        }
        Ok((recipe, out, eval_ms))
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
            let mut kept = self.read.lock().unwrap_or_else(|e| e.into_inner());
            if let Some(i) = kept.iter().position(|r| r.stamp == stamp) {
                let r = kept.remove(i);
                out.insert(path.clone(), (r.key, r.figure.clone()));
                kept.insert(0, r);
                continue;
            }
            drop(kept);
            let bytes = std::fs::read(&p).map_err(|e| bad(format!("{path}: {e}")))?;
            let name = p.file_stem().and_then(|s| s.to_str()).unwrap_or("file").to_string();
            let figure = Arc::new(crate::rig::Figure::read(&bytes, &name).map_err(|e| bad(format!("{path}: {e}")))?);
            let key = *blake3::hash(&bytes).as_bytes();
            out.insert(path.clone(), (key, figure.clone()));
            let mut kept = self.read.lock().unwrap_or_else(|e| e.into_inner());
            kept.insert(0, Read { stamp, key, figure });
            kept.truncate(FILES_KEPT);
        }
        Ok(out)
    }

    /// One asset, through the cache.
    pub fn asset(&self, asset: &AssetRecipe, files: &Files) -> Result<Outcome, RecipeError> {
        let t = Instant::now();
        let mut mats = slots(asset);
        let keys: Vec<Key> = asset.parts.iter().enumerate().map(|(i, p)| part_key(&asset.name, i as u32, slot_of(&mats, p), p, files)).collect();
        let key = asset_key(asset, &keys);
        if let Some(b) = self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).get(&key) {
            return Ok(Outcome { name: asset.name.clone(), built: b, cached: true, parts_built: 0, parts_cached: asset.parts.len(), ms: ms(t), at: None });
        }
        let mut parts: Vec<Option<Arc<Mesh>>> = {
            let mut lru = self.cache.parts.lock().unwrap_or_else(|e| e.into_inner());
            keys.iter().map(|k| lru.get(k)).collect()
        };
        let missing: Vec<usize> = (0..parts.len()).filter(|&i| parts[i].is_none()).collect();
        let made: Vec<(usize, Arc<Mesh>)> = missing.par_iter().map(|&i| {
            let p = &asset.parts[i];
            let [s, n] = slot_of(&mats, p);
            // A solid that cannot be made is the recipe line's fault, said there.
            part_mesh(p, &asset.name, i as u32, s, n, files).map(|m| (i, Arc::new(m))).map_err(|message| RecipeError { at: p.span.clone(), message, fix: None })
        }).collect::<Result<_, _>>()?;
        {
            let mut lru = self.cache.parts.lock().unwrap_or_else(|e| e.into_inner());
            for (i, m) in &made {
                lru.put(keys[*i], m.clone(), m.bytes());
            }
        }
        for (i, m) in made {
            parts[i] = Some(m);
        }
        let parts: Vec<Arc<Mesh>> = parts.into_iter().map(|p| p.expect("built")).collect();
        let done = asset.done.clone().unwrap_or(Done { collide: Collide::Hull, ao: 0.10, sharp: 50., lods: Vec::new(), shatter: None });
        let finished = finish(&asset.name, Assembled { mesh: join(&parts), mats: mats.clone() }, &done, &asset.hulls);
        let wrong = |message: String| RecipeError { at: asset.span.clone(), message, fix: None };
        let mut lods = Vec::new();
        for share in &done.lods {
            let mesh = crate::solid::fewer(&finished.mesh, ((finished.mesh.faces() as f64 * share) as usize).max(4), 0.).map_err(wrong)?;
            let far = Finished { mesh, collision: Vec::new(), ..finished.clone() };
            lods.push((far.mesh.faces(), crate::gltf::write_glb(&far)));
        }
        let mut pieces = Vec::new();
        if let Some(s) = &done.shatter {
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
                let f = finish(&name, Assembled { mesh, mats: mats.clone() }, &plain, &[]);
                (Arc::new(whole(*h.finalize().as_bytes(), f)), at)
            }).collect();
        }
        let built = Arc::new(Built { lods, pieces, ..whole(key, finished) });
        self.cache.disk_put(&key, &built.glb);
        self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).put(key, built.clone(), built.bytes());
        Ok(Outcome { name: asset.name.clone(), built, cached: false, parts_built: missing.len(), parts_cached: asset.parts.len() - missing.len(), ms: ms(t), at: None })
    }

    /// Short text for logs: the asset key.
    pub fn key_text(o: &Outcome) -> String {
        hex(&o.built.key)[..16].to_string()
    }
}

/// A finished asset with its file and what is said of it.
fn whole(key: Key, finished: Finished) -> Built {
    let glb = crate::gltf::write_glb(&finished);
    let report = finished.mesh.weld(1e-6).report();
    Built { key, finished, glb, report, lods: Vec::new(), pieces: Vec::new() }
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

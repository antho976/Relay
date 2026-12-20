//! Builds a recipe's assets through the cache: parts that did not change, and whole assets that
//! did not change, are not built again. What the daemon, the CLI and the benches call.

use crate::build::{join, slots, Assembled};
use crate::cache::{asset_key, hex, part_key, Cache, Key};
use crate::finish::{finish, Finished};
use crate::recipe::{AssetRecipe, Collide, Done, Recipe, RecipeError};
use crate::shapes::part_mesh;
use rayon::prelude::*;
use relay_mesh::{Mesh, Report};
use std::sync::{Arc, Mutex};
use std::time::Instant;

/// A finished asset with its file and its report, as the cache keeps it.
pub struct Built {
    pub key: Key,
    pub finished: Finished,
    pub glb: Vec<u8>,
    pub report: Report,
}

impl Built {
    pub fn bytes(&self) -> usize {
        self.finished.mesh.bytes() + self.glb.len() + self.finished.collision.iter().map(Mesh::bytes).sum::<usize>()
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
}

/// How many evaluated recipes an engine keeps, newest first.
const RECIPES_KEPT: usize = 8;

pub struct Engine {
    pub cache: Cache,
    /// Recipes already evaluated, by their file name and text. A recipe reads nothing else (no
    /// `load`, no clock, no files), so the same text always gives the same recipe.
    recipes: Mutex<Vec<(Key, Arc<Recipe>)>>,
}

impl Default for Engine {
    fn default() -> Engine {
        Engine::new(Cache::new(1 << 30, None))
    }
}

impl Engine {
    pub fn new(cache: Cache) -> Engine {
        Engine { cache, recipes: Mutex::new(Vec::new()) }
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

    /// Runs a recipe and builds the assets named in `only` (all when empty), each on its own thread.
    pub fn build(&self, file: &str, source: &str, only: &[String]) -> Result<(Arc<Recipe>, Vec<Outcome>, f64), RecipeError> {
        let t = Instant::now();
        let recipe = self.recipe(file, source)?;
        let eval_ms = t.elapsed().as_secs_f64() * 1e3;
        let wanted: Vec<&AssetRecipe> = recipe.assets.iter().filter(|a| a.done.is_some() && (only.is_empty() || only.contains(&a.name))).collect();
        let outcomes = wanted.par_iter().map(|a| self.asset(a)).collect();
        Ok((recipe, outcomes, eval_ms))
    }

    /// One asset, through the cache.
    pub fn asset(&self, asset: &AssetRecipe) -> Outcome {
        let t = Instant::now();
        let mats = slots(asset);
        let slot_of = |p: &crate::recipe::Part| mats.iter().position(|m| *m == p.mat).unwrap_or(0) as u32;
        let keys: Vec<Key> = asset.parts.iter().enumerate().map(|(i, p)| part_key(&asset.name, i as u32, slot_of(p), p)).collect();
        let key = asset_key(asset, &keys);
        if let Some(b) = self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).get(&key) {
            return Outcome { name: asset.name.clone(), built: b, cached: true, parts_built: 0, parts_cached: asset.parts.len(), ms: ms(t) };
        }
        let mut parts: Vec<Option<Arc<Mesh>>> = {
            let mut lru = self.cache.parts.lock().unwrap_or_else(|e| e.into_inner());
            keys.iter().map(|k| lru.get(k)).collect()
        };
        let missing: Vec<usize> = (0..parts.len()).filter(|&i| parts[i].is_none()).collect();
        let made: Vec<(usize, Arc<Mesh>)> = missing.par_iter().map(|&i| (i, Arc::new(part_mesh(&asset.parts[i], &asset.name, i as u32, slot_of(&asset.parts[i]))))).collect();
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
        let done = asset.done.clone().unwrap_or(Done { collide: Collide::Hull, ao: 0.10, sharp: 50. });
        let finished = finish(&asset.name, Assembled { mesh: join(&parts), mats }, &done, &asset.hulls);
        let glb = crate::gltf::write_glb(&finished);
        let report = finished.mesh.weld(1e-6).report();
        let built = Arc::new(Built { key, finished, glb, report });
        self.cache.disk_put(&key, &built.glb);
        self.cache.assets.lock().unwrap_or_else(|e| e.into_inner()).put(key, built.clone(), built.bytes());
        Outcome { name: asset.name.clone(), built, cached: false, parts_built: missing.len(), parts_cached: asset.parts.len() - missing.len(), ms: ms(t) }
    }

    /// Short text for logs: the asset key.
    pub fn key_text(o: &Outcome) -> String {
        hex(&o.built.key)[..16].to_string()
    }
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

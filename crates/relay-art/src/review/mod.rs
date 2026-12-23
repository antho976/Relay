//! Judging work (docs/ART.md, "Reviewing"): what an agent asks before it says a thing is done.

pub mod aim;
pub mod body;
pub mod brief;
pub mod compare;
pub mod cut;
pub mod matching;
pub mod measure;
pub mod model;
pub mod see;
pub mod snap;
pub mod topic;
pub mod trace;
pub mod verdict;

use crate::rig::calls::is_figure_file;
use crate::service::{fail, Service};
use body::Body;
use serde_json::{json, Value};
use std::path::Path;
use std::sync::Arc;

type Answer = Result<Value, Value>;

pub(crate) fn s<'a>(req: &'a Value, k: &str) -> Option<&'a str> {
    req.get(k).and_then(Value::as_str)
}

impl Service {
    /// One thing to look at: an asset or a figure of a recipe by its name, the only one when none
    /// is said, or what a file holds.
    pub(crate) fn thing(&self, root: &Path, rel: &str, name: Option<&str>) -> Result<Arc<Body>, Value> {
        if is_figure_file(rel) {
            let f = self.figure(root, rel, None)?;
            let bytes = std::fs::read(crate::service::inside(root, rel)?).map_err(|e| fail(format!("{rel}: {e}")))?;
            return Ok(Body::of_figure(&f, *blake3::hash(&bytes).as_bytes(), None, ""));
        }
        let (_, text) = Self::read_recipe(root, rel)?;
        let recipe = self.engine.recipe(rel, &text).map_err(|e| json!({"ok": false, "error": e}))?;
        let all: Vec<&str> = recipe.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.as_str()).chain(recipe.figures.iter().map(|f| f.name.as_str())).collect();
        let name = match name {
            Some(n) => n,
            None if all.len() == 1 => all[0],
            // The one body, in a recipe that also makes its things.
            None if recipe.figures.len() == 1 => recipe.figures[0].name.as_str(),
            None if all.is_empty() => return Err(fail(format!("{rel} makes nothing: no asset has done()"))),
            None => return Err(fail(format!("say which with `asset`: {}", all.join(", ")))),
        };
        let only = [name.to_string()];
        let (recipe, out, _) = self.build(root, rel, &only)?;
        if let Some(r) = recipe.figures.iter().find(|f| f.name == name) {
            return Ok(Body::figure(&self.bodies(root, &recipe, &only)?.remove(0), Some(r), &text));
        }
        let o = out.first().ok_or_else(|| fail(format!("{name} is not an asset of {rel} (or has no done())")))?;
        Ok(Body::asset(&o.built, recipe.assets.iter().find(|a| a.name == name), &text))
    }

    /// What `query` is asked of parts and bodies; `None` when it is another question.
    pub(crate) fn measure(&self, root: &Path, rel: &str, q: &Value) -> Option<Answer> {
        if !["fit", "sweep", "parts", "sizes", "sym", "see"].iter().any(|k| q.get(k).is_some()) {
            return None;
        }
        // `{"parts": "SK_X"}` and `{"sizes": "SK_X"}` name the thing where the others say `asset`.
        let own = ["sizes", "parts", "sym"].iter().find_map(|k| s(q, k)).filter(|n| !matches!(*n, "all" | "true"));
        let named = s(q, "asset").or(s(q, "figure"));
        let b = match (named, own) {
            (None, Some(n)) => match self.thing(root, rel, Some(n)) { Ok(b) => return Some(measure::ask(&b, &all(q)).unwrap_or_else(|| Err("nothing asked".into())).map_err(fail)), Err(e) => self.thing(root, rel, None).map_err(|_| e) },
            (n, _) => self.thing(root, rel, n),
        };
        Some(b.and_then(|b| measure::ask(&b, q).unwrap_or_else(|| Err("nothing asked".into())).map_err(fail)))
    }
}

/// The question about the whole of what it names.
fn all(q: &Value) -> Value {
    let mut q = q.clone();
    for k in ["sizes", "parts", "sym"] {
        if q.get(k).is_some() { q[k] = json!(true) }
    }
    q
}

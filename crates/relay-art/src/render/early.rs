//! What can be told of a picture from its recipe's text alone: a name that is not there is said at once, not after
//! all that is in the picture was built and painted.

use super::ask::{Ask, ThingAsk};
use super::mood::Spot;
use crate::recipe::{AssetRecipe, FigureRecipe, Recipe};

fn no(name: &str, what: &str, all: &[&str]) -> String {
    match crate::starlib::nearest(name, all) {
        Some(n) => format!("{what} {name:?}; did you mean {n:?}?"),
        None => format!("{what} {name:?}; there {} {}", if all.len() == 1 { "is" } else { "are" }, if all.is_empty() { "none".to_string() } else { all.join(", ") }),
    }
}

/// `things`: what the picture is of, by their names in this recipe.
pub fn check(r: &Recipe, rel: &str, things: &[&ThingAsk], ask: &Ask) -> Result<(), String> {
    let own: Vec<&&ThingAsk> = things.iter().filter(|t| !t.of.contains('.')).collect();
    let all: Vec<&str> = r.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.as_str()).chain(r.figures.iter().map(|f| f.name.as_str())).collect();
    if let Some(t) = own.iter().find(|t| !all.contains(&t.of.as_str()) && !r.assets.iter().any(|a| t.of.starts_with(&format!("{}_S", a.name)))) {
        return Err(no(&t.of, &format!("{rel} makes no"), &all));
    }
    // ---- clips, where no file brings its own
    let bodies: Vec<&FigureRecipe> = own.iter().filter_map(|t| r.figures.iter().find(|f| f.name == t.of)).collect();
    let told = |f: &FigureRecipe| f.base.is_none() && f.sim.is_none();
    for t in &own {
        let (Some(c), Some(f)) = (&t.clip, r.figures.iter().find(|f| f.name == t.of)) else { continue };
        let have: Vec<&str> = f.clips.iter().map(|c| c.name.as_str()).collect();
        if told(f) && !have.contains(&c.as_str()) { return Err(no(c, &format!("{} has no clip", f.name), &have)) }
    }
    let whole = ask.sheet.as_ref().and_then(|s| s.clip.as_deref()).or(ask.video.as_ref().and_then(|v| v.clip.as_deref()));
    if let Some(c) = whole {
        let have: Vec<&str> = bodies.iter().flat_map(|f| f.clips.iter().map(|c| c.name.as_str())).collect();
        if own.len() == things.len() && bodies.iter().all(|f| told(f)) && !have.contains(&c) { return Err(no(c, "nothing in the picture has a clip", &have)) }
    }
    // ---- what the camera looks at, where there is no body with bones and pieces of its own
    let made: Vec<&AssetRecipe> = own.iter().filter_map(|t| r.assets.iter().find(|a| a.name == t.of)).collect();
    if made.len() < things.len() { return Ok(()) }
    let mut names: Vec<String> = made.iter().flat_map(|a| [a.name.clone(), format!("M_{}", a.name.strip_prefix("SM_").unwrap_or(&a.name))].into_iter().chain(a.parts.iter().flat_map(|p| std::iter::once(p.mat.clone()).chain(p.inside.clone())))).collect();
    names.extend(made.iter().filter_map(|a| a.texture.as_ref()).flat_map(|t| t.sets.iter().map(|s| s.name.clone())));
    let mut said = std::collections::HashSet::new();
    names.retain(|n| said.insert(n.clone()));
    let have: Vec<&str> = names.iter().map(String::as_str).collect();
    for view in std::iter::once(&ask.camera).chain(ask.cameras.iter().map(|c| &c.1)) {
        for s in view.on.iter().chain(view.named.iter().flatten()) {
            if let Spot::Of(n, _) = s { if !have.iter().any(|h| h.ends_with(n.as_str())) { return Err(no(n, "nothing in the picture is named", &have)) } }
        }
    }
    Ok(())
}

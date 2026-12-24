//! Every mistake a recipe has, told at once. Starlark stops at the first, and so does whatever builds; here the statement
//! that failed is left out and the rest read on, and what only a grown body can answer is asked of a quick one. A mistake
//! that only follows from another (a name that was never set, a body that was never made) is not told.

use crate::recipe::{FigureRecipe, Recipe, RecipeError};
use crate::solid::Files;
use serde_json::{json, Value};
use starlark::codemap::Span;
use starlark::syntax::AstModule;
use std::collections::BTreeSet;
use std::ops::Range;
use std::time::{Duration, Instant};

/// The most that are told, the most readings that takes, and the longest.
const MOST: usize = 8;
const READINGS: usize = 24;
const LONGEST: Duration = Duration::from_secs(2);
/// What makes a body: with that gone, nothing later that is said of it means anything.
const MAKES: [&str; 6] = ["human", "beast", "skeleton", "base", "grow", "bone"];

/// The answer to a recipe that did not read or build: its first mistake as ever, and `also` whatever else is wrong with it.
pub(crate) fn told(file: &str, text: &str, first: RecipeError, files: &dyn Fn(&Recipe) -> Files) -> Value {
    let (mut all, left) = read(file, text);
    let reads = all.is_empty();
    let recipe = match reads {
        // What is wrong was found in the building.
        true => { all.push(first.clone()); crate::eval(file, text).ok() }
        false => left.and_then(|l| crate::eval(file, &l).map_err(|e| all.push(e)).ok()),
    };
    if let Some(r) = &recipe {
        if reads { parts(r, &first, files, &mut all) }
        bodies(r, &[], files, &mut all);
    }
    answer(first, all)
}

/// The same for a recipe that reads, and whose bodies did not come out.
pub(crate) fn of_bodies(recipe: &Recipe, only: &[String], first: RecipeError, files: &dyn Fn(&Recipe) -> Files) -> Value {
    let mut all = vec![first.clone()];
    bodies(recipe, only, files, &mut all);
    answer(first, all)
}

fn answer(first: RecipeError, all: Vec<RecipeError>) -> Value {
    let mut also: Vec<&RecipeError> = Vec::new();
    for e in &all { if !(e.at == first.at && e.message == first.message) && !also.iter().any(|o| o.at == e.at) { also.push(e) } }
    also.truncate(MOST - 1);
    let also = json!(also);
    let mut v = json!({"ok": false, "error": first});
    if also.as_array().is_some_and(|a| !a.is_empty()) { v["also"] = also }
    v
}

/// The mistakes in a recipe's text, in the order they are met, and what is left of it without them when that reads.
pub(crate) fn read(file: &str, text: &str) -> (Vec<RecipeError>, Option<String>) {
    let from = Instant::now();
    let (mut left, mut out, mut gone) = (text.to_string(), Vec::<RecipeError>::new(), Gone::default());
    for _ in 0..READINGS {
        let Err(e) = crate::run(file, &left) else { return (out, Some(left)) };
        let at = statement(file, &left, &e);
        let e = crate::error(file, e);
        // One that never ends is not run again.
        let endless = e.message.contains("without finishing");
        let own = at.clone().map_or("", |r| &left[r]);
        if !gone.explains(own, &e.message) && !out.iter().any(|o| o.at == e.at && o.message == e.message) { out.push(e) }
        let Some(at) = at.filter(|_| !endless) else { return (out, None) };
        gone.take(&left[at.clone()]);
        // Its lines stay, so that what comes after is still where it was.
        let blank: String = left[at.clone()].chars().skip(1).map(|c| if c == '\n' { '\n' } else { ' ' }).collect();
        left.replace_range(at, &format!("0{blank}"));
        if out.len() >= MOST || from.elapsed() > LONGEST { break }
    }
    (out, None)
}

/// The statement of the recipe itself, no part of another, in which an error came up: where it is in the text.
fn statement(file: &str, text: &str, e: &starlark::Error) -> Option<Range<usize>> {
    let ast = AstModule::parse(file, text.to_owned(), &crate::dialect()).ok()?;
    let at: Span = e.call_stack().frames.first().and_then(|f| f.location.as_ref()).or(e.span())?.span;
    let of = |s: Span| s.begin().get() as usize..s.end().get() as usize;
    let at = of(at);
    let mut end = 0;
    // An outer one comes before those in it.
    ast.stmt_locations().into_iter().map(|s| of(s.span)).filter(|s| { let outer = s.start >= end; if outer { end = s.end } outer }).find(|s| s.contains(&at.start))
}

/// What went with the statements that were left out.
#[derive(Default)]
struct Gone {
    /// Names that are not set now, and what was called something in them.
    words: BTreeSet<String>,
    bodies: BTreeSet<String>,
}

impl Gone {
    fn take(&mut self, text: &str) {
        self.words.extend(text.split(['"', '\'']).skip(1).step_by(2).filter(|w| !w.is_empty()).map(str::to_string));
        for l in text.split(['\n', ';']).map(str::trim) {
            if let Some((names, rest)) = l.split_once('=') {
                if !rest.starts_with('=') && names.chars().all(|c| c.is_alphanumeric() || matches!(c, '_' | ',' | ' ')) { self.words.extend(names.split(',').map(|n| n.trim().to_string())) }
            }
            if let Some(name) = l.strip_prefix("def ").and_then(|l| l.split('(').next()) { self.words.insert(name.trim().to_string()); }
        }
        if let Some((of, call)) = text.trim().split_once('.') {
            if MAKES.contains(&call.split('(').next().unwrap_or("")) { self.bodies.insert(of.to_string()); }
        }
    }

    /// Whether an error in a statement is only that something is not there which was left out.
    fn explains(&self, statement: &str, message: &str) -> bool {
        let own = statement.trim();
        let of = own.split_once(" = ").map_or(own, |s| s.1).split('.').next().unwrap_or("");
        self.bodies.contains(of) || message.split(['`', '"', '\'']).skip(1).step_by(2).any(|w| self.words.contains(w)) || self.words.iter().any(|w| message.ends_with(&format!(" {w}")))
    }
}

/// The other parts that cannot be made of the asset that has the one that could not: each is tried by itself.
fn parts(recipe: &Recipe, first: &RecipeError, files: &dyn Fn(&Recipe) -> Files, out: &mut Vec<RecipeError>) {
    use rayon::prelude::*;
    let Some(a) = recipe.assets.iter().find(|a| a.parts.iter().any(|p| p.span == first.at)) else { return };
    let files = files(recipe);
    out.par_extend(a.parts.par_iter().filter(|p| p.span != first.at && !crate::world::large(&p.shape) && crate::sculpt::fine(&p.shape).is_none()).filter_map(|p| Some(RecipeError { at: p.span.clone(), message: crate::shapes::shape_mesh(&p.shape, &files).err()?, fix: None })));
}

/// What grows out of a body goes where its skin is: asked of the body alone, small and undressed, one thing after another.
fn bodies(recipe: &Recipe, only: &[String], files: &dyn Fn(&Recipe) -> Files, out: &mut Vec<RecipeError>) {
    let some: Vec<&FigureRecipe> = recipe.figures.iter().filter(|f| !f.grafts.is_empty() && (only.is_empty() || only.contains(&f.name))).collect();
    if some.is_empty() { return }
    let files = files(recipe);
    for r in some {
        let mut bare = FigureRecipe { grafts: Vec::new(), parts: Vec::new(), clothes: Vec::new(), panels: Vec::new(), plates: Vec::new(), shoes: Vec::new(), gloves: Vec::new(), holds: Vec::new(), clips: Vec::new(), hung: Vec::new(), texture: None, twist: None, done: None, ..r.clone() };
        if let Some(h) = &mut bare.human { h.tris = h.tris.min(8000) }
        let Ok(mut body) = crate::rig::make::body(&bare, &files) else { continue };
        for g in &r.grafts {
            let mut next = body.clone();
            match crate::rig::graft::add_to(&mut next, &FigureRecipe { grafts: vec![g.clone()], ..bare.clone() }) {
                Ok(()) => body = next,
                Err(e) => out.push(e),
            }
        }
    }
}
